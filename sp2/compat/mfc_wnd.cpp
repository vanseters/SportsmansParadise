// Windows, application object, threads, message queue, profile settings and
// assorted Win32 functions, implemented on the platform layer.
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include "afxwin.h"
#include "vfs.h"
#include "../platform/platform.h"

// ===================================================================== app
static CWinApp* g_pApp = NULL;
static HINSTANCE g_hInst = (HINSTANCE)(uintptr_t)0x400000;
CWinApp* AfxGetApp() { return g_pApp; }
CWnd* AfxGetMainWnd() { return g_pApp ? g_pApp->m_pMainWnd : NULL; }
HINSTANCE AfxGetInstanceHandle() { return g_hInst; }
HINSTANCE AfxGetResourceHandle() { return g_hInst; }
int AfxMessageBox(const char* text, UINT type, UINT) { return plat::message_box(text, "Sportsman's Paradise 2", type); }
int AfxMessageBox(UINT id, UINT type, UINT) { CString s; s.LoadString(id); return AfxMessageBox(s, type, 0); }
const char* AfxRegisterWndClass(UINT, HCURSOR, HBRUSH, HICON) { return "SP2Window"; }
void AfxFormatString1(CString& r, UINT id, const char* s) { CString f; f.LoadString(id); f.Replace("%1", s); r = f; }
BOOL AfxWinInit(HINSTANCE, HINSTANCE, char*, int) { return TRUE; }

IMPLEMENT_DYNAMIC(CWinThread, CCmdTarget)
IMPLEMENT_DYNAMIC(CWinApp, CWinThread)
CWinApp::CWinApp(const char* name) {
    g_pApp = this;
    m_hInstance = g_hInst; m_pszAppName = name ? name : "Sportsman's Paradise 2";
    m_pszExeName = "SP2"; m_pszProfileName = "SP2.ini"; m_pszRegistryKey = NULL;
    m_lpCmdLine = (char*)""; m_nCmdShow = SW_SHOW;
}
CWinApp::~CWinApp() { if (g_pApp == this) g_pApp = NULL; }

// ---------------------------------------------------------------- profile (INI in the user folder)
static std::map<std::string, std::map<std::string, std::string>> g_ini;
static bool g_iniLoaded = false;
static std::string lc(const std::string& s) { std::string r = s; for (auto& c : r) c = (char)tolower((unsigned char)c); return r; }
static void ini_load() {
    if (g_iniLoaded) return;
    g_iniLoaded = true;
    std::vector<uint8_t> d;
    if (!vfs::read_file("SP2.ini", d)) return;
    std::string sec, line;
    d.push_back('\n');
    for (uint8_t ch : d) {
        if (ch == '\n') {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty() && line[0] == '[') { size_t e = line.find(']'); sec = lc(line.substr(1, e - 1)); }
            else { size_t eq = line.find('='); if (eq != std::string::npos) g_ini[sec][lc(line.substr(0, eq))] = line.substr(eq + 1); }
            line.clear();
        } else line += (char)ch;
    }
}
static void ini_save() {
    std::string out;
    for (auto& s : g_ini) {
        out += "[" + s.first + "]\n";
        for (auto& k : s.second) out += k.first + "=" + k.second + "\n";
        out += "\n";
    }
    vfs::write_file("SP2.ini", out.data(), out.size());
}
UINT CWinApp::GetProfileInt(const char* sec, const char* key, int def) {
    ini_load();
    auto s = g_ini.find(lc(sec)); if (s == g_ini.end()) return def;
    auto k = s->second.find(lc(key)); if (k == s->second.end()) return def;
    return (UINT)atoi(k->second.c_str());
}
CString CWinApp::GetProfileString(const char* sec, const char* key, const char* def) {
    ini_load();
    auto s = g_ini.find(lc(sec)); if (s == g_ini.end()) return CString(def ? def : "");
    auto k = s->second.find(lc(key)); if (k == s->second.end()) return CString(def ? def : "");
    return CString(k->second.c_str());
}
BOOL CWinApp::WriteProfileInt(const char* sec, const char* key, int v) {
    ini_load(); char b[32]; snprintf(b, sizeof b, "%d", v); g_ini[lc(sec)][lc(key)] = b; ini_save(); return TRUE;
}
BOOL CWinApp::WriteProfileString(const char* sec, const char* key, const char* v) {
    ini_load();
    if (!key) { g_ini.erase(lc(sec)); ini_save(); return TRUE; }
    if (!v) g_ini[lc(sec)].erase(lc(key)); else g_ini[lc(sec)][lc(key)] = v;
    ini_save(); return TRUE;
}
LONG RegOpenKeyEx(HKEY, const char*, DWORD, DWORD, HKEY* out) { if (out) *out = (HKEY)(uintptr_t)1; return 2; }
LONG RegCreateKeyEx(HKEY, const char*, DWORD, char*, DWORD, DWORD, void*, HKEY* out, DWORD*) { if (out) *out = (HKEY)(uintptr_t)1; return ERROR_SUCCESS; }
LONG RegQueryValueEx(HKEY, const char*, DWORD*, DWORD*, BYTE*, DWORD*) { return 2; }
LONG RegSetValueEx(HKEY, const char*, DWORD, DWORD, const BYTE*, DWORD) { return ERROR_SUCCESS; }
LONG RegCloseKey(HKEY) { return ERROR_SUCCESS; }

