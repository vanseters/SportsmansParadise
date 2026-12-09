// Flat Win32 API functions used by the game, implemented on top of the
// platform layer (time, input, message queue, sound, files) or as no-ops.
#pragma once
#include "afx_wnd.h"

// time
DWORD GetTickCount();
DWORD timeGetTime();
UINT timeBeginPeriod(UINT);
UINT timeEndPeriod(UINT);
void Sleep(DWORD ms);
BOOL QueryPerformanceCounter(LONGLONG* p);
BOOL QueryPerformanceFrequency(LONGLONG* p);
void GetLocalTime(SYSTEMTIME* st);
void GetSystemTime(SYSTEMTIME* st);

// memory
#define ZeroMemory(p, n) memset((p), 0, (n))
#define FillMemory(p, n, v) memset((p), (v), (n))
#define CopyMemory(d, s, n) memcpy((d), (s), (n))
#define MoveMemory(d, s, n) memmove((d), (s), (n))
HGLOBAL GlobalAlloc(UINT, size_t n);
void* GlobalLock(HGLOBAL h);
BOOL GlobalUnlock(HGLOBAL h);
HGLOBAL GlobalFree(HGLOBAL h);

// strings
#ifndef _WIN32
int _stricmp(const char* a, const char* b);
int _strnicmp(const char* a, const char* b, size_t n);
char* _strupr(char* s);
char* _strlwr(char* s);
char* _itoa(int v, char* buf, int radix);
char* _ltoa(long v, char* buf, int radix);
char* _ultoa(unsigned long v, char* buf, int radix);
char* _strdup(const char* s);
char* _fcvt(double v, int digits, int* dec, int* sign);
#define stricmp _stricmp
#define strnicmp _strnicmp
#define strupr _strupr
#define strlwr _strlwr
#define itoa _itoa
#define ltoa _ltoa
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define strcmpi _stricmp
#endif
#define lstrcpy strcpy
#define lstrcpyn(d, s, n) (strncpy((d), (s), (n) - 1), (d)[(n) - 1] = 0, (d))
#define lstrcat strcat
#define lstrlen(s) ((int)strlen(s))
#define lstrcmp strcmp
#define lstrcmpi _stricmp
#define wsprintf sprintf
#define wvsprintf vsprintf
#ifndef _WIN32
void _splitpath(const char* path, char* drive, char* dir, char* fname, char* ext);
void _makepath(char* path, const char* drive, const char* dir, const char* fname, const char* ext);
#endif
void OutputDebugString(const char* s);

// directories
DWORD GetCurrentDirectory(DWORD n, char* buf);
BOOL SetCurrentDirectory(const char* dir);
DWORD GetModuleFileName(HMODULE, char* buf, DWORD n);
BOOL CreateDirectory(const char* dir, void*);
BOOL DeleteFile(const char* name);
BOOL CopyFile(const char* a, const char* b, BOOL failIfExists);
DWORD GetFileAttributes(const char* name);
extern "C" {
char* _getcwd(char* buf, int n);
int _chdir(const char* d);
int _mkdir(const char* d);
}

// messages / windows
BOOL PeekMessage(LPMSG msg, HWND, UINT, UINT, UINT remove);
BOOL GetMessage(LPMSG msg, HWND, UINT, UINT);
BOOL TranslateMessage(const MSG* msg);
LRESULT DispatchMessage(const MSG* msg);
int TranslateAccelerator(HWND, HACCEL, LPMSG);
void PostQuitMessage(int code);
BOOL PostMessage(HWND h, UINT msg, WPARAM w, LPARAM l);
LRESULT SendMessage(HWND h, UINT msg, WPARAM w, LPARAM l);
BOOL IsWindow(HWND h);
HWND GetActiveWindow();
HWND GetForegroundWindow();
HWND SetFocus(HWND);
HWND GetFocus();
BOOL ShowWindow(HWND, int);
BOOL UpdateWindow(HWND);
BOOL InvalidateRect(HWND, const RECT*, BOOL);
BOOL GetClientRect(HWND, LPRECT r);
BOOL GetWindowRect(HWND, LPRECT r);
BOOL ClientToScreen(HWND, LPPOINT p);
BOOL ScreenToClient(HWND, LPPOINT p);
int MessageBox(HWND, const char* text, const char* caption, UINT type);
int GetSystemMetrics(int i);
BOOL MessageBeep(UINT);

// cursor & keyboard
BOOL GetCursorPos(LPPOINT p);
BOOL SetCursorPos(int x, int y);
int ShowCursor(BOOL show);
BOOL ClipCursor(const RECT* r);
HCURSOR SetCursor(HCURSOR c);
HCURSOR LoadCursor(HINSTANCE, const char*);
SHORT GetAsyncKeyState(int vk);
SHORT GetKeyState(int vk);
BOOL GetKeyboardState(BYTE* keys);
HWND SetCapture(HWND);
BOOL ReleaseCapture();

// sound
BOOL PlaySound(const char* name, HMODULE, DWORD flags);
BOOL sndPlaySound(const char* name, UINT flags);
BOOL MessageBeep(UINT);

