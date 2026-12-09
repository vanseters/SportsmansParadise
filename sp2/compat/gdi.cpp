#include <vector>
#include <string>
#include "gdi.h"
#include "gdi_font.h"

static DIRECTDRAWSURFACE4* g_windowSurf = NULL;
static void (*g_windowPresent)() = NULL;
void gdi_set_window_target(DIRECTDRAWSURFACE4* s, void (*present)()) { g_windowSurf = s; g_windowPresent = present; }
uint32_t gdi_rgb(COLORREF c) { return ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }

static GdiObj g_stockNullBrush = { GdiObj::BRUSH, 0, 0, 0, true };
static GdiObj g_stockBlackBrush = { GdiObj::BRUSH, 0, 0, 0, false };
static GdiObj g_stockWhiteBrush = { GdiObj::BRUSH, 0xFFFFFF, 0, 0, false };
static GdiObj g_stockNullPen = { GdiObj::PEN, 0, 1, PS_NULL, true };
static GdiObj g_stockBlackPen = { GdiObj::PEN, 0, 1, PS_SOLID, false };
static GdiObj g_stockFont = { GdiObj::FONT };

HDC gdi_create_dc(DIRECTDRAWSURFACE4* s) {
    GdiDC* d = new GdiDC;
    memset(d, 0, sizeof *d);
    d->surf = s; d->textColor = 0; d->bkColor = 0xFFFFFF; d->bkMode = OPAQUE;
    d->pen = &g_stockBlackPen; d->brush = &g_stockWhiteBrush; d->font = &g_stockFont;
    return (HDC)d;
}
void gdi_delete_dc(HDC h) { delete (GdiDC*)h; }
GdiDC* gdi_dc(HDC h) { return (GdiDC*)h; }
static DIRECTDRAWSURFACE4* target(GdiDC* d) { return d->bitmap && d->bitmap->bmp ? d->bitmap->bmp : d->surf; }
static inline void put(DIRECTDRAWSURFACE4* s, int x, int y, uint32_t c) {
    if (s && s->pixels && x >= 0 && y >= 0 && x < s->width && y < s->height) s->pixels[y * s->width + x] = c;
}
static void fill(DIRECTDRAWSURFACE4* s, int l, int t, int r, int b, uint32_t c) {
    if (!s || !s->pixels) return;
    if (l < 0) l = 0; if (t < 0) t = 0; if (r > s->width) r = s->width; if (b > s->height) b = s->height;
    for (int y = t; y < b; y++) for (int x = l; x < r; x++) s->pixels[y * s->width + x] = c;
}
static void line(DIRECTDRAWSURFACE4* s, int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        if (x0 == x1 && y0 == y1) break;   // GDI excludes the end point
        put(s, x0, y0, c);
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// ---------------------------------------------------------------- objects
HGDIOBJ GetStockObject(int i) {
    switch (i) {
    case NULL_BRUSH: return &g_stockNullBrush;
    case BLACK_BRUSH: return &g_stockBlackBrush;
    case WHITE_BRUSH: return &g_stockWhiteBrush;
    case NULL_PEN: return &g_stockNullPen;
    default: return &g_stockBlackPen;
    }
}
static bool is_stock(GdiObj* o) { return o == &g_stockNullBrush || o == &g_stockBlackBrush || o == &g_stockWhiteBrush || o == &g_stockNullPen || o == &g_stockBlackPen || o == &g_stockFont; }
HBRUSH CreateSolidBrush(COLORREF c) { GdiObj* o = new GdiObj(); o->type = GdiObj::BRUSH; o->color = c; return (HBRUSH)o; }
HPEN CreatePen(int style, int w, COLORREF c) { GdiObj* o = new GdiObj(); o->type = GdiObj::PEN; o->style = style; o->width = w; o->color = c; o->null = style == PS_NULL; return (HPEN)o; }
HFONT CreateFont(int h, int w, int, int, int weight, DWORD italic, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, const char* face) {
    GdiObj* o = new GdiObj(); o->type = GdiObj::FONT; o->lf.lfHeight = h; o->lf.lfWidth = w; o->lf.lfWeight = weight; o->lf.lfItalic = (BYTE)italic;
    if (face) strncpy(o->lf.lfFaceName, face, 31);
    return (HFONT)o;
}
HFONT CreateFontIndirect(const LOGFONT* lf) { GdiObj* o = new GdiObj(); o->type = GdiObj::FONT; o->lf = *lf; return (HFONT)o; }
HBITMAP CreateCompatibleBitmap(HDC, int w, int h) {
    GdiObj* o = new GdiObj(); o->type = GdiObj::BITMAP;
    o->bmp = new DIRECTDRAWSURFACE4; o->bmp->width = w; o->bmp->height = h; o->bmp->pixels = new uint32_t[(size_t)w * h]();
    return (HBITMAP)o;
}
HPALETTE CreatePalette(const LOGPALETTE* lp) {
    GdiObj* o = new GdiObj(); o->type = GdiObj::PALETTE; o->palCount = lp->palNumEntries > 256 ? 256 : lp->palNumEntries;
    memcpy(o->pal, lp->palPalEntry, o->palCount * sizeof(PALETTEENTRY));
    return (HPALETTE)o;
}
UINT GetPaletteEntries(HPALETTE p, UINT start, UINT n, LPPALETTEENTRY e) { GdiObj* o = (GdiObj*)p; if (!o) return 0; memcpy(e, o->pal + start, n * sizeof(PALETTEENTRY)); return n; }
UINT SetPaletteEntries(HPALETTE p, UINT start, UINT n, const PALETTEENTRY* e) { GdiObj* o = (GdiObj*)p; if (!o) return 0; memcpy(o->pal + start, e, n * sizeof(PALETTEENTRY)); return n; }
BOOL DeleteObject(HGDIOBJ h) {
    GdiObj* o = (GdiObj*)h;
    if (!o || is_stock(o)) return TRUE;
    if (o->type == GdiObj::BITMAP && o->bmp) { delete[] o->bmp->pixels; delete o->bmp; }
    delete o;
    return TRUE;
}
HGDIOBJ SelectObject(HDC h, HGDIOBJ obj) {
    GdiDC* d = gdi_dc(h); GdiObj* o = (GdiObj*)obj;
    if (!d || !o) return NULL;
    GdiObj* old = NULL;
    switch (o->type) {
    case GdiObj::PEN: old = d->pen; d->pen = o; break;
    case GdiObj::BRUSH: old = d->brush; d->brush = o; break;
    case GdiObj::FONT: old = d->font; d->font = o; break;
    case GdiObj::BITMAP: old = d->bitmap; d->bitmap = o; break;
    }
    return old;
}
HPALETTE SelectPalette(HDC, HPALETTE p, BOOL) { return p; }
UINT RealizePalette(HDC) { return 0; }
UINT GetSystemPaletteEntries(HDC, UINT, UINT n, LPPALETTEENTRY e) { memset(e, 0, n * sizeof(PALETTEENTRY)); return n; }
COLORREF GetNearestColor(HDC, COLORREF c) { return c; }
UINT GetNearestPaletteIndex(HPALETTE p, COLORREF c) {
    GdiObj* o = (GdiObj*)p; if (!o) return 0;
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < o->palCount; i++) {
        int dr = o->pal[i].peRed - GetRValue(c), dg = o->pal[i].peGreen - GetGValue(c), db = o->pal[i].peBlue - GetBValue(c);
        int dd = dr * dr + dg * dg + db * db; if (dd < bd) { bd = dd; best = i; }
    }
    return best;
}

