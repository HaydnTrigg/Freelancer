#!/usr/bin/env python
"""sync_names.py - re-derive the target names of a library that depend on the compiled translation unit.

Some symbol names of the compiled object change whenever the source changes: the static-initialiser
functions (_$E1 ..), the EH handler / funclet / FuncInfo labels ($Lnnnn / $Tnnnn), the switch-table
labels of static functions ($Lnnnn), file statics (emitted as _name instead of ?name@@...), and
every decorated name whose declaration was touched. The target (the work dir's delink JSON and
splits JSON) has to carry the same names or objdiff cannot pair the relocations. This script
derives them mechanically from the compiled object(s):

 1. Seeds: every symbol DEFINED in the object whose name already labels exactly one target address
    (compiler-numbered names are never trusted as seeds), plus the i-th pointer of the object's
    .CRT$XCU section <-> the i-th pointer behind ___xc_a (static initialisers).
 2. For a paired symbol whose bytes are identical to the original DLL apart from the relocated
    fields (functions over their whole COMDAT incl. switch tables, data up to the next symbol), the
    relocations of the object are walked: the DLL holds the resolved value at the same offset, so
    "object symbol + addend" gives the original address of that symbol. A symbol learnt this way is
    walked in turn (handler -> FuncInfo -> unwind map -> funclet, vtable -> virtual functions, ...).
    A relocation with a non-zero addend is used only for a symbol that no addend-0 reference reaches.
 3. The addresses are then labelled with the object's names:
      - a target function starting there is renamed (delink JSON functions + names, splits JSON key);
      - otherwise a data label is renamed or added;
      - addresses strictly inside a target function are left alone (function+offset pairs by itself);
      - several object symbols at one address (identical COMDAT folding): the name already there
        wins if it is one of them, otherwise the first external one;
      - an exported target name is never replaced by a different name (reported instead);
      - a name that the object defines but that sits on another address in the target is stale and
        is removed there (function -> sub_XXXXXXX, data label dropped).
 4. Switch functions (byte-identical ones; others keep what apply_names.py set):
      - external function: objdiff takes the size from the COFF function record, which includes
        the tables behind the body. The target function is extended over them and IDA's jpt_/def_
        labels inside are dropped, so that the table relocations are function+offset on both sides;
      - static function: objdiff ends it at the compiler's table label (the next static symbol
        of the COMDAT). The target function keeps the size of the body and the table address gets
        the compiler's label name ($Lnnnn - it changes with every edit, hence this script).
    Data labels strictly inside an identical function are dropped in both cases.
 5. fs:[0]: where the object has a relocation to __except_list and the target has none, an OFF32
    relocation with target 0 is added (label __except_list at address 0).
Then the target object is re-delinked.

  python tools_re/sync_names.py --lib imeui.dll            apply to config/<id>/delink + splits JSONs and re-delink
  python tools_re/sync_names.py --lib imeui.dll --work DIR an xi.py work dir instead (its JSONs and DIR/obj/*.obj)
  ... -n                        dry run (report only)
  ... -v                        also list every learnt address
  ... --strict                  use only relocations with addend 0
  ... --funclets-as-labels      optional, off by default: a target FUNCTION that turns out to be a compiler
                                label of an EH section (.text$x funclet / handler) is turned into a plain
                                label. The `push offset handler` of the owning function then pairs; the
                                funclets disappear from the target function list.

Every object of the library (objects.json) is processed in turn.
Run it after `xi.py ... build` (it reads the object). A second run must report 0 changes.
"""
import bisect
import json
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CFG = "052103_release_1149_Ipatch_ver1254"
LIB = "ximage.dll"
if "--lib" in sys.argv:
    LIB = sys.argv[sys.argv.index("--lib") + 1]

# names the compiler numbers per translation unit: never used as seeds
TU_NAME = re.compile(r"^(_\$[A-Z]+\d+|\$[A-Z]+\d+)$")
WALK_SECTIONS = (".text", ".rdata", ".data", ".xdata", ".CRT")

