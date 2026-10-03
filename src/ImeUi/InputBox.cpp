// InputBox.cpp - second object file of imeui.dll (0x67120F0-0x6712F4F)
//
//   0x67120F0-0x67125DF  helper functions and CInputBoxFont, the GDI font of IMEInputBox
//   0x67125E0-0x6712F4F  out-of-class members of CCaret / CInputBox / IMEInputBox
//                        (their inline and compiler generated members were emitted by the
//                        first object, 0x6711A60-0x6711ECF; CInputBox::UpdatedText and
//                        IMEInputBox::ImeShowToolbar are folded to 0x6711110)
//
// Compiler: VC6 SP5 + Processor Pack, /O2 /GX (no /G6).
//
// Order matters in three places:
//  - CInputBoxFont::CInputBoxFont is defined ahead of IMEInputBox::IMEInputBox: the compiler
//    then knows that it cannot throw and keeps no EH state for "new CInputBoxFont(this)";
//  - CCaret::CCaret is defined ahead of CInputBox::CInputBox (register knowledge across the call);
//  - "operator delete(void*) throw()" is in scope (<new>; the original most likely got it
//    through <list>), so that CInputBox::~CInputBox counts as non-throwing in ~IMEInputBox.

#include <windows.h>
#include <string.h>
#include <malloc.h>
#include <new>
#include "IMEFocus.h"
#include "InputBox.h"
#include "InputBoxFont.h"
#include "LangBarMgr.h"

//==========================================================================
// helpers
//==========================================================================

// GetTextExtentPoint32W that also works on Windows 9x
BOOL GetTextExtentPoint32_W(HDC hdc, LPCWSTR psz, int cch, SIZE* psize)
{
	static bool bChecked = false;
	static bool bIsNT;

	if (!bChecked)
	{
		bChecked = true;

		OSVERSIONINFOW osvi;
		osvi.dwOSVersionInfoSize = sizeof(osvi);
		GetVersionExW(&osvi);
		bIsNT = osvi.dwPlatformId == VER_PLATFORM_WIN32_NT;
	}

	if (bIsNT)
		return GetTextExtentPoint32W(hdc, psz, cch, psize);

	char* pszAnsi;
	int cb = WideCharToMultiByte(CP_ACP, 0, psz, cch, NULL, 0, NULL, NULL);
	if (cb == 0)
	{
		static char szEmpty[1];

		if (psz == NULL || *psz != 0)
			return FALSE;

		pszAnsi = szEmpty;
	}
	else
	{
		pszAnsi = (char*)_alloca(cb);
		WideCharToMultiByte(CP_ACP, 0, psz, cch, pszAnsi, cb, NULL, NULL);
	}
	return GetTextExtentPoint32A(hdc, pszAnsi, cb, psize);
}

// wcstoul for "0x..." and decimal numbers; ppEnd and base are not used.
// (a character that is no hex digit repeats the previous digit)
DWORD StrToDword(const WCHAR* psz, WCHAR** ppEnd, int base)
{
	if (psz)
	{
		DWORD dwValue = 0;

		if (psz[0] == L'0' && (psz[1] == L'x' || psz[1] == L'X'))
		{
			DWORD dwDigit = 0;

			psz += 2;
			while (*psz)
			{
				if (*psz >= L'0' && *psz <= L'9')
					dwDigit = *psz - L'0';
				else if (*psz >= L'A' && *psz <= L'F')
					dwDigit = *psz - L'A' + 10;
				else if (*psz >= L'a' && *psz <= L'f')
					dwDigit = *psz - L'a' + 10;

				dwValue = dwValue * 16 + dwDigit;
				psz++;
			}
		}
		else
		{
			while (*psz)
			{
				if (*psz < L'0' || *psz > L'9')
					break;

				dwValue = dwValue * 10 + (*psz - L'0');
				psz++;
			}
		}
		return dwValue;
	}
	return 0;
}

const WCHAR* LoadResString(HINSTANCE hInst, UINT id)
{
	static WCHAR szBuffer[4][1024];
	static int iBuffer = -1;

	if (!hInst)
		return NULL;

	if (++iBuffer == 4)
		iBuffer = 0;

	if (!LoadStringW(hInst, id, szBuffer[iBuffer], sizeof(szBuffer[iBuffer])))
		wsprintfW(szBuffer[iBuffer], L"%d Not defined", id);

	return szBuffer[iBuffer];
}

// (g_dwPrevFloat in all likelihood, like the variable of ImeUi.cpp these two functions were
//  copied from; the two cannot share a name inside one translation unit)
static DWORD g_dwPrevLangBarFloat;

