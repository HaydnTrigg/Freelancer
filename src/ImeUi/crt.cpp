//
// imeui.dll - C runtime and import thunks (0x671696A - 0x6716C9F).
//
// None of this is Digital Anvil code. It is what the linker took out of the
// Platform SDK import libraries (version.lib, imm32.lib) and out of the
// MSVC 6.0 msvcprt.lib / msvcrt.lib to complete the DLL, reproduced here so
// that the tail of .text has a counterpart:
//
//	- the jump thunks of the version.dll / imm32.dll functions (the SDK headers
//	  declare those without __declspec(dllimport))
//	- operator delete (delop.cpp of the C++ library; msvcprt.lib is searched
//	  before msvcrt.lib, which is why operator delete is this small function
//	  while operator new is imported from msvcrt.dll)
//	- the jump thunks of the msvcrt.dll functions that are called without
//	  __declspec(dllimport): operator new, _purecall, __CxxFrameHandler, free,
//	  _ftol, _except_handler3, terminate, _initterm
//	- the EH vector destructor iterator (ehvecdtr.cpp)
//	- _alloca_probe / _chkstk, the stack probe (chkstk.asm)
//	- _CRT_INIT and _DllMainCRTStartup, the DLL entry point (crtdll.c)
//	- DllMain: this DLL has none of its own, it is the dummy of dllmain.c
//
// The thunks and _alloca_probe are assembly in the original, hence the naked
// functions. The library members (delop_s.obj, ehvecdtr.obj, chkstk.obj,
// crtdll.obj, dllmain.obj) were compiled for size by the stock VC6 compiler,
// not by the Processor Pack compiler the rest of the DLL was built with. This
// file is therefore an object of its own: build/msvc6.0, /O1, and /d1Binl (the
// switch the C runtime itself is built with; it makes __thiscall a keyword,
// which the eh vector destructor iterator needs).
//

#include <windows.h>
#include <imm.h>
#include <stdlib.h>


extern "C"
{

typedef void (__cdecl *_PVFV)(void);

// Import address table entries. The decorated names of the __stdcall and C++
// imports (__imp__ImmIsIME@4, __imp_??2@YAPAXI@Z, ...) can not be spelled in
// source, so those go by a made up name.
extern void *	_imp__VerQueryValueA;
extern void *	_imp__GetFileVersionInfoA;
extern void *	_imp__GetFileVersionInfoSizeA;
extern void *	_imp__ImmIsIME;
extern void *	_imp__ImmReleaseContext;
extern void *	_imp__ImmGetContext;
extern void *	_imp__ImmGetConversionStatus;
extern void *	_imp__ImmAssociateContext;
extern void *	_imp__ImmGetCandidateListA;
extern void *	_imp__ImmGetCandidateListW;
extern void *	_imp__ImmGetCompositionStringW;
extern void *	_imp__ImmGetCompositionStringA;
extern void *	_imp__ImmGetIMEFileNameA;
extern void *	_imp__ImmGetVirtualKey;
extern void *	_imp__ImmNotifyIME;
extern void *	_imp__ImmGetOpenStatus;
extern void *	_imp__ImmGetDefaultIMEWnd;

extern void *	(__cdecl *_imp__operator_new)(size_t);
extern int		(__cdecl *_imp___purecall)(void);
extern void		(__cdecl *_imp____CxxFrameHandler)(void);
extern void		(__cdecl *_imp__free)(void *);
extern void		(__cdecl *_imp___ftol)(void);
extern void		(__cdecl *_imp___except_handler3)(void);
extern void		(__cdecl *_imp__terminate)(void);
extern void		(__cdecl *_imp___initterm)(_PVFV *, _PVFV *);
extern int *	_imp___adjust_fdiv;

void __cdecl	_alloca_probe(void);
int __cdecl		_purecall(void);
void __cdecl	__CxxFrameHandler(void);
void __cdecl	_ftol(void);
void __cdecl	_except_handler3(void);
void __cdecl	_initterm(_PVFV *, _PVFV *);

}

// The library objects of the C++ runtime were compiled without _DLL: their calls
// of free() and terminate() go through the jump thunk instead of through the
// import address table like everywhere else in this file. This is that free().
namespace crt
{
	extern "C" void __cdecl free(void *);
}

__declspec(noreturn) void __cdecl	terminate(void);

