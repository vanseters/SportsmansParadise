// Software implementation of the Direct3D 6 device subset used by the
// Upland parser (see softd3d.h).
#include <math.h>
#include <string.h>
#include <algorithm>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#include <afxwin.h>
#undef min
#undef max

#include "softd3d.h"
#include "texdata.h"

static void Identity(D3DMATRIX& m)
{
    memset(&m, 0, sizeof(m));
    m._11 = m._22 = m._33 = m._44 = 1.0f;
}

static D3DMATRIX Mul(const D3DMATRIX& a, const D3DMATRIX& b)
{
    D3DMATRIX r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a(i, k) * b(k, j);
            r(i, j) = s;
        }
    return r;
}

DIRECT3DDEVICE3::DIRECT3DDEVICE3(LPDIRECTDRAWSURFACE4 target)
{
    m_pTarget = target;
    memset(m_rs, 0, sizeof(m_rs));
    memset(m_tss, 0, sizeof(m_tss));
    m_rs[D3DRENDERSTATE_ZENABLE] = D3DZB_TRUE;
    m_rs[D3DRENDERSTATE_ZWRITEENABLE] = TRUE;
    m_rs[D3DRENDERSTATE_ZFUNC] = D3DCMP_LESSEQUAL;
    m_rs[D3DRENDERSTATE_CULLMODE] = D3DCULL_CCW;
    m_rs[D3DRENDERSTATE_SRCBLEND] = D3DBLEND_ONE;
    m_rs[D3DRENDERSTATE_DESTBLEND] = D3DBLEND_ZERO;
    m_rs[D3DRENDERSTATE_ALPHAFUNC] = D3DCMP_ALWAYS;
    m_tss[0][D3DTSS_MAGFILTER] = D3DTFG_POINT;
    m_tss[0][D3DTSS_MINFILTER] = D3DTFN_POINT;
    m_tss[0][D3DTSS_MIPFILTER] = D3DTFP_NONE;
    m_pTex = NULL;
    Identity(m_World);
    Identity(m_View);
    Identity(m_Proj);
    m_All = m_World;
    m_bDirty = false;
    memset(&m_vp, 0, sizeof(m_vp));
    m_vp.dwWidth = target ? target->width : 640;
    m_vp.dwHeight = target ? target->height : 480;
    m_vp.dvClipX = -1;
    m_vp.dvClipY = 1;
    m_vp.dvClipWidth = 2;
    m_vp.dvClipHeight = 2;
    m_vp.dvMaxZ = 1;
    m_iDepthW = m_iDepthH = 0;
}

DIRECT3DDEVICE3::~DIRECT3DDEVICE3() { Flush(); }