// ===================================================================== threads & sync
struct ThreadImpl { std::thread th; };
CWinThread::CWinThread() : m_hThread(NULL), m_nThreadID(0), m_bAutoDelete(TRUE), m_pMainWnd(NULL), m_pfnThreadProc(NULL), m_pThreadParams(NULL), m_impl(NULL) {}
CWinThread::CWinThread(AFX_THREADPROC proc, LPVOID param) : CWinThread() { m_pfnThreadProc = proc; m_pThreadParams = param; }
CWinThread::~CWinThread() {
    ThreadImpl* t = (ThreadImpl*)m_impl;
    if (t) { if (t->th.joinable()) t->th.detach(); delete t; }
}
int CWinThread::Run() { return 0; }
BOOL CWinThread::CreateThread(DWORD, UINT, void*) {
    // The game's only CWinThread (SGameServer) returns from Run() immediately;
    // run its startup synchronously like a thread that finishes at once.
    m_hThread = (HANDLE)this;
    if (InitInstance()) Run();
    ExitInstance();
    return TRUE;
}
DWORD CWinThread::SuspendThread() { return 0; }
DWORD CWinThread::ResumeThread() { return 0; }
CWinThread* AfxBeginThread(AFX_THREADPROC proc, LPVOID param, int, UINT, DWORD, void*) {
    CWinThread* t = new CWinThread(proc, param);
    ThreadImpl* ti = new ThreadImpl;
    t->m_impl = ti; t->m_hThread = (HANDLE)t;
    ti->th = std::thread([proc, param]() { proc(param); });
    return t;
}
CWinThread* AfxBeginThread(CRuntimeClass* cls, int, UINT, DWORD, void*) {
    CWinThread* t = (CWinThread*)cls->CreateObject();
    if (t) t->CreateThread();
    return t;
}
void AfxEndThread(UINT, BOOL) {}
DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_OBJECT_0; }
BOOL SetThreadPriority(HANDLE, int) { return TRUE; }
DWORD SuspendThread(HANDLE) { return 0; }
DWORD ResumeThread(HANDLE) { return 0; }
BOOL CloseHandle(HANDLE) { return TRUE; }

CCriticalSection::CCriticalSection() { m_impl = new std::recursive_mutex; }
CCriticalSection::~CCriticalSection() { delete (std::recursive_mutex*)m_impl; }
BOOL CCriticalSection::Lock(DWORD) { ((std::recursive_mutex*)m_impl)->lock(); return TRUE; }
BOOL CCriticalSection::Unlock() { ((std::recursive_mutex*)m_impl)->unlock(); return TRUE; }
struct EventImpl { std::mutex m; std::condition_variable cv; bool set = false; bool manual = false; };
CEvent::CEvent(BOOL own, BOOL manual, const char*, void*) { EventImpl* e = new EventImpl; e->set = own != 0; e->manual = manual != 0; m_impl = e; }
CEvent::~CEvent() { delete (EventImpl*)m_impl; }
BOOL CEvent::SetEvent() { EventImpl* e = (EventImpl*)m_impl; { std::lock_guard<std::mutex> l(e->m); e->set = true; } e->cv.notify_all(); return TRUE; }
BOOL CEvent::ResetEvent() { EventImpl* e = (EventImpl*)m_impl; std::lock_guard<std::mutex> l(e->m); e->set = false; return TRUE; }
BOOL CEvent::PulseEvent() { SetEvent(); ResetEvent(); return TRUE; }
BOOL CEvent::Lock(DWORD t) {
    EventImpl* e = (EventImpl*)m_impl;
    std::unique_lock<std::mutex> l(e->m);
    bool ok = t == INFINITE ? (e->cv.wait(l, [e] { return e->set; }), true) : e->cv.wait_for(l, std::chrono::milliseconds(t), [e] { return e->set; });
    if (ok && !e->manual) e->set = false;
    return ok;
}

