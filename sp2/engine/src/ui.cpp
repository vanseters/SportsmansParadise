// Sunstorm "sinterface" library: the bitmap-based window system the menus
// are built from (SWindow, SScreen, SDialog, SButton, SMultiImage,
// STextCtrl, SEditBox, SToolTipCtrl and friends). Behaviour follows the
// original library: widget images are packed into a shared source DC
// (m_pSourceDC) and blitted from there; notifications reach the parent as
// WM_NOTIFY with NM_SETFOCUS on press and NM_CLICK on release.
#include <string.h>
#include <ctype.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "SResourceTypes.h"
#include "SResourceFactory.h"
#include "SResourceVisitor.h"
#include "SDC.h"
#include "SWindow.h"
#include "SScreen.h"
#include "SDialog.h"
#include "SButton.h"
#include "SMultiImage.h"
#include "STextCtrl.h"
#include "SEditBox.h"
#include "SListBox.h"
#include "SComboBox.h"
#include "SAnimation.h"
#include "SToolTipCtrl.h"
#include "SFont.h"
#include "SDXDraw.h"
#include "ssound.h"
#include "platform.h"
#undef min
#undef max

#ifndef NM_CLICK
#define NM_CLICK ((UINT)-2)
#endif
#ifndef NM_SETFOCUS
#define NM_SETFOCUS ((UINT)-7)
#endif

static void ReadRect(CArchive& ar, CRect& r)
{
    int v[4];
    for (int i = 0; i < 4; i++) ar >> v[i];
    r.SetRect(v[0], v[1], v[2], v[3]);
}

static void WriteRect(CArchive& ar, const CRect& r)
{
    ar << (int)r.left << (int)r.top << (int)r.right << (int)r.bottom;
}

// ------------------------------------------------------------- SResourceVisitor
SResourceVisitor::SResourceVisitor() {}
SResourceVisitor::~SResourceVisitor() {}
int SResourceVisitor::ApplyToFileHandler(SFileHandler*) { return 0; }
int SResourceVisitor::ApplyToSSMLoader(SSMLoader*) { return 0; }
int SResourceVisitor::ApplyToMesh(SMesh*) { return 0; }
int SResourceVisitor::ApplyToWave(SWave*) { return 0; }
int SResourceVisitor::ApplyToModel(SModel*) { return 0; }
int SResourceVisitor::ApplyToFrame(SFrame*) { return 0; }

// ---------------------------------------------------------------------- SWindow
IMPLEMENT_SERIAL(SWindow, SResource, 1)

CRect rectDefault(0, 0, 640, 480);
SWindow* SWindow::m_pHilitedWindow = NULL;
SDC* SWindow::m_pSourceDC = NULL;
SDC* SWindow::m_pBgndDC = NULL;
CPoint SWindow::s_LastClick(0, 0);
SWindow* SWindow::m_pCaptureWindow = NULL;
SWindow* SWindow::m_pFocusWindow = NULL;

// Bottom of the current row while packing widget images into the source DC.
int SurfaceCurrentRowBottom = 0;

SWindow::SWindow()
{
    m_nCaretColor = 0;
    m_Style = 0;
    m_pParent = NULL;
    m_bCreated = FALSE;
    m_iID = 0;
    m_bOwnsAttachments = true;
    m_pChildList = new SWindowList;
    m_Rect.SetRect(0, 0, 0, 0);
    m_bPlayActivate = TRUE;
    m_lData = 0;
    m_bVisible = TRUE;
    m_bSuspended = false;
    m_bResourcesLoaded = false;
}

SWindow::SWindow(SWindow& w)
{
    m_iID = w.m_iID;
    m_Rect = w.m_Rect;
    m_Style = w.m_Style;
    m_Text = w.m_Text;
    m_bVisible = w.Visible();
    m_nCaretColor = w.GetCaretColor();
    m_pChildList = new SWindowList;
    m_bOwnsAttachments = false;
    m_pParent = NULL;
    SetParent(w.m_pParent);
    for (int i = 0; i < w.m_pAttachments->GetSize(); i++) m_pAttachments->Add((*w.m_pAttachments)[i]);
    m_bCreated = FALSE;
    m_bPlayActivate = TRUE;
    m_lData = 0;
    m_bVisible = TRUE;
    m_bSuspended = false;
    m_bResourcesLoaded = false;
}

SWindow::~SWindow()
{
    if (m_pChildList) {
        while (!m_pChildList->IsEmpty()) {
            SWindow* c = m_pChildList->GetHead();
            c->SetParent(NULL);
            delete c;
        }
    }
    delete m_pChildList;
    m_pChildList = NULL;
    FreeResources();
    if (m_pCaptureWindow == this) m_pCaptureWindow = NULL;
    if (m_pFocusWindow == this) m_pFocusWindow = NULL;
    if (m_pHilitedWindow == this) m_pHilitedWindow = NULL;
}

BOOL SWindow::Create(LPCTSTR, LPCTSTR lpszWindowName, DWORD dwStyle, const RECT& rect, SWindow* pParentWnd,
                     UINT nID, CCreateContext*)
{
    m_Style = dwStyle;
    m_Rect = rect;
    m_pParent = pParentWnd;
    m_Text = lpszWindowName;
    if (m_pParent) {
        CRect pr;
        m_pParent->GetWindowRect(pr);
        m_Rect.OffsetRect(pr.TopLeft());
        m_pParent->AddChild(this);
    }
    m_iID = nID;
    m_bCreated = TRUE;
    return TRUE;
}

void SWindow::OnMouseMove(UINT nFlags, CPoint point)
{
    SWindow* w = ChildWindowFromPoint(point, 0);
    if (w) w->SetHilite();
    if (m_pHilitedWindow && m_pHilitedWindow != this) m_pHilitedWindow->OnMouseMove(nFlags, point);
}

void SWindow::OnLButtonDown(UINT nFlags, CPoint point) { if (m_pParent) m_pParent->OnLButtonDown(nFlags, point); }
void SWindow::OnRButtonDown(UINT nFlags, CPoint point) { if (m_pParent) m_pParent->OnRButtonDown(nFlags, point); }
void SWindow::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (m_pParent) {
        m_pParent->OnLButtonUp(nFlags, point);
        m_pParent->SendMessage(WM_NOTIFY, m_iID, (LPARAM)(int)NM_CLICK);
    }
}
void SWindow::OnRButtonUp(UINT nFlags, CPoint point) { if (m_pParent) m_pParent->OnRButtonUp(nFlags, point); }
void SWindow::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags) { if (m_pParent) m_pParent->OnKeyDown(nChar, nRepCnt, nFlags); }
void SWindow::OnChar(UINT nChar, UINT nRepCnt, UINT nFlags) { if (m_pParent) m_pParent->OnChar(nChar, nRepCnt, nFlags); }
void SWindow::OnTimer(UINT nIDEvent) { if (m_pParent) m_pParent->OnTimer(nIDEvent); }
void SWindow::OnNotify(UINT id, UINT msgType) { if (m_pParent) m_pParent->OnNotify(id, msgType); }
void SWindow::OnActivate(UINT, BOOL) {}