// ---------------------------------------------------------------- DCs
static HDC g_windowDC = NULL;
HDC GetDC(HWND) {
    if (!g_windowDC) g_windowDC = gdi_create_dc(g_windowSurf);
    gdi_dc(g_windowDC)->surf = g_windowSurf;
    return g_windowDC;
}
int ReleaseDC(HWND, HDC dc) { if (dc == g_windowDC && g_windowPresent) g_windowPresent(); return 1; }
HDC CreateDC(const char*, const char*, const char*, const void*) { return gdi_create_dc(g_windowSurf); }
HDC CreateCompatibleDC(HDC) { return gdi_create_dc(NULL); }
BOOL DeleteDC(HDC dc) { if (dc != g_windowDC) gdi_delete_dc(dc); return TRUE; }
int SaveDC(HDC) { return 1; }
BOOL RestoreDC(HDC, int) { return TRUE; }
int SetStretchBltMode(HDC, int) { return 0; }
int GetDeviceCaps(HDC, int i) {
    switch (i) { case BITSPIXEL: return 32; case HORZRES: return 640; case VERTRES: return 480; case RASTERCAPS: return 0; }
    return 0;
}
COLORREF SetTextColor(HDC h, COLORREF c) { GdiDC* d = gdi_dc(h); COLORREF o = d->textColor; d->textColor = c; return o; }
COLORREF SetBkColor(HDC h, COLORREF c) { GdiDC* d = gdi_dc(h); COLORREF o = d->bkColor; d->bkColor = c; return o; }
int SetBkMode(HDC h, int m) { GdiDC* d = gdi_dc(h); int o = d->bkMode; d->bkMode = m; return o; }
UINT SetTextAlign(HDC h, UINT f) { GdiDC* d = gdi_dc(h); UINT o = d->align; d->align = f; return o; }

