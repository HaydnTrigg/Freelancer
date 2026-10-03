// InputBoxFont.h - helpers shared by the wrapper classes of imeui.dll
// (second object file of the DLL, 0x67120F0-0x67125DF)
#ifndef INPUTBOXFONT_H
#define INPUTBOXFONT_H

#include <windows.h>
#include "ImeUi.h"

struct IMEInputBox;

BOOL GetTextExtentPoint32_W(HDC hdc, LPCWSTR psz, int cch, SIZE* psize);	// 0x67120F0
DWORD StrToDword(const WCHAR* psz, WCHAR** ppEnd, int base);				// 0x67121E0
const WCHAR* LoadResString(HINSTANCE hInst, UINT id);						// 0x67122A0
void HideLanguageBar();														// 0x6712310
void RestoreLanguageBar();													// 0x6712380

//--------------------------------------------------------------------------
// GDI font of an IMEInputBox                                 sizeof == 0x5C
//
// The inline members are what IMEInputBox needs to match:
//   GetHFont()            IMEInputBox::GetHFont        (Update + m_hFont)
//   GetLogFont()          IMEInputBox::GetFont
//   GetTextExtentPoint()  IMEInputBox::CalcCaretPos    (argument evaluation
//                         order and the register use of the target only come
//                         out with this helper inlined)
//--------------------------------------------------------------------------
class CInputBoxFont : public CImeUiFont_Base
{
public:
	CInputBoxFont(IMEInputBox* pBox);								// 0x67123D0
	~CInputBoxFont();												// 0x6712440

	virtual void SetHeight(UINT uHeight);							// 0x6712510
	virtual void SetColor(DWORD color);								// 0x6712530
	virtual void SetPosition(int x, int y);							// 0x6712540
	virtual void GetTextExtent(LPCWSTR szText, DWORD* puWidth, DWORD* puHeight);	// 0x6712560
	virtual void DrawText(LPCWSTR pszText);							// 0x6712410

	void Update();													// 0x6712480
	void SetLogFont(const LOGFONTA* plf);							// 0x67124D0

	HDC GetHDC()					{ Update(); return m_hDC; }
	HFONT GetHFont()				{ Update(); return m_hFont; }
	const LOGFONTA* GetLogFont()	{ return &m_lf; }
	bool GetTextExtentPoint(LPCWSTR psz, int cch, POINT* ppt)
	{
		bool bRet = false;
		if (psz && *psz)
		{
			Update();
			bRet = GetTextExtentPoint32_W(m_hDC, psz, cch, (SIZE*)ppt) != 0;
		}
		return bRet;
	}

private:
	HDC				m_hDC;		// 04
	HFONT			m_hFont;	// 08
	LOGFONTA		m_lf;		// 0C
	bool			m_bDirty;	// 48
	DWORD			m_color;	// 4C
	int				m_x;		// 50
	int				m_y;		// 54
	IMEInputBox*	m_pBox;		// 58
};

#endif // INPUTBOXFONT_H
