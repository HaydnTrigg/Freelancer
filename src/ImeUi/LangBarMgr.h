// LangBarMgr.h - the part of the Platform SDK's ctfutb.h (Text Services Framework language
// bar manager) that imeui.dll uses.  The VC6 headers do not have it; the GUIDs come from
// the SDK's uuid.lib (0x6717494 CLSID_TF_LangBarMgr, 0x6717804 IID_ITfLangBarMgr).
#ifndef LANGBARMGR_H
#define LANGBARMGR_H

#include <windows.h>
#include <unknwn.h>

#define TF_SFT_SHOWNORMAL				0x00000001
#define TF_SFT_DOCK						0x00000002
#define TF_SFT_MINIMIZED				0x00000004
#define TF_SFT_HIDDEN					0x00000008
#define TF_SFT_NOTRANSPARENCY			0x00000010
#define TF_SFT_LOWTRANSPARENCY			0x00000020
#define TF_SFT_HIGHTRANSPARENCY			0x00000040
#define TF_SFT_LABELS					0x00000080
#define TF_SFT_NOLABELS					0x00000100
#define TF_SFT_EXTRAICONSONMINIMIZED	0x00000200
#define TF_SFT_NOEXTRAICONSONMINIMIZED	0x00000400
#define TF_SFT_DESKBAND					0x00000800

struct ITfLangBarEventSink;
struct ITfLangBarItemMgr;
struct ITfInputProcessorProfiles;

struct ITfLangBarMgr : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE AdviseEventSink(ITfLangBarEventSink* pSink, HWND hwnd, DWORD dwFlags, DWORD* pdwCookie) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnadviseEventSink(DWORD dwCookie) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetThreadMarshalInterface(DWORD dwThreadId, DWORD dwType, REFIID riid, IUnknown** ppunk) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetThreadLangBarItemMgr(DWORD dwThreadId, ITfLangBarItemMgr** pplbi, DWORD* pdwThreadid) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetInputProcessorProfiles(DWORD dwThreadId, ITfInputProcessorProfiles** ppaip, DWORD* pdwThreadid) = 0;
	virtual HRESULT STDMETHODCALLTYPE RestoreLastFocus(DWORD* pdwThreadId, BOOL fPrev) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetModalInput(ITfLangBarEventSink* pSink, DWORD dwThreadId, DWORD dwFlags) = 0;
	virtual HRESULT STDMETHODCALLTYPE ShowFloating(DWORD dwFlags) = 0;				// vtbl 28
	virtual HRESULT STDMETHODCALLTYPE GetShowFloatingStatus(DWORD* pdwFlags) = 0;	// vtbl 2C
};

EXTERN_C const CLSID CLSID_TF_LangBarMgr;
EXTERN_C const IID IID_ITfLangBarMgr;

#endif // LANGBARMGR_H
