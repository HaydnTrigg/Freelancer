// IMEFocus.h - keyboard focus / window message dispatcher of the IME aware input boxes
// (imeui.dll).  The application derives from IMEFocus and supplies the two drawing
// primitives; there is one instance (IMEFocus::GetSingleton).
#ifndef IMEFOCUS_H
#define IMEFOCUS_H

#pragma warning(disable : 4786)

#include <windows.h>
#include <list>
#include "ImeUi.h"
#include "InputBox.h"	// CCaret, CInputBox, IMEInputBox: defined ahead of IMEFocus in the original header

#ifndef IMEUI_API
#define IMEUI_API __declspec(dllexport)
#endif

//--------------------------------------------------------------------------
// IMEFocus                                                   sizeof == 0x18
//--------------------------------------------------------------------------
struct IMEUI_API IMEFocus
{
	IMEFocus(HWND hwnd);
	virtual ~IMEFocus();													// vtbl 00

	static IMEFocus* GetSingleton();

	void Draw(void* pContext);
	CImeUiFont_Base* GetSymbolFont();
	void SetSupportLevel(int iLevel);
	void RevertLevel3Drawing(bool bRevert);
	bool IsImeAvailable() const				{ return m_bImeAvailable; }
	bool HasRevertedLevel3Drawing() const	{ return m_bRevertLevel3Drawing; }
	bool IgnoreHotKey(const MSG* pMsg) const;

	IMEInputBox* RegisterInputBox(IMEInputBox* pBox);
	IMEInputBox* GetFocus() const;
	int NumInputBoxes() const;
	IMEInputBox* GetInputBox(int iIndex) const;
	IMEInputBox* RemoveInputBox(int iIndex);
	IMEInputBox* RemoveInputBox(IMEInputBox* pBox);

	bool WndProc(HWND hwnd, UINT uMsg, UINT wParam, LONG lParam, int* pResult);
	const IMEUI_APPEARANCE* GetDefaultAppearance();

	// drawing primitives of the application
	virtual void DrawRect(int x1, int y1, int x2, int y2, DWORD color) = 0;				// vtbl 04
	virtual void DrawSymbol(const WCHAR* pszText, DWORD color,
							const IMEUI_VERTEX* paVertex, UINT uNum) = 0;				// vtbl 08

	virtual void OnSize(HWND hwnd, UINT wParam, LONG lParam);				// vtbl 0C
	virtual void OnSetFocus();												// vtbl 10
	virtual void OnKillFocus();												// vtbl 14
	virtual bool OnMouseMove(HWND hwnd, UINT wParam, LONG lParam);			// vtbl 18
	virtual bool OnLButtonDown(HWND hwnd, UINT wParam, LONG lParam);		// vtbl 1C
	virtual bool OnLButtonUp(HWND hwnd, UINT wParam, LONG lParam);			// vtbl 20
	virtual bool OnChar(UINT uChar);										// vtbl 24
	virtual bool OnKeyDown(UINT uKey);										// vtbl 28
	virtual void SetFocus(IMEInputBox* pBox, bool bForce);					// vtbl 2C

	typedef std::list<IMEInputBox*> InputBoxList;

	InputBoxList	m_InputBoxes;				// 04
	IMEInputBox*	m_pFocus;					// 10
	bool			m_bUnused;					// 14  only ever cleared
	bool			m_bRevertLevel3Drawing;		// 15
	bool			m_bUnicodeWindow;			// 16
	bool			m_bImeAvailable;			// 17
};

#endif // IMEFOCUS_H
