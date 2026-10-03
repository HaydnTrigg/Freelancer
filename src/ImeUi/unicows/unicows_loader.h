/*
 * unicows_loader.h - declarations shared by the reconstructed sources of the
 * unicows.lib members linked into imeui.dll (thunks.c, resolve.c, failure.c).
 * Not Digital Anvil code.
 */
#ifndef UNICOWS_LOADER_H
#define UNICOWS_LOADER_H

#include <windows.h>

/* resolve.c */
FARPROC __stdcall	GetProcAddressInternal(HINSTANCE hinst, LPCSTR pszName);
HMODULE __stdcall	LoadGodot(void);
void __stdcall		ResolveThunk(LPCSTR pszDLL, LPCSTR pszName, FARPROC *ppfn, FARPROC pfnOverride, FARPROC pfnFailure);

/* failure.c */
BOOL __stdcall	GodotFailIsWindowUnicode(HWND hWnd);
HMODULE __stdcall	GodotFailLoadLibraryW(LPCWSTR lpLibFileName);
LPWSTR __stdcall	GodotFaillstrcpynW(LPWSTR lpString1, LPCWSTR lpString2, int iMaxLength);
int __stdcall	GodotFailWideCharToMultiByte(UINT CodePage, DWORD dwFlags, LPCWSTR lpWideCharStr, int cchWideChar, LPSTR lpMultiByteStr, int cbMultiByte, LPCSTR lpDefaultChar, LPBOOL lpUsedDefaultChar);
BOOL __stdcall	GodotFailGetTextExtentPoint32W(HDC hdc, LPCWSTR lpString, int c, LPSIZE lpSize);
BOOL __stdcall	GodotFailGetVersionExW(LPOSVERSIONINFOW lpVersionInformation);
int __cdecl	GodotFailwsprintfW(LPWSTR lpOut, LPCWSTR lpFmt, ...);
int __stdcall	GodotFailLoadStringW(HINSTANCE hInstance, UINT uID, LPWSTR lpBuffer, int nBufferMax);
int __stdcall	GodotFaillstrlenW(LPCWSTR lpString);
BOOL __stdcall	GodotFailGetStringTypeExW(LCID Locale, DWORD dwInfoType, LPCWSTR lpSrcStr, int cchSrc, LPWORD lpCharType);
DWORD __stdcall	GodotFailFormatMessageW(DWORD dwFlags, LPCVOID lpSource, DWORD dwMessageId, DWORD dwLanguageId, LPWSTR lpBuffer, DWORD nSize, va_list *Arguments);
int __stdcall	GodotFailMultiByteToWideChar(UINT CodePage, DWORD dwFlags, LPCSTR lpMultiByteStr, int cbMultiByte, LPWSTR lpWideCharStr, int cchWideChar);
LPWSTR __stdcall	GodotFaillstrcpyW(LPWSTR lpString1, LPCWSTR lpString2);
LPWSTR __stdcall	GodotFaillstrcatW(LPWSTR lpString1, LPCWSTR lpString2);
FARPROC __stdcall	GodotFailGetProcAddress(HMODULE hModule, LPCSTR lpProcName);
LRESULT __stdcall	GodotFailSendMessageW(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

#endif
