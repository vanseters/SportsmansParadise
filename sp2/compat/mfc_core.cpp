// MFC core reimplementation: CString, runtime classes, exceptions, CFile,
// CArchive (MFC 6 binary object stream format), collections and CTime.
#include <vector>
#include <map>
#include <string>
#include "afxwin.h"
#include "vfs.h"

// ===================================================================== trace
void AfxTrace(const char* fmt, ...) {
    va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a);
}
static FILE* g_log = NULL;
void AfxDebugLog(const char* fmt, ...) {
    if (!g_log) {
        std::string p = vfs::user_dir() + "sp2-port.log";
        g_log = fopen(p.c_str(), "w");
        if (!g_log) return;
    }
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fflush(g_log);
}

// ===================================================================== CString
struct CStringData { int nLen; int nAlloc; };
static char g_emptyBuf[sizeof(CStringData) + 1] = {0};
static char* EmptyData() { return g_emptyBuf + sizeof(CStringData); }
static inline CStringData* Hdr(char* p) { return (CStringData*)(p - sizeof(CStringData)); }

void CString::Alloc(int n) {
    if (n <= 0) { m_pchData = EmptyData(); return; }
    char* raw = (char*)malloc(sizeof(CStringData) + n + 1);
    CStringData* h = (CStringData*)raw;
    h->nLen = n; h->nAlloc = n;
    m_pchData = raw + sizeof(CStringData);
    m_pchData[n] = 0;
}
static void FreeData(char* p) { if (p != EmptyData()) free(p - sizeof(CStringData)); }
void CString::Assign(const char* s, int n) {
    char* old = m_pchData;
    Alloc(n);
    if (n > 0) memmove(m_pchData, s, n);
    if (old) FreeData(old);
}
CString::CString() { m_pchData = EmptyData(); }
CString::CString(const CString& s) { m_pchData = NULL; Assign(s.m_pchData, s.GetLength()); }
CString::CString(const char* s) {
    m_pchData = NULL;
    // MAKEINTRESOURCE-style ids load from the string table
    if (s && (uintptr_t)s < 0x10000) { Assign("", 0); LoadString((UINT)(uintptr_t)s); return; }
    Assign(s ? s : "", s ? (int)strlen(s) : 0);
}
CString::CString(const unsigned char* s) { m_pchData = NULL; Assign((const char*)s, s ? (int)strlen((const char*)s) : 0); }
CString::CString(const char* s, int n) { m_pchData = NULL; Assign(s, n); }
CString::CString(char ch, int repeat) {
    m_pchData = NULL; Alloc(repeat > 0 ? repeat : 0);
    for (int i = 0; i < repeat; i++) m_pchData[i] = ch;
}
CString::~CString() { FreeData(m_pchData); }
int CString::GetLength() const { return m_pchData == EmptyData() ? 0 : Hdr(m_pchData)->nLen; }
void CString::Empty() { FreeData(m_pchData); m_pchData = EmptyData(); }
const CString& CString::operator=(const CString& s) { if (this != &s) Assign(s.m_pchData, s.GetLength()); return *this; }
const CString& CString::operator=(const char* s) {
    if (s && (uintptr_t)s < 0x10000) { Empty(); LoadString((UINT)(uintptr_t)s); return *this; }
    if (s && s >= m_pchData && s <= m_pchData + GetLength()) { CString t(s); return *this = t; }
    Assign(s ? s : "", s ? (int)strlen(s) : 0); return *this;
}
const CString& CString::operator=(char c) { char b[2] = {c, 0}; Assign(b, 1); return *this; }
const CString& CString::operator+=(const CString& s) { return *this += s.m_pchData; }
const CString& CString::operator+=(const char* s) {
    if (!s) return *this;
    int a = GetLength(), b = (int)strlen(s);
    if (b == 0) return *this;
    std::string tmp(m_pchData, a); tmp.append(s, b);
    Assign(tmp.data(), (int)tmp.size());
    return *this;
}
const CString& CString::operator+=(char c) { char b[2] = {c, 0}; return *this += b; }
CString operator+(const CString& a, const CString& b) { CString r(a); r += b; return r; }
CString operator+(const CString& a, const char* b) { CString r(a); r += b; return r; }
CString operator+(const char* a, const CString& b) { CString r(a); r += b; return r; }
CString operator+(const CString& a, char b) { CString r(a); r += b; return r; }
CString operator+(char a, const CString& b) { CString r(a, 1); r += b; return r; }
int CString::CompareNoCase(const char* s) const { return _stricmp(m_pchData, s ? s : ""); }
CString CString::Mid(int first, int count) const {
    int n = GetLength();
    if (first < 0) first = 0;
    if (count < 0) count = 0;
    if (first > n) first = n;
    if (first + count > n) count = n - first;
    return CString(m_pchData + first, count);
}
CString CString::Mid(int first) const { return Mid(first, GetLength() - first); }
CString CString::Left(int count) const { return Mid(0, count); }
CString CString::Right(int count) const { int n = GetLength(); if (count > n) count = n; if (count < 0) count = 0; return Mid(n - count, count); }
CString CString::SpanIncluding(const char* set) const { return Left((int)strspn(m_pchData, set)); }
CString CString::SpanExcluding(const char* set) const { return Left((int)strcspn(m_pchData, set)); }
void CString::MakeUpper() { for (int i = 0; i < GetLength(); i++) m_pchData[i] = (char)toupper((unsigned char)m_pchData[i]); }
void CString::MakeLower() { for (int i = 0; i < GetLength(); i++) m_pchData[i] = (char)tolower((unsigned char)m_pchData[i]); }
void CString::MakeReverse() { int n = GetLength(); for (int i = 0; i < n / 2; i++) { char t = m_pchData[i]; m_pchData[i] = m_pchData[n - 1 - i]; m_pchData[n - 1 - i] = t; } }
int CString::Replace(char a, char b) { int c = 0; for (int i = 0; i < GetLength(); i++) if (m_pchData[i] == a) { m_pchData[i] = b; c++; } return c; }
int CString::Replace(const char* a, const char* b) {
    if (!a || !*a) return 0;
    std::string s(m_pchData, GetLength()), r; size_t la = strlen(a); int c = 0; size_t i = 0;
    while (true) { size_t k = s.find(a, i); if (k == std::string::npos) { r += s.substr(i); break; } r += s.substr(i, k - i); r += b ? b : ""; i = k + la; c++; }
    Assign(r.data(), (int)r.size()); return c;
}
int CString::Remove(char c) { std::string r; for (int i = 0; i < GetLength(); i++) if (m_pchData[i] != c) r += m_pchData[i]; int n = GetLength() - (int)r.size(); Assign(r.data(), (int)r.size()); return n; }
int CString::Insert(int index, char c) { char b[2] = {c, 0}; return Insert(index, b); }
int CString::Insert(int index, const char* s) {
    std::string t(m_pchData, GetLength()); if (index < 0) index = 0; if (index > (int)t.size()) index = (int)t.size();
    t.insert(index, s ? s : ""); Assign(t.data(), (int)t.size()); return GetLength();
}
int CString::Delete(int index, int count) {
    std::string t(m_pchData, GetLength()); if (index < 0) index = 0;
    if (index < (int)t.size() && count > 0) t.erase(index, count);
    Assign(t.data(), (int)t.size()); return GetLength();
}
void CString::TrimRight() { int n = GetLength(); while (n > 0 && isspace((unsigned char)m_pchData[n - 1])) n--; *this = Left(n); }
void CString::TrimLeft() { int i = 0; while (i < GetLength() && isspace((unsigned char)m_pchData[i])) i++; *this = Mid(i); }
void CString::TrimRight(char c) { int n = GetLength(); while (n > 0 && m_pchData[n - 1] == c) n--; *this = Left(n); }
void CString::TrimLeft(char c) { int i = 0; while (i < GetLength() && m_pchData[i] == c) i++; *this = Mid(i); }
void CString::TrimRight(const char* set) { int n = GetLength(); while (n > 0 && strchr(set, m_pchData[n - 1])) n--; *this = Left(n); }
void CString::TrimLeft(const char* set) { int i = 0; while (i < GetLength() && strchr(set, m_pchData[i])) i++; *this = Mid(i); }
int CString::Find(char c) const { const char* p = strchr(m_pchData, c); return p ? (int)(p - m_pchData) : -1; }
int CString::Find(char c, int start) const { if (start < 0 || start >= GetLength()) return -1; const char* p = strchr(m_pchData + start, c); return p ? (int)(p - m_pchData) : -1; }
int CString::Find(const char* s) const { const char* p = strstr(m_pchData, s); return p ? (int)(p - m_pchData) : -1; }
int CString::Find(const char* s, int start) const { if (start < 0 || start > GetLength()) return -1; const char* p = strstr(m_pchData + start, s); return p ? (int)(p - m_pchData) : -1; }
int CString::ReverseFind(char c) const { const char* p = strrchr(m_pchData, c); return p ? (int)(p - m_pchData) : -1; }
int CString::FindOneOf(const char* set) const { size_t k = strcspn(m_pchData, set); return k < (size_t)GetLength() ? (int)k : -1; }
void CString::FormatV(const char* fmt, va_list args) {
    va_list a2; va_copy(a2, args);
    int n = vsnprintf(NULL, 0, fmt, a2); va_end(a2);
    if (n < 0) { Empty(); return; }
    std::vector<char> buf(n + 1);
    vsnprintf(buf.data(), n + 1, fmt, args);
    Assign(buf.data(), n);
}
void CString::Format(const char* fmt, ...) { va_list a; va_start(a, fmt); CString f(fmt); FormatV(f, a); va_end(a); }
void CString::Format(UINT id, ...) {
    CString f; f.LoadString(id);
    va_list a; va_start(a, id); FormatV(f, a); va_end(a);
}
BOOL CString::LoadString(UINT id) {
    const char* s = AfxLookupString(id);
    if (!s) { Empty(); return FALSE; }
    *this = s; return TRUE;
}
char* CString::GetBuffer(int minLen) {
    int n = GetLength();
    if (minLen > n || m_pchData == EmptyData()) {
        int alloc = minLen > n ? minLen : n;
        char* raw = (char*)malloc(sizeof(CStringData) + alloc + 1);
        CStringData* h = (CStringData*)raw; h->nLen = n; h->nAlloc = alloc;
        char* d = raw + sizeof(CStringData);
        memcpy(d, m_pchData, n); memset(d + n, 0, alloc - n + 1);
        FreeData(m_pchData); m_pchData = d;
    }
    return m_pchData;
}
char* CString::GetBufferSetLength(int len) { GetBuffer(len); Hdr(m_pchData)->nLen = len; m_pchData[len] = 0; return m_pchData; }
void CString::ReleaseBuffer(int newLen) {
    if (m_pchData == EmptyData()) return;
    if (newLen < 0) newLen = (int)strlen(m_pchData);
    if (newLen > Hdr(m_pchData)->nAlloc) newLen = Hdr(m_pchData)->nAlloc;
    Hdr(m_pchData)->nLen = newLen; m_pchData[newLen] = 0;
}
bool operator==(const CString& a, const CString& b) { return strcmp(a, b) == 0; }
bool operator==(const CString& a, const char* b) { return strcmp(a, b ? b : "") == 0; }
bool operator==(const char* a, const CString& b) { return strcmp(a ? a : "", b) == 0; }
bool operator!=(const CString& a, const CString& b) { return !(a == b); }
bool operator!=(const CString& a, const char* b) { return !(a == b); }
bool operator!=(const char* a, const CString& b) { return !(a == b); }
bool operator<(const CString& a, const CString& b) { return strcmp(a, b) < 0; }
bool operator<(const CString& a, const char* b) { return strcmp(a, b) < 0; }
bool operator>(const CString& a, const CString& b) { return strcmp(a, b) > 0; }
bool operator<=(const CString& a, const CString& b) { return strcmp(a, b) <= 0; }
bool operator>=(const CString& a, const CString& b) { return strcmp(a, b) >= 0; }

