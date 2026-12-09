// Window, application, thread and GDI classes. Windows here are virtual:
// the single game window is provided by the platform layer, and messages
// are synthesized from platform input events.
#pragma once
#include "afx_coll.h"

typedef void* HTASK;
class CWnd;
class CDC;
class CMenu;
class CFrameWnd;
class CWinApp;
class CWinThread;
class CDataExchange;
struct CCreateContext { void* m_pNewViewClass; void* m_pCurrentDoc; };
struct CREATESTRUCT { void* lpCreateParams; HINSTANCE hInstance; HMENU hMenu; HWND hwndParent; int cy, cx, y, x; LONG style; const char* lpszName; const char* lpszClass; DWORD dwExStyle; };
typedef CREATESTRUCT* LPCREATESTRUCT;
struct WNDCLASS { UINT style; void* lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; const char* lpszMenuName; const char* lpszClassName; };
struct OPENFILENAME { DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; const char* lpstrFilter; char* lpstrCustomFilter; DWORD nMaxCustFilter, nFilterIndex; char* lpstrFile; DWORD nMaxFile; char* lpstrFileTitle; DWORD nMaxFileTitle; const char* lpstrInitialDir; const char* lpstrTitle; DWORD Flags; WORD nFileOffset, nFileExtension; const char* lpstrDefExt; };

// ---------------------------------------------------------------- message maps
struct AFX_MSGMAP {};
#define afx_msg
#define DECLARE_MESSAGE_MAP() protected: static const AFX_MSGMAP messageMap;
#define BEGIN_MESSAGE_MAP(theClass, baseClass) const AFX_MSGMAP theClass::messageMap = {};
#define END_MESSAGE_MAP()
#define ON_COMMAND(id, fn)
#define ON_WM_CREATE()
#define ON_WM_DESTROY()
#define ON_WM_CLOSE()
#define ON_WM_PAINT()
#define ON_WM_SIZE()
#define ON_WM_MOVE()
#define ON_WM_ACTIVATE()
#define ON_WM_ACTIVATEAPP()
#define ON_WM_SETCURSOR()
#define ON_WM_KEYDOWN()
#define ON_WM_KEYUP()
#define ON_WM_CHAR()
#define ON_WM_TIMER()
#define ON_WM_MOUSEMOVE()
#define ON_WM_LBUTTONDOWN()
#define ON_WM_LBUTTONUP()
#define ON_WM_RBUTTONDOWN()
#define ON_WM_RBUTTONUP()
#define ON_WM_ERASEBKGND()
#define ON_WM_SYSCOMMAND()
#define ON_WM_SETFOCUS()
#define ON_WM_KILLFOCUS()
#define ON_WM_PALETTECHANGED()
#define ON_WM_QUERYNEWPALETTE()
#define ON_WM_NCPAINT()
#define ON_WM_GETMINMAXINFO()
#define ON_BN_CLICKED(id, fn)
#define ON_CBN_SELCHANGE(id, fn)
#define ON_LBN_SELCHANGE(id, fn)
#define ON_EN_CHANGE(id, fn)
#define ON_MESSAGE(id, fn)
#define ON_UPDATE_COMMAND_UI(id, fn)