static int text_width(const char* s, int n) {
    int w = 0;
    for (int i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (c >= 32 && c < 127) w += kGdiFontWidth[c - 32]; else if (c == '\t') w += 4 * kGdiFontWidth[0]; }
    return w;
}
static void draw_text(GdiDC* d, int x, int y, const char* s, int n) {
    DIRECTDRAWSURFACE4* t = target(d);
    uint32_t col = gdi_rgb(d->textColor);
    if (d->bkMode == OPAQUE) fill(t, x, y, x + text_width(s, n), y + kGdiFontHeight, gdi_rgb(d->bkColor));
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\t') { x += 4 * kGdiFontWidth[0]; continue; }
        if (c < 32 || c >= 127) continue;
        int w = kGdiFontWidth[c - 32];
        for (int yy = 0; yy < kGdiFontHeight; yy++) {
            uint32_t bits = kGdiFontRows[c - 32][yy];
            for (int xx = 0; xx < w; xx++) if (bits & (1u << xx)) put(t, x + xx, y + yy, col);
        }
        x += w;
    }
}
BOOL TextOut(HDC h, int x, int y, const char* s, int n) {
    GdiDC* d = gdi_dc(h); if (!d || !s) return FALSE;
    if (n < 0) n = (int)strlen(s);
    int w = text_width(s, n);
    if ((d->align & TA_CENTER) == TA_CENTER) x -= w / 2; else if (d->align & TA_RIGHT) x -= w;
    if (d->align & TA_BOTTOM) y -= kGdiFontHeight;
    draw_text(d, x, y, s, n);
    return TRUE;
}
BOOL GetTextExtentPoint32(HDC, const char* s, int n, LPSIZE sz) { if (n < 0) n = (int)strlen(s); sz->cx = text_width(s, n); sz->cy = kGdiFontHeight; return TRUE; }
BOOL GetTextExtentPoint(HDC h, const char* s, int n, LPSIZE sz) { return GetTextExtentPoint32(h, s, n, sz); }
BOOL GetTextMetrics(HDC, TEXTMETRIC* tm) {
    memset(tm, 0, sizeof *tm);
    tm->tmHeight = kGdiFontHeight; tm->tmAscent = kGdiFontAscent; tm->tmDescent = kGdiFontHeight - kGdiFontAscent;
    tm->tmAveCharWidth = kGdiFontWidth['x' - 32]; tm->tmMaxCharWidth = kGdiFontWidth['W' - 32];
    return TRUE;
}
int DrawText(HDC h, const char* s, int n, LPRECT r, UINT fmt) {
    GdiDC* d = gdi_dc(h); if (!d || !s || !r) return 0;
    if (n < 0) n = (int)strlen(s);
    // Break into lines (explicit newlines, plus word wrap when requested).
    std::vector<std::string> lines;
    std::string cur;
    int maxw = r->right - r->left;
    auto flush = [&]() { lines.push_back(cur); cur.clear(); };
    std::string word;
    for (int i = 0; i <= n; i++) {
        char c = i < n ? s[i] : '\0';
        if (c == '\r') continue;
        if (c == ' ' || c == '\n' || c == '\0') {
            std::string cand = cur.empty() ? word : cur + " " + word;
            if ((fmt & DT_WORDBREAK) && !cur.empty() && text_width(cand.c_str(), (int)cand.size()) > maxw) { flush(); cur = word; }
            else cur = cand;
            word.clear();
            if (c == '\n' && !(fmt & DT_SINGLELINE)) flush();
            if (c == '\0') break;
        } else word += c;
    }
    if (!cur.empty() || lines.empty()) flush();
    int total = (int)lines.size() * kGdiFontHeight;
    if (fmt & DT_CALCRECT) {
        int w = 0; for (auto& l : lines) { int lw = text_width(l.c_str(), (int)l.size()); if (lw > w) w = lw; }
        r->right = r->left + w; r->bottom = r->top + total;
        return total;
    }
    int y = r->top;
    if (fmt & DT_SINGLELINE) {
        if (fmt & DT_VCENTER) y = r->top + (r->bottom - r->top - kGdiFontHeight) / 2;
        else if (fmt & DT_BOTTOM) y = r->bottom - kGdiFontHeight;
    }
    for (auto& l : lines) {
        int w = text_width(l.c_str(), (int)l.size());
        int x = r->left;
        if (fmt & DT_CENTER) x = r->left + (maxw - w) / 2; else if (fmt & DT_RIGHT) x = r->right - w;
        draw_text(d, x, y, l.c_str(), (int)l.size());
        y += kGdiFontHeight;
    }
    return total;
}
BOOL MoveToEx(HDC h, int x, int y, LPPOINT old) { GdiDC* d = gdi_dc(h); if (old) *old = d->cur; d->cur.x = x; d->cur.y = y; return TRUE; }
BOOL LineTo(HDC h, int x, int y) {
    GdiDC* d = gdi_dc(h);
    if (d->pen && !d->pen->null) {
        uint32_t c = gdi_rgb(d->pen->color);
        int w = d->pen->width > 1 ? d->pen->width : 1;
        for (int o = 0; o < w; o++) line(target(d), d->cur.x + o - w / 2, d->cur.y, x + o - w / 2, y, c);
    }
    d->cur.x = x; d->cur.y = y; return TRUE;
}
BOOL Polyline(HDC h, const POINT* p, int n) { if (n < 1) return FALSE; MoveToEx(h, p[0].x, p[0].y, NULL); for (int i = 1; i < n; i++) LineTo(h, p[i].x, p[i].y); return TRUE; }
BOOL Polygon(HDC h, const POINT* p, int n) { if (n < 2) return FALSE; Polyline(h, p, n); LineTo(h, p[0].x, p[0].y); return TRUE; }
BOOL Rectangle(HDC h, int l, int t, int r, int b) {
    GdiDC* d = gdi_dc(h); DIRECTDRAWSURFACE4* s = target(d);
    if (d->brush && !d->brush->null) fill(s, l + 1, t + 1, r - 1, b - 1, gdi_rgb(d->brush->color));
    if (d->pen && !d->pen->null) {
        uint32_t c = gdi_rgb(d->pen->color);
        fill(s, l, t, r, t + 1, c); fill(s, l, b - 1, r, b, c); fill(s, l, t, l + 1, b, c); fill(s, r - 1, t, r, b, c);
    } else if (d->brush && !d->brush->null) fill(s, l, t, r, b, gdi_rgb(d->brush->color));
    return TRUE;
}
BOOL Ellipse(HDC h, int l, int t, int r, int b) {
    GdiDC* d = gdi_dc(h); DIRECTDRAWSURFACE4* s = target(d);
    double cx = (l + r - 1) / 2.0, cy = (t + b - 1) / 2.0, rx = (r - l) / 2.0, ry = (b - t) / 2.0;
    if (rx <= 0 || ry <= 0) return FALSE;
    uint32_t fc = d->brush && !d->brush->null ? gdi_rgb(d->brush->color) : 0;
    uint32_t pc = d->pen && !d->pen->null ? gdi_rgb(d->pen->color) : 0;
    for (int y = t; y < b; y++) for (int x = l; x < r; x++) {
        double nx = (x - cx) / rx, ny = (y - cy) / ry, q = nx * nx + ny * ny;
        if (q > 1.0) continue;
        double nx2 = (x - cx) / (rx - 1 > 0 ? rx - 1 : 1), ny2 = (y - cy) / (ry - 1 > 0 ? ry - 1 : 1);
        bool edge = nx2 * nx2 + ny2 * ny2 > 1.0;
        if (edge && d->pen && !d->pen->null) put(s, x, y, pc);
        else if (d->brush && !d->brush->null) put(s, x, y, fc);
    }
    return TRUE;
}
int FillRect(HDC h, const RECT* r, HBRUSH b) { GdiObj* o = (GdiObj*)b; if (o && !o->null) fill(target(gdi_dc(h)), r->left, r->top, r->right, r->bottom, gdi_rgb(o->color)); return 1; }
int FrameRect(HDC h, const RECT* r, HBRUSH b) {
    GdiObj* o = (GdiObj*)b; if (!o || o->null) return 1;
    DIRECTDRAWSURFACE4* s = target(gdi_dc(h)); uint32_t c = gdi_rgb(o->color);
    fill(s, r->left, r->top, r->right, r->top + 1, c); fill(s, r->left, r->bottom - 1, r->right, r->bottom, c);
    fill(s, r->left, r->top, r->left + 1, r->bottom, c); fill(s, r->right - 1, r->top, r->right, r->bottom, c);
    return 1;
}
BOOL InvertRect(HDC h, const RECT* r) {
    DIRECTDRAWSURFACE4* s = target(gdi_dc(h)); if (!s || !s->pixels) return FALSE;
    for (int y = r->top > 0 ? r->top : 0; y < r->bottom && y < s->height; y++)
        for (int x = r->left > 0 ? r->left : 0; x < r->right && x < s->width; x++) s->pixels[y * s->width + x] ^= 0xFFFFFF;
    return TRUE;
}
COLORREF SetPixel(HDC h, int x, int y, COLORREF c) { put(target(gdi_dc(h)), x, y, gdi_rgb(c)); return c; }
BOOL SetPixelV(HDC h, int x, int y, COLORREF c) { SetPixel(h, x, y, c); return TRUE; }
COLORREF GetPixel(HDC h, int x, int y) {
    DIRECTDRAWSURFACE4* s = target(gdi_dc(h));
    if (!s || !s->pixels || x < 0 || y < 0 || x >= s->width || y >= s->height) return 0xFFFFFFFF;
    uint32_t p = s->pixels[y * s->width + x];
    return RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
}
BOOL StretchBlt(HDC dd, int x, int y, int w, int h, HDC sd, int sx, int sy, int sw, int sh, DWORD rop) {
    DIRECTDRAWSURFACE4* d = target(gdi_dc(dd));
    if (rop == BLACKNESS || rop == WHITENESS) { fill(d, x, y, x + w, y + h, rop == BLACKNESS ? 0 : 0xFFFFFF); return TRUE; }
    DIRECTDRAWSURFACE4* s = sd ? target(gdi_dc(sd)) : NULL;
    if (!d || !s || !d->pixels || !s->pixels || w <= 0 || h <= 0 || sw <= 0 || sh <= 0) return FALSE;
    for (int yy = 0; yy < h; yy++) {
        int syy = sy + yy * sh / h; if (syy < 0 || syy >= s->height) continue;
        for (int xx = 0; xx < w; xx++) {
            int sxx = sx + xx * sw / w; if (sxx < 0 || sxx >= s->width) continue;
            put(d, x + xx, y + yy, s->pixels[syy * s->width + sxx]);
        }
    }
    return TRUE;
}
BOOL BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop) { return StretchBlt(d, x, y, w, h, s, sx, sy, w, h, rop); }
static void dib_to(DIRECTDRAWSURFACE4* d, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void* bits, const BITMAPINFO* bi) {
    if (!d || !d->pixels || !bits || !bi) return;
    int bw = bi->bmiHeader.biWidth, bh = abs((int)bi->bmiHeader.biHeight), bpp = bi->bmiHeader.biBitCount;
    bool bottomUp = bi->bmiHeader.biHeight > 0;
    int stride = ((bw * bpp + 31) / 32) * 4;
    const uint8_t* p = (const uint8_t*)bits;
    for (int yy = 0; yy < h; yy++) {
        int row = sy + yy * sh / h; if (row < 0 || row >= bh) continue;
        const uint8_t* line = p + (size_t)(bottomUp ? bh - 1 - row : row) * stride;
        for (int xx = 0; xx < w; xx++) {
            int col = sx + xx * sw / w; if (col < 0 || col >= bw) continue;
            uint32_t c;
            if (bpp == 8) { const RGBQUAD& q = bi->bmiColors[line[col]]; c = (q.rgbRed << 16) | (q.rgbGreen << 8) | q.rgbBlue; }
            else if (bpp == 24) c = (line[col * 3 + 2] << 16) | (line[col * 3 + 1] << 8) | line[col * 3];
            else if (bpp == 32) c = ((const uint32_t*)line)[col] & 0xFFFFFF;
            else if (bpp == 16) { uint16_t v = ((const uint16_t*)line)[col]; c = (((v >> 10) & 31) * 255 / 31) << 16 | (((v >> 5) & 31) * 255 / 31) << 8 | ((v & 31) * 255 / 31); }
            else continue;
            put(d, x + xx, y + yy, c);
        }
    }
}
int StretchDIBits(HDC dc, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void* bits, const BITMAPINFO* bi, UINT, DWORD) {
    dib_to(target(gdi_dc(dc)), x, y, w, h, sx, sy, sw, sh, bits, bi); return h;
}
int SetDIBitsToDevice(HDC dc, int x, int y, DWORD w, DWORD h, int sx, int sy, UINT, UINT, const void* bits, const BITMAPINFO* bi, UINT) {
    dib_to(target(gdi_dc(dc)), x, y, (int)w, (int)h, sx, sy, (int)w, (int)h, bits, bi); return (int)h;
}
int GetDIBits(HDC, HBITMAP bm, UINT start, UINT lines, void* bits, BITMAPINFO* bi, UINT) {
    GdiObj* o = (GdiObj*)bm;
    if (!o || !o->bmp) return 0;
    if (!bits) {
        bi->bmiHeader.biWidth = o->bmp->width; bi->bmiHeader.biHeight = o->bmp->height; bi->bmiHeader.biPlanes = 1;
        bi->bmiHeader.biBitCount = 32; bi->bmiHeader.biCompression = BI_RGB; bi->bmiHeader.biSizeImage = o->bmp->width * o->bmp->height * 4;
        return o->bmp->height;
    }
    uint32_t* out = (uint32_t*)bits;
    for (UINT r = start; r < start + lines && (int)r < o->bmp->height; r++)
        memcpy(out + (size_t)(r - start) * o->bmp->width, o->bmp->pixels + (size_t)(o->bmp->height - 1 - r) * o->bmp->width, o->bmp->width * 4);
    return lines;
}

