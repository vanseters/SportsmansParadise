// DirectDraw-era 2D graphics of the Sunstorm engine: SDIB (Windows bitmaps),
// SDXSurface, SDXDraw, SDXPalette and SDXClipper. Surfaces are 32-bit XRGB
// buffers; whatever reaches the primary surface is shown through the
// platform layer.
#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "sdib.h"
#include "SDXDraw.h"
#include "../../compat/gdi.h"
#include "platform.h"
#undef min
#undef max

// ------------------------------------------------------------------------ SDIB
IMPLEMENT_SERIAL(SDIB, SResource, 1)

static int NumDIBColorEntries(LPBITMAPINFO pBmpInfo)
{
    BITMAPINFOHEADER* h = &pBmpInfo->bmiHeader;
    if (h->biClrUsed) return (int)h->biClrUsed;
    switch (h->biBitCount) {
    case 1: return 2;
    case 4: return 16;
    case 8: return 256;
    default: return 0;
    }
}

SDIB::SDIB()
{
    m_pBMI = NULL;
    m_pBits = NULL;
    m_bMyBits = TRUE;
    m_iTransparentColorIndex = -1;
    m_dwTransparentColor = (int)0xFFFFFFFF;
    Create(16, 16);
}

SDIB::~SDIB()
{
    if (m_pBMI) free(m_pBMI);
    if (m_bMyBits && m_pBits) free(m_pBits);
}

BOOL SDIB::Create(int width, int height)
{
    if (m_pBMI) free(m_pBMI);
    if (m_bMyBits && m_pBits) free(m_pBits);
    m_pBMI = (PBITMAPINFO)calloc(1, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    m_pBMI->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    m_pBMI->bmiHeader.biWidth = width;
    m_pBMI->bmiHeader.biHeight = height;
    m_pBMI->bmiHeader.biPlanes = 1;
    m_pBMI->bmiHeader.biBitCount = 8;
    m_pBMI->bmiHeader.biCompression = BI_RGB;
    m_pBMI->bmiHeader.biSizeImage = ((width + 3) & ~3) * height;
    m_pBMI->bmiHeader.biClrUsed = 256;
    RGBQUAD* pal = GetClrTabAddress();
    for (int i = 0; i < 256; i++) { pal[i].rgbRed = pal[i].rgbGreen = pal[i].rgbBlue = (BYTE)i; }
    m_pBits = (PBYTE)calloc(1, m_pBMI->bmiHeader.biSizeImage ? m_pBMI->bmiHeader.biSizeImage : 1);
    m_bMyBits = TRUE;
    return TRUE;
}

BOOL SDIB::Create(BITMAPINFO* pBMI, BYTE* pBits)
{
    if (m_pBMI) free(m_pBMI);
    if (m_bMyBits && m_pBits) free(m_pBits);
    int n = NumDIBColorEntries(pBMI);
    size_t sz = sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD);
    m_pBMI = (PBITMAPINFO)calloc(1, sz);
    memcpy(m_pBMI, pBMI, sizeof(BITMAPINFOHEADER) + n * sizeof(RGBQUAD));
    m_pBits = pBits;
    m_bMyBits = FALSE;
    return TRUE;
}

