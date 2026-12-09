// GDI device contexts over 32-bit surfaces (DIRECTDRAWSURFACE4).
#pragma once
#include "afxwin.h"

struct GdiObj {
    enum { PEN = 1, BRUSH, FONT, BITMAP, PALETTE };
    int type;
    COLORREF color;
    int width, style;
    bool null;
    LOGFONT lf;
    DIRECTDRAWSURFACE4* bmp;
    PALETTEENTRY pal[256];
    int palCount;
};
struct GdiDC {
    DIRECTDRAWSURFACE4* surf;
    COLORREF textColor, bkColor;
    int bkMode;
    UINT align;
    GdiObj* pen;
    GdiObj* brush;
    GdiObj* font;
    GdiObj* bitmap;
    POINT cur;
    void (*onRelease)(GdiDC*);   // e.g. present the window after drawing
    void* user;
};
HDC gdi_create_dc(DIRECTDRAWSURFACE4* surf);
void gdi_delete_dc(HDC dc);
GdiDC* gdi_dc(HDC dc);
// The window DC draws to this surface (set by the engine to the back buffer)
// and calls the hook when released so the frame is shown.
void gdi_set_window_target(DIRECTDRAWSURFACE4* surf, void (*present)());
uint32_t gdi_rgb(COLORREF c);   // COLORREF -> 0x00RRGGBB
