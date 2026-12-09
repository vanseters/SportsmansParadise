// Bitmap fonts, sprite frames, sprites, sprite lists and sprite canvases of
// the Sunstorm engine, plus the SDC base class.
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "SResourceVisitor.h"
#include "SDC.h"
#include "sdib.h"
#include "SDXDraw.h"
#include "SFont.h"
#include "SFrame.h"
#include "SSprite.h"
#include "SSpriteList.h"
#include "SSpriteCanvas.h"
#include "SCatalog.h"
#include "SResourceTypes.h"
#undef min
#undef max

// -------------------------------------------------------------------------- SDC
SDC::SDC() : m_pCurrentFont(NULL), m_pCurrentSFont(NULL) {}
SDC::~SDC() {}
SDC* SDC::CreateDC(int, int) { return NULL; }
CFont* SDC::SelectFont(CFont* newFont) { CFont* o = m_pCurrentFont; m_pCurrentFont = newFont; return o; }
SFont* SDC::SelectSFont(SFont* newFont) { SFont* o = m_pCurrentSFont; m_pCurrentSFont = newFont; return o; }

// ------------------------------------------------------------------------ SFont
// A font is a bitmap of 96 glyph cells (characters 32..127) laid out in
// m_nColumns columns. Each glyph's advance is the cell width minus the empty
// columns at its right edge.
IMPLEMENT_SERIAL(SFont, SResource, 1)

SFont::SFont() { _Construct(); }
SFont::SFont(LPCTSTR lpszFacename, SDXDraw* pGraphics) { _Construct(); CreateFont(lpszFacename, pGraphics); }
SFont::SFont(int iHeight, int iWidth, LPCTSTR lpszFacename, SDXDraw* pGraphics)
{
    _Construct();
    CreateFont(iHeight, iWidth, lpszFacename, pGraphics);
}
SFont::~SFont() { delete m_pDataSurface; }

void SFont::_Construct()
{
    m_sImagePath = "";
    m_CharDisplaySize = CSize(15, 15);
    m_ImageSize = CSize(0, 0);
    m_CharSize = CSize(0, 0);
    m_nColumns = 8;
    m_pDataSurface = NULL;
    m_dDisplayRatioX = 1.0;
    m_iMinPixelSpacing = 0;
    m_bMatchPalette = false;
    memset(m_iWhiteSpace, 0, sizeof(m_iWhiteSpace));
}

BOOL SFont::CreateFont(LPCTSTR lpszFacename, SDXDraw* pGraphics)
{
    m_sImagePath = lpszFacename;
    m_sFullImagePath = lpszFacename;
    return _LoadFontImage(pGraphics);
}

BOOL SFont::CreateFont(int nHeight, int nWidth, LPCTSTR lpszFacename, SDXDraw* pGraphics)
{
    BOOL r = CreateFont(lpszFacename, pGraphics);
    if (nHeight > 0 && nWidth > 0) m_CharDisplaySize = CSize(nWidth, nHeight);
    return r;
}

void SFont::LoadResources(CString& prefixPath, LPVOID lpVoid) { _LoadFontImage(prefixPath, (SDXDraw*)lpVoid); }

BOOL SFont::_LoadFontImage(CString& sBasePath, SDXDraw* pGraphics)
{
    CString path;
    if (sBasePath != "") {
        path = sBasePath;
        char last = path[path.GetLength() - 1];
        if (last != '\\' && last != '/') path += "\\";
    }
    path += m_sImagePath;
    m_sFullImagePath = path;
    return _LoadFontImage(pGraphics);
}