extern "C"
{

// version.lib

// 0x671696A
__declspec(naked) BOOL APIENTRY VerQueryValueA(const LPVOID, LPSTR, LPVOID *, PUINT)
{
	__asm	jmp		dword ptr [_imp__VerQueryValueA]
}

// 0x6716970
__declspec(naked) BOOL APIENTRY GetFileVersionInfoA(LPSTR, DWORD, DWORD, LPVOID)
{
	__asm	jmp		dword ptr [_imp__GetFileVersionInfoA]
}

// 0x6716976
__declspec(naked) DWORD APIENTRY GetFileVersionInfoSizeA(LPSTR, LPDWORD)
{
	__asm	jmp		dword ptr [_imp__GetFileVersionInfoSizeA]
}

// imm32.lib

// 0x671697C
__declspec(naked) BOOL WINAPI ImmIsIME(HKL)
{
	__asm	jmp		dword ptr [_imp__ImmIsIME]
}

// 0x6716982
__declspec(naked) BOOL WINAPI ImmReleaseContext(HWND, HIMC)
{
	__asm	jmp		dword ptr [_imp__ImmReleaseContext]
}

// 0x6716988
__declspec(naked) HIMC WINAPI ImmGetContext(HWND)
{
	__asm	jmp		dword ptr [_imp__ImmGetContext]
}

// 0x671698E
__declspec(naked) BOOL WINAPI ImmGetConversionStatus(HIMC, LPDWORD, LPDWORD)
{
	__asm	jmp		dword ptr [_imp__ImmGetConversionStatus]
}

// 0x6716994
__declspec(naked) HIMC WINAPI ImmAssociateContext(HWND, HIMC)
{
	__asm	jmp		dword ptr [_imp__ImmAssociateContext]
}

// 0x671699A
__declspec(naked) DWORD WINAPI ImmGetCandidateListA(HIMC, DWORD, LPCANDIDATELIST, DWORD)
{
	__asm	jmp		dword ptr [_imp__ImmGetCandidateListA]
}

// 0x67169A0
__declspec(naked) DWORD WINAPI ImmGetCandidateListW(HIMC, DWORD, LPCANDIDATELIST, DWORD)
{
	__asm	jmp		dword ptr [_imp__ImmGetCandidateListW]
}

// 0x67169A6
__declspec(naked) LONG WINAPI ImmGetCompositionStringW(HIMC, DWORD, LPVOID, DWORD)
{
	__asm	jmp		dword ptr [_imp__ImmGetCompositionStringW]
}

// 0x67169AC
__declspec(naked) LONG WINAPI ImmGetCompositionStringA(HIMC, DWORD, LPVOID, DWORD)
{
	__asm	jmp		dword ptr [_imp__ImmGetCompositionStringA]
}

// 0x67169B2
__declspec(naked) UINT WINAPI ImmGetIMEFileNameA(HKL, LPSTR, UINT)
{
	__asm	jmp		dword ptr [_imp__ImmGetIMEFileNameA]
}

// 0x67169B8
__declspec(naked) UINT WINAPI ImmGetVirtualKey(HWND)
{
	__asm	jmp		dword ptr [_imp__ImmGetVirtualKey]
}

// 0x67169BE
__declspec(naked) BOOL WINAPI ImmNotifyIME(HIMC, DWORD, DWORD, DWORD)
{
	__asm	jmp		dword ptr [_imp__ImmNotifyIME]
}

// 0x67169C4
__declspec(naked) BOOL WINAPI ImmGetOpenStatus(HIMC)
{
	__asm	jmp		dword ptr [_imp__ImmGetOpenStatus]
}

// 0x67169CA
__declspec(naked) HWND WINAPI ImmGetDefaultIMEWnd(HWND)
{
	__asm	jmp		dword ptr [_imp__ImmGetDefaultIMEWnd]
}

}

// The library sources were compiled for size (/O1, which also means no inline expansion of
// functions that were not declared inline); this is the closest this translation unit can get
// to that.

// 0x67169D0
// delop -- operator delete(void *) REPLACEABLE
void __cdecl operator delete(void *p)
{	// free an allocated object
	crt::free(p);
}


// 0x67169DC
__declspec(naked) void * __cdecl operator new(size_t)
{
	__asm	jmp		dword ptr [_imp__operator_new]
}

// 0x67169E2
__declspec(naked) int __cdecl _purecall(void)
{
	__asm	jmp		dword ptr [_imp___purecall]
}

// 0x67169E8
__declspec(naked) void __cdecl __CxxFrameHandler(void)
{
	__asm	jmp		dword ptr [_imp____CxxFrameHandler]
}

// 0x67169F0
namespace crt
{
	extern "C" __declspec(naked) void __cdecl free(void *)
	{
		__asm	jmp		dword ptr [_imp__free]
	}
}

