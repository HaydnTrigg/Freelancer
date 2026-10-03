/*
 * resolve.c - reconstruction of obj\i386\resolve.obj of the Platform SDK's unicows.lib
 * (Microsoft Layer for Unicode, loader side). Not Digital Anvil code. The original
 * object was compiled as C by cl 13.00.9178 (Platform SDK build environment);
 * compiled as C with /Oxs /Gz by cl 13.00.9254 or 13.00.9466 this file gives the
 * same code and data, byte for byte.
 *
 * imeui.dll: 0x67161C0 - 0x67167ED
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>

#include "unicows_loader.h"

typedef struct
{
	const char *	szDLLName;
	HINSTANCE		hinst;
} DLLMAP;

/* m_rgDLLMap[0] is the layer itself, the rest are the system DLLs it wraps. */
DLLMAP m_rgDLLMap[] =
{
	{ "unicows.dll",	NULL },
	{ "kernel32.dll",	NULL },
	{ "user32.dll",		NULL },
	{ "gdi32.dll",		NULL },
	{ "advapi32.dll",	NULL },
	{ "shell32.dll",	NULL },
	{ "comdlg32.dll",	NULL },
	{ "version.dll",	NULL },
	{ "mpr.dll",		NULL },
	{ "rasapi32.dll",	NULL },
	{ "winmm.dll",		NULL },
	{ "winspool.drv",	NULL },
	{ "avicap32.dll",	NULL },
	{ "secur32.dll",	NULL },
	{ "oleacc.dll",		NULL },
	{ "oledlg.dll",		NULL },
	{ "sensapi.dll",	NULL },
	{ "msvfw32.dll",	NULL },
	{ NULL,				NULL }
};

#define GODOT	0	/* m_rgDLLMap index of unicows.dll */
#define ADVAPI	4	/* m_rgDLLMap index of advapi32.dll */

const char c_szReg[] = "SOFTWARE\\Microsoft\\Windows\\CurrentVersion";
const char c_szVal[] = "CommonFilesDir";
const char c_szPath[] = "\\Microsoft Shared\\MSLU\\";

/* Optional replacement of the code that locates and loads unicows.dll. */
HMODULE (__stdcall *_PfnLoadUnicows)(void);

/* 0x67161C0: binary search of an export name table. */
WORD __stdcall GetOrdinal(LPCSTR pszName, int cNames, char *pbBase, DWORD *rgNames, WORD *rgwOrdinals)
{
	int lo = 0;
	int hi = cNames - 1;
	int mid;
	int cmp;

	while (hi >= lo)
	{
		mid = (lo + hi) >> 1;
		cmp = strcmp(pszName, pbBase + rgNames[mid]);

		if (cmp < 0)
			hi = mid - 1;
		else if (cmp > 0)
			lo = mid + 1;
		else
			break;
	}

	if (hi < lo)
		return (WORD)-1;

	return rgwOrdinals[mid];
}

/* 0x671623D: data directory entry of a mapped image. */
void * __stdcall ImageEntryToDataC(char *pbBase, WORD iDirectory, DWORD *pcb)
{
	IMAGE_NT_HEADERS *pnt = (IMAGE_NT_HEADERS *)(pbBase + ((IMAGE_DOS_HEADER *)pbBase)->e_lfanew);

	if (pnt && iDirectory < pnt->OptionalHeader.NumberOfRvaAndSizes)
	{
		DWORD rva = pnt->OptionalHeader.DataDirectory[iDirectory].VirtualAddress;

		if (rva)
		{
			*pcb = pnt->OptionalHeader.DataDirectory[iDirectory].Size;
			return pbBase + rva;
		}
	}

	*pcb = 0;
	return NULL;
}

/* 0x6716277: TRUE if the two strings are the same, case aside. */
BOOL __stdcall strcmpiC(LPCSTR psz1, LPCSTR psz2)
{
	return CompareStringA(MAKELCID(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), SORT_DEFAULT),
						  NORM_IGNORECASE, psz1, -1, psz2, -1) == CSTR_EQUAL;
}

/* 0x671629A */
char * __stdcall strncpyC(char *dest, const char *source, size_t count)
{
	char *start = dest;

	while (count && (*dest++ = *source++))	/* copy string */
		count--;

	if (count)								/* pad out with zeroes */
		while (--count)
			*dest++ = '\0';

	return start;
}