BOOL SFont::_LoadFontImage(SDXDraw* pGraphics)
{
    delete m_pDataSurface;
    m_pDataSurface = new SDXSurface(m_sFullImagePath);
    CFile f;
    if (!f.Open(m_sFullImagePath, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("[SFont::_LoadFontImage] : Unable to open %s\n", (LPCTSTR)m_sFullImagePath);
        return FALSE;
    }
    SDIB dib;
    if (!dib.Load(&f)) return FALSE;
    m_ImageSize = CSize(dib.GetWidth(), dib.GetHeight());
    m_pDataSurface->CreateOffscreen(pGraphics, m_ImageSize.cx, m_ImageSize.cy, DDSCAPS_VIDEOMEMORY, NULL, TRUE);
    dib.Draw(m_pDataSurface, 0, 0, SRCCOPY);
    m_pDataSurface->SetTransparentColor(0xFFFFFFFF);
    m_CharSize.cx = m_ImageSize.cx / m_nColumns;
    int rows = NUM_FRAMES / m_nColumns;
    m_CharSize.cy = m_ImageSize.cy / rows;
    m_CharDisplaySize = m_CharSize;
    m_dDisplayRatioX = (double)(m_CharSize.cx / (m_CharDisplaySize.cx ? m_CharDisplaySize.cx : 1));
    _InitializeWhiteSpace();
    return TRUE;
}

BOOL SFont::Load(CFile* fp)
{
    CArchive ar(fp, CArchive::load);
    Serialize(ar);
    return FALSE;
}

void SFont::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) ar << m_sImagePath << m_nColumns;
    else ar >> m_sImagePath >> m_nColumns;
}

int SFont::_GetCharFrame(unsigned char c) { return (c >= 0x20 && c <= 0x7f) ? c - 0x20 : 0; }
int SFont::_GetCharCount(const char* s) { int n = 0; while (*s++) n++; return n; }
int SFont::_GetFrameX(int iFrame) { return (iFrame % m_nColumns) * m_CharSize.cx; }
int SFont::_GetFrameY(int iFrame) { return (iFrame / m_nColumns) * m_CharSize.cy; }

// Number of empty columns at the right of a glyph cell.
int SFont::_GetWhiteSpace(int iFrame, HDC hDataDC)
{
    COLORREF bg = ::GetPixel(hDataDC, 0, 0);
    int fx = _GetFrameX(iFrame), fy = _GetFrameY(iFrame);
    int count = 0;
    for (int x = m_CharSize.cx - 1; x > -1; x--) {
        for (int y = m_CharSize.cy - 2; y > -1; y--) {
            if (::GetPixel(hDataDC, fx + x, fy + y) != bg) { x = -1; break; }
        }
        if (x > -1) count++;
    }
    return count;
}

void SFont::_InitializeWhiteSpace()
{
    // The space glyph is 70% of a cell.
    m_iWhiteSpace[0] = (int)(m_CharSize.cx * 0.7);
    m_Rects[0].SetRect(0, 0, m_iWhiteSpace[0], m_CharSize.cy - 1);
    if (m_Rects[0].Width() % 4) m_Rects[0].right -= m_Rects[0].Width() % 4;
    if (m_Rects[0].Width() < m_CharSize.cx - m_iWhiteSpace[0]) m_Rects[0].right = m_Rects[0].left + m_CharSize.cx;
    HDC dc;
    if (!m_pDataSurface->GetDC(&dc)) return;
    for (int i = 1; i < NUM_FRAMES; i++) {
        m_iWhiteSpace[i] = _GetWhiteSpace(i, dc);
        int x = _GetFrameX(i), y = _GetFrameY(i);
        m_Rects[i].SetRect(x, y, x + m_CharSize.cx, y + m_CharSize.cy - 1);
        if (m_Rects[i].Width() % 4) m_Rects[i].right -= m_Rects[i].Width() % 4;
        if (m_Rects[i].Width() < m_CharSize.cx - m_iWhiteSpace[i]) m_Rects[i].right = m_Rects[i].left + m_CharSize.cx;
    }
    m_pDataSurface->ReleaseDC(dc);
}

CSize SFont::GetTextExtent(LPCTSTR s, int iLen)
{
    CSize sz(0, 0);
    if (iLen == -1) iLen = (int)strlen(s);
    sz.cy = m_Rects[0].Height();
    for (int i = 0; i < iLen; i++) {
        int f = _GetCharFrame((unsigned char)s[i]);
        sz.cx += m_CharDisplaySize.cx - m_iWhiteSpace[f] + m_iMinPixelSpacing;
    }
    return sz;
}