// ---------------------------------------------------------------- GDI objects
class CGdiObject : public CObject {
    DECLARE_DYNAMIC(CGdiObject)
public:
    CGdiObject() : m_hObject(NULL) {}
    virtual ~CGdiObject();
    HGDIOBJ m_hObject;
    operator HGDIOBJ() const { return m_hObject; }
    HGDIOBJ GetSafeHandle() const { return this ? m_hObject : NULL; }
    BOOL DeleteObject();
    BOOL Attach(HGDIOBJ h) { m_hObject = h; return TRUE; }
    HGDIOBJ Detach() { HGDIOBJ h = m_hObject; m_hObject = NULL; return h; }
};
class CPen : public CGdiObject {
public:
    CPen() {}
    CPen(int style, int width, COLORREF c) { CreatePen(style, width, c); }
    BOOL CreatePen(int style, int width, COLORREF c);
    operator HPEN() const { return (HPEN)m_hObject; }
};
class CBrush : public CGdiObject {
public:
    CBrush() {}
    CBrush(COLORREF c) { CreateSolidBrush(c); }
    BOOL CreateSolidBrush(COLORREF c);
    BOOL CreateStockObject(int i);
    operator HBRUSH() const { return (HBRUSH)m_hObject; }
};
class CFont : public CGdiObject {
public:
    BOOL CreateFont(int h, int w, int esc, int orient, int weight, BYTE italic, BYTE underline, BYTE strike,
                    BYTE charset, BYTE outprec, BYTE clipprec, BYTE quality, BYTE pitch, const char* face);
    BOOL CreateFontIndirect(const LOGFONT* lf);
    BOOL CreatePointFont(int pt, const char* face, CDC* = NULL);
    operator HFONT() const { return (HFONT)m_hObject; }
};
class CPalette : public CGdiObject {
public:
    BOOL CreatePalette(LPLOGPALETTE lp);
    UINT GetPaletteEntries(UINT start, UINT n, LPPALETTEENTRY e) const;
    UINT SetPaletteEntries(UINT start, UINT n, LPPALETTEENTRY e);
    void AnimatePalette(UINT start, UINT n, LPPALETTEENTRY e) { SetPaletteEntries(start, n, e); }
    operator HPALETTE() const { return (HPALETTE)m_hObject; }
};
class CBitmap : public CGdiObject {
public:
    BOOL CreateCompatibleBitmap(CDC*, int w, int h);
    BOOL LoadBitmap(UINT) { return FALSE; }
    operator HBITMAP() const { return (HBITMAP)m_hObject; }
};
class CRgn : public CGdiObject {
public:
    BOOL CreateRectRgn(int, int, int, int) { return TRUE; }
    BOOL CreateRectRgnIndirect(LPCRECT) { return TRUE; }
};

// HDC handles point at a GdiDC (defined in gdi.h) owned by the engine.
class CDC : public CObject {
    DECLARE_DYNAMIC(CDC)
public:
    CDC() : m_hDC(NULL), m_hAttribDC(NULL) {}
    virtual ~CDC() {}
    HDC m_hDC;
    HDC m_hAttribDC;
    operator HDC() const { return m_hDC; }
    HDC GetSafeHdc() const { return this ? m_hDC : NULL; }
    static CDC* FromHandle(HDC h);
    BOOL Attach(HDC h) { m_hDC = m_hAttribDC = h; return TRUE; }
    HDC Detach() { HDC h = m_hDC; m_hDC = m_hAttribDC = NULL; return h; }
    BOOL CreateCompatibleDC(CDC* pDC);
    BOOL DeleteDC();
    CPen* SelectObject(CPen* p);
    CBrush* SelectObject(CBrush* p);
    CFont* SelectObject(CFont* p);
    CBitmap* SelectObject(CBitmap* p);
    CGdiObject* SelectStockObject(int i);
    CPalette* SelectPalette(CPalette* p, BOOL bForceBackground);
    UINT RealizePalette() { return 0; }
    COLORREF SetTextColor(COLORREF c);
    COLORREF SetBkColor(COLORREF c);
    int SetBkMode(int m);
    UINT SetTextAlign(UINT f);
    BOOL TextOut(int x, int y, const char* s, int n);
    BOOL TextOut(int x, int y, const CString& s);
    int DrawText(const char* s, int n, LPRECT r, UINT fmt);
    int DrawText(const CString& s, LPRECT r, UINT fmt);
    CSize GetTextExtent(const char* s, int n) const;
    CSize GetTextExtent(const CString& s) const;
    BOOL GetTextMetrics(TEXTMETRIC* tm) const;
    CPoint MoveTo(int x, int y);
    CPoint MoveTo(POINT p) { return MoveTo(p.x, p.y); }
    BOOL LineTo(int x, int y);
    BOOL LineTo(POINT p) { return LineTo(p.x, p.y); }
    BOOL Rectangle(int l, int t, int r, int b);
    BOOL Rectangle(LPCRECT r) { return Rectangle(r->left, r->top, r->right, r->bottom); }
    BOOL Ellipse(int l, int t, int r, int b);
    BOOL Ellipse(LPCRECT r) { return Ellipse(r->left, r->top, r->right, r->bottom); }
    void FillRect(LPCRECT r, CBrush* b);
    void FillSolidRect(LPCRECT r, COLORREF c);
    void FillSolidRect(int x, int y, int w, int h, COLORREF c);
    void FrameRect(LPCRECT r, CBrush* b);
    void InvertRect(LPCRECT r);
    COLORREF SetPixel(int x, int y, COLORREF c);
    COLORREF SetPixel(POINT p, COLORREF c) { return SetPixel(p.x, p.y, c); }
    COLORREF GetPixel(int x, int y) const;
    COLORREF GetPixel(POINT p) const { return GetPixel(p.x, p.y); }
    BOOL BitBlt(int x, int y, int w, int h, CDC* src, int sx, int sy, DWORD rop);
    BOOL StretchBlt(int x, int y, int w, int h, CDC* src, int sx, int sy, int sw, int sh, DWORD rop);
    int GetDeviceCaps(int i) const;
    int SaveDC() { return 1; }
    BOOL RestoreDC(int) { return TRUE; }
    void SetMapMode(int) {}
    BOOL Polygon(const POINT* p, int n);
    BOOL Polyline(const POINT* p, int n);
};
class CClientDC : public CDC { public: CClientDC(CWnd* w); ~CClientDC(); };
class CPaintDC : public CDC { public: CPaintDC(CWnd* w); ~CPaintDC(); };
class CWindowDC : public CDC { public: CWindowDC(CWnd* w); ~CWindowDC(); };

