/*
 * failure.c - reconstruction of the sixteen functions imeui.dll uses out of
 * obj\i386\failure.obj of the Platform SDK's unicows.lib (the object has one
 * such function for every API the Microsoft Layer for Unicode wraps).
 * Not Digital Anvil code. The original object was compiled as C by cl 13.00.9178;
 * compiled as C with /Oxs /Gz by cl 13.00.9254 or 13.00.9466 this file gives the
 * same sixteen functions, byte for byte.
 *
 * GodotFail<API> is what the import pointer of <API> is set to when the API can
 * not be resolved (Windows 95/98/ME without unicows.dll, or an API that
 * unicows.dll does not export):
 *	- most just fail with ERROR_CALL_NOT_IMPLEMENTED
 *	- the few "W" functions Windows 95 implements itself are passed on to the
 *	  operating system
 *
 * imeui.dll: 0x67167EE - 0x6716968. The linker folded identical functions
 * (/OPT:ICF): LoadLibraryW and GetVersionExW share 0x671680D, LoadStringW and
 * SendMessageW share 0x6716927.
 */
#include "unicows_loader.h"

/* 0x67167EE */
DWORD __stdcall GodotFailFormatMessageW(DWORD dwFlags, LPCVOID lpSource, DWORD dwMessageId, DWORD dwLanguageId,
										LPWSTR lpBuffer, DWORD nSize, va_list *Arguments)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return 0;
}

/* 0x67167FB */
FARPROC __stdcall GodotFailGetProcAddress(HMODULE hModule, LPCSTR lpProcName)
{
	return GetProcAddressInternal(hModule, lpProcName);
}

/* 0x6716800 */
BOOL __stdcall GodotFailGetStringTypeExW(LCID Locale, DWORD dwInfoType, LPCWSTR lpSrcStr, int cchSrc, LPWORD lpCharType)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return FALSE;
}

/* 0x671680D */
HMODULE __stdcall GodotFailLoadLibraryW(LPCWSTR lpLibFileName)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return NULL;
}

/* 0x671680D (folded) */
BOOL __stdcall GodotFailGetVersionExW(LPOSVERSIONINFOW lpVersionInformation)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return FALSE;
}

/* 0x671681A */
LPWSTR __stdcall GodotFaillstrcatW(LPWSTR lpString1, LPCWSTR lpString2)
{
	LPWSTR (__stdcall *pfn)(LPWSTR, LPCWSTR);

	pfn = (LPWSTR (__stdcall *)(LPWSTR, LPCWSTR))GetProcAddressInternal(GetModuleHandleA("kernel32.dll"), "lstrcatW");
	if (pfn)
		return pfn(lpString1, lpString2);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return NULL;
}

/* 0x6716843 */
LPWSTR __stdcall GodotFaillstrcpyW(LPWSTR lpString1, LPCWSTR lpString2)
{
	LPWSTR (__stdcall *pfn)(LPWSTR, LPCWSTR);

	pfn = (LPWSTR (__stdcall *)(LPWSTR, LPCWSTR))GetProcAddressInternal(GetModuleHandleA("kernel32.dll"), "lstrcpyW");
	if (pfn)
		return pfn(lpString1, lpString2);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return NULL;
}

/* 0x671686C */
LPWSTR __stdcall GodotFaillstrcpynW(LPWSTR lpString1, LPCWSTR lpString2, int iMaxLength)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return NULL;
}

/* 0x6716879 */
int __stdcall GodotFaillstrlenW(LPCWSTR lpString)
{
	int (__stdcall *pfn)(LPCWSTR);

	pfn = (int (__stdcall *)(LPCWSTR))GetProcAddressInternal(GetModuleHandleA("kernel32.dll"), "lstrlenW");
	if (pfn)
		return pfn(lpString);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return 0;
}

/* 0x67168A2 */
int __stdcall GodotFailMultiByteToWideChar(UINT CodePage, DWORD dwFlags, LPCSTR lpMultiByteStr, int cbMultiByte,
										   LPWSTR lpWideCharStr, int cchWideChar)
{
	int (__stdcall *pfn)(UINT, DWORD, LPCSTR, int, LPWSTR, int);

	pfn = (int (__stdcall *)(UINT, DWORD, LPCSTR, int, LPWSTR, int))
		GetProcAddressInternal(GetModuleHandleA("kernel32.dll"), "MultiByteToWideChar");
	if (pfn)
		return pfn(CodePage, dwFlags, lpMultiByteStr, cbMultiByte, lpWideCharStr, cchWideChar);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return 0;
}

/* 0x67168D0 */
int __stdcall GodotFailWideCharToMultiByte(UINT CodePage, DWORD dwFlags, LPCWSTR lpWideCharStr, int cchWideChar,
										   LPSTR lpMultiByteStr, int cbMultiByte, LPCSTR lpDefaultChar,
										   LPBOOL lpUsedDefaultChar)
{
	int (__stdcall *pfn)(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, LPBOOL);

	pfn = (int (__stdcall *)(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, LPBOOL))
		GetProcAddressInternal(GetModuleHandleA("kernel32.dll"), "WideCharToMultiByte");
	if (pfn)
		return pfn(CodePage, dwFlags, lpWideCharStr, cchWideChar, lpMultiByteStr, cbMultiByte, lpDefaultChar,
				   lpUsedDefaultChar);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return 0;
}

/* 0x67168FE */
BOOL __stdcall GodotFailIsWindowUnicode(HWND hWnd)
{
	BOOL (__stdcall *pfn)(HWND);

	pfn = (BOOL (__stdcall *)(HWND))GetProcAddressInternal(GetModuleHandleA("user32.dll"), "IsWindowUnicode");
	if (pfn)
		return pfn(hWnd);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return FALSE;
}

/* 0x6716927 */
int __stdcall GodotFailLoadStringW(HINSTANCE hInstance, UINT uID, LPWSTR lpBuffer, int nBufferMax)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return 0;
}

/* 0x6716927 (folded) */
LRESULT __stdcall GodotFailSendMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return 0;
}

/* 0x6716934 */
int __cdecl GodotFailwsprintfW(LPWSTR lpOut, LPCWSTR lpFmt, ...)
{
	SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
	return -1;
}

/* 0x6716940 */
BOOL __stdcall GodotFailGetTextExtentPoint32W(HDC hdc, LPCWSTR lpString, int c, LPSIZE lpSize)
{
	BOOL (__stdcall *pfn)(HDC, LPCWSTR, int, LPSIZE);

	pfn = (BOOL (__stdcall *)(HDC, LPCWSTR, int, LPSIZE))
		GetProcAddressInternal(GetModuleHandleA("gdi32.dll"), "GetTextExtentPoint32W");
	if (pfn)
		return pfn(hdc, lpString, c, lpSize);

	SetLastError(ERROR_PROC_NOT_FOUND);
	return FALSE;
}