void SFont::TextOut(int x, int y, const CString& str, int len, SSurface* pTarget)
{
    if (!m_pDataSurface || !pTarget) return;
    int h = m_Rects[0].Height();
    for (int i = 0; i < len && i < str.GetLength(); i++) {
        int f = _GetCharFrame((unsigned char)str.GetAt(i));
        int adv = m_CharDisplaySize.cx - m_iWhiteSpace[f];
        CRect src = m_Rects[f];
        CRect dst(x, y, x + src.Width(), y + h);
        pTarget->Blt(m_pDataSurface, &dst, &src, TRUE, FALSE, FALSE);
        x += adv + m_iMinPixelSpacing;
    }
}

// Word-wraps on spaces, newlines and hyphens like the original; "&&" draws
// a single ampersand.
void SFont::DrawText(const CString& str, const CRect& rect, UINT uiFormat, SSurface* pTarget)
{
    static const char* seps[] = {" ", "\n", "-"};
    CStringList tokens;
    CString s = str;
    for (;;) {
        int best = -1, bestPos = 0x7fff;
        for (int k = 0; k < 3; k++) {
            int p = s.Find(seps[k]);
            if (p > -1 && p < bestPos) { best = k; bestPos = p; }
        }
        if (best < 0) break;
        tokens.AddTail(s.Left(bestPos));
        tokens.AddTail(seps[best]);
        s = s.Right(s.GetLength() - bestPos - (int)strlen(seps[best]));
    }
    tokens.AddTail(s);
    int lineNo = 0;
    int cy = m_CharDisplaySize.cy;
    while (tokens.GetCount()) {
        if (lineNo * cy > rect.Height() && (uiFormat & DT_WORDBREAK)) break;
        CString line = "";
        for (;;) {
            if (tokens.GetCount() == 0) break;
            bool fits = GetTextExtent(line + tokens.GetHead()).cx <= rect.Width();
            if (!fits && (uiFormat & DT_WORDBREAK)) break;
            if (fits && !(uiFormat & DT_WORDBREAK)) { /* single line: keep appending */ }
            CString head = tokens.GetHead();
            if (head == "\n") { tokens.RemoveHead(); break; }
            if (head == "&&") line += "&";
            else line += head;
            tokens.RemoveHead();
        }
        line.TrimLeft();
        line.TrimRight();
        int x, y;
        if (uiFormat & DT_RIGHT) x = rect.right - GetTextExtent(line).cx;
        else if (uiFormat & DT_CENTER) x = rect.left + (rect.Width() - GetTextExtent(line).cx) / 2;
        else x = rect.left;
        if (uiFormat & DT_VCENTER) y = rect.top + (rect.Height() - (lineNo + 1) * cy) / 2;
        else y = rect.top + lineNo * cy;
        TextOut(x, y, line, line.GetLength(), pTarget);
        lineNo++;
    }
}

BOOL SFont::Restore(SDXDraw* pDraw) { return Rebuild(pDraw); }
BOOL SFont::Release() { delete m_pDataSurface; m_pDataSurface = NULL; return TRUE; }
BOOL SFont::Rebuild(SDXDraw* pDraw) { return _LoadFontImage(pDraw); }
void SFont::SetColumns(int num) { m_nColumns = num; }
int SFont::Apply(SResourceVisitor* v) { return v->ApplyToFont(this); }

// ----------------------------------------------------------------------- SFrame
IMPLEMENT_SERIAL(SFrame, SResource, 3)

SFrame::SFrame()
{
    m_iID = 0;
    m_Offset = CPoint(0, 0);
    m_Rect.SetRect(0, 0, 0, 0);
    m_FocusRect.SetRect(0, 0, 0, 0);
    m_bHalfSized = FALSE;
    m_sHalfSizeExt = "";
}
SFrame::~SFrame() {}