// ===================================================================== windows
// Never destroyed: global CWnd objects unregister themselves during exit.
static std::map<HWND, CWnd*>& g_wndsRef() { static auto* m = new std::map<HWND, CWnd*>; return *m; }
#define g_wnds g_wndsRef()
static uintptr_t g_nextHwnd = 0x1000;
IMPLEMENT_DYNAMIC(CWnd, CCmdTarget)
IMPLEMENT_DYNAMIC(CFrameWnd, CWnd)
IMPLEMENT_DYNAMIC(CDialog, CWnd)
IMPLEMENT_DYNAMIC(CEdit, CWnd)
IMPLEMENT_DYNAMIC(CListBox, CWnd)
const CRect CFrameWnd::rectDefault(0, 0, 640, 480);
CWnd::CWnd() : m_hWnd(NULL), m_pParent(NULL), m_bVisible(FALSE), m_nID(0) {}
CWnd::~CWnd() { if (m_hWnd) g_wnds.erase(m_hWnd); }
CWnd* CWnd::FromHandle(HWND h) { auto it = g_wnds.find(h); return it == g_wnds.end() ? NULL : it->second; }
static int g_gameW = 640, g_gameH = 480;
BOOL CWnd::Create(const char*, const char* name, DWORD, const RECT&, CWnd* parent, UINT id, CCreateContext*) {
    m_hWnd = (HWND)(g_nextHwnd += 0x10); g_wnds[m_hWnd] = this;
    m_pParent = parent; m_nID = id; if (name) m_strText = name;
    return TRUE;
}
BOOL CWnd::CreateEx(DWORD, const char* cls, const char* name, DWORD style, int, int, int, int, HWND parent, HMENU, void*) {
    return CWnd::Create(cls, name, style, CRect(0, 0, g_gameW, g_gameH), FromHandle(parent), 0, NULL);
}
BOOL CWnd::CreateEx(DWORD, const char* cls, const char* name, DWORD style, const RECT& r, CWnd* parent, UINT id, void*) {
    return CWnd::Create(cls, name, style, r, parent, id, NULL);
}
BOOL CWnd::DestroyWindow() { if (m_hWnd) { g_wnds.erase(m_hWnd); m_hWnd = NULL; } return TRUE; }
LRESULT CWnd::WindowProc(UINT msg, WPARAM w, LPARAM l) { return DefWindowProc(msg, w, l); }
LRESULT CWnd::DefWindowProc(UINT msg, WPARAM, LPARAM) {
    if (msg == WM_CLOSE) { if (this == AfxGetMainWnd()) PostQuitMessage(0); }
    return 0;
}
BOOL CWnd::ShowWindow(int cmd) { m_bVisible = cmd != SW_HIDE; return TRUE; }
BOOL CWnd::PostMessage(UINT msg, WPARAM w, LPARAM l) { return ::PostMessage(m_hWnd, msg, w, l); }
LRESULT CWnd::SendMessage(UINT msg, WPARAM w, LPARAM l) { return WindowProc(msg, w, l); }
void CWnd::GetWindowRect(LPRECT r) const { SetRect(r, 0, 0, g_gameW, g_gameH); }
void CWnd::GetClientRect(LPRECT r) const { SetRect(r, 0, 0, g_gameW, g_gameH); }
void CWnd::MoveWindow(int, int, int, int, BOOL) {}
void CWnd::MoveWindow(LPCRECT, BOOL) {}
int CWnd::GetWindowText(char* s, int n) const { strncpy(s, m_strText, n - 1); s[n - 1] = 0; return (int)strlen(s); }
CWnd* CWnd::GetDlgItem(int) const { return NULL; }
CMenu* CWnd::GetSystemMenu(BOOL) const { static CMenu m; return &m; }
int CWnd::MessageBox(const char* text, const char* caption, UINT type) { return plat::message_box(text, caption ? caption : "Sportsman's Paradise 2", type); }
BOOL CFrameWnd::Create(const char* cls, const char* title, DWORD style, const RECT& rect, CWnd* parent, const char*, DWORD, CCreateContext* ctx) {
    return CWnd::Create(cls, title, style, rect, parent, 0, ctx);
}
int CDialog::DoModal() { m_nResult = IDOK; OnInitDialog(); return IDOK; }
void DDX_Text(CDataExchange*, int, CString&) {}
void DDX_Text(CDataExchange*, int, int&) {}
void DDX_Text(CDataExchange*, int, float&) {}
void DDX_Check(CDataExchange*, int, int&) {}
void DDX_Radio(CDataExchange*, int, int&) {}
void DDX_Control(CDataExchange*, int, CWnd&) {}
void DDX_CBIndex(CDataExchange*, int, int&) {}
void DDX_LBIndex(CDataExchange*, int, int&) {}
void DDV_MaxChars(CDataExchange*, CString const&, int) {}
void DDV_MinMaxInt(CDataExchange*, int, int, int) {}
BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD) { return TRUE; }
BOOL AdjustWindowRect(LPRECT, DWORD, BOOL) { return TRUE; }
HICON LoadIcon(HINSTANCE, const char*) { return NULL; }
HACCEL LoadAccelerators(HINSTANCE, const char*) { return NULL; }
BOOL RedrawWindow(HWND, const RECT*, HRGN, UINT) { return TRUE; }
BOOL IsWindow(HWND h) { return h && g_wnds.count(h); }
HWND GetActiveWindow() { CWnd* w = AfxGetMainWnd(); return w ? w->m_hWnd : NULL; }
HWND GetForegroundWindow() { return GetActiveWindow(); }
HWND SetFocus(HWND h) { return h; }
HWND GetFocus() { return GetActiveWindow(); }
BOOL ShowWindow(HWND, int) { return TRUE; }
BOOL UpdateWindow(HWND) { return TRUE; }
BOOL InvalidateRect(HWND, const RECT*, BOOL) { return TRUE; }
BOOL GetClientRect(HWND, LPRECT r) { SetRect(r, 0, 0, g_gameW, g_gameH); return TRUE; }
BOOL GetWindowRect(HWND, LPRECT r) { SetRect(r, 0, 0, g_gameW, g_gameH); return TRUE; }
BOOL ClientToScreen(HWND, LPPOINT) { return TRUE; }
BOOL ScreenToClient(HWND, LPPOINT) { return TRUE; }
int MessageBox(HWND, const char* text, const char* caption, UINT type) { return plat::message_box(text, caption ? caption : "", type); }
int GetSystemMetrics(int i) { return i == SM_CXSCREEN ? g_gameW : i == SM_CYSCREEN ? g_gameH : 0; }
BOOL MessageBeep(UINT) { return TRUE; }

