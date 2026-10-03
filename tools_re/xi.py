#!/usr/bin/env python
"""Matching helper for one library of the Freelancer decompilation.

  python tools_re/xi.py [--lib imeui.dll] [--work DIR] <command> ...

The library defaults to ximage.dll. Its translation units, their target
objects, compilers and flags come from config/<id>/objects.json and
config.json, exactly as bootstrap.py reads them, so a library can consist of
several objects built with different compilers.

Commands
  build [-flag ...]          compile every unit of the library (extra flags, written with a
                             leading dash, are appended for all units; experiments only)
  syms                       code symbols defined by the compiled objects
  overview                   match % of every target function (objdiff-cli)
  diff SYMBOL [--only-diff]  side-by-side instruction diff, target | base
  delink                     regenerate the target objects from the config JSONs
  rename OLD NEW ...         rename target symbols (functions or data labels) in the delink
                             and splits JSONs, then delink
  addname HEXADDR NAME ...   add or replace a data label at an address, then delink
  paths                      print source / target / base paths
  init                       (work-dir mode only) create the sandbox

Work-dir mode (--work DIR): a private sandbox so that several people or agents
can iterate in parallel without touching src/ or config/. "init" copies the
library's sources (src/<file> and, for sources in a sub directory of src/, that
whole sub directory) and its two JSONs into DIR and delinks private target
objects there. All commands then operate on the copies. DIR is first on the
include path, so a header copied into it shadows the one in src/Include.

Canonical mode builds into build/tmp/xi/<lib>/ and reads/writes the JSONs in
config/. The tools always run with the repository root as working directory.
"""
import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CFG = "052103_release_1149_Ipatch_ver1254"
LIB = "ximage.dll"
if len(sys.argv) >= 3 and sys.argv[1] == "--lib":
    LIB = sys.argv[2]
    del sys.argv[1:3]

DUMPBIN = os.path.join(ROOT, "build", "msvc6.0", "BIN", "DUMPBIN.EXE")
DELINK = os.path.join(ROOT, "build", "tools", "delink-windows-x86_64.exe")
OBJDIFF = os.path.join(ROOT, "build", "tools", "objdiff-cli-windows-x86_64.exe")
C_EXTENSIONS = (".c",)


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def write_json(path, obj):
    # keep the files LF-terminated like the exporter writes them
    with open(path, "w", newline="\n") as f:
        json.dump(obj, f, indent=2)


def emit(text):
    sys.stdout.buffer.write(text.encode("utf-8", "replace"))
    sys.stdout.buffer.flush()