/* 0x67162D9: GetProcAddress by name without calling into kernel32. No forwarders. */
FARPROC __stdcall GetProcAddressInternal(HINSTANCE hinst, LPCSTR pszName)
{
	char *pbBase = (char *)hinst;
	IMAGE_EXPORT_DIRECTORY *ped;
	DWORD cb;
	WORD ordinal;
	char *pfn;

	if (pbBase == NULL || pszName == NULL)
		return NULL;

	ped = (IMAGE_EXPORT_DIRECTORY *)ImageEntryToDataC(pbBase, IMAGE_DIRECTORY_ENTRY_EXPORT, &cb);

	if (ped == NULL)
		return NULL;

	ordinal = GetOrdinal(pszName, ped->NumberOfNames, pbBase,
						 (DWORD *)(pbBase + ped->AddressOfNames),
						 (WORD *)(pbBase + ped->AddressOfNameOrdinals));

	if (ordinal >= ped->NumberOfFunctions)
		return NULL;

	pfn = pbBase + ((DWORD *)(pbBase + ped->AddressOfFunctions))[ordinal];

	/* an address inside the export directory is a forwarder string */
	if (pfn > (char *)ped && pfn < (char *)ped + cb)
		return NULL;

	return (FARPROC)pfn;
}

/* 0x671633D: the drive and directory half of _splitpath(). */
void __stdcall driveandpathC(const char *path, char *drive, char *dir)
{
	const char *p;
	const char *last_slash;
	unsigned len;

	if (strlen(path) >= (_MAX_DRIVE - 2) && *(path + _MAX_DRIVE - 2) == ':')
	{
		if (drive)
		{
			strncpyC(drive, path, _MAX_DRIVE - 1);
			*(drive + _MAX_DRIVE - 1) = '\0';
		}
		path += _MAX_DRIVE - 1;
	}
	else if (drive)
	{
		*drive = '\0';
	}

	for (last_slash = NULL, p = path; *p; p++)
	{
		if (*p == '/' || *p == '\\')
			last_slash = p + 1;
	}

	if (last_slash)
	{
		if (dir)
		{
			len = last_slash - path;
			if (len > _MAX_DIR - 1)
				len = _MAX_DIR - 1;
			strncpyC(dir, path, len);
			*(dir + len) = '\0';
		}
	}
	else if (dir)
	{
		*dir = '\0';
	}
}

/* 0x67163D8: find and load unicows.dll. */
HMODULE __stdcall LoadGodot(void)
{
	HMODULE hinst = NULL;
	char szSystem[MAX_PATH + 1];
	char szWindows[MAX_PATH + 1];
	char szDir[_MAX_DIR];
	char szGodot[MAX_PATH + 1];
	char szPath[MAX_PATH + 1];

	if (_PfnLoadUnicows)
		hinst = _PfnLoadUnicows();

	if (hinst == NULL)
	{
		hinst = LoadLibraryA(m_rgDLLMap[GODOT].szDLLName);

		if (hinst)
		{
			char szDrive[_MAX_DRIVE];

			if (!GetSystemDirectoryA(szSystem, MAX_PATH))
				szSystem[0] = '\0';
			if (!GetWindowsDirectoryA(szWindows, MAX_PATH))
				szWindows[0] = '\0';
			if (!GetModuleFileNameA(hinst, szGodot, MAX_PATH))
				szGodot[0] = '\0';
			if (!GetModuleFileNameA(GetModuleHandleA(NULL), szPath, MAX_PATH))
				szPath[0] = '\0';

			driveandpathC(szPath, szDrive, szDir);
			szPath[strlen(szDrive) + strlen(szDir) + 1] = '\0';

			driveandpathC(szGodot, szDrive, szDir);
			szGodot[strlen(szDrive) + strlen(szDir) + 1] = '\0';

			/* A copy in the Windows or system directory only counts for an application that lives there. */
			if ((!strcmpiC(szWindows, szGodot) && strcmpiC(szWindows, szPath)) ||
				(!strcmpiC(szSystem, szGodot) && strcmpiC(szSystem, szPath)))
			{
				FreeLibrary(hinst);
				hinst = NULL;
			}
		}

		if (hinst == NULL)
		{
			/* <CommonFilesDir>\Microsoft Shared\MSLU\unicows.dll */
			HKEY hkey = NULL;
			HINSTANCE hinstAdvapi = LoadLibraryA("advapi32.dll");

			if (InterlockedExchange((LONG *)&m_rgDLLMap[ADVAPI].hinst, (LONG)hinstAdvapi))
				FreeLibrary(hinstAdvapi);

			if (m_rgDLLMap[ADVAPI].hinst)
			{
				LONG (__stdcall *pfnOpen)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
				LONG (__stdcall *pfnQuery)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);

				pfnOpen = (LONG (__stdcall *)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY))
					GetProcAddressInternal(m_rgDLLMap[ADVAPI].hinst, "RegOpenKeyExA");
				pfnQuery = (LONG (__stdcall *)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD))
					GetProcAddressInternal(m_rgDLLMap[ADVAPI].hinst, "RegQueryValueExA");

				if (pfnOpen && pfnQuery)
				{
					if (pfnOpen(HKEY_LOCAL_MACHINE, c_szReg, 0, KEY_QUERY_VALUE, &hkey) == ERROR_SUCCESS)
					{
						DWORD cb = MAX_PATH;

						szPath[0] = '\0';

						if (pfnQuery(hkey, c_szVal, NULL, NULL, (LPBYTE)szPath, &cb) == ERROR_SUCCESS)
						{
							strcat(szPath, c_szPath);
							strcat(szPath, m_rgDLLMap[GODOT].szDLLName);
							hinst = LoadLibraryA(szPath);
						}

						RegCloseKey(hkey);
					}
				}
			}
		}

	}

	return hinst;
}