// ===================================================================== message queue
static std::deque<MSG> g_queue;
static std::recursive_mutex g_qlock;
static bool g_quit = false;
static int g_btnState = 0;
static void push(HWND h, UINT m, WPARAM w, LPARAM l) {
    MSG msg; memset(&msg, 0, sizeof msg);
    msg.hwnd = h; msg.message = m; msg.wParam = w; msg.lParam = l; msg.time = plat::ticks_ms();
    int x, y; plat::get_mouse(x, y); msg.pt.x = x; msg.pt.y = y;
    std::lock_guard<std::recursive_mutex> lk(g_qlock);
    // Coalesce consecutive mouse moves like Windows does.
    if (m == WM_MOUSEMOVE && !g_queue.empty() && g_queue.back().message == WM_MOUSEMOVE) { g_queue.back() = msg; return; }
    g_queue.push_back(msg);
}
void SDXInput_Tick();
static void pump_platform() {
    plat::pump();
    SDXInput_Tick();
    plat::Event e;
    HWND main = GetActiveWindow();
    while (plat::poll_event(e)) {
        WPARAM mk = 0;
        int b = plat::mouse_buttons();
        if (b & 1) mk |= MK_LBUTTON; if (b & 2) mk |= MK_RBUTTON; if (b & 4) mk |= MK_MBUTTON;
        if (plat::vk_state()[VK_SHIFT]) mk |= MK_SHIFT; if (plat::vk_state()[VK_CONTROL]) mk |= MK_CONTROL;
        switch (e.type) {
        case plat::EV_MOUSEMOVE: push(main, WM_MOUSEMOVE, mk, MAKELPARAM(e.x, e.y)); break;
        case plat::EV_BUTTONDOWN: push(main, e.button == 0 ? WM_LBUTTONDOWN : e.button == 1 ? WM_RBUTTONDOWN : WM_MBUTTONDOWN, mk, MAKELPARAM(e.x, e.y)); break;
        case plat::EV_BUTTONUP: push(main, e.button == 0 ? WM_LBUTTONUP : e.button == 1 ? WM_RBUTTONUP : WM_MBUTTONUP, mk, MAKELPARAM(e.x, e.y)); break;
        case plat::EV_KEYDOWN: push(main, WM_KEYDOWN, e.vk, (LPARAM)(1 | (e.dik << 16) | (e.repeat ? (1 << 30) : 0))); break;
        case plat::EV_KEYUP: push(main, WM_KEYUP, e.vk, (LPARAM)(1 | (e.dik << 16) | (3u << 30))); break;
        case plat::EV_CHAR: push(main, WM_CHAR, e.ch, 1); break;
        case plat::EV_QUIT: push(main, WM_CLOSE, 0, 0); break;
        case plat::EV_FOCUS: push(main, WM_ACTIVATEAPP, e.gained, 0); break;
        }
        (void)g_btnState;
    }
}
void compat_pump_events() { pump_platform(); }
BOOL PeekMessage(LPMSG msg, HWND, UINT, UINT, UINT remove) {
    pump_platform();
    std::lock_guard<std::recursive_mutex> lk(g_qlock);
    if (g_queue.empty()) return FALSE;
    *msg = g_queue.front();
    if (remove & PM_REMOVE) g_queue.pop_front();
    return TRUE;
}
BOOL GetMessage(LPMSG msg, HWND, UINT, UINT) {
    for (;;) {
        pump_platform();
        {
            std::lock_guard<std::recursive_mutex> lk(g_qlock);
            if (!g_queue.empty()) { *msg = g_queue.front(); g_queue.pop_front(); return msg->message != WM_QUIT; }
        }
        plat::sleep_ms(1);
    }
}
BOOL TranslateMessage(const MSG*) { return TRUE; }
int TranslateAccelerator(HWND, HACCEL, LPMSG) { return 0; }
LRESULT DispatchMessage(const MSG* m) {
    CWnd* w = CWnd::FromHandle(m->hwnd);
    if (!w) w = AfxGetMainWnd();
    if (!w) return 0;
    return w->WindowProc(m->message, m->wParam, m->lParam);
}
void PostQuitMessage(int code) { g_quit = true; push(GetActiveWindow(), WM_QUIT, code, 0); }
BOOL PostMessage(HWND h, UINT m, WPARAM w, LPARAM l) { push(h ? h : GetActiveWindow(), m, w, l); return TRUE; }
LRESULT SendMessage(HWND h, UINT m, WPARAM w, LPARAM l) { CWnd* c = CWnd::FromHandle(h); return c ? c->WindowProc(m, w, l) : 0; }
BOOL WaitMessage() { plat::sleep_ms(5); pump_platform(); return TRUE; }

