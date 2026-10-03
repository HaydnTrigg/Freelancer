// IMEFocus.cpp - first object file of imeui.dll (0x6711000-0x67120EF)
//
//   0x6711000-0x67119F3  the functions of this file, in address order
//   0x6711A00-0x6711A5F  std::list<IMEInputBox*> instantiations
//   0x6711A60-0x67120EF  inline and compiler generated members of the exported classes of
//                        IMEFocus.h (CCaret, CInputBox, IMEInputBox, IMEFocus).  The original
//                        object was the one that created the precompiled header, which is why
//                        this block sits behind the file's own functions.
//
// Compiler: VC6 SP5 + Processor Pack, /O2 /GX (no /G6).

#include "IMEFocus.h"
#include "InputBoxFont.h"
#include "LangBarMgr.h"
#include <imm.h>
#include <malloc.h>

// true when at least one of the installed keyboard layouts is an IME
bool HasImeKeyboardLayout()
{
	bool bIme = false;

	UINT uCount = GetKeyboardLayoutList(0, NULL);
	if (uCount)
	{
		HKL* pList = new HKL[uCount];

		uCount = GetKeyboardLayoutList(uCount, pList);
		if (uCount)
		{
			for (UINT i = 0; i < uCount; i++)
			{
				HKL hkl = pList[i];
				if (ImmIsIME(hkl))
				{
					bIme = true;
					break;
				}
			}
		}
		delete [] pList;
	}
	return bIme;
}

//--------------------------------------------------------------------------
// The "font" handed to the ImeUi library for the IME indicator symbol.  It only
// remembers what the library wanted to draw; IMEFocus::DrawSymbol does the work.
//--------------------------------------------------------------------------
class CSymbolFont : public CImeUiFont_Base
{
public:
	CSymbolFont()
	{
		m_szText[0] = 0;
		m_color = 0xFFFFFFFF;
	}

	virtual void SetColor(DWORD color)		{ m_color = color; }
	virtual void SetPosition(int x, int y)	{}
	virtual void GetTextExtent(LPCWSTR szText, DWORD* puWidth, DWORD* puHeight)
	{
		*puWidth = 0;
		*puHeight = 0;
	}
	virtual void DrawText(LPCWSTR pszText)
	{
		wcsncpy(m_szText, pszText, 5);
		m_szText[4] = 0;
	}
	// sixth vtable slot: one argument, does nothing (name unknown).  SetHeight is not
	// overridden, the first slot is CImeUiFont_Base::SetHeight.
	virtual void Reserved(DWORD dwUnused)	{}

	WCHAR	m_szText[5];	// 04
	DWORD	m_color;		// 10
};

static CSymbolFont g_SymbolFont;
static IMEFocus* g_pFocus = NULL;

//--------------------------------------------------------------------------
// callbacks of the ImeUi library
//--------------------------------------------------------------------------
void DrawRectCallback(int x1, int y1, int x2, int y2, DWORD color)
{
	if (g_pFocus)
		g_pFocus->DrawRect(x1, y1, x2, y2, color);
}

void DrawFansCallback(const IMEUI_VERTEX* paVertex, UINT uNum)
{
	if (g_pFocus)
		g_pFocus->DrawSymbol(g_SymbolFont.m_szText, g_SymbolFont.m_color, paVertex, uNum);
}

void OnCharCallback(WCHAR wc)
{
	if (g_pFocus)
		g_pFocus->OnChar(wc);
}

void OnKeyDownCallback(UINT vk)
{
	if (g_pFocus)
		g_pFocus->OnKeyDown(vk);
}

//--------------------------------------------------------------------------
// IMEFocus
//--------------------------------------------------------------------------
IMEFocus* IMEFocus::GetSingleton()
{
	return g_pFocus;
}

IMEFocus::~IMEFocus()
{
	SetFocus(NULL, false);
	m_InputBoxes.clear();
	g_pFocus = NULL;
	RestoreLanguageBar();
}

