// Minimal, binary-compatible reimplementation of the MFC core classes used by
// the Sportsman's Paradise 2 sources: CString, CObject/CRuntimeClass, the
// exception classes, CFile, CArchive (MFC 6 object stream format) and the
// geometry helpers.
#pragma once
#include "wintypes.h"

class CArchive;
class CDumpContext;
class CObject;
class CString;

// ---------------------------------------------------------------- tracing
void AfxTrace(const char* fmt, ...);
// String table generated from the game's resource script (TH2.rc).
const char* AfxLookupString(UINT nID);
void AfxDebugLog(const char* fmt, ...);
#if defined(SP2_VERBOSE_TRACE)
#define TRACE(...) AfxTrace(__VA_ARGS__)
#else
#define TRACE(...) ((void)0)
#endif
#define TRACE0(s) TRACE(s)
#define TRACE1(s, a) TRACE(s, a)
#define TRACE2(s, a, b) TRACE(s, a, b)
#define TRACE3(s, a, b, c) TRACE(s, a, b, c)
#define ASSERT(e) ((void)0)
#define VERIFY(e) ((void)(e))
#define ASSERT_VALID(p) ((void)0)
#define ASSERT_KINDOF(c, p) ((void)0)
#define DEBUG_ONLY(e)
#define DEBUG_NEW new
#define UNUSED(x) (void)(x)
#define UNUSED_ALWAYS(x) (void)(x)

// ---------------------------------------------------------------- CString
// Layout matches MFC: one pointer to the character data.
class CString {
public:
    CString();
    CString(const CString& s);
    CString(const char* s);
    CString(const unsigned char* s);
    CString(const char* s, int n);
    CString(char ch, int repeat = 1);
    ~CString();

    int GetLength() const;
    BOOL IsEmpty() const { return GetLength() == 0; }
    void Empty();
    char GetAt(int i) const { return m_pchData[i]; }
    char operator[](int i) const { return m_pchData[i]; }
    void SetAt(int i, char c) { m_pchData[i] = c; }
    operator const char*() const { return m_pchData; }

    const CString& operator=(const CString& s);
    const CString& operator=(const char* s);
    const CString& operator=(const unsigned char* s) { return *this = (const char*)s; }
    const CString& operator=(char c);
    const CString& operator+=(const CString& s);
    const CString& operator+=(const char* s);
    const CString& operator+=(char c);
    friend CString operator+(const CString& a, const CString& b);
    friend CString operator+(const CString& a, const char* b);
    friend CString operator+(const char* a, const CString& b);
    friend CString operator+(const CString& a, char b);
    friend CString operator+(char a, const CString& b);

    int Compare(const char* s) const { return strcmp(m_pchData, s); }
    int CompareNoCase(const char* s) const;
    int Collate(const char* s) const { return strcmp(m_pchData, s); }
    int CollateNoCase(const char* s) const { return CompareNoCase(s); }

    CString Mid(int first, int count) const;
    CString Mid(int first) const;
    CString Left(int count) const;
    CString Right(int count) const;
    CString SpanIncluding(const char* set) const;
    CString SpanExcluding(const char* set) const;
    void MakeUpper();
    void MakeLower();
    void MakeReverse();
    int Replace(char a, char b);
    int Replace(const char* a, const char* b);
    int Remove(char c);
    int Insert(int index, char c);
    int Insert(int index, const char* s);
    int Delete(int index, int count = 1);
    void TrimRight();
    void TrimLeft();
    void TrimRight(char c);
    void TrimLeft(char c);
    void TrimRight(const char* set);
    void TrimLeft(const char* set);
    int Find(char c) const;
    int Find(char c, int start) const;
    int Find(const char* s) const;
    int Find(const char* s, int start) const;
    int ReverseFind(char c) const;
    int FindOneOf(const char* set) const;
    void Format(const char* fmt, ...);
    void Format(UINT nFormatID, ...);
    void FormatV(const char* fmt, va_list args);
    char* GetBuffer(int minLen);
    char* GetBufferSetLength(int len);
    void ReleaseBuffer(int newLen = -1);
    void FreeExtra() {}
    char* LockBuffer() { return m_pchData; }
    void UnlockBuffer() {}
    BOOL LoadString(UINT nID);
    void AnsiToOem() {}
    void OemToAnsi() {}

protected:
    char* m_pchData;
    void Assign(const char* s, int n);
    void Alloc(int n);
};
bool operator==(const CString& a, const CString& b);
bool operator==(const CString& a, const char* b);
bool operator==(const char* a, const CString& b);
bool operator!=(const CString& a, const CString& b);
bool operator!=(const CString& a, const char* b);
bool operator!=(const char* a, const CString& b);
bool operator<(const CString& a, const CString& b);
bool operator<(const CString& a, const char* b);
bool operator>(const CString& a, const CString& b);
bool operator<=(const CString& a, const CString& b);
bool operator>=(const CString& a, const CString& b);