// ===================================================================== time, input, misc Win32
DWORD GetTickCount() { return plat::ticks_ms(); }
DWORD timeGetTime() { return plat::ticks_ms(); }
UINT timeBeginPeriod(UINT) { return 0; }
UINT timeEndPeriod(UINT) { return 0; }
void Sleep(DWORD ms) {
    uint32_t end = plat::ticks_ms() + ms;
    while (true) {
        uint32_t now = plat::ticks_ms();
        if ((int32_t)(end - now) <= 0) break;
        uint32_t step = end - now; if (step > 20) step = 20;
        plat::sleep_ms(step);
        if (ms >= 50) plat::pump();
    }
}
BOOL QueryPerformanceCounter(LONGLONG* p) { *p = (LONGLONG)(plat::seconds() * 1000000.0); return TRUE; }
BOOL QueryPerformanceFrequency(LONGLONG* p) { *p = 1000000; return TRUE; }
void GetLocalTime(SYSTEMTIME* st) {
    time_t t = time(NULL); struct tm m;
#ifdef _WIN32
    localtime_s(&m, &t);
#else
    localtime_r(&t, &m);
#endif
    st->wYear = (WORD)(m.tm_year + 1900); st->wMonth = (WORD)(m.tm_mon + 1); st->wDayOfWeek = (WORD)m.tm_wday;
    st->wDay = (WORD)m.tm_mday; st->wHour = (WORD)m.tm_hour; st->wMinute = (WORD)m.tm_min; st->wSecond = (WORD)m.tm_sec; st->wMilliseconds = 0;
}
void GetSystemTime(SYSTEMTIME* st) { GetLocalTime(st); }
HGLOBAL GlobalAlloc(UINT, size_t n) { return calloc(1, n ? n : 1); }
void* GlobalLock(HGLOBAL h) { return h; }
BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
HGLOBAL GlobalFree(HGLOBAL h) { free(h); return NULL; }
BOOL GetCursorPos(LPPOINT p) { int x, y; plat::get_mouse(x, y); p->x = x; p->y = y; return TRUE; }
BOOL SetCursorPos(int x, int y) { plat::warp_mouse(x, y); return TRUE; }
static int g_cursorCount = 0;
int ShowCursor(BOOL show) { g_cursorCount += show ? 1 : -1; return g_cursorCount; }
BOOL ClipCursor(const RECT*) { return TRUE; }
HCURSOR SetCursor(HCURSOR c) { return c; }
HCURSOR LoadCursor(HINSTANCE, const char*) { return NULL; }
SHORT GetAsyncKeyState(int vk) {
    if (vk == VK_LBUTTON) return (plat::mouse_buttons() & 1) ? (SHORT)0x8000 : 0;
    if (vk == VK_RBUTTON) return (plat::mouse_buttons() & 2) ? (SHORT)0x8000 : 0;
    if (vk == VK_MBUTTON) return (plat::mouse_buttons() & 4) ? (SHORT)0x8000 : 0;
    return (vk >= 0 && vk < 256 && plat::vk_state()[vk]) ? (SHORT)0x8000 : 0;
}
SHORT GetKeyState(int vk) { return GetAsyncKeyState(vk); }
BOOL GetKeyboardState(BYTE* keys) { for (int i = 0; i < 256; i++) keys[i] = plat::vk_state()[i] ? 0x80 : 0; return TRUE; }
HWND SetCapture(HWND h) { return h; }
BOOL ReleaseCapture() { return TRUE; }
void mouse_event(DWORD, DWORD, DWORD, DWORD, uintptr_t) {}
BOOL CreateProcess(const char*, char*, void*, void*, BOOL, DWORD, void*, const char*, STARTUPINFO*, PROCESS_INFORMATION*) { return FALSE; }
HINSTANCE ShellExecute(HWND, const char*, const char*, const char*, const char*, int) { return NULL; }
DWORD GetLastError() { return 0; }
DWORD FormatMessage(DWORD, const void*, DWORD, DWORD, char* buf, DWORD n, va_list*) { if (buf && n) buf[0] = 0; return 0; }
HMODULE LoadLibrary(const char*) { return NULL; }
BOOL FreeLibrary(HMODULE) { return TRUE; }
void* GetProcAddress(HMODULE, const char*) { return NULL; }
HRESULT CoInitialize(void*) { return S_OK; }
void CoUninitialize() {}
HRESULT DirectDrawCreate(GUID*, LPDIRECTDRAW* p, IUnknown*) { if (p) *p = NULL; return E_FAIL; }
INT DirectXSetupGetVersion(DWORD* v, DWORD* r) { if (v) *v = 0x00040006; if (r) *r = 0; return 1; }
void OutputDebugString(const char* s) { fputs(s, stderr); }

