//--------------------------------------------------------------------------------------
// File: ImeUi.cpp
//
// imeui.dll - Microsoft's ImeUi library (2002 version), third object file: 0x6712F50-0x6715F6A
//
// Template: build/tmp/imeui/ref/ImeUi.cpp (later DXUT version).
// - C++ (dynamic initialiser pair for g_pszIndicatior at 0x6712F50 / 0x6712F60), all
//   functions __cdecl.
// - UNICODE build: TCHAR == WCHAR, lstrlen/lstrcpy/lstrcat are the W versions; these and
//   GetProcAddress / MultiByteToWideChar / WideCharToMultiByte / SendMessageW /
//   IsWindowUnicode come from unicows.lib (their __imp__ pointers live in .data at
//   0x6719350..0x671938F).
// - Compiler: VC6 SP5 + Processor Pack, /O2 (no /G6, no /Ob2, frame pointer omitted).
// - The Imm* functions of imm.h and the version.dll functions are not
//   __declspec(dllimport) in the VC6 headers, so they are called through the import
//   thunks (_ImmGetContext@4, ...).
// - Source order equals address order; the static helpers sit behind their first caller.
//--------------------------------------------------------------------------------------
#if !defined(UNICODE) || !defined(_UNICODE)
#error ImeUi.cpp is a UNICODE source: define UNICODE and _UNICODE before the first <windows.h>
#endif

#include <windows.h>
#include <imm.h>
#include <malloc.h>
#include <math.h>
#include <objbase.h>
#include "ImeUi.h"
#include "LangBarMgr.h"	// ITfLangBarMgr, TF_SFT_*, CLSID_TF_LangBarMgr, IID_ITfLangBarMgr (msctf.h is not part of the VC6 headers)

#define MAX_CANDIDATE_LENGTH 256
#define COUNTOF(a) ( sizeof( a ) / sizeof( ( a )[0] ) )
#define POSITION_UNINITIALIZED	((DWORD)-1)

#define LANG_CHT	MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL)
#define LANG_CHS	MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)

#define MAKEIMEVERSION(major,minor) ( (DWORD)( ( (BYTE)( major ) << 24 ) | ( (BYTE)( minor ) << 16 ) ) )
#define IMEID_VER(dwId)		( ( dwId ) & 0xffff0000 )
#define IMEID_LANG(dwId)	( ( dwId ) & 0x0000ffff )

#define _CHT_HKL_DAYI				( (HKL)0xE0060404 )	// DaYi
#define _CHT_HKL_NEW_PHONETIC		( (HKL)0xE0080404 )	// New Phonetic
#define _CHT_HKL_NEW_CHANG_JIE		( (HKL)0xE0090404 )	// New Chang Jie
#define _CHT_HKL_NEW_QUICK			( (HKL)0xE00A0404 )	// New Quick
#define _CHT_HKL_HK_CANTONESE		( (HKL)0xE00B0404 )	// Hong Kong Cantonese
#define _CHT_IMEFILENAME	"TINTLGNT.IME"	// New Phonetic
#define _CHT_IMEFILENAME2	"CINTLGNT.IME"	// New Chang Jie
#define _CHT_IMEFILENAME3	"MSTCIPHA.IME"	// Phonetic 5.1
#define IMEID_CHT_VER42 ( LANG_CHT | MAKEIMEVERSION( 4, 2 ) )	// New(Phonetic/ChanJie)IME98  : 4.2.x.x // Win98
#define IMEID_CHT_VER43 ( LANG_CHT | MAKEIMEVERSION( 4, 3 ) )	// New(Phonetic/ChanJie)IME98a : 4.3.x.x // Win2k
#define IMEID_CHT_VER44 ( LANG_CHT | MAKEIMEVERSION( 4, 4 ) )	// New ChanJie IME98b          : 4.4.x.x // WinXP
#define IMEID_CHT_VER50 ( LANG_CHT | MAKEIMEVERSION( 5, 0 ) )	// New(Phonetic/ChanJie)IME5.0 : 5.0.x.x // WinME
#define IMEID_CHT_VER51 ( LANG_CHT | MAKEIMEVERSION( 5, 1 ) )	// New(Phonetic/ChanJie)IME5.1 : 5.1.x.x // IME2002(w/OfficeXP)
#define IMEID_CHT_VER52 ( LANG_CHT | MAKEIMEVERSION( 5, 2 ) )	// New(Phonetic/ChanJie)IME5.2 : 5.2.x.x // IME2002a(w/WinXP)
#define IMEID_CHT_VER60 ( LANG_CHT | MAKEIMEVERSION( 6, 0 ) )	// New(Phonetic/ChanJie)IME6.0 : 6.0.x.x // New IME 6.0(web download)

#define _CHS_HKL		( (HKL)0xE00E0804 )	// MSPY
#define _CHS_IMEFILENAME	"PINTLGNT.IME"	// MSPY1.5/2/3
#define _CHS_IMEFILENAME2	"MSSCIPYA.IME"	// MSPY3 for OfficeXP
#define IMEID_CHS_VER41	( LANG_CHS | MAKEIMEVERSION( 4, 1 ) )	// MSPY1.5	// SCIME97 or MSPY1.5 (w/Win98, Office97)
#define IMEID_CHS_VER42	( LANG_CHS | MAKEIMEVERSION( 4, 2 ) )	// MSPY2	// Win2k/WinME
#define IMEID_CHS_VER53	( LANG_CHS | MAKEIMEVERSION( 5, 3 ) )	// MSPY3	// WinXP

struct _SkinCompStr
{
	DWORD colorInput;
	DWORD colorTargetConv;
	DWORD colorConverted;
	DWORD colorTargetNotConv;
	DWORD colorInputErr;
};

// Definition from Win98DDK version of IMM.H
typedef struct tagINPUTCONTEXT2 {
	HWND			hWnd;
	BOOL			fOpen;
	POINT			ptStatusWndPos;
	POINT			ptSoftKbdPos;
	DWORD			fdwConversion;
	DWORD			fdwSentence;
	union {
		LOGFONTA	A;
		LOGFONTW	W;
	} lfFont;
	COMPOSITIONFORM	cfCompForm;
	CANDIDATEFORM	cfCandForm[4];
	HIMCC			hCompStr;
	HIMCC			hCandInfo;
	HIMCC			hGuideLine;
	HIMCC			hPrivate;
	DWORD			dwNumMsgBuf;
	HIMCC			hMsgBuf;
	DWORD			fdwInit;
	DWORD			dwReserve[3];
} INPUTCONTEXT2, *PINPUTCONTEXT2, NEAR *NPINPUTCONTEXT2, FAR *LPINPUTCONTEXT2;

#define _IsLeadByte(x) ( LeadByteTable[(BYTE)( x )] )

#define IsNT() (g_osi.dwPlatformId == VER_PLATFORM_WIN32_NT)

struct CompStringAttribute
{
	UINT		caretX;
	UINT		caretY;
	CImeUiFont_Base* pFont;
	DWORD		colorComp;
	DWORD		colorCand;
	RECT		margins;
};

#define INDICATOR_NON_IME	0
#define INDICATOR_CHS		1
#define INDICATOR_CHT		2
#define INDICATOR_KOREAN	3
#define INDICATOR_JAPANESE	4

#define GETLANG()		LOWORD(g_hklCurrent)
#define GETPRIMLANG()	((WORD)PRIMARYLANGID(GETLANG()))
#define GETSUBLANG()	SUBLANGID(GETLANG())

// ---- ImeUi globals ----
// (one definition per line, address in the trailing comment.  static / non static follows the
//  later DXUT version of the file.  Initialised objects (.data) and the explicitly zero initialised
//  ones (0x671CF90..) are laid out by the compiler in the order of their definition, so these two
//  groups are in address order; the uninitialised ones (0x671B3F8-0x671CF8F) are ordered by name.)
static IMEUI_APPEARANCE gSkinIME =								// 0x6719068
{
	0,			// symbolColor;
	0x404040,	// symbolColorOff;
	0xff000000,	// symbolColorText;
	24,			// symbolHeight;
	0xa0,		// symbolTranslucence;
	0,			// symbolPlacement;
	NULL,		// symbolFont;
	0xffffffff,	// candColorBase;
	0xff000000,	// candColorBorder;
	0,			// candColorText;
	0x00ffff00,	// compColorInput;
	0x000000ff,	// compColorTargetConv;
	0x0000ff00,	// compColorConverted;
	0x00ff0000,	// compColorTargetNotConv;
	0x00ff0000,	// compColorInputErr;
	0x80,		// compTranslucence;
	0,			// compColorText;
};
static bool g_bVerticalCand = true;								// 0x67190A4
static bool g_bInsertMode = true;								// 0x67190A5
static LPCTSTR g_aszIndicator[] =								// 0x67190A8 (5 pointers)
{
	TEXT( "A" ),
	L"\x4e2d",
	L"\x4e2d",
	L"\xac00",
	L"\x3042",
};
// 0x67190BC lAlt, 0x67190C0 lCtrl, 0x67190C4 lShift: statics of ImeUi_ProcessMessage
// 0x67190C8 aHotKeys[20]: defined in front of ImeUi_IgnoreHotKey
// 0x6719168 prevRestore, 0x671916C iShowStatusWindow: statics of ImeUi_ToggleLanguageBar
static HIMC g_himcOrg;											// 0x671B3F8
static void (*_SendCompString)();								// 0x671B3FC
static DWORD g_dwIMELevel;										// 0x671B400
void (*ImeUiCallback_Free)( void* ptr );						// 0x671B404
void* (*ImeUiCallback_Malloc)( size_t bytes );					// 0x671B408
static BYTE g_szCompAttrString[256];							// 0x671B410
static CompStringAttribute g_CaretInfo;							// 0x671B510 (0x24 bytes)
_SkinCompStr gSkinCompStr;										// 0x671B534 (0x14 bytes)
UINT (WINAPI* _GetReadingString)( HIMC himc, UINT uReadingBufLen, LPWSTR lpwReadingBuf, PINT pnErrorIndex, BOOL* pfIsVertical, PUINT puMaxReadingLen );	// 0x671B548
static HWND g_hwndMain;											// 0x671B54C
static BOOL (WINAPI* _ImmUnlockIMCC)( HIMCC hIMCC );			// 0x671B550
static int g_iReadingError;										// 0x671B554
static BOOL (WINAPI* _ImmUnlockIMC)( HIMC hIMC );				// 0x671B558
static TCHAR g_szReadingString[32];								// 0x671B560
static LPINPUTCONTEXT2 (WINAPI* _ImmLockIMC)( HIMC hIMC );		// 0x671B5A0
static TCHAR g_szMultiLineCompString[256];						// 0x671B5A8
static DWORD g_dwPrevFloat;										// 0x671B7A8 (name confirmed by the .bss order)
void (*ImeUiCallback_DrawRect)( int x1, int y1, int x2, int y2, DWORD color );	// 0x671B7AC
static UINT g_screenHeight;										// 0x671B7B0
static DWORD g_dwIMELevelSaved;									// 0x671B7B4
static bool g_bChineseIME;										// 0x671B7B8
static bool g_bIme;												// 0x671B7B9 (bool written by CheckToggleState; name confirmed by the .bss order)
static TCHAR g_szCompositionString[256];						// 0x671B7C0
static DWORD (WINAPI* _ImmGetCandidateList)( HIMC himc, DWORD deIndex, LPCANDIDATELIST lpCandList, DWORD dwBufLen );	// 0x671B9C0
static BYTE LeadByteTable[256];									// 0x671B9C8
static UINT g_screenWidth;										// 0x671BAC8
void (*ImeUiCallback_DrawFans)( const IMEUI_VERTEX* paVertex, UINT uNum );	// 0x671BACC
static TCHAR g_szCandidate[MAX_CANDLIST][MAX_CANDIDATE_LENGTH];	// 0x671BAD0 (0x1400 bytes)
static DWORD (*_GetCandidateList)( HIMC himc, DWORD dwIndex, LPCANDIDATELIST* ppCandList );	// 0x671CED0
static LPVOID (WINAPI* _ImmLockIMCC)( HIMCC hIMCC );			// 0x671CED4
static DWORD g_dwSelection;										// 0x671CED8
static double lastSwirl;										// 0x671CEE0
static UINT g_uCandPageSize;									// 0x671CEE8
static DWORD g_dwCount;											// 0x671CEEC
void (*ImeUiCallback_OnChar)( WCHAR wc );						// 0x671CEF0
BOOL (WINAPI* _ShowReadingWindow)( HIMC himc, BOOL bShow );		// 0x671CEF4
static OSVERSIONINFOA g_osi;									// 0x671CEF8 (0x94 bytes)
void (*ImeUiCallback_OnKey)( UINT vk );							// 0x671CF8C (not in DXUT; name chosen so that the .bss order puts it behind g_osi)
static LPCTSTR g_pszIndicatior = g_aszIndicator[0];				// 0x671CF90 (dynamic initializer: 0x6712F50 / 0x6712F60)
static LONG (WINAPI* _ImmGetCompositionString)( HIMC himc, DWORD dwIndex, LPVOID lpBuf, DWORD dwBufLen ) = NULL;	// 0x671CF94 (explicitly initialised: it sits in the declaration-ordered group)
static HWND g_hwndCurr = NULL;									// 0x671CF98
static bool g_bImeEnabled = false;								// 0x671CF9C
static DWORD g_IMECursorBytes = 0;								// 0x671CFA0
static DWORD g_IMECursorChars = 0;								// 0x671CFA4
static DWORD g_bDisableImeCompletely = false;					// 0x671CFA8
static bool g_bReadingWindow = false;							// 0x671CFAC
static bool g_bHorizontalReading = false;						// 0x671CFAD
static UINT g_uCaretBlinkTime = 0;								// 0x671CFB0
static UINT g_uCaretBlinkLast = 0;								// 0x671CFB4
static bool g_bCaretDraw = false;								// 0x671CFB8
static bool bIsSendingKeyMessage = false;						// 0x671CFB9
static bool g_bInitialized = false;								// 0x671CFBA
static bool g_bCandList = false;								// 0x671CFBB
static DWORD g_dwState = IMEUI_STATE_OFF;						// 0x671CFBC
static DWORD swirl = 0;											// 0x671CFC0
static HKL g_hklCurrent = 0;									// 0x671CFC4
static UINT g_uCodePage = 0;									// 0x671CFC8
// 0x671CFCC.. function-level statics of the second half (ImeUi_Initialize, GetImeId, ImeUi_FinalizeString, CheckInputLocale)
// ---- end of ImeUi globals ----