SWindow* SWindow::ChildWindowFromPoint(CPoint point, UINT nFlags)
{
    if (!m_bVisible) return NULL;
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetTailPosition(); p;) {
            SWindow* c = m_pChildList->GetPrev(p);
            SWindow* hit = c->ChildWindowFromPoint(point, nFlags);
            if (hit) return hit;
        }
    }
    return m_Rect.PtInRect(point) ? this : NULL;
}

LRESULT SWindow::SendMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (!m_bVisible) return 0;
    CPoint pt((short)LOWORD(lParam), (short)HIWORD(lParam));
    switch (message) {
    case WM_MOUSEMOVE:
        if (m_pCaptureWindow) m_pCaptureWindow->OnMouseMove(wParam, pt);
        else OnMouseMove(wParam, pt);
        break;
    case WM_LBUTTONDOWN:
        s_LastClick = pt;
        if (m_pCaptureWindow) m_pCaptureWindow->OnLButtonDown(wParam, pt);
        else {
            SWindow* w = ChildWindowFromPoint(pt, 0);
            if (w && w->m_bVisible) { m_pFocusWindow = w; w->OnLButtonDown(wParam, pt); }
        }
        break;
    case WM_LBUTTONUP:
        if (m_pCaptureWindow) m_pCaptureWindow->OnLButtonUp(wParam, pt);
        else {
            SWindow* w = ChildWindowFromPoint(pt, 0);
            if (w && w->m_bVisible) w->OnLButtonUp(wParam, pt);
        }
        break;
    case WM_RBUTTONDOWN: {
        s_LastClick = pt;
        SWindow* w = ChildWindowFromPoint(pt, 0);
        if (w && w->m_bVisible) w->OnRButtonDown(wParam, pt);
        break;
    }
    case WM_RBUTTONUP: {
        SWindow* w = ChildWindowFromPoint(pt, 0);
        if (w && w->m_bVisible) w->OnRButtonUp(wParam, pt);
        break;
    }
    case WM_KEYDOWN:
        if (m_pFocusWindow) m_pFocusWindow->OnKeyDown(wParam, LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_CHAR:
        if (m_pFocusWindow) m_pFocusWindow->OnChar(wParam, LOWORD(lParam), HIWORD(lParam));
        break;
    case WM_ACTIVATE:
        OnActivate(LOWORD(wParam), HIWORD(wParam));
        break;
    case WM_NOTIFY:
        OnNotify(wParam, (UINT)lParam);
        break;
    case WM_TIMER:
        OnTimer(wParam);
        break;
    }
    return 0;
}

void SWindow::AddResource(SResource* r, BOOL resize)
{
    if (resize) {
        m_Rect.right = m_Rect.left + r->GetWidth();
        m_Rect.bottom = m_Rect.top + r->GetHeight();
    }
    m_pAttachments->Add(r);
}

void SWindow::AddChild(SWindow* child) { if (m_pChildList) m_pChildList->AddTail(child); }
void SWindow::DrawTitleBar(SDC*) {}
void SWindow::DrawBackground(SDC*) {}

Error SWindow::Render(SDC* dc)
{
    if (!m_bVisible || !dc) return 0;
    DrawBackground(dc);
    DrawTitleBar(dc);
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->Render(dc);
    }
    return 0;
}

Error SWindow::PostRender(SDC* dc)
{
    if (!m_bVisible || !m_pChildList) return 0;
    for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->PostRender(dc);
    return 0;
}

void SWindow::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        WriteRect(ar, m_Rect);
        ar << m_Style << m_Text << m_iID;
    } else {
        ReadRect(ar, m_Rect);
        ar >> m_Style >> m_Text >> m_iID;
        m_bCreated = TRUE;
    }
    if (m_pChildList) {
        m_pChildList->Serialize(ar);
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->m_pParent = this;
    }
    m_ResourceFileList.Serialize(ar);
}

SWindow* SWindow::GetParent() { return m_pParent; }

SWindow* SWindow::SetParent(SWindow* w)
{
    SWindow* old = m_pParent;
    if (m_pParent) {
        SWindowList* l = m_pParent->GetChildList();
        if (l) {
            POSITION p = l->Find(this);
            if (p) l->RemoveAt(p);
        }
    }
    if (w) w->AddChild(this);
    m_pParent = w;
    return old;
}

void SWindow::SetWindowRect(const CRect& r)
{
    CPoint delta = CPoint(r.left, r.top) - m_Rect.TopLeft();
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) {
            SWindow* c = m_pChildList->GetNext(p);
            CRect cr;
            c->GetWindowRect(cr);
            cr.OffsetRect(delta);
            c->SetWindowRect(cr);
        }
    }
    m_Rect = r;
}

void SWindow::AddResourceFile(CString fName) { m_ResourceFileList.AddTail(fName); }

// Sorts children tallest first, which packs the source DC more tightly.
void SWindow::ScanSortChildren()
{
    if (!m_pChildList || m_pChildList->IsEmpty()) return;
    SWindowList* sorted = new SWindowList;
    while (m_pChildList->GetCount() > 1) {
        POSITION best = NULL;
        int bestH = 0;
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) {
            POSITION cur = p;
            SWindow* c = m_pChildList->GetNext(p);
            CRect r;
            c->GetWindowRect(r);
            if (r.Height() > bestH || !best) { bestH = r.Height(); best = cur; }
        }
        sorted->AddTail(m_pChildList->GetAt(best));
        m_pChildList->RemoveAt(best);
    }
    sorted->AddTail(m_pChildList->GetHead());
    delete m_pChildList;
    m_pChildList = sorted;
}