IMAGE_REL_I386_DIR32 = 6
IMAGE_REL_I386_REL32 = 0x14
EXTERNAL, STATIC, LABEL = 2, 3, 6


# ---------------------------------------------------------------------------------------------
class Image(object):
    """The original DLL, addressed by virtual address."""

    def __init__(self, path):
        d = self.d = open(path, "rb").read()
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        nsec = struct.unpack_from("<H", d, pe + 6)[0]
        opt = struct.unpack_from("<H", d, pe + 20)[0]
        self.base = struct.unpack_from("<I", d, pe + 24 + 28)[0]
        self.secs = []
        for i in range(nsec):
            b = pe + 24 + opt + i * 40
            vsz, va, rsz, rp = struct.unpack_from("<IIII", d, b + 8)
            self.secs.append((self.base + va, vsz, rsz, rp))

    def rd(self, a, n):
        for va, vsz, rsz, rp in self.secs:
            if va <= a < va + max(vsz, rsz):
                off = a - va
                raw = self.d[rp + off:rp + min(off + n, rsz)] if off < rsz else b""
                return raw + b"\0" * (n - len(raw))
        return None


class Coff(object):
    """The compiled object."""

    def __init__(self, path):
        o = self.o = open(path, "rb").read()
        mach, nsec, ts, symoff, nsym, optsz, ch = struct.unpack_from("<HHIIIHH", o, 0)
        strtab = symoff + nsym * 18

        def longname(off):
            e = o.index(b"\0", strtab + off)
            return o[strtab + off:e].decode("latin1")

        self.secs = []
        for i in range(nsec):
            b = 20 + optsz + i * 40
            name = o[b:b + 8].rstrip(b"\0").decode("latin1")
            if name.startswith("/"):
                name = longname(int(name[1:]))
            vs, va, rsz, rp, relp, lnp, nrel, nln, chs = struct.unpack_from("<IIIIIIHHI", o, b + 8)
            data = o[rp:rp + rsz] if rp else None
            rel = []
            for r in range(nrel):
                rva, si, ty = struct.unpack_from("<IIH", o, relp + r * 10)
                rel.append((rva, si, ty))
            rel.sort()
            self.secs.append(dict(idx=i + 1, name=name, size=rsz, data=data, rel=rel))
        self.syms = {}
        i = 0
        while i < nsym:
            b = symoff + i * 18
            raw = o[b:b + 8]
            if raw[:4] == b"\0\0\0\0":
                name = longname(struct.unpack_from("<I", raw, 4)[0])
            else:
                name = raw.rstrip(b"\0").decode("latin1")
            val, sec, typ, scl, naux = struct.unpack_from("<IhHBB", o, b + 8)
            s = dict(idx=i, name=name, val=val, sec=sec, typ=typ, scl=scl, total=0)
            if naux and typ == 0x20 and scl in (EXTERNAL, STATIC):
                s["total"] = struct.unpack_from("<I", o, b + 18 + 4)[0]     # function definition record
            s["is_section"] = (scl == STATIC and typ == 0 and naux >= 1 and sec > 0
                               and name == self.secs[sec - 1]["name"])
            self.syms[i] = s
            i += 1 + naux
        self.by_sec = {}
        for s in self.syms.values():
            if s["sec"] > 0 and not s["is_section"] and s["scl"] in (EXTERNAL, STATIC, LABEL):
                self.by_sec.setdefault(s["sec"], []).append(s)
        for lst in self.by_sec.values():
            lst.sort(key=lambda s: (s["val"], s["idx"]))

    def walkable(self, s):
        if s["sec"] <= 0 or s["is_section"]:
            return False
        S = self.secs[s["sec"] - 1]
        return S["data"] is not None and S["name"].startswith(WALK_SECTIONS)

    def extent(self, s):
        """Number of bytes that belong to the symbol (a function: body + switch tables)."""
        S = self.secs[s["sec"] - 1]
        if s["typ"] == 0x20:
            if s["total"]:
                return s["total"]
            return len(S["data"][s["val"]:].rstrip(b"\x90"))
        nxt = [t["val"] for t in self.by_sec[s["sec"]] if t["val"] > s["val"]]
        return (min(nxt) if nxt else S["size"]) - s["val"]

    def table_labels(self, s):
        """Static data labels behind the body of a function (switch tables), in offset order."""
        return [t for t in self.by_sec[s["sec"]] if t["scl"] == STATIC and t["typ"] == 0 and t["val"] > s["val"]]

    def visible_size(self, s):
        """Size objdiff gives the function: an external one has the size of its COFF function
        record (body + tables), a static one ends at the next non-label symbol of its section."""
        n = self.extent(s)
        if s["scl"] == STATIC:
            t = self.table_labels(s)
            if t:
                return min(n, t[0]["val"] - s["val"])
        return n

    def at(self, sec, off):
        """Defined symbol at exactly (sec, off), else the nearest one below it."""
        best = None
        for t in self.by_sec.get(sec, []):
            if t["scl"] == LABEL or t["val"] > off:
                continue
            if t["val"] == off:
                return t
            best = t
        return best


