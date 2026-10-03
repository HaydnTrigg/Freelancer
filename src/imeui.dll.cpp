// imeui.dll - IME aware input boxes (Digital Anvil wrapper classes around Microsoft's
// ImeUi library).
//
// This translation unit is everything that was compiled with VC6 SP5 + Processor Pack
// (/O2 /GX, no /G6): three object files of the original DLL, in link order.
//
//   ImeUi/IMEFocus.cpp   0x6711000-0x67120EF  IMEFocus, plus the inline / compiler generated
//                                             members of all exported classes
//   ImeUi/InputBox.cpp   0x67120F0-0x6712F4F  helpers, CInputBoxFont, CCaret, CInputBox, IMEInputBox
//   ImeUi/ImeUi.cpp      0x6712F50-0x6715F6A  Microsoft's ImeUi library (2002 version)
//
// Not part of this unit (separate objects, other compilers): the unicows.lib loader
// (0x6715F70-0x6716969), the import thunks and the C runtime incl. DllMain (0x671696A-end).
//
// The ImeUi library is a UNICODE source (TCHAR == WCHAR, the W APIs come from unicows.lib)
// and the wrapper classes hand WCHAR text to it through CImeUiFont_Base, so UNICODE is
// defined for the whole unit; it has to be in front of the first <windows.h>.
#define UNICODE
#define _UNICODE

#include "ImeUi/IMEFocus.cpp"
#include "ImeUi/InputBox.cpp"
#include "ImeUi/ImeUi.cpp"