// Packs this window's images (and its children's) into the source DC in
// rows, recording where each landed with SetSrcSDCRect.
BOOL SWindow::DrawResources(SDC* dc, CSize dcSize, CPoint& where)
{
    if (!dc) return TRUE;
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) {
            if (!m_pChildList->GetNext(p)->DrawResources(dc, dcSize, where)) return FALSE;
        }
    }
    int n = m_pAttachments->GetSize();
    for (int i = 0; i < n; i++) {
        SResource* r = (*m_pAttachments)[i];
        CRect rc(where.x, where.y, where.x + r->GetWidth(), where.y + r->GetHeight());
        if (rc.right < dcSize.cx) {
            if (SurfaceCurrentRowBottom <= rc.bottom) SurfaceCurrentRowBottom = rc.bottom;
        } else {
            rc = CRect(0, SurfaceCurrentRowBottom + 1, r->GetWidth(), SurfaceCurrentRowBottom + 1 + r->GetHeight());
            if (rc.bottom > dcSize.cy) return FALSE;
            SurfaceCurrentRowBottom = rc.bottom;
        }
        dc->Draw(&rc, r, NULL, 0);
        where.x = rc.right;
        where.y = rc.top;
        r->SetSrcSDCRect(rc);
    }
    return TRUE;
}

DWORD SWindow::GetStyle() { return m_Style; }
void SWindow::SetStyle(DWORD iStyle) { m_Style = iStyle; }

void SWindow::LoadResources(CString& pathPrefix, LPVOID lpVoid)
{
    if (m_bResourcesLoaded) return;
    for (POSITION p = m_ResourceFileList.GetHeadPosition(); p;) {
        CString file = m_ResourceFileList.GetNext(p);
        CString prefix = pathPrefix;
        if (!prefix.IsEmpty()) file = prefix + "\\" + file;
        int type = SSRSRC_DIB;
        if (file.Right(3) == "wav") type = SSRSRC_WAVE;
        SResourceFactory f;
        try {
            CString empty("");
            SResource* r = f.CreateResource(type, empty, file);
            m_pAttachments->Add(r);
        } catch (CFileException* e) {
            CString msg;
            msg.Format("Unable to load resource %s", (LPCTSTR)e->m_strFileName);
            AfxMessageBox(msg);
            e->Delete();
        }
    }
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->LoadResources(pathPrefix, lpVoid);
    }
    m_bResourcesLoaded = true;
}

void SWindow::SetFocus() { m_pFocusWindow = this; }
void SWindow::SetHilite() { m_pHilitedWindow = this; }

SWindow* SWindow::GetChildWithID(int id)
{
    if (!m_pChildList) return NULL;
    for (POSITION p = m_pChildList->GetHeadPosition(); p;) {
        SWindow* c = m_pChildList->GetNext(p);
        if (c->GetDlgCtrlID() == id) return c;
    }
    return NULL;
}

void SWindow::BringWindowToTop()
{
    if (!m_pParent || !m_pChildList) return;
    SWindowList* l = m_pParent->GetChildList();
    if (!l) return;
    POSITION p = l->Find(this);
    if (p) { l->RemoveAt(p); l->AddTail(this); }
}

void SWindow::FreeResources()
{
    if (m_bOwnsAttachments) {
        for (int i = 0; i < m_pAttachments->GetSize(); i++) delete (*m_pAttachments)[i];
    }
    m_bResourcesLoaded = false;
    m_pAttachments->RemoveAll();
    SetParent(NULL);
}

void SWindow::SetBackgroundDC(SDC* dc) { m_pBgndDC = dc; }

SResource* SWindow::Duplicate(SResource* pExisting)
{
    SWindow* w = NULL;
    if (!pExisting) w = new SWindow;
    else if (pExisting->IsKindOf(RUNTIME_CLASS(SWindow))) w = (SWindow*)pExisting;
    if (!w) return NULL;
    SResource::Duplicate(w);
    w->m_Rect = m_Rect;
    w->m_Style = m_Style;
    w->m_Text = m_Text;
    w->m_bPlayActivate = m_bPlayActivate;
    w->m_iID = m_iID;
    w->m_lData = m_lData;
    for (POSITION p = m_ResourceFileList.GetHeadPosition(); p;) w->m_ResourceFileList.AddTail(m_ResourceFileList.GetNext(p));
    return w;
}

// ---------------------------------------------------------------------- SScreen
IMPLEMENT_SERIAL(SScreen, SWindow, 1)

SScreen::SScreen()
{
    m_iBgndImage = -1;
    m_iRolloverSound = -1;
    m_iPushdownSound = -1;
    m_pParentCWnd = NULL;
}

SScreen::~SScreen() { SScreen::FreeResources(); }

BOOL SScreen::Create(LPCTSTR, LPCTSTR, DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT, CCreateContext*)
{
    m_Style = dwStyle;
    m_Rect = rect;
    m_pParentCWnd = pParentWnd;
    return TRUE;
}

void SScreen::Serialize(CArchive& ar) { SWindow::Serialize(ar); }
int SScreen::Apply(SResourceVisitor* v) { return v->ApplyToScreen(this); }

void SScreen::DrawBackground(SDC* dc)
{
    if (m_iBgndImage >= 0) {
        CRect src;
        (*m_pAttachments)[m_iBgndImage]->GetSrcSDCRect(&src);
        if (m_pBgndDC) dc->Blt(&m_Rect, (*m_pAttachments)[m_iBgndImage], m_pBgndDC, 0);
        else dc->Draw(&m_Rect, (*m_pAttachments)[m_iBgndImage], NULL, 0);
    } else {
        SWindow::DrawBackground(dc);
    }
}

BOOL SScreen::CreateSrcSurface(SDC* dc) { m_pSourceDC = dc; return TRUE; }

BOOL SScreen::DrawResources(SDC* dc, CSize dcSize, CPoint& where)
{
    SurfaceCurrentRowBottom = 0;
    for (POSITION p = m_pChildList->GetHeadPosition(); p;) {
        if (!m_pChildList->GetNext(p)->DrawResources(dc, dcSize, where)) {
            TRACE("SScreen::DrawResources: source surface is full\n");
            return TRUE;
        }
    }
    if (m_iBgndImage >= 0) (*m_pAttachments)[m_iBgndImage]->SetSrcSDCRect(m_Rect);
    return TRUE;
}

SResource* SScreen::GetBackgroundImage()
{
    return m_iBgndImage >= 0 ? (*m_pAttachments)[m_iBgndImage] : NULL;
}

void SScreen::SetBackgroundImage(SResource* image)
{
    if (m_iBgndImage < 0) m_iBgndImage = 0;
    m_pAttachments->SetAtGrow(m_iBgndImage, image);
}

void SScreen::LoadResources(CString& pathPrefix, LPVOID lpVoid)
{
    SWindow::LoadResources(pathPrefix, lpVoid);
    m_iBgndImage = m_pAttachments->GetSize() > 0 ? 0 : -1;
    if (m_pAttachments->GetSize() > 2) {
        m_iRolloverSound = 2;
        m_iPushdownSound = 1;
    }
}