#define GetCharCount(psz) lstrlen(psz)
#define GetCharCountFromBytes(psz,iBytes) (iBytes)

// ---- static functions (forward declarations; the helpers sit behind their first caller) ----
static void DrawCaret( DWORD x, DWORD y, DWORD height );						// 0x6713960
static void ComposeCandidateLine( LPTSTR psz, int index, LPCTSTR pszCandidate );	// 0x6714270
static void SendControlKeys( UINT vk, UINT num );								// 0x67142E0
static void CancelCompString( HWND hwnd, bool bUseBackSpace = true, int iNewStrLen = 0 );	// 0x6714360
static void MoveCaretToEndOfCompString();										// 0x6714450
static void InitCompStringData();												// 0x6714470
static void AW_SendCompString();												// 0x6714810
static DWORD AW_GetCandidateList( HIMC himc, DWORD dwIndex, LPCANDIDATELIST* ppCandList );	// 0x67148B0
static LONG WINAPI AW_ImmGetCompositionString( HIMC himc, DWORD dwIndex, LPVOID lpBuf, DWORD dwBufLen );	// 0x67149E0
static void SendCompString();													// 0x6714B10
static DWORD GetCandidateList( HIMC himc, DWORD dwIndex, LPCANDIDATELIST* ppCandList );	// 0x6714B80
static DWORD GetImeId( UINT uIndex = 0 );										// 0x6714BD0
static void GetReadingString( HWND hWnd );										// 0x6714E20
static void SetSupportLevel( DWORD dwImeLevel );								// 0x6715390
static void SetCompStringColor();												// 0x67153D0
static void CheckToggleState();													// 0x67154C0
static void DrawImeIndicator();													// 0x6715600
static void GetReadingWindowOrientation( DWORD dwId );							// 0x6715AA0
static void SetImeApi();														// 0x6715D30
static void CheckInputLocale();													// 0x6715DA0
static unsigned long _strtoul( LPCSTR psz, LPTSTR*, int );						// 0x6715EC0

//
//	local helper functions
//
inline void SendKeyMsg( HWND hwnd, UINT msg, WPARAM wp )
{
	bIsSendingKeyMessage = true;
	SendMessageA( hwnd, msg, wp, 0 );
	bIsSendingKeyMessage = false;
}
#define SendKeyMsg_DOWN(hwnd,vk)	SendKeyMsg(hwnd, WM_KEYDOWN, vk)
#define SendKeyMsg_UP(hwnd,vk)		SendKeyMsg(hwnd, WM_KEYUP, vk)

