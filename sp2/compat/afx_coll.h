// MFC collection classes (lists, arrays, typed wrappers) with MFC-compatible
// Serialize() behaviour.
#pragma once
#include "afx_core.h"

struct __POSITION {};
typedef __POSITION* POSITION;
#define BEFORE_START_POSITION ((POSITION)(intptr_t)-1L)

// ---------------------------------------------------------------- generic list
template<class T>
class CListImpl {
public:
    struct Node { Node* next; Node* prev; T data; };
    CListImpl() : m_head(NULL), m_tail(NULL), m_count(0) {}
    ~CListImpl() { RemoveAll(); }
    int GetCount() const { return m_count; }
    int GetSize() const { return m_count; }
    BOOL IsEmpty() const { return m_count == 0; }
    T& GetHead() { return m_head->data; }
    T GetHead() const { return m_head->data; }
    T& GetTail() { return m_tail->data; }
    T GetTail() const { return m_tail->data; }
    POSITION GetHeadPosition() const { return (POSITION)m_head; }
    POSITION GetTailPosition() const { return (POSITION)m_tail; }
    T& GetNext(POSITION& pos) { Node* n = (Node*)pos; pos = (POSITION)n->next; return n->data; }
    T GetNext(POSITION& pos) const { Node* n = (Node*)pos; pos = (POSITION)n->next; return n->data; }
    T& GetPrev(POSITION& pos) { Node* n = (Node*)pos; pos = (POSITION)n->prev; return n->data; }
    T GetPrev(POSITION& pos) const { Node* n = (Node*)pos; pos = (POSITION)n->prev; return n->data; }
    T& GetAt(POSITION pos) { return ((Node*)pos)->data; }
    T GetAt(POSITION pos) const { return ((Node*)pos)->data; }
    void SetAt(POSITION pos, const T& v) { ((Node*)pos)->data = v; }
    POSITION AddHead(const T& v) {
        Node* n = new Node{m_head, NULL, v};
        if (m_head) m_head->prev = n; else m_tail = n;
        m_head = n; m_count++; return (POSITION)n;
    }
    POSITION AddTail(const T& v) {
        Node* n = new Node{NULL, m_tail, v};
        if (m_tail) m_tail->next = n; else m_head = n;
        m_tail = n; m_count++; return (POSITION)n;
    }
    T RemoveHead() { Node* n = m_head; T v = n->data; RemoveAt((POSITION)n); return v; }
    T RemoveTail() { Node* n = m_tail; T v = n->data; RemoveAt((POSITION)n); return v; }
    void RemoveAt(POSITION pos) {
        Node* n = (Node*)pos;
        if (n->prev) n->prev->next = n->next; else m_head = n->next;
        if (n->next) n->next->prev = n->prev; else m_tail = n->prev;
        delete n; m_count--;
    }
    void RemoveAll() { Node* n = m_head; while (n) { Node* x = n->next; delete n; n = x; } m_head = m_tail = NULL; m_count = 0; }
    POSITION InsertBefore(POSITION pos, const T& v) {
        if (!pos) return AddHead(v);
        Node* o = (Node*)pos; Node* n = new Node{o, o->prev, v};
        if (o->prev) o->prev->next = n; else m_head = n;
        o->prev = n; m_count++; return (POSITION)n;
    }
    POSITION InsertAfter(POSITION pos, const T& v) {
        if (!pos) return AddTail(v);
        Node* o = (Node*)pos; Node* n = new Node{o->next, o, v};
        if (o->next) o->next->prev = n; else m_tail = n;
        o->next = n; m_count++; return (POSITION)n;
    }
    POSITION Find(const T& v, POSITION after = NULL) const {
        Node* n = after ? ((Node*)after)->next : m_head;
        for (; n; n = n->next) if (n->data == v) return (POSITION)n;
        return NULL;
    }
    POSITION FindIndex(int i) const {
        if (i < 0 || i >= m_count) return NULL;
        Node* n = m_head; while (i-- > 0) n = n->next; return (POSITION)n;
    }
protected:
    Node* m_head; Node* m_tail; int m_count;
private:
    CListImpl(const CListImpl&);
    void operator=(const CListImpl&);
};