// ---------------------------------------------------------------- windows
class CMenu : public CObject {
public:
    HMENU m_hMenu;
    CMenu() : m_hMenu(NULL) {}
    UINT EnableMenuItem(UINT, UINT) { return 0; }
    BOOL DeleteMenu(UINT, UINT) { return TRUE; }
    BOOL RemoveMenu(UINT, UINT) { return TRUE; }
    BOOL AppendMenu(UINT, UINT_PTR = 0, const char* = NULL) { return TRUE; }
    UINT GetMenuItemCount() const { return 0; }
    static CMenu* FromHandle(HMENU) { return NULL; }
};

class CWnd : public CCmdTarget {
    DECLARE_DYNAMIC(CWnd)
public:
    CWnd();
    virtual ~CWnd();
    HWND m_hWnd;
    operator HWND() const { return m_hWnd; }
    HWND GetSafeHwnd() const { return this ? m_hWnd : NULL; }
    static CWnd* FromHandle(HWND h);
    virtual BOOL Create(const char* cls, const char* name, DWORD style, const RECT& rect, CWnd* parent, UINT id, CCreateContext* ctx = NULL);
    virtual BOOL CreateEx(DWORD exstyle, const char* cls, const char* name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, void* param = NULL);
    virtual BOOL DestroyWindow();
    virtual BOOL PreCreateWindow(CREATESTRUCT&) { return TRUE; }
    virtual LRESULT WindowProc(UINT msg, WPARAM w, LPARAM l);
    virtual LRESULT DefWindowProc(UINT msg, WPARAM w, LPARAM l);
    virtual BOOL PreTranslateMessage(MSG*) { return FALSE; }
    virtual void PostNcDestroy() {}
    virtual BOOL OnCommand(WPARAM, LPARAM) { return FALSE; }
    virtual void DoDataExchange(CDataExchange*) {}
    BOOL ShowWindow(int cmd);
    void UpdateWindow() {}
    BOOL IsWindowVisible() const { return m_bVisible; }
    BOOL IsWindowEnabled() const { return TRUE; }
    BOOL EnableWindow(BOOL = TRUE) { return TRUE; }
    BOOL IsIconic() const { return FALSE; }
    BOOL IsZoomed() const { return FALSE; }
    void Invalidate(BOOL = TRUE) {}
    void InvalidateRect(LPCRECT, BOOL = TRUE) {}
    void ValidateRect(LPCRECT) {}
    BOOL PostMessage(UINT msg, WPARAM w = 0, LPARAM l = 0);
    LRESULT SendMessage(UINT msg, WPARAM w = 0, LPARAM l = 0);
    void GetWindowRect(LPRECT r) const;
    void GetClientRect(LPRECT r) const;
    void ScreenToClient(LPPOINT p) const {}
    void ScreenToClient(LPRECT r) const {}
    void ClientToScreen(LPPOINT p) const {}
    void ClientToScreen(LPRECT r) const {}
    void MoveWindow(int x, int y, int w, int h, BOOL = TRUE);
    void MoveWindow(LPCRECT r, BOOL = TRUE);
    BOOL SetWindowPos(const CWnd*, int, int, int, int, UINT) { return TRUE; }
    void SetWindowText(const char* s) { m_strText = s; }
    void GetWindowText(CString& s) const { s = m_strText; }
    int GetWindowText(char* s, int n) const;
    int GetWindowTextLength() const { return m_strText.GetLength(); }
    CWnd* SetFocus() { return this; }
    static CWnd* GetFocus() { return NULL; }
    CWnd* SetCapture() { return this; }
    CWnd* GetParent() const { return m_pParent; }
    CWnd* GetDlgItem(int id) const;
    CMenu* GetSystemMenu(BOOL) const;
    CMenu* GetMenu() const { return NULL; }
    BOOL SetMenu(CMenu*) { return TRUE; }
    void DrawMenuBar() {}
    CDC* GetDC();
    int ReleaseDC(CDC* dc);
    UINT_PTR SetTimer(UINT_PTR id, UINT, void*) { return id; }
    BOOL KillTimer(UINT_PTR) { return TRUE; }
    void SetIcon(HICON, BOOL) {}
    BOOL UpdateData(BOOL = TRUE) { return TRUE; }
    void CenterWindow(CWnd* = NULL) {}
    void BringWindowToTop() {}
    CWnd* SetActiveWindow() { return this; }
    BOOL SetForegroundWindow() { return TRUE; }
    LONG GetStyle() const { return 0; }
    LONG ModifyStyle(DWORD, DWORD, UINT = 0) { return 0; }
    int GetDlgCtrlID() const { return m_nID; }
    BOOL OpenClipboard() { return FALSE; }
    void SetFont(CFont*, BOOL = TRUE) {}
    CFont* GetFont() const { return NULL; }
    int MessageBox(const char* text, const char* caption = NULL, UINT type = MB_OK);
    void SetRedraw(BOOL = TRUE) {}
    virtual void OnClose() {}
    virtual void OnActivate(UINT, CWnd*, BOOL) {}
    virtual void OnActivateApp(BOOL, HTASK) {}
    virtual void OnKeyDown(UINT, UINT, UINT) {}
    virtual void OnKeyUp(UINT, UINT, UINT) {}
    virtual void OnChar(UINT, UINT, UINT) {}
    virtual HBRUSH OnCtlColor(CDC*, CWnd*, UINT) { return NULL; }
    virtual HBRUSH CtlColor(CDC*, UINT) { return NULL; }
    LONG GetExStyle() const { return 0; }
    BOOL RedrawWindow(LPCRECT = NULL, CRgn* = NULL, UINT = 0) { return TRUE; }
    virtual BOOL CreateEx(DWORD exstyle, const char* cls, const char* name, DWORD style, const RECT& rect, CWnd* parent, UINT id, void* param = NULL);
    virtual void OnDestroy() {}
    virtual int OnCreate(LPCREATESTRUCT) { return 0; }
    virtual void OnPaint() {}
    virtual void OnSize(UINT, int, int) {}
    virtual void OnTimer(UINT_PTR) {}
    CWnd* m_pParent;
    CString m_strText;
    BOOL m_bVisible;
    int m_nID;
};
#define ID_APP_ABOUT 0xE140
#define ID_APP_EXIT 0xE141
#define ID_FILE_NEW 0xE100
#define ID_FILE_OPEN 0xE101
#define IDR_MAINFRAME 128
#define AFX_IDW_PANE_FIRST 0xE900
#define AFX_WS_DEFAULT_VIEW (WS_CHILD | WS_VISIBLE | WS_BORDER)
class CFrameWnd : public CWnd {
    DECLARE_DYNAMIC(CFrameWnd)
public:
    CFrameWnd() : m_hAccelTable(NULL) {}
    virtual BOOL Create(const char* cls, const char* title, DWORD style = WS_OVERLAPPEDWINDOW, const RECT& rect = CFrameWnd::rectDefault,
                        CWnd* parent = NULL, const char* menu = NULL, DWORD exstyle = 0, CCreateContext* ctx = NULL);
    virtual BOOL LoadFrame(UINT, DWORD = WS_OVERLAPPEDWINDOW, CWnd* = NULL, CCreateContext* = NULL) { return TRUE; }
    virtual BOOL OnCreateClient(LPCREATESTRUCT, CCreateContext*) { return TRUE; }
    HACCEL GetDefaultAccelerator() { return m_hAccelTable; }
    HACCEL m_hAccelTable;
    static const CRect rectDefault;
    void RecalcLayout(BOOL = TRUE) {}
    void ActivateFrame(int = -1) {}
};
class CView : public CWnd {};
class CDataExchange { public: BOOL m_bSaveAndValidate; CWnd* m_pDlgWnd; };
void DDX_Text(CDataExchange*, int, CString&);
void DDX_Text(CDataExchange*, int, int&);
void DDX_Text(CDataExchange*, int, float&);
void DDX_Check(CDataExchange*, int, int&);
void DDX_Radio(CDataExchange*, int, int&);
void DDX_Control(CDataExchange*, int, CWnd&);
void DDX_CBIndex(CDataExchange*, int, int&);
void DDX_LBIndex(CDataExchange*, int, int&);
void DDV_MaxChars(CDataExchange*, CString const&, int);
void DDV_MinMaxInt(CDataExchange*, int, int, int);
class CDialog : public CWnd {
    DECLARE_DYNAMIC(CDialog)
public:
    CDialog() : m_nIDTemplate(0) {}
    CDialog(UINT id, CWnd* parent = NULL) : m_nIDTemplate(id) { m_pParent = parent; }
    virtual int DoModal();
    virtual BOOL OnInitDialog() { return TRUE; }
    virtual void OnOK() { EndDialog(IDOK); }
    virtual void OnCancel() { EndDialog(IDCANCEL); }
    void EndDialog(int r) { m_nResult = r; }
    BOOL Create(UINT, CWnd* = NULL) { return TRUE; }
    UINT m_nIDTemplate;
    int m_nResult;
};
class CButton : public CWnd { public: int GetCheck() const { return m_check; } void SetCheck(int c) { m_check = c; } int m_check = 0; };
class CStatic : public CWnd {};
class CEdit : public CWnd {
    DECLARE_DYNAMIC(CEdit)
public:
    void SetSel(int, int, BOOL = FALSE) {}
    void ReplaceSel(const char*, BOOL = FALSE) {}
    void LimitText(int = 0) {}
    void Clear() {}
    void Copy() {}
    void Paste() {}
    void Cut() {}
    int LineLength(int = -1) const { return 0; }
    virtual BOOL Create(DWORD style, const RECT& r, CWnd* parent, UINT id) { return CWnd::Create(NULL, NULL, style, r, parent, id); }
};
class CListBox : public CWnd {
    DECLARE_DYNAMIC(CListBox)
public:
    int AddString(const char* s) { m_items.Add(s); return m_items.GetSize() - 1; }
    int InsertString(int i, const char* s) { if (i < 0) i = m_items.GetSize(); m_items.InsertAt(i, s); return i; }
    int DeleteString(UINT i) { if ((int)i < m_items.GetSize()) m_items.RemoveAt(i); return m_items.GetSize(); }
    void ResetContent() { m_items.RemoveAll(); m_sel = -1; }
    int GetCount() const { return m_items.GetSize(); }
    int GetCurSel() const { return m_sel; }
    int SetCurSel(int i) { m_sel = i; return i; }
    int GetTopIndex() const { return 0; }
    int SetTopIndex(int) { return 0; }
    void GetText(int i, CString& s) const { s = m_items[i]; }
    int FindString(int, const char* s) const { for (int i = 0; i < m_items.GetSize(); i++) if (m_items[i].CompareNoCase(s) == 0) return i; return LB_ERR; }
    int FindStringExact(int a, const char* s) const { return FindString(a, s); }
    DWORD_PTR GetItemData(int) const { return 0; }
    int SetItemData(int, DWORD_PTR) { return 0; }
    virtual BOOL Create(DWORD style, const RECT& r, CWnd* parent, UINT id) { return CWnd::Create(NULL, NULL, style, r, parent, id); }
    CStringArray m_items; int m_sel = -1;
};
class CComboBox : public CListBox {
public:
    int GetLBText(int i, char* s) const { strcpy(s, m_items[i]); return m_items[i].GetLength(); }
    void GetLBText(int i, CString& s) const { s = m_items[i]; }
    int SelectString(int, const char* s) { m_sel = FindString(-1, s); return m_sel; }
};
class CFileDialog : public CDialog {
public:
    CFileDialog(BOOL, const char* = NULL, const char* = NULL, DWORD = 0, const char* = NULL, CWnd* = NULL) {}
    virtual int DoModal() { return IDCANCEL; }
    CString GetPathName() const { return CString(); }
    CString GetFileName() const { return CString(); }
    OPENFILENAME m_ofn;
};