int SFrame::GetWidth() { return m_bHalfSized ? m_Rect.Width() * 2 : m_Rect.Width(); }
int SFrame::GetHeight() { return m_bHalfSized ? m_Rect.Height() * 2 : m_Rect.Height(); }
void SFrame::SetOffset(CPoint pt) { m_Offset = pt; }
CPoint SFrame::GetOffset() { return m_Offset; }
int SFrame::Apply(SResourceVisitor* rv) { return rv->ApplyToFrame(this); }

void SFrame::Serialize(CArchive& ar)
{
    UINT schema = ar.GetObjectSchema();
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        ar << m_sPath << m_iID << (int)m_Rect.left << (int)m_Rect.top << (int)m_Rect.right << (int)m_Rect.bottom
           << (int)m_Offset.x << (int)m_Offset.y;
        ar << (int)m_FocusRect.left << (int)m_FocusRect.top << (int)m_FocusRect.right << (int)m_FocusRect.bottom;
        ar << m_bHalfSized << m_sHalfSizeExt;
        return;
    }
    int v[4];
    if (schema >= 1) {
        ar >> m_sPath >> m_iID;
        for (int i = 0; i < 4; i++) ar >> v[i];
        m_Rect.SetRect(v[0], v[1], v[2], v[3]);
        int ox, oy;
        ar >> ox >> oy;
        m_Offset = CPoint(ox, oy);
    }
    if (schema >= 2) {
        for (int i = 0; i < 4; i++) ar >> v[i];
        m_FocusRect.SetRect(v[0], v[1], v[2], v[3]);
    }
    if (schema >= 3) ar >> m_bHalfSized >> m_sHalfSizeExt;
}

BOOL SFrame::DrawImageToSurface(SSurface* pSurface, CString* psBasePath)
{
    CString file = m_sPath;
    if (!pSurface) return FALSE;
    if (m_bHalfSized) {
        CString lower = file;
        lower.MakeLower();
        int i = lower.Find(".bmp");
        if (i > -1) file = file.Left(i) + m_sHalfSizeExt + file.Right(file.GetLength() - i);
    }
    CString path;
    if (psBasePath) {
        path = *psBasePath;
        if (path.GetLength()) {
            char last = path[path.GetLength() - 1];
            if (last != '\\' && last != '/') path += "/";
        }
    }
    path += file;
    CFile f;
    if (!f.Open(path, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("[SFrame::DrawImageToSurface] : Unable to open %s\n", (LPCTSTR)path);
        return FALSE;
    }
    SDIB dib;
    if (!dib.Load(&f)) return FALSE;
    dib.Draw(pSurface, m_Rect.left, m_Rect.top, SRCCOPY);
    return TRUE;
}

// ---------------------------------------------------------------------- SSprite
IMPLEMENT_SERIAL(SSprite, SResource, 2)

SSprite::SSprite() { Initialize(); }
SSprite::~SSprite() { Cleanup(); }

void SSprite::Initialize()
{
    m_ix = m_iy = m_iz = 0;
    m_iFrame = 0;
    m_pSrcSurface = NULL;
    m_iSurfaceWidth = m_iSurfaceHeight = 0;
    m_dwMemoryFlag = DDSCAPS_SYSTEMMEMORY;
    m_sName = "";
    m_sFileName = "";
    m_bOwnSurface = FALSE;
    m_dwTransColor = 0xfd;
    m_dwDestColor = 0xf9;
    m_bHalfSizeable = FALSE;
    m_bHalfSized = FALSE;
    m_bMirrorX = FALSE;
    m_bMirrorY = FALSE;
    m_bClipToView = FALSE;
    m_bMatchPalette = false;
}

void SSprite::Cleanup()
{
    CleanupSurface();
    RemoveFrames();
}

void SSprite::CleanupSurface()
{
    if (m_pSrcSurface && m_bOwnSurface) delete m_pSrcSurface;
    m_pSrcSurface = NULL;
    m_bOwnSurface = FALSE;
}

void SSprite::RemoveFrames()
{
    while (!m_Frames.IsEmpty()) delete m_Frames.RemoveHead();
}

void SSprite::Serialize(CArchive& ar)
{
    UINT schema = ar.GetObjectSchema();
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        ar << m_sName << m_ix << m_iy << m_iz << m_iSurfaceWidth << m_iSurfaceHeight << m_dwMemoryFlag;
        ar << m_bHalfSizeable << m_bHalfSized;
    } else {
        if (schema >= 1) ar >> m_sName >> m_ix >> m_iy >> m_iz >> m_iSurfaceWidth >> m_iSurfaceHeight >> m_dwMemoryFlag;
        if (schema >= 2) {
            ar >> m_bHalfSizeable;
            ar >> m_bHalfSized;
        }
    }
    m_Frames.Serialize(ar);
}

