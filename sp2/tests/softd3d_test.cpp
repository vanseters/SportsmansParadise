// Checks the software Direct3D device: textured drawing, depth test,
// alpha test and clipping, on a 64x64 target.
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#undef min
#undef max
#include "softd3d.h"
#include "texdata.h"

// Symbols the MFC layer expects from the game and engine.
struct StringEntry { UINT id; const char* text; };
extern const StringEntry g_sp2StringTable[] = {{0, ""}};
extern const int g_sp2StringCount = 0;
void SDXInput_Tick() {}

static int fails = 0;
static void Check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static TexData* Solid(uint32_t argb)
{
    TexData* t = new TexData;
    t->mips = 1;
    t->w[0] = t->h[0] = 4;
    t->px[0].assign(16, argb);
    return t;
}

int main()
{
    DIRECTDRAWSURFACE4 surf;
    std::vector<uint32_t> px(64 * 64, 0x123456);
    surf.width = surf.height = 64;
    surf.pixels = px.data();
    DIRECT3DDEVICE3 dev(&surf);
    D3DVIEWPORT2 vp;
    memset(&vp, 0, sizeof(vp));
    vp.dwWidth = vp.dwHeight = 64;
    vp.dvClipX = -1;
    vp.dvClipY = 1;
    vp.dvClipWidth = vp.dvClipHeight = 2;
    vp.dvMaxZ = 1;
    dev.SetViewport(&vp);
    dev.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
    dev.Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.0f);
    TexData* red = Solid(0xFFFF0000u);
    TexData* blue = Solid(0xFF0000FFu);
    // A square covering the middle half of the view, at depth 0.5.
    auto quad = [&](float z, float s) {
        float v[4][5] = {{-s, s, z, 0, 0}, {s, s, z, 1, 0}, {-s, -s, z, 0, 1}, {s, -s, z, 1, 1}};
        dev.BeginScene();
        dev.DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_XYZ | D3DFVF_TEX1, v, 4, 0);
        dev.EndScene();
    };
    dev.SetTexture(0, (LPDIRECT3DTEXTURE2)(void*)red);
    quad(0.5f, 0.5f);
    Check(px[32 * 64 + 32] == 0xFF0000, "textured quad drawn");
    Check(px[2 * 64 + 2] == 0x123456, "outside the quad untouched");
    dev.SetTexture(0, (LPDIRECT3DTEXTURE2)(void*)blue);
    quad(0.8f, 0.9f);
    Check(px[32 * 64 + 32] == 0xFF0000, "farther quad hidden by depth test");
    Check(px[4 * 64 + 4] == 0x0000FF, "farther quad visible where nothing is nearer");
    // Fully transparent texels are rejected by the alpha test.
    TexData* clear = Solid(0x00FFFFFFu);
    dev.SetTexture(0, (LPDIRECT3DTEXTURE2)(void*)clear);
    dev.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
    dev.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_NOTEQUAL);
    dev.SetRenderState(D3DRENDERSTATE_ALPHAREF, 0);
    quad(0.1f, 0.5f);
    Check(px[32 * 64 + 32] == 0xFF0000, "alpha test drops transparent texels");
    // A triangle reaching far outside the view is clipped, not wrapped.
    dev.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
    dev.SetTexture(0, (LPDIRECT3DTEXTURE2)(void*)blue);
    dev.Clear(0, NULL, D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET, 0, 1.0f);
    float big[3][5] = {{-50, -50, 0.5f, 0, 0}, {50, -50, 0.5f, 1, 0}, {0, 50, 0.5f, 0, 1}};
    dev.DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_XYZ | D3DFVF_TEX1, big, 3, 0);
    dev.Flush();
    Check(px[32 * 64 + 32] == 0x0000FF, "large triangle clipped to the view");
    printf("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