HRESULT DIRECT3DDEVICE3::SetRenderState(DWORD s, DWORD v)
{
    if (s < 64 && m_rs[s] != v) {
        Flush();
        m_rs[s] = v;
    }
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::GetRenderState(DWORD s, DWORD* v)
{
    if (v) *v = s < 64 ? m_rs[s] : 0;
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::SetLightState(DWORD, DWORD) { return D3D_OK; }

HRESULT DIRECT3DDEVICE3::SetTextureStageState(DWORD stage, DWORD type, DWORD v)
{
    if (stage < 2 && type < 32 && m_tss[stage][type] != v) {
        Flush();
        m_tss[stage][type] = v;
    }
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::SetTexture(DWORD stage, LPDIRECT3DTEXTURE2 tex)
{
    if (stage == 0 && m_pTex != (TexData*)(void*)tex) {
        Flush();
        m_pTex = (TexData*)(void*)tex;
    }
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::SetTransform(DWORD type, const D3DMATRIX* m)
{
    if (!m) return DDERR_INVALIDPARAMS;
    if (type == D3DTRANSFORMSTATE_WORLD) m_World = *m;
    else if (type == D3DTRANSFORMSTATE_VIEW) m_View = *m;
    else if (type == D3DTRANSFORMSTATE_PROJECTION) m_Proj = *m;
    m_bDirty = true;
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::GetTransform(DWORD type, D3DMATRIX* m)
{
    if (!m) return DDERR_INVALIDPARAMS;
    *m = type == D3DTRANSFORMSTATE_WORLD ? m_World : type == D3DTRANSFORMSTATE_VIEW ? m_View : m_Proj;
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::SetViewport(const D3DVIEWPORT2* vp)
{
    Flush();
    if (vp) m_vp = *vp;
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::BeginScene() { return D3D_OK; }
HRESULT DIRECT3DDEVICE3::EndScene()
{
    Flush();
    return D3D_OK;
}

void DIRECT3DDEVICE3::UpdateMatrix()
{
    if (!m_bDirty) return;
    m_All = Mul(Mul(m_World, m_View), m_Proj);
    m_bDirty = false;
}

void DIRECT3DDEVICE3::EnsureDepth()
{
    if (!m_pTarget) return;
    if (m_iDepthW != m_pTarget->width || m_iDepthH != m_pTarget->height) {
        m_iDepthW = m_pTarget->width;
        m_iDepthH = m_pTarget->height;
        m_Depth.assign((size_t)m_iDepthW * m_iDepthH, 1.0f);
    }
}

HRESULT DIRECT3DDEVICE3::Clear(DWORD count, const D3DRECT* rects, DWORD flags, DWORD color, float z)
{
    if (!m_pTarget || !m_pTarget->pixels) return DDERR_INVALIDPARAMS;
    Flush();
    EnsureDepth();
    D3DRECT all = {0, 0, m_pTarget->width, m_pTarget->height};
    if (!count || !rects) {
        count = 1;
        rects = &all;
    }
    for (DWORD i = 0; i < count; i++) {
        int x1 = std::max<LONG>(0, rects[i].x1), y1 = std::max<LONG>(0, rects[i].y1);
        int x2 = std::min<LONG>(m_pTarget->width, rects[i].x2), y2 = std::min<LONG>(m_pTarget->height, rects[i].y2);
        for (int y = y1; y < y2; y++) {
            if (flags & D3DCLEAR_TARGET) {
                uint32_t* p = m_pTarget->pixels + (size_t)y * m_pTarget->width;
                for (int x = x1; x < x2; x++) p[x] = color & 0xFFFFFF;
            }
            if (flags & D3DCLEAR_ZBUFFER) {
                float* d = &m_Depth[(size_t)y * m_iDepthW];
                for (int x = x1; x < x2; x++) d[x] = z;
            }
        }
    }
    return D3D_OK;
}

HRESULT DIRECT3DDEVICE3::DrawPrimitive(DWORD type, DWORD fvf, const void* verts, DWORD count, DWORD)
{
    if (!m_pTarget || !m_pTarget->pixels || !verts) return DDERR_INVALIDPARAMS;
    if (fvf != (D3DFVF_XYZ | D3DFVF_TEX1)) return DDERR_INVALIDPARAMS;
    EnsureDepth();
    UpdateMatrix();
    const float* v = (const float*)verts;
    if (type == D3DPT_TRIANGLELIST) {
        for (DWORD i = 0; i + 2 < count; i += 3) Triangle(v + i * 5, v + (i + 1) * 5, v + (i + 2) * 5);
    } else if (type == D3DPT_TRIANGLESTRIP) {
        for (DWORD i = 0; i + 2 < count; i++) {
            if (i & 1) Triangle(v + (i + 1) * 5, v + i * 5, v + (i + 2) * 5);
            else Triangle(v + i * 5, v + (i + 1) * 5, v + (i + 2) * 5);
        }
    }
    return D3D_OK;
}

// Transforms, clips against the view volume (the viewport's clip rectangle
// in x and y, 0..w in z) and hands the resulting fan to the rasteriser.
void DIRECT3DDEVICE3::Triangle(const float* a, const float* b, const float* c)
{
    const D3DMATRIX& M = m_All;
    ClipV in[3];
    const float* src[3] = {a, b, c};
    for (int i = 0; i < 3; i++) {
        float x = src[i][0], y = src[i][1], z = src[i][2];
        in[i].x = x * M._11 + y * M._21 + z * M._31 + M._41;
        in[i].y = x * M._12 + y * M._22 + z * M._32 + M._42;
        in[i].z = x * M._13 + y * M._23 + z * M._33 + M._43;
        in[i].w = x * M._14 + y * M._24 + z * M._34 + M._44;
        in[i].u = src[i][3];
        in[i].v = src[i][4];
    }
    float cx0 = m_vp.dvClipX, cx1 = m_vp.dvClipX + m_vp.dvClipWidth;
    float cy1 = m_vp.dvClipY, cy0 = m_vp.dvClipY - m_vp.dvClipHeight;
    // Plane distances: positive is inside.
    auto dist = [&](const ClipV& p, int plane) -> float {
        switch (plane) {
        case 0: return p.z;
        case 1: return p.w - p.z;
        case 2: return p.x - cx0 * p.w;
        case 3: return cx1 * p.w - p.x;
        case 4: return p.y - cy0 * p.w;
        default: return cy1 * p.w - p.y;
        }
    };
    unsigned outAll = 0x3F, outAny = 0;
    for (int i = 0; i < 3; i++) {
        unsigned o = 0;
        for (int p = 0; p < 6; p++)
            if (dist(in[i], p) < 0) o |= 1u << p;
        outAll &= o;
        outAny |= o;
    }
    if (outAll) return;
    ClipV bufA[12], bufB[12];
    ClipV* poly = bufA;
    int n = 3;
    for (int i = 0; i < 3; i++) poly[i] = in[i];
    if (outAny) {
        ClipV* out = bufB;
        for (int p = 0; p < 6; p++) {
            if (!(outAny & (1u << p))) continue;
            int m = 0;
            for (int i = 0; i < n; i++) {
                const ClipV& s = poly[i];
                const ClipV& e = poly[(i + 1) % n];
                float ds = dist(s, p), de = dist(e, p);
                if (ds >= 0) out[m++] = s;
                if ((ds >= 0) != (de >= 0)) {
                    float t = ds / (ds - de);
                    ClipV r;
                    r.x = s.x + (e.x - s.x) * t;
                    r.y = s.y + (e.y - s.y) * t;
                    r.z = s.z + (e.z - s.z) * t;
                    r.w = s.w + (e.w - s.w) * t;
                    r.u = s.u + (e.u - s.u) * t;
                    r.v = s.v + (e.v - s.v) * t;
                    out[m++] = r;
                }
                if (m >= 11) break;
            }
            n = m;
            std::swap(poly, out);
            if (n < 3) return;
        }
    }
    ScrV sv[12];
    float vx = (float)m_vp.dwX, vy = (float)m_vp.dwY, vw = (float)m_vp.dwWidth, vh = (float)m_vp.dwHeight;
    for (int i = 0; i < n; i++) {
        float w = poly[i].w;
        if (w <= 1e-6f) w = 1e-6f;
        float oow = 1.0f / w;
        sv[i].x = vx + (poly[i].x * oow - cx0) / m_vp.dvClipWidth * vw;
        sv[i].y = vy + (cy1 - poly[i].y * oow) / m_vp.dvClipHeight * vh;
        sv[i].z = poly[i].z * oow;
        sv[i].oow = oow;
        sv[i].uow = poly[i].u * oow;
        sv[i].vow = poly[i].v * oow;
    }
    // Culling uses the winding of the whole (convex) polygon on screen.
    float area = 0;
    for (int i = 0; i < n; i++) {
        const ScrV& p = sv[i];
        const ScrV& q = sv[(i + 1) % n];
        area += p.x * q.y - q.x * p.y;
    }
    DWORD cull = m_rs[D3DRENDERSTATE_CULLMODE];
    if (cull == D3DCULL_CW && area > 0) return;
    if (cull == D3DCULL_CCW && area < 0) return;
    if (area == 0) return;
    for (int i = 1; i + 1 < n; i++) Queue(sv[0], sv[i], sv[i + 1]);
}


// ---------------------------------------------------------------- rasteriser
// Triangles are queued with a snapshot of the state they need and drawn when
// the batch is flushed (state change, Clear, EndScene). A batch is split
// across worker threads by interleaved scanlines, so every pixel still sees
// its triangles in submission order.

namespace {

inline bool Cmp(DWORD func, float a, float b)
{
    switch (func) {
    case D3DCMP_NEVER: return false;
    case D3DCMP_LESS: return a < b;
    case D3DCMP_EQUAL: return a == b;
    case D3DCMP_LESSEQUAL: return a <= b;
    case D3DCMP_GREATER: return a > b;
    case D3DCMP_NOTEQUAL: return a != b;
    case D3DCMP_GREATEREQUAL: return a >= b;
    default: return true;
    }
}

inline bool CmpI(DWORD func, int a, int b)
{
    switch (func) {
    case D3DCMP_NEVER: return false;
    case D3DCMP_LESS: return a < b;
    case D3DCMP_EQUAL: return a == b;
    case D3DCMP_LESSEQUAL: return a <= b;
    case D3DCMP_GREATER: return a > b;
    case D3DCMP_NOTEQUAL: return a != b;
    case D3DCMP_GREATEREQUAL: return a >= b;
    default: return true;
    }
}

struct Texel {
    int a, r, g, b;
};

// Point or bilinear sample from one level; u, v in 16.16 texel units. With
// `weighted`, colour is averaged over opaque texels only, so transparent
// texels do not bleed their colour into the edges.
inline void Sample(const TexData* t, int lvl, int64_t fu, int64_t fv, bool bilinear, bool weighted, Texel& o)
{
    const int w = t->w[lvl], h = t->h[lvl];
    const uint32_t* px = t->px[lvl].data();
    if (!bilinear) {
        int x = (int)(fu >> 16), y = (int)(fv >> 16);
        x = x < 0 ? 0 : (x >= w ? w - 1 : x);
        y = y < 0 ? 0 : (y >= h ? h - 1 : y);
        uint32_t c = px[y * w + x];
        o.a = c >> 24;
        o.r = (c >> 16) & 255;
        o.g = (c >> 8) & 255;
        o.b = c & 255;
        return;
    }
    fu -= 32768;
    fv -= 32768;
    int x0 = (int)(fu >> 16), y0 = (int)(fv >> 16);
    int fx = (int)((fu >> 8) & 255), fy = (int)((fv >> 8) & 255);
    int x1 = x0 + 1, y1 = y0 + 1;
    x0 = x0 < 0 ? 0 : (x0 >= w ? w - 1 : x0);
    x1 = x1 < 0 ? 0 : (x1 >= w ? w - 1 : x1);
    y0 = y0 < 0 ? 0 : (y0 >= h ? h - 1 : y0);
    y1 = y1 < 0 ? 0 : (y1 >= h ? h - 1 : y1);
    uint32_t c[4] = {px[y0 * w + x0], px[y0 * w + x1], px[y1 * w + x0], px[y1 * w + x1]};
    int wt[4] = {(256 - fx) * (256 - fy), fx * (256 - fy), (256 - fx) * fy, fx * fy};
    int A = 0;
    for (int i = 0; i < 4; i++) A += wt[i] * (int)(c[i] >> 24);
    o.a = A >> 16;
    if (weighted) {
        unsigned R = 0, G = 0, B = 0, W = 0;
        for (int i = 0; i < 4; i++) {
            unsigned k = (unsigned)(wt[i] >> 8) * (c[i] >> 24);
            R += k * ((c[i] >> 16) & 255);
            G += k * ((c[i] >> 8) & 255);
            B += k * (c[i] & 255);
            W += k;
        }
        if (W) {
            o.r = (int)(R / W);
            o.g = (int)(G / W);
            o.b = (int)(B / W);
        } else {
            o.r = o.g = o.b = 0;
        }
    } else {
        int R = 0, G = 0, B = 0;
        for (int i = 0; i < 4; i++) {
            R += wt[i] * (int)((c[i] >> 16) & 255);
            G += wt[i] * (int)((c[i] >> 8) & 255);
            B += wt[i] * (int)(c[i] & 255);
        }
        o.r = R >> 16;
        o.g = G >> 16;
        o.b = B >> 16;
    }
}

inline int Blend(DWORD f, int a)
{
    switch (f) {
    case D3DBLEND_ZERO: return 0;
    case D3DBLEND_SRCALPHA: return a;
    case D3DBLEND_INVSRCALPHA: return 255 - a;
    default: return 255;
    }
}

}  // namespace

struct SoftBatchState {
    const TexData* tex;
    bool zEnable, zWrite, aTest, cKey, blend, weighted, fog;
    DWORD zFunc, aFunc, srcB, dstB, magF, minF, mipF;
    int aRef;
    float fogEnd, fogScale;
    int fogR, fogG, fogB;
    int sx0, sy0, sx1, sy1;
    uint32_t* fb;
    int pitch;
    float* depth;
    int dpitch;
};

static void RasterTri(const SoftBatchState& S, const DIRECT3DDEVICE3::ScrV& v0, const DIRECT3DDEVICE3::ScrV& v1,
                      const DIRECT3DDEVICE3::ScrV& v2, int lane, int lanes)
{
    typedef DIRECT3DDEVICE3::ScrV ScrV;
    float det = (v1.x - v0.x) * (v2.y - v0.y) - (v2.x - v0.x) * (v1.y - v0.y);
    if (fabsf(det) < 1e-8f) return;
    float idet = 1.0f / det;
    auto grad = [&](float f0, float f1, float f2, float& dx, float& dy) {
        dx = ((f1 - f0) * (v2.y - v0.y) - (f2 - f0) * (v1.y - v0.y)) * idet;
        dy = ((f2 - f0) * (v1.x - v0.x) - (f1 - f0) * (v2.x - v0.x)) * idet;
    };
    float dzx, dzy, dox, doy, dux, duy, dvx, dvy;
    grad(v0.z, v1.z, v2.z, dzx, dzy);
    grad(v0.oow, v1.oow, v2.oow, dox, doy);
    grad(v0.uow, v1.uow, v2.uow, dux, duy);
    grad(v0.vow, v1.vow, v2.vow, dvx, dvy);
    const ScrV* sv[3] = {&v0, &v1, &v2};
    if (sv[0]->y > sv[1]->y) std::swap(sv[0], sv[1]);
    if (sv[1]->y > sv[2]->y) std::swap(sv[1], sv[2]);
    if (sv[0]->y > sv[1]->y) std::swap(sv[0], sv[1]);
    const ScrV &t = *sv[0], &m = *sv[1], &b = *sv[2];
    int yStart = (int)ceilf(t.y - 0.5f), yEnd = (int)ceilf(b.y - 0.5f);
    if (yStart < S.sy0) yStart = S.sy0;
    if (yEnd > S.sy1) yEnd = S.sy1;
    // First scanline of this lane.
    int r = ((yStart % lanes) + lanes) % lanes;
    yStart += (lane - r + lanes) % lanes;
    if (yStart >= yEnd) return;

    const TexData* tex = S.tex;
    const float tw = tex ? (float)tex->w[0] : 1, th = tex ? (float)tex->h[0] : 1;
    const int maxLvl = tex ? tex->mips - 1 : 0;
    const float invLong = (b.y != t.y) ? 1.0f / (b.y - t.y) : 0;
    const int SPAN = 16;

    for (int y = yStart; y < yEnd; y += lanes) {
        float py = y + 0.5f;
        float xa = t.x + (b.x - t.x) * (py - t.y) * invLong;
        float xb;
        if (py < m.y) xb = (m.y != t.y) ? t.x + (m.x - t.x) * (py - t.y) / (m.y - t.y) : m.x;
        else xb = (b.y != m.y) ? m.x + (b.x - m.x) * (py - m.y) / (b.y - m.y) : m.x;
        float xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        int x0 = (int)ceilf(xl - 0.5f), x1 = (int)ceilf(xr - 0.5f);
        if (x0 < S.sx0) x0 = S.sx0;
        if (x1 > S.sx1) x1 = S.sx1;
        if (x0 >= x1) continue;
        uint32_t* row = S.fb + (size_t)y * S.pitch;
        float* drow = S.depth + (size_t)y * S.dpitch;
        float ex = x0 + 0.5f - v0.x, ey = py - v0.y;
        float z = v0.z + ex * dzx + ey * dzy;
        float oow = v0.oow + ex * dox + ey * doy;
        float uow = v0.uow + ex * dux + ey * duy;
        float vow = v0.vow + ex * dvx + ey * dvy;
        float w0 = oow > 1e-12f ? 1.0f / oow : 1e12f;
        float u0 = uow * w0, vv0 = vow * w0;
        for (int xs = x0; xs < x1; xs += SPAN) {
            int n = x1 - xs < SPAN ? x1 - xs : SPAN;
            float oow1 = oow + dox * n, uow1 = uow + dux * n, vow1 = vow + dvx * n;
            float w1 = oow1 > 1e-12f ? 1.0f / oow1 : 1e12f;
            float u1 = uow1 * w1, vv1 = vow1 * w1;
            float inv = 1.0f / n;
            float du = (u1 - u0) * inv, dv = (vv1 - vv0) * inv, dw = (w1 - w0) * inv;
            // Level of detail for the span, from the footprint at its middle.
            int lvlA = 0, lvlB = 0, frac = 0;
            bool bil = false;
            if (tex) {
                float wm = (w0 + w1) * 0.5f, um = (u0 + u1) * 0.5f, vm = (vv0 + vv1) * 0.5f;
                float a = du * tw, bq = dv * th;
                float c = wm * (duy - um * doy) * tw, d = wm * (dvy - vm * doy) * th;
                float rho2 = std::max(a * a + bq * bq, c * c + d * d);
                float lod = rho2 > 0 ? 0.5f * log2f(rho2) : -8.0f;
                if (!(lod < 16.0f)) lod = 16.0f;
                if (lvlA < 0) lvlA = 0;
                if (lod <= 0 || S.mipF == D3DTFP_NONE || maxLvl == 0) {
                    bil = (lod <= 0 ? S.magF : S.minF) >= D3DTFG_LINEAR;
                } else if (S.mipF == D3DTFP_POINT || lod >= maxLvl) {
                    lvlA = lvlB = (int)(lod + 0.5f);
                    if (lvlA > maxLvl || lvlA < 0) lvlA = lvlB = maxLvl;
                    bil = S.minF >= D3DTFN_LINEAR;
                } else {
                    lvlA = (int)lod;
                    lvlB = lvlA + 1;
                    frac = (int)((lod - lvlA) * 256);
                    bil = S.minF >= D3DTFN_LINEAR;
                }
            }
            float u = u0, v = vv0, w = w0;
            for (int x = xs; x < xs + n; x++, z += dzx, u += du, v += dv, w += dw) {
                if (S.zEnable && !Cmp(S.zFunc, z, drow[x])) continue;
                int sa = 255, sr = 255, sg = 255, sb = 255;
                if (tex) {
                    Texel A;
                    int64_t fu = (int64_t)(u * tw * 65536.0f), fv = (int64_t)(v * th * 65536.0f);
                    Sample(tex, lvlA, fu >> lvlA, fv >> lvlA, bil, S.weighted, A);
                    if (frac) {
                        Texel B;
                        Sample(tex, lvlB, fu >> lvlB, fv >> lvlB, bil, S.weighted, B);
                        int ka = 256 - frac, kb = frac;
                        if (S.weighted) {
                            int wa = A.a * ka, wb = B.a * kb, W = wa + wb;
                            if (W) {
                                A.r = (A.r * wa + B.r * wb) / W;
                                A.g = (A.g * wa + B.g * wb) / W;
                                A.b = (A.b * wa + B.b * wb) / W;
                            }
                        } else {
                            A.r = (A.r * ka + B.r * kb) >> 8;
                            A.g = (A.g * ka + B.g * kb) >> 8;
                            A.b = (A.b * ka + B.b * kb) >> 8;
                        }
                        A.a = (A.a * ka + B.a * kb) >> 8;
                    }
                    sa = A.a;
                    sr = A.r;
                    sg = A.g;
                    sb = A.b;
                }
                if (S.cKey && sa == 0) continue;
                if (S.aTest && !CmpI(S.aFunc, sa, S.aRef)) continue;
                if (S.fog) {
                    float f = (S.fogEnd - w) * S.fogScale;
                    int fi = f <= 0 ? 0 : (f >= 1 ? 256 : (int)(f * 256));
                    sr = (sr * fi + S.fogR * (256 - fi)) >> 8;
                    sg = (sg * fi + S.fogG * (256 - fi)) >> 8;
                    sb = (sb * fi + S.fogB * (256 - fi)) >> 8;
                }
                if (S.blend) {
                    int fs = Blend(S.srcB, sa), fd = Blend(S.dstB, sa);
                    uint32_t dpx = row[x];
                    sr = (sr * fs + (int)((dpx >> 16) & 255) * fd + 127) / 255;
                    sg = (sg * fs + (int)((dpx >> 8) & 255) * fd + 127) / 255;
                    sb = (sb * fs + (int)(dpx & 255) * fd + 127) / 255;
                    if (sr > 255) sr = 255;
                    if (sg > 255) sg = 255;
                    if (sb > 255) sb = 255;
                }
                row[x] = (uint32_t)sr << 16 | (uint32_t)sg << 8 | (uint32_t)sb;
                if (S.zWrite) drow[x] = z;
            }
            oow = oow1;
            uow = uow1;
            vow = vow1;
            w0 = w1;
            u0 = u1;
            vv0 = vv1;
        }
    }
}

// ---------------------------------------------------------------- batching
namespace {
struct Pool {
    std::vector<std::thread> threads;
    std::mutex mu;
    std::condition_variable cv, done;
    std::function<void(int, int)> job;
    int lanes = 1;
    uint64_t gen = 0;
    int pending = 0;
    bool quit = false;

    explicit Pool(int n)
    {
        lanes = n;
        for (int i = 1; i < n; i++)
            threads.emplace_back([this, i]() {
                uint64_t seen = 0;
                for (;;) {
                    std::function<void(int, int)> j;
                    {
                        std::unique_lock<std::mutex> l(mu);
                        cv.wait(l, [&]() { return quit || gen != seen; });
                        if (quit) return;
                        seen = gen;
                        j = job;
                    }
                    j(i, lanes);
                    std::lock_guard<std::mutex> l(mu);
                    if (--pending == 0) done.notify_all();
                }
            });
    }
    ~Pool()
    {
        {
            std::lock_guard<std::mutex> l(mu);
            quit = true;
        }
        cv.notify_all();
        for (auto& t : threads) t.join();
    }
    void Run(const std::function<void(int, int)>& f)
    {
        if (lanes == 1) {
            f(0, 1);
            return;
        }
        {
            std::lock_guard<std::mutex> l(mu);
            job = f;
            pending = lanes - 1;
            gen++;
        }
        cv.notify_all();
        f(0, lanes);
        std::unique_lock<std::mutex> l(mu);
        done.wait(l, [&]() { return pending == 0; });
    }
};

Pool& ThePool()
{
    static Pool* p = nullptr;
    if (!p) {
        int n = (int)std::thread::hardware_concurrency();
        if (const char* e = getenv("SP2_THREADS")) n = atoi(e);
        if (n < 1) n = 1;
        if (n > 8) n = 8;
        p = new Pool(n);
    }
    return *p;
}
}  // namespace

void DIRECT3DDEVICE3::Queue(const ScrV& a, const ScrV& b, const ScrV& c)
{
    m_Batch.push_back(a);
    m_Batch.push_back(b);
    m_Batch.push_back(c);
    if (m_Batch.size() >= 3 * 4096) Flush();
}

void DIRECT3DDEVICE3::Flush()
{
    if (m_Batch.empty()) return;
    SoftBatchState S;
    S.tex = m_pTex;
    if (S.tex && (S.tex->mips <= 0 || S.tex->px[0].empty())) S.tex = NULL;
    S.zEnable = m_rs[D3DRENDERSTATE_ZENABLE] != D3DZB_FALSE;
    S.zWrite = S.zEnable && m_rs[D3DRENDERSTATE_ZWRITEENABLE];
    S.zFunc = m_rs[D3DRENDERSTATE_ZFUNC];
    S.aTest = m_rs[D3DRENDERSTATE_ALPHATESTENABLE] != 0;
    S.aFunc = m_rs[D3DRENDERSTATE_ALPHAFUNC];
    S.aRef = (int)(m_rs[D3DRENDERSTATE_ALPHAREF] & 255);
    S.cKey = m_rs[D3DRENDERSTATE_COLORKEYENABLE] != 0;
    S.blend = m_rs[D3DRENDERSTATE_ALPHABLENDENABLE] != 0;
    S.srcB = m_rs[D3DRENDERSTATE_SRCBLEND];
    S.dstB = m_rs[D3DRENDERSTATE_DESTBLEND];
    if (S.blend && S.srcB == D3DBLEND_ONE && S.dstB == D3DBLEND_ZERO) S.blend = false;
    S.weighted = S.aTest || S.cKey || S.blend;
    S.fog = m_rs[D3DRENDERSTATE_FOGENABLE] && m_rs[D3DRENDERSTATE_FOGTABLEMODE] == D3DFOG_LINEAR;
    float fs, fe;
    memcpy(&fs, &m_rs[D3DRENDERSTATE_FOGSTART], 4);
    memcpy(&fe, &m_rs[D3DRENDERSTATE_FOGEND], 4);
    S.fogEnd = fe;
    S.fogScale = fe != fs ? 1.0f / (fe - fs) : 0;
    DWORD fc = m_rs[D3DRENDERSTATE_FOGCOLOR];
    S.fogR = (fc >> 16) & 255;
    S.fogG = (fc >> 8) & 255;
    S.fogB = fc & 255;
    S.magF = m_tss[0][D3DTSS_MAGFILTER];
    S.minF = m_tss[0][D3DTSS_MINFILTER];
    S.mipF = m_tss[0][D3DTSS_MIPFILTER];
    S.sx0 = (int)m_vp.dwX;
    S.sy0 = (int)m_vp.dwY;
    S.sx1 = S.sx0 + (int)m_vp.dwWidth;
    S.sy1 = S.sy0 + (int)m_vp.dwHeight;
    if (S.sx0 < 0) S.sx0 = 0;
    if (S.sy0 < 0) S.sy0 = 0;
    if (S.sx1 > m_pTarget->width) S.sx1 = m_pTarget->width;
    if (S.sy1 > m_pTarget->height) S.sy1 = m_pTarget->height;
    S.fb = m_pTarget->pixels;
    S.pitch = m_pTarget->width;
    S.depth = m_Depth.data();
    S.dpitch = m_iDepthW;
    const std::vector<ScrV>& tris = m_Batch;
    size_t n = tris.size();
    // Small batches are not worth waking the workers for.
    if (n < 3 * 8) {
        for (size_t i = 0; i + 2 < n; i += 3) RasterTri(S, tris[i], tris[i + 1], tris[i + 2], 0, 1);
    } else {
        ThePool().Run([&](int lane, int lanes) {
            for (size_t i = 0; i + 2 < n; i += 3) RasterTri(S, tris[i], tris[i + 1], tris[i + 2], lane, lanes);
        });
    }
    m_Batch.clear();
}