//
// Apps that draw the composition string on top of composition string attribute
// in level 3 support should call this function twice in rendering a frame.
//     // Draw edit box UI;
//     ImeUi_RenderUI(true, false);	// paint composition string attribute;
//     // Draw text in the edit box;
//     ImeUi_RenderUi(false, true); // paint the rest of IME UI;
//
// In this version the composition string and the candidate list / reading window are drawn by
// ImeUi_RenderUI itself (DrawCompositionString / DrawCandidateList of the DXUT version are not
// separate functions yet); only the indicator is a function of its own.
//
// MATCH STATUS (82 %): the instruction stream agrees except for register choice / stack slots.
// Facts established about the original text (see the report):
//  - the candidate list part lives in a nested scope (its address-taken locals reuse the stack
//    slots of dead composition-string variables, which VC6 only does for nested block scopes);
//  - bWrite has more than one use in the source (it is materialised in bl across the DrawRect call);
//  - i + cType (cType == 1 in the Unicode build) makes the compiler strength-reduce the
//    g_szCompositionString[i + cType] accesses as in the binary;
//  - dwCandWidth is never kept in a register in the binary, i.e. its address escapes somewhere
//    in the original text (forcing it into memory lifts the match to 91 %); no plausible
//    statement that does this has been found yet.
//
void ImeUi_RenderUI( bool bDrawCompAttr, bool bDrawOtherUi )						// 0x6712F70
{
	if ( !g_bInitialized || !g_bImeEnabled || !g_CaretInfo.pFont )
		return;
	if ( !bDrawCompAttr && !bDrawOtherUi )
		return;	// error case
	if ( g_dwIMELevel == 2 )
	{
		if ( !bDrawOtherUi )
			return;	// 1st call for level 3 support
	}

	if ( bDrawOtherUi )
		DrawImeIndicator();

	// Process timer for caret blink
	UINT uCurrentTime = GetTickCount();
	if ( uCurrentTime - g_uCaretBlinkLast > g_uCaretBlinkTime )
	{
		g_uCaretBlinkLast = uCurrentTime;
		g_bCaretDraw = !g_bCaretDraw;
	}

	int i = 0;

	g_CaretInfo.pFont->SetColor( g_CaretInfo.colorComp );

	DWORD uDummy;

	int len = lstrlen( g_szCompositionString );

	DWORD bgX = g_CaretInfo.caretX;
	DWORD bgY = g_CaretInfo.caretY;
	DWORD candX = 0;
	DWORD candY = 0;
	LPTSTR pszMlcs = g_szMultiLineCompString;

	DWORD wCompChar = 0;
	DWORD hCompChar;
	g_CaretInfo.pFont->GetTextExtent( TEXT( " " ), &uDummy, &hCompChar );
	if ( g_dwIMELevel == 3 && g_IMECursorBytes && g_szCompositionString[0] )
	{
		// shift starting point of drawing composition string according to the current caret position.
		TCHAR temp = g_szCompositionString[g_IMECursorBytes];
		g_szCompositionString[g_IMECursorBytes] = 0;
		g_CaretInfo.pFont->GetTextExtent( g_szCompositionString, &wCompChar, &hCompChar );
		g_szCompositionString[g_IMECursorBytes] = temp;
		bgX -= wCompChar;
	}

	//
	// Draw the background colors for IME text nuggets
	//
	bool saveCandPos = false;
	DWORD cType = 1;	// number of TCHARs of the current character (2 for a DBCS lead byte in an ANSI build)
	DWORD dwCompLineStart = bgX;
	DWORD bgXnext = bgX;

	if ( GETPRIMLANG() != LANG_KOREAN || g_bCaretDraw )	// Korean uses composition attribute as blinking block caret
		for ( i = 0; i < len; i += cType )
		{
			DWORD bgColor = 0x00000000;
			bgX = bgXnext;
			TCHAR cSave = g_szCompositionString[i + cType];
			g_szCompositionString[i + cType] = 0;
			g_CaretInfo.pFont->GetTextExtent( g_szCompositionString, &bgXnext, &hCompChar );
			g_szCompositionString[i + cType] = cSave;
			bgXnext += dwCompLineStart;
			wCompChar = bgXnext - bgX;

			switch ( g_szCompAttrString[i] )
			{
			case ATTR_INPUT:
				bgColor = gSkinCompStr.colorInput;
				break;
			case ATTR_TARGET_CONVERTED:
				bgColor = gSkinCompStr.colorTargetConv;
				if ( IMEID_LANG( GetImeId() ) != LANG_CHS )
					saveCandPos = true;
				break;
			case ATTR_CONVERTED:
				bgColor = gSkinCompStr.colorConverted;
				break;
			case ATTR_TARGET_NOTCONVERTED:
				//
				// This is the one the user is working with currently
				//
				bgColor = gSkinCompStr.colorTargetNotConv;
				break;
			case ATTR_INPUT_ERROR:
				bgColor = gSkinCompStr.colorInputErr;
				break;
			default:
				// STOP( TEXT( "Attributes on IME characters are wrong" ) );
				break;
			}

			if ( g_dwIMELevel == 3 && bDrawCompAttr )
			{
				if ( ( LONG )bgX >= g_CaretInfo.margins.left && ( LONG )bgX <= g_CaretInfo.margins.right )
				{
					ImeUiCallback_DrawRect( bgX, bgY, bgX + wCompChar, bgY + hCompChar, bgColor );
				}
			}
			else if ( g_dwIMELevel == 2 )
			{
				// make sure enough buffer space (possible space, NUL for current line, possible DBCS, 2 more NUL)
				// are available in multiline composition string buffer
				bool bWrite = ( pszMlcs - g_szMultiLineCompString <
								COUNTOF( g_szMultiLineCompString ) - 5 * ( 3 - sizeof( TCHAR ) ) );

				ImeUiCallback_DrawRect( bgX, bgY, bgX + wCompChar, bgY + hCompChar, bgColor );
				if ( bWrite )
				{
					*pszMlcs++ = g_szCompositionString[i];
				}
				if ( bWrite && cType == 2 )	// DBCS trail byte: never taken in the Unicode build
					*pszMlcs++ = g_szCompositionString[i + 1];
				if ( ( DWORD )i == g_IMECursorBytes )
				{
					DrawCaret( bgX, bgY, hCompChar );
				}
			}
			if ( ( saveCandPos && candX == 0 ) ||
				 ( IMEID_LANG( GetImeId() ) == LANG_CHS && i / ( 3 - sizeof( TCHAR ) ) == ( int )g_IMECursorChars ) )
			{
				candX = bgX;
				candY = bgY;
			}
			saveCandPos = false;
		}

	bgX = bgXnext;
	if ( g_dwIMELevel == 2 )
	{
		// in case the caret in composition string is at the end of it, draw it here
		if ( len != 0 && ( DWORD )i == g_IMECursorBytes )
			DrawCaret( bgX, bgY, hCompChar );

		// Draw composition string.
		*pszMlcs++ = 0;
		*pszMlcs++ = 0;
		DWORD x, y;
		x = g_CaretInfo.caretX;
		y = g_CaretInfo.caretY;
		pszMlcs = g_szMultiLineCompString;
		while ( *pszMlcs &&
				pszMlcs - g_szMultiLineCompString < COUNTOF( g_szMultiLineCompString ) )
		{
			g_CaretInfo.pFont->SetPosition( x, y );
			g_CaretInfo.pFont->DrawText( pszMlcs );
			pszMlcs += lstrlen( pszMlcs ) + 1;
			x = g_CaretInfo.margins.left;
			y += hCompChar;
		}
	}

	if ( bDrawOtherUi )
	{
		// draw candidate list / reading window
		if ( !g_dwCount || g_szCandidate[0][0] == 0 )
		{
			return;
		}

		// If position of candidate list is not initialized yet, set it here.
		if ( candX == 0 )
		{
			candX = g_CaretInfo.caretX;
			candY = g_CaretInfo.caretY;
		}

		SIZE largest;
		largest.cx = largest.cy = 0;

		DWORD uDigitWidth;
		DWORD uSpaceWidth;
		g_CaretInfo.pFont->GetTextExtent( TEXT( "0" ), &uDigitWidth, ( DWORD* )&largest.cy );
		g_CaretInfo.pFont->GetTextExtent( TEXT( " " ), &uSpaceWidth, ( DWORD* )&largest.cy );
		DWORD dwMarginX = ( uSpaceWidth + 1 ) / 2;
		DWORD adwCandWidth[ MAX_CANDLIST ];

		// Find out the widest width of the candidate strings
		DWORD dwCandWidth = 0;
		if ( g_bReadingWindow && g_bHorizontalReading )
			g_CaretInfo.pFont->GetTextExtent( g_szReadingString, ( DWORD* )&largest.cx, ( DWORD* )&largest.cy );
		else
		{
			for ( i = 0; g_szCandidate[i][0] && ( UINT )i < g_uCandPageSize; i++ )
			{
				DWORD tx, ty;
				g_CaretInfo.pFont->GetTextExtent( g_szCandidate[i], &tx, &ty );
				if ( ( signed )tx > largest.cx )
					largest.cx = tx;
				if ( ( signed )ty > largest.cy )
					largest.cy = ty;
				adwCandWidth[ i ] = tx;
				dwCandWidth += tx;
			}
		}

		DWORD slotsUsed;
		if ( g_bReadingWindow && g_dwCount < g_uCandPageSize )
			slotsUsed = g_dwCount;
		else
			slotsUsed = g_uCandPageSize;

		// Show candidate list above composition string if there isn't enough room below.
		DWORD dwCandHeight;
		if ( g_bVerticalCand && !( g_bReadingWindow && g_bHorizontalReading ) )
			dwCandHeight = slotsUsed * largest.cy + 2;
		else
			dwCandHeight = largest.cy + 2;
		if ( candY + hCompChar + dwCandHeight > g_screenHeight )
			candY -= dwCandHeight;
		else
			candY += hCompChar;
		if ( ( int )candY < 0 )
			candY = 0;

		// Move candidate list horizontally to keep it inside of screen
		if ( !g_bReadingWindow && IMEID_LANG( GetImeId() ) == LANG_CHS )
			dwCandWidth += dwMarginX * slotsUsed;
		else if ( g_bReadingWindow && g_bHorizontalReading )
			dwCandWidth = largest.cx + 2 + dwMarginX * 2;
		else if ( g_bVerticalCand || g_bReadingWindow )
			dwCandWidth = largest.cx + 2 + dwMarginX * 2;
		else
			dwCandWidth = slotsUsed * ( largest.cx + 1 ) + 1;
		if ( ( int )candX < 0 )
			candX = 0;

		// Draw frame and background of candidate list / reading window
		int left = candX;
		int top = candY;
		int right = candX + dwCandWidth;
		int bottom = candY + dwCandHeight;
		ImeUiCallback_DrawRect( left, top, right, bottom, gSkinIME.candColorBorder );
		left++;
		top++;
		right--;
		bottom--;
		if ( g_bReadingWindow || IMEID_LANG( GetImeId() ) == LANG_CHS )
		{
			ImeUiCallback_DrawRect( left, top, right, bottom, gSkinIME.candColorBase );
		}
		else if ( g_bVerticalCand )
		{
			int rightEdge = right;
			// uDigitWidth is the max width of all digits.
			if ( !g_bReadingWindow )
			{
				right = left + dwMarginX + uDigitWidth + uSpaceWidth / 2 - 1;
				ImeUiCallback_DrawRect( left, top, right, bottom, gSkinIME.candColorBase );
				left = right + 1;
				right = rightEdge;
				ImeUiCallback_DrawRect( left, top, right, bottom, gSkinIME.candColorBase );
			}
		}
		else
		{
			for ( i = 0; ( DWORD )i < slotsUsed; i++ )
			{
				ImeUiCallback_DrawRect( left, top, left + largest.cx, bottom, gSkinIME.candColorBase );
				left += largest.cx + 1;
			}
		}

		// Draw candidates / reading strings
		candX++;
		candY++;
		if ( g_bReadingWindow && g_bHorizontalReading )
		{
			int iStart = -1, iEnd = -1, iDummy;
			candX += dwMarginX;

			// draw background of error character if it exists
			TCHAR szTemp[ COUNTOF( g_szReadingString ) ];
			if ( g_iReadingError >= 0 )
			{
				lstrcpy( szTemp, g_szReadingString );
				LPTSTR psz = szTemp + g_iReadingError;
				psz++;
				*psz = 0;
				g_CaretInfo.pFont->GetTextExtent( szTemp, ( DWORD* )&iEnd, ( DWORD* )&iDummy );
				TCHAR cSave = szTemp[ g_iReadingError ];
				szTemp[g_iReadingError] = 0;
				g_CaretInfo.pFont->GetTextExtent( szTemp, ( DWORD* )&iStart, ( DWORD* )&iDummy );
				szTemp[g_iReadingError] = cSave;
				ImeUiCallback_DrawRect( candX + iStart, candY, candX + iEnd, candY + largest.cy, gSkinIME.candColorBorder );
			}

			g_CaretInfo.pFont->SetPosition( candX, candY );
			g_CaretInfo.pFont->SetColor( g_CaretInfo.colorCand );
			g_CaretInfo.pFont->DrawText( g_szReadingString );

			// draw error character if it exists
			if ( iStart >= 0 )
			{
				g_CaretInfo.pFont->SetPosition( candX + iStart, candY );
				g_CaretInfo.pFont->SetColor( 0xff000000 + ( ~( ( 0x00ffffff ) & g_CaretInfo.colorCand ) ) );
				g_CaretInfo.pFont->DrawText( szTemp + g_iReadingError );
			}
		}
		else
		{
			for ( i = 0; i < ( int )g_uCandPageSize && ( DWORD )i < g_dwCount; i++ )
			{
				if ( g_dwSelection == ( DWORD )i )
				{
					g_CaretInfo.pFont->SetColor( 0xff000000 + ( ~( ( 0x00ffffff ) & g_CaretInfo.colorCand ) ) );

					if ( g_bReadingWindow || g_bVerticalCand )
						ImeUiCallback_DrawRect( candX, candY + i * largest.cy,
												candX - 1 + dwCandWidth, candY + ( i + 1 ) * largest.cy,
												gSkinIME.candColorBorder );
					else
						ImeUiCallback_DrawRect( candX, candY,
												candX + adwCandWidth[i], candY + largest.cy,
												gSkinIME.candColorBorder );
				}
				else
					g_CaretInfo.pFont->SetColor( g_CaretInfo.colorCand );
				if ( g_szCandidate[i][0] != 0 )
				{
					if ( !g_bReadingWindow && !g_bVerticalCand )
						g_CaretInfo.pFont->SetPosition( uSpaceWidth / 2 + candX, candY );
					else
						g_CaretInfo.pFont->SetPosition( dwMarginX + candX, candY + i * largest.cy );
					g_CaretInfo.pFont->DrawText( g_szCandidate[i] );
				}
				if ( !g_bReadingWindow && !g_bVerticalCand )
				{
					if ( IMEID_LANG( GetImeId() ) == LANG_CHS )
						candX += adwCandWidth[i] + dwMarginX;
					else
						candX += largest.cx + 1;
				}
			}
		}
	}
}

static void DrawCaret( DWORD x, DWORD y, DWORD height )							// 0x6713960
{
	if ( g_bCaretDraw )
		ImeUiCallback_DrawRect( x, y + 1, x + 2, y + height - 1, g_CaretInfo.colorComp );
}