// Parses a BMP image held in memory. Accepts Windows (40-byte) and OS/2
// (12-byte) headers, 1/4/8/24/32-bit, uncompressed or RLE8.
static bool ParseBMP(const uint8_t* d, size_t n, PBITMAPINFO& bmi, PBYTE& bits)
{
    if (n < 26 || d[0] != 'B' || d[1] != 'M') return false;
    uint32_t off = d[10] | (d[11] << 8) | (d[12] << 16) | ((uint32_t)d[13] << 24);
    uint32_t hsz = d[14] | (d[15] << 8) | (d[16] << 16) | ((uint32_t)d[17] << 24);
    BITMAPINFOHEADER h;
    memset(&h, 0, sizeof(h));
    const uint8_t* pal = NULL;
    int palStride = 4;
    if (hsz == 12) {
        h.biSize = 40;
        h.biWidth = d[18] | (d[19] << 8);
        h.biHeight = d[20] | (d[21] << 8);
        h.biPlanes = 1;
        h.biBitCount = d[24] | (d[25] << 8);
        pal = d + 26; palStride = 3;
    } else {
        if (n < 14 + 40) return false;
        memcpy(&h, d + 14, 40);
        h.biSize = 40;
        pal = d + 14 + hsz;
    }
    int ncol = h.biClrUsed ? (int)h.biClrUsed : (h.biBitCount <= 8 ? (1 << h.biBitCount) : 0);
    if (ncol > 256) ncol = 256;
    bmi = (PBITMAPINFO)calloc(1, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    bmi->bmiHeader = h;
    for (int i = 0; i < ncol && pal + i * palStride + 3 <= d + n; i++) {
        bmi->bmiColors[i].rgbBlue = pal[i * palStride];
        bmi->bmiColors[i].rgbGreen = pal[i * palStride + 1];
        bmi->bmiColors[i].rgbRed = pal[i * palStride + 2];
    }
    int w = h.biWidth, hh = h.biHeight < 0 ? -h.biHeight : h.biHeight;
    int stride = ((w * h.biBitCount + 31) / 32) * 4;
    size_t need = (size_t)stride * hh;
    bits = (PBYTE)calloc(1, need ? need : 1);
    if (h.biCompression == BI_RLE8 && h.biBitCount == 8) {
        // Decode into bottom-up rows.
        const uint8_t* s = d + off;
        const uint8_t* e = d + n;
        int x = 0, y = 0;
        while (s + 1 < e && y < hh) {
            int c = *s++, v = *s++;
            if (c) { for (int i = 0; i < c; i++, x++) if (x < w) bits[y * stride + x] = (BYTE)v; }
            else if (v == 0) { x = 0; y++; }
            else if (v == 1) break;
            else if (v == 2) { if (s + 1 >= e) break; x += *s++; y += *s++; }
            else { for (int i = 0; i < v && s < e; i++, x++) { BYTE p = *s++; if (x < w) bits[y * stride + x] = p; } if (v & 1) s++; }
        }
        bmi->bmiHeader.biCompression = BI_RGB;
    } else {
        size_t avail = off < n ? n - off : 0;
        memcpy(bits, d + off, std::min(need, avail));
    }
    bmi->bmiHeader.biSizeImage = (DWORD)need;
    if (ncol) bmi->bmiHeader.biClrUsed = ncol;
    return true;
}

BOOL SDIB::Load(CFile* fp)
{
    DWORD start = (DWORD)fp->GetPosition();
    DWORD len = (DWORD)fp->GetLength() - start;
    std::vector<uint8_t> buf(len);
    if (fp->Read(buf.data(), len) != len) return FALSE;
    PBITMAPINFO bmi; PBYTE bits;
    if (!ParseBMP(buf.data(), buf.size(), bmi, bits)) {
        TRACE("[SDIB::Load] : Not a bitmap file\n");
        return FALSE;
    }
    if (m_pBMI) free(m_pBMI);
    if (m_bMyBits && m_pBits) free(m_pBits);
    m_pBMI = bmi; m_pBits = bits; m_bMyBits = TRUE;
    return TRUE;
}

BOOL SDIB::Load(CArchive& ar)
{
    // Reads a BMP stored inline in an archive: file header, info header,
    // a 256-entry colour table and the bits.
    BITMAPFILEHEADER fh;
    if (ar.Read(&fh, 14) != 14 || fh.bfType != 0x4d42) return FALSE;
    BITMAPINFOHEADER h;
    ar.Read(&h, 40);
    if (h.biSize != 40) AfxThrowArchiveException(CArchiveException::badSchema);
    PBITMAPINFO bmi = (PBITMAPINFO)calloc(1, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    bmi->bmiHeader = h;
    ar.Read(bmi->bmiColors, 256 * sizeof(RGBQUAD));
    DWORD n = fh.bfSize - fh.bfOffBits;
    PBYTE bits = (PBYTE)calloc(1, n ? n : 1);
    ar.Read(bits, n);
    if (m_pBMI) free(m_pBMI);
    if (m_bMyBits && m_pBits) free(m_pBits);
    m_pBMI = bmi; m_pBits = bits; m_bMyBits = TRUE;
    return TRUE;
}

BOOL SDIB::Load(UINT, HMODULE) { return FALSE; }

void SDIB::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) {
        BITMAPFILEHEADER fh;
        memset(&fh, 0, sizeof(fh));
        fh.bfType = 0x4d42;
        fh.bfOffBits = 14 + 40 + 1024;
        fh.bfSize = fh.bfOffBits + m_pBMI->bmiHeader.biSizeImage;
        ar.Write(&fh, 14);
        ar.Write(&m_pBMI->bmiHeader, 40);
        ar.Write(m_pBMI->bmiColors, 1024);
        ar.Write(m_pBits, m_pBMI->bmiHeader.biSizeImage);
    } else {
        Load(ar);
    }
}