class CObList : public CObject {
    DECLARE_SERIAL(CObList)
public:
    CObList(int = 10) {}
    virtual ~CObList() {}
    int GetCount() const { return m_l.GetCount(); }
    BOOL IsEmpty() const { return m_l.IsEmpty(); }
    CObject*& GetHead() { return m_l.GetHead(); }
    CObject* GetHead() const { return m_l.GetHead(); }
    CObject*& GetTail() { return m_l.GetTail(); }
    CObject* GetTail() const { return m_l.GetTail(); }
    POSITION GetHeadPosition() const { return m_l.GetHeadPosition(); }
    POSITION GetTailPosition() const { return m_l.GetTailPosition(); }
    CObject*& GetNext(POSITION& p) { return m_l.GetNext(p); }
    CObject* GetNext(POSITION& p) const { return m_l.GetNext(p); }
    CObject*& GetPrev(POSITION& p) { return m_l.GetPrev(p); }
    CObject* GetPrev(POSITION& p) const { return m_l.GetPrev(p); }
    CObject*& GetAt(POSITION p) { return m_l.GetAt(p); }
    CObject* GetAt(POSITION p) const { return m_l.GetAt(p); }
    void SetAt(POSITION p, CObject* v) { m_l.SetAt(p, v); }
    POSITION AddHead(CObject* v) { return m_l.AddHead(v); }
    POSITION AddTail(CObject* v) { return m_l.AddTail(v); }
    void AddHead(CObList* o) { for (POSITION p = o->GetTailPosition(); p;) AddHead(o->GetPrev(p)); }
    void AddTail(CObList* o) { for (POSITION p = o->GetHeadPosition(); p;) AddTail(o->GetNext(p)); }
    CObject* RemoveHead() { return m_l.RemoveHead(); }
    CObject* RemoveTail() { return m_l.RemoveTail(); }
    void RemoveAt(POSITION p) { m_l.RemoveAt(p); }
    void RemoveAll() { m_l.RemoveAll(); }
    POSITION InsertBefore(POSITION p, CObject* v) { return m_l.InsertBefore(p, v); }
    POSITION InsertAfter(POSITION p, CObject* v) { return m_l.InsertAfter(p, v); }
    POSITION Find(CObject* v, POSITION after = NULL) const { return m_l.Find(v, after); }
    POSITION FindIndex(int i) const { return m_l.FindIndex(i); }
    virtual void Serialize(CArchive& ar);
protected:
    CListImpl<CObject*> m_l;
};

class CPtrList : public CObject {
    DECLARE_DYNAMIC(CPtrList)
public:
    CPtrList(int = 10) {}
    int GetCount() const { return m_l.GetCount(); }
    BOOL IsEmpty() const { return m_l.IsEmpty(); }
    void*& GetHead() { return m_l.GetHead(); }
    void* GetHead() const { return m_l.GetHead(); }
    void*& GetTail() { return m_l.GetTail(); }
    void* GetTail() const { return m_l.GetTail(); }
    POSITION GetHeadPosition() const { return m_l.GetHeadPosition(); }
    POSITION GetTailPosition() const { return m_l.GetTailPosition(); }
    void*& GetNext(POSITION& p) { return m_l.GetNext(p); }
    void* GetNext(POSITION& p) const { return m_l.GetNext(p); }
    void*& GetPrev(POSITION& p) { return m_l.GetPrev(p); }
    void* GetPrev(POSITION& p) const { return m_l.GetPrev(p); }
    void*& GetAt(POSITION p) { return m_l.GetAt(p); }
    void* GetAt(POSITION p) const { return m_l.GetAt(p); }
    void SetAt(POSITION p, void* v) { m_l.SetAt(p, v); }
    POSITION AddHead(void* v) { return m_l.AddHead(v); }
    POSITION AddTail(void* v) { return m_l.AddTail(v); }
    void AddTail(CPtrList* o) { for (POSITION p = o->GetHeadPosition(); p;) AddTail(o->GetNext(p)); }
    void* RemoveHead() { return m_l.RemoveHead(); }
    void* RemoveTail() { return m_l.RemoveTail(); }
    void RemoveAt(POSITION p) { m_l.RemoveAt(p); }
    void RemoveAll() { m_l.RemoveAll(); }
    POSITION InsertBefore(POSITION p, void* v) { return m_l.InsertBefore(p, v); }
    POSITION InsertAfter(POSITION p, void* v) { return m_l.InsertAfter(p, v); }
    POSITION Find(void* v, POSITION after = NULL) const { return m_l.Find(v, after); }
    POSITION FindIndex(int i) const { return m_l.FindIndex(i); }
protected:
    CListImpl<void*> m_l;
};