// Hides the floating language bar of the Text Services Framework ...
void HideLanguageBar()
{
	ITfLangBarMgr* plbm = NULL;

	HRESULT hr = CoCreateInstance(CLSID_TF_LangBarMgr, NULL, CLSCTX_INPROC_SERVER, IID_ITfLangBarMgr, (void**)&plbm);
	if (SUCCEEDED(hr) && plbm)
	{
		DWORD dwCur;

		hr = plbm->GetShowFloatingStatus(&dwCur);
		if (SUCCEEDED(hr))
			g_dwPrevLangBarFloat = dwCur;

		if (!(g_dwPrevLangBarFloat & TF_SFT_DESKBAND))
			plbm->ShowFloating(TF_SFT_HIDDEN);

		plbm->Release();
	}
}

// ... and puts it back the way it was
void RestoreLanguageBar()
{
	ITfLangBarMgr* plbm = NULL;

	HRESULT hr = CoCreateInstance(CLSID_TF_LangBarMgr, NULL, CLSCTX_INPROC_SERVER, IID_ITfLangBarMgr, (void**)&plbm);
	if (SUCCEEDED(hr) && plbm)
	{
		if (g_dwPrevLangBarFloat)
			plbm->ShowFloating(g_dwPrevLangBarFloat);

		plbm->Release();
	}
}

//--------------------------------------------------------------------------
// CInputBoxFont
//--------------------------------------------------------------------------
CInputBoxFont::CInputBoxFont(IMEInputBox* pBox)
	: m_color(0), m_x(0), m_y(0), m_pBox(pBox)
{
	m_bDirty = false;
	m_hFont = NULL;
	m_hDC = NULL;
	memset(&m_lf, 0, sizeof(m_lf));
}

void CInputBoxFont::DrawText(LPCWSTR pszText)
{
	Update();
	m_pBox->DrawText(m_x, m_y, m_color, pszText);
}

CInputBoxFont::~CInputBoxFont()
{
	if (m_hDC)
		SelectObject(m_hDC, NULL);
	if (m_hFont)
		DeleteObject(m_hFont);
	if (m_hDC)
		DeleteObject(m_hDC);
}

void CInputBoxFont::Update()
{
	if (m_bDirty)
	{
		if (m_hFont)
			DeleteObject(m_hFont);
		if (m_hDC)
			DeleteObject(m_hDC);

		m_hDC = CreateCompatibleDC(NULL);
		m_hFont = CreateFontIndirectA(&m_lf);
		SelectObject(m_hDC, m_hFont);
		m_bDirty = false;
	}
}

void CInputBoxFont::SetLogFont(const LOGFONTA* plf)
{
	if (memcmp(&m_lf, plf, sizeof(m_lf)) != 0)
	{
		m_lf = *plf;
		m_bDirty = true;
	}
}

void CInputBoxFont::SetHeight(UINT uHeight)
{
	if (m_lf.lfHeight != -(int)uHeight)
	{
		m_lf.lfHeight = -(int)uHeight;
		m_bDirty = true;
	}
}

void CInputBoxFont::SetColor(DWORD color)
{
	m_color = color;
}

void CInputBoxFont::SetPosition(int x, int y)
{
	m_x = x;
	m_y = y;
}

void CInputBoxFont::GetTextExtent(LPCWSTR szText, DWORD* puWidth, DWORD* puHeight)
{
	*puHeight = 0;
	*puWidth = 0;

	if (szText && *szText)
	{
		Update();

		if (m_hDC && m_hFont)
		{
			SIZE size;

			if (GetTextExtentPoint32_W(m_hDC, szText, lstrlenW(szText), &size))
			{
				*puWidth = size.cx;
				*puHeight = size.cy;
			}
		}
	}
}

//==========================================================================
// CCaret
//==========================================================================

// 0x67125E0
CCaret::CCaret(HWND hwnd)
{
    m_bShow = false;
    m_dwLastBlink = 0;
    m_bOn = false;
    m_x = 0;
    m_y = 0;
}

// 0x6712600
CCaret::~CCaret()
{
}

// 0x6712610
void CCaret::Show(bool bShow)
{
    m_bShow = bShow;
}

// 0x6712620
bool CCaret::SetPos(int x, int y)
{
    m_x = x;
    m_y = y;
    ImeUi_SetCaretPosition(x, y);
    return true;
}

// 0x6712640
bool CCaret::UpdateCaret()
{
    if (!ImeUi_GetCaretStatus())
        return false;

    if (!m_bShow)
        return false;

    if (m_bBlink)
    {
        DWORD dwNow = GetTickCount();
        if (dwNow < m_dwLastBlink)
            m_dwLastBlink = 0;
        if (dwNow - m_dwLastBlink > GetCaretBlinkTime())
        {
            m_dwLastBlink = dwNow;
            m_bOn = !m_bOn;
        }
    }
    return m_bOn;
}

// 0x67126A0
void CCaret::SetBlink(bool bBlink)
{
    m_bOn = true;
    m_bBlink = bBlink;
}