BOOL SSprite::Load(CString sFileName, SDXDraw* pDraw)
{
    CFile f;
    if (!f.Open(sFileName, CFile::modeRead | CFile::shareDenyNone)) return FALSE;
    CArchive ar(&f, CArchive::load, 0x1000, NULL);
    Serialize(ar);
    if (!CreateSurface(pDraw)) return FALSE;
    return DrawFramesToSurface(NULL);
}

BOOL SSprite::Load(CString sFileName, SSurface& surface)
{
    CFile f;
    if (!f.Open(sFileName, CFile::modeRead | CFile::shareDenyNone)) return FALSE;
    CArchive ar(&f, CArchive::load, 0x1000, NULL);
    Serialize(ar);
    CleanupSurface();
    m_pSrcSurface = &surface;
    m_bOwnSurface = FALSE;
    return DrawFramesToSurface(NULL);
}

BOOL SSprite::Load(CString, SCatalog*, SDXDraw*) { return TRUE; }
BOOL SSprite::Load(CString, SCatalog*, SSurface*) { return TRUE; }

CRect SSprite::GetScreenRect()
{
    CRect r(0, 0, 0, 0);
    SFrame* f = GetCurrentFrame();
    if (f) {
        CPoint o = f->GetOffset();
        r.left = GetX() - o.x;
        r.right = r.left + f->GetWidth();
        r.top = GetY() - o.y;
        r.bottom = r.top + f->GetHeight();
    }
    return r;
}

CRect SSprite::GetScreenFocusRect()
{
    SFrame* f = GetCurrentFrame();
    CRect r(0, 0, 0, 0);
    CRect s = GetScreenRect();
    if (f) {
        r = f->GetFocusRect();
        if (r.Width() && r.Height()) r.OffsetRect(s.left, s.top);
        else r.SetRect(0, 0, 0, 0);
    }
    return r;
}

// Creates the surface that holds all frames stacked vertically.
BOOL SSprite::CreateSurface(SDXDraw* pDraw)
{
    if (m_pSrcSurface) CleanupSurface();
    if (!pDraw || !m_iSurfaceWidth || !m_iSurfaceHeight) return FALSE;
    int w = 0, h = 0;
    for (POSITION p = m_Frames.GetHeadPosition(); p;) {
        SFrame* f = m_Frames.GetNext(p);
        if (_FindSameFrame(f)) continue;
        if (m_bHalfSized && f->GetHalfSizeExt() != "") {
            w = std::max(w, f->GetWidth() / 2);
            h += f->GetHeight() / 2;
        } else {
            w = std::max(w, f->GetWidth());
            h += f->GetHeight();
        }
    }
    CString name;
    name.Format("Sprite %s", (LPCTSTR)m_sName);
    m_pSrcSurface = new SDXSurface(name);
    m_bOwnSurface = TRUE;
    DDSURFACEDESC2 d;
    memset(&d, 0, sizeof(d));
    d.dwSize = sizeof(d);
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    d.dwWidth = std::max(w, 1);
    d.dwHeight = std::max(h, 1);
    d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    if (!m_pSrcSurface->Create(&d, pDraw, NULL)) {
        CleanupSurface();
        return FALSE;
    }
    return TRUE;
}