class CStringList : public CObject {
    DECLARE_SERIAL(CStringList)
public:
    CStringList(int = 10) {}
    int GetCount() const { return m_l.GetCount(); }
    BOOL IsEmpty() const { return m_l.IsEmpty(); }
    CString& GetHead() { return m_l.GetHead(); }
    CString GetHead() const { return m_l.GetHead(); }
    CString& GetTail() { return m_l.GetTail(); }
    CString GetTail() const { return m_l.GetTail(); }
    POSITION GetHeadPosition() const { return m_l.GetHeadPosition(); }
    POSITION GetTailPosition() const { return m_l.GetTailPosition(); }
    CString& GetNext(POSITION& p) { return m_l.GetNext(p); }
    CString GetNext(POSITION& p) const { return m_l.GetNext(p); }
    CString& GetPrev(POSITION& p) { return m_l.GetPrev(p); }
    CString GetPrev(POSITION& p) const { return m_l.GetPrev(p); }
    CString& GetAt(POSITION p) { return m_l.GetAt(p); }
    CString GetAt(POSITION p) const { return m_l.GetAt(p); }
    void SetAt(POSITION p, const char* v) { m_l.SetAt(p, CString(v)); }
    POSITION AddHead(const char* v) { return m_l.AddHead(CString(v)); }
    POSITION AddTail(const char* v) { return m_l.AddTail(CString(v)); }
    POSITION AddHead(const CString& v) { return m_l.AddHead(v); }
    POSITION AddTail(const CString& v) { return m_l.AddTail(v); }
    void AddTail(CStringList* o) { for (POSITION p = o->GetHeadPosition(); p;) AddTail(o->GetNext(p)); }
    CString RemoveHead() { return m_l.RemoveHead(); }
    CString RemoveTail() { return m_l.RemoveTail(); }
    void RemoveAt(POSITION p) { m_l.RemoveAt(p); }
    void RemoveAll() { m_l.RemoveAll(); }
    POSITION InsertBefore(POSITION p, const char* v) { return m_l.InsertBefore(p, CString(v)); }
    POSITION InsertAfter(POSITION p, const char* v) { return m_l.InsertAfter(p, CString(v)); }
    POSITION Find(const char* v, POSITION after = NULL) const { return m_l.Find(CString(v), after); }
    POSITION FindIndex(int i) const { return m_l.FindIndex(i); }
    virtual void Serialize(CArchive& ar);
protected:
    CListImpl<CString> m_l;
};