void SScreen::OnNotify(UINT nID, UINT msgType)
{
    if (m_iPushdownSound >= 0 && msgType == NM_SETFOCUS) {
        SWindow* w = GetChildWithID(nID);
        if (w && w->PlayActivate() && m_pAttachments->GetSize() > 1 && m_pAttachments->GetAt(1))
            ((SDXSoundBuffer*)(void*)m_pAttachments->GetAt(1))->Play(0);
    }
    SWindow::OnNotify(nID, msgType);
}

void SScreen::SetHilite() { SWindow::SetHilite(); }

void SScreen::PlayRollover()
{
    if (m_iRolloverSound >= 0 && m_pAttachments->GetSize() > 2 && m_pAttachments->GetAt(2))
        ((SDXSoundBuffer*)(void*)m_pAttachments->GetAt(2))->Play(0);
}

// The click and focus sounds live in attachment slots 1 and 2.
void SScreen::SetSounds(SDXSoundBuffer* click, SDXSoundBuffer* infocus)
{
    m_iRolloverSound = 2;
    m_iPushdownSound = 1;
    m_pAttachments->SetAtGrow(1, (SResource*)(void*)click);
    m_pAttachments->SetAtGrow(2, (SResource*)(void*)infocus);
}

void SScreen::FreeResources()
{
    if (m_iPushdownSound != -1) {
        if (m_iPushdownSound < m_pAttachments->GetSize()) m_pAttachments->SetAt(m_iPushdownSound, NULL);
        m_iPushdownSound = -1;
    }
    if (m_iRolloverSound != -1) {
        if (m_iRolloverSound < m_pAttachments->GetSize()) m_pAttachments->SetAt(m_iRolloverSound, NULL);
        m_iRolloverSound = -1;
    }
    SWindow::FreeResources();
}

// ---------------------------------------------------------------------- SDialog
IMPLEMENT_SERIAL(SDialog, SScreen, 1)

SDialog::SDialog() : m_DrawingOffset(0, 0)
{
    m_iResult = 0;
    m_bEnd = FALSE;
    m_CallBack = NULL;
    m_pMyOldSDC = NULL;
    m_pMySDC = NULL;
    m_pDlgBgndDC = NULL;
}

SDialog::~SDialog()
{
    m_pSourceDC = m_pMyOldSDC;
    delete m_pMySDC;
    m_pMySDC = NULL;
}

void SDialog::DrawBackground(SDC* dc)
{
    if (m_pAttachments->GetSize() > 0) {
        SResource* bg = (*m_pAttachments)[0];
        if (m_pDlgBgndDC) {
            CRect r(0, 0, bg->GetWidth(), bg->GetHeight());
            bg->SetSrcSDCRect(r);
            dc->Blt(&m_Rect, bg, m_pDlgBgndDC, 0);
        } else {
            dc->Draw(&m_Rect, bg, NULL, 0);
        }
    } else {
        SWindow::DrawBackground(dc);
    }
}

BOOL SDialog::InternalMessage(UINT msg)
{
    static const UINT msgs[] = {WM_SETFOCUS, WM_CHAR, WM_KEYDOWN, WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_NOTIFY};
    for (int i = 0; i < 7; i++) if (msgs[i] == msg) return TRUE;
    return FALSE;
}

void SDialog::DoModalless(SDC*)
{
    CPoint where(0, 0);
    DrawResources(m_pMySDC, CSize(640, 480), where);
    m_pMyOldSDC = m_pSourceDC;
}

// Runs a local message loop: input goes to the dialog, everything is
// redrawn each pass, and the callback (which presents the frame) runs at
// most every couple of milliseconds.
int SDialog::DoModal(SDC* dc)
{
    CPoint where(0, 0);
    m_iResult = -1;
    m_bEnd = FALSE;
    DrawResources(m_pMySDC, CSize(640, 480), where);
    m_pMyOldSDC = m_pSourceDC;
    bool wasSuspended = false;
    if (m_pParent) {
        wasSuspended = m_pParent->Suspended();
        m_pParent->Suspended() = true;
    }
    static DWORD dwTime = 0;
    while (!m_bEnd) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE)) {
            if (!GetMessage(&msg, NULL, 0, 0)) break;
            TranslateMessage(&msg);
            if (InternalMessage(msg.message)) SendMessage(msg.message, msg.wParam, msg.lParam);
            else DispatchMessage(&msg);
            if (m_bEnd) break;
        }
        if (m_bEnd) break;
        m_pSourceDC = m_pMyOldSDC;
        if (m_pParent) m_pParent->Render(dc);
        m_pSourceDC = m_pMySDC;
        Render(dc);
        if (m_CallBack) {
            DWORD now = GetTickCount();
            if (now > dwTime + 1) {
                m_CallBack(this, 0);
                dwTime = now;
            }
        }
        plat::sleep_ms(1);
    }
    m_pSourceDC = m_pMyOldSDC;
    m_pFocusWindow = NULL;
    if (m_pParent) m_pParent->Suspended() = wasSuspended;
    return m_iResult;
}

void SDialog::Serialize(CArchive& ar) { SScreen::Serialize(ar); }

void SDialog::OnNotify(UINT nID, UINT msgType)
{
    if (msgType == NM_CLICK && (nID == IDOK || nID == IDCANCEL)) EndDialog(nID);
    SScreen::OnNotify(nID, msgType);
}

void SDialog::OnKeyDown(UINT nChar, UINT, UINT)
{
    if (nChar == VK_RETURN) EndDialog(IDOK);
    else if (nChar == VK_ESCAPE) EndDialog(IDCANCEL);
}

void SDialog::EndDialog(int iResult) { m_bEnd = TRUE; m_iResult = iResult; }
int SDialog::Apply(SResourceVisitor* v) { return v->ApplyToDialog(this); }
void SDialog::SetDrawingOffset(CPoint p) { m_DrawingOffset = p; }

Error SDialog::Render(SDC* dc)
{
    SDC* old = m_pSourceDC;
    if (m_pMySDC) m_pSourceDC = m_pMySDC;
    SetWindowRect(m_Rect + m_DrawingOffset);
    SWindow::Render(dc);
    SetWindowRect(m_Rect - m_DrawingOffset);
    m_pSourceDC = old;
    return 0;
}

BOOL SDialog::SetBgndDC(SDC* dc)
{
    m_pDlgBgndDC = dc;
    if (m_pAttachments->GetSize() > 0) {
        CRect r = m_Rect - m_Rect.TopLeft();
        dc->Draw(&r, (*m_pAttachments)[0], NULL, 0);
    } else {
        DrawBackground(dc);
    }
    return TRUE;
}