SFrame* SSprite::_FindSameFrame(SFrame* pFrame)
{
    for (POSITION p = m_Frames.GetHeadPosition(); p;) {
        SFrame* f = m_Frames.GetNext(p);
        if (f == pFrame) return NULL;
        if (f->GetPath() == pFrame->GetPath()) return f;
    }
    return NULL;
}

BOOL SSprite::DrawFramesToSurface(CString* psBasePath)
{
    if (m_Frames.IsEmpty() || !m_pSrcSurface) return FALSE;
    if (psBasePath) m_sBasePath = *psBasePath;
    int y = 0;
    for (POSITION p = m_Frames.GetHeadPosition(); p;) {
        SFrame* f = m_Frames.GetNext(p);
        SFrame* same = _FindSameFrame(f);
        if (same) { *f = *same; continue; }
        CRect r;
        if (m_bHalfSized && f->GetHalfSizeExt() != "") {
            r.SetRect(0, y, f->GetWidth() / 2, y + f->GetHeight() / 2);
            y += r.Height();
            f->SetRect(r);
            f->SetHalfSized(m_bHalfSized);
        } else {
            r.SetRect(0, y, f->GetWidth(), y + f->GetHeight());
            y += r.Height();
            f->SetRect(r);
        }
        f->DrawImageToSurface(m_pSrcSurface, &m_sBasePath);
    }
    m_pSrcSurface->SetTransparentColor(0xFFFFFFFF);
    return TRUE;
}

BOOL SSprite::AddFrame(SFrame* pFrame, int iIndex)
{
    if (iIndex < 0) m_Frames.AddTail(pFrame);
    else {
        POSITION p = m_Frames.FindIndex(iIndex);
        if (!p) return FALSE;
        m_Frames.InsertBefore(p, pFrame);
    }
    m_iSurfaceWidth = std::max(m_iSurfaceWidth, pFrame->GetWidth());
    m_iSurfaceHeight += pFrame->GetHeight();
    return TRUE;
}

BOOL SSprite::DeleteFrame(int iIndex)
{
    if (iIndex < 0) return FALSE;
    POSITION p = m_Frames.FindIndex(iIndex);
    if (!p) return FALSE;
    SFrame* f = m_Frames.GetAt(p);
    m_iSurfaceHeight = std::max(0, m_iSurfaceHeight - f->GetHeight());
    delete f;
    m_Frames.RemoveAt(p);
    return TRUE;
}

BOOL SSprite::Restore(SDXDraw* pDraw)
{
    if (!m_pSrcSurface) return FALSE;
    if (m_bOwnSurface) return DrawFramesToSurface(NULL);
    return TRUE;
}

BOOL SSprite::Release() { CleanupSurface(); return TRUE; }
BOOL SSprite::Rebuild(SDXDraw* pDraw) { if (!CreateSurface(pDraw)) return FALSE; return DrawFramesToSurface(NULL); }
void SSprite::Draw(SSurface*, CRect&) {}
int SSprite::Apply(SResourceVisitor* v) { return v->ApplyToSprite(this); }

void SSprite::LoadResources(CString& sPath, LPVOID lpVoid)
{
    if (CreateSurface((SDXDraw*)lpVoid)) DrawFramesToSurface(&sPath);
}

void SSprite::FreeResources() { CleanupSurface(); }

// Clips destRect to the clip rectangle and moves srcRect's edges by the same
// amounts (halved for half-size frames, which are drawn doubled).
BOOL SSprite::ClipRects(CRect& destRect, CRect& srcRect, CRect* pClipRect)
{
    if (!pClipRect) return TRUE;
    double k = 1.0 - 0.5 * m_bHalfSized;
    if (destRect.left < pClipRect->left) {
        srcRect.left -= (int)((destRect.left - pClipRect->left) * k);
        destRect.left = pClipRect->left;
    }
    if (destRect.top < pClipRect->top) {
        srcRect.top -= (int)((destRect.top - pClipRect->top) * k);
        destRect.top = pClipRect->top;
    }
    if (destRect.right > pClipRect->right) {
        srcRect.right -= (int)((destRect.right - pClipRect->right) * k);
        destRect.right = pClipRect->right;
    }
    if (destRect.bottom > pClipRect->bottom) {
        srcRect.bottom -= (int)((destRect.bottom - pClipRect->bottom) * k);
        destRect.bottom = pClipRect->bottom;
    }
    return destRect.Width() > 0 && destRect.Height() > 0;
}