// processes / handles
BOOL CreateProcess(const char*, char*, void*, void*, BOOL, DWORD, void*, const char*, STARTUPINFO*, PROCESS_INFORMATION*);
BOOL CloseHandle(HANDLE h);
HINSTANCE ShellExecute(HWND, const char*, const char*, const char*, const char*, int);
DWORD GetLastError();
DWORD FormatMessage(DWORD, const void*, DWORD, DWORD, char*, DWORD, va_list*);
HMODULE LoadLibrary(const char*);
BOOL FreeLibrary(HMODULE);
void* GetProcAddress(HMODULE, const char*);
HRESULT CoInitialize(void*);
void CoUninitialize();

// GDI flat API (works on HDCs created by the engine)
HDC GetDC(HWND h);
int ReleaseDC(HWND h, HDC dc);
HDC CreateDC(const char* driver, const char*, const char*, const void*);
HDC CreateCompatibleDC(HDC dc);
BOOL DeleteDC(HDC dc);
HGDIOBJ SelectObject(HDC dc, HGDIOBJ obj);
BOOL DeleteObject(HGDIOBJ obj);
HGDIOBJ GetStockObject(int i);
HBITMAP CreateCompatibleBitmap(HDC dc, int w, int h);
HBRUSH CreateSolidBrush(COLORREF c);
HPEN CreatePen(int style, int w, COLORREF c);
HFONT CreateFont(int h, int w, int esc, int orient, int weight, DWORD italic, DWORD underline, DWORD strike, DWORD charset,
                 DWORD outprec, DWORD clipprec, DWORD quality, DWORD pitch, const char* face);
HFONT CreateFontIndirect(const LOGFONT* lf);
int GetDeviceCaps(HDC dc, int i);
COLORREF SetTextColor(HDC dc, COLORREF c);
COLORREF SetBkColor(HDC dc, COLORREF c);
int SetBkMode(HDC dc, int m);
UINT SetTextAlign(HDC dc, UINT f);
BOOL TextOut(HDC dc, int x, int y, const char* s, int n);
int DrawText(HDC dc, const char* s, int n, LPRECT r, UINT fmt);
BOOL GetTextExtentPoint32(HDC dc, const char* s, int n, LPSIZE sz);
BOOL GetTextExtentPoint(HDC dc, const char* s, int n, LPSIZE sz);
BOOL GetTextMetrics(HDC dc, TEXTMETRIC* tm);
BOOL MoveToEx(HDC dc, int x, int y, LPPOINT old);
BOOL LineTo(HDC dc, int x, int y);
BOOL Rectangle(HDC dc, int l, int t, int r, int b);
BOOL Ellipse(HDC dc, int l, int t, int r, int b);
int FillRect(HDC dc, const RECT* r, HBRUSH b);
int FrameRect(HDC dc, const RECT* r, HBRUSH b);
BOOL InvertRect(HDC dc, const RECT* r);
COLORREF SetPixel(HDC dc, int x, int y, COLORREF c);
BOOL SetPixelV(HDC dc, int x, int y, COLORREF c);
COLORREF GetPixel(HDC dc, int x, int y);
BOOL BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop);
BOOL StretchBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, int sw, int sh, DWORD rop);
int StretchDIBits(HDC dc, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void* bits, const BITMAPINFO* bi, UINT usage, DWORD rop);
int SetDIBitsToDevice(HDC dc, int x, int y, DWORD w, DWORD h, int sx, int sy, UINT start, UINT lines, const void* bits, const BITMAPINFO* bi, UINT usage);
int GetDIBits(HDC dc, HBITMAP bm, UINT start, UINT lines, void* bits, BITMAPINFO* bi, UINT usage);
HPALETTE CreatePalette(const LOGPALETTE* lp);
HPALETTE SelectPalette(HDC dc, HPALETTE p, BOOL);
UINT RealizePalette(HDC dc);
UINT GetSystemPaletteEntries(HDC dc, UINT start, UINT n, LPPALETTEENTRY e);
UINT GetPaletteEntries(HPALETTE p, UINT start, UINT n, LPPALETTEENTRY e);
UINT SetPaletteEntries(HPALETTE p, UINT start, UINT n, const PALETTEENTRY* e);
COLORREF GetNearestColor(HDC dc, COLORREF c);
UINT GetNearestPaletteIndex(HPALETTE p, COLORREF c);
BOOL Polygon(HDC dc, const POINT* p, int n);
BOOL Polyline(HDC dc, const POINT* p, int n);

// file search
class CFileFind : public CObject {
public:
    CFileFind();
    virtual ~CFileFind();
    BOOL FindFile(const char* pattern = NULL, DWORD = 0);
    BOOL FindNextFile();
    void Close();
    CString GetFileName() const;
    CString GetFilePath() const;
    CString GetFileTitle() const;
    CString GetRoot() const;
    BOOL IsDirectory() const;
    BOOL IsDots() const;
    BOOL IsReadOnly() const { return FALSE; }
    DWORD GetLength() const;
    BOOL GetLastWriteTime(CTime& t) const;
    void* m_impl;
};

// registry (stored in the game's ini file)
LONG RegOpenKeyEx(HKEY, const char*, DWORD, DWORD, HKEY* out);
LONG RegCreateKeyEx(HKEY, const char*, DWORD, char*, DWORD, DWORD, void*, HKEY* out, DWORD*);
LONG RegQueryValueEx(HKEY, const char*, DWORD*, DWORD* type, BYTE* data, DWORD* n);
LONG RegSetValueEx(HKEY, const char*, DWORD, DWORD, const BYTE*, DWORD);
LONG RegCloseKey(HKEY);
inline UINT GetCaretBlinkTime() { return 530; }