SResource* SDialog::Duplicate(SResource* pExisting)
{
    SDialog* d = NULL;
    if (!pExisting) d = new SDialog;
    else if (pExisting->IsKindOf(RUNTIME_CLASS(SDialog))) d = (SDialog*)pExisting;
    if (d) SWindow::Duplicate(d);
    return d;
}

// ---------------------------------------------------------------------- SButton
IMPLEMENT_SERIAL(SButton, SWindow, 1)

#define BS_STATE_PUSHED 4
#define SBS_TOGGLE 2
#define SBS_RADIO 4

class SButtonOff : public SResourceVisitor {
public:
    SButtonOff(UINT group) : m_iGroup(group) {}
    UINT m_iGroup;
    virtual int ApplyToButton(SButton* b)
    {
        if (b->GetGroupID() == m_iGroup) b->SetPushed(FALSE);
        return 0;
    }
};

SButton::SButton()
{
    m_State = 0;
    m_iGroupID = 0;
    m_iNormalState = 0;
    m_iPushedState = 1;
    m_iHiliteState = 2;
    m_bHilitePlayed = FALSE;
}

SButton::SButton(SButton& b) : SWindow(b)
{
    m_iGroupID = b.m_iGroupID;
    m_iHiliteState = b.m_iHiliteState;
    m_iNormalState = b.m_iNormalState;
    m_iPushedState = b.m_iPushedState;
    m_State = 0;
    m_bHilitePlayed = FALSE;
}

SButton::~SButton() {}

BOOL SButton::Create(LPCSTR lpszCaption, DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID)
{
    return SWindow::Create(NULL, lpszCaption, dwStyle, rect, pParentWnd, nID, NULL);
}

Error SButton::Render(SDC* dc)
{
    if (!m_bVisible) return 0;
    if (m_pHilitedWindow != this && m_Style == 0) {
        m_State &= ~BS_STATE_PUSHED;
        m_bHilitePlayed = FALSE;
    } else if (m_pHilitedWindow != this) {
        m_bHilitePlayed = FALSE;
    }
    CRect r = m_Rect;
    int idx = m_iNormalState;
    if (m_State & BS_STATE_PUSHED) idx = m_iPushedState;
    else if (m_pHilitedWindow == this) idx = m_iHiliteState;
    int n = m_pAttachments->GetSize();
    if (n > 0) {
        SResource* res = (*m_pAttachments)[idx < n ? idx : 0];
        if (m_pSourceDC) dc->Blt(&r, res, m_pSourceDC, 0);
        else dc->Draw(&r, res, NULL, 0);
    } else {
        DrawBackground(dc);
        CString t = m_Text;
        if (idx == 1) t += " (pushed)";
        if (idx == 2) t += " (hilite)";
        dc->TextOut(r.left + 3, r.top + 3, t, t.GetLength());
    }
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->Render(dc);
    }
    return 0;
}

void SButton::TurnOffRadioGroup()
{
    SWindowList* l = m_pParent ? m_pParent->GetChildList() : NULL;
    SButtonOff off(m_iGroupID);
    if (!l) return;
    for (POSITION p = l->GetHeadPosition(); p;) {
        SWindow* w = l->GetNext(p);
        if (w != this) w->Apply(&off);
    }
}

void SButton::OnLButtonDown(UINT, CPoint point)
{
    if ((m_Style & SBS_TOGGLE) && (m_State & BS_STATE_PUSHED)) {
        m_State &= ~BS_STATE_PUSHED;
    } else {
        m_State |= BS_STATE_PUSHED;
        if (m_pParent) m_pParent->SendMessage(WM_NOTIFY, m_iID, (LPARAM)(int)NM_SETFOCUS);
    }
    if (m_Style & SBS_RADIO) TurnOffRadioGroup();
    s_LastClick.x = point.x - m_Rect.left;
    s_LastClick.y = point.y - m_Rect.top;
}

void SButton::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (!(m_Style & SBS_TOGGLE) && !(m_Style & SBS_RADIO)) m_State &= ~BS_STATE_PUSHED;
    SWindow::OnLButtonUp(nFlags, point);
}

void SButton::Serialize(CArchive& ar)
{
    SWindow::Serialize(ar);
    if (ar.IsStoring()) ar << m_iGroupID;
    else ar >> m_iGroupID;
}

int SButton::Apply(SResourceVisitor* v) { return v->ApplyToButton(this); }

void SButton::SetPushed(BOOL pushed)
{
    if (pushed) m_State |= BS_STATE_PUSHED;
    else m_State &= ~BS_STATE_PUSHED;
}

void SButton::SetHilite()
{
    if (!m_bHilitePlayed && m_pParent &&
        (m_pParent->IsKindOf(RUNTIME_CLASS(SScreen)) || m_pParent->IsKindOf(RUNTIME_CLASS(SDialog)))) {
        ((SScreen*)GetParent())->PlayRollover();
        m_bHilitePlayed = TRUE;
    }
    SWindow::SetHilite();
}

SResource* SButton::Duplicate(SResource* pExisting)
{
    SButton* b = NULL;
    if (!pExisting) b = new SButton;
    else if (pExisting->IsKindOf(RUNTIME_CLASS(SButton))) b = (SButton*)pExisting;
    if (!b) return NULL;
    SWindow::Duplicate(b);
    b->m_State = m_State;
    b->m_iGroupID = m_iGroupID;
    b->m_iNormalState = m_iNormalState;
    b->m_iPushedState = m_iPushedState;
    b->m_iHiliteState = m_iHiliteState;
    b->m_bHilitePlayed = m_bHilitePlayed;
    return b;
}

// ------------------------------------------------------------------ SMultiImage
IMPLEMENT_SERIAL(SMultiImage, SWindow, 1)

SMultiImage::SMultiImage() : m_iCurrentFrame(-1) { m_sPathPrefix = ""; }
SMultiImage::~SMultiImage() {}

Error SMultiImage::Render(SDC* dc)
{
    if (!m_bVisible) return 0;
    CRect r = m_Rect;
    if (!dc || m_pAttachments->GetSize() <= 0) return SWindow::Render(dc);
    if (m_pSourceDC) dc->Blt(&r, (*m_pAttachments)[0], m_pSourceDC, 0);
    else dc->Draw(&r, (*m_pAttachments)[0], NULL, 0);
    if (m_pChildList) {
        for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->Render(dc);
    }
    return 0;
}