IMEFocus::IMEFocus(HWND hwnd)
	: m_pFocus(NULL), m_bUnused(false), m_bRevertLevel3Drawing(false)
{
	g_pFocus = this;

	ImeUiCallback_DrawRect = DrawRectCallback;
	ImeUiCallback_Malloc = malloc;
	ImeUiCallback_Free = free;
	ImeUiCallback_DrawFans = DrawFansCallback;
	ImeUiCallback_OnChar = OnCharCallback;
	ImeUiCallback_OnKey = OnKeyDownCallback;

	m_bImeAvailable = ImeUi_Initialize(hwnd, false);
	if (m_bImeAvailable)
		m_bImeAvailable = HasImeKeyboardLayout();

	ImeUi_SetSupportLevel(2);
	HideLanguageBar();

	m_bUnicodeWindow = IsWindowUnicode(hwnd) != 0;

	RECT rc;
	GetClientRect(hwnd, &rc);
	ImeUi_SetScreenDimension(rc.right, rc.bottom);
}

void IMEFocus::Draw(void* pContext)
{
	if (m_bRevertLevel3Drawing)
		ImeUi_RenderUI(true, false);

	for (InputBoxList::iterator it = m_InputBoxes.begin(); it != m_InputBoxes.end(); ++it)
		(*it)->Draw(pContext);

	if (m_bRevertLevel3Drawing)
		ImeUi_RenderUI(false, true);
	else
		ImeUi_RenderUI(true, true);
}

CImeUiFont_Base* IMEFocus::GetSymbolFont()
{
	return &g_SymbolFont;
}

void IMEFocus::SetSupportLevel(int iLevel)
{
	ImeUi_SetSupportLevel(iLevel);
}

void IMEFocus::RevertLevel3Drawing(bool bRevert)
{
	m_bRevertLevel3Drawing = bRevert;
}

bool IMEFocus::IgnoreHotKey(const MSG* pMsg) const
{
	if (!m_InputBoxes.size())
		return false;

	return ImeUi_IgnoreHotKey(pMsg);
}

IMEInputBox* IMEFocus::RegisterInputBox(IMEInputBox* pBox)
{
	if (pBox)
	{
		if (!m_pFocus)
			SetFocus(pBox, false);

		m_InputBoxes.push_back(pBox);
	}
	return pBox;
}

IMEInputBox* IMEFocus::GetFocus() const
{
	return m_pFocus;
}

void IMEFocus::SetFocus(IMEInputBox* pBox, bool bForce)
{
	if (bForce || m_pFocus != pBox)
	{
		if (m_pFocus)
			m_pFocus->OnKillFocus();

		m_pFocus = pBox;

		if (pBox)
			pBox->OnSetFocus();
	}
}

int IMEFocus::NumInputBoxes() const
{
	return m_InputBoxes.size();
}

IMEInputBox* IMEFocus::GetInputBox(int iIndex) const
{
	IMEInputBox* pResult = NULL;

	if (iIndex >= 0)
	{
		for (InputBoxList::const_iterator it = m_InputBoxes.begin(); it != m_InputBoxes.end(); ++it)
		{
			IMEInputBox* pBox = *it;
			if (--iIndex < 0)
			{
				pResult = pBox;
				break;
			}
		}
	}
	return pResult;
}

IMEInputBox* IMEFocus::RemoveInputBox(int iIndex)
{
	IMEInputBox* pResult = NULL;

	if (iIndex >= 0)
	{
		for (InputBoxList::iterator it = m_InputBoxes.begin(); it != m_InputBoxes.end(); ++it)
		{
			IMEInputBox* pBox = *it;
			if (--iIndex < 0)
			{
				if (m_pFocus == pBox)
				{
					m_pFocus->OnKillFocus();
					m_pFocus = NULL;
				}
				m_InputBoxes.erase(it);
				pResult = pBox;
				break;
			}
		}
	}
	return pResult;
}

IMEInputBox* IMEFocus::RemoveInputBox(IMEInputBox* pBox)
{
	IMEInputBox* pResult = NULL;

	for (InputBoxList::iterator it = m_InputBoxes.begin(); it != m_InputBoxes.end(); ++it)
	{
		IMEInputBox* pCur = *it;
		if (pBox == pCur)
		{
			if (m_pFocus == pCur)
			{
				m_pFocus->OnKillFocus();
				m_pFocus = NULL;
			}
			m_InputBoxes.erase(it);
			pResult = pCur;
			break;
		}
	}
	return pResult;
}

void IMEFocus::OnSize(HWND hwnd, UINT wParam, LONG lParam)
{
	WORD wWidth = LOWORD(lParam);
	WORD wHeight = HIWORD(lParam);

	// the input boxes are walked, but nothing is done with them
	for (InputBoxList::iterator it = m_InputBoxes.begin(); it != m_InputBoxes.end(); ++it)
	{
	}

	ImeUi_SetScreenDimension(wWidth, wHeight);
}