DWORD GetCurrentDirectory(DWORD n, char* buf) {
    std::string c = vfs::cwd();
    std::string w = "C:\\" + c; for (auto& ch : w) if (ch == '/') ch = '\\';
    if (buf && n) { strncpy(buf, w.c_str(), n - 1); buf[n - 1] = 0; }
    return (DWORD)w.size();
}
BOOL SetCurrentDirectory(const char* d) { vfs::set_cwd(d); return TRUE; }
DWORD GetModuleFileName(HMODULE, char* buf, DWORD n) { const char* s = "C:\\Sportsman's Paradise 2.exe"; strncpy(buf, s, n - 1); buf[n - 1] = 0; return (DWORD)strlen(buf); }
BOOL CreateDirectory(const char* d, void*) { return vfs::make_dir(d); }
BOOL DeleteFile(const char* n) { return vfs::remove(n); }
BOOL CopyFile(const char* a, const char* b, BOOL fail) {
    if (fail && vfs::exists(b)) return FALSE;
    std::vector<uint8_t> d; if (!vfs::read_file(a, d)) return FALSE; return vfs::write_file(b, d.data(), d.size());
}
DWORD GetFileAttributes(const char* n) { vfs::Entry e; if (!vfs::stat(n, e)) return 0xFFFFFFFF; return e.isDir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL; }
#ifndef _WIN32
extern "C" {
char* _getcwd(char* buf, int n) { GetCurrentDirectory(n, buf); return buf; }
int _chdir(const char* d) { vfs::set_cwd(d); return 0; }
int _mkdir(const char* d) { return vfs::make_dir(d) ? 0 : -1; }
}
int _stricmp(const char* a, const char* b) {
    while (*a && *b) { int d = tolower((unsigned char)*a) - tolower((unsigned char)*b); if (d) return d; a++; b++; }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}