// ---------------------------------------------------------------- generic array
template<class T>
class CArrayImpl {
public:
    CArrayImpl() : m_pData(NULL), m_nSize(0), m_nMax(0) {}
    ~CArrayImpl() { SetSize(0); free(m_pData); }
    int GetSize() const { return m_nSize; }
    int GetCount() const { return m_nSize; }
    int GetUpperBound() const { return m_nSize - 1; }
    BOOL IsEmpty() const { return m_nSize == 0; }
    void SetSize(int n, int = -1) {
        if (n < 0) n = 0;
        if (n > m_nMax) Grow(n);
        for (int i = m_nSize; i < n; i++) new (&m_pData[i]) T();
        for (int i = n; i < m_nSize; i++) m_pData[i].~T();
        m_nSize = n;
    }
    void RemoveAll() { SetSize(0); }
    void FreeExtra() {}
    T& ElementAt(int i) { return m_pData[i]; }
    const T& GetAt(int i) const { return m_pData[i]; }
    T& GetAt(int i) { return m_pData[i]; }
    void SetAt(int i, const T& v) { m_pData[i] = v; }
    T& operator[](int i) { return m_pData[i]; }
    const T& operator[](int i) const { return m_pData[i]; }
    T* GetData() { return m_pData; }
    const T* GetData() const { return m_pData; }
    void SetAtGrow(int i, const T& v) { if (i >= m_nSize) SetSize(i + 1); m_pData[i] = v; }
    int Add(const T& v) { T tmp(v); int i = m_nSize; SetSize(i + 1); m_pData[i] = tmp; return i; }
    void InsertAt(int i, const T& v, int count = 1) {
        T tmp(v);
        if (i >= m_nSize) { SetSize(i + count); for (int k = 0; k < count; k++) m_pData[i + k] = tmp; return; }
        int old = m_nSize; SetSize(m_nSize + count);
        for (int k = old - 1; k >= i; k--) m_pData[k + count] = m_pData[k];
        for (int k = 0; k < count; k++) m_pData[i + k] = tmp;
    }
    void RemoveAt(int i, int count = 1) {
        for (int k = i; k + count < m_nSize; k++) m_pData[k] = m_pData[k + count];
        SetSize(m_nSize - count);
    }
    void Copy(const CArrayImpl& o) { SetSize(o.m_nSize); for (int i = 0; i < m_nSize; i++) m_pData[i] = o.m_pData[i]; }
    int Append(const CArrayImpl& o) { int s = m_nSize; SetSize(s + o.m_nSize); for (int i = 0; i < o.m_nSize; i++) m_pData[s + i] = o.m_pData[i]; return s; }
protected:
    void Grow(int n) {
        int nm = m_nMax ? m_nMax : 4; while (nm < n) nm *= 2;
        T* nd = (T*)malloc(sizeof(T) * nm);
        for (int i = 0; i < m_nSize; i++) { new (&nd[i]) T(m_pData[i]); m_pData[i].~T(); }
        free(m_pData); m_pData = nd; m_nMax = nm;
    }
    T* m_pData; int m_nSize; int m_nMax;
private:
    CArrayImpl(const CArrayImpl&);
    void operator=(const CArrayImpl&);
};

#define AFX_DECLARE_ARRAY(NAME, T, ARG) \
class NAME : public CObject { \
    DECLARE_SERIAL(NAME) \
public: \
    NAME() {} \
    int GetSize() const { return m_a.GetSize(); } \
    int GetCount() const { return m_a.GetSize(); } \
    int GetUpperBound() const { return m_a.GetUpperBound(); } \
    BOOL IsEmpty() const { return m_a.IsEmpty(); } \
    void SetSize(int n, int g = -1) { m_a.SetSize(n, g); } \
    void FreeExtra() {} \
    void RemoveAll() { m_a.RemoveAll(); } \
    T GetAt(int i) const { return m_a.GetAt(i); } \
    void SetAt(int i, ARG v) { m_a.SetAt(i, v); } \
    T& ElementAt(int i) { return m_a.ElementAt(i); } \
    typedef T ElemT; \
    const ElemT* GetData() const { return m_a.GetData(); } \
    ElemT* GetData() { return m_a.GetData(); } \
    void SetAtGrow(int i, ARG v) { m_a.SetAtGrow(i, v); } \
    int Add(ARG v) { return m_a.Add(v); } \
    int Append(const NAME& o) { return m_a.Append(o.m_a); } \
    void Copy(const NAME& o) { m_a.Copy(o.m_a); } \
    T operator[](int i) const { return m_a[i]; } \
    T& operator[](int i) { return m_a[i]; } \
    void InsertAt(int i, ARG v, int c = 1) { m_a.InsertAt(i, v, c); } \
    void RemoveAt(int i, int c = 1) { m_a.RemoveAt(i, c); } \
    virtual void Serialize(CArchive& ar); \
protected: \
    CArrayImpl<T> m_a; \
};
AFX_DECLARE_ARRAY(CObArray, CObject*, CObject*)
AFX_DECLARE_ARRAY(CPtrArray, void*, void*)
AFX_DECLARE_ARRAY(CStringArray, CString, const char*)
AFX_DECLARE_ARRAY(CDWordArray, DWORD, DWORD)
AFX_DECLARE_ARRAY(CWordArray, WORD, WORD)
AFX_DECLARE_ARRAY(CByteArray, BYTE, BYTE)
AFX_DECLARE_ARRAY(CUIntArray, UINT, UINT)

