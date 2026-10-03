// InputBox.h - caret / text input box / IME aware input box (imeui.dll)
//
// Exported wrapper classes around Microsoft's ImeUi library:
//   CCaret       software caret (position + blink state)
//   CInputBox    single line wide-character input box
//   IMEInputBox  input box that drives the ImeUi composition window
#ifndef INPUTBOX_H
#define INPUTBOX_H

#include <windows.h>

#ifndef IMEUI_API
#define IMEUI_API __declspec(dllexport)
#endif

class CInputBoxFont;

//--------------------------------------------------------------------------
// CCaret                                                     sizeof == 0x18
//--------------------------------------------------------------------------
class IMEUI_API CCaret
{
public:
    CCaret(HWND hwnd);
    ~CCaret();

    void Show(bool bShow);
    bool SetPos(int x, int y);
    bool UpdateCaret();
    void SetBlink(bool bBlink);

private:
    bool    m_bShow;            // 00
    DWORD   m_dwLastBlink;      // 04
    bool    m_bOn;              // 08
    int     m_x;                // 0C
    int     m_y;                // 10
    bool    m_bBlink;           // 14
};

//--------------------------------------------------------------------------
// CInputBox                                                  sizeof == 0x90
//--------------------------------------------------------------------------
class IMEUI_API CInputBox
{
public:
    CInputBox();
    virtual ~CInputBox();                                       // vtbl 00

    WCHAR* GetTitle()               { return m_szTitle; }
    void SetTitle(WCHAR* pszTitle)  { lstrcpynW(m_szTitle, pszTitle, 63); }
    const RECT* GetRect()           { return &m_rect; }
    CCaret* GetCaret()              { return &m_caret; }
    DWORD GetMarginX() const        { return m_dwMarginX; }
    DWORD GetMarginY() const        { return m_dwMarginY; }
    void SetMargins(DWORD dwMarginX, DWORD dwMarginY);
    void SetInputBufferSize(DWORD dwSize);

    virtual void OnSetFocus();                                  // vtbl 04
    virtual void OnKillFocus();                                 // vtbl 08
    virtual void Resize(const RECT* prc);                       // vtbl 0C
    virtual bool HandleKey(UINT uKey);                          // vtbl 10
    virtual bool CharFilter(WCHAR wch) const;                   // vtbl 14
    bool HandleWideChar(WCHAR wch)
    {
        bool bRet = CharFilter(wch);
        if (bRet)
            AddChar(wch);
        return bRet;
    }
    bool HandleMultiByteChar(char ch);
    virtual void UpdatedText(const WCHAR* pszText) {}           // vtbl 18

protected:
    int GetFreeInputBufferSize() const  { return m_dwBufferSize - m_iCaret; }
    void AddChar(WCHAR wch);
    bool DeleteChar();
    void ResetCaret();
    virtual void ToggleInsertMode();                            // vtbl 1C
    virtual bool MoveCaret(bool bRight, bool bEnd);             // vtbl 20
    bool MoveCaretRight(bool bEnd)      { return MoveCaret(true, bEnd); }
    bool MoveCaretLeft(bool bEnd)       { return MoveCaret(false, bEnd); }
    bool MoveCaretHead()                { return MoveCaret(false, true); }
    bool MoveCaretTail()                { return MoveCaret(true, true); }
    virtual bool CalcCaretPos(POINT* ppt) = 0;                  // vtbl 24
    virtual void RecalcCaretPos();                              // vtbl 28

protected:
    CCaret  m_caret;            // 04
    RECT    m_rect;             // 1C
    POINT   m_ptCaret;          // 2C  caret offset inside the box
    WCHAR   m_szTitle[32];      // 34
    DWORD   m_dwMarginX;        // 74
    DWORD   m_dwMarginY;        // 78
    bool    m_bFocus;           // 7C
    DWORD   m_dwBufferSize;     // 80  capacity in characters (without terminator)
    WCHAR*  m_pBuffer;          // 84
    int     m_iCaret;           // 88  caret index into m_pBuffer
    bool    m_bInsert;          // 8C
};

//--------------------------------------------------------------------------
// IMEInputBox                                                sizeof == 0x94
//--------------------------------------------------------------------------
struct IMEUI_API IMEInputBox : public CInputBox
{
    IMEInputBox(const LOGFONTA* plf);
    virtual ~IMEInputBox();

    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void Resize(const RECT* prc);

    HFONT GetHFont();
    const LOGFONTA* GetFont();
    void SetFont(LOGFONTA* plf);
    bool IsImeOn() const;

    virtual void Draw(void* pContext) = 0;                                  // vtbl 2C
    virtual void DrawText(int x, int y, DWORD color, const WCHAR* pszText) = 0; // vtbl 30

protected:
    void UpdateAppearance();
    virtual bool CalcCaretPos(POINT* ppt);
    virtual void ToggleInsertMode();
    virtual void ImeShowToolbar(bool bShow) {}                              // vtbl 34

    CInputBoxFont*  m_pFont;    // 90
};

#endif // INPUTBOX_H