//
//	ProcessIMEMessages()
//	Processes IME related messages and acquire information
//
LPARAM ImeUi_ProcessMessage( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool* trapped )	// 0x67139A0
{
	HIMC himc;
	int len;
	static LPARAM lAlt = 0x80000000, lCtrl = 0x80000000, lShift = 0x80000000;

	*trapped = false;
	if ( !g_bInitialized || g_bDisableImeCompletely )
	{
		return 0;
	}

	switch ( uMsg )
	{
		//
		//	IME Handling
		//
	case WM_INPUTLANGCHANGE:
		{
			UINT uLang = GETPRIMLANG();
			CheckToggleState();
			if ( uLang != GETPRIMLANG() )
			{
				// Korean IME always uses level 3 support.
				// Other languages use the level that is specified by ImeUi_SetSupportLevel()
				SetSupportLevel( ( GETPRIMLANG() == LANG_KOREAN ) ? 3 : g_dwIMELevelSaved );
			}
			SetImeApi();
			if ( _ShowReadingWindow )
			{
				himc = ImmGetContext( g_hwndCurr );
				if ( himc )
				{
					_ShowReadingWindow( himc, false );
					ImmReleaseContext( g_hwndCurr, himc );
				}
			}
		}
		break;

	case WM_IME_SETCONTEXT:
		//
		// We don't want anything to display, so we have to clear lParam and pass it to DefWindowProc().
		//
		lParam = 0;
		break;

	case WM_IME_STARTCOMPOSITION:
		InitCompStringData();
		*trapped = true;
		break;

	case WM_IME_COMPOSITION:
		{
			LONG lRet;
			TCHAR szCompStr[ COUNTOF( g_szCompositionString ) ];

			*trapped = true;
			himc = ImmGetContext( hWnd );
			if ( !himc )
			{
				break;
			}

			// ResultStr must be processed before composition string.
			if ( lParam & GCS_RESULTSTR )
			{
				lRet = ( LONG )_ImmGetCompositionString( himc, GCS_RESULTSTR, szCompStr, COUNTOF( szCompStr ) ) / sizeof( TCHAR );
				szCompStr[lRet] = 0;
				CancelCompString( g_hwndCurr, false, GetCharCount( szCompStr ) );
				lstrcpy( g_szCompositionString, szCompStr );
				_SendCompString();
				InitCompStringData();
			}
			//
			// Reads in the composition string.
			//
			if ( lParam & GCS_COMPSTR )
			{
				//////////////////////////////////////////////////////
				// Retrieve the latest user-selected IME candidates
				lRet = ( LONG )_ImmGetCompositionString( himc, GCS_COMPSTR, szCompStr, COUNTOF( szCompStr ) ) / sizeof( TCHAR );
				szCompStr[lRet] = 0;
				//
				// Remove the whole of the string
				//
				CancelCompString( g_hwndCurr, false, GetCharCount( szCompStr ) );

				lstrcpy( g_szCompositionString, szCompStr );
				lRet = _ImmGetCompositionString( himc, GCS_COMPATTR, g_szCompAttrString, COUNTOF( g_szCompAttrString ) );
				g_szCompAttrString[lRet] = 0;
				// Older CHT IME uses composition string for reading string
				if ( GETLANG() == LANG_CHT && !GetImeId() )
				{
					int i, chars = lstrlen( g_szCompositionString ) / ( 3 - sizeof( TCHAR ) );
					if ( chars )
					{
						g_dwCount = 4;
						g_dwSelection = ( DWORD )-1;	// don't select any candidate

						for ( i = 3; i >= 0; i-- )
						{
							if ( i > chars - 1 )
								g_szCandidate[i][0] = 0;
							else
							{
								g_szCandidate[i][0] = g_szCompositionString[i];
								g_szCandidate[i][1] = 0;
							}
						}
						g_uCandPageSize = MAX_CANDLIST;
						memset( g_szCompositionString, 0, 8 );
						g_bReadingWindow = true;
						GetReadingWindowOrientation( 0 );
						if ( g_bHorizontalReading )
						{
							g_iReadingError = -1;
							g_szReadingString[0] = 0;
							for ( UINT i = 0; i < g_dwCount; i++ )
							{
								if ( g_dwSelection == ( DWORD )i )
									g_iReadingError = lstrlen( g_szReadingString );
								lstrcat( g_szReadingString, g_szCandidate[i] );
							}
						}
					}
					else
						g_dwCount = 0;
				}

				// get caret position in composition string
				g_IMECursorBytes = _ImmGetCompositionString( himc, GCS_CURSORPOS, NULL, 0 );
				g_IMECursorChars = GetCharCountFromBytes( g_szCompositionString, g_IMECursorBytes );

				if ( g_dwIMELevel == 3 )
				{
					// send composition string via WM_CHAR
					_SendCompString();
					// move caret to appropreate location
					len = GetCharCount( g_szCompositionString + g_IMECursorBytes );
					SendControlKeys( VK_LEFT, len );
				}
			}
			ImmReleaseContext( hWnd, himc );
		}
		break;

	case WM_IME_ENDCOMPOSITION:
		CancelCompString( g_hwndCurr );
		InitCompStringData();
		break;

	case WM_IME_NOTIFY:
		switch ( wParam )
		{
		case IMN_SETCONVERSIONMODE:
		case IMN_SETOPENSTATUS:
			CheckToggleState();
			break;

		case IMN_OPENCANDIDATE:
		case IMN_CHANGECANDIDATE:
			{
				g_bCandList = true;
				*trapped = true;
				himc = ImmGetContext( hWnd );
				if ( !himc )
					break;

				LPCANDIDATELIST lpCandList;
				DWORD dwIndex, dwBufLen;

				g_bReadingWindow = false;
				dwIndex = 0;
				dwBufLen = _GetCandidateList( himc, dwIndex, &lpCandList );

				if ( dwBufLen )
				{
					g_dwSelection = lpCandList->dwSelection;
					g_dwCount = lpCandList->dwCount;

					int startOfPage = 0;
					if ( GETLANG() == LANG_CHS && GetImeId() )
					{
						// MSPY (CHS IME) has variable number of candidates in candidate window
						// find where current page starts, and the size of current page
						const int maxCandChar = 18 * ( 3 - sizeof( TCHAR ) );
						UINT cChars = 0;
						UINT i;
						for ( i = 0; i < g_dwCount; i++ )
						{
							UINT uLen = lstrlen(
								( LPTSTR )( ( DWORD )lpCandList + lpCandList->dwOffset[i] ) ) + ( 3 - sizeof( TCHAR ) );
							if ( uLen + cChars > maxCandChar )
							{
								if ( i > g_dwSelection )
								{
									break;
								}
								startOfPage = i;
								cChars = uLen;
							}
							else
							{
								cChars += uLen;
							}
						}
						g_uCandPageSize = i - startOfPage;
					}
					else
					{
						g_uCandPageSize = min( lpCandList->dwPageSize, MAX_CANDLIST );
						startOfPage = ( g_dwSelection / g_uCandPageSize ) * g_uCandPageSize;
					}

					g_dwSelection = ( GETLANG() == LANG_CHS && !GetImeId() ) ? ( DWORD )-1
						: g_dwSelection - startOfPage;

					memset( &g_szCandidate, 0, sizeof( g_szCandidate ) );
					for ( UINT i = startOfPage, j = 0;
						  ( DWORD )i < lpCandList->dwCount && j < g_uCandPageSize;
						  i++, j++ )
					{
						ComposeCandidateLine( g_szCandidate[j], j + 1,
											  ( LPTSTR )( ( DWORD )lpCandList + lpCandList->dwOffset[i] ) );
					}
					ImeUiCallback_Free( ( HANDLE )lpCandList );
					ImmReleaseContext( hWnd, himc );

					// don't display selection in candidate list in case of Korean and old Chinese IME.
					if ( GETPRIMLANG() == LANG_KOREAN ||
						 GETLANG() == LANG_CHT && !GetImeId() )
						g_dwSelection = ( DWORD )-1;
				}
				break;
			}

		case IMN_CLOSECANDIDATE:
			g_bCandList = false;
			if ( !g_bReadingWindow )	// fix for Ent Gen #120.
			{
				g_dwCount = 0;
				memset( &g_szCandidate, 0, sizeof( g_szCandidate ) );
			}
			*trapped = true;
			break;

			// Jun.16,2000 05:21 by yutaka.
		case IMN_PRIVATE:
			{
				if ( !g_bCandList )
				{
					GetReadingString( hWnd );
				}
				// Trap some messages to hide reading window
				DWORD dwId = GetImeId();
				switch ( dwId )
				{
				case IMEID_CHT_VER42:
				case IMEID_CHT_VER43:
				case IMEID_CHT_VER44:
				case IMEID_CHS_VER41:
				case IMEID_CHS_VER42:
					if ( ( lParam == 1 ) || ( lParam == 2 ) )
					{
						*trapped = true;
					}
					break;
				case IMEID_CHT_VER50:
				case IMEID_CHT_VER51:
				case IMEID_CHT_VER52:
				case IMEID_CHT_VER60:
				case IMEID_CHS_VER53:
					if ( ( lParam == 16 ) || ( lParam == 17 ) || ( lParam == 26 ) || ( lParam == 27 ) || ( lParam == 28 ) )
					{
						*trapped = true;
					}
					break;
				}
			}
			break;

		default:
			*trapped = true;
			break;
		}
		break;

		// fix for #15386 - When Text Service Framework is installed in Win2K, Alt+Shift and Ctrl+Shift combination (to switch
		// input locale / keyboard layout) doesn't send WM_KEYUP message for the key that is released first. We need to check
		// if these keys are actually up whenever we receive key up message for other keys.
	case WM_KEYUP:
	case WM_SYSKEYUP:
		if ( !( lAlt & 0x80000000 ) && wParam != VK_MENU && ( GetAsyncKeyState( VK_MENU ) & 0x8000 ) == 0 )
		{
			PostMessageA( GetFocus(), WM_KEYUP, ( WPARAM )VK_MENU, ( lAlt & 0x01ff0000 ) | 0xC0000001 );
		}
		else if ( !( lCtrl & 0x80000000 ) && wParam != VK_CONTROL && ( GetAsyncKeyState( VK_CONTROL ) & 0x8000 ) == 0 )
		{
			PostMessageA( GetFocus(), WM_KEYUP, ( WPARAM )VK_CONTROL, ( lCtrl & 0x01ff0000 ) | 0xC0000001 );
		}
		else if ( !( lShift & 0x80000000 ) && wParam != VK_SHIFT && ( GetAsyncKeyState( VK_SHIFT ) & 0x8000 ) == 0 )
		{
			PostMessageA( GetFocus(), WM_KEYUP, ( WPARAM )VK_SHIFT, ( lShift & 0x01ff0000 ) | 0xC0000001 );
		}
		// fall through WM_KEYDOWN / WM_SYSKEYDOWN
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		switch ( wParam )
		{
		case VK_MENU:
			lAlt = lParam;
			break;
		case VK_CONTROL:
			lCtrl = lParam;
			break;
		case VK_SHIFT:
			lShift = lParam;
			break;
		}
		break;
	}
	return 0;
}

static void ComposeCandidateLine( LPTSTR psz, int index, LPCTSTR pszCandidate )	// 0x6714270
{
	*psz++ = ( TCHAR )( TEXT( '0' ) + ( index % 10 ) );
	if ( g_bVerticalCand )
	{
		*psz++ = TEXT( ' ' );
	}
	while ( *pszCandidate )
	{
		*psz++ = *pszCandidate++;
	}
	if ( !g_bVerticalCand )
	{
		*psz++ = TEXT( ' ' );
	}
	*psz = 0;
}

static void SendControlKeys( UINT vk, UINT num )									// 0x67142E0
{
	if ( num == 0 )
		return;
	for ( UINT i = 0; i < num; i++ )
	{
		if ( ImeUiCallback_OnKey )
			ImeUiCallback_OnKey( vk );
		else
			SendKeyMsg_DOWN( g_hwndCurr, vk );
	}
	if ( !ImeUiCallback_OnKey )
		SendKeyMsg_UP( g_hwndCurr, vk );
}