// ehvecdtr.cxx - EH-aware version of destructor iterator helper function
//
// These functions are called when constructing and destructing arrays of
// objects. Their purpose is to assure that constructed elements get
// destructed if the constructor for one of the elements throws.
//
// Must be compiled using "-d1Binl" to be able to specify __thiscall
// at the user level (and for __ehvec_dtor to become the compiler's
// `eh vector destructor iterator', ??_M).

#ifndef IMEUI_NO_EHVECDTR

#define EH_EXCEPTION_NUMBER	('msc' | 0xE0000000)	// The NT Exception # that we use

#define CALLTYPE __thiscall


void __stdcall __ArrayUnwind(
	void*		ptr,				// Pointer to array to destruct
	size_t		size,				// Size of each element (including padding)
	int			count,				// Number of elements in the array
	void(CALLTYPE *pDtor)(void*)	// The destructor to call
);

// 0x67169F6
void __stdcall __ehvec_dtor(
	void*		ptr,				// Pointer to array to destruct
	size_t		size,				// Size of each element (including padding)
	int			count,				// Number of elements in the array
	void(CALLTYPE *pDtor)(void*)	// The destructor to call
){
	int success = 0;

	// Advance pointer past end of array
	ptr = (char*)ptr + size*count;

	__try
	{
		// Destruct elements
		while ( --count >= 0 )
		{
			ptr = (char*)ptr - size;
			(*pDtor)(ptr);
		}
		success = 1;
	}
	__finally
	{
		if (!success)
			__ArrayUnwind(ptr, size, count, pDtor);
	}
}

// 0x6716AD4
static int ArrayUnwindFilter(EXCEPTION_POINTERS* pExPtrs)
{
	EXCEPTION_RECORD *pExcept = pExPtrs->ExceptionRecord;

	switch(pExcept->ExceptionCode)
	{
		case EH_EXCEPTION_NUMBER:
			terminate();
		default:
			return EXCEPTION_CONTINUE_SEARCH;
	}
}

// 0x6716A76
void __stdcall __ArrayUnwind(
	void*		ptr,				// Pointer to array to destruct
	size_t		size,				// Size of each element (including padding)
	int			count,				// Number of elements in the array
	void(CALLTYPE *pDtor)(void*)	// The destructor to call
){
	// 'unwind' rest of array

	__try
	{
		while ( --count >= 0 )
		{
			ptr = (char*) ptr - size;
			(*pDtor)(ptr);
		}
	}
	__except( ArrayUnwindFilter(GetExceptionInformation()) )
	{
	}
}


#endif

#define _PAGESIZE_	0x1000

// 0x6716AF0
// _alloca_probe, _chkstk - check stack upon procedure entry
// entry: eax = size of the local frame, exit: esp = new stack pointer.
__declspec(naked) void __cdecl _alloca_probe(void)
{
	__asm
	{
		push	ecx						; save ecx
		cmp		eax, _PAGESIZE_			; more than one page requested?
		lea		ecx, [esp] + 8			; compute new stack pointer in ecx, correct for return address and saved ecx
		jb		short lastpage			; no

probepages:
		sub		ecx, _PAGESIZE_			; yes, move down a page
		sub		eax, _PAGESIZE_			; adjust request and...
		test	dword ptr [ecx], eax	; ...probe it
		cmp		eax, _PAGESIZE_			; more than one page requested?
		jae		short probepages		; yes

lastpage:
		sub		ecx, eax				; move stack down by eax
		mov		eax, esp				; save current tos and do a...
		test	dword ptr [ecx], eax	; ...probe in case a page was crossed
		mov		esp, ecx				; set the new stack pointer
		mov		ecx, dword ptr [eax]	; recover ecx
		mov		eax, dword ptr [eax + 4]	; recover return address
		push	eax						; prepare return address
		ret
	}
}

// 0x6716B20
__declspec(naked) void __cdecl _ftol(void)
{
	__asm	jmp		dword ptr [_imp___ftol]
}

extern "C"
{

// pointers to the initialization section of the C++ initializers
extern _PVFV	__xc_a[], __xc_z[];

// flag set iff _CRT_INIT was called with DLL_PROCESS_ATTACH
static int		__proc_attached = 0;

// local copy of the Pentium FDIV adjustment flag
extern int		_adjust_fdiv;

// Beginning and end of the table of function pointers manipulated by _onexit()/atexit().
// Pointing them at a malloc-ed block marks this module as a DLL.
extern _PVFV	*__onexitbegin;
extern _PVFV	*__onexitend;

// Optional hook that sees every notification before (attach) / after (detach) the runtime does.
BOOL (WINAPI *_pRawDllMain)(HANDLE, DWORD, LPVOID);

BOOL WINAPI	_CRT_INIT(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved);
BOOL WINAPI	_DllMainCRTStartup(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved);
BOOL WINAPI	DllMain(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved);

}