// ---------------------------------------------------------------- MFC GDI wrappers
IMPLEMENT_DYNAMIC(CGdiObject, CObject)
IMPLEMENT_DYNAMIC(CDC, CObject)
CGdiObject::~CGdiObject() { DeleteObject(); }
BOOL CGdiObject::DeleteObject() { if (m_hObject) { ::DeleteObject(m_hObject); m_hObject = NULL; } return TRUE; }
BOOL CPen::CreatePen(int s, int w, COLORREF c) { DeleteObject(); m_hObject = ::CreatePen(s, w, c); return TRUE; }
BOOL CBrush::CreateSolidBrush(COLORREF c) { DeleteObject(); m_hObject = ::CreateSolidBrush(c); return TRUE; }
BOOL CBrush::CreateStockObject(int i) { m_hObject = GetStockObject(i); return TRUE; }
BOOL CFont::CreateFont(int h, int w, int e, int o, int weight, BYTE it, BYTE u, BYTE s, BYTE cs, BYTE op, BYTE cp, BYTE q, BYTE p, const char* face) {
    DeleteObject(); m_hObject = ::CreateFont(h, w, e, o, weight, it, u, s, cs, op, cp, q, p, face); return TRUE;
}
BOOL CFont::CreateFontIndirect(const LOGFONT* lf) { DeleteObject(); m_hObject = ::CreateFontIndirect(lf); return TRUE; }
BOOL CFont::CreatePointFont(int pt, const char* face, CDC*) { return CreateFont(-pt / 10, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, face); }
BOOL CPalette::CreatePalette(LPLOGPALETTE lp) { DeleteObject(); m_hObject = ::CreatePalette(lp); return TRUE; }
UINT CPalette::GetPaletteEntries(UINT s, UINT n, LPPALETTEENTRY e) const { return ::GetPaletteEntries((HPALETTE)m_hObject, s, n, e); }
UINT CPalette::SetPaletteEntries(UINT s, UINT n, LPPALETTEENTRY e) { return ::SetPaletteEntries((HPALETTE)m_hObject, s, n, e); }
BOOL CBitmap::CreateCompatibleBitmap(CDC* dc, int w, int h) { DeleteObject(); m_hObject = ::CreateCompatibleBitmap(dc ? dc->m_hDC : NULL, w, h); return TRUE; }