//==========================================================================
// CInputBox
//==========================================================================

// 0x67126B0
CInputBox::CInputBox()
    : m_caret(NULL),
      m_dwMarginX(0),
      m_dwMarginY(0),
      m_bFocus(false),
      m_dwBufferSize(0),
      m_pBuffer(NULL),
      m_iCaret(0),
      m_bInsert(true)
{
    m_rect.left = m_rect.top = m_rect.right = m_rect.bottom = 0;
    m_ptCaret.x = m_ptCaret.y = 0;
    m_szTitle[0] = 0;
    SetMargins(1, 1);
    SetInputBufferSize(32);
}

// 0x6712720
CInputBox::~CInputBox()
{
    delete [] m_pBuffer;
}

// 0x6712740
void CInputBox::SetMargins(DWORD dwMarginX, DWORD dwMarginY)
{
    m_dwMarginX = dwMarginX;
    m_dwMarginY = dwMarginY;
}

// 0x6712760
void CInputBox::SetInputBufferSize(DWORD dwSize)
{
    if (dwSize != m_dwBufferSize)
    {
        WCHAR* pBuffer = new WCHAR[dwSize + 1];
        memset(pBuffer, 0, (dwSize + 1) * sizeof(WCHAR));

        DWORD dwCopy = dwSize;
        if (m_dwBufferSize < dwSize)
            dwCopy = m_dwBufferSize;
        if (dwCopy)
        {
            wcsncpy(pBuffer, m_pBuffer, dwCopy);
            pBuffer[dwCopy] = 0;
        }
        if ((DWORD)m_iCaret > m_dwBufferSize)
            m_iCaret = m_dwBufferSize;

        delete [] m_pBuffer;
        m_pBuffer = pBuffer;
        m_dwBufferSize = dwSize;
    }
}

// 0x6712800
void CInputBox::Resize(const RECT* prc)
{
    m_rect = *prc;
    RecalcCaretPos();
}

// 0x6712830
void CInputBox::OnSetFocus()
{
    m_bFocus = true;
    ResetCaret();
    if (GetCaret())
        GetCaret()->Show(true);
}

// 0x6712850
void CInputBox::OnKillFocus()
{
    m_bFocus = false;
    if (GetCaret())
        GetCaret()->Show(false);
}

// 0x6712870
bool CInputBox::HandleKey(UINT uKey)
{
    bool bRet = false;

    switch (uKey)
    {
    case VK_BACK:
        if (!MoveCaretLeft(false))
            break;
        // fall through
    case VK_DELETE:
        bRet = DeleteChar();
        break;
    case VK_INSERT:
        ToggleInsertMode();
        break;
    case VK_RIGHT:
        bRet = MoveCaretRight(false);
        break;
    case VK_LEFT:
        bRet = MoveCaretLeft(false);
        break;
    case VK_HOME:
        bRet = MoveCaretHead();
        break;
    case VK_END:
        bRet = MoveCaretTail();
        break;
    }
    return bRet;
}

// 0x6712950
bool CInputBox::CharFilter(WCHAR wch) const
{
    WORD wType = 0;
    GetStringTypeExW(LOCALE_SYSTEM_DEFAULT, CT_CTYPE1, &wch, 1, &wType);
    return !(wType & C1_CNTRL);
}

// 0x6712990
bool CInputBox::HandleMultiByteChar(char ch)
{
    static char s_chLeadByte = 0;
    bool bRet = false;
    WCHAR wch;

    if (s_chLeadByte)
    {
        char sz[2];
        LPVOID lpMsgBuf;

        sz[0] = s_chLeadByte;
        sz[1] = ch;
        s_chLeadByte = 0;
        MultiByteToWideChar(CP_ACP, 0, sz, 2, &wch, 1);
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                       NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                       (LPWSTR)&lpMsgBuf, 0, NULL);
        bRet = HandleWideChar(wch);
    }
    else if (IsDBCSLeadByte(ch))
    {
        s_chLeadByte = ch;
    }
    else
    {
        MultiByteToWideChar(CP_ACP, 0, &ch, 1, &wch, 1);
        bRet = HandleWideChar(wch);
    }
    return bRet;
}

// 0x6712A60
void CInputBox::RecalcCaretPos()
{
    POINT pt;

    if (CalcCaretPos(&pt))
        m_ptCaret.x = pt.x;

    if (GetCaret() && m_bFocus)
        GetCaret()->SetPos(m_rect.left + m_ptCaret.x + m_dwMarginX,
                           m_rect.top + m_ptCaret.y + m_dwMarginY);
}