// 0x6716B26
// C++ initialization / termination of the DLL.
BOOL WINAPI _CRT_INIT(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved)
{
	// A process detach must have been preceded by a (successful) process attach.
	if ( dwReason == DLL_PROCESS_DETACH ) {
		if ( __proc_attached > 0 )
			__proc_attached--;
		else
			return FALSE;
	}

	// Set the local copy of the Pentium FDIV adjustment flag
	_adjust_fdiv = * _imp___adjust_fdiv;

	if ( dwReason == DLL_PROCESS_ATTACH ) {

		// create the onexit table. Failing that fails the load of the DLL.
		if ( (__onexitbegin = (_PVFV *)malloc(32 * sizeof(_PVFV))) == NULL )
			return FALSE;

		*(__onexitbegin) = (_PVFV) NULL;

		__onexitend = __onexitbegin;

		// Invoke C++ constructors
		_initterm(__xc_a,__xc_z);

		__proc_attached++;

	}
	else if ( dwReason == DLL_PROCESS_DETACH ) {

		// do the _onexit/atexit() terminators, last one first
		if (__onexitbegin) {
			_PVFV * pfend = __onexitend;

			while ( -- pfend >= __onexitbegin )
				// call thru the table entries that are not NULL
				if ( *pfend != NULL )
					(**pfend)();

			free(__onexitbegin);

			__onexitbegin = NULL;
		}
	}

	return TRUE;
}

// 0x6716BD1
// Entry point of the DLL: runs the C runtime initialization around the user's DllMain.
BOOL WINAPI _DllMainCRTStartup(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved)
{
	BOOL retcode = TRUE;

	// A process detach must have been preceded by a process attach.
	if ( (dwReason == DLL_PROCESS_DETACH) && (__proc_attached == 0) )
		return FALSE;

	if ( dwReason == DLL_PROCESS_ATTACH || dwReason == DLL_THREAD_ATTACH )
	{
		if ( _pRawDllMain )
			retcode = (*_pRawDllMain)(hDllHandle, dwReason, lpreserved);

		if ( retcode )
			retcode = _CRT_INIT(hDllHandle, dwReason, lpreserved);

		if ( !retcode )
			return FALSE;
	}

	retcode = DllMain(hDllHandle, dwReason, lpreserved);

	// DllMain refused the process attach: clean up the runtime again by imitating a
	// process detach (this also clears __proc_attached, so the real one does nothing).
	if ( (dwReason == DLL_PROCESS_ATTACH) && !retcode )
		_CRT_INIT(hDllHandle, DLL_PROCESS_DETACH, lpreserved);

	if ( (dwReason == DLL_PROCESS_DETACH) ||
		 (dwReason == DLL_THREAD_DETACH) )
	{
		if ( _CRT_INIT(hDllHandle, dwReason, lpreserved) == FALSE )
			retcode = FALSE ;

		if ( retcode && _pRawDllMain )
			retcode = (*_pRawDllMain)(hDllHandle, dwReason, lpreserved);
	}

	return retcode ;
}


// 0x6716C6E
__declspec(naked) void __cdecl _except_handler3(void)
{
	__asm	jmp		dword ptr [_imp___except_handler3]
}

// 0x6716C74
__declspec(naked) void __cdecl terminate(void)
{
	__asm	jmp		dword ptr [_imp__terminate]
}

// 0x6716C7A
__declspec(naked) void __cdecl _initterm(_PVFV *, _PVFV *)
{
	__asm	jmp		dword ptr [_imp___initterm]
}


// 0x6716C80
// dllmain.c - Dummy DllMain for user DLLs that have no notification handler
//
// The routine DllMain is always called by _DllMainCRTStartup. If the user does
// not provide a routine named DllMain, this one gets linked in so that
// _DllMainCRTStartup has something to call. The runtime does not need per-thread
// notifications, so if the user is ignoring them (default DllMain and
// _pRawDllMain == NULL), just turn them off.
BOOL WINAPI DllMain(HANDLE hDllHandle, DWORD dwReason, LPVOID lpreserved)
{
	if ( dwReason == DLL_PROCESS_ATTACH && ! _pRawDllMain )
		DisableThreadLibraryCalls((HMODULE)hDllHandle);

	return TRUE ;
}