// ------------------------------------------------------------------ SSpriteList
SSpriteList::SSpriteList() {}
SSpriteList::~SSpriteList() {}

void SSpriteList::RemoveAll(BOOL bRemoveSprites)
{
    if (bRemoveSprites) {
        for (POSITION p = GetHeadPosition(); p;) delete GetNext(p);
    }
    CObList::RemoveAll();
}

// Keeps the list ordered by ascending Z.
BOOL SSpriteList::Insert(SSprite* pSprite)
{
    if (!pSprite) return FALSE;
    for (POSITION p = GetTailPosition(); p;) {
        POSITION cur = p;
        SSprite* s = GetPrev(p);
        if (pSprite->GetZ() >= s->GetZ()) { InsertAfter(cur, pSprite); return TRUE; }
    }
    AddHead(pSprite);
    return TRUE;
}

void SSpriteList::Reorder(SSprite* pSprite)
{
    if (Remove(pSprite)) Insert(pSprite);
}

SSprite* SSpriteList::Remove(SSprite* pSprite)
{
    POSITION p = Find(pSprite);
    if (!p) return NULL;
    RemoveAt(p);
    return pSprite;
}

void SSpriteList::Serialize(CArchive& ar) { CObList::Serialize(ar); }

// ---------------------------------------------------------------- SSpriteCanvas
// A sprite with one frame whose surface can be drawn on with GDI calls.
IMPLEMENT_SERIAL(SSpriteCanvas, SSprite, 1)

SSpriteCanvas::SSpriteCanvas() { Initialize(); }

SSpriteCanvas::SSpriteCanvas(int iWidth, int iHeight, SDXDraw* pGraphics, COLORREF dwTransColor)
{
    Initialize();
    CreateFrame(iWidth, iHeight);
    CreateSurface(pGraphics);
    if (m_pSrcSurface) {
        m_pSrcSurface->SetTransparentColor(dwTransColor);
        m_dwTransColor = dwTransColor;
    }
}

SSpriteCanvas::SSpriteCanvas(int iWidth, int iHeight, CString sBitmapPath, SDXDraw* pGraphics, COLORREF dwTransColor)
{
    Initialize();
    CreateFrame(iWidth, iHeight);
    m_bMatchPalette = true;
    m_sSourcePalette = sBitmapPath;
    CreateSurface(pGraphics);
    if (m_pSrcSurface) {
        m_pSrcSurface->SetTransparentColor(dwTransColor);
        m_dwTransColor = dwTransColor;
    }
}

SSpriteCanvas::~SSpriteCanvas() { Cleanup(); }

void SSpriteCanvas::Initialize()
{
    SSprite::Initialize();
    m_hDC = NULL;
    m_bCorrupted = false;
}

void SSpriteCanvas::Cleanup()
{
    if (m_hDC && m_pSrcSurface) Unlock();
    SSprite::Cleanup();
}

void SSpriteCanvas::CreateFrame(int iWidth, int iHeight)
{
    SFrame* f = new SFrame;
    CRect r(0, 0, iWidth, iHeight);
    f->SetRect(r);
    f->SetOffset(CPoint(iWidth / 2, iHeight / 2));
    AddFrame(f, -1);
}