// ---------------------------------------------------------------- templates
template<class TYPE>
inline void SerializeElements(CArchive& ar, TYPE* p, int n) {
    if (ar.IsStoring()) ar.Write(p, sizeof(TYPE) * n); else ar.Read(p, sizeof(TYPE) * n);
}
template<> inline void SerializeElements<CString>(CArchive& ar, CString* p, int n) {
    for (int i = 0; i < n; i++) { if (ar.IsStoring()) ar << p[i]; else ar >> p[i]; }
}

template<class TYPE, class ARG_TYPE = const TYPE&>
class CArray : public CObject {
public:
    CArray() {}
    int GetSize() const { return m_a.GetSize(); }
    int GetCount() const { return m_a.GetSize(); }
    int GetUpperBound() const { return m_a.GetUpperBound(); }
    BOOL IsEmpty() const { return m_a.IsEmpty(); }
    void SetSize(int n, int g = -1) { m_a.SetSize(n, g); }
    void FreeExtra() {}
    void RemoveAll() { m_a.RemoveAll(); }
    TYPE GetAt(int i) const { return m_a.GetAt(i); }
    void SetAt(int i, ARG_TYPE v) { m_a.SetAt(i, v); }
    TYPE& ElementAt(int i) { return m_a.ElementAt(i); }
    const TYPE* GetData() const { return m_a.GetData(); }
    TYPE* GetData() { return m_a.GetData(); }
    void SetAtGrow(int i, ARG_TYPE v) { m_a.SetAtGrow(i, v); }
    int Add(ARG_TYPE v) { return m_a.Add(v); }
    int Append(const CArray& o) { return m_a.Append(o.m_a); }
    void Copy(const CArray& o) { m_a.Copy(o.m_a); }
    TYPE operator[](int i) const { return m_a[i]; }
    TYPE& operator[](int i) { return m_a[i]; }
    void InsertAt(int i, ARG_TYPE v, int c = 1) { m_a.InsertAt(i, v, c); }
    void RemoveAt(int i, int c = 1) { m_a.RemoveAt(i, c); }
    virtual void Serialize(CArchive& ar) {
        if (ar.IsStoring()) ar.WriteCount(GetSize()); else SetSize(ar.ReadCount());
        SerializeElements<TYPE>(ar, m_a.GetData(), GetSize());
    }
protected:
    CArrayImpl<TYPE> m_a;
};