// Frames are loaded on demand from the window's file list; the new image
// takes the old one's place in the source DC.
void SMultiImage::SetFrame(int frameID)
{
    if (frameID == m_iCurrentFrame) return;
    SResource* old = m_pAttachments->GetSize() > 0 ? (*m_pAttachments)[0] : NULL;
    bool redraw = old && m_pSourceDC;
    CRect src(0, 0, 0, 0);
    if (redraw) old->GetSrcSDCRect(&src);
    m_iCurrentFrame = frameID;
    if (m_iCurrentFrame < 0 || m_ResourceFileList.GetCount() == 0) return;
    POSITION pos = m_ResourceFileList.FindIndex(m_iCurrentFrame);
    if (!pos) return;
    CString file = m_ResourceFileList.GetAt(pos);
    if (!m_sPathPrefix.IsEmpty()) file = m_sPathPrefix + "\\" + file;
    try {
        SResourceFactory f;
        delete old;
        CString empty("");
        SResource* r = f.CreateResource(SSRSRC_DIB, empty, file);
        m_pAttachments->SetAtGrow(0, r);
        if (redraw) {
            m_pSourceDC->Draw(&src, r, NULL, 0);
            r->SetSrcSDCRect(src);
        }
    } catch (CFileException* e) {
        CString msg;
        msg.Format("Unable to load %s", (LPCTSTR)e->m_strFileName);
        AfxMessageBox(msg);
        e->Delete();
    }
}

int SMultiImage::GetFrame() { return m_iCurrentFrame; }
int SMultiImage::GetNumberOfFrames() { return m_ResourceFileList.GetCount(); }

void SMultiImage::LoadResources(CString& path, LPVOID lpVoid)
{
    m_sPathPrefix = "";
    m_sPathPrefix += path;
    SetFrame(0);
    for (POSITION p = m_pChildList->GetHeadPosition(); p;) m_pChildList->GetNext(p)->LoadResources(path, lpVoid);
}

void SMultiImage::LoadAllImages(CString& pathPrefix, void*)
{
    for (POSITION p = m_ResourceFileList.GetHeadPosition(); p;) {
        CString file = m_ResourceFileList.GetNext(p);
        if (!pathPrefix.IsEmpty()) file = pathPrefix + "\\" + file;
        try {
            SResourceFactory f;
            CString empty("");
            m_pAttachments->Add(f.CreateResource(SSRSRC_DIB, empty, file));
        } catch (CFileException* e) { e->Delete(); }
    }
}

int SMultiImage::Apply(SResourceVisitor* v) { return v->ApplyToMultiImage(this); }

// -------------------------------------------------------------------- STextCtrl
IMPLEMENT_SERIAL(STextCtrl, SWindow, 1)

STextCtrl::STextCtrl() : m_pTextSurface(NULL), m_bDirty(true) {}
STextCtrl::~STextCtrl() { delete m_pTextSurface; }

BOOL STextCtrl::Create(LPCTSTR lpszText, DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID)
{
    return SWindow::Create(NULL, lpszText, dwStyle, rect, pParentWnd, nID, NULL);
}

static UINT TextFormat(DWORD style)
{
    UINT f = 0;
    if (style & 1) f = DT_CENTER;
    if (style & 2) f = DT_RIGHT;
    if ((style & 0xc) == 0) f |= DT_WORDBREAK;
    if (style & SS_VCENTER) f |= DT_VCENTER;
    return f;
}

Error STextCtrl::Render(SDC* dc)
{
    if (dc->CurrentSFont() && dc->GetSurface()) {
        if (m_bDirty) UpdateSurface(dc);
        if (!m_bDirty && m_pTextSurface) dc->Blt(m_pTextSurface, m_Rect.TopLeft());
    } else {
        dc->DrawText(m_Text, m_Rect, TextFormat(m_Style));
    }
    return 0;
}

void STextCtrl::SetWindowText(LPCTSTR lpszString)
{
    SWindow::SetWindowText(lpszString);
    m_bDirty = true;
}

// Renders the text once and keeps a copy, so later frames only blit it.
void STextCtrl::UpdateSurface(SDC* dc)
{
    if (!dc->CurrentSFont()) { m_bDirty = false; return; }
    bool recreate = !m_pTextSurface || m_pTextSurface->GetWidth() != m_Rect.Width() ||
                    m_pTextSurface->GetHeight() != m_Rect.Height();
    if (recreate) {
        delete m_pTextSurface;
        m_pTextSurface = new SDXSurface(CString("STextCtrl"));
        SDXSurface* fs = dc->CurrentSFont()->GetDataSurface();
        m_pTextSurface->CreateOffscreen(fs ? fs->GetDXDraw() : NULL, m_Rect.Width(), m_Rect.Height(), DDSCAPS_SYSTEMMEMORY, NULL, FALSE);
        m_pTextSurface->SetTransparentColor(RGB(255, 0, 255));
    }
    dc->DrawText(m_Text, m_Rect, TextFormat(m_Style));
    CRect r(0, 0, m_Rect.Width(), m_Rect.Height());
    m_pTextSurface->Blt(dc->GetSurface(), &r, &m_Rect, TRUE, FALSE, FALSE);
    m_bDirty = false;
}

void STextCtrl::Serialize(CArchive& ar) { SWindow::Serialize(ar); }
int STextCtrl::Apply(SResourceVisitor* v) { return v->ApplyToTextCtrl(this); }

// --------------------------------------------------------------------- SEditBox
IMPLEMENT_SERIAL(SEditBox, SWindow, 1)

class SCaret {
public:
    SCaret() : m_iIndex(1), m_bVisible(FALSE), m_dwTime(GetTickCount()) {}
    int m_iIndex;
    BOOL m_bVisible;
    DWORD m_dwTime;
    void Update()
    {
        DWORD now = GetTickCount();
        if (now > m_dwTime + GetCaretBlinkTime()) {
            m_bVisible = !m_bVisible;
            m_dwTime = now;
        }
    }
};

SEditBox::SEditBox() : m_pCaret(new SCaret), m_iBeginSel(0), m_iEndSel(0), m_iMaxLen(0x7fffffff) {}
SEditBox::~SEditBox() { delete m_pCaret; }

BOOL SEditBox::Create(DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID)
{
    return SWindow::Create(NULL, "", dwStyle, rect, pParentWnd, nID, NULL);
}