void IMEFocus::OnSetFocus()
{
	if (m_pFocus)
		m_pFocus->OnSetFocus();
}

void IMEFocus::OnKillFocus()
{
	if (m_pFocus)
		m_pFocus->OnKillFocus();
}

bool IMEFocus::OnMouseMove(HWND hwnd, UINT wParam, LONG lParam)
{
	return false;
}

bool IMEFocus::OnLButtonDown(HWND hwnd, UINT wParam, LONG lParam)
{
	return false;
}

bool IMEFocus::OnLButtonUp(HWND hwnd, UINT wParam, LONG lParam)
{
	return false;
}

bool IMEFocus::OnChar(UINT uChar)
{
	bool bHandled = false;

	if (m_pFocus)
		bHandled = m_pFocus->HandleWideChar(uChar);

	return bHandled;
}

bool IMEFocus::OnKeyDown(UINT uKey)
{
	bool bHandled = false;

	if (m_pFocus)
		bHandled = m_pFocus->HandleKey(uKey);

	return bHandled;
}

bool IMEFocus::WndProc(HWND hwnd, UINT uMsg, UINT wParam, LONG lParam, int* pResult)
{
	bool bTrapped = false;
	LRESULT lResult = 0;

	if (m_InputBoxes.size())
	{
		lResult = ImeUi_ProcessMessage(hwnd, uMsg, wParam, lParam, &bTrapped);
		if (!bTrapped)
			lResult = 0;

		switch (uMsg)
		{
		case WM_SIZE:
			OnSize(hwnd, wParam, lParam);
			break;

		case WM_ACTIVATE:
			ImeUi_ToggleLanguageBar(LOWORD(wParam) == WA_INACTIVE);
			break;

		case WM_SETFOCUS:
			OnSetFocus();
			break;

		case WM_KILLFOCUS:
			OnKillFocus();
			break;
		}
	}

	*pResult = lResult;
	return bTrapped;
}

// The colours and sizes of the IME windows are string resources of ImeUi.dll.
const IMEUI_APPEARANCE* IMEFocus::GetDefaultAppearance()
{
	static IMEUI_APPEARANCE ia;
	static bool bInitialized = false;

	if (!bInitialized)
	{
		memset(&ia, 0, sizeof(ia));
		bInitialized = true;

		HINSTANCE hInst = LoadLibraryW(L"ImeUi.dll");
		if (!hInst)
			hInst = LoadLibraryA("ImeUi.dll");

		ia.symbolFont = &g_SymbolFont;
		ia.symbolColor = StrToDword(LoadResString(hInst, 1), NULL, 0);
		ia.symbolColorOff = StrToDword(LoadResString(hInst, 2), NULL, 0);
		ia.symbolColorText = StrToDword(LoadResString(hInst, 3), NULL, 0);
		ia.symbolHeight = (BYTE)StrToDword(LoadResString(hInst, 4), NULL, 0);
		ia.symbolPlacement = (BYTE)StrToDword(LoadResString(hInst, 5), NULL, 0);
		ia.symbolTranslucence = (BYTE)StrToDword(LoadResString(hInst, 6), NULL, 0);
		ia.candColorBase = StrToDword(LoadResString(hInst, 7), NULL, 0);
		ia.candColorBorder = StrToDword(LoadResString(hInst, 8), NULL, 0);
		ia.candColorText = StrToDword(LoadResString(hInst, 9), NULL, 0);
		ia.compColorInput = StrToDword(LoadResString(hInst, 10), NULL, 0);
		ia.compColorTargetConv = StrToDword(LoadResString(hInst, 11), NULL, 0);
		ia.compColorConverted = StrToDword(LoadResString(hInst, 12), NULL, 0);
		ia.compColorTargetNotConv = StrToDword(LoadResString(hInst, 13), NULL, 0);
		ia.compColorInputErr = StrToDword(LoadResString(hInst, 14), NULL, 0);
		ia.compTranslucence = (BYTE)StrToDword(LoadResString(hInst, 15), NULL, 0);
		ia.compColorText = StrToDword(LoadResString(hInst, 16), NULL, 0);
	}
	return &ia;
}