template<class TYPE, class ARG_TYPE = const TYPE&>
class CList : public CObject {
public:
    CList(int = 10) {}
    int GetCount() const { return m_l.GetCount(); }
    int GetSize() const { return m_l.GetCount(); }
    BOOL IsEmpty() const { return m_l.IsEmpty(); }
    TYPE& GetHead() { return m_l.GetHead(); }
    TYPE GetHead() const { return m_l.GetHead(); }
    TYPE& GetTail() { return m_l.GetTail(); }
    TYPE GetTail() const { return m_l.GetTail(); }
    POSITION GetHeadPosition() const { return m_l.GetHeadPosition(); }
    POSITION GetTailPosition() const { return m_l.GetTailPosition(); }
    TYPE& GetNext(POSITION& p) { return m_l.GetNext(p); }
    TYPE GetNext(POSITION& p) const { return m_l.GetNext(p); }
    TYPE& GetPrev(POSITION& p) { return m_l.GetPrev(p); }
    TYPE GetPrev(POSITION& p) const { return m_l.GetPrev(p); }
    TYPE& GetAt(POSITION p) { return m_l.GetAt(p); }
    TYPE GetAt(POSITION p) const { return m_l.GetAt(p); }
    void SetAt(POSITION p, ARG_TYPE v) { m_l.SetAt(p, v); }
    POSITION AddHead(ARG_TYPE v) { return m_l.AddHead(v); }
    POSITION AddTail(ARG_TYPE v) { return m_l.AddTail(v); }
    void AddTail(CList* o) { for (POSITION p = o->GetHeadPosition(); p;) AddTail(o->GetNext(p)); }
    TYPE RemoveHead() { return m_l.RemoveHead(); }
    TYPE RemoveTail() { return m_l.RemoveTail(); }
    void RemoveAt(POSITION p) { m_l.RemoveAt(p); }
    void RemoveAll() { m_l.RemoveAll(); }
    POSITION InsertBefore(POSITION p, ARG_TYPE v) { return m_l.InsertBefore(p, v); }
    POSITION InsertAfter(POSITION p, ARG_TYPE v) { return m_l.InsertAfter(p, v); }
    POSITION Find(ARG_TYPE v, POSITION after = NULL) const { return m_l.Find(v, after); }
    POSITION FindIndex(int i) const { return m_l.FindIndex(i); }
    virtual void Serialize(CArchive& ar) {
        if (ar.IsStoring()) {
            ar.WriteCount(GetCount());
            for (POSITION p = GetHeadPosition(); p;) { TYPE& v = GetNext(p); SerializeElements<TYPE>(ar, &v, 1); }
        } else {
            DWORD n = ar.ReadCount();
            while (n--) { TYPE v = TYPE(); SerializeElements<TYPE>(ar, &v, 1); AddTail(v); }
        }
    }
protected:
    CListImpl<TYPE> m_l;
};

