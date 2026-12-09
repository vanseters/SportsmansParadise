// A software stand-in for the Direct3D 6 device the Upland parser drives.
// It keeps the device's render, texture-stage and transform state and draws
// untransformed, textured, unlit triangles (FVF XYZ|TEX1) into a 32-bit
// surface with a depth buffer: perspective-correct texturing with MIP maps
// and bilinear filtering, alpha test, colour key, alpha blending, culling and
// linear table fog. Only the features the game asks for are implemented.
#pragma once
#include <stdint.h>
#include <vector>
#include "dx.h"

struct TexData;

// Render states (D3DRENDERSTATETYPE).
enum {
    D3DRENDERSTATE_TEXTUREADDRESS = 3,
    D3DRENDERSTATE_TEXTUREPERSPECTIVE = 4,
    D3DRENDERSTATE_ZENABLE = 7,
    D3DRENDERSTATE_FILLMODE = 8,
    D3DRENDERSTATE_SHADEMODE = 9,
    D3DRENDERSTATE_MONOENABLE = 11,
    D3DRENDERSTATE_ZWRITEENABLE = 14,
    D3DRENDERSTATE_ALPHATESTENABLE = 15,
    D3DRENDERSTATE_SRCBLEND = 19,
    D3DRENDERSTATE_DESTBLEND = 20,
    D3DRENDERSTATE_CULLMODE = 22,
    D3DRENDERSTATE_ZFUNC = 23,
    D3DRENDERSTATE_ALPHAREF = 24,
    D3DRENDERSTATE_ALPHAFUNC = 25,
    D3DRENDERSTATE_DITHERENABLE = 26,
    D3DRENDERSTATE_ALPHABLENDENABLE = 27,
    D3DRENDERSTATE_FOGENABLE = 28,
    D3DRENDERSTATE_SPECULARENABLE = 29,
    D3DRENDERSTATE_SUBPIXEL = 31,
    D3DRENDERSTATE_FOGCOLOR = 34,
    D3DRENDERSTATE_FOGTABLEMODE = 35,
    D3DRENDERSTATE_FOGSTART = 36,
    D3DRENDERSTATE_FOGEND = 37,
    D3DRENDERSTATE_COLORKEYENABLE = 41,
};
// Texture stage states (D3DTEXTURESTAGESTATETYPE).
enum {
    D3DTSS_COLOROP = 1,
    D3DTSS_COLORARG1 = 2,
    D3DTSS_ADDRESS = 12,
    D3DTSS_MAGFILTER = 16,
    D3DTSS_MINFILTER = 17,
    D3DTSS_MIPFILTER = 18,
    D3DTSS_MAXANISOTROPY = 21,
};
enum { D3DLIGHTSTATE_COLORMODEL = 3, D3DLIGHTSTATE_COLORVERTEX = 8 };
enum { D3DTRANSFORMSTATE_WORLD = 1, D3DTRANSFORMSTATE_VIEW = 2, D3DTRANSFORMSTATE_PROJECTION = 3 };
enum { D3DPT_TRIANGLELIST = 4, D3DPT_TRIANGLESTRIP = 5 };
enum { D3DFVF_XYZ = 0x002, D3DFVF_TEX1 = 0x100 };
enum { D3DDP_DONOTLIGHT = 8 };
enum { D3DCULL_NONE = 1, D3DCULL_CW = 2, D3DCULL_CCW = 3 };
enum { D3DCMP_NEVER = 1, D3DCMP_LESS, D3DCMP_EQUAL, D3DCMP_LESSEQUAL, D3DCMP_GREATER, D3DCMP_NOTEQUAL, D3DCMP_GREATEREQUAL, D3DCMP_ALWAYS };
enum { D3DBLEND_ZERO = 1, D3DBLEND_ONE = 2, D3DBLEND_SRCALPHA = 5, D3DBLEND_INVSRCALPHA = 6 };
enum { D3DFOG_NONE = 0, D3DFOG_LINEAR = 3 };
enum { D3DTFG_POINT = 1, D3DTFG_LINEAR = 2, D3DTFN_POINT = 1, D3DTFN_LINEAR = 2, D3DTFP_NONE = 1, D3DTFP_POINT = 2, D3DTFP_LINEAR = 3 };
enum { D3DCLEAR_TARGET = 1, D3DCLEAR_ZBUFFER = 2 };
enum { D3DZB_FALSE = 0, D3DZB_TRUE = 1, D3DZB_USEW = 2 };

struct D3DRECT { LONG x1, y1, x2, y2; };

inline DWORD D3DFloatState(float f) { DWORD d; memcpy(&d, &f, 4); return d; }

struct DIRECT3DDEVICE3 {
    explicit DIRECT3DDEVICE3(LPDIRECTDRAWSURFACE4 target);
    ~DIRECT3DDEVICE3();

    HRESULT SetRenderState(DWORD state, DWORD value);
    HRESULT GetRenderState(DWORD state, DWORD* value);
    HRESULT SetLightState(DWORD state, DWORD value);
    HRESULT SetTextureStageState(DWORD stage, DWORD type, DWORD value);
    HRESULT SetTexture(DWORD stage, LPDIRECT3DTEXTURE2 tex);
    HRESULT SetTransform(DWORD type, const D3DMATRIX* m);
    HRESULT GetTransform(DWORD type, D3DMATRIX* m);
    HRESULT SetViewport(const D3DVIEWPORT2* vp);
    HRESULT BeginScene();
    HRESULT EndScene();
    HRESULT DrawPrimitive(DWORD type, DWORD fvf, const void* verts, DWORD count, DWORD flags);
    HRESULT Clear(DWORD count, const D3DRECT* rects, DWORD flags, DWORD color, float z);
    ULONG Release() { return 0; }
    const D3DVIEWPORT2& Viewport() const { return m_vp; }

    // Draws everything queued so far; done automatically on state changes,
    // Clear and EndScene.
    void Flush();

    // The surface drawn to; the depth buffer follows its size.
    LPDIRECTDRAWSURFACE4 m_pTarget;

    struct ScrV { float x, y, z, oow, uow, vow; };

private:
    struct ClipV { float x, y, z, w, u, v; };

    void UpdateMatrix();
    void EnsureDepth();
    void Triangle(const float* a, const float* b, const float* c);
    void Queue(const ScrV& a, const ScrV& b, const ScrV& c);

    std::vector<ScrV> m_Batch;
    DWORD m_rs[64];
    DWORD m_tss[2][32];
    TexData* m_pTex;
    D3DMATRIX m_World, m_View, m_Proj, m_All;
    bool m_bDirty;
    D3DVIEWPORT2 m_vp;
    std::vector<float> m_Depth;
    int m_iDepthW, m_iDepthH;
};