// send key messages to erase composition string.
static void CancelCompString( HWND hwnd, bool bUseBackSpace, int iNewStrLen )	// 0x6714360
{
	if ( g_dwIMELevel != 3 )
		return;
	int cc = GetCharCount( g_szCompositionString );
	int i;
	// move caret to the end of composition string
	MoveCaretToEndOfCompString();

	if ( bUseBackSpace || g_bInsertMode )
		iNewStrLen = 0;

	// The caller sets bUseBackSpace to false if there's possibility of sending
	// new composition string to the app right after this function call.
	//
	// If the app is in overwriting mode and new comp string is
	// shorter than current one, delete previous comp string
	// till it's same long as the new one. Then move caret to the beginning of comp string.
	// New comp string will overwrite old one.
	if ( iNewStrLen < cc )
	{
		for ( i = 0; i < cc - iNewStrLen; i++ )
		{
			if ( ImeUiCallback_OnKey )
				ImeUiCallback_OnKey( VK_BACK );
			else
				SendKeyMsg_DOWN( hwnd, VK_BACK );
			if ( !ImeUiCallback_OnKey )
				SendMessageA( hwnd, WM_CHAR, 8, 0 );	//Backspace character
		}
		if ( !ImeUiCallback_OnKey )
			SendKeyMsg_UP( hwnd, VK_BACK );
	}
	else
		iNewStrLen = cc;

	SendControlKeys( VK_LEFT, iNewStrLen );
}

// move caret to the end of composition string
static void MoveCaretToEndOfCompString()											// 0x6714450
{
	SendControlKeys( VK_RIGHT, GetCharCount( g_szCompositionString ) - g_IMECursorChars );
}

// initialize composition string data.
static void InitCompStringData()													// 0x6714470
{
	g_IMECursorBytes = 0;
	g_IMECursorChars = 0;
	memset( &g_szCompositionString, 0, sizeof( g_szCompositionString ) );
	memset( &g_szCompAttrString, 0, sizeof( g_szCompAttrString ) );
}

void ImeUi_SetCaretPosition( UINT x, UINT y )										// 0x67144A0
{
	if ( !g_bInitialized )
		return;
	g_CaretInfo.caretX = x;
	g_CaretInfo.caretY = y;
}

void ImeUi_SetCompStringAppearance( CImeUiFont_Base* pFont, DWORD color, const RECT* prc )	// 0x67144C0
{
	if ( !g_bInitialized )
		return;
	g_CaretInfo.pFont = pFont;
	g_CaretInfo.margins = *prc;

	if ( 0 == gSkinIME.candColorText )
		g_CaretInfo.colorCand = color;
	else
		g_CaretInfo.colorCand = gSkinIME.candColorText;
	if ( 0 == gSkinIME.compColorText )
		g_CaretInfo.colorComp = color;
	else
		g_CaretInfo.colorComp = gSkinIME.compColorText;
}

DWORD ImeUi_GetState()																// 0x6714530
{
	if ( !g_bInitialized )
		return IMEUI_STATE_OFF;
	CheckToggleState();
	return g_dwState;
}

void ImeUi_EnableIme( bool bEnable )												// 0x6714550
{
	if ( !g_bInitialized || !g_hwndCurr )
		return;
	if ( g_bDisableImeCompletely )
		bEnable = false;

	if ( g_hwndCurr == g_hwndMain )
	{
		ImmAssociateContext( g_hwndCurr, bEnable ? g_himcOrg : NULL );
	}
	g_bImeEnabled = bEnable;
	if ( bEnable )
	{
		CheckToggleState();
	}
}

// 0x67145B0
bool ImeUi_Initialize( HWND hwnd, bool bDisable )
{
	static bool bHimcOrgSaved = false;

	g_hwndMain = hwnd;

	g_osi.dwOSVersionInfoSize = sizeof( OSVERSIONINFOA );
	GetVersionExA( &g_osi );

	bool bUnicodeImm = false;
	// IMM in NT or Win98 supports Unicode
	if ( g_osi.dwPlatformId == VER_PLATFORM_WIN32_NT ||
		( g_osi.dwMajorVersion > 4 ) ||
		( g_osi.dwMajorVersion == 4 ) && ( g_osi.dwMinorVersion > 0 ) )
	{
		bUnicodeImm = true;
	}

	HMODULE hImm = LoadLibraryA( "imm32.dll" );
	if ( hImm )
	{
		_ImmLockIMC = (LPINPUTCONTEXT2 (WINAPI*)( HIMC hIMC ))GetProcAddress( hImm, "ImmLockIMC" );
		_ImmUnlockIMC = (BOOL (WINAPI*)( HIMC hIMC ))GetProcAddress( hImm, "ImmUnlockIMC" );
		_ImmLockIMCC = (LPVOID (WINAPI*)( HIMCC hIMCC ))GetProcAddress( hImm, "ImmLockIMCC" );
		_ImmUnlockIMCC = (BOOL (WINAPI*)( HIMCC hIMCC ))GetProcAddress( hImm, "ImmUnlockIMCC" );
		BOOL (WINAPI* _ImmDisableTextFrameService)( DWORD ) = (BOOL (WINAPI*)( DWORD ))GetProcAddress( hImm, "ImmDisableTextFrameService" );
		if ( _ImmDisableTextFrameService )
		{
			_ImmDisableTextFrameService( (DWORD)-1 );
		}
	}
	else
	{
		g_bDisableImeCompletely = true;
		return false;
	}

	if ( bUnicodeImm )
	{
		_ImmGetCompositionString = ImmGetCompositionStringW;
		_ImmGetCandidateList = ImmGetCandidateListW;
		_GetCandidateList = GetCandidateList;
	}
	else
	{
		_ImmGetCandidateList = ImmGetCandidateListA;
		_ImmGetCompositionString = AW_ImmGetCompositionString;
		_GetCandidateList = AW_GetCandidateList;
	}

	// There are the following combinations of code config, window type, and the method of sending characters.
	// Wnd: Unicode, Code: Unicode, Method: SendMessageW (SendMessageW must be supported since RegisterClassW is successful)
	// Wnd: non Uni, Code: Unicode, Method: AW_SendCompString
	_SendCompString = ( !IsNT() && !IsWindowUnicode( hwnd ) ) ? AW_SendCompString : SendCompString;

	// turn init flag on so that subsequent calls to ImeUi functions work.
	g_bInitialized = true;

	if ( !bHimcOrgSaved )
	{
		bHimcOrgSaved = true;
		ImeUi_SetWindow( g_hwndMain );
		g_himcOrg = ImmGetContext( g_hwndMain );
		ImmReleaseContext( g_hwndMain, g_himcOrg );
	}

	if ( !g_himcOrg )
	{
		bDisable = true;
	}

	// the following pointers to function has to be initialized before this function is called.
	if ( bDisable ||
		!ImeUiCallback_DrawRect ||
		!ImeUiCallback_Malloc ||
		!ImeUiCallback_Free ||
		!ImeUiCallback_DrawFans )
	{
		g_bDisableImeCompletely = true;
		ImeUi_EnableIme( false );
		g_bInitialized = bDisable;
		return false;
	}

	g_uCaretBlinkTime = GetCaretBlinkTime();

	g_CaretInfo.caretX = 0;
	g_CaretInfo.caretY = 0;
	g_CaretInfo.pFont = 0;
	g_CaretInfo.colorComp = 0;
	g_CaretInfo.colorCand = 0;
	g_CaretInfo.margins.left = 0;
	g_CaretInfo.margins.right = 640;
	g_CaretInfo.margins.top = 0;
	g_CaretInfo.margins.bottom = 480;

	CheckInputLocale();
	ImeUi_SetSupportLevel( 3 );
	CheckToggleState();
	ImeUi_EnableIme( false );
	SetImeApi();

	return bHimcOrgSaved && g_bInitialized && !g_bDisableImeCompletely;
}

// 0x6714810
static void AW_SendCompString()
{
	int i, iLen;
	if ( ImeUiCallback_OnChar )
	{
		for ( i = 0; g_szCompositionString[i] != 0; i++ )
		{
			ImeUiCallback_OnChar( g_szCompositionString[i] );
		}
		return;
	}

	BYTE szCompStr[COUNTOF( g_szCompositionString ) * 2];
	iLen = WideCharToMultiByte( g_uCodePage, 0, g_szCompositionString, -1, (LPSTR)szCompStr, COUNTOF( szCompStr ), NULL, NULL );
	for ( i = 0; i < iLen; i++ )
	{
		SendMessageA( g_hwndCurr, WM_CHAR, (WPARAM)szCompStr[i], 0 );
	}
}

// 0x67148B0
// The following AW_Imm* functions are there to support Win95/98 first edition.
static DWORD AW_GetCandidateList( HIMC himc, DWORD dwIndex, LPCANDIDATELIST* ppCandList )
{
	DWORD dwBufLen = ImmGetCandidateListA( himc, dwIndex, NULL, 0 );
	if ( dwBufLen )
	{
		LPCANDIDATELIST pCandList = (LPCANDIDATELIST)ImeUiCallback_Malloc( dwBufLen );
		if ( pCandList )
		{
			dwBufLen = ImmGetCandidateListA( himc, dwIndex, pCandList, dwBufLen );
			if ( dwBufLen )
			{
				int i;
				int wideBufLen = 0;
				for ( i = 0; i < (int)pCandList->dwCount; i++ )
				{
					wideBufLen += MultiByteToWideChar( g_uCodePage, 0, (LPSTR)pCandList + pCandList->dwOffset[i], -1, NULL, 0 ) * sizeof( WCHAR );
				}
				wideBufLen += pCandList->dwOffset[0];
				*ppCandList = (LPCANDIDATELIST)ImeUiCallback_Malloc( wideBufLen );
				LPCANDIDATELIST pCandListW = *ppCandList;
				memcpy( pCandListW, pCandList, pCandList->dwOffset[0] );
				LPWSTR pwzCandStr = (LPWSTR)( (LPSTR)pCandListW + pCandList->dwOffset[0] );
				for ( i = 0; i < (int)pCandList->dwCount; i++ )
				{
					pCandListW->dwOffset[i] = (LPSTR)pwzCandStr - (LPSTR)pCandListW;
					pwzCandStr += MultiByteToWideChar( g_uCodePage, 0, (LPSTR)pCandList + pCandList->dwOffset[i], -1, pwzCandStr, 256 );
				}
				dwBufLen = wideBufLen;
			}
			ImeUiCallback_Free( pCandList );
		}
	}
	return dwBufLen;
}