int SDIB::Apply(SResourceVisitor*) { return 0; }
int SDIB::NumColorEntries() { return NumDIBColorEntries(m_pBMI); }

void* SDIB::GetPixelAddress(int x, int y)
{
    int bpp = m_pBMI->bmiHeader.biBitCount;
    int stride = ((DibWidth() * bpp + 31) / 32) * 4;
    int row = m_pBMI->bmiHeader.biHeight > 0 ? DibHeight() - 1 - y : y;
    return m_pBits + row * stride + x * bpp / 8;
}

void SDIB::Draw(HDC hdc, int x, int y, DWORD rop)
{
    StretchDIBits(hdc, x, y, DibWidth(), abs(DibHeight()), 0, 0, DibWidth(), abs(DibHeight()),
                  m_pBits, m_pBMI, DIB_RGB_COLORS, rop);
}

void SDIB::Draw(SDXSurface* pDDSurf, int x, int y, DWORD rop)
{
    HDC hdc;
    if (!pDDSurf->GetDC(&hdc)) return;
    Draw(hdc, x, y, rop);
    pDDSurf->ReleaseDC(hdc);
}

void SDIB::Blt(SDXSurface* pSurface, int x, int y) { Draw(pSurface, x, y, SRCCOPY); }

BOOL SDIB::WriteToSurface(LPVOID lpVoid)
{
    SDXSurface* s = (SDXSurface*)lpVoid;
    if (!s) return FALSE;
    Draw(s, 0, 0, SRCCOPY);
    return TRUE;
}

BOOL SDIB::MapColorsToPalette(CPalette*) { return TRUE; }

BOOL SDIB::GetPaletteEntries(int iStart, int iNum, RGBQUAD* p)
{
    memcpy(p, GetClrTabAddress() + iStart, iNum * sizeof(RGBQUAD));
    return TRUE;
}

BOOL SDIB::GetPaletteEntries(int iStart, int iNum, LPPALETTEENTRY p)
{
    RGBQUAD* c = GetClrTabAddress();
    for (int i = 0; i < iNum; i++) {
        p[i].peRed = c[iStart + i].rgbRed;
        p[i].peGreen = c[iStart + i].rgbGreen;
        p[i].peBlue = c[iStart + i].rgbBlue;
        p[i].peFlags = 0;
    }
    return TRUE;
}

COLORREF SDIB::GetTransparentColor()
{
    if (m_iTransparentColorIndex < 0) return (COLORREF)m_dwTransparentColor;
    RGBQUAD c = GetClrTabAddress()[m_iTransparentColorIndex];
    return RGB(c.rgbRed, c.rgbGreen, c.rgbBlue);
}
void SDIB::SetTransparentColor(COLORREF c) { m_dwTransparentColor = (int)c; }
int SDIB::GetTransparentColorIndex() { return m_iTransparentColorIndex; }
void SDIB::SetTransparentColorIndex(int i) { m_iTransparentColorIndex = i; }

static uint32_t DibPixel(SDIB* d, int x, int y)
{
    BITMAPINFO* bi = d->GetBitmapInfoAddress();
    int bpp = bi->bmiHeader.biBitCount;
    BYTE* p = (BYTE*)d->GetPixelAddress(x, y);
    switch (bpp) {
    case 8: { RGBQUAD c = bi->bmiColors[*p]; return (c.rgbRed << 16) | (c.rgbGreen << 8) | c.rgbBlue; }
    case 24: return (p[2] << 16) | (p[1] << 8) | p[0];
    case 32: return (p[2] << 16) | (p[1] << 8) | p[0];
    default: return 0;
    }
}

