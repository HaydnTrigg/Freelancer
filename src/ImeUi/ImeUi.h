//--------------------------------------------------------------------------------------
// File: ImeUi.h
//
// Public interface of Microsoft's ImeUi library as it must have looked in 2002
// (reconstructed from imeui.dll and the later DXUT version of the header).
//
// Differences from the DXUT version: every callback is __cdecl, there is a sixth
// callback (ImeUiCallback_OnKey), IMEUI_APPEARANCE is 0x3C bytes (no caret fields),
// ImeUi_ProcessMessage takes lParam by value.
//--------------------------------------------------------------------------------------
#ifndef _IMEUI_H_
#define _IMEUI_H_

#include <windows.h>

class CImeUiFont_Base
{
public:
	virtual void SetHeight( UINT uHeight ) {};	// for backward compatibility
	virtual void SetColor( DWORD color ) = 0;
	virtual void SetPosition( int x, int y ) = 0;
	virtual void GetTextExtent( LPCTSTR szText, DWORD* puWidth, DWORD* puHeight ) = 0;
	virtual void DrawText( LPCTSTR pszText ) = 0;
};

// (the tag is part of the exported name ?GetDefaultAppearance@IMEFocus@@QAEPBU_IMEUI_APPEARANCE@@XZ)
typedef struct _IMEUI_APPEARANCE
{
	// symbol (Henkan-kyu)
	DWORD		symbolColor;				// +0x00
	DWORD		symbolColorOff;				// +0x04
	DWORD		symbolColorText;			// +0x08
	BYTE		symbolHeight;				// +0x0C
	BYTE		symbolTranslucence;			// +0x0D
	BYTE		symbolPlacement;			// +0x0E
	CImeUiFont_Base* symbolFont;			// +0x10

	// candidate list
	DWORD		candColorBase;				// +0x14
	DWORD		candColorBorder;			// +0x18
	DWORD		candColorText;				// +0x1C

	// composition string
	DWORD		compColorInput;				// +0x20
	DWORD		compColorTargetConv;		// +0x24
	DWORD		compColorConverted;			// +0x28
	DWORD		compColorTargetNotConv;		// +0x2C
	DWORD		compColorInputErr;			// +0x30
	BYTE		compTranslucence;			// +0x34
	DWORD		compColorText;				// +0x38
} IMEUI_APPEARANCE;							// 0x3C bytes (no caretWidth / caretYMargin yet)

typedef struct _IMEUI_VERTEX	// D3DTLVERTEX compatible
{
	float		sx;
	float		sy;
	float		sz;
	float		rhw;
	DWORD		color;
	DWORD		specular;
	float		tu;
	float		tv;
} IMEUI_VERTEX;					// 0x20 bytes

// IME States
#define IMEUI_STATE_OFF		0
#define IMEUI_STATE_ON		1
#define IMEUI_STATE_ENGLISH	2

// IME const
#define MAX_CANDLIST 10

bool	ImeUi_Initialize( HWND hwnd, bool bDisable = false );							// 0x67145B0
void	ImeUi_SetAppearance( const IMEUI_APPEARANCE* pia );								// 0x6715460
bool	ImeUi_IgnoreHotKey( const MSG* pmsg );											// 0x6715260
LPARAM	ImeUi_ProcessMessage( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool* trapped );	// 0x67139A0
void	ImeUi_SetScreenDimension( UINT width, UINT height );							// 0x67155E0
void	ImeUi_RenderUI( bool bDrawCompAttr = true, bool bDrawOtherUi = true );			// 0x6712F70
void	ImeUi_SetCaretPosition( UINT x, UINT y );										// 0x67144A0
void	ImeUi_SetCompStringAppearance( CImeUiFont_Base* pFont, DWORD color, const RECT* prc );	// 0x67144C0
bool	ImeUi_GetCaretStatus();															// 0x67155C0
void	ImeUi_SetInsertMode( bool bInsert );											// 0x67155A0
DWORD	ImeUi_GetState();																// 0x6714530
void	ImeUi_EnableIme( bool bEnable );												// 0x6714550
void	ImeUi_FinalizeString( bool bSend = false );										// 0x67152F0
void	ImeUi_ToggleLanguageBar( BOOL bRestore );										// 0x6715BD0
void	ImeUi_SetSupportLevel( DWORD dwImeLevel );										// 0x6715440
void	ImeUi_SetWindow( HWND hwnd );													// 0x6715F60

// Callbacks, to be set by the application before ImeUi_Initialize() (all __cdecl in this version)
extern void	(*ImeUiCallback_DrawRect)( int x1, int y1, int x2, int y2, DWORD color );	// 0x671B7AC
extern void*	(*ImeUiCallback_Malloc)( size_t bytes );								// 0x671B408
extern void	(*ImeUiCallback_Free)( void* ptr );											// 0x671B404
extern void	(*ImeUiCallback_DrawFans)( const IMEUI_VERTEX* paVertex, UINT uNum );		// 0x671BACC
extern void	(*ImeUiCallback_OnChar)( WCHAR wc );										// 0x671CEF0
extern void	(*ImeUiCallback_OnKey)( UINT vk );											// 0x671CF8C (not in the DXUT version: key-down notification used instead of WM_KEYDOWN/WM_KEYUP messages)

#endif // _IMEUI_H_