// 0x67149E0
static LONG WINAPI AW_ImmGetCompositionString( HIMC himc, DWORD dwIndex, LPVOID lpBuf, DWORD dwBufLen )
{
	char pszMb[COUNTOF( g_szCompositionString ) * 2];
	DWORD dwRet = ImmGetCompositionStringA( himc, dwIndex, pszMb, sizeof( pszMb ) );
	switch ( dwIndex )
	{
	case GCS_RESULTSTR:
	case GCS_COMPSTR:
		if ( dwRet )
		{
			pszMb[dwRet] = 0;
			dwRet = (DWORD)MultiByteToWideChar( g_uCodePage, 0, pszMb, -1, (LPWSTR)lpBuf, dwBufLen );
			if ( dwRet )
			{
				// Note that ImmGetCompositionString() returns number of bytes copied, regardless of the width of character.
				dwRet = ( dwRet - 1 ) * sizeof( WCHAR );
			}
		}
		break;
	case GCS_CURSORPOS:
		dwRet /= 2;
		break;
	case GCS_COMPATTR:
		{
			char pszMb2[COUNTOF( g_szCompositionString ) * 2];
			DWORD dwRet2 = ImmGetCompositionStringA( himc, GCS_COMPSTR, pszMb2, sizeof( pszMb2 ) );
			if ( !dwRet2 )
			{
				dwRet2 = ImmGetCompositionStringA( himc, GCS_RESULTSTR, pszMb2, sizeof( pszMb2 ) );
				if ( !dwRet2 )
				{
					return 0;
				}
			}
			char* pOut = (char*)lpBuf;
			for ( DWORD i = 0; i < dwRet; i++ )
			{
				*pOut++ = pszMb[i];	// copy attribute
				if ( _IsLeadByte( pszMb2[i] ) )
					i++;
			}
			dwRet = pOut - (char*)lpBuf;
		}
		break;
	}
	return dwRet;
}

// 0x6714B10
static void SendCompString()
{
	int i, iLen = lstrlen( g_szCompositionString );
	if ( ImeUiCallback_OnChar )
	{
		for ( i = 0; i < iLen; i++ )
		{
			ImeUiCallback_OnChar( g_szCompositionString[i] );
		}
		return;
	}
	for ( i = 0; i < iLen; i++ )
	{
		SendMessage( g_hwndCurr, WM_CHAR, (WPARAM)g_szCompositionString[i], 0 );
	}
}

// 0x6714B80
static DWORD GetCandidateList( HIMC himc, DWORD dwIndex, LPCANDIDATELIST* ppCandList )
{
	DWORD dwBufLen = _ImmGetCandidateList( himc, dwIndex, NULL, 0 );
	if ( dwBufLen )
	{
		*ppCandList = (LPCANDIDATELIST)ImeUiCallback_Malloc( dwBufLen );
		dwBufLen = _ImmGetCandidateList( himc, dwIndex, *ppCandList, dwBufLen );
	}
	return dwBufLen;
}

// 0x6714BD0
//
//	GetImeId( UINT uIndex )
//		returns
//	returned value:
//	0: In the following cases
//		- Non Chinese IME input locale
//		- Older Chinese IME
//		- Other error cases
//
//	Othewise:
//      When uIndex is 0 (default)
//			bit 31-24:	Major version
//			bit 23-16:	Minor version
//			bit 15-0:	Language ID
//		When uIndex is 1
//			pVerFixedInfo->dwFileVersionLS
//
//	Use IMEID_VER and IMEID_LANG macro to extract version and language information.
//
static DWORD GetImeId( UINT uIndex )
{
	static HKL hklPrev = 0;
	static DWORD dwRet[2] = { 0, 0 };

	DWORD dwVerSize;
	DWORD dwVerHandle;
	LPVOID lpVerBuffer;
	LPVOID lpVerData;
	UINT cbVerData;
	char szTmp[1024];

	if ( uIndex >= sizeof( dwRet ) / sizeof( dwRet[0] ) )
		return 0;

	HKL kl = g_hklCurrent;
	if ( hklPrev == kl )
	{
		return dwRet[uIndex];
	}
	hklPrev = kl;
	DWORD dwLang = ( (DWORD)kl & 0xffff );

	if ( !( ( kl == _CHT_HKL_NEW_PHONETIC ) || ( kl == _CHT_HKL_NEW_CHANG_JIE ) || ( kl == _CHS_HKL ) ) )
	{
		goto error;
	}

	if ( ImmGetIMEFileNameA( kl, szTmp, sizeof( szTmp ) - 1 ) <= 0 )
	{
		goto error;
	}

	if ( !_GetReadingString )	// IME that doesn't implement private API
	{
#define LCID_INVARIANT MAKELCID(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), SORT_DEFAULT)
		if ( ( CompareStringA( LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, _CHT_IMEFILENAME, -1 ) != 2 )
			&& ( CompareStringA( LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, _CHT_IMEFILENAME2, -1 ) != 2 )
			&& ( CompareStringA( LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, _CHT_IMEFILENAME3, -1 ) != 2 )
			&& ( CompareStringA( LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, _CHS_IMEFILENAME, -1 ) != 2 )
			&& ( CompareStringA( LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, _CHS_IMEFILENAME2, -1 ) != 2 )
			)
		{
			goto error;
		}
	}

	dwVerSize = GetFileVersionInfoSizeA( szTmp, &dwVerHandle );
	if ( dwVerSize )
	{
		lpVerBuffer = (LPVOID)ImeUiCallback_Malloc( dwVerSize );
		if ( lpVerBuffer )
		{
			if ( GetFileVersionInfoA( szTmp, dwVerHandle, dwVerSize, lpVerBuffer ) )
			{
				if ( VerQueryValueA( lpVerBuffer, "\\", &lpVerData, &cbVerData ) )
				{
#define pVerFixedInfo ((VS_FIXEDFILEINFO FAR*)lpVerData)
					DWORD dwVer = pVerFixedInfo->dwFileVersionMS;
					dwVer = ( dwVer & 0x00ff0000 ) << 8 | ( dwVer & 0x000000ff ) << 16;
					if ( _GetReadingString ||
						dwLang == LANG_CHT && (
						dwVer == MAKEIMEVERSION( 4, 2 ) ||
						dwVer == MAKEIMEVERSION( 4, 3 ) ||
						dwVer == MAKEIMEVERSION( 4, 4 ) ||
						dwVer == MAKEIMEVERSION( 5, 0 ) ||
						dwVer == MAKEIMEVERSION( 5, 1 ) ||
						dwVer == MAKEIMEVERSION( 5, 2 ) ||
						dwVer == MAKEIMEVERSION( 6, 0 ) )
						||
						dwLang == LANG_CHS && (
						dwVer == MAKEIMEVERSION( 4, 1 ) ||
						dwVer == MAKEIMEVERSION( 4, 2 ) ||
						dwVer == MAKEIMEVERSION( 5, 3 ) ) )
					{
						dwRet[0] = dwVer | dwLang;
						dwRet[1] = pVerFixedInfo->dwFileVersionLS;
						ImeUiCallback_Free( lpVerBuffer );
						return dwRet[0];
					}
#undef pVerFixedInfo
				}
			}
		}
		ImeUiCallback_Free( lpVerBuffer );
	}
	// The flow comes here in the following conditions
	// - Non Chinese IME input locale
	// - Older Chinese IME
	// - Other error cases
error:
	dwRet[0] = dwRet[1] = 0;
	return dwRet[uIndex];
}

// 0x6714E20
static void GetReadingString( HWND hWnd )
{
	DWORD dwId = GetImeId();
	if ( !dwId )
	{
		return;
	}

	HIMC himc;
	himc = ImmGetContext( hWnd );
	if ( !himc )
		return;

	DWORD dwlen = 0;
	DWORD dwerr = 0;
	WCHAR *wstr = 0;
	bool unicode = FALSE;
	LPINPUTCONTEXT2 lpIMC = NULL;

	if ( _GetReadingString )
	{
		BOOL bVertical;
		UINT uMaxUiLen;
		dwlen = _GetReadingString( himc, 0, NULL, (PINT)&dwerr, &bVertical, &uMaxUiLen );
		if ( dwlen )
		{
			wstr = (WCHAR*)_alloca( dwlen );
			dwlen = _GetReadingString( himc, dwlen, wstr, (PINT)&dwerr, &bVertical, &uMaxUiLen );
		}

		g_bHorizontalReading = bVertical == 0;
		unicode = true;
	}
	else	// IMEs that doesn't implement Reading String API
	{
		lpIMC = _ImmLockIMC( himc );

		// *** hacking code from Michael Yang ***

		LPBYTE p = 0;

		switch ( dwId )
		{

		case IMEID_CHT_VER42:	// New(Phonetic/ChanJie)IME98  : 4.2.x.x // Win98
		case IMEID_CHT_VER43:	// New(Phonetic/ChanJie)IME98a : 4.3.x.x // WinMe, Win2k
		case IMEID_CHT_VER44:	// New ChanJie IME98b          : 4.4.x.x // WinXP

			p = *(LPBYTE*)( (LPBYTE)_ImmLockIMCC( lpIMC->hPrivate ) + 24 );
			if ( !p ) break;
			dwlen = *(DWORD*)( p + 7 * 4 + 32 * 4 );
			dwerr = *(DWORD*)( p + 8 * 4 + 32 * 4 );
			wstr = (WCHAR*)( p + 56 );
			unicode = TRUE;
			break;

		case IMEID_CHT_VER50:	// 5.0.x.x // WinME

			p = *(LPBYTE*)( (LPBYTE)_ImmLockIMCC( lpIMC->hPrivate ) + 3 * 4 );	// PCKeyCtrlManager
			if ( !p ) break;
			p = *(LPBYTE*)( (LPBYTE)p + 1 * 4 + 5 * 4 + 4 * 2 );	// = PCReading = &STypingInfo
			if ( !p ) break;
			dwlen = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 );
			dwerr = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 + 1 * 4 );
			wstr = (WCHAR*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 );
			unicode = FALSE;
			break;

		case IMEID_CHT_VER51:	// 5.1.x.x // IME2002(w/OfficeXP)
		case IMEID_CHT_VER52:	// 5.2.x.x // (w/whistler)
		case IMEID_CHS_VER53:	// 5.3.x.x // SCIME2k or MSPY3 (w/OfficeXP and Whistler)

			p = *(LPBYTE*)( (LPBYTE)_ImmLockIMCC( lpIMC->hPrivate ) + 4 );	// PCKeyCtrlManager
			if ( !p ) break;
			p = *(LPBYTE*)( (LPBYTE)p + 1 * 4 + 5 * 4 );	// = PCReading = &STypingInfo
			if ( !p ) break;
			dwlen = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 * 2 );
			dwerr = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 * 2 + 1 * 4 );
			wstr = (WCHAR*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 );
			unicode = TRUE;
			break;

		// the code tested only with Win 98 SE (MSPY 1.5/ ver 4.1.0.21)
		case IMEID_CHS_VER41:
			{
				int offset;
				offset = ( GetImeId( 1 ) >= 0x00000002 ) ? 8 : 7;

				p = *(LPBYTE*)( (LPBYTE)_ImmLockIMCC( lpIMC->hPrivate ) + offset * 4 );
				if ( !p ) break;
				dwlen = *(DWORD*)( p + 7 * 4 + 16 * 2 * 4 );
				dwerr = *(DWORD*)( p + 8 * 4 + 16 * 2 * 4 );
				dwerr = min( dwerr, dwlen );
				wstr = (WCHAR*)( p + 6 * 4 + 16 * 2 * 1 );
				unicode = TRUE;
				break;
			}

		case IMEID_CHS_VER42:	// 4.2.x.x // SCIME98 or MSPY2 (w/Office2k, Win2k, WinME, etc)
			{
				int nTcharSize = IsNT() ? sizeof( WCHAR ) : sizeof( char );
				p = *(LPBYTE*)( (LPBYTE)_ImmLockIMCC( lpIMC->hPrivate ) + 1 * 4 + 1 * 4 + 6 * 4 );	// = PCReading = &STypintInfo
				if ( !p ) break;
				dwlen = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 * nTcharSize );
				dwerr = *(DWORD*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 + 16 * nTcharSize + 1 * 4 );
				wstr = (WCHAR*)( p + 1 * 4 + ( 16 * 2 + 2 * 4 ) + 5 * 4 );
				unicode = IsNT() ? TRUE : FALSE;
			}
		}	// switch

		g_szCandidate[0][0] = 0;
		g_szCandidate[1][0] = 0;
		g_szCandidate[2][0] = 0;
		g_szCandidate[3][0] = 0;
	}
	g_dwCount = dwlen;
	g_dwSelection = (DWORD)-1;	// do not select any char
	if ( unicode )
	{
		int i;
		for ( i = 0; (DWORD)i < dwlen; i++ )	// dwlen > 0, if known IME : yutakah
		{
			if ( dwerr <= (DWORD)i && g_dwSelection == (DWORD)-1 )
			{	// select error char
				g_dwSelection = i;
			}
			g_szCandidate[i][0] = wstr[i];
			g_szCandidate[i][1] = 0;
		}
		g_szCandidate[i][0] = 0;
	}
	else
	{
		char *p = (char*)wstr;
		int i, j;
		for ( i = 0, j = 0; (DWORD)i < dwlen; i++, j++ )	// dwlen > 0, if known IME : yutakah
		{
			if ( dwerr <= (DWORD)i && g_dwSelection == (DWORD)-1 )
			{
				g_dwSelection = (DWORD)j;
			}
			MultiByteToWideChar( g_uCodePage, 0, p + i, 1 + ( _IsLeadByte( p[i] ) ? 1 : 0 ),
				g_szCandidate[j], 1 );
			if ( _IsLeadByte( p[i] ) )
			{
				i++;
			}
		}
		g_szCandidate[j][0] = 0;
		g_dwCount = j;
	}
	if ( !_GetReadingString )
	{
		_ImmUnlockIMCC( lpIMC->hPrivate );
		_ImmUnlockIMC( himc );
		GetReadingWindowOrientation( dwId );
	}
	ImmReleaseContext( hWnd, himc );

	g_bReadingWindow = true;
	if ( g_bHorizontalReading )
	{
		g_iReadingError = -1;
		g_szReadingString[0] = 0;
		for ( UINT i = 0; i < g_dwCount; i++ )
		{
			if ( g_dwSelection == (DWORD)i )
				g_iReadingError = lstrlen( g_szReadingString );
			lstrcat( g_szReadingString, g_szCandidate[i] );
		}
	}
	g_uCandPageSize = MAX_CANDLIST;
}