Error SEditBox::Render(SDC* dc)
{
    CRect r = m_Rect;
    dc->TextOut(r.left + 3, r.top + 3, m_Text, m_Text.GetLength());
    m_pCaret->Update();
    if (m_pCaret->m_bVisible && m_pFocusWindow == this) {
        CBrush brush(GetCaretColor());
        CSize sz(0, 0);
        dc->GetTextExtent(m_Text.Left(m_pCaret->m_iIndex - 1), sz);
        int x = r.left + sz.cx + 3;
        CRect cr(x, r.top + 4, x + 1, r.bottom - 4);
        dc->FrameRect(&cr, &brush);
    }
    if (m_iBeginSel != m_iEndSel) {
        CSize a(0, 0), b(0, 0);
        if (dc->GetTextExtent(m_Text.Left(m_iBeginSel), a)) {
            dc->GetTextExtent(m_Text.Left(m_iEndSel), b);
            CRect sr(m_Rect.left + a.cx, m_Rect.top + 3, m_Rect.left + b.cx, m_Rect.bottom - 3);
            dc->InvertRect(&sr);
        }
    }
    return 0;
}

void SEditBox::SetCursorIndex(int n)
{
    if (n < 0) n = 0;
    else if (n > m_Text.GetLength() + 1) n = m_Text.GetLength() + 1;
    m_pCaret->m_iIndex = n;
}

int SEditBox::GetCursorIndex() { return m_pCaret->m_iIndex; }

void SEditBox::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
    switch (nChar) {
    case VK_BACK: {
        int before = m_pCaret->m_iIndex;
        m_pCaret->m_iIndex--;
        if (m_pCaret->m_iIndex < 1) m_pCaret->m_iIndex = 1;
        if (before > 1 && m_Text.GetLength() > 0)
            m_Text = m_Text.Left(m_pCaret->m_iIndex - 1) + m_Text.Mid(m_pCaret->m_iIndex);
        break;
    }
    case VK_LEFT:
        m_pCaret->m_iIndex--;
        if (m_pCaret->m_iIndex < 1) m_pCaret->m_iIndex = 1;
        break;
    case VK_RIGHT:
        m_pCaret->m_iIndex++;
        if (m_pCaret->m_iIndex > m_Text.GetLength() + 1) m_pCaret->m_iIndex = m_Text.GetLength() + 1;
        break;
    }
    if (m_pParent) m_pParent->OnKeyDown(nChar, nRepCnt, nFlags);
}

void SEditBox::OnChar(UINT nChar, UINT, UINT)
{
    int len = m_Text.GetLength();
    if (!isprint((int)nChar) || len >= m_iMaxLen) return;
    if (m_pCaret->m_iIndex == len) m_Text += (char)nChar;
    else m_Text = m_Text.Left(m_pCaret->m_iIndex - 1) + CString((char)nChar, 1) + m_Text.Mid(m_pCaret->m_iIndex - 1);
    m_pCaret->m_iIndex++;
}

void SEditBox::OnMouseMove(UINT nFlags, CPoint point)
{
    SWindow::OnMouseMove(nFlags, point);
    if (m_pCaptureWindow == this) {
        m_iEndSel = CharFromPoint(point);
        m_pCaret->m_iIndex = m_iEndSel;
    }
}

// Fixed 6-pixel character cells, as in the original.
int SEditBox::CharFromPoint(CPoint p)
{
    int len = m_Text.GetLength();
    int x = p.x - m_Rect.left;
    int i = 0;
    if (x < 5) return 0;
    for (i = 0; i < len; i++) if (i * 6 > x) break;
    return i;
}

void SEditBox::OnLButtonDown(UINT, CPoint point)
{
    SetCapture();
    m_iBeginSel = CharFromPoint(point) + 1;
    m_pCaret->m_iIndex = m_iBeginSel;
    m_iEndSel = m_iBeginSel;
}

void SEditBox::OnLButtonUp(UINT, CPoint point)
{
    if (m_pCaptureWindow != this) return;
    ReleaseCapture();
    m_iEndSel = CharFromPoint(point) + 1;
    m_pCaret->m_iIndex = m_iEndSel;
}

void SEditBox::Serialize(CArchive& ar) { SWindow::Serialize(ar); }
void SEditBox::DrawBackground(SDC*) {}
void SEditBox::LimitText(int nChars) { m_iMaxLen = nChars; }

void SEditBox::SetWindowText(LPCTSTR lpszString)
{
    SWindow::SetWindowText(lpszString);
    if (m_Text.IsEmpty()) m_pCaret->m_iIndex = 1;
    else if (m_pCaret->m_iIndex > m_Text.GetLength()) m_pCaret->m_iIndex = m_Text.GetLength();
}

int SEditBox::Apply(SResourceVisitor* v) { return v->ApplyToEditBox(this); }

// ---------------------------------------------------------------- SToolTipCtrl
struct STip {
    SWindow* m_pWnd;
    CString m_sText;
};
class STipList : public CList<STip*, STip*> {
public:
    STip* FindTip(SWindow* w)
    {
        for (POSITION p = GetHeadPosition(); p;) {
            STip* t = GetNext(p);
            if (t->m_pWnd == w) return t;
        }
        return NULL;
    }
};

SToolTipCtrl::SToolTipCtrl(COLORREF clrBackground)
{
    m_iRolloverTime = 0;
    m_pLastRollover = NULL;
    m_pTipList = new STipList;
    m_pBgndBrush = new CBrush(clrBackground);
}

SToolTipCtrl::~SToolTipCtrl()
{
    while (!m_pTipList->IsEmpty()) delete m_pTipList->RemoveHead();
    delete m_pTipList;
    delete m_pBgndBrush;
}

BOOL SToolTipCtrl::Create(SWindow* pParentWnd, DWORD dwStyle)
{
    CRect r(0, 0, 0, 0);
    return SWindow::Create(NULL, NULL, dwStyle, r, pParentWnd, 0, NULL);
}

Error SToolTipCtrl::PostRender(SDC* dc)
{
    STip* tip = m_pTipList->FindTip(m_pHilitedWindow);
    if (!tip) { m_pLastRollover = NULL; return 0; }
    DWORD now = GetTickCount();
    if (m_pLastRollover != tip->m_pWnd) {
        m_iRolloverTime = now;
        m_pLastRollover = tip->m_pWnd;
    }
    if (now > m_iRolloverTime + 500) {
        CRect wr, r;
        CSize sz(0, 0);
        tip->m_pWnd->GetWindowRect(wr);
        dc->GetTextExtent(tip->m_sText, sz);
        r.SetRect(wr.right - sz.cx, wr.bottom, wr.right + 4, wr.bottom + sz.cy + 2);
        if (r.bottom >= 480) {
            r.top = 480 - sz.cy - 1;
            r.bottom = 479;
        }
        if (m_pBgndBrush) dc->Rectangle(&r, m_pBgndBrush);
        dc->SetTextAlign(0);
        dc->TextOut(r.left + 2, r.top + 2, tip->m_sText, tip->m_sText.GetLength());
    }
    return 0;
}

