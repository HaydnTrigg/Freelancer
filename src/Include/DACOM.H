#pragma once

#ifndef DACOM_DEC
#define DACOM_DEC __declspec(dllimport)
#endif
#define DACOM_API __stdcall
#define DEFMETHOD(method) virtual GENRESULT DACOM_API method
#define DEFMETHOD_(type, method) virtual type DACOM_API method
#define DACOM_NO_VTABLE __declspec(novtable)
//#define DACOM_MAKE_IID(name, ver) name "__" #ver
#define DA_XSTR(s) DA_STR(s)
#define DA_STR(s) #s
#define DACOM_MAKE_IID(name) DA_XSTR(LIB_MAJOR) "." DA_XSTR(LIB_MINOR) "_" name

// Interface versioning macro
#define MAKE_IID(name,ver) name "__" #ver

#ifndef COMAPI
#define COMAPI __stdcall
#endif

#include "da_heap_utility.h"
#include "FDump.h"
#include "IDAComponent.h"
#include "ICOManager.h"
#include "IProfileParser.h"
#include "TComponent.h"

// extern "C" interface to guarantee static linkage without name-mangling 
extern "C"
{
	// All clients of DACOM (including component objects as well as the
	// application itself) must call DACOM_Acquire() to obtain an instance
	// pointer to the DA Component Manager
	DACOM_DEC ICOManager* __cdecl DACOM_Acquire(void);

	// This allows clients to retrieve the version information about a DLL.
	// The version information is pulled out of the product version resource in the DLL and
	// returned.
	DACOM_DEC GENRESULT __cdecl DACOM_GetDllVersion(const char* dll_name, U32* out_major, U32* out_minor, U32* out_build);

	// This allows clients to retrieve DACOM information before acquiring/initializing
	// DACOM itself.  This loads the version out of the product version resource of the 
	// DACOM.dll that will be/would be/was used when the application calls DACOM_Acquire()
	DACOM_DEC GENRESULT __cdecl DACOM_GetVersion(U32* out_major, U32* out_minor, U32* out_build);
}

namespace DACOM_CRC
{
	DACOM_DEC int __cdecl CompareStringsI(char const* String1, char const* String2);
	DACOM_DEC unsigned long __cdecl GetCRC32(char const* start, char const* end);
	DACOM_DEC unsigned long __cdecl GetCRC32(char const* string);
	DACOM_DEC unsigned long __cdecl GetContinuedCRC32(unsigned long, char);
	DACOM_DEC unsigned long __cdecl GetContinuedCRC32(unsigned long, char const*);
}

namespace LogStream
{
	DACOM_DEC void FlushToDisk(void);
	DACOM_DEC void LogEvent(char const*, float, unsigned long);
	DACOM_DEC void LogNamedEvent(char const*, char const*, unsigned long);
	DACOM_DEC bool Startup(char const*);
	DACOM_DEC void Update(float);
};

//--------------------------------------------------------------------------//
//---------------------Component registration helpers-----------------------//
//--------------------------------------------------------------------------//
//
// Convenience helpers for the common "create a component factory, register it
// with the manager, then later unregister it" pattern every Liberty DLL uses.
//
// 'library_name' identifies the host module in diagnostics; each build target
// sets it through the DACOM_LIBRARY_NAME compile definition (see the CMake
// add_liberty_project macro). 'priority' is required.
//

#ifndef DACOM_LIBRARY_NAME
#define DACOM_LIBRARY_NAME "DACOM"
#endif