// ---------------------------------------------------------------- threads & sync
class CSyncObject : public CObject {
public:
    virtual ~CSyncObject() {}
    virtual BOOL Lock(DWORD = INFINITE) = 0;
    virtual BOOL Unlock() = 0;
};
class CCriticalSection : public CSyncObject {
public:
    CCriticalSection();
    virtual ~CCriticalSection();
    virtual BOOL Lock(DWORD = INFINITE);
    virtual BOOL Unlock();
    void* m_impl;
};
class CMutex : public CCriticalSection { public: CMutex(BOOL = FALSE, const char* = NULL, void* = NULL) {} };
class CEvent : public CSyncObject {
public:
    CEvent(BOOL bInitiallyOwn = FALSE, BOOL bManualReset = FALSE, const char* = NULL, void* = NULL);
    virtual ~CEvent();
    BOOL SetEvent();
    BOOL ResetEvent();
    BOOL PulseEvent();
    virtual BOOL Lock(DWORD timeout = INFINITE);
    virtual BOOL Unlock() { return TRUE; }
    void* m_impl;
    operator HANDLE() const { return (HANDLE)this; }
};
class CSingleLock {
public:
    CSingleLock(CSyncObject* p, BOOL initial = FALSE) : m_p(p), m_locked(FALSE) { if (initial) Lock(); }
    ~CSingleLock() { Unlock(); }
    BOOL Lock(DWORD t = INFINITE) { if (!m_locked && m_p) m_locked = m_p->Lock(t); return m_locked; }
    BOOL Unlock() { if (m_locked && m_p) { m_p->Unlock(); m_locked = FALSE; } return TRUE; }
    BOOL IsLocked() const { return m_locked; }
    CSyncObject* m_p; BOOL m_locked;
};
typedef UINT (*AFX_THREADPROC)(LPVOID);
class CWinThread : public CCmdTarget {
    DECLARE_DYNAMIC(CWinThread)
public:
    CWinThread();
    CWinThread(AFX_THREADPROC proc, LPVOID param);
    virtual ~CWinThread();
    BOOL CreateThread(DWORD flags = 0, UINT stack = 0, void* sec = NULL);
    virtual BOOL InitInstance() { return TRUE; }
    virtual int ExitInstance() { return 0; }
    virtual int Run();
    virtual BOOL OnIdle(LONG) { return FALSE; }
    virtual BOOL PreTranslateMessage(MSG*) { return FALSE; }
    DWORD SuspendThread();
    DWORD ResumeThread();
    BOOL SetThreadPriority(int) { return TRUE; }
    int GetThreadPriority() { return 0; }
    BOOL PostThreadMessage(UINT, WPARAM, LPARAM) { return TRUE; }
    HANDLE m_hThread;
    DWORD m_nThreadID;
    BOOL m_bAutoDelete;
    CWnd* m_pMainWnd;
    AFX_THREADPROC m_pfnThreadProc;
    LPVOID m_pThreadParams;
    void* m_impl;
    operator HANDLE() const { return m_hThread; }
};
CWinThread* AfxBeginThread(AFX_THREADPROC proc, LPVOID param, int prio = THREAD_PRIORITY_NORMAL, UINT stack = 0, DWORD flags = 0, void* sec = NULL);
CWinThread* AfxBeginThread(CRuntimeClass* cls, int prio = THREAD_PRIORITY_NORMAL, UINT stack = 0, DWORD flags = 0, void* sec = NULL);
void AfxEndThread(UINT code, BOOL = TRUE);
DWORD WaitForSingleObject(HANDLE h, DWORD ms);