void SDIB::CopyBits(SDIB* pDest, int xd, int yd, int w, int h, int xs, int ys, COLORREF clrTrans)
{
    if (!pDest) return;
    int dbpp = pDest->GetBitmapInfoAddress()->bmiHeader.biBitCount;
    uint32_t key = gdi_rgb(clrTrans);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int sx = xs + x, sy = ys + y, dx = xd + x, dy = yd + y;
            if (sx < 0 || sy < 0 || sx >= DibWidth() || sy >= abs(DibHeight())) continue;
            if (dx < 0 || dy < 0 || dx >= pDest->GetWidth() || dy >= abs(pDest->GetHeight())) continue;
            if (dbpp == 8 && m_pBMI->bmiHeader.biBitCount == 8) {
                BYTE v = *(BYTE*)GetPixelAddress(sx, sy);
                if (clrTrans != 0xFFFFFFFF && (int)v == m_iTransparentColorIndex) continue;
                *(BYTE*)pDest->GetPixelAddress(dx, dy) = v;
                continue;
            }
            uint32_t c = DibPixel(this, sx, sy);
            if (clrTrans != 0xFFFFFFFF && c == key) continue;
            BYTE* d = (BYTE*)pDest->GetPixelAddress(dx, dy);
            if (dbpp >= 24) { d[0] = c & 0xFF; d[1] = (c >> 8) & 0xFF; d[2] = (c >> 16) & 0xFF; }
        }
    }
}

// ------------------------------------------------------------------- SDXSurface
IMPLEMENT_DYNAMIC(SDXSurface, CObject)
int SDXSurface::m_nNumSurfaces = 0;
DWORD SDXSurface::m_dwMemoryUsage = 0;

// Primary surface and its back buffer; frames reach the screen through them.
static SDXSurface* g_pPrimary = NULL;
static SDXSurface* g_pPrimaryBack = NULL;
static int g_screenW = 640, g_screenH = 480;

static void PresentSurface(SDXSurface* s)
{
    if (!s || !s->Obj() || !s->Obj()->pixels) return;
    plat::present(s->Obj()->pixels, s->Obj()->width, s->Obj()->height, s->Obj()->width);
}

static void PresentPrimary() { PresentSurface(g_pPrimary); }

SDXSurface::SDXSurface() { Initialize(); }
SDXSurface::SDXSurface(const CString& sName) { Initialize(); m_sName = sName; }
SDXSurface::~SDXSurface() { Cleanup(); }

void SDXSurface::Initialize()
{
    m_pSurface = NULL;
    m_pParent = NULL;
    m_pSDXDraw = NULL;
    memset(&m_SurfDesc, 0, sizeof(m_SurfDesc));
    m_bIsPrimary = FALSE;
    m_pResource = NULL;
    m_nWidth = m_nHeight = 0;
    m_dwTransColor = 0;
    m_nDestColorIndex = 0;
    m_bSrcColorKey = FALSE;
    m_bDestColorKey = FALSE;
    m_pSurfaceMem = NULL;
    m_bIsRestoring = FALSE;
    m_lErrorCode = 0;
    m_szErrorMsg[0] = 0;
    m_szFunction[0] = 0;
}

void SDXSurface::Cleanup()
{
    if (g_pPrimary == this) { g_pPrimary = NULL; gdi_set_window_target(NULL, NULL); }
    if (g_pPrimaryBack == this) g_pPrimaryBack = NULL;
    if (m_pSurface) {
        if (!m_pParent) {
            delete[] m_pSurface->pixels;
            m_nNumSurfaces--;
            m_dwMemoryUsage -= m_pSurface->width * m_pSurface->height * 4;
        }
        delete m_pSurface;
        m_pSurface = NULL;
    }
    m_pParent = NULL;
}

static DIRECTDRAWSURFACE4* NewSurface(int w, int h)
{
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    DIRECTDRAWSURFACE4* s = new DIRECTDRAWSURFACE4;
    s->width = w; s->height = h;
    s->pixels = new uint32_t[(size_t)w * h];
    memset(s->pixels, 0, (size_t)w * h * 4);
    SDXSurface::m_nNumSurfaces++;
    SDXSurface::m_dwMemoryUsage += w * h * 4;
    return s;
}

BOOL SDXSurface::Create(LPDDSURFDESC lpDesc, SDXDraw* pDraw, IUnknown FAR*)
{
    Cleanup();
    m_pSDXDraw = pDraw;
    int w = (lpDesc->dwFlags & DDSD_WIDTH) ? lpDesc->dwWidth : g_screenW;
    int h = (lpDesc->dwFlags & DDSD_HEIGHT) ? lpDesc->dwHeight : g_screenH;
    m_SurfDesc = *lpDesc;
    m_pSurface = NewSurface(w, h);
    m_nWidth = w; m_nHeight = h;
    return TRUE;
}