BOOL SSpriteCanvas::CreateSurface(SDXDraw* pDraw)
{
    if (m_pSrcSurface) CleanupSurface();
    if (!pDraw || !m_iSurfaceWidth || !m_iSurfaceHeight) return FALSE;
    CString name;
    name.Format("Sprite Canvas - %d x %d", m_iSurfaceWidth, m_iSurfaceHeight);
    m_pSrcSurface = new SDXSurface(name);
    m_bOwnSurface = TRUE;
    DDSURFACEDESC2 d;
    memset(&d, 0, sizeof(d));
    d.dwSize = sizeof(d);
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    d.dwWidth = m_iSurfaceWidth;
    d.dwHeight = m_iSurfaceHeight;
    d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    if (!m_pSrcSurface->Create(&d, pDraw, NULL)) { CleanupSurface(); return FALSE; }
    m_pSrcSurface->SetTransparentColor(m_dwTransColor);
    m_bCorrupted = true;
    return TRUE;
}

BOOL SSpriteCanvas::DrawFramesToSurface(CString*) { m_bCorrupted = true; return TRUE; }
void SSpriteCanvas::FreeResources() {}
void SSpriteCanvas::Serialize(CArchive& ar) { SSprite::Serialize(ar); }

void SSpriteCanvas::Lock() { if (m_pSrcSurface) m_pSrcSurface->GetDC(&m_hDC); }
void SSpriteCanvas::Unlock() { if (m_pSrcSurface && m_hDC) m_pSrcSurface->ReleaseDC(m_hDC); m_hDC = NULL; }

void SSpriteCanvas::Clear()
{
    if (!m_pSrcSurface) return;
    if (m_hDC) { Unlock(); m_pSrcSurface->Clear(NULL, -1); Lock(); }
    else m_pSrcSurface->Clear(NULL, -1);
}

void SSpriteCanvas::FrameRect(CRect* r, CBrush* b) { if (m_hDC && r && b) ::FrameRect(m_hDC, r, (HBRUSH)b->m_hObject); }
void SSpriteCanvas::Rectangle(CRect* r) { if (m_hDC && r) ::Rectangle(m_hDC, r->left, r->top, r->right, r->bottom); }
void SSpriteCanvas::InvertRect(CRect* r) { if (m_hDC && r) ::InvertRect(m_hDC, r); }
void SSpriteCanvas::TextOut(int x, int y, const CString& str, int len) { if (m_hDC) ::TextOut(m_hDC, x, y, str, len); }
CPoint SSpriteCanvas::MoveTo(POINT pt)
{
    POINT old = {0, 0};
    if (m_hDC) ::MoveToEx(m_hDC, pt.x, pt.y, &old);
    return CPoint(old);
}
BOOL SSpriteCanvas::LineTo(POINT pt) { return m_hDC ? ::LineTo(m_hDC, pt.x, pt.y) : FALSE; }
COLORREF SSpriteCanvas::GetPixel(POINT pt) { return m_hDC ? ::GetPixel(m_hDC, pt.x, pt.y) : 0; }
COLORREF SSpriteCanvas::SetPixel(POINT pt, COLORREF c) { return m_hDC ? ::SetPixel(m_hDC, pt.x, pt.y, c) : 0; }
void SSpriteCanvas::DrawText(const CString& str, const CRect& rect, UINT fmt)
{
    if (!m_hDC) return;
    RECT r = rect;
    ::DrawText(m_hDC, str, str.GetLength(), &r, fmt);
}

BOOL SSpriteCanvas::Blt(POINT point, SSprite* pSprite)
{
    if (!pSprite) return FALSE;
    if (m_hDC) { Unlock(); pSprite->Blt(m_pSrcSurface, point.x, point.y); Lock(); }
    else pSprite->Blt(m_pSrcSurface, point.x, point.y);
    return TRUE;
}

HGDIOBJ SSpriteCanvas::SelectObject(HGDIOBJ h) { return m_hDC ? ::SelectObject(m_hDC, h) : NULL; }
int SSpriteCanvas::Width() { return m_pSrcSurface ? m_pSrcSurface->GetWidth() : 0; }
int SSpriteCanvas::Height() { return m_pSrcSurface ? m_pSrcSurface->GetHeight() : 0; }