// ---------------------------------------------------------------- application
class CWinApp : public CWinThread {
    DECLARE_DYNAMIC(CWinApp)
public:
    CWinApp(const char* name = NULL);
    virtual ~CWinApp();
    virtual BOOL InitInstance() { return TRUE; }
    virtual int ExitInstance() { return 0; }
    virtual int Run() { return ExitInstance(); }
    virtual BOOL OnIdle(LONG) { return FALSE; }
    UINT GetProfileInt(const char* section, const char* entry, int def);
    CString GetProfileString(const char* section, const char* entry, const char* def = NULL);
    BOOL WriteProfileInt(const char* section, const char* entry, int v);
    BOOL WriteProfileString(const char* section, const char* entry, const char* v);
    BOOL GetProfileBinary(const char*, const char*, BYTE** data, UINT* n) { *data = NULL; *n = 0; return FALSE; }
    BOOL WriteProfileBinary(const char*, const char*, const BYTE*, UINT) { return TRUE; }
    void SetRegistryKey(const char*) {}
    void LoadStdProfileSettings(UINT = 4) {}
    void OnFileNew() {}
    void OnFileOpen() {}
    HCURSOR LoadCursor(const char*) const { return NULL; }
    HCURSOR LoadCursor(UINT) const { return NULL; }
    HCURSOR LoadStandardCursor(const char*) const { return NULL; }
    HICON LoadIcon(UINT) const { return NULL; }
    HICON LoadIcon(const char*) const { return NULL; }
    void Enable3dControls() {}
    void Enable3dControlsStatic() {}
    HINSTANCE m_hInstance;
    const char* m_pszAppName;
    const char* m_pszExeName;
    const char* m_pszProfileName;
    const char* m_pszRegistryKey;
    char* m_lpCmdLine;
    int m_nCmdShow;
};
CWinApp* AfxGetApp();
CWnd* AfxGetMainWnd();
HINSTANCE AfxGetInstanceHandle();
HINSTANCE AfxGetResourceHandle();
int AfxMessageBox(const char* text, UINT type = MB_OK, UINT help = 0);
int AfxMessageBox(UINT id, UINT type = MB_OK, UINT help = (UINT)-1);
const char* AfxRegisterWndClass(UINT, HCURSOR = NULL, HBRUSH = NULL, HICON = NULL);
void AfxFormatString1(CString& r, UINT, const char* s);
BOOL AfxWinInit(HINSTANCE, HINSTANCE, char*, int);
// tree control (only referenced by sound diagnostics)
struct _TREEITEM; typedef _TREEITEM* HTREEITEM;
#define TVI_ROOT ((HTREEITEM)(intptr_t)-0x10000)
class CTreeCtrl : public CWnd {
public:
    HTREEITEM InsertItem(const char*, HTREEITEM = TVI_ROOT, HTREEITEM = NULL) { return NULL; }
};
class CToolTipCtrl : public CWnd {};
#define LPSTR_TEXTCALLBACK ((char*)(intptr_t)-1)
#define NM_CLICK (-2)
#define NM_DBLCLK (-3)
struct NMHDR { HWND hwndFrom; UINT_PTR idFrom; UINT code; };
#define MAKEINTRESOURCE(i) ((char*)(uintptr_t)((WORD)(i)))
#define MOUSEEVENTF_MOVE 0x1
#define MOUSEEVENTF_LEFTDOWN 0x2
#define MOUSEEVENTF_LEFTUP 0x4
#define MOUSEEVENTF_RIGHTDOWN 0x8
#define MOUSEEVENTF_RIGHTUP 0x10
#define MOUSEEVENTF_ABSOLUTE 0x8000
void mouse_event(DWORD flags, DWORD dx, DWORD dy, DWORD data, uintptr_t extra);
BOOL AdjustWindowRectEx(LPRECT r, DWORD style, BOOL menu, DWORD exstyle);
BOOL AdjustWindowRect(LPRECT r, DWORD style, BOOL menu);
int SaveDC(HDC dc);
BOOL RestoreDC(HDC dc, int saved);
#define HALFTONE 4
#define COLORONCOLOR 3
int SetStretchBltMode(HDC dc, int mode);
#define ON_WM_CTLCOLOR()
#define ON_WM_CTLCOLOR_REFLECT()
#define ON_WM_SYSKEYDOWN()
#define ON_WM_SYSKEYUP()
#define ON_WM_NCMOUSEMOVE()
#define ON_WM_SETTINGCHANGE()
#define ON_WM_SHOWWINDOW()
#define ON_WM_MOUSEWHEEL()
#define ON_WM_RBUTTONDBLCLK()
#define ON_WM_LBUTTONDBLCLK()
#define ON_WM_CAPTURECHANGED()
#define ON_WM_NCLBUTTONDOWN()
#define ON_WM_HSCROLL()
#define ON_WM_VSCROLL()
#define ON_WM_DRAWITEM()
#define ON_WM_MEASUREITEM()
#define ON_WM_GETDLGCODE()
#define ON_NOTIFY(code, id, fn)
#define ON_CONTROL_REFLECT(code, fn)
#define ON_EN_KILLFOCUS(id, fn)
#define ON_EN_SETFOCUS(id, fn)
#define ON_BN_DOUBLECLICKED(id, fn)
#define ON_LBN_DBLCLK(id, fn)
#define ON_CBN_EDITCHANGE(id, fn)
#define ON_CBN_DROPDOWN(id, fn)
#define ON_COMMAND_RANGE(a, b, fn)
#define RDW_INVALIDATE 0x1
#define RDW_INTERNALPAINT 0x2
#define RDW_ERASE 0x4
#define RDW_NOERASE 0x20
#define RDW_NOCHILDREN 0x40
#define RDW_ALLCHILDREN 0x80
#define RDW_UPDATENOW 0x100
#define RDW_FRAME 0x400
#define SWP_FRAMECHANGED 0x20
#define SWP_DRAWFRAME 0x20
#define SWP_NOCOPYBITS 0x100
#define SWP_NOACTIVATE 0x10
#define LBS_NOINTEGRALHEIGHT 0x100
#define LBS_HASSTRINGS 0x40
#define WS_VSCROLL 0x00200000L
#define WS_HSCROLL 0x00100000L
#define ES_LEFT 0
#define ES_MULTILINE 4
#define ES_WANTRETURN 0x1000
#define WS_EX_CLIENTEDGE 0x200
#define WS_EX_TOOLWINDOW 0x80
#define CTLCOLOR_MSGBOX 0
#define CTLCOLOR_EDIT 1
#define CTLCOLOR_LISTBOX 2
#define CTLCOLOR_BTN 3
#define CTLCOLOR_DLG 4
#define CTLCOLOR_STATIC 6
HICON LoadIcon(HINSTANCE, const char*);
HACCEL LoadAccelerators(HINSTANCE, const char*);
BOOL WaitMessage();
BOOL RedrawWindow(HWND, const RECT*, HRGN, UINT);
BOOL SetThreadPriority(HANDLE, int);
DWORD SuspendThread(HANDLE);
DWORD ResumeThread(HANDLE);