BOOL SDXSurface::Create(SResource* pResource, SDXDraw* pDraw, BOOL, IUnknown FAR*, BOOL)
{
    Cleanup();
    m_pSDXDraw = pDraw;
    m_pResource = pResource;
    int w = pResource->GetWidth(), h = abs(pResource->GetHeight());
    m_pSurface = NewSurface(w, h);
    m_nWidth = w; m_nHeight = h;
    pResource->WriteToSurface(this);
    return TRUE;
}

BOOL SDXSurface::CreatePrimarySurface(SDXDraw* pDraw, int nBuffers, DWORD)
{
    Cleanup();
    m_pSDXDraw = pDraw;
    m_bIsPrimary = TRUE;
    m_pSurface = NewSurface(g_screenW, g_screenH);
    m_nWidth = g_screenW; m_nHeight = g_screenH;
    m_SurfDesc.dwBackBufferCount = nBuffers;
    g_pPrimary = this;
    gdi_set_window_target(m_pSurface, PresentPrimary);
    return TRUE;
}

BOOL SDXSurface::CreateOffscreen(SDXDraw* pDraw, DWORD dwWidth, DWORD dwHeight, DWORD, SDXPalette*, BOOL)
{
    Cleanup();
    m_pSDXDraw = pDraw;
    if (!dwWidth) dwWidth = g_screenW;
    if (!dwHeight) dwHeight = g_screenH;
    m_pSurface = NewSurface(dwWidth, dwHeight);
    m_nWidth = dwWidth; m_nHeight = dwHeight;
    return TRUE;
}

BOOL SDXSurface::GetBackBuffer(SDXSurface* pSurface)
{
    if (!pSurface || !m_bIsPrimary) return FALSE;
    pSurface->Cleanup();
    pSurface->m_pSDXDraw = m_pSDXDraw;
    pSurface->m_pSurface = NewSurface(m_nWidth, m_nHeight);
    pSurface->m_nWidth = m_nWidth;
    pSurface->m_nHeight = m_nHeight;
    g_pPrimaryBack = pSurface;
    return TRUE;
}

BOOL SDXSurface::Flip()
{
    if (!m_bIsPrimary) return FALSE;
    if (g_pPrimaryBack && g_pPrimaryBack->m_pSurface) {
        // Show the back buffer; keep the primary in step so GDI reads match.
        memcpy(m_pSurface->pixels, g_pPrimaryBack->m_pSurface->pixels,
               (size_t)std::min(m_nWidth * m_nHeight, g_pPrimaryBack->m_nWidth * g_pPrimaryBack->m_nHeight) * 4);
    }
    PresentSurface(this);
    return TRUE;
}

BOOL SDXSurface::GetDC(HDC* hdc)
{
    if (!m_pSurface) return FALSE;
    *hdc = gdi_create_dc(m_pSurface);
    return TRUE;
}

BOOL SDXSurface::ReleaseDC(HDC hdc)
{
    gdi_delete_dc(hdc);
    if (m_bIsPrimary) PresentSurface(this);
    return TRUE;
}

BOOL SDXSurface::Restore(SDXDraw*) { return TRUE; }
BOOL SDXSurface::SetPalette(SDXPalette*) { return TRUE; }
BOOL SDXSurface::SetClipper(SDXClipper*) { return TRUE; }
BOOL SDXSurface::RemoveClipper(BOOL) { return TRUE; }

int SDXSurface::SurfaceWidth() { return m_pSurface ? m_pSurface->width : 0; }
int SDXSurface::SurfaceHeight() { return m_pSurface ? m_pSurface->height : 0; }
int SDXSurface::SurfacePitch() { return m_pSurface ? m_pSurface->width * 4 : 0; }

BOOL SDXSurface::Lock(LPDDSURFDESC pDesc)
{
    if (!m_pSurface) return FALSE;
    return m_pSurface->Lock(NULL, pDesc, 0, NULL) == DD_OK;
}

BOOL SDXSurface::Unlock()
{
    if (m_bIsPrimary) PresentSurface(this);
    return TRUE;
}