// 0x6712AC0
void CInputBox::AddChar(WCHAR wch)
{
    if (!m_bInsert)
        DeleteChar();

    if (GetFreeInputBufferSize() == 0)
    {
        DeleteChar();
        if (GetFreeInputBufferSize() == 0)
        {
            ImeUi_FinalizeString();
            return;
        }
    }

    int nLen = lstrlenW(m_pBuffer + m_iCaret);
    if (nLen)
        memmove(m_pBuffer + m_iCaret + 1, m_pBuffer + m_iCaret, nLen * sizeof(WCHAR));

    m_pBuffer[m_iCaret] = wch;
    m_iCaret++;
    RecalcCaretPos();
    UpdatedText(m_pBuffer);
}

// 0x6712B80
bool CInputBox::DeleteChar()
{
    if (m_iCaret < 0)
    {
        m_iCaret = 0;
        return false;
    }
    if ((DWORD)m_iCaret >= m_dwBufferSize)
        m_iCaret = m_dwBufferSize - 1;

    m_pBuffer[m_iCaret] = 0;
    RecalcCaretPos();
    UpdatedText(m_pBuffer);
    return true;
}

// 0x6712BE0
void CInputBox::ResetCaret()
{
    RecalcCaretPos();
}

// 0x6712BF0
void CInputBox::ToggleInsertMode()
{
    m_bInsert = !m_bInsert;
}

// 0x6712C10
bool CInputBox::MoveCaret(bool bRight, bool bEnd)
{
    int iOld = m_iCaret;

    if (bRight)
    {
        if (bEnd)
        {
            m_iCaret = lstrlenW(m_pBuffer);
        }
        else if ((DWORD)iOld < m_dwBufferSize && m_pBuffer[iOld] != 0)
        {
            m_iCaret = iOld + 1;
        }
    }
    else
    {
        if (bEnd || --m_iCaret < 0)
            m_iCaret = 0;
    }

    bool bMoved = m_iCaret != iOld;
    if (bMoved)
        RecalcCaretPos();
    return bMoved;
}

//==========================================================================
// IMEInputBox
//==========================================================================

// 0x6712CA0
IMEInputBox::~IMEInputBox()
{
    IMEFocus* pFocus = IMEFocus::GetSingleton();
    if (pFocus)
        pFocus->RemoveInputBox(this);

    delete m_pFont;
    m_pFont = NULL;
}

// 0x6712D20
IMEInputBox::IMEInputBox(const LOGFONTA* plf)
{
    m_pFont = new CInputBoxFont(this);

    IMEFocus* pFocus = IMEFocus::GetSingleton();
    if (pFocus)
    {
        UpdateAppearance();
        pFocus->RegisterInputBox(this);
    }
    if (plf)
        SetFont((LOGFONTA*)plf);
}

// 0x6712DB0
void IMEInputBox::UpdateAppearance()
{
    if (m_bFocus)
    {
        IMEFocus* pFocus = IMEFocus::GetSingleton();
        if (pFocus)
            ImeUi_SetAppearance(pFocus->GetDefaultAppearance());
        ImeUi_SetCompStringAppearance(m_pFont, 0, &m_rect);
    }
}

// 0x6712DF0
HFONT IMEInputBox::GetHFont()
{
    if (!m_pFont)
        return NULL;
    return m_pFont->GetHFont();
}

// 0x6712E10
const LOGFONTA* IMEInputBox::GetFont()
{
    if (!m_pFont)
        return NULL;
    return m_pFont->GetLogFont();
}

// 0x6712E20
bool IMEInputBox::CalcCaretPos(POINT* ppt)
{
    bool bRet = false;

    if (m_pFont)
        bRet = m_pFont->GetTextExtentPoint(m_pBuffer, m_iCaret, ppt);
    return bRet;
}

// 0x6712E70
void IMEInputBox::OnSetFocus()
{
    ImeUi_EnableIme(true);
    CInputBox::OnSetFocus();
    UpdateAppearance();
}

// 0x6712E90
void IMEInputBox::OnKillFocus()
{
    CInputBox::OnKillFocus();
    ImeUi_FinalizeString(true);
    ImeUi_EnableIme(false);
}

// 0x6712EB0
void IMEInputBox::Resize(const RECT* prc)
{
    CInputBox::Resize(prc);
    UpdateAppearance();
}

// 0x6712ED0
bool IMEInputBox::IsImeOn() const
{
    if (!m_bFocus)
        return false;
    return ImeUi_GetState() == IMEUI_STATE_ON;
}

// 0x6712EF0
void IMEInputBox::SetFont(LOGFONTA* plf)
{
    if (m_pFont)
        m_pFont->SetLogFont(plf);
    UpdateAppearance();
    ResetCaret();
}

// 0x6712F20
void IMEInputBox::ToggleInsertMode()
{
    CInputBox::ToggleInsertMode();
    ImeUi_SetInsertMode(m_bInsert);
    m_caret.SetBlink(m_bInsert);
}