int _strnicmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) { int d = tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]); if (d || !a[i]) return d; }
    return 0;
}
char* _strupr(char* s) { for (char* p = s; *p; p++) *p = (char)toupper((unsigned char)*p); return s; }
char* _strlwr(char* s) { for (char* p = s; *p; p++) *p = (char)tolower((unsigned char)*p); return s; }
static char* conv(unsigned long long v, bool neg, char* buf, int radix) {
    char tmp[72]; int i = 0;
    if (radix < 2 || radix > 36) radix = 10;
    do { int d = (int)(v % radix); tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= radix; } while (v);
    int k = 0; if (neg) buf[k++] = '-';
    while (i) buf[k++] = tmp[--i];
    buf[k] = 0; return buf;
}
char* _itoa(int v, char* buf, int radix) { if (radix == 10 && v < 0) return conv((unsigned long long)(-(long long)v), true, buf, 10); return conv((unsigned)v, false, buf, radix); }
char* _ltoa(long v, char* buf, int radix) { if (radix == 10 && v < 0) return conv((unsigned long long)(-(long long)v), true, buf, 10); return conv((unsigned long)v, false, buf, radix); }
char* _ultoa(unsigned long v, char* buf, int radix) { return conv(v, false, buf, radix); }
char* _strdup(const char* s) { size_t n = strlen(s) + 1; char* r = (char*)malloc(n); memcpy(r, s, n); return r; }
char* _fcvt(double v, int digits, int* dec, int* sign) {
    static char buf[128];
    *sign = v < 0; if (v < 0) v = -v;
    char tmp[128]; snprintf(tmp, sizeof tmp, "%.*f", digits, v);
    char* dot = strchr(tmp, '.');
    if (dot) { *dec = (int)(dot - tmp); memmove(dot, dot + 1, strlen(dot)); } else *dec = (int)strlen(tmp);
    char* p = tmp; while (*p == '0' && p[1]) { p++; (*dec)--; }
    strcpy(buf, p); return buf;
}
void _splitpath(const char* path, char* drive, char* dir, char* fname, char* ext) {
    std::string p = path ? path : "";
    std::string d, di, f, e;
    if (p.size() >= 2 && p[1] == ':') { d = p.substr(0, 2); p = p.substr(2); }
    size_t s = p.find_last_of("/\\");
    if (s != std::string::npos) { di = p.substr(0, s + 1); p = p.substr(s + 1); }
    size_t dot = p.find_last_of('.');
    if (dot != std::string::npos) { e = p.substr(dot); f = p.substr(0, dot); } else f = p;
    if (drive) strcpy(drive, d.c_str());
    if (dir) strcpy(dir, di.c_str());
    if (fname) strcpy(fname, f.c_str());
    if (ext) strcpy(ext, e.c_str());
}
void _makepath(char* path, const char* drive, const char* dir, const char* fname, const char* ext) {
    std::string r;
    if (drive && *drive) { r += drive; if (r.size() == 1) r += ':'; }
    if (dir && *dir) { r += dir; if (r.back() != '\\' && r.back() != '/') r += '\\'; }
    if (fname) r += fname;
    if (ext && *ext) { if (*ext != '.') r += '.'; r += ext; }
    strcpy(path, r.c_str());
}
#endif