/* 0x671669B: called by the stub of an API on its first use: point *ppfn at the function to use from now on. */
void __stdcall ResolveThunk(LPCSTR pszDLL, LPCSTR pszName, FARPROC *ppfn, FARPROC pfnOverride, FARPROC pfnFailure)
{
	static int UniPlatform;			/* 0: not looked at yet, 1: Windows NT, 2: Windows 95/98/ME */
	static HINSTANCE m_hinst;		/* the module this code is linked into */
	FARPROC pfn = NULL;
	HINSTANCE hinst;
	int i;

	if (UniPlatform == 0)
	{
		if (GetVersion() < 0x80000000)
			UniPlatform = 1;
		else
			UniPlatform = 2;
	}

	if (UniPlatform == 1)
	{
		/* Unicode platform: bind straight to the operating system's function. */
		if (m_hinst == NULL)
		{
			MEMORY_BASIC_INFORMATION mbi;

			VirtualQuery(&ResolveThunk, &mbi, sizeof(mbi));
			m_hinst = (HINSTANCE)mbi.AllocationBase;
		}

		for (i = 1; m_rgDLLMap[i].szDLLName; i++)
		{
			if (strcmp(pszDLL, m_rgDLLMap[i].szDLLName) == 0)
			{
				if (m_rgDLLMap[i].hinst == NULL)
				{
					hinst = LoadLibraryA(pszDLL);
					if (InterlockedExchange((LONG *)&m_rgDLLMap[i].hinst, (LONG)hinst))
						FreeLibrary(hinst);
				}

				pfn = GetProcAddressInternal(m_rgDLLMap[i].hinst, pszName);
				break;
			}
		}
	}
	else
	{
		/* The application's own replacement, else the one in unicows.dll. */
		if (pfnOverride)
		{
			pfn = pfnOverride;
		}
		else
		{
			if (m_rgDLLMap[GODOT].hinst == NULL)
			{
				hinst = LoadGodot();
				if (hinst)
				{
					if (InterlockedExchange((LONG *)&m_rgDLLMap[GODOT].hinst, (LONG)hinst))
						FreeLibrary(hinst);
				}
			}

			if (m_rgDLLMap[GODOT].hinst)
				pfn = GetProcAddressInternal(m_rgDLLMap[GODOT].hinst, pszName);
		}
	}

	if (pfn)
		InterlockedExchange((LONG *)ppfn, (LONG)pfn);
	else
		InterlockedExchange((LONG *)ppfn, (LONG)pfnFailure);

	FlushInstructionCache(m_hinst, ppfn, sizeof(FARPROC));
}