// The hot key table is a file-level static defined here, in front of its only user, as in the
// later version of the file: in .data it lies behind the statics of ImeUi_ProcessMessage and
// ahead of those of ImeUi_ToggleLanguageBar.  (20 entries, no m_bAlt yet.)
static struct													// 0x67190C8
{
	bool m_bCtrl;
	bool m_bShift;
	UINT m_uVk;
}
aHotKeys[] =
{
	{ false,	false,	VK_APPS },
	{ true,		false,	'8' },
	{ true,		false,	'Y' },
	{ true,		false,	VK_DELETE },
	{ true,		false,	VK_F7 },
	{ true,		false,	VK_F9 },
	{ true,		false,	VK_F10 },
	{ true,		false,	VK_F11 },
	{ true,		false,	VK_F12 },
	{ false,	false,	VK_F2 },
	{ false,	false,	VK_F3 },
	{ false,	false,	VK_F4 },
	{ false,	false,	VK_F5 },
	{ false,	false,	VK_F10 },
	{ false,	true,	VK_F6 },
	{ false,	true,	VK_F7 },
	{ false,	true,	VK_F8 },
	{ true,		true,	VK_F10 },
	{ true,		false,	VK_SPACE },
	{ true,		false,	VK_BACK },
};

// 0x6715260
//
// Ignores specific keys when IME is on. Returns true if the message is a hot key to ignore.
// - Caller doesn't have to check whether IME is on.
// - This function must be called before TranslateMessage() is called.
//
bool ImeUi_IgnoreHotKey( const MSG* pmsg )
{
	if ( !g_bInitialized || !pmsg )
		return false;

	if ( pmsg->wParam == VK_PROCESSKEY && ( pmsg->message == WM_KEYDOWN || pmsg->message == WM_SYSKEYDOWN ) )
	{
		bool bCtrl, bShift;
		UINT uVkReal = ImmGetVirtualKey( pmsg->hwnd );
		bCtrl = ( GetKeyState( VK_CONTROL ) & 0x8000 ) ? true : false;
		bShift = ( GetKeyState( VK_SHIFT ) & 0x8000 ) ? true : false;
		for ( int i = 0; i < COUNTOF( aHotKeys ); i++ )
		{
			if ( aHotKeys[i].m_bCtrl == bCtrl &&
				aHotKeys[i].m_bShift == bShift &&
				aHotKeys[i].m_uVk == uVkReal )
				return true;
		}
	}
	return false;
}

// 0x67152F0
void ImeUi_FinalizeString( bool bSend )
{
	HIMC himc;
	static bool bProcessing = false;	// to avoid infinite recursion
	if ( !g_bInitialized || NULL == ( himc = ImmGetContext( g_hwndCurr ) ) )
		return;
	if ( bProcessing )
	{
		ImmReleaseContext( g_hwndCurr, himc );
		return;
	}
	bProcessing = true;

	if ( g_dwIMELevel == 2 && bSend )
	{
		// Send composition string to app.
		LONG lRet = lstrlen( g_szCompositionString );
		_SendCompString();
	}

	InitCompStringData();
	// clear composition string in IME
	ImmNotifyIME( himc, NI_COMPOSITIONSTR, CPS_CANCEL, 0 );
	// the following line is necessary as Korean IME doesn't close cand list when comp string is cancelled.
	ImmNotifyIME( himc, NI_CLOSECANDIDATE, 0, 0 );
	ImmReleaseContext( g_hwndCurr, himc );
	bProcessing = false;
}

// 0x6715390
static void SetSupportLevel( DWORD dwImeLevel )
{
	if ( dwImeLevel < 2 || 3 < dwImeLevel )
		return;
	if ( GETPRIMLANG() == LANG_KOREAN )
	{
		dwImeLevel = 3;
	}
	g_dwIMELevel = dwImeLevel;
	// cancel current composition string.
	ImeUi_FinalizeString( true );
	SetCompStringColor();
}

// 0x67153D0
static void SetCompStringColor()
{
	// change color setting according to current IME level.
	DWORD dwTranslucency = ( g_dwIMELevel == 2 ) ? 0xff000000 : ( (DWORD)gSkinIME.compTranslucence << 24 );
	gSkinCompStr.colorInput = dwTranslucency | gSkinIME.compColorInput;
	gSkinCompStr.colorTargetConv = dwTranslucency | gSkinIME.compColorTargetConv;
	gSkinCompStr.colorConverted = dwTranslucency | gSkinIME.compColorConverted;
	gSkinCompStr.colorTargetNotConv = dwTranslucency | gSkinIME.compColorTargetNotConv;
	gSkinCompStr.colorInputErr = dwTranslucency | gSkinIME.compColorInputErr;
}

// 0x6715440
void ImeUi_SetSupportLevel( DWORD dwImeLevel )
{
	if ( !g_bInitialized )
		return;
	g_dwIMELevelSaved = dwImeLevel;
	SetSupportLevel( dwImeLevel );
}

// 0x6715460
void ImeUi_SetAppearance( const IMEUI_APPEARANCE* pia )
{
	if ( !g_bInitialized || NULL == pia )
		return;
	gSkinIME = *pia;
	gSkinIME.symbolColor &= 0xffffff;	// mask translucency
	gSkinIME.symbolColorOff &= 0xffffff;	// mask translucency
	gSkinIME.symbolColorText &= 0xffffff;	// mask translucency
	gSkinIME.compColorInput &= 0xffffff;	// mask translucency
	gSkinIME.compColorTargetConv &= 0xffffff;	// mask translucency
	gSkinIME.compColorConverted &= 0xffffff;	// mask translucency
	gSkinIME.compColorTargetNotConv &= 0xffffff;	// mask translucency
	gSkinIME.compColorInputErr &= 0xffffff;	// mask translucency
	SetCompStringColor();
}

// 0x67154C0
static void CheckToggleState()
{
	CheckInputLocale();

	g_bIme = ImmIsIME( g_hklCurrent ) != 0;
	g_bChineseIME = ( GETPRIMLANG() == LANG_CHINESE ) && g_bIme;

	HIMC himc = ImmGetContext( g_hwndCurr );
	if ( himc )
	{
		if ( g_bChineseIME )
		{
			DWORD dwConvMode, dwSentMode;
			ImmGetConversionStatus( himc, &dwConvMode, &dwSentMode );
			g_dwState = ( dwConvMode & IME_CMODE_NATIVE ) ? IMEUI_STATE_ON : IMEUI_STATE_ENGLISH;
		}
		else
		{
			g_dwState = ( g_bIme && ImmGetOpenStatus( himc ) != 0 ) ? IMEUI_STATE_ON : IMEUI_STATE_OFF;
		}
		ImmReleaseContext( g_hwndCurr, himc );
	}
	else
		g_dwState = IMEUI_STATE_OFF;
}

// 0x67155A0
void ImeUi_SetInsertMode( bool bInsert )
{
	if ( !g_bInitialized )
		return;
	g_bInsertMode = bInsert;
}

// 0x67155C0
bool ImeUi_GetCaretStatus()
{
	return !g_bInitialized || !g_szCompositionString[0];
}

// 0x67155E0
void ImeUi_SetScreenDimension( UINT width, UINT height )
{
	if ( !g_bInitialized )
		return;
	g_screenWidth = width;
	g_screenHeight = height;
}

