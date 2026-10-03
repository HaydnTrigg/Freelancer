/*
 * unicows.c - the loader of Microsoft's unicows.lib (Microsoft Layer for
 * Unicode) that imeui.dll links: 0x6715F70 - 0x6716969. Not Digital Anvil code.
 * One translation unit for the library's thunk, resolve and failure objects.
 */
#include <windows.h>

#include "unicows/thunks.c"		/* 0x6715F70 - 0x67161BF */
#include "unicows/resolve.c"	/* 0x67161C0 - 0x67167ED */
#include "unicows/failure.c"	/* 0x67167EE - 0x6716968 */