// ===================================================================== CFileFind
struct FindImpl { std::vector<vfs::Entry> hits; int cur = -1; std::string dir; };
CFileFind::CFileFind() : m_impl(NULL) {}
CFileFind::~CFileFind() { Close(); }
void CFileFind::Close() { delete (FindImpl*)m_impl; m_impl = NULL; }
static bool wildmatch(const char* p, const char* s) {
    if (!*p) return !*s;
    if (*p == '*') { for (; ; s++) { if (wildmatch(p + 1, s)) return true; if (!*s) return false; } }
    if (!*s) return false;
    if (*p == '?' || tolower((unsigned char)*p) == tolower((unsigned char)*s)) return wildmatch(p + 1, s + 1);
    return false;
}
BOOL CFileFind::FindFile(const char* pattern, DWORD) {
    Close();
    std::string p = pattern ? pattern : "*.*";
    for (auto& c : p) if (c == '\\') c = '/';
    std::string dir, mask = p;
    size_t s = p.find_last_of('/');
    if (s != std::string::npos) { dir = p.substr(0, s); mask = p.substr(s + 1); }
    if (mask == "*.*") mask = "*";
    FindImpl* f = new FindImpl; f->dir = dir;
    std::vector<vfs::Entry> all;
    vfs::list(dir, all);
    for (auto& e : all) if (wildmatch(mask.c_str(), e.name.c_str())) f->hits.push_back(e);
    m_impl = f;
    return !f->hits.empty();
}
BOOL CFileFind::FindNextFile() {
    FindImpl* f = (FindImpl*)m_impl;
    if (!f) return FALSE;
    f->cur++;
    return f->cur + 1 < (int)f->hits.size();
}
static const vfs::Entry* cur_entry(void* impl) {
    FindImpl* f = (FindImpl*)impl;
    if (!f || f->cur < 0 || f->cur >= (int)f->hits.size()) return NULL;
    return &f->hits[f->cur];
}
CString CFileFind::GetFileName() const { const vfs::Entry* e = cur_entry(m_impl); return e ? CString(e->name.c_str()) : CString(); }
CString CFileFind::GetFilePath() const {
    const vfs::Entry* e = cur_entry(m_impl); if (!e) return CString();
    FindImpl* f = (FindImpl*)m_impl;
    std::string r = f->dir.empty() ? e->name : f->dir + "\\" + e->name;
    for (auto& c : r) if (c == '/') c = '\\';
    return CString(r.c_str());
}
CString CFileFind::GetFileTitle() const { CString n = GetFileName(); int k = n.ReverseFind('.'); return k >= 0 ? n.Left(k) : n; }
CString CFileFind::GetRoot() const { FindImpl* f = (FindImpl*)m_impl; return f ? CString(f->dir.c_str()) : CString(); }
BOOL CFileFind::IsDirectory() const { const vfs::Entry* e = cur_entry(m_impl); return e && e->isDir; }
BOOL CFileFind::IsDots() const { return FALSE; }
DWORD CFileFind::GetLength() const { const vfs::Entry* e = cur_entry(m_impl); return e ? (DWORD)e->size : 0; }
BOOL CFileFind::GetLastWriteTime(CTime& t) const { const vfs::Entry* e = cur_entry(m_impl); t = CTime(e ? (time_t)e->mtime : 0); return e != NULL; }

// ===================================================================== sound (PlaySound) is in the engine's sound module