// Default string table (replaced by the generated one at link time).
#if defined(_MSC_VER)
extern "C" const char* sp2_lookup_string(UINT) ;
#endif
struct StringEntry { UINT id; const char* text; };
extern const StringEntry g_sp2StringTable[];
extern const int g_sp2StringCount;
const char* AfxLookupString(UINT id) {
    for (int i = 0; i < g_sp2StringCount; i++) if (g_sp2StringTable[i].id == id) return g_sp2StringTable[i].text;
    return NULL;
}

// ===================================================================== geometry
void CRect::NormalizeRect() {
    if (left > right) { LONG t = left; left = right; right = t; }
    if (top > bottom) { LONG t = top; top = bottom; bottom = t; }
}
BOOL CRect::IntersectRect(LPCRECT a, LPCRECT b) { return ::IntersectRect(this, a, b); }
BOOL CRect::UnionRect(LPCRECT a, LPCRECT b) { return ::UnionRect(this, a, b); }
BOOL CRect::SubtractRect(LPCRECT a, LPCRECT b) {
    *this = *a;
    if (b->left <= a->left && b->right >= a->right) {
        if (b->top <= a->top && b->bottom > a->top) top = b->bottom;
        else if (b->bottom >= a->bottom && b->top < a->bottom) bottom = b->top;
    } else if (b->top <= a->top && b->bottom >= a->bottom) {
        if (b->left <= a->left && b->right > a->left) left = b->right;
        else if (b->right >= a->right && b->left < a->right) right = b->left;
    }
    return !IsRectEmpty();
}
BOOL SetRect(LPRECT r, int l, int t, int rr, int b) { r->left = l; r->top = t; r->right = rr; r->bottom = b; return TRUE; }
BOOL SetRectEmpty(LPRECT r) { r->left = r->top = r->right = r->bottom = 0; return TRUE; }
BOOL CopyRect(LPRECT d, const RECT* s) { *d = *s; return TRUE; }
BOOL OffsetRect(LPRECT r, int x, int y) { r->left += x; r->right += x; r->top += y; r->bottom += y; return TRUE; }
BOOL InflateRect(LPRECT r, int x, int y) { r->left -= x; r->right += x; r->top -= y; r->bottom += y; return TRUE; }
BOOL IsRectEmpty(const RECT* r) { return r->left >= r->right || r->top >= r->bottom; }
BOOL IntersectRect(LPRECT d, const RECT* a, const RECT* b) {
    RECT r;
    r.left = a->left > b->left ? a->left : b->left; r.top = a->top > b->top ? a->top : b->top;
    r.right = a->right < b->right ? a->right : b->right; r.bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    if (r.left >= r.right || r.top >= r.bottom) { SetRectEmpty(d); return FALSE; }
    *d = r; return TRUE;
}
BOOL UnionRect(LPRECT d, const RECT* a, const RECT* b) {
    if (IsRectEmpty(a)) { *d = *b; return !IsRectEmpty(b); }
    if (IsRectEmpty(b)) { *d = *a; return TRUE; }
    RECT r;
    r.left = a->left < b->left ? a->left : b->left; r.top = a->top < b->top ? a->top : b->top;
    r.right = a->right > b->right ? a->right : b->right; r.bottom = a->bottom > b->bottom ? a->bottom : b->bottom;
    *d = r; return TRUE;
}
BOOL PtInRect(const RECT* r, POINT p) { return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
BOOL EqualRect(const RECT* a, const RECT* b) { return memcmp(a, b, sizeof(RECT)) == 0; }

// ===================================================================== runtime classes
CRuntimeClass* CRuntimeClass::s_pFirstClass = NULL;
AFX_CLASSINIT::AFX_CLASSINIT(CRuntimeClass* c) { c->m_pNextClass = CRuntimeClass::s_pFirstClass; CRuntimeClass::s_pFirstClass = c; }
CObject* CRuntimeClass::CreateObject() { return m_pfnCreateObject ? m_pfnCreateObject() : NULL; }
BOOL CRuntimeClass::IsDerivedFrom(const CRuntimeClass* base) const {
    const CRuntimeClass* c = this;
    while (c) {
        if (c == base) return TRUE;
        c = c->m_pfnGetBaseClass ? c->m_pfnGetBaseClass() : NULL;
    }
    return FALSE;
}
CRuntimeClass* CRuntimeClass::FromName(const char* name) {
    for (CRuntimeClass* c = s_pFirstClass; c; c = c->m_pNextClass)
        if (strcmp(c->m_lpszClassName, name) == 0) return c;
    return NULL;
}
CRuntimeClass CObject::classCObject = { "CObject", (int)sizeof(CObject), 0xFFFF, NULL, NULL, NULL };
static AFX_CLASSINIT _init_CObject(&CObject::classCObject);
CRuntimeClass* CObject::GetRuntimeClass() const { return &CObject::classCObject; }
void CObject::Serialize(CArchive&) {}
BOOL CObject::IsKindOf(const CRuntimeClass* c) const { return GetRuntimeClass()->IsDerivedFrom(c); }
BOOL CObject::IsSerializable() const { return GetRuntimeClass()->m_wSchema != 0xFFFF; }

IMPLEMENT_DYNAMIC(CCmdTarget, CObject)
IMPLEMENT_DYNAMIC(CException, CObject)
IMPLEMENT_DYNAMIC(CMemoryException, CException)
IMPLEMENT_DYNAMIC(CNotSupportedException, CException)
IMPLEMENT_DYNAMIC(CResourceException, CException)
IMPLEMENT_DYNAMIC(CUserException, CException)
IMPLEMENT_DYNAMIC(CFileException, CException)
IMPLEMENT_DYNAMIC(CArchiveException, CException)
IMPLEMENT_DYNAMIC(CFile, CObject)
IMPLEMENT_SERIAL(CObList, CObject, 0)
IMPLEMENT_DYNAMIC(CPtrList, CObject)
IMPLEMENT_SERIAL(CStringList, CObject, 0)
IMPLEMENT_SERIAL(CObArray, CObject, 0)
IMPLEMENT_SERIAL(CPtrArray, CObject, 0)
IMPLEMENT_SERIAL(CStringArray, CObject, 0)
IMPLEMENT_SERIAL(CDWordArray, CObject, 0)
IMPLEMENT_SERIAL(CWordArray, CObject, 0)
IMPLEMENT_SERIAL(CByteArray, CObject, 0)
IMPLEMENT_SERIAL(CUIntArray, CObject, 0)

void AfxThrowMemoryException() { throw new CMemoryException; }
void AfxThrowNotSupportedException() { throw new CNotSupportedException; }
void AfxThrowFileException(int cause, LONG osErr, const char* name) { CFileException* e = new CFileException(cause, osErr); if (name) e->m_strFileName = name; throw e; }
void AfxThrowArchiveException(int cause, const char* name) { CArchiveException* e = new CArchiveException(cause); if (name) e->m_strFileName = name; throw e; }
void AfxThrowResourceException() { throw new CResourceException; }
void AfxThrowUserException() { throw new CUserException; }
CDumpContext afxDump;

// ===================================================================== CFile
struct CFile::Impl {
    std::vector<uint8_t> data;
    size_t pos = 0;
    bool writable = false;
    bool dirty = false;
    std::string path;
};
CFile::CFile() : m_hFile(hFileNull), m_pImpl(NULL) {}
CFile::CFile(const char* name, UINT flags) : m_hFile(hFileNull), m_pImpl(NULL) {
    CFileException e;
    if (!Open(name, flags, &e)) AfxThrowFileException(e.m_cause, e.m_lOsError, name);
}
CFile::~CFile() { if (m_pImpl) Close(); }
BOOL CFile::Open(const char* name, UINT flags, CFileException* err) {
    if (m_pImpl) Close();
    m_strFileName = name;
    Impl* im = new Impl;
    im->path = name;
    UINT access = flags & 3;
    im->writable = access == modeWrite || access == modeReadWrite;
    bool create = (flags & modeCreate) != 0;
    bool truncate = create && !(flags & modeNoTruncate);
    bool have = vfs::read_file(name, im->data);
    if (!have) {
        if (!im->writable || !create) {
            // MFC opens an existing file for write without modeCreate only if it exists
            if (!(im->writable && create)) {
                if (err) { err->m_cause = CFileException::fileNotFound; err->m_strFileName = name; }
                delete im; return FALSE;
            }
        }
        im->data.clear();
        im->dirty = true;
    } else if (truncate) {
        im->data.clear(); im->dirty = true;
    }
    if (im->writable && !im->dirty && access == modeWrite && !(flags & modeNoTruncate) && !create) {
        // Win32 OPEN_EXISTING for write keeps contents; writes overwrite from start.
    }
    m_pImpl = im;
    m_hFile = 1;
    return TRUE;
}
UINT CFile::Read(void* buf, UINT count) {
    if (!m_pImpl) return 0;
    size_t avail = m_pImpl->data.size() > m_pImpl->pos ? m_pImpl->data.size() - m_pImpl->pos : 0;
    if (count > avail) count = (UINT)avail;
    memcpy(buf, m_pImpl->data.data() + m_pImpl->pos, count);
    m_pImpl->pos += count;
    return count;
}
void CFile::Write(const void* buf, UINT count) {
    if (!m_pImpl || !m_pImpl->writable) AfxThrowFileException(CFileException::accessDenied, -1, m_strFileName);
    if (m_pImpl->pos + count > m_pImpl->data.size()) m_pImpl->data.resize(m_pImpl->pos + count);
    memcpy(m_pImpl->data.data() + m_pImpl->pos, buf, count);
    m_pImpl->pos += count;
    m_pImpl->dirty = true;
}
LONG CFile::Seek(LONG off, UINT from) {
    if (!m_pImpl) return 0;
    long base = from == begin ? 0 : from == current ? (long)m_pImpl->pos : (long)m_pImpl->data.size();
    long np = base + off;
    if (np < 0) AfxThrowFileException(CFileException::badSeek, -1, m_strFileName);
    m_pImpl->pos = (size_t)np;
    return np;
}
DWORD CFile::GetLength() const { return m_pImpl ? (DWORD)m_pImpl->data.size() : 0; }
DWORD CFile::GetPosition() const { return m_pImpl ? (DWORD)m_pImpl->pos : 0; }
void CFile::Close() {
    if (!m_pImpl) return;
    if (m_pImpl->writable && m_pImpl->dirty) vfs::write_file(m_pImpl->path, m_pImpl->data.data(), m_pImpl->data.size());
    delete m_pImpl; m_pImpl = NULL; m_hFile = hFileNull;
}
BOOL CFile::GetStatus(CFileStatus& st) const { return GetStatus(m_strFileName, st); }
BOOL CFile::GetStatus(const char* name, CFileStatus& st) {
    vfs::Entry e;
    if (!vfs::stat(name, e)) return FALSE;
    memset(&st, 0, sizeof st);
    st.m_size = (LONG)e.size; st.m_mtime = st.m_ctime = st.m_atime = (time_t)e.mtime;
    st.m_attribute = e.isDir ? 0x10 : 0;
    strncpy(st.m_szFullName, name, _MAX_PATH - 1);
    return TRUE;
}
CString CFile::GetFileName() const { int k = m_strFileName.ReverseFind('\\'); int k2 = m_strFileName.ReverseFind('/'); if (k2 > k) k = k2; return m_strFileName.Mid(k + 1); }
CString CFile::GetFileTitle() const { CString n = GetFileName(); int k = n.ReverseFind('.'); return k >= 0 ? n.Left(k) : n; }
void CFile::Rename(const char* a, const char* b) { if (!vfs::rename(a, b)) AfxThrowFileException(CFileException::fileNotFound, -1, a); }
void CFile::Remove(const char* n) { if (!vfs::remove(n)) AfxThrowFileException(CFileException::fileNotFound, -1, n); }
BOOL CStdioFile::ReadString(CString& s) {
    s.Empty();
    char c; bool any = false;
    while (Read(&c, 1) == 1) { any = true; if (c == '\n') break; if (c != '\r') s += c; }
    return any;
}
CMemFile::CMemFile(UINT) { m_pImpl = new Impl; m_pImpl->writable = true; m_hFile = 1; }
CMemFile::CMemFile(BYTE* buf, UINT size, UINT grow) { m_pImpl = NULL; Attach(buf, size, grow); }
void CMemFile::Attach(BYTE* buf, UINT size, UINT) { if (m_pImpl) delete m_pImpl; m_pImpl = new Impl; m_pImpl->data.assign(buf, buf + size); m_pImpl->writable = true; m_hFile = 1; }
BYTE* CMemFile::Detach() { BYTE* b = (BYTE*)malloc(m_pImpl->data.size() + 1); memcpy(b, m_pImpl->data.data(), m_pImpl->data.size()); delete m_pImpl; m_pImpl = NULL; return b; }

// ===================================================================== CArchive
enum { wNullTag = 0, wNewClassTag = 0xFFFF, wClassTag = 0x8000, wBigObjectTag = 0x7FFF };
static const DWORD dwBigClassTag = 0x80000000;
struct CArchive::Impl {
    std::vector<void*> loadArray;          // index -> CObject* or CRuntimeClass*
    std::map<void*, UINT> loadSchema;      // class -> schema
    std::map<const void*, DWORD> storeMap; // object/class -> index
    DWORD mapCount = 1;
};
CArchive::CArchive(CFile* f, UINT mode, int, void*) : m_pFile(f), m_nMode(mode), m_nObjectSchema((UINT)-1), m_pDocument(NULL), m_bForceFlat(TRUE) {
    m_pImpl = new Impl;
    m_pImpl->loadArray.push_back(NULL);
    if (f) m_strFileName = f->GetFilePath();
}
CArchive::~CArchive() { delete m_pImpl; }
void CArchive::Close() {}
BOOL CArchive::IsBufferEmpty() const { return m_pFile->GetPosition() >= m_pFile->GetLength(); }
UINT CArchive::GetObjectSchema() { UINT n = m_nObjectSchema; m_nObjectSchema = (UINT)-1; return n; }
UINT CArchive::Read(void* buf, UINT n) {
    UINT got = m_pFile->Read(buf, n);
    if (got < n) { memset((char*)buf + got, 0, n - got); AfxThrowArchiveException(CArchiveException::endOfFile, m_strFileName); }
    return got;
}
void CArchive::Write(const void* buf, UINT n) { m_pFile->Write(buf, n); }
BOOL CArchive::ReadString(CString& s) {
    s.Empty(); char c; bool any = false;
    while (m_pFile->Read(&c, 1) == 1) { any = true; if (c == '\n') break; if (c != '\r') s += c; }
    return any;
}
char* CArchive::ReadString(char* s, UINT max) {
    CString t; if (!ReadString(t)) return NULL;
    strncpy(s, t, max - 1); s[max - 1] = 0; return s;
}
void CArchive::WriteString(const char* s) { Write(s, (UINT)strlen(s)); }
DWORD CArchive::ReadCount() { WORD w; *this >> w; if (w != 0xFFFF) return w; DWORD d; *this >> d; return d; }
void CArchive::WriteCount(DWORD n) { if (n < 0xFFFF) *this << (WORD)n; else { *this << (WORD)0xFFFF << n; } }
void CArchive::MapObject(const CObject* p) {
    if (IsStoring()) { if (!m_pImpl->storeMap.count(p)) m_pImpl->storeMap[p] = m_pImpl->mapCount++; }
    else { m_pImpl->loadArray.push_back((void*)p); m_pImpl->mapCount++; }
}
void CArchive::WriteClass(const CRuntimeClass* c) {
    auto it = m_pImpl->storeMap.find(c);
    if (it != m_pImpl->storeMap.end()) {
        DWORD idx = it->second;
        if (idx < wBigObjectTag) *this << (WORD)(wClassTag | idx);
        else { *this << (WORD)wBigObjectTag << (DWORD)(dwBigClassTag | idx); }
        return;
    }
    *this << (WORD)wNewClassTag << (WORD)c->m_wSchema;
    WORD len = (WORD)strlen(c->m_lpszClassName);
    *this << len; Write(c->m_lpszClassName, len);
    m_pImpl->storeMap[c] = m_pImpl->mapCount++;
}
CRuntimeClass* CArchive::ReadClass(const CRuntimeClass*, UINT* pSchema, DWORD* pObTag) {
    WORD wTag; *this >> wTag;
    DWORD obTag;
    if (wTag == wBigObjectTag) *this >> obTag;
    else obTag = ((DWORD)(wTag & wClassTag) << 16) | (wTag & ~wClassTag);
    if (!(obTag & dwBigClassTag)) { if (pObTag) *pObTag = obTag; return NULL; }
    CRuntimeClass* c; UINT schema;
    if (wTag == wNewClassTag) {
        WORD s, len; *this >> s >> len;
        std::string name(len, '\0'); Read(&name[0], len);
        c = CRuntimeClass::FromName(name.c_str());
        if (!c) { AfxDebugLog("CArchive: unknown class %s\n", name.c_str()); AfxThrowArchiveException(CArchiveException::badClass, m_strFileName); }
        schema = s;
        m_pImpl->loadArray.push_back(c); m_pImpl->mapCount++;
        m_pImpl->loadSchema[c] = schema;
    } else {
        DWORD idx = obTag & ~dwBigClassTag;
        if (idx >= m_pImpl->loadArray.size()) AfxThrowArchiveException(CArchiveException::badIndex, m_strFileName);
        c = (CRuntimeClass*)m_pImpl->loadArray[idx];
        schema = m_pImpl->loadSchema[c];
    }
    if (pSchema) *pSchema = schema;
    return c;
}
void CArchive::SerializeClass(const CRuntimeClass* c) { if (IsStoring()) WriteClass(c); else ReadClass(c); }
CObject* CArchive::ReadObject(const CRuntimeClass* req) {
    UINT schema = 0; DWORD obTag = 0;
    CRuntimeClass* c = ReadClass(req, &schema, &obTag);
    if (!c) {
        if (obTag >= m_pImpl->loadArray.size()) AfxThrowArchiveException(CArchiveException::badIndex, m_strFileName);
        return (CObject*)m_pImpl->loadArray[obTag];
    }
    CObject* ob = c->CreateObject();
    if (!ob) AfxThrowArchiveException(CArchiveException::badClass, m_strFileName);
    m_pImpl->loadArray.push_back(ob); m_pImpl->mapCount++;
    UINT save = m_nObjectSchema; m_nObjectSchema = schema;
    ob->Serialize(*this);
    m_nObjectSchema = save;
    return ob;
}
void CArchive::WriteObject(const CObject* ob) {
    if (!ob) { *this << (WORD)wNullTag; return; }
    auto it = m_pImpl->storeMap.find(ob);
    if (it != m_pImpl->storeMap.end()) {
        DWORD idx = it->second;
        if (idx < wBigObjectTag) *this << (WORD)idx; else { *this << (WORD)wBigObjectTag << idx; }
        return;
    }
    WriteClass(ob->GetRuntimeClass());
    m_pImpl->storeMap[ob] = m_pImpl->mapCount++;
    ((CObject*)ob)->Serialize(*this);
}
CArchive& operator<<(CArchive& ar, const CString& s) {
    int n = s.GetLength();
    if (n < 255) ar << (BYTE)n;
    else if (n < 0xFFFE) { ar << (BYTE)0xFF << (WORD)n; }
    else { ar << (BYTE)0xFF << (WORD)0xFFFF << (DWORD)n; }
    ar.Write((const char*)s, n);
    return ar;
}
CArchive& operator>>(CArchive& ar, CString& s) {
    BYTE b; ar >> b;
    DWORD n = b;
    if (b == 0xFF) {
        WORD w; ar >> w; n = w;
        if (w == 0xFFFE) { ar >> b; n = b; if (b == 0xFF) { ar >> w; n = w; } }
        if (n == 0xFFFF) { DWORD d; ar >> d; n = d; }
    }
    std::vector<char> buf(n + 1);
    if (n) ar.Read(buf.data(), n);
    s = CString(buf.data(), (int)n);
    return ar;
}
CArchive& operator<<(CArchive& ar, SIZE s) { return ar << (int)s.cx << (int)s.cy; }
CArchive& operator<<(CArchive& ar, POINT p) { return ar << (int)p.x << (int)p.y; }
CArchive& operator<<(CArchive& ar, const RECT& r) { return ar << (int)r.left << (int)r.top << (int)r.right << (int)r.bottom; }
CArchive& operator>>(CArchive& ar, SIZE& s) { int a, b; ar >> a >> b; s.cx = a; s.cy = b; return ar; }
CArchive& operator>>(CArchive& ar, POINT& p) { int a, b; ar >> a >> b; p.x = a; p.y = b; return ar; }
CArchive& operator>>(CArchive& ar, RECT& r) { int a, b, c, d; ar >> a >> b >> c >> d; r.left = a; r.top = b; r.right = c; r.bottom = d; return ar; }
CArchive& operator<<(CArchive& ar, const GUID& g) { ar.Write(&g, sizeof g); return ar; }
CArchive& operator>>(CArchive& ar, GUID& g) { ar.Read(&g, sizeof g); return ar; }

// ===================================================================== collections
void CObList::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetCount()); for (POSITION p = GetHeadPosition(); p;) ar << GetNext(p); }
    else { DWORD n = ar.ReadCount(); while (n--) { CObject* o; ar >> o; AddTail(o); } }
}
void CStringList::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetCount()); for (POSITION p = GetHeadPosition(); p;) ar << GetNext(p); }
    else { DWORD n = ar.ReadCount(); while (n--) { CString s; ar >> s; AddTail(s); } }
}
void CObArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); for (int i = 0; i < GetSize(); i++) ar << m_a[i]; }
    else { DWORD n = ar.ReadCount(); SetSize(n); for (DWORD i = 0; i < n; i++) { CObject* o; ar >> o; m_a[i] = o; } }
}
void CPtrArray::Serialize(CArchive&) {}
void CStringArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); for (int i = 0; i < GetSize(); i++) ar << m_a[i]; }
    else { DWORD n = ar.ReadCount(); SetSize(n); for (DWORD i = 0; i < n; i++) ar >> m_a[i]; }
}
void CDWordArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); ar.Write(m_a.GetData(), GetSize() * 4); }
    else { DWORD n = ar.ReadCount(); SetSize(n); if (n) ar.Read(m_a.GetData(), n * 4); }
}
void CWordArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); ar.Write(m_a.GetData(), GetSize() * 2); }
    else { DWORD n = ar.ReadCount(); SetSize(n); if (n) ar.Read(m_a.GetData(), n * 2); }
}
void CByteArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); ar.Write(m_a.GetData(), GetSize()); }
    else { DWORD n = ar.ReadCount(); SetSize(n); if (n) ar.Read(m_a.GetData(), n); }
}
void CUIntArray::Serialize(CArchive& ar) {
    if (ar.IsStoring()) { ar.WriteCount(GetSize()); for (int i = 0; i < GetSize(); i++) ar << (DWORD)m_a[i]; }
    else { DWORD n = ar.ReadCount(); SetSize(n); for (DWORD i = 0; i < n; i++) { DWORD d; ar >> d; m_a[i] = d; } }
}

// ===================================================================== CTime
CTime::CTime(int y, int mo, int d, int h, int mi, int s, int dst) {
    struct tm t; memset(&t, 0, sizeof t);
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = dst;
    m_t = mktime(&t);
}
struct tm CTime::tmv() const {
    struct tm r; time_t t = m_t;
#ifdef _WIN32
    localtime_s(&r, &t);
#else
    localtime_r(&t, &r);
#endif
    return r;
}
CString CTime::Format(const char* fmt) const { char buf[256]; struct tm t = tmv(); strftime(buf, sizeof buf, fmt, &t); return CString(buf); }
CArchive& operator<<(CArchive& ar, CTime t) { return ar << (DWORD)t.m_t; }
CArchive& operator>>(CArchive& ar, CTime& t) { DWORD d; ar >> d; t.m_t = (time_t)d; return ar; }
CArchive& operator<<(CArchive& ar, CTimeSpan t) { return ar << (DWORD)t.m_t; }
CArchive& operator>>(CArchive& ar, CTimeSpan& t) { DWORD d; ar >> d; t.m_t = (time_t)(int32_t)d; return ar; }
