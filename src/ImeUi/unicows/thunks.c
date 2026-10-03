/*
 * thunks.c - reconstruction of the sixteen obj\i386\thunk_<dll>_<API>.obj members
 * of the Platform SDK's unicows.lib that imeui.dll links (the library has one
 * such object for every API the Microsoft Layer for Unicode wraps; here they
 * are one file). Not Digital Anvil code. The original objects were compiled as C
 * by cl 13.00.9178; compiled as C with /Oxs /Gz by cl 13.00.9254 or 13.00.9466
 * this file gives the same code and data, byte for byte.
 *
 * For an API <API> of <dll>.dll an object holds
 *	_<dll>_<API>_Ptr		the pointer every call of the API goes through; an alias
 *							object (alias_<dll>_<API>.obj) makes __imp__<API>@N
 *							another name of it. Starts out pointing at the thunk.
 *	_<dll>_<API>_Thunk@0	first call: has ResolveThunk() replace the pointer by
 *							the function to use, then jumps there
 *	_DirectCall_<API>@0		jump through the pointer for callers that did not
 *							declare the API __declspec(dllimport). imeui.dll has no
 *							such caller, so the linker dropped these; they are only
 *							compiled with UNICOWS_LIB_BUILD (to compare against the
 *							library's objects).
 *	_Unicows_<API>			optional application supplied replacement (common symbol)
 *
 * imeui.dll: 0x6715F70 - 0x67161BF (code), 0x6719350 - 0x671938F (pointers, sorted
 * by section name .data$_<dll>_<API>), 0x671CFF4 - 0x671D033 (Unicows_<API>).
 */
#include "unicows_loader.h"

#ifdef UNICOWS_LIB_BUILD
#define UNICOWS_DIRECTCALL(dll, api) \
	__declspec(naked) void __stdcall DirectCall_##api(void) \
	{ \
		{ __asm jmp dword ptr [dll##_##api##_Ptr] } \
	}
#else
#define UNICOWS_DIRECTCALL(dll, api)
#endif

#define UNICOWS_THUNK(dll, api) \
	__declspec(naked) void __stdcall dll##_##api##_Thunk(void) \
	{ \
		ResolveThunk(#dll ".dll", #api, &dll##_##api##_Ptr, Unicows_##api, (FARPROC)GodotFail##api); \
		{ __asm jmp dword ptr [dll##_##api##_Ptr] } \
	} \
	UNICOWS_DIRECTCALL(dll, api)

/* 0x6715F70 */
FARPROC Unicows_IsWindowUnicode;
void __stdcall user32_IsWindowUnicode_Thunk(void);
#pragma data_seg(".data$_user32_IsWindowUnicode")
FARPROC user32_IsWindowUnicode_Ptr = (FARPROC)user32_IsWindowUnicode_Thunk;
#pragma data_seg()
UNICOWS_THUNK(user32, IsWindowUnicode)

/* 0x6715F95 */
FARPROC Unicows_LoadLibraryW;
void __stdcall kernel32_LoadLibraryW_Thunk(void);
#pragma data_seg(".data$_kernel32_LoadLibraryW")
FARPROC kernel32_LoadLibraryW_Ptr = (FARPROC)kernel32_LoadLibraryW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, LoadLibraryW)

/* 0x6715FBA */
FARPROC Unicows_lstrcpynW;
void __stdcall kernel32_lstrcpynW_Thunk(void);
#pragma data_seg(".data$_kernel32_lstrcpynW")
FARPROC kernel32_lstrcpynW_Ptr = (FARPROC)kernel32_lstrcpynW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, lstrcpynW)

/* 0x6715FDF */
FARPROC Unicows_WideCharToMultiByte;
void __stdcall kernel32_WideCharToMultiByte_Thunk(void);
#pragma data_seg(".data$_kernel32_WideCharToMultiByte")
FARPROC kernel32_WideCharToMultiByte_Ptr = (FARPROC)kernel32_WideCharToMultiByte_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, WideCharToMultiByte)

/* 0x6716004 */
FARPROC Unicows_GetTextExtentPoint32W;
void __stdcall gdi32_GetTextExtentPoint32W_Thunk(void);
#pragma data_seg(".data$_gdi32_GetTextExtentPoint32W")
FARPROC gdi32_GetTextExtentPoint32W_Ptr = (FARPROC)gdi32_GetTextExtentPoint32W_Thunk;
#pragma data_seg()
UNICOWS_THUNK(gdi32, GetTextExtentPoint32W)

/* 0x6716029 */
FARPROC Unicows_GetVersionExW;
void __stdcall kernel32_GetVersionExW_Thunk(void);
#pragma data_seg(".data$_kernel32_GetVersionExW")
FARPROC kernel32_GetVersionExW_Ptr = (FARPROC)kernel32_GetVersionExW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, GetVersionExW)

/* 0x671604E */
FARPROC Unicows_wsprintfW;
void __stdcall user32_wsprintfW_Thunk(void);
#pragma data_seg(".data$_user32_wsprintfW")
FARPROC user32_wsprintfW_Ptr = (FARPROC)user32_wsprintfW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(user32, wsprintfW)

/* 0x6716073 */
FARPROC Unicows_LoadStringW;
void __stdcall user32_LoadStringW_Thunk(void);
#pragma data_seg(".data$_user32_LoadStringW")
FARPROC user32_LoadStringW_Ptr = (FARPROC)user32_LoadStringW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(user32, LoadStringW)

/* 0x6716098 */
FARPROC Unicows_lstrlenW;
void __stdcall kernel32_lstrlenW_Thunk(void);
#pragma data_seg(".data$_kernel32_lstrlenW")
FARPROC kernel32_lstrlenW_Ptr = (FARPROC)kernel32_lstrlenW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, lstrlenW)