def run(args):
    p = subprocess.run(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return p.returncode, p.stdout.decode("utf-8", "replace")


def abspath(rel):
    return os.path.join(ROOT, *rel.replace("\\", "/").split("/"))


class Unit(object):
    """One translation unit of the library (one entry of objects.json "objects")."""
    pass


def load_units():
    config = load(os.path.join(ROOT, "config", CFG, "config.json"))
    lib = load(os.path.join(ROOT, "config", CFG, "objects.json"))[LIB]

    def flags_for(key, table):
        out = []

        def recurse(name):
            entry = table[name]
            if "base" in entry:
                recurse(entry["base"])
            for f in entry.get("flags", []):
                f = f.replace("$(SOURCE_ROOT)", ".").replace("$(COMPILER_ROOT)", config["compiler_root"])
                f = f.replace("$(SDK_ROOT)", config.get("sdk_root", config["compiler_root"]))
                out.append(f.strip('"'))

        recurse(key)
        return out

    units = []
    for src, value in lib["objects"].items():
        u = Unit()
        opts = value if isinstance(value, dict) else {"target": value}
        u.src_rel = src                                   # e.g. src/imeui.dll.cpp
        u.target_name = opts["target"]                    # e.g. imeui.dll.obj
        is_c = os.path.splitext(src)[1].lower() in C_EXTENSIONS
        table = config.get("cflags", {}) if is_c else config.get("cxxflags", config.get("cflags", {}))
        u.flags = flags_for(opts.get("cflags", lib["cflags"]), table)
        default = config.get("compiler_c", config["compiler"]) if is_c else config["compiler"]
        u.compiler = abspath(os.environ.get("XI_CL") or opts.get("compiler") or lib.get("compiler") or default)
        units.append(u)
    return units


class Ctx(object):
    def __init__(self, work):
        self.units = load_units()
        if work:
            self.dir = work if os.path.isabs(work) else os.path.join(ROOT, work)
            self.delink_json = os.path.join(self.dir, LIB + ".delink.json")
            self.splits_json = os.path.join(self.dir, LIB + ".json")
            self.target_dir = os.path.join(self.dir, "delink")
            self.obj_dir = os.path.join(self.dir, "obj")
        else:
            self.dir = None
            self.delink_json = os.path.join(ROOT, "config", CFG, "delink", LIB + ".delink.json")
            self.splits_json = os.path.join(ROOT, "config", CFG, "splits", LIB + ".json")
            self.target_dir = os.path.join(ROOT, "build", CFG, "delink", LIB)
            self.obj_dir = os.path.join(ROOT, "build", "tmp", "xi", LIB)

    def src(self, u):
        if not self.dir:
            return abspath(u.src_rel)
        rel = u.src_rel.replace("\\", "/")
        if rel.startswith("src/"):
            rel = rel[4:]
        return os.path.join(self.dir, *rel.split("/"))

    def base_obj(self, u):
        return os.path.join(self.obj_dir, u.target_name)

    def target_obj(self, u):
        return os.path.join(self.target_dir, u.target_name)


def cmd_build(ctx, extra):
    rc_all = 0
    for u in ctx.units:
        flags = list(u.flags)
        if ctx.dir:
            pos = next((i for i, f in enumerate(flags) if f.upper().startswith("/I")), len(flags))
            flags.insert(pos, "/I" + ctx.dir)
        for f in extra:
            if f not in flags:
                flags.append(f)
        obj = ctx.base_obj(u)
        if not os.path.isdir(os.path.dirname(obj)):
            os.makedirs(os.path.dirname(obj))
        rc, out = run([u.compiler] + flags + ["/c", ctx.src(u), "/Fo" + obj])
        # the shared headers produce a lot of C4114 noise under MSVC6
        out = "\n".join(l for l in out.splitlines() if "C4114" not in l)
        emit(out + "\n")
        emit("build %s (rc=%d) %s -> %s\n" % ("OK" if rc == 0 else "FAILED", rc, u.src_rel, obj))
        rc_all = rc_all or rc
    return rc_all


def code_symbols(obj):
    """[(offset, section, name)] of the code symbols defined in a COFF object."""
    rc, out = run([DUMPBIN, "/SYMBOLS", obj])
    res = []
    for l in out.splitlines():
        parts = l.split("|", 1)
        if len(parts) != 2:
            continue
        head = parts[0].split()
        if len(head) < 5 or not head[2].startswith("SECT") or "()" not in parts[0]:
            continue
        res.append((head[1], head[2], parts[1].strip().split(" ")[0]))
    return res


def cmd_syms(ctx):
    for u in ctx.units:
        for off, sect, name in code_symbols(ctx.base_obj(u)):
            emit("%s %s %s %s\n" % (u.target_name, sect, off, name))
    return 0


def cmd_delink(ctx):
    orig = os.path.join(ROOT, "orig", CFG, LIB)
    if not os.path.isdir(ctx.target_dir):
        os.makedirs(ctx.target_dir)
    rc, out = run([DELINK, "ida-split", ctx.delink_json, orig, "--idapro", ctx.splits_json,
                   "-o", ctx.target_dir])
    if rc != 0:
        emit(out)
    emit("delink %s -> %s\n" % ("OK" if rc == 0 else "FAILED", ctx.target_dir))
    return rc


def cmd_rename(ctx, pairs):
    mapping = dict(zip(pairs[0::2], pairs[1::2]))
    d = load(ctx.delink_json)
    n = 0
    for key in ("functions", "names"):
        for e in d[key]:
            if e["name"] in mapping:
                e["name"] = mapping[e["name"]]
                n += 1
    write_json(ctx.delink_json, d)
    s = load(ctx.splits_json)
    for objname, syms in list(s.items()):
        s[objname] = dict((mapping.get(k, k), v) for k, v in syms.items())
    write_json(ctx.splits_json, s)
    emit("renamed %d entries\n" % n)
    return cmd_delink(ctx)


def cmd_addname(ctx, pairs):
    d = load(ctx.delink_json)
    for addr, name in zip(pairs[0::2], pairs[1::2]):
        ea = int(addr, 16)
        for e in d["names"]:
            if e["addr"] == ea:
                e["name"] = name
                break
        else:
            d["names"].append({"addr": ea, "name": name, "public": False, "weak": False, "is_func": False})
    d["names"].sort(key=lambda e: e["addr"])
    write_json(ctx.delink_json, d)
    return cmd_delink(ctx)


def cmd_init(ctx):
    if not ctx.dir:
        emit("init requires --work\n")
        return 1
    if not os.path.isdir(ctx.dir):
        os.makedirs(ctx.dir)
    copied = set()
    for u in ctx.units:
        rel = u.src_rel.replace("\\", "/")
        sub = rel[4:] if rel.startswith("src/") else rel
        if "/" in sub:
            top = sub.split("/")[0]                      # whole sub directory of src/
            if top not in copied:
                copied.add(top)
                dst = os.path.join(ctx.dir, top)
                if os.path.isdir(dst):
                    shutil.rmtree(dst)
                shutil.copytree(abspath("src/" + top), dst)
        else:
            shutil.copyfile(abspath(rel), ctx.src(u))
    shutil.copyfile(os.path.join(ROOT, "config", CFG, "delink", LIB + ".delink.json"), ctx.delink_json)
    shutil.copyfile(os.path.join(ROOT, "config", CFG, "splits", LIB + ".json"), ctx.splits_json)
    rc = cmd_delink(ctx)
    cmd_paths(ctx)
    return rc


def cmd_paths(ctx):
    for u in ctx.units:
        emit("source: %s\n  target: %s\n  base:   %s\n  compiler: %s\n" %
             (ctx.src(u), ctx.target_obj(u), ctx.base_obj(u), u.compiler))
    return 0


def objdiff_json(ctx, u, symbol=None):
    out = os.path.join(ctx.obj_dir, u.target_name + ".objdiff.json")
    args = [OBJDIFF, "diff", "-1", ctx.target_obj(u), "-2", ctx.base_obj(u), "-o", out, "--format", "json"]
    if symbol:
        args.append(symbol)
    rc, text = run(args)
    if rc != 0:
        emit(text)
        return None
    return load(out)


def cmd_overview(ctx):
    total = 0
    matched = 0.0
    rows = []
    for u in ctx.units:
        if not os.path.exists(ctx.target_obj(u)):
            emit("no target object %s (splits JSON has no group of that name)\n" % u.target_name)
            continue
        d = objdiff_json(ctx, u)
        if d is None:
            return 1
        right = set(s.get("name") for s in d["right"]["symbols"])
        for s in d["left"]["symbols"]:
            if s.get("kind") != "SYMBOL_FUNCTION":
                continue
            size = int(s.get("size", "0"))
            pct = s.get("match_percent")
            total += size
            if pct is not None:
                matched += size * pct / 100.0
            rows.append((pct if pct is not None else -1.0, size, s["name"], s["name"] in right))
    rows.sort()
    for pct, size, name, has in rows:
        tag = "" if has else "   [no base symbol]"
        emit("%8s %6d  %s%s\n" % ("%.2f%%" % pct if pct >= 0 else "  --  ", size, name, tag))
    full = sum(1 for r in rows if r[0] >= 100.0)
    emit("TOTAL fuzzy: %.2f%% of %d target code bytes; %d of %d functions at 100%%\n"
         % (matched * 100.0 / max(total, 1), total, full, len(rows)))
    return 0


def _fmt_ins(e):
    ins = e.get("instruction")
    if not ins:
        return ""
    return "%5s: %s" % (ins.get("address", "0"), ins.get("formatted", ""))


def cmd_diff(ctx, symbol, only_diff):
    for u in ctx.units:
        if not os.path.exists(ctx.target_obj(u)):
            continue
        d = objdiff_json(ctx, u, symbol)
        if d is None:
            return 1

        def find(side):
            for s in d[side]["symbols"]:
                if s.get("name") == symbol:
                    return s
            return None

        l, r = find("left"), find("right")
        if l is None and r is None:
            continue
        if l is None or r is None:
            emit("%s: symbol only on one side: target=%s base=%s\n" % (u.target_name, l is not None, r is not None))
            continue
        li, ri = l.get("instructions", []), r.get("instructions", [])
        emit("%s  (%s)\n" % (symbol, u.target_name))
        emit("match: %s%%   target size %s, base size %s\n" % (l.get("match_percent"), l.get("size"), r.get("size")))
        kinds = {"DIFF_ARG_MISMATCH": "a", "DIFF_OP_MISMATCH": "o", "DIFF_REPLACE": "r",
                 "DIFF_INSERT": ">", "DIFF_DELETE": "<"}
        n = max(len(li), len(ri))
        nd = 0
        for i in range(n):
            a = li[i] if i < len(li) else {}
            b = ri[i] if i < len(ri) else {}
            k = a.get("diff_kind") or b.get("diff_kind")
            if k:
                nd += 1
            if only_diff and not k:
                continue
            emit("%-56s %s %s\n" % (_fmt_ins(a)[:56], kinds.get(k, "?") if k else " ", _fmt_ins(b)))
        emit("rows=%d differing=%d  (a=arg o=opcode r=replace >=only in base <=only in target)\n" % (n, nd))
        return 0
    emit("symbol not found in any unit: %s\n" % symbol)
    return 1


def main(argv):
    args = argv[1:]
    work = None
    if len(args) >= 2 and args[0] == "--work":
        work = args[1]
        args = args[2:]
    if not args:
        print(__doc__)
        return 1
    ctx = Ctx(work)
    c = args[0]
    if c == "build":
        return cmd_build(ctx, args[1:])
    if c == "syms":
        return cmd_syms(ctx)
    if c == "delink":
        return cmd_delink(ctx)
    if c == "rename":
        return cmd_rename(ctx, args[1:])
    if c == "addname":
        return cmd_addname(ctx, args[1:])
    if c == "init":
        return cmd_init(ctx)
    if c == "paths":
        return cmd_paths(ctx)
    if c == "overview":
        return cmd_overview(ctx)
    if c == "diff":
        return cmd_diff(ctx, args[1], "--only-diff" in args[2:])
    print(__doc__)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