template<class BASE_CLASS, class TYPE>
class _CTypedPtrList : public BASE_CLASS {
public:
    _CTypedPtrList(int n = 10) : BASE_CLASS(n) {}
    TYPE& GetHead() { return (TYPE&)BASE_CLASS::GetHead(); }
    TYPE GetHead() const { return (TYPE)BASE_CLASS::GetHead(); }
    TYPE& GetTail() { return (TYPE&)BASE_CLASS::GetTail(); }
    TYPE GetTail() const { return (TYPE)BASE_CLASS::GetTail(); }
    TYPE RemoveHead() { return (TYPE)BASE_CLASS::RemoveHead(); }
    TYPE RemoveTail() { return (TYPE)BASE_CLASS::RemoveTail(); }
    TYPE& GetNext(POSITION& p) { return (TYPE&)BASE_CLASS::GetNext(p); }
    TYPE GetNext(POSITION& p) const { return (TYPE)BASE_CLASS::GetNext(p); }
    TYPE& GetPrev(POSITION& p) { return (TYPE&)BASE_CLASS::GetPrev(p); }
    TYPE GetPrev(POSITION& p) const { return (TYPE)BASE_CLASS::GetPrev(p); }
    TYPE& GetAt(POSITION p) { return (TYPE&)BASE_CLASS::GetAt(p); }
    TYPE GetAt(POSITION p) const { return (TYPE)BASE_CLASS::GetAt(p); }
    void SetAt(POSITION p, TYPE v) { BASE_CLASS::SetAt(p, v); }
};
template<class BASE_CLASS, class TYPE>
class CTypedPtrList : public _CTypedPtrList<BASE_CLASS, TYPE> {
public:
    CTypedPtrList(int n = 10) : _CTypedPtrList<BASE_CLASS, TYPE>(n) {}
    POSITION AddHead(TYPE v) { return BASE_CLASS::AddHead(v); }
    POSITION AddTail(TYPE v) { return BASE_CLASS::AddTail(v); }
    void AddHead(CTypedPtrList* o) { BASE_CLASS::AddHead(o); }
    void AddTail(CTypedPtrList* o) { BASE_CLASS::AddTail(o); }
    POSITION InsertBefore(POSITION p, TYPE v) { return BASE_CLASS::InsertBefore(p, v); }
    POSITION InsertAfter(POSITION p, TYPE v) { return BASE_CLASS::InsertAfter(p, v); }
};
template<class BASE_CLASS, class TYPE>
class CTypedPtrArray : public BASE_CLASS {
public:
    TYPE GetAt(int i) const { return (TYPE)BASE_CLASS::GetAt(i); }
    TYPE& ElementAt(int i) { return (TYPE&)BASE_CLASS::ElementAt(i); }
    void SetAt(int i, TYPE v) { BASE_CLASS::SetAt(i, v); }
    void SetAtGrow(int i, TYPE v) { BASE_CLASS::SetAtGrow(i, v); }
    int Add(TYPE v) { return BASE_CLASS::Add(v); }
    void InsertAt(int i, TYPE v, int c = 1) { BASE_CLASS::InsertAt(i, v, c); }
    TYPE operator[](int i) const { return (TYPE)BASE_CLASS::operator[](i); }
    TYPE& operator[](int i) { return (TYPE&)BASE_CLASS::operator[](i); }
};

// ---------------------------------------------------------------- maps (small)
template<class KEY, class ARG_KEY, class VALUE, class ARG_VALUE>
class CMap : public CObject {
public:
    CMap(int = 10) {}
    int GetCount() const { return m_keys.GetSize(); }
    BOOL IsEmpty() const { return m_keys.GetSize() == 0; }
    BOOL Lookup(ARG_KEY k, VALUE& v) const { int i = Index(k); if (i < 0) return FALSE; v = m_vals[i]; return TRUE; }
    VALUE& operator[](ARG_KEY k) { int i = Index(k); if (i < 0) { m_keys.Add(k); m_vals.Add(VALUE()); i = m_keys.GetSize() - 1; } return m_vals[i]; }
    void SetAt(ARG_KEY k, ARG_VALUE v) { (*this)[k] = v; }
    BOOL RemoveKey(ARG_KEY k) { int i = Index(k); if (i < 0) return FALSE; m_keys.RemoveAt(i); m_vals.RemoveAt(i); return TRUE; }
    void RemoveAll() { m_keys.RemoveAll(); m_vals.RemoveAll(); }
    POSITION GetStartPosition() const { return m_keys.GetSize() ? (POSITION)(intptr_t)1 : NULL; }
    void GetNextAssoc(POSITION& p, KEY& k, VALUE& v) const {
        int i = (int)(intptr_t)p - 1; k = m_keys[i]; v = m_vals[i];
        p = (i + 1 < m_keys.GetSize()) ? (POSITION)(intptr_t)(i + 2) : NULL;
    }
protected:
    int Index(ARG_KEY k) const { for (int i = 0; i < m_keys.GetSize(); i++) if (m_keys[i] == k) return i; return -1; }
    CArrayImpl<KEY> m_keys;
    CArrayImpl<VALUE> m_vals;
};
typedef CMap<CString, const char*, void*, void*> CMapStringToPtr;
typedef CMap<CString, const char*, CObject*, CObject*> CMapStringToOb;
typedef CMap<CString, const char*, CString, const char*> CMapStringToString;
typedef CMap<void*, void*, void*, void*> CMapPtrToPtr;
typedef CMap<WORD, WORD, void*, void*> CMapWordToPtr;