void SToolTipCtrl::SetBackgroundColor(COLORREF clrBackground) { SetBackgroundBrush(new CBrush(clrBackground)); }
void SToolTipCtrl::SetBackgroundBrush(CBrush* b) { delete m_pBgndBrush; m_pBgndBrush = b; }

BOOL SToolTipCtrl::AddTool(SWindow* pWnd, LPCTSTR lpszText, LPCRECT, UINT)
{
    STip* t = new STip;
    t->m_pWnd = pWnd;
    t->m_sText = lpszText;
    m_pTipList->AddTail(t);
    return TRUE;
}

BOOL SToolTipCtrl::RemoveTool(SWindow* pWnd)
{
    for (POSITION p = m_pTipList->GetHeadPosition(); p;) {
        POSITION cur = p;
        STip* t = m_pTipList->GetNext(p);
        if (t->m_pWnd == pWnd) { delete t; m_pTipList->RemoveAt(cur); return TRUE; }
    }
    return FALSE;
}

// ------------------------------------------------- SListBox, SComboBox, SAnimation
// Not used by any Sportsman's Paradise 2 screen; kept so the catalog loads.
IMPLEMENT_SERIAL(SListBox, SWindow, 1)
SListBox::SListBox() : m_iCurSel(-1) {}
SListBox::~SListBox() {}
void SListBox::ResetContent() { m_Array.RemoveAll(); m_iCurSel = -1; }
int SListBox::Apply(SResourceVisitor* v) { return v->ApplyToListBox(this); }
BOOL SListBox::Create(DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID) { return SWindow::Create(NULL, "", dwStyle, rect, pParentWnd, nID, NULL); }
Error SListBox::Render(SDC* dc)
{
    for (int i = 0; i < m_Array.GetSize(); i++) dc->TextOut(m_Rect.left + 2, m_Rect.top + 2 + i * 12, m_Array[i], m_Array[i].GetLength());
    return 0;
}
int SListBox::SetCurSel(int s) { int o = m_iCurSel; m_iCurSel = s; return o; }
int SListBox::GetCurSel() { return m_iCurSel; }
void SListBox::Serialize(CArchive& ar) { SWindow::Serialize(ar); m_Array.Serialize(ar); }

IMPLEMENT_SERIAL(SComboBox, SWindow, 1)
SComboBox::SComboBox() : m_pListBox(new SListBox), m_pEditBox(new SEditBox), m_bDropState(FALSE) {}
SComboBox::~SComboBox() { delete m_pListBox; delete m_pEditBox; }
SWindow* SComboBox::ChildWindowFromPoint(CPoint point, UINT nFlags) { return SWindow::ChildWindowFromPoint(point, nFlags); }
int SComboBox::Apply(SResourceVisitor* v) { return v->ApplyToComboBox(this); }
int SComboBox::AddString(LPCTSTR s) { return m_pListBox->AddString(s); }
Error SComboBox::Render(SDC* dc) { m_pEditBox->Render(dc); if (m_bDropState) m_pListBox->Render(dc); return 0; }
BOOL SComboBox::Create(DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID) { return SWindow::Create(NULL, "", dwStyle, rect, pParentWnd, nID, NULL); }
int SComboBox::GetCount() { return m_pListBox->GetCount(); }
void SComboBox::ResetContent() { m_pListBox->ResetContent(); }
int SComboBox::SetCurSel(int s)
{
    int o = m_pListBox->SetCurSel(s);
    if (s >= 0 && s < m_pListBox->GetCount()) { CString t; m_pListBox->GetText(s, t); m_pEditBox->SetWindowText(t); }
    return o;
}
int SComboBox::GetCurSel() { return m_pListBox->GetCurSel(); }
void SComboBox::GetWindowText(CString& s) { m_pEditBox->GetWindowText(s); }
void SComboBox::SetWindowText(LPCTSTR s) { m_pEditBox->SetWindowText(s); }
void SComboBox::Serialize(CArchive& ar) { SWindow::Serialize(ar); }
void SComboBox::SetWindowRect(const CRect& r) { SWindow::SetWindowRect(r); m_pEditBox->SetWindowRect(r); }
void SComboBox::OnKeyDown(UINT c, UINT n, UINT f) { m_pEditBox->OnKeyDown(c, n, f); }
void SComboBox::OnChar(UINT c, UINT n, UINT f) { m_pEditBox->OnChar(c, n, f); }
void SComboBox::OnMouseMove(UINT f, CPoint p) { SWindow::OnMouseMove(f, p); }
void SComboBox::OnLButtonDown(UINT, CPoint) { m_bDropState = !m_bDropState; }
void SComboBox::OnLButtonUp(UINT f, CPoint p) { SWindow::OnLButtonUp(f, p); }

IMPLEMENT_SERIAL(SAnimation, SWindow, 1)
SAnimation::SAnimation() : m_iLastUpdate(0), m_iCurrentPosition(0), m_bLoop(TRUE), m_iTransparentColor(-1), m_iMillisecondsPerFrame(100) {}
SAnimation::~SAnimation() {}
void SAnimation::SetTransparentColorIndex(int i) { m_iTransparentColor = i; }
void SAnimation::Begin() { m_iCurrentPosition = 0; m_iLastUpdate = GetTickCount(); }
int SAnimation::Apply(SResourceVisitor* v) { return v->ApplyToAnimation(this); }
BOOL SAnimation::Create(DWORD dwStyle, const RECT& rect, SWindow* pParentWnd, UINT nID) { return SWindow::Create(NULL, "", dwStyle, rect, pParentWnd, nID, NULL); }
Error SAnimation::Render(SDC* dc)
{
    int n = m_pAttachments->GetSize();
    if (!m_bVisible || n == 0) return 0;
    DWORD now = GetTickCount();
    if (now - m_iLastUpdate >= (DWORD)m_iMillisecondsPerFrame) {
        m_iLastUpdate = now;
        m_iCurrentPosition++;
        if (m_iCurrentPosition >= n) m_iCurrentPosition = m_bLoop ? 0 : n - 1;
    }
    CRect r = m_Rect;
    dc->Draw(&r, (*m_pAttachments)[m_iCurrentPosition], NULL, 0);
    return 0;
}
void SAnimation::Serialize(CArchive& ar)
{
    SWindow::Serialize(ar);
    if (ar.IsStoring()) ar << m_iMillisecondsPerFrame;
    else ar >> m_iMillisecondsPerFrame;
}