char* SDXSurface::GetLastErrorString() { return m_szErrorMsg; }

// A colour key of CLR_INVALID takes the colour of the top-left pixel, the
// way the original did through GetPixel on the surface DC.
BOOL SDXSurface::SetTransparentColor(COLORREF rgb)
{
    if (!m_pSurface) return FALSE;
    if (rgb == 0xFFFFFFFF) m_dwTransColor = m_pSurface->pixels[0] & 0xFFFFFF;
    else m_dwTransColor = gdi_rgb(rgb);
    m_bSrcColorKey = TRUE;
    return TRUE;
}

BOOL SDXSurface::ResetTransparentColor()
{
    m_bSrcColorKey = FALSE;
    m_dwTransColor = 0;
    return TRUE;
}

BOOL SDXSurface::Clear(CRect* pRect, int nColor)
{
    if (!m_pSurface) return FALSE;
    CRect r(0, 0, m_pSurface->width, m_pSurface->height);
    if (pRect) r.IntersectRect(&r, pRect);
    for (int y = r.top; y < r.bottom; y++) {
        uint32_t* p = m_pSurface->pixels + y * m_pSurface->width;
        for (int x = r.left; x < r.right; x++) p[x] = (uint32_t)nColor;
    }
    return TRUE;
}

BOOL SDXSurface::Blt(SDXSurface* pSrcSurf, CRect* pDstRect, CRect* pSrcRect, BOOL bUseColorKey,
                     BOOL bMirrorXY, BOOL bMirrorUD)
{
    if (!m_pSurface || !pSrcSurf || !pSrcSurf->m_pSurface) return FALSE;
    DIRECTDRAWSURFACE4* d = m_pSurface;
    DIRECTDRAWSURFACE4* s = pSrcSurf->m_pSurface;
    CRect sr = pSrcRect ? *pSrcRect : CRect(0, 0, s->width, s->height);
    CRect dr = pDstRect ? *pDstRect : CRect(0, 0, d->width, d->height);
    int sw = sr.Width(), sh = sr.Height(), dw = dr.Width(), dh = dr.Height();
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return FALSE;
    bool key = bUseColorKey && pSrcSurf->m_bSrcColorKey;
    uint32_t kc = pSrcSurf->m_dwTransColor & 0xFFFFFF;
    int x0 = std::max<int>(dr.left, 0), x1 = std::min<int>(dr.right, d->width);
    int y0 = std::max<int>(dr.top, 0), y1 = std::min<int>(dr.bottom, d->height);
    for (int y = y0; y < y1; y++) {
        int ry = y - dr.top;
        int syo = (int)((int64_t)ry * sh / dh);
        int sy = bMirrorUD ? sr.bottom - 1 - syo : sr.top + syo;
        if (sy < 0 || sy >= s->height) continue;
        const uint32_t* srow = s->pixels + (size_t)sy * s->width;
        uint32_t* drow = d->pixels + (size_t)y * d->width;
        if (dw == sw && !bMirrorXY && !key && dr.left >= 0 && sr.left >= 0 && sr.right <= s->width) {
            memcpy(drow + x0, srow + sr.left + (x0 - dr.left), (x1 - x0) * 4);
            continue;
        }
        for (int x = x0; x < x1; x++) {
            int rx = x - dr.left;
            int sxo = (int)((int64_t)rx * sw / dw);
            int sx = bMirrorXY ? sr.right - 1 - sxo : sr.left + sxo;
            if (sx < 0 || sx >= s->width) continue;
            uint32_t c = srow[sx];
            if (key && (c & 0xFFFFFF) == kc) continue;
            drow[x] = c;
        }
    }
    if (m_bIsPrimary) PresentSurface(this);
    return TRUE;
}

BOOL SDXSurface::TextOut(int x, int y, const CString& str, int len)
{
    HDC dc;
    if (!GetDC(&dc)) return FALSE;
    ::SetBkMode(dc, TRANSPARENT);
    ::TextOut(dc, x, y, str, len);
    ReleaseDC(dc);
    return TRUE;
}

// ---------------------------------------------------------------------- SDXDraw
IMPLEMENT_DYNAMIC(SDXDraw, CObject)