CDC* CDC::FromHandle(HDC h) { static CDC tmp; tmp.m_hDC = tmp.m_hAttribDC = h; return &tmp; }
BOOL CDC::CreateCompatibleDC(CDC* pDC) { m_hDC = m_hAttribDC = ::CreateCompatibleDC(pDC ? pDC->m_hDC : NULL); return TRUE; }
BOOL CDC::DeleteDC() { if (m_hDC) ::DeleteDC(m_hDC); m_hDC = m_hAttribDC = NULL; return TRUE; }
template<class T> static T* sel(HDC dc, T* p, CGdiObject& keep) {
    HGDIOBJ old = ::SelectObject(dc, p ? p->m_hObject : NULL);
    static T ret[4]; static int k = 0; T* r = &ret[k++ & 3]; r->m_hObject = old; (void)keep;
    return r;
}
static CGdiObject g_keep;
CPen* CDC::SelectObject(CPen* p) { return sel(m_hDC, p, g_keep); }
CBrush* CDC::SelectObject(CBrush* p) { return sel(m_hDC, p, g_keep); }
CFont* CDC::SelectObject(CFont* p) { return sel(m_hDC, p, g_keep); }
CBitmap* CDC::SelectObject(CBitmap* p) { return sel(m_hDC, p, g_keep); }
CGdiObject* CDC::SelectStockObject(int i) { static CGdiObject r; r.m_hObject = ::SelectObject(m_hDC, GetStockObject(i)); return &r; }
CPalette* CDC::SelectPalette(CPalette* p, BOOL) { return p; }
COLORREF CDC::SetTextColor(COLORREF c) { return ::SetTextColor(m_hDC, c); }
COLORREF CDC::SetBkColor(COLORREF c) { return ::SetBkColor(m_hDC, c); }
int CDC::SetBkMode(int m) { return ::SetBkMode(m_hDC, m); }
UINT CDC::SetTextAlign(UINT f) { return ::SetTextAlign(m_hDC, f); }
BOOL CDC::TextOut(int x, int y, const char* s, int n) { return ::TextOut(m_hDC, x, y, s, n); }
BOOL CDC::TextOut(int x, int y, const CString& s) { return ::TextOut(m_hDC, x, y, s, s.GetLength()); }
int CDC::DrawText(const char* s, int n, LPRECT r, UINT f) { return ::DrawText(m_hDC, s, n, r, f); }
int CDC::DrawText(const CString& s, LPRECT r, UINT f) { return ::DrawText(m_hDC, s, s.GetLength(), r, f); }
CSize CDC::GetTextExtent(const char* s, int n) const { SIZE sz; ::GetTextExtentPoint32(m_hDC, s, n, &sz); return CSize(sz); }
CSize CDC::GetTextExtent(const CString& s) const { return GetTextExtent(s, s.GetLength()); }
BOOL CDC::GetTextMetrics(TEXTMETRIC* tm) const { return ::GetTextMetrics(m_hDC, tm); }
CPoint CDC::MoveTo(int x, int y) { POINT o; ::MoveToEx(m_hDC, x, y, &o); return CPoint(o); }
BOOL CDC::LineTo(int x, int y) { return ::LineTo(m_hDC, x, y); }
BOOL CDC::Rectangle(int l, int t, int r, int b) { return ::Rectangle(m_hDC, l, t, r, b); }
BOOL CDC::Ellipse(int l, int t, int r, int b) { return ::Ellipse(m_hDC, l, t, r, b); }
void CDC::FillRect(LPCRECT r, CBrush* b) { ::FillRect(m_hDC, r, b ? (HBRUSH)b->m_hObject : NULL); }
void CDC::FillSolidRect(LPCRECT r, COLORREF c) { fill(target(gdi_dc(m_hDC)), r->left, r->top, r->right, r->bottom, gdi_rgb(c)); }
void CDC::FillSolidRect(int x, int y, int w, int h, COLORREF c) { fill(target(gdi_dc(m_hDC)), x, y, x + w, y + h, gdi_rgb(c)); }
void CDC::FrameRect(LPCRECT r, CBrush* b) { ::FrameRect(m_hDC, r, b ? (HBRUSH)b->m_hObject : NULL); }
void CDC::InvertRect(LPCRECT r) { ::InvertRect(m_hDC, r); }
COLORREF CDC::SetPixel(int x, int y, COLORREF c) { return ::SetPixel(m_hDC, x, y, c); }
COLORREF CDC::GetPixel(int x, int y) const { return ::GetPixel(m_hDC, x, y); }
BOOL CDC::BitBlt(int x, int y, int w, int h, CDC* s, int sx, int sy, DWORD rop) { return ::BitBlt(m_hDC, x, y, w, h, s ? s->m_hDC : NULL, sx, sy, rop); }
BOOL CDC::StretchBlt(int x, int y, int w, int h, CDC* s, int sx, int sy, int sw, int sh, DWORD rop) { return ::StretchBlt(m_hDC, x, y, w, h, s ? s->m_hDC : NULL, sx, sy, sw, sh, rop); }
int CDC::GetDeviceCaps(int i) const { return ::GetDeviceCaps(m_hDC, i); }
BOOL CDC::Polygon(const POINT* p, int n) { return ::Polygon(m_hDC, p, n); }
BOOL CDC::Polyline(const POINT* p, int n) { return ::Polyline(m_hDC, p, n); }
CClientDC::CClientDC(CWnd*) { m_hDC = m_hAttribDC = ::GetDC(NULL); }
CClientDC::~CClientDC() { ::ReleaseDC(NULL, m_hDC); }
CPaintDC::CPaintDC(CWnd*) { m_hDC = m_hAttribDC = ::GetDC(NULL); }
CPaintDC::~CPaintDC() { ::ReleaseDC(NULL, m_hDC); }
CWindowDC::CWindowDC(CWnd*) { m_hDC = m_hAttribDC = ::GetDC(NULL); }
CWindowDC::~CWindowDC() { ::ReleaseDC(NULL, m_hDC); }
CDC* CWnd::GetDC() { static CDC d; d.m_hDC = d.m_hAttribDC = ::GetDC(m_hWnd); return &d; }
int CWnd::ReleaseDC(CDC* dc) { return ::ReleaseDC(m_hWnd, dc ? dc->m_hDC : NULL); }