// 0x6715600
static void DrawImeIndicator()
{
	bool bOn = g_dwState != IMEUI_STATE_OFF;

	IMEUI_VERTEX PieData[16];
	float SizeOfPie = (float)gSkinIME.symbolHeight;

	memset( PieData, 0, sizeof( PieData ) );

	switch ( gSkinIME.symbolPlacement )
	{
	case 0:	// vertical centering IME indicator
		{
			if ( SizeOfPie + g_CaretInfo.margins.right + 4 > g_screenWidth )
			{
				PieData[0].sx = ( -SizeOfPie / 2 ) + g_CaretInfo.margins.left - 4;
				PieData[0].sy = (float)g_CaretInfo.margins.bottom - gSkinIME.symbolHeight / 2;
			}
			else
			{
				PieData[0].sx = -( SizeOfPie / 2 ) + g_CaretInfo.margins.right + gSkinIME.symbolHeight + 4;
				PieData[0].sy = (float)g_CaretInfo.margins.bottom - gSkinIME.symbolHeight / 2;
			}
			break;
		}
	case 1:	// upperleft
		PieData[0].sx = 4 + ( SizeOfPie / 2 );
		PieData[0].sy = 4 + ( SizeOfPie / 2 );
		break;
	case 2:	// upperright
		PieData[0].sx = g_screenWidth - ( 4 + ( SizeOfPie / 2 ) );
		PieData[0].sy = 4 + ( SizeOfPie / 2 );
		break;
	case 3:	// lowerright
		PieData[0].sx = g_screenWidth - ( 4 + ( SizeOfPie / 2 ) );
		PieData[0].sy = g_screenHeight - ( 4 + ( SizeOfPie / 2 ) );
		break;
	case 4:	// lowerleft
		PieData[0].sx = 4 + ( SizeOfPie / 2 );
		PieData[0].sy = g_screenHeight - ( 4 + ( SizeOfPie / 2 ) );
		break;
	}
	PieData[0].rhw = 1.0f;
	if ( bOn )
	{
		if ( GetTickCount() - lastSwirl > 250 )
		{
			swirl++;
			lastSwirl = GetTickCount();
			if ( swirl > 13 )
				swirl = 0;
		}
	}
	else
		swirl = 0;
	for ( int t1 = 1; t1 < 16; t1++ )
	{
		float radian = 2.0f * 3.1415926f * ( t1 - 1 + ( bOn * swirl ) ) / 14.0f;
		PieData[t1].sx = (float)( PieData[0].sx + SizeOfPie / 2 * cos( radian ) );
		PieData[t1].sy = (float)( PieData[0].sy + SizeOfPie / 2 * sin( radian ) );
		PieData[t1].rhw = 1.0f;
	}

	PieData[0].color = 0xffffff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
	if ( !gSkinIME.symbolColor && bOn )
	{
		{
			PieData[1].color = 0xff0000 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[2].color = 0xff3000 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[3].color = 0xff6000 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[4].color = 0xff9000 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[5].color = 0xffC000 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[6].color = 0xffff00 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[7].color = 0xC0ff00 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[8].color = 0x90ff00 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[9].color = 0x60ff00 + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[10].color = 0x30c0ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[11].color = 0x00a0ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[12].color = 0x3090ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[13].color = 0x6060ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[14].color = 0x9030ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
			PieData[15].color = 0xc000ff + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
		}
	}
	else
	{
		DWORD dwColor = bOn ? gSkinIME.symbolColor : gSkinIME.symbolColorOff;
		for ( int t1 = 1; t1 < 16; t1++ )
		{
			PieData[t1].color = dwColor + ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 );
		}
	}

	ImeUiCallback_DrawFans( PieData, 16 );

	float fHeight = gSkinIME.symbolHeight * 0.625f;

	// fix for Ent Gen #120 - reduce the height of character when Korean IME is on
	if ( GETPRIMLANG() == LANG_KOREAN && bOn )
	{
		fHeight *= 0.8f;
	}

	if ( gSkinIME.symbolFont )
	{
		// GOS deals height in points that is 1/72nd inch and assumes display device is 96dpi.
		fHeight = fHeight * 96 / 72;
		gSkinIME.symbolFont->SetHeight( (UINT)fHeight );
		gSkinIME.symbolFont->SetColor( ( ( (DWORD)gSkinIME.symbolTranslucence ) << 24 ) | gSkinIME.symbolColorText );

		//
		// draw the proper symbol over the fan
		//
		DWORD w, h;
		LPCTSTR cszSymbol = ( g_dwState == IMEUI_STATE_ON ) ? g_pszIndicatior : g_aszIndicator[0];

		gSkinIME.symbolFont->GetTextExtent( cszSymbol, &w, &h );
		gSkinIME.symbolFont->SetPosition( (int)( PieData[0].sx ) - w / 2, (int)( PieData[0].sy ) - h / 2 );
		gSkinIME.symbolFont->DrawText( cszSymbol );
	}
}

// 0x6715AA0
static void GetReadingWindowOrientation( DWORD dwId )
{
	g_bHorizontalReading = ( g_hklCurrent == _CHS_HKL ) || ( g_hklCurrent == _CHT_HKL_NEW_CHANG_JIE ) || ( dwId == 0 );
	if ( !g_bHorizontalReading && IMEID_LANG( dwId ) == LANG_CHT )
	{
		char szRegPath[MAX_PATH];
		HKEY hkey;
		DWORD dwVer = IMEID_VER( dwId );
		lstrcpyA( szRegPath, "software\\microsoft\\windows\\currentversion\\" );
		lstrcatA( szRegPath, ( dwVer >= MAKEIMEVERSION( 5, 1 ) ) ? "MSTCIPH" : "TINTLGNT" );
		LONG lRc = RegOpenKeyExA( HKEY_CURRENT_USER, szRegPath, 0, KEY_READ, &hkey );
		if ( lRc == ERROR_SUCCESS )
		{
			DWORD dwSize = sizeof( DWORD ), dwMapping, dwType;
			lRc = RegQueryValueExA( hkey, "keyboard mapping", NULL, &dwType, (PBYTE)&dwMapping, &dwSize );
			if ( lRc == ERROR_SUCCESS )
			{
				if (
					( dwVer <= MAKEIMEVERSION( 5, 0 ) &&
					  ( (BYTE)dwMapping == 0x22 || (BYTE)dwMapping == 0x23 )
					) ||
					( ( dwVer == MAKEIMEVERSION( 5, 1 ) || dwVer == MAKEIMEVERSION( 5, 2 ) ) &&
					  (BYTE)dwMapping >= 0x22 && (BYTE)dwMapping <= 0x24
					)
				   )
				{
					g_bHorizontalReading = true;
				}
			}
			RegCloseKey( hkey );
		}
	}
}

// 0x6715BD0
void ImeUi_ToggleLanguageBar( BOOL bRestore )
{
	static BOOL prevRestore = TRUE;
	bool bCheck = ( prevRestore == TRUE || bRestore == TRUE );
	prevRestore = bRestore;
	if ( !bCheck )
		return;

	static int iShowStatusWindow = -1;
	if ( iShowStatusWindow == -1 )
	{
		iShowStatusWindow = IsNT() && g_osi.dwMajorVersion >= 5 &&
			( g_osi.dwMinorVersion > 1 || ( g_osi.dwMinorVersion == 1 && lstrlenA( g_osi.szCSDVersion ) ) ) ? 1 : 0;
	}
	HWND hwndImeDef = ImmGetDefaultIMEWnd( g_hwndCurr );
	if ( hwndImeDef && bRestore && iShowStatusWindow )
		SendMessageA( hwndImeDef, WM_IME_CONTROL, IMC_OPENSTATUSWINDOW, 0 );
	HRESULT hr;
	hr = CoInitialize( NULL );
	if ( SUCCEEDED( hr ) )
	{
		ITfLangBarMgr* plbm = NULL;
		hr = CoCreateInstance( CLSID_TF_LangBarMgr, NULL, CLSCTX_INPROC_SERVER, IID_ITfLangBarMgr, (void**)&plbm );
		if ( SUCCEEDED( hr ) && plbm )
		{
			DWORD dwCur;
			if ( bRestore )
			{
				if ( g_dwPrevFloat )
					hr = plbm->ShowFloating( g_dwPrevFloat );
			}
			else
			{
				hr = plbm->GetShowFloatingStatus( &dwCur );
				if ( SUCCEEDED( hr ) )
					g_dwPrevFloat = dwCur;
				if ( !( g_dwPrevFloat & TF_SFT_DESKBAND ) )
				{
					hr = plbm->ShowFloating( TF_SFT_HIDDEN );
				}
			}
			plbm->Release();
		}
		CoUninitialize();
	}
	if ( hwndImeDef && !bRestore )
	{
		SendMessageA( hwndImeDef, WM_IME_CONTROL, IMC_CLOSESTATUSWINDOW, 0 );
	}
}

// 0x6715D30
static void SetImeApi()
{
	_GetReadingString = NULL;
	_ShowReadingWindow = NULL;
	char szImeFile[MAX_PATH + 1];
	if ( ImmGetIMEFileNameA( g_hklCurrent, szImeFile, sizeof( szImeFile ) - 1 ) <= 0 )
		return;
	HMODULE hIme = LoadLibraryA( szImeFile );
	if ( !hIme )
		return;
	_GetReadingString = (UINT (WINAPI*)( HIMC, UINT, LPWSTR, PINT, BOOL*, PUINT ))
		( GetProcAddress( hIme, "GetReadingString" ) );
	_ShowReadingWindow = (BOOL (WINAPI*)( HIMC himc, BOOL ))
		( GetProcAddress( hIme, "ShowReadingWindow" ) );
}

// 0x6715DA0
static void CheckInputLocale()
{
	static HKL hklPrev = 0;
	g_hklCurrent = GetKeyboardLayout( 0 );
	if ( hklPrev == g_hklCurrent )
	{
		return;
	}
	hklPrev = g_hklCurrent;
	switch ( GETPRIMLANG() )
	{
	// Simplified Chinese
	case LANG_CHINESE:
		g_bVerticalCand = true;
		switch ( GETSUBLANG() )
		{
		case SUBLANG_CHINESE_SIMPLIFIED:
			g_pszIndicatior = g_aszIndicator[INDICATOR_CHS];
			g_bVerticalCand = GetImeId() == 0;
			break;
		case SUBLANG_CHINESE_TRADITIONAL:
			g_pszIndicatior = g_aszIndicator[INDICATOR_CHT];
			break;
		default:	// unsupported sub-language
			g_pszIndicatior = g_aszIndicator[INDICATOR_NON_IME];
			break;
		}
		break;
	// Korean
	case LANG_KOREAN:
		g_pszIndicatior = g_aszIndicator[INDICATOR_KOREAN];
		g_bVerticalCand = false;
		break;
	// Japanese
	case LANG_JAPANESE:
		g_pszIndicatior = g_aszIndicator[INDICATOR_JAPANESE];
		g_bVerticalCand = true;
		break;
	default:
		g_pszIndicatior = g_aszIndicator[INDICATOR_NON_IME];
	}
	char szCodePage[8];
	GetLocaleInfoA( MAKELCID( GETLANG(), SORT_DEFAULT ), LOCALE_IDEFAULTANSICODEPAGE, szCodePage, COUNTOF( szCodePage ) );
	g_uCodePage = _strtoul( szCodePage, NULL, 0 );
	for ( int i = 0; i < 256; i++ )
	{
		LeadByteTable[i] = (BYTE)IsDBCSLeadByteEx( g_uCodePage, (BYTE)i );
	}
}

// 0x6715EC0
static unsigned long _strtoul( LPCSTR psz, LPTSTR*, int )
{
	if ( !psz )
		return 0;

	ULONG ulRet = 0;
	if ( psz[0] == '0' && ( psz[1] == 'x' || psz[1] == 'X' ) )
	{
		psz += 2;
		ULONG ul = 0;
		while ( *psz )
		{
			if ( '0' <= *psz && *psz <= '9' )
				ul = *psz - '0';
			else if ( 'A' <= *psz && *psz <= 'F' )
				ul = *psz - 'A' + 10;
			else if ( 'a' <= *psz && *psz <= 'f' )
				ul = *psz - 'a' + 10;
			else
				break;
			ulRet = ulRet * 16 + ul;
			psz++;
		}
	}
	else
	{
		while ( *psz && ( '0' <= *psz && *psz <= '9' ) )
		{
			ulRet = ulRet * 10 + ( *psz - '0' );
			psz++;
		}
	}
	return ulRet;
}

// 0x6715F60
void ImeUi_SetWindow( HWND hwnd )
{
	g_hwndCurr = hwnd;
}