# ---------------------------------------------------------------------------------------------
def run_one(argv, opath, dpath, spath, xi):
    dry = "-n" in argv
    verbose = "-v" in argv
    strict = "--strict" in argv
    funclets = "--funclets-as-labels" in argv
    img = Image(os.path.join(ROOT, "orig", CFG, LIB))
    obj = Coff(opath)
    J = json.load(open(dpath))
    SP = json.load(open(spath))
    funcs = sorted(J["functions"], key=lambda f: f["start"])
    fstart = dict((f["start"], f) for f in funcs)
    starts = [f["start"] for f in funcs]

    def func_containing(a):
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and funcs[i]["start"] <= a < funcs[i]["end"]:
            return funcs[i]
        return None

    def next_start(a):
        i = bisect.bisect_right(starts, a)
        return starts[i] if i < len(starts) else 0xFFFFFFFF

    name2addr = {}
    for f in funcs:
        name2addr.setdefault(f["name"], set()).add(f["start"])
    for e in J["names"]:
        name2addr.setdefault(e["name"], set()).add(e["addr"])
    json_relocs = set(r["addr"] for r in J["relocations"])

    # ---- phase 1: learn symbol -> original address ------------------------------------------
    sym2addr = {}       # symbol index -> address
    how = {}            # symbol index -> evidence
    conflicts = []
    queue = []
    identical = {}      # symbol index -> True / reason
    weak_claims = []    # (symbol, address, evidence) from relocations with a non-zero addend
    new_relocs = {}     # site -> target (fs:[0])
    walked_funcs = {}   # function start -> symbol   (byte-identical functions)

    def learn(s, addr, text):
        i = s["idx"]
        if i in sym2addr:
            if sym2addr[i] != addr:
                conflicts.append("%s: %08X (%s) vs %08X (%s)" % (s["name"], sym2addr[i], how[i], addr, text))
            return
        sym2addr[i] = addr
        how[i] = text
        queue.append(s)

    for s in obj.syms.values():
        if s["sec"] > 0 and not s["is_section"] and s["scl"] in (EXTERNAL, STATIC) and not TU_NAME.match(s["name"]):
            a = name2addr.get(s["name"])
            if a and len(a) == 1:
                learn(s, list(a)[0], "name")
    # static initialisers: the table between ___xc_a and ___xc_z holds one pointer per initialiser of
    # this unit, in the order of the object's .CRT$XCU entries (used only when the counts agree)
    xc_a = name2addr.get("___xc_a")
    xc_z = name2addr.get("___xc_z")
    xcu = [obj.syms[si] for S in obj.secs if S["name"] == ".CRT$XCU" for rva, si, ty in S["rel"]]
    if xcu and xc_a and xc_z and len(xc_a) == 1 and len(xc_z) == 1:
        xc_a, xc_z = list(xc_a)[0], list(xc_z)[0]
        if xc_z - xc_a == 4 * (len(xcu) + 1):
            for n, s in enumerate(xcu):
                learn(s, struct.unpack_from("<I", img.rd(xc_a + 4 * (n + 1), 4))[0], ".CRT$XCU entry %d" % (n + 1))
        else:
            conflicts.append(".CRT$XCU: the object has %d static initialisers, the target table has %d - "
                             "the _$E functions were not paired" % (len(xcu), (xc_z - xc_a) // 4 - 1))
    elif xcu:
        conflicts.append(".CRT$XCU: no ___xc_a / ___xc_z labels in the target (run apply_names.py first) - "
                         "the _$E functions were not paired")

    def walk(s):
        if not obj.walkable(s):
            return
        S = obj.secs[s["sec"] - 1]
        D = sym2addr[s["idx"]]
        n = obj.extent(s)
        if n <= 0:
            return
        is_func = s["typ"] == 0x20
        if is_func:
            f = fstart.get(D)
            if f is None:
                identical[s["idx"]] = "no target function starts at %08X" % D
                return
            if f["end"] - f["start"] > n:
                identical[s["idx"]] = "target is longer (%d > %d bytes)" % (f["end"] - f["start"], n)
                return
            if D + n > next_start(D):
                identical[s["idx"]] = "object is longer (%d bytes) than the room up to the next function" % n
                return
        b = S["data"][s["val"]:s["val"] + n]
        t = img.rd(D, n)
        if t is None or len(b) < n:
            identical[s["idx"]] = "outside the image"
            return
        rel = [(rva - s["val"], si, ty) for rva, si, ty in S["rel"] if s["val"] <= rva < s["val"] + n]
        mask = bytearray(n)
        for off, si, ty in rel:
            for k in range(4):
                if off + k < n:
                    mask[off + k] = 1
        diff = [k for k in range(n) if not mask[k] and b[k] != t[k]]
        if diff:
            identical[s["idx"]] = "%d differing bytes (first at +0x%X)" % (len(diff), diff[0])
            return
        identical[s["idx"]] = True
        if is_func:
            walked_funcs[D] = s
            if s["scl"] == STATIC:
                for lab in obj.table_labels(s):
                    learn(lab, D + lab["val"] - s["val"], "switch table of %s" % s["name"])
        for off, si, ty in rel:
            r = obj.syms[si]
            A = struct.unpack_from("<I", b, off)[0]
            tv = struct.unpack_from("<I", t, off)[0]
            if ty == IMAGE_REL_I386_REL32:
                tv = (D + off + 4 + tv) & 0xFFFFFFFF
            elif ty != IMAGE_REL_I386_DIR32:
                continue
            if r["is_section"]:
                q = obj.at(r["sec"], A)
                if q is None:
                    continue
                A -= q["val"]
                r = q
            if r["sec"] == s["sec"] and (is_func or r["idx"] == s["idx"]):
                continue                     # the function's own labels (switch tables and their cases)
            where = "%s+0x%X" % (s["name"], off)
            if ty == IMAGE_REL_I386_DIR32 and (D + off) not in json_relocs:
                if r["name"] == "__except_list" and tv == 0 and A == 0:
                    new_relocs[D + off] = 0
                    learn(r, 0, where)
                else:
                    conflicts.append("%s: object relocation to %s, the target has none (value %08X)" % (where, r["name"], tv))
                continue
            if A == 0:
                learn(r, tv, where)
            elif not strict:
                weak_claims.append((r, (tv - A) & 0xFFFFFFFF, "%s (addend 0x%X)" % (where, A)))

    while True:
        while queue:
            walk(queue.pop(0))
        progress = False
        for r, addr, text in weak_claims:
            if r["idx"] not in sym2addr:
                learn(r, addr, text)
                progress = True
            elif sym2addr[r["idx"]] != addr:
                c = "%s: %08X (%s) vs %08X (%s)" % (r["name"], sym2addr[r["idx"]], how[r["idx"]], addr, text)
                if c not in conflicts:
                    conflicts.append(c)
        weak_claims = []
        if not progress and not queue:
            break

    # ---- phase 2: edit the target ---------------------------------------------------------------
    log = []
    folded = []

    def rename_function(f, new):
        old = f["name"]
        f["name"] = new
        for e in J["names"]:
            if e["addr"] == f["start"] and e["is_func"]:
                e["name"] = new
        for o_, syms in list(SP.items()):
            SP[o_] = dict((new if (k == old and v["address"] == f["start"]) else k, v) for k, v in syms.items())

    # 2a. sizes of the byte-identical functions
    for D, s in sorted(walked_funcs.items()):
        f = fstart[D]
        n = obj.visible_size(s)
        if f["end"] - f["start"] != n:
            log.append("resize   %08X %s %d -> %d bytes" % (D, f["name"], f["end"] - f["start"], n))
            f["end"] = D + n
            for syms in SP.values():
                if f["name"] in syms and syms[f["name"]]["address"] == D:
                    syms[f["name"]]["size"] = n

    # 2b. names
    by_addr = {}
    for i, a in sym2addr.items():
        by_addr.setdefault(a, []).append(obj.syms[i])
    for a in sorted(by_addr):
        cands = sorted(by_addr[a], key=lambda s: (0 if s["scl"] == EXTERNAL and s["sec"] > 0 else 1, s["idx"]))
        cnames = [s["name"] for s in cands]
        f = fstart.get(a)
        cur_e = None
        if f is not None:
            cur = f["name"]
            public = f.get("public")
        else:
            if a != 0 and func_containing(a) is not None:
                continue                     # inside a function: function+offset
            cur_e = [e for e in J["names"] if e["addr"] == a and not e["is_func"]]
            cur = cur_e[0]["name"] if cur_e else None
            public = cur_e[0].get("public") if cur_e else False
        if cur in cnames:
            pick = cur
        elif public:
            conflicts.append("%08X: exported target name %s, object symbol(s) %s" % (a, cur, ", ".join(cnames)))
            continue
        else:
            pick = cnames[0]
        if len(set(cnames)) > 1:
            folded.append("%08X %s  <-  %s" % (a, pick, ", ".join(x for x in cnames if x != pick)))
        if f is not None and funclets and all(
                s["scl"] == LABEL and obj.secs[s["sec"] - 1]["name"] == ".text$x" for s in cands):
            log.append("funclet  %08X function %s -> label %s" % (a, cur, pick))
            J["functions"].remove(f)
            funcs.remove(f)
            del fstart[a]
            starts.remove(a)
            for o_, syms in list(SP.items()):
                SP[o_] = dict((k, v) for k, v in syms.items() if v["address"] != a)
            J["names"] = [e for e in J["names"] if e["addr"] != a]
            J["names"].append({"addr": a, "name": pick, "public": False, "weak": False, "is_func": False})
            continue
        if pick == cur:
            continue
        if f is not None:
            log.append("function %08X %s -> %s" % (a, cur, pick))
            rename_function(f, pick)
        elif cur is None:
            log.append("label    %08X + %s" % (a, pick))
            J["names"].append({"addr": a, "name": pick, "public": False, "weak": False, "is_func": False})
        else:
            log.append("label    %08X %s -> %s" % (a, cur, pick))
            cur_e[0]["name"] = pick

    # 2c. stale names: the object defines the name, the target has it somewhere else
    good = {}
    for i, a in sym2addr.items():
        good.setdefault(obj.syms[i]["name"], set()).add(a)
    for f in funcs:
        if f["name"] in good and f["start"] not in good[f["name"]]:
            new = "sub_%X" % f["start"]
            log.append("stale    %08X function %s -> %s" % (f["start"], f["name"], new))
            rename_function(f, new)
    keep = []
    for e in J["names"]:
        if not e["is_func"] and e["name"] in good and e["addr"] not in good[e["name"]]:
            log.append("stale    %08X label %s dropped" % (e["addr"], e["name"]))
            continue
        keep.append(e)
    J["names"] = keep

    # 2d. data labels inside byte-identical functions
    inside = []
    for D in walked_funcs:
        inside.append((fstart[D]["start"], fstart[D]["end"], fstart[D]["name"]))
    keep = []
    for e in J["names"]:
        hit = [n_ for a_, b_, n_ in inside if a_ < e["addr"] < b_] if not e["is_func"] else []
        if hit:
            log.append("drop     %08X label %s inside %s" % (e["addr"], e["name"], hit[0]))
            continue
        keep.append(e)
    J["names"] = keep

    # 2e. fs:[0]
    for site, tgt in sorted(new_relocs.items()):
        log.append("reloc    %08X -> __except_list" % site)
        J["relocations"].append({"addr": site, "type": "OFF32", "size": 4, "target": tgt})

    J["names"].sort(key=lambda e: e["addr"])
    J["relocations"].sort(key=lambda r: r["addr"])

    # ---- report ---------------------------------------------------------------------------------
    if verbose:
        for i, a in sorted(sym2addr.items(), key=lambda kv: kv[1]):
            print("  %08X %-60s %s" % (a, obj.syms[i]["name"], how[i]))
    nfun = [s for s in obj.syms.values() if s["typ"] == 0x20 and s["sec"] > 0]
    unreached = [s["name"] for s in nfun if s["idx"] not in sym2addr]
    notid = [(s["name"], identical[s["idx"]]) for s in nfun if identical.get(s["idx"], True) is not True]
    print("sync_names: %d object symbols located, %d functions byte-identical, %d changes%s"
          % (len(sym2addr), len(walked_funcs), len(log), " (dry run)" if dry else ""))
    for l in log:
        print("  " + l)
    if folded:
        print("folded (one target address, several object symbols; the first name is on the target):")
        for l in folded:
            print("  " + l)
    if notid:
        print("functions not byte-identical (their relocations were not walked):")
        for n, why in notid:
            print("  %s: %s" % (n, why))
    if unreached:
        print("object functions without a target address:")
        for n in unreached:
            print("  " + n)
    dup = {}
    for f in funcs:
        dup.setdefault(f["name"], set()).add(f["start"])
    for e in J["names"]:
        dup.setdefault(e["name"], set()).add(e["addr"])
    for n, a in sorted(dup.items()):
        if len(a) > 1:
            conflicts.append("the name %s labels %d addresses: %s" % (n, len(a), ", ".join("%08X" % x for x in sorted(a))))
    if conflicts:
        print("CONFLICTS (nothing was changed for these):")
        for c in conflicts:
            print("  " + c)
    if dry or not log:
        return 0
    with open(dpath, "w", newline="\n") as fh:
        json.dump(J, fh, indent=2)
    with open(spath, "w", newline="\n") as fh:
        json.dump(SP, fh, indent=2)
    sys.stdout.flush()
    return subprocess.call(xi + ["delink"], cwd=ROOT)


def main(argv):
    xi = [sys.executable, os.path.join(ROOT, "tools_re", "xi.py"), "--lib", LIB]
    lib = json.load(open(os.path.join(ROOT, "config", CFG, "objects.json")))[LIB]
    targets = [v["target"] if isinstance(v, dict) else v for v in lib["objects"].values()]
    if "--work" in argv:
        work = argv[argv.index("--work") + 1]
        if not os.path.isabs(work):
            work = os.path.join(ROOT, work)
        odir = os.path.join(work, "obj")
        dpath = os.path.join(work, LIB + ".delink.json")
        spath = os.path.join(work, LIB + ".json")
        xi += ["--work", work]
    else:
        odir = os.path.join(ROOT, "build", "tmp", "xi", LIB)
        dpath = os.path.join(ROOT, "config", CFG, "delink", LIB + ".delink.json")
        spath = os.path.join(ROOT, "config", CFG, "splits", LIB + ".json")
    rc = 0
    for t in targets:
        opath = os.path.join(odir, t)
        if not os.path.exists(opath):
            print("sync_names: no object %s (run xi.py build first)" % opath)
            rc = 1
            continue
        print("== " + t)
        rc = run_one(argv, opath, dpath, spath, xi) or rc
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv))