SDXDraw::SDXDraw()
{
    m_pDDObj = NULL;
    memset(&m_guidDevice, 0, sizeof(m_guidDevice));
    memset(&m_guidDriver, 0, sizeof(m_guidDriver));
    m_nMode = SDX_WINDOWED;
    m_hWnd = NULL;
    m_lErrorCode = 0;
    m_szErrorMsg[0] = 0;
    m_szFunction[0] = 0;
}

SDXDraw::~SDXDraw() { Cleanup(); }
BOOL SDXDraw::Initialize() { return TRUE; }

BOOL SDXDraw::Create(GUID id)
{
    if (!m_pDDObj) m_pDDObj = new DIRECTDRAW4;
    m_guidDriver = id;
    return TRUE;
}

BOOL SDXDraw::SetMode(int nMode, HWND hWnd)
{
    m_nMode = nMode;
    m_hWnd = hWnd;
    return TRUE;
}

BOOL SDXDraw::SetDisplayMode(DWORD dwWidth, DWORD dwHeight, DWORD, DWORD, DWORD)
{
    g_screenW = dwWidth;
    g_screenH = dwHeight;
    return TRUE;
}

void SDXDraw::Cleanup()
{
    delete m_pDDObj;
    m_pDDObj = NULL;
}

char* SDXDraw::GetLastErrorString() { return m_szErrorMsg; }
void SDXDraw::GetDDError(HRESULT, CString& sMsg) { sMsg = "DD_OK"; }

// ------------------------------------------------------------------- SDXPalette
IMPLEMENT_DYNAMIC(SDXPalette, CObject)

SDXPalette::SDXPalette()
{
    m_pDDPalObj = NULL;
    memset(m_pPalEntry, 0, sizeof(m_pPalEntry));
    m_nTransColorIndex = -1;
    m_lErrorCode = 0;
    m_szErrorMsg[0] = 0;
    m_szFunction[0] = 0;
}

SDXPalette::~SDXPalette() { delete m_pDDPalObj; }

BOOL SDXPalette::CreatePalette(SResource* pResource, SDXDraw*, BOOL bStaticSysColors)
{
    if (!m_pDDPalObj) m_pDDPalObj = new DIRECTDRAWPALETTE;
    if (pResource) pResource->GetPaletteEntries(0, 256, m_pPalEntry);
    if (bStaticSysColors) SetSystemColors();
    m_pDDPalObj->SetEntries(0, 0, 256, m_pPalEntry);
    return TRUE;
}

void SDXPalette::SetSystemColors()
{
    static const BYTE sys[20][3] = {{0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},
        {192,192,192},{192,220,192},{166,202,240},{255,251,240},{160,160,164},{128,128,128},{255,0,0},{0,255,0},
        {255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255}};
    for (int i = 0; i < 10; i++) {
        m_pPalEntry[i].peRed = sys[i][0]; m_pPalEntry[i].peGreen = sys[i][1]; m_pPalEntry[i].peBlue = sys[i][2];
        m_pPalEntry[246 + i].peRed = sys[10 + i][0]; m_pPalEntry[246 + i].peGreen = sys[10 + i][1]; m_pPalEntry[246 + i].peBlue = sys[10 + i][2];
    }
}

void SDXPalette::Draw(SDXSurface*) {}
char* SDXPalette::GetLastErrorString() { return m_szErrorMsg; }

// ------------------------------------------------------------------- SDXClipper
IMPLEMENT_DYNAMIC(SDXClipper, CObject)

SDXClipper::SDXClipper() { Initialize(); }
SDXClipper::~SDXClipper() { delete m_pDDClipObj; }
void SDXClipper::Initialize() { m_pDDClipObj = NULL; m_lErrorCode = 0; m_szErrorMsg[0] = 0; m_szFunction[0] = 0; }
BOOL SDXClipper::Create(SDXDraw*) { return TRUE; }
BOOL SDXClipper::SetHwnd(HWND) { return TRUE; }
BOOL SDXClipper::SetClipList(SDXSurface*, LPRGNDATA) { return TRUE; }
BOOL SDXClipper::SetClipList(SDXSurface*, LPRECT, int) { return TRUE; }
char* SDXClipper::GetLastErrorString() { return m_szErrorMsg; }

void GetDDErrorMsg(long, char* szErrorMsg) { strcpy(szErrorMsg, "DD_OK"); }
void TraceDDErrorMsg(HRESULT) {}