/* 0x67160BD */
FARPROC Unicows_GetStringTypeExW;
void __stdcall kernel32_GetStringTypeExW_Thunk(void);
#pragma data_seg(".data$_kernel32_GetStringTypeExW")
FARPROC kernel32_GetStringTypeExW_Ptr = (FARPROC)kernel32_GetStringTypeExW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, GetStringTypeExW)

/* 0x67160E2 */
FARPROC Unicows_FormatMessageW;
void __stdcall kernel32_FormatMessageW_Thunk(void);
#pragma data_seg(".data$_kernel32_FormatMessageW")
FARPROC kernel32_FormatMessageW_Ptr = (FARPROC)kernel32_FormatMessageW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, FormatMessageW)

/* 0x6716107 */
FARPROC Unicows_MultiByteToWideChar;
void __stdcall kernel32_MultiByteToWideChar_Thunk(void);
#pragma data_seg(".data$_kernel32_MultiByteToWideChar")
FARPROC kernel32_MultiByteToWideChar_Ptr = (FARPROC)kernel32_MultiByteToWideChar_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, MultiByteToWideChar)

/* 0x671612C */
FARPROC Unicows_lstrcpyW;
void __stdcall kernel32_lstrcpyW_Thunk(void);
#pragma data_seg(".data$_kernel32_lstrcpyW")
FARPROC kernel32_lstrcpyW_Ptr = (FARPROC)kernel32_lstrcpyW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, lstrcpyW)

/* 0x6716151 */
FARPROC Unicows_lstrcatW;
void __stdcall kernel32_lstrcatW_Thunk(void);
#pragma data_seg(".data$_kernel32_lstrcatW")
FARPROC kernel32_lstrcatW_Ptr = (FARPROC)kernel32_lstrcatW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, lstrcatW)

/* 0x6716176 */
FARPROC Unicows_GetProcAddress;
void __stdcall kernel32_GetProcAddress_Thunk(void);
#pragma data_seg(".data$_kernel32_GetProcAddress")
FARPROC kernel32_GetProcAddress_Ptr = (FARPROC)kernel32_GetProcAddress_Thunk;
#pragma data_seg()
UNICOWS_THUNK(kernel32, GetProcAddress)

/* 0x671619B */
FARPROC Unicows_SendMessageW;
void __stdcall user32_SendMessageW_Thunk(void);
#pragma data_seg(".data$_user32_SendMessageW")
FARPROC user32_SendMessageW_Ptr = (FARPROC)user32_SendMessageW_Thunk;
#pragma data_seg()
UNICOWS_THUNK(user32, SendMessageW)