// ---------------------------------------------------------------- geometry
class CSize : public SIZE {
public:
    CSize() { cx = cy = 0; }
    CSize(int x, int y) { cx = x; cy = y; }
    CSize(SIZE s) { cx = s.cx; cy = s.cy; }
    CSize(POINT p) { cx = p.x; cy = p.y; }
    CSize(DWORD dw) { cx = (short)LOWORD(dw); cy = (short)HIWORD(dw); }
    BOOL operator==(SIZE s) const { return cx == s.cx && cy == s.cy; }
    BOOL operator!=(SIZE s) const { return !(*this == s); }
    void operator+=(SIZE s) { cx += s.cx; cy += s.cy; }
    void operator-=(SIZE s) { cx -= s.cx; cy -= s.cy; }
    CSize operator+(SIZE s) const { return CSize(cx + s.cx, cy + s.cy); }
    CSize operator-(SIZE s) const { return CSize(cx - s.cx, cy - s.cy); }
    CSize operator-() const { return CSize(-cx, -cy); }
};
class CPoint : public POINT {
public:
    CPoint() { x = y = 0; }
    CPoint(int ix, int iy) { x = ix; y = iy; }
    CPoint(POINT p) { x = p.x; y = p.y; }
    CPoint(SIZE s) { x = s.cx; y = s.cy; }
    CPoint(DWORD dw) { x = (short)LOWORD(dw); y = (short)HIWORD(dw); }
    void Offset(int dx, int dy) { x += dx; y += dy; }
    void Offset(POINT p) { x += p.x; y += p.y; }
    void Offset(SIZE s) { x += s.cx; y += s.cy; }
    BOOL operator==(POINT p) const { return x == p.x && y == p.y; }
    BOOL operator!=(POINT p) const { return !(*this == p); }
    void operator+=(SIZE s) { x += s.cx; y += s.cy; }
    void operator-=(SIZE s) { x -= s.cx; y -= s.cy; }
    void operator+=(POINT p) { x += p.x; y += p.y; }
    void operator-=(POINT p) { x -= p.x; y -= p.y; }
    CPoint operator+(SIZE s) const { return CPoint(x + s.cx, y + s.cy); }
    CPoint operator-(SIZE s) const { return CPoint(x - s.cx, y - s.cy); }
    CPoint operator+(POINT p) const { return CPoint(x + p.x, y + p.y); }
    CSize operator-(POINT p) const { return CSize(x - p.x, y - p.y); }
    CPoint operator-() const { return CPoint(-x, -y); }
};
class CRect : public RECT {
public:
    CRect() { left = top = right = bottom = 0; }
    CRect(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
    CRect(const RECT& r) { left = r.left; top = r.top; right = r.right; bottom = r.bottom; }
    CRect(LPCRECT r) { left = r->left; top = r->top; right = r->right; bottom = r->bottom; }
    CRect(POINT p, SIZE s) { left = p.x; top = p.y; right = p.x + s.cx; bottom = p.y + s.cy; }
    CRect(POINT a, POINT b) { left = a.x; top = a.y; right = b.x; bottom = b.y; }
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
    CSize Size() const { return CSize(Width(), Height()); }
    CPoint& TopLeft() { return *((CPoint*)this); }
    CPoint& BottomRight() { return *((CPoint*)this + 1); }
    const CPoint& TopLeft() const { return *((const CPoint*)this); }
    const CPoint& BottomRight() const { return *((const CPoint*)this + 1); }
    CPoint CenterPoint() const { return CPoint((left + right) / 2, (top + bottom) / 2); }
    operator LPRECT() { return this; }
    operator LPCRECT() const { return this; }
    BOOL IsRectEmpty() const { return left >= right || top >= bottom; }
    BOOL IsRectNull() const { return left == 0 && right == 0 && top == 0 && bottom == 0; }
    BOOL PtInRect(POINT p) const { return p.x >= left && p.x < right && p.y >= top && p.y < bottom; }
    void SetRect(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
    void SetRect(POINT a, POINT b) { left = a.x; top = a.y; right = b.x; bottom = b.y; }
    void SetRectEmpty() { left = top = right = bottom = 0; }
    void CopyRect(LPCRECT r) { *(RECT*)this = *r; }
    BOOL EqualRect(LPCRECT r) const { return left == r->left && top == r->top && right == r->right && bottom == r->bottom; }
    void InflateRect(int x, int y) { left -= x; top -= y; right += x; bottom += y; }
    void InflateRect(SIZE s) { InflateRect(s.cx, s.cy); }
    void InflateRect(int l, int t, int r, int b) { left -= l; top -= t; right += r; bottom += b; }
    void DeflateRect(int x, int y) { InflateRect(-x, -y); }
    void DeflateRect(SIZE s) { InflateRect(-s.cx, -s.cy); }
    void DeflateRect(int l, int t, int r, int b) { left += l; top += t; right -= r; bottom -= b; }
    void OffsetRect(int x, int y) { left += x; right += x; top += y; bottom += y; }
    void OffsetRect(POINT p) { OffsetRect(p.x, p.y); }
    void OffsetRect(SIZE s) { OffsetRect(s.cx, s.cy); }
    void NormalizeRect();
    BOOL IntersectRect(LPCRECT a, LPCRECT b);
    BOOL UnionRect(LPCRECT a, LPCRECT b);
    BOOL SubtractRect(LPCRECT a, LPCRECT b);
    void operator=(const RECT& r) { left = r.left; top = r.top; right = r.right; bottom = r.bottom; }
    BOOL operator==(const RECT& r) const { return EqualRect(&r); }
    BOOL operator!=(const RECT& r) const { return !EqualRect(&r); }
    void operator+=(POINT p) { OffsetRect(p.x, p.y); }
    void operator+=(SIZE s) { OffsetRect(s.cx, s.cy); }
    void operator-=(POINT p) { OffsetRect(-p.x, -p.y); }
    void operator-=(SIZE s) { OffsetRect(-s.cx, -s.cy); }
    void operator&=(const RECT& r) { IntersectRect(this, &r); }
    void operator|=(const RECT& r) { UnionRect(this, &r); }
    CRect operator+(POINT p) const { CRect c(*this); c.OffsetRect(p.x, p.y); return c; }
    CRect operator-(POINT p) const { CRect c(*this); c.OffsetRect(-p.x, -p.y); return c; }
    CRect operator+(SIZE s) const { CRect c(*this); c.OffsetRect(s.cx, s.cy); return c; }
    CRect operator-(SIZE s) const { CRect c(*this); c.OffsetRect(-s.cx, -s.cy); return c; }
    CRect operator&(const RECT& r) const { CRect c; c.IntersectRect(this, &r); return c; }
    CRect operator|(const RECT& r) const { CRect c; c.UnionRect(this, &r); return c; }
};
BOOL SetRect(LPRECT r, int l, int t, int rr, int b);
BOOL SetRectEmpty(LPRECT r);
BOOL CopyRect(LPRECT d, const RECT* s);
BOOL OffsetRect(LPRECT r, int x, int y);
BOOL InflateRect(LPRECT r, int x, int y);
BOOL IntersectRect(LPRECT d, const RECT* a, const RECT* b);
BOOL UnionRect(LPRECT d, const RECT* a, const RECT* b);
BOOL PtInRect(const RECT* r, POINT p);
BOOL IsRectEmpty(const RECT* r);
BOOL EqualRect(const RECT* a, const RECT* b);

// ---------------------------------------------------------------- runtime classes
struct CRuntimeClass {
    const char* m_lpszClassName;
    int m_nObjectSize;
    UINT m_wSchema;
    CObject* (*m_pfnCreateObject)();
    CRuntimeClass* (*m_pfnGetBaseClass)();
    CRuntimeClass* m_pNextClass;
    CObject* CreateObject();
    BOOL IsDerivedFrom(const CRuntimeClass* pBase) const;
    static CRuntimeClass* FromName(const char* name);
    static CRuntimeClass* s_pFirstClass;
};
struct AFX_CLASSINIT {
    AFX_CLASSINIT(CRuntimeClass* pNewClass);
};
#define RUNTIME_CLASS(class_name) ((CRuntimeClass*)(&class_name::class##class_name))
#define DECLARE_DYNAMIC(class_name) \
public: \
    static CRuntimeClass class##class_name; \
    static CRuntimeClass* _GetBaseClass##class_name(); \
    virtual CRuntimeClass* GetRuntimeClass() const;
#define DECLARE_DYNCREATE(class_name) \
    DECLARE_DYNAMIC(class_name) \
    static CObject* CreateObject();
#define DECLARE_SERIAL(class_name) \
    DECLARE_DYNCREATE(class_name) \
    friend CArchive& operator>>(CArchive& ar, class_name*& pOb);
#define IMPLEMENT_RUNTIMECLASS(class_name, base_class_name, wSchema, pfnNew) \
    CRuntimeClass* class_name::_GetBaseClass##class_name() { return RUNTIME_CLASS(base_class_name); } \
    CRuntimeClass class_name::class##class_name = { \
        #class_name, (int)sizeof(class class_name), wSchema, pfnNew, \
        &class_name::_GetBaseClass##class_name, NULL }; \
    static AFX_CLASSINIT _init_##class_name(RUNTIME_CLASS(class_name)); \
    CRuntimeClass* class_name::GetRuntimeClass() const { return RUNTIME_CLASS(class_name); }
#define IMPLEMENT_DYNAMIC(class_name, base_class_name) \
    IMPLEMENT_RUNTIMECLASS(class_name, base_class_name, 0xFFFF, NULL)
#define IMPLEMENT_DYNCREATE(class_name, base_class_name) \
    CObject* class_name::CreateObject() { return new class_name; } \
    IMPLEMENT_RUNTIMECLASS(class_name, base_class_name, 0xFFFF, class_name::CreateObject)
#define IMPLEMENT_SERIAL(class_name, base_class_name, wSchema) \
    CObject* class_name::CreateObject() { return new class_name; } \
    IMPLEMENT_RUNTIMECLASS(class_name, base_class_name, wSchema, class_name::CreateObject) \
    CArchive& operator>>(CArchive& ar, class_name*& pOb) \
    { pOb = (class_name*)ar.ReadObject(RUNTIME_CLASS(class_name)); return ar; }
#define VERSIONABLE_SCHEMA (0x80000000)

class CObject {
public:
    virtual CRuntimeClass* GetRuntimeClass() const;
    virtual ~CObject() {}
    virtual void Serialize(CArchive& ar);
    virtual void AssertValid() const {}
    virtual void Dump(CDumpContext&) const {}
    BOOL IsKindOf(const CRuntimeClass* pClass) const;
    BOOL IsSerializable() const;
    static CRuntimeClass classCObject;
    static CRuntimeClass* _GetBaseClassCObject() { return NULL; }
    void* operator new(size_t n) { return ::operator new(n); }
    void* operator new(size_t, void* p) { return p; }
    void* operator new(size_t n, const char*, int) { return ::operator new(n); }
    void operator delete(void* p) { ::operator delete(p); }
    void operator delete(void*, void*) {}
    void operator delete(void* p, const char*, int) { ::operator delete(p); }
protected:
    CObject() {}
private:
    CObject(const CObject&);
    void operator=(const CObject&);
};
#define DYNAMIC_DOWNCAST(cls, p) ((p) && (p)->IsKindOf(RUNTIME_CLASS(cls)) ? (cls*)(p) : (cls*)NULL)
#define STATIC_DOWNCAST(cls, p) ((cls*)(p))

class CNoTrackObject { public: virtual ~CNoTrackObject() {} };
class CCmdTarget : public CObject { DECLARE_DYNAMIC(CCmdTarget) public: CCmdTarget() {} };

// ---------------------------------------------------------------- exceptions
class CException : public CObject {
    DECLARE_DYNAMIC(CException)
public:
    CException() {}
    virtual ~CException() {}
    void Delete() { delete this; }
    virtual BOOL GetErrorMessage(char* buf, UINT max, UINT* = NULL) { if (max) buf[0] = 0; return FALSE; }
    virtual int ReportError(UINT = MB_OK, UINT = 0) { return 0; }
};
class CMemoryException : public CException { DECLARE_DYNAMIC(CMemoryException) };
class CNotSupportedException : public CException { DECLARE_DYNAMIC(CNotSupportedException) };
class CResourceException : public CException { DECLARE_DYNAMIC(CResourceException) };
class CUserException : public CException { DECLARE_DYNAMIC(CUserException) };
class CFileException : public CException {
    DECLARE_DYNAMIC(CFileException)
public:
    enum { none, generic, fileNotFound, badPath, tooManyOpenFiles, accessDenied, invalidFile,
           removeCurrentDir, directoryFull, badSeek, hardIO, sharingViolation, lockViolation,
           diskFull, endOfFile };
    CFileException(int cause = none, LONG osErr = -1) : m_cause(cause), m_lOsError(osErr) {}
    int m_cause;
    LONG m_lOsError;
    CString m_strFileName;
};
class CArchiveException : public CException {
    DECLARE_DYNAMIC(CArchiveException)
public:
    enum { none, generic, readOnly, endOfFile, writeOnly, badIndex, badClass, badSchema };
    CArchiveException(int cause = none) : m_cause(cause) {}
    int m_cause;
    CString m_strFileName;
};
void AfxThrowMemoryException();
void AfxThrowNotSupportedException();
void AfxThrowFileException(int cause, LONG osErr = -1, const char* name = NULL);
void AfxThrowArchiveException(int cause, const char* name = NULL);
void AfxThrowResourceException();
void AfxThrowUserException();
#define TRY try
#define CATCH(cls, e) catch (cls* e) { (void)e;
#define AND_CATCH(cls, e) } catch (cls* e) { (void)e;
#define END_CATCH }
#define CATCH_ALL(e) catch (CException* e) { (void)e;
#define AND_CATCH_ALL(e) } catch (CException* e) { (void)e;
#define END_CATCH_ALL }
#define THROW(e) throw e
#define THROW_LAST() throw

// ---------------------------------------------------------------- CFile
struct CFileStatus {
    time_t m_ctime, m_mtime, m_atime;
    LONG m_size;
    BYTE m_attribute;
    char m_szFullName[_MAX_PATH];
};
class CFile : public CObject {
    DECLARE_DYNAMIC(CFile)
public:
    enum OpenFlags {
        modeRead = 0x0000, modeWrite = 0x0001, modeReadWrite = 0x0002,
        shareCompat = 0x0000, shareExclusive = 0x0010, shareDenyWrite = 0x0020,
        shareDenyRead = 0x0030, shareDenyNone = 0x0040, modeNoInherit = 0x0080,
        modeCreate = 0x1000, modeNoTruncate = 0x2000, typeText = 0x4000, typeBinary = (int)0x8000
    };
    enum SeekPosition { begin = 0x0, current = 0x1, end = 0x2 };
    enum { hFileNull = -1 };
    CFile();
    CFile(const char* name, UINT flags);
    virtual ~CFile();
    virtual BOOL Open(const char* name, UINT flags, CFileException* pError = NULL);
    virtual UINT Read(void* buf, UINT count);
    virtual void Write(const void* buf, UINT count);
    virtual LONG Seek(LONG off, UINT from);
    virtual void SeekToBegin() { Seek(0, begin); }
    virtual DWORD SeekToEnd() { return Seek(0, end); }
    virtual DWORD GetLength() const;
    virtual void SetLength(DWORD) {}
    virtual DWORD GetPosition() const;
    virtual void Flush() {}
    virtual void Close();
    virtual void Abort() { Close(); }
    BOOL GetStatus(CFileStatus& st) const;
    static BOOL GetStatus(const char* name, CFileStatus& st);
    CString GetFileName() const;
    CString GetFilePath() const { return m_strFileName; }
    CString GetFileTitle() const;
    static void Rename(const char* a, const char* b);
    static void Remove(const char* name);
    int m_hFile;
    // implementation
    struct Impl;
    Impl* m_pImpl;
    CString m_strFileName;
};
class CStdioFile : public CFile {
public:
    CStdioFile() {}
    CStdioFile(const char* n, UINT f) : CFile(n, f) {}
    BOOL ReadString(CString& s);
    void WriteString(const char* s) { Write(s, (UINT)strlen(s)); }
};
class CMemFile : public CFile {
public:
    CMemFile(UINT grow = 1024);
    CMemFile(BYTE* buf, UINT size, UINT grow = 0);
    void Attach(BYTE* buf, UINT size, UINT grow = 0);
    BYTE* Detach();
};

// ---------------------------------------------------------------- CArchive
class CArchive {
public:
    enum Mode { store = 0, load = 1, bNoFlushOnDelete = 2, bNoByteSwap = 4 };
    CArchive(CFile* pFile, UINT mode, int bufSize = 4096, void* buf = NULL);
    ~CArchive();
    BOOL IsLoading() const { return (m_nMode & load) != 0; }
    BOOL IsStoring() const { return (m_nMode & load) == 0; }
    BOOL IsByteSwapping() const { return FALSE; }
    BOOL IsBufferEmpty() const;
    CFile* GetFile() const { return m_pFile; }
    UINT GetObjectSchema();
    void SetObjectSchema(UINT n) { m_nObjectSchema = n; }
    UINT Read(void* buf, UINT n);
    void Write(const void* buf, UINT n);
    void Flush() {}
    void Close();
    void Abort() { Close(); }
    BOOL ReadString(CString& s);
    char* ReadString(char* s, UINT max);
    void WriteString(const char* s);
    CObject* ReadObject(const CRuntimeClass* pClass);
    void WriteObject(const CObject* pOb);
    void MapObject(const CObject* pOb);
    DWORD ReadCount();
    void WriteCount(DWORD n);
    CRuntimeClass* ReadClass(const CRuntimeClass* pClassRefRequested = NULL, UINT* pSchema = NULL, DWORD* pObTag = NULL);
    void WriteClass(const CRuntimeClass* pClassRef);
    void SerializeClass(const CRuntimeClass* pClassRef);

    CArchive& operator<<(BYTE v) { Write(&v, 1); return *this; }
    CArchive& operator<<(WORD v) { Write(&v, 2); return *this; }
    CArchive& operator<<(short v) { Write(&v, 2); return *this; }
    CArchive& operator<<(char v) { Write(&v, 1); return *this; }
    CArchive& operator<<(signed char v) { Write(&v, 1); return *this; }
    CArchive& operator<<(int v) { int32_t x = v; Write(&x, 4); return *this; }
    CArchive& operator<<(unsigned int v) { uint32_t x = v; Write(&x, 4); return *this; }
    CArchive& operator<<(long v) { int32_t x = (int32_t)v; Write(&x, 4); return *this; }
    CArchive& operator<<(unsigned long v) { uint32_t x = (uint32_t)v; Write(&x, 4); return *this; }
    CArchive& operator<<(float v) { Write(&v, 4); return *this; }
    CArchive& operator<<(double v) { Write(&v, 8); return *this; }
    CArchive& operator<<(bool v) { int32_t x = v; Write(&x, 4); return *this; }
    CArchive& operator<<(const CObject* p) { WriteObject(p); return *this; }

    CArchive& operator>>(BYTE& v) { Read(&v, 1); return *this; }
    CArchive& operator>>(WORD& v) { Read(&v, 2); return *this; }
    CArchive& operator>>(short& v) { Read(&v, 2); return *this; }
    CArchive& operator>>(char& v) { Read(&v, 1); return *this; }
    CArchive& operator>>(signed char& v) { Read(&v, 1); return *this; }
    CArchive& operator>>(int& v) { int32_t x = 0; Read(&x, 4); v = x; return *this; }
    CArchive& operator>>(unsigned int& v) { uint32_t x = 0; Read(&x, 4); v = x; return *this; }
    CArchive& operator>>(long& v) { int32_t x = 0; Read(&x, 4); v = x; return *this; }
    CArchive& operator>>(unsigned long& v) { uint32_t x = 0; Read(&x, 4); v = x; return *this; }
    CArchive& operator>>(float& v) { Read(&v, 4); return *this; }
    CArchive& operator>>(double& v) { Read(&v, 8); return *this; }
    CArchive& operator>>(bool& v) { int32_t x = 0; Read(&x, 4); v = x != 0; return *this; }
    CArchive& operator>>(CObject*& p) { p = ReadObject(NULL); return *this; }
    CArchive& operator>>(const CObject*& p) { p = ReadObject(NULL); return *this; }

    CFile* m_pFile;
    UINT m_nMode;
    UINT m_nObjectSchema;
    CString m_strFileName;
    void* m_pDocument;
    BOOL m_bForceFlat;
    struct Impl;
    Impl* m_pImpl;
};
CArchive& operator<<(CArchive& ar, const CString& s);
CArchive& operator>>(CArchive& ar, CString& s);
CArchive& operator<<(CArchive& ar, SIZE s);
CArchive& operator<<(CArchive& ar, POINT p);
CArchive& operator<<(CArchive& ar, const RECT& r);
CArchive& operator>>(CArchive& ar, SIZE& s);
CArchive& operator>>(CArchive& ar, POINT& p);
CArchive& operator>>(CArchive& ar, RECT& r);
CArchive& operator<<(CArchive& ar, const GUID& g);
CArchive& operator>>(CArchive& ar, GUID& g);

class CDumpContext {
public:
    CDumpContext& operator<<(const char*) { return *this; }
    CDumpContext& operator<<(int) { return *this; }
    CDumpContext& operator<<(const void*) { return *this; }
    int GetDepth() const { return 0; }
};
extern CDumpContext afxDump;

// ---------------------------------------------------------------- CTime
class CTimeSpan {
public:
    CTimeSpan(time_t t = 0) : m_t(t) {}
    CTimeSpan(LONG d, int h, int m, int s) : m_t(((time_t)d * 24 * 3600) + h * 3600 + m * 60 + s) {}
    LONG GetDays() const { return (LONG)(m_t / 86400); }
    LONG GetTotalHours() const { return (LONG)(m_t / 3600); }
    int GetHours() const { return (int)(m_t / 3600 % 24); }
    LONG GetTotalMinutes() const { return (LONG)(m_t / 60); }
    int GetMinutes() const { return (int)(m_t / 60 % 60); }
    LONG GetTotalSeconds() const { return (LONG)m_t; }
    int GetSeconds() const { return (int)(m_t % 60); }
    time_t m_t;
};
class CTime {
public:
    CTime() : m_t(0) {}
    CTime(time_t t) : m_t(t) {}
    CTime(int y, int mo, int d, int h, int mi, int s, int dst = -1);
    static CTime GetCurrentTime() { return CTime(time(NULL)); }
    time_t GetTime() const { return m_t; }
    int GetYear() const { return tmv().tm_year + 1900; }
    int GetMonth() const { return tmv().tm_mon + 1; }
    int GetDay() const { return tmv().tm_mday; }
    int GetHour() const { return tmv().tm_hour; }
    int GetMinute() const { return tmv().tm_min; }
    int GetSecond() const { return tmv().tm_sec; }
    int GetDayOfWeek() const { return tmv().tm_wday + 1; }
    CString Format(const char* fmt) const;
    CTimeSpan operator-(CTime o) const { return CTimeSpan(m_t - o.m_t); }
    CTime operator+(CTimeSpan s) const { return CTime(m_t + s.m_t); }
    BOOL operator==(CTime o) const { return m_t == o.m_t; }
    BOOL operator!=(CTime o) const { return m_t != o.m_t; }
    BOOL operator<(CTime o) const { return m_t < o.m_t; }
    BOOL operator>(CTime o) const { return m_t > o.m_t; }
    time_t m_t;
private:
    struct tm tmv() const;
};
CArchive& operator<<(CArchive& ar, CTime t);
CArchive& operator>>(CArchive& ar, CTime& t);
CArchive& operator<<(CArchive& ar, CTimeSpan t);
CArchive& operator>>(CArchive& ar, CTimeSpan& t);
