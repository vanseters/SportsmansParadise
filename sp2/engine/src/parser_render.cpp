// SD3D6Parser rendering: sky, terrain, trees, actors/overlays and the
// view models, drawn through the software Direct3D device exactly as the
// original issued them (same states, primitives and vertex layouts).
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "SD3D6Parser.h"
#include "softd3d.h"
#include "texdata.h"
#include "parser_util.h"
#undef min
#undef max

#define DEV (m_pRaster->m_pd3dDev)
#define GRP_MARK 0x4000

static const DWORD FVF = D3DFVF_XYZ | D3DFVF_TEX1;

static inline LPDIRECT3DTEXTURE2 Tex(STexture* t) { return t ? t->m_phImage : NULL; }

void SD3D6Parser::RenderFrame()
{
    if (!IsRenderActive()) return;
    if (m_iSessType == HuntView) Hunt_RenderFrame();
}

#include <chrono>
static double s_prof[6];
static int s_profFrames;
static inline double NowMs()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void SD3D6Parser::Hunt_RenderFrame(void)
{
    static const bool prof = getenv("SP2_PROF") != NULL;
    double t0 = prof ? NowMs() : 0;
    Hunt_GenBackground();
    m_pRaster->ClearZBuffer();
    double t1 = prof ? NowMs() : 0;
    Hunt_GenQuads();
    Hunt_GenDebugs();
    double t2 = prof ? NowMs() : 0;
    m_pRaster->ClearZBuffer();
    Hunt_GenViewModels();
    if (prof) {
        double t3 = NowMs();
        s_prof[0] += t1 - t0;
        s_prof[1] += t2 - t1;
        s_prof[2] += t3 - t2;
        if (++s_profFrames == 50) {
            fprintf(stderr, "[prof] sky %.2f quads %.2f view %.2f ms/frame (terrain %.2f actors %.2f trees %.2f) quads=%d\n", s_prof[0] / 50,
                    s_prof[1] / 50, s_prof[2] / 50, s_prof[3] / 50, s_prof[4] / 50, s_prof[5] / 50, m_iNumQuads);
            memset(s_prof, 0, sizeof(s_prof));
            s_profFrames = 0;
        }
    }
}

void SD3D6Parser::Hunt_GenDebugs(void) {}

// Selects a texture with the states its transparency needs: alpha test
// (plus blending when softening) for transparent textures with alpha
// formats, colour key otherwise, and plain texturing for opaque ones.
void SD3D6Parser::Helper_SetTexture(STexture* Txt)
{
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREADDRESS, 3);
    DEV->SetTextureStageState(0, D3DTSS_ADDRESS, 3);
    DEV->SetTextureStageState(1, D3DTSS_COLOROP, 1);
    DEV->SetRenderState(D3DRENDERSTATE_SUBPIXEL, TRUE);
    DEV->SetTextureStageState(0, D3DTSS_COLORARG1, 2);
    DEV->SetTextureStageState(0, D3DTSS_COLOROP, 2);
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE);
    if (Txt->m_iTransIndex != -1 && m_HuntConfig.m_bUsedAlpha == 1) {
        DEV->SetTextureStageState(0, D3DTSS_MINFILTER, m_iMinFilterA);
        DEV->SetTextureStageState(0, D3DTSS_MAGFILTER, m_iMagFilterA);
        DEV->SetTextureStageState(0, D3DTSS_MIPFILTER, m_iMIPFilterA);
        DEV->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, FALSE);
        if (m_HuntConfig.m_bUsedSoften == 1) {
            DEV->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
            DEV->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
        } else {
            DEV->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
            DEV->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
        }
        DEV->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHAREF, 0);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_NOTEQUAL);
    } else if (Txt->m_iTransIndex != -1) {
        DEV->SetTextureStageState(0, D3DTSS_MINFILTER, m_iMinFilter);
        DEV->SetTextureStageState(0, D3DTSS_MAGFILTER, m_iMagFilter);
        DEV->SetTextureStageState(0, D3DTSS_MIPFILTER, m_iMIPFilter);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, TRUE);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
        DEV->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
    } else {
        DEV->SetTextureStageState(0, D3DTSS_MINFILTER, m_iMinFilterA);
        DEV->SetTextureStageState(0, D3DTSS_MAGFILTER, m_iMagFilterA);
        DEV->SetTextureStageState(0, D3DTSS_MIPFILTER, m_iMIPFilterA);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
        DEV->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
    }
    DEV->SetTexture(0, Txt->m_phImage);
}

// The sky box is drawn around the eye at half the far distance, or the
// view is cleared to the map's solid colour when there is no sky.
void SD3D6Parser::Hunt_GenBackground(void)
{
    if (m_HuntConfig.m_iSkyQuality == 0) {
        m_pRaster->ClearDrawBuffer(m_dwBackColor);
        return;
    }
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
    DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
    DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
    DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SUBPIXEL, TRUE);
    DEV->SetTextureStageState(0, D3DTSS_COLORARG1, 2);
    DEV->SetTextureStageState(0, D3DTSS_COLOROP, 2);
    DEV->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
    DEV->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ZERO);
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREADDRESS, 3);
    DEV->SetTextureStageState(0, D3DTSS_ADDRESS, 3);
    DEV->SetTextureStageState(0, D3DTSS_MINFILTER, m_iMinFilterA);
    DEV->SetTextureStageState(0, D3DTSS_MAGFILTER, m_iMagFilterA);
    DEV->SetTextureStageState(0, D3DTSS_MIPFILTER, m_iMIPFilterA);
    DEV->SetTextureStageState(1, D3DTSS_COLOROP, 1);
    DEV->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE);
    if (m_HuntConfig.m_bUsedFog == 1) DEV->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);
    m_pRaster->SetCameraPos(0, 0, 0);
    m_pRaster->CalcCamera();
    float d = m_Camera.m_fFar * 0.5f;
    const float hi = 0.999000013f;
    SD3D6Vert* v = m_Triangles;
    auto quad = [&](STexture* t, const float (*p)[5]) {
        DEV->SetTexture(0, Tex(t));
        for (int i = 0; i < 4; i++) {
            v[i].m_fX = p[i][0];
            v[i].m_fY = p[i][1];
            v[i].m_fZ = p[i][2];
            v[i].m_fU = p[i][3];
            v[i].m_fV = p[i][4];
        }
        DEV->BeginScene();
        DEV->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, v, 4, D3DDP_DONOTLIGHT);
        DEV->EndScene();
    };
    const float top[4][5] = {{-d, d, d, hi, hi}, {-d, d, -d, 0, hi}, {d, d, d, hi, 0}, {d, d, -d, 0, 0}};
    quad(m_pBackPanes[4], top);
    const float front[4][5] = {{-d, d, d, 0, 0}, {-d, -d, d, 0, hi}, {d, d, d, hi, 0}, {d, -d, d, hi, hi}};
    quad(m_pBackPanes[0], front);
    const float right[4][5] = {{d, d, d, 0, 0}, {d, -d, d, 0, hi}, {d, d, -d, hi, 0}, {d, -d, -d, hi, hi}};
    quad(m_pBackPanes[3], right);
    const float back[4][5] = {{d, d, -d, 0, 0}, {d, -d, -d, 0, hi}, {-d, d, -d, hi, 0}, {-d, -d, -d, hi, hi}};
    quad(m_pBackPanes[2], back);
    const float left[4][5] = {{-d, d, -d, 0, 0}, {-d, -d, -d, 0, hi}, {-d, d, d, hi, 0}, {-d, -d, d, hi, hi}};
    quad(m_pBackPanes[1], left);
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, m_pRaster->m_dwDepthType);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    m_pRaster->SetCameraPos(m_Camera.m_fX, m_Camera.m_fY, m_Camera.m_fZ);
    m_pRaster->CalcCamera();
    if (m_HuntConfig.m_bUsedFog == 1) DEV->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
}

// Collects the map quads inside the view: three bands (the far arc, the
// middle and the sides back to a point behind the eye) are swept with
// scanlines every 192 units and each quad met is listed once.
void SD3D6Parser::Hunt_GenQuads(void)
{
    memset(mark, 0, sizeof(mark));
    double yaw = m_Camera.m_fYaw;
    double fov = m_Camera.m_fFOV;
    double cx = m_Camera.m_fX;
    double cz = m_Camera.m_fZ;
    double dist = (double)m_HuntConfig.m_iTerrainDist;
    if (cx < 8) cx = 8.0;
    if (cz < 8) cz = 8.0;
    if (cx > 65271) cx = 65271.0;
    if (cz > 65271) cz = 65271.0;
    double wide = ((fov + 28) / 2) * 3.14159265 / 180;
    double half = ((fov + 28) / 2) * 3.14159265 / 360;
    double farD = dist * 128;
    double bx = cx - sin(yaw) * 512, bz = cz - cos(yaw) * 512;
    double p0x = sin(yaw) * farD + cx, p0z = cos(yaw) * farD + cz;
    double p1x = sin(yaw - half) * farD + cx, p1z = cos(yaw - half) * farD + cz;
    double p2x = sin(yaw + half) * farD + cx, p2z = cos(yaw + half) * farD + cz;
    double p3x = sin(yaw - wide) * farD + cx, p3z = cos(yaw - wide) * farD + cz;
    double p4x = sin(yaw + wide) * farD + cx, p4z = cos(yaw + wide) * farD + cz;
    double lx = p0x, lz = p0z, rx = p0x, rz = p0z;
    const int quadMax = ParserQuadCapacity(m_HuntConfig.m_iTerrainDist);
    m_iNumQuads = m_iNumQuads2 = m_iNumQuads3 = 0;
    auto band = [&](double ldx, double ldz, double rdx, double rdz) {
        double a = hypot(ldx, ldz), b = hypot(rdx, rdz);
        if (b > a) a = b;
        int steps = ParserFtol(a / 128 + 2);
        ldx /= steps;
        ldz /= steps;
        rdx /= steps;
        rdz /= steps;
        for (int i = 0; i < steps; i++) {
            double span = fabs(rx - lx);
            double sz = fabs(rz - lz);
            if (sz > span) span = sz;
            double seg = span / 192;
            int n = ParserFtol(ceil(seg));
            double sx = (rx - lx) / seg, szz = (rz - lz) / seg;
            double x = lx, z = lz;
            for (int k = 0; k <= n; k++, x += sx, z += szz) {
                int qx = ParserFtol(x / 256), qz = ParserFtol(z / 256);
                if (qz < 0 || qx < 0 || qz > 0xfe || qx > 0xfe) continue;
                int q = (qz << 8) + qx;
                if (mark[q]) continue;
                if (m_iNumQuads < quadMax) m_QuadList[m_iNumQuads++] = (unsigned short)q;
                mark[q] = 1;
            }
            lx += ldx;
            lz += ldz;
            rx += rdx;
            rz += rdz;
        }
    };
    band(p1x - p0x, p1z - p0z, p2x - p0x, p2z - p0z);
    band(p3x - p1x, p3z - p1z, p4x - p2x, p4z - p2z);
    band(bx - p3x, bz - p3z, bx - p4x, bz - p4z);
    memcpy(m_QuadList3, m_QuadList, m_iNumQuads * 2);
    memcpy(m_QuadList2, m_QuadList, m_iNumQuads * 2);
    m_iNumQuads3 = m_iNumQuads;
    m_iNumQuads2 = m_iNumQuads;
    static const bool prof = getenv("SP2_PROF") != NULL;
    double t0 = prof ? NowMs() : 0;
    Hunt_GenTerrain();
    double t1 = prof ? NowMs() : 0;
    Hunt_GenActors();
    double t2 = prof ? NowMs() : 0;
    Hunt_GenTrees();
    if (prof) {
        s_prof[3] += t1 - t0;
        s_prof[4] += t2 - t1;
        s_prof[5] += NowMs() - t2;
    }
    m_iNumQuads3 = 0;
    m_iNumQuads2 = 0;
}

// Terrain quads are drawn as two-triangle strips, batched by texture.
void SD3D6Parser::Hunt_GenTerrain(void)
{
    unsigned short* list = m_SortQuads;
    unsigned short* rest = m_SwapQuads;
    if (m_iNumQuads <= 0) return;
    memcpy(list, m_QuadList, m_iNumQuads * 2);
    int count = m_iNumQuads;
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, m_pRaster->m_dwDepthType);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
    DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
    DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
    DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
    DEV->SetLightState(D3DLIGHTSTATE_COLORVERTEX, FALSE);
    DEV->SetLightState(D3DLIGHTSTATE_COLORMODEL, 2);
    SD3D6Vert* v = m_Triangles;
    for (;;) {
        short tex = m_Quads[list[0]].m_iTexture;
        Helper_SetTexture(m_Textures[tex]->m_pTexture);
        DEV->BeginScene();
        int left = 0;
        for (int i = 0; i < count; i++) {
            unsigned short q = list[i];
            if (m_Quads[q].m_iTexture != tex) {
                rest[left++] = q;
                continue;
            }
            int i00 = q, i01 = q + 1, i10 = q + 0x100, i11 = q + 0x101;
            float x = m_XYLookup[q & 0xff], z = m_XYLookup[q >> 8];
            const float* uv = m_UVLookup[m_Quads[q].m_bUV];
            v[0].m_fX = x;
            v[0].m_fY = m_fHeight[i00];
            v[0].m_fZ = z;
            v[0].m_fU = uv[6];
            v[0].m_fV = uv[7];
            v[1].m_fX = x + 256;
            v[1].m_fY = m_fHeight[i01];
            v[1].m_fZ = z;
            v[1].m_fU = uv[4];
            v[1].m_fV = uv[5];
            v[2].m_fX = x;
            v[2].m_fY = m_fHeight[i10];
            v[2].m_fZ = z + 256;
            v[2].m_fU = uv[0];
            v[2].m_fV = uv[1];
            v[3].m_fX = x + 256;
            v[3].m_fY = m_fHeight[i11];
            v[3].m_fZ = z + 256;
            v[3].m_fU = uv[2];
            v[3].m_fV = uv[3];
            DEV->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, v, 4, D3DDP_DONOTLIGHT);
        }
        DEV->EndScene();
        if (left == 0) break;
        count = left;
        unsigned short* t = list;
        list = rest;
        rest = t;
    }
}

static int TreeCompare(const void* a, const void* b)
{
    return ((const SD3D6Tree*)a)->m_iDist < ((const SD3D6Tree*)b)->m_iDist ? 1 : -1;
}

// Trees are camera-facing billboards. With softened (blended) edges they
// are sorted far to near; otherwise they are batched by texture.
void SD3D6Parser::Hunt_GenTrees(void)
{
    int n = 0;
    SD3D6Tree* trees = m_SortTrees;
    bool sorted = m_HuntConfig.m_bUsedSoften == 1;
    float ex = m_Camera.m_fX, ez = m_Camera.m_fZ;
    for (int i = 0; i < m_iNumQuads3; i++) {
        unsigned short q = m_QuadList3[i];
        const SD3D6Quad& Q = m_Quads[q];
        if (Q.m_bNumTrees < 1) continue;
        float bx = m_XYLookup[q % 256], bz = m_XYLookup[q >> 8];
        for (int t = 0; t < Q.m_bNumTrees; t++) {
            SD3D6Tree& T = trees[n++];
            T.m_fScale = Q.m_fTreeScale[t];
            T.m_iTexture = Q.m_iTreeType[t];
            T.m_fPos[0] = bx + m_TreeLookup[Q.m_bTreeLoc[t][0]];
            T.m_fPos[1] = Q.m_fTreeY[t];
            T.m_fPos[2] = bz + m_TreeLookup[Q.m_bTreeLoc[t][1]];
            if (sorted) {
                float dx = ex - T.m_fPos[0], dz = ez - T.m_fPos[2];
                T.m_iDist = ParserFtol(dx * dx + dz * dz);
            }
        }
    }
    if (sorted) qsort(trees, n, sizeof(SD3D6Tree), TreeCompare);
    if (n == 0) return;
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, m_pRaster->m_dwDepthType);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
    DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
    DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
    float s = (float)sin(m_Camera.m_fYaw), c = (float)(cos(m_Camera.m_fYaw) * -1.0);
    SD3D6Vert* v = m_Triangles;
    v[0].m_fU = 0.995000005f;
    v[0].m_fV = 0.00499999989f;
    v[1].m_fU = 0.00499999989f;
    v[1].m_fV = 0.00499999989f;
    v[2].m_fU = 0.995000005f;
    v[2].m_fV = 0.995000005f;
    v[3].m_fU = 0.00499999989f;
    v[3].m_fV = 0.995000005f;
    double tw = 0, th = 0;
    auto select = [&](short tex) {
        STexture* t = m_Textures[tex]->m_pTexture;
        Helper_SetTexture(t);
        tw = (double)t->GetWidth();
        th = (double)t->GetHeight();
    };
    auto draw = [&](const SD3D6Tree& T) {
        float sc = T.m_fScale, zs = s, xs = c;
        if (sc < 0) {
            sc *= -1.0f;
            zs *= -1.0f;
            xs *= -1.0f;
        }
        float h = (float)(sc * th / 128);
        sc = (float)(sc * tw / 256);
        xs *= sc;
        zs *= sc;
        v[0].m_fX = v[2].m_fX = T.m_fPos[0] - xs;
        v[1].m_fX = v[3].m_fX = T.m_fPos[0] + xs;
        v[0].m_fY = v[1].m_fY = T.m_fPos[1] + h;
        v[2].m_fY = v[3].m_fY = T.m_fPos[1];
        v[0].m_fZ = v[2].m_fZ = T.m_fPos[2] - zs;
        v[1].m_fZ = v[3].m_fZ = T.m_fPos[2] + zs;
        DEV->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, v, 4, D3DDP_DONOTLIGHT);
    };
    if (sorted) {
        short cur = trees[0].m_iTexture;
        select(cur);
        DEV->BeginScene();
        for (int i = 0; i < n; i++) {
            if (trees[i].m_iTexture != cur) {
                DEV->EndScene();
                cur = trees[i].m_iTexture;
                select(cur);
                DEV->BeginScene();
            }
            draw(trees[i]);
        }
        DEV->EndScene();
        return;
    }
    for (;;) {
        short cur = trees[0].m_iTexture;
        select(cur);
        DEV->BeginScene();
        int left = 0;
        for (int i = 0; i < n; i++) {
            if (trees[i].m_iTexture == cur) draw(trees[i]);
            else trees[left++] = trees[i];
        }
        DEV->EndScene();
        if (left == 0) break;
        n = left;
    }
}

// Picks the frame (and the next one plus a blend factor when animations
// are interpolated) an SSM handle shows now.
static void SelectFrames(SSMHandle* h, BOOL interp, SSMFrame*& f1, SSMFrame*& f2, float& tween)
{
    SSMObject* ssm = h->m_pSSM;
    f2 = NULL;
    tween = 0;
    if (h->IsAutomatic()) {
        int a = h->m_iCurAnim;
        SSMAnim* an = ssm->m_Anims[a];
        int frm = h->m_Anims[a]->m_iCurFrame;
        int nxt = frm + 1;
        f1 = ssm->m_Frames[an->m_Frames[frm]];
        if (nxt > 0 && nxt < an->m_iNumFrames) {
            f2 = ssm->m_Frames[an->m_Frames[nxt]];
            tween = h->m_Anims[a]->m_fCurFTime / an->m_Times[frm];
        }
    } else {
        f1 = ssm->m_Frames[h->m_iManFrame];
    }
    if (!interp) {
        f2 = NULL;
        tween = 0;
    }
}

// Marks the groups to draw: visible, present in the frame, with triangles
// and a skin.
static int MarkGroups(SSMHandle* h, SSMFrame* f, DWORD* flags)
{
    SSMObject* ssm = h->m_pSSM;
    int marked = 0;
    for (int g = 0; g < h->m_Groups.GetSize(); g++) {
        DWORD& fl = flags ? flags[g] : h->m_Groups[g]->m_dwFlags;
        bool on = (h->m_Groups[g]->m_dwFlags & SSMG_VISIBLE) && f->m_Groups[g] != 0 && ssm->m_Groups[g]->m_iNumTris > 0 &&
                  h->m_Groups[g]->m_iSkinHandle >= 0;
        if (on) {
            fl |= GRP_MARK;
            marked++;
        } else {
            fl &= ~GRP_MARK;
        }
    }
    return marked;
}

static inline void EmitTri(SD3D6Vert* out, const SSMVertex* verts, const SSMTriangle& t)
{
    const int order[3] = {1, 0, 2};
    for (int k = 0; k < 3; k++) {
        int i = order[k];
        const SSMVertex& p = verts[t.v[i]];
        out[k].m_fX = p.x;
        out[k].m_fY = p.y;
        out[k].m_fZ = p.z;
        out[k].m_fU = t.m[i][0];
        out[k].m_fV = t.m[i][1];
    }
}

// Actors in the visible quads: SSM meshes (animated animals and the map's
// static models) are posed into world space and drawn batched by skin;
// overlays and decals are drawn as textured quads.
void SD3D6Parser::Hunt_GenActors(void)
{
    ActorDesc* flat = NULL;
    ActorDesc* meshes = NULL;
    for (int i = 0; i < m_iNumQuads2; i++) {
        for (LLObject* o = m_pObjects[m_QuadList2[i]]; o; o = o->m_pNext) {
            ActorDesc* d = NULL;
            if (!(o->m_bType & 1)) d = (ActorDesc*)o->m_pData;
            else if (DescCall) d = DescCall(o->m_pData, o->m_bType);
            if (!d || !(d->m_iFlags & ADESC_VISIBLE)) continue;
            if (!(d->m_iFlags & ADESC_SSMHANDLE)) {
                if (d->m_iTexture == -1) continue;
                if (d->m_iFlags & ADESC_OVERLAY) {
                    d->m_pNext = flat;
                    flat = d;
                } else if ((d->m_iFlags & ADESC_DECAL) && d->m_pDecals && d->m_iNumDecals > 0) {
                    d->m_pNext = flat;
                    flat = d;
                }
                continue;
            }
            SSMHandle* h = d->m_hSSM;
            if (!h || !h->m_pSSM) continue;
            SSMObject* ssm = h->m_pSSM;
            if (h->IsAutomatic() && (h->m_iCurAnim < 0 || h->m_iCurAnim >= ssm->m_Anims.GetSize())) continue;
            SSMFrame *f1, *f2;
            float tween;
            SelectFrames(h, m_HuntConfig.m_bInterpAnims, f1, f2, tween);
            h->m_pFrame = f1;
            h->m_pFrame2 = f2;
            h->m_fTween = tween;
            d->m_iNumMarked = MarkGroups(h, f1, h->m_bShared == 1 ? d->m_pStatic->m_pGroups : NULL);
            if (ssm->m_iNumCVerts < 1 && d->m_iNumMarked == 0) continue;
            if (!(d->m_iFlags & ADESC_CONCRETE)) {
                if (h->m_iPrimGroup != -1) {
                    h->m_fCenter[0] = h->m_fCenter[1] = h->m_fCenter[2] = 0;
                    float s1 = f1->m_Vectors[h->m_iPrimGroup].m_fScale;
                    if (h->m_fTween != 0 && h->m_pFrame2) s1 += (f2->m_Vectors[h->m_iPrimGroup].m_fScale - s1) * h->m_fTween;
                    h->m_fScale = (h->m_fNormal / s1) * d->m_fScale;
                } else {
                    h->m_fCenter[0] = h->m_fCenter[1] = h->m_fCenter[2] = 0;
                    h->m_fScale = d->m_fScale;
                    h->m_fPitchAngN[0] = 1;
                    h->m_fPitchAngN[1] = 0;
                    h->m_fYawAngN[0] = 1;
                    h->m_fYawAngN[1] = 0;
                    h->m_fRollAngN[0] = 1;
                    h->m_fRollAngN[1] = 0;
                }
                h->m_fPos[0] = d->m_fPos[0];
                h->m_fPos[1] = d->m_fPos[1];
                h->m_fPos[2] = d->m_fPos[2];
                h->m_fPitchAng[0] = (float)cos(d->m_fRotation[0]);
                h->m_fPitchAng[1] = (float)sin(d->m_fRotation[0]);
                h->m_fYawAng[0] = (float)cos(d->m_fRotation[1]);
                h->m_fYawAng[1] = (float)sin(d->m_fRotation[1]);
                h->m_fRollAng[0] = (float)cos(d->m_fRotation[2]);
                h->m_fRollAng[1] = (float)sin(d->m_fRotation[2]);
                SSMVertex* out = h->m_bShared == 1 ? d->m_pStatic->m_pVerts : h->m_Verts;
                const SSMVertex* a = f1->m_Verts;
                const SSMVertex* b = (h->m_fTween != 0 && h->m_pFrame2) ? f2->m_Verts : NULL;
                float t = h->m_fTween, s = h->m_fScale;
                for (int k = 0; k < ssm->m_Head.m_nVerts; k++) {
                    float x, y, z;
                    if (b) {
                        x = (a[k].x + (b[k].x - a[k].x) * t) * s;
                        y = (a[k].y + (b[k].y - a[k].y) * t) * s;
                        z = (a[k].z + (b[k].z - a[k].z) * t) * s;
                    } else {
                        x = a[k].x * s;
                        y = a[k].y * s;
                        z = a[k].z * s;
                    }
                    float p = h->m_fRollAng[0] * x - h->m_fRollAng[1] * y;
                    float q = h->m_fRollAng[1] * x + h->m_fRollAng[0] * y;
                    float r = h->m_fPitchAng[0] * z - h->m_fPitchAng[1] * q;
                    y = h->m_fPitchAng[1] * z + h->m_fPitchAng[0] * q;
                    z = h->m_fYawAng[0] * r - h->m_fYawAng[1] * p;
                    x = h->m_fYawAng[1] * r + h->m_fYawAng[0] * p;
                    out[k].x = h->m_fPos[0] + x;
                    out[k].y = h->m_fPos[1] + y;
                    out[k].z = h->m_fPos[2] + z;
                }
                if (h->m_bShared == 1) d->m_pStatic->m_iLastFrame = m_iCurFrame;
                else h->m_iLastFrame = m_iCurFrame;
            }
            if (d->m_iNumMarked == 0) continue;
            d->m_pNext = meshes;
            meshes = d;
        }
    }
    if (!flat && !meshes) return;
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, m_pRaster->m_dwDepthType);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
    DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
    DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
    SD3D6Vert* v = m_Triangles;
    const float lo = 0.00499999989f, hi = 0.995000005f;
    while (flat) {
        short tex = flat->m_iTexture;
        Helper_SetTexture(m_Textures[tex]->m_pTexture);
        ActorDesc* later = NULL;
        DEV->BeginScene();
        for (ActorDesc* d = flat; d;) {
            ActorDesc* next = d->m_pNext;
            if (d->m_iTexture != tex) {
                d->m_pNext = later;
                later = d;
                d = next;
                continue;
            }
            if (d->m_iFlags & ADESC_OVERLAY) {
                const SParseOverlay& o = m_Overlays[d->m_iNumDecals];
                // As in the original, the overlay mesh is read with its
                // y and z swapped.
                const int idx[4] = {0, 1, 3, 2};
                const float uv[4][2] = {{lo, lo}, {hi, lo}, {lo, hi}, {hi, hi}};
                for (int k = 0; k < 4; k++) {
                    v[k].m_fX = o.m_Mesh[idx[k]][0];
                    v[k].m_fY = o.m_Mesh[idx[k]][2];
                    v[k].m_fZ = o.m_Mesh[idx[k]][1];
                    v[k].m_fU = uv[k][0];
                    v[k].m_fV = uv[k][1];
                }
                DEV->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, v, 4, D3DDP_DONOTLIGHT);
            } else if (d->m_iFlags & ADESC_DECAL) {
                double pc = cos(d->m_fRotation[0]), ps = sin(d->m_fRotation[0]);
                double yc = cos(d->m_fRotation[1]), ys = sin(d->m_fRotation[1]);
                double rc = cos(d->m_fRotation[2] + 1.5707), rs = sin(d->m_fRotation[2] + 1.5707);
                float corner[4][3];
                const float cxs[4] = {1, 1, -1, -1}, cys[4] = {1, -1, 1, -1};
                for (int k = 0; k < 4; k++) {
                    double x = cxs[k], y = cys[k], z = 0;
                    double a = x * rc - y * rs;
                    double b = x * rs + y * rc;
                    double c2 = z * pc - b * ps;
                    double yy = z * ps + b * pc;
                    double zz = c2 * yc - a * ys;
                    double xx = c2 * ys + a * yc;
                    corner[k][0] = (float)xx;
                    corner[k][1] = (float)yy;
                    corner[k][2] = (float)zz;
                }
                v[0].m_fU = lo;
                v[0].m_fV = lo;
                v[1].m_fU = hi;
                v[1].m_fV = lo;
                v[2].m_fU = lo;
                v[2].m_fV = hi;
                v[3].m_fU = hi;
                v[3].m_fV = hi;
                const float* dc = d->m_pDecals;
                for (int k = 0; k < d->m_iNumDecals; k++, dc += 4) {
                    for (int j = 0; j < 4; j++) {
                        v[j].m_fX = corner[j][0] * dc[3] + dc[0];
                        v[j].m_fY = corner[j][1] * dc[3] + dc[1];
                        v[j].m_fZ = corner[j][2] * dc[3] + dc[2];
                    }
                    DEV->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, v, 4, D3DDP_DONOTLIGHT);
                }
            }
            d = next;
        }
        DEV->EndScene();
        flat = later;
    }
    // Meshes: each pass draws every marked group using the first skin met.
    while (meshes) {
        int skin = -1;
        int nv = 0;
        ActorDesc* keep = NULL;
        for (ActorDesc* d = meshes; d;) {
            ActorDesc* next = d->m_pNext;
            SSMHandle* h = d->m_hSSM;
            SSMObject* ssm = h->m_pSSM;
            bool shared = h->m_bShared == 1;
            const SSMVertex* verts = shared ? d->m_pStatic->m_pVerts : h->m_Verts;
            for (int g = 0; g < h->m_Groups.GetSize(); g++) {
                DWORD& fl = shared ? d->m_pStatic->m_pGroups[g] : h->m_Groups[g]->m_dwFlags;
                if (!(fl & GRP_MARK)) continue;
                if (skin == -1) {
                    skin = h->m_Groups[g]->m_iSkinHandle;
                    DEV->SetTexture(0, Tex(m_Textures[skin]->m_pTexture));
                } else if (h->m_Groups[g]->m_iSkinHandle != skin) {
                    continue;
                }
                fl &= ~GRP_MARK;
                d->m_iNumMarked--;
                SSMGroup* grp = ssm->m_Groups[g];
                if (nv + grp->m_iNumTris * 3 > 0x6000) {
                    DEV->BeginScene();
                    DEV->DrawPrimitive(D3DPT_TRIANGLELIST, FVF, v, nv, D3DDP_DONOTLIGHT);
                    DEV->EndScene();
                    nv = 0;
                }
                for (int t = 0; t < grp->m_iNumTris; t++) {
                    EmitTri(v + nv, verts, ssm->m_Tris[grp->m_Tris[t]]);
                    nv += 3;
                }
            }
            if (d->m_iNumMarked > 0) {
                d->m_pNext = keep;
                keep = d;
            }
            d = next;
        }
        if (nv > 0) {
            DEV->BeginScene();
            DEV->DrawPrimitive(D3DPT_TRIANGLELIST, FVF, v, nv, D3DDP_DONOTLIGHT);
            DEV->EndScene();
        }
        meshes = keep;
    }
}

// View models (the weapon in hand) are drawn in their own space with the
// camera placed at the offsets the game supplies.
void SD3D6Parser::Hunt_GenViewModels(void)
{
    if (m_HuntConfig.m_bUsedFog == 1) DEV->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);
    int index = 0;
    SD3D6Vert* v = m_Triangles;
    while (index != -1 && ViewCall) {
        ViewModelDesc* vm = ViewCall(index);
        if (!vm) continue;
        SSMHandle* h = vm->m_hSSM;
        if (!h || !h->m_pSSM) return;
        SSMObject* ssm = h->m_pSSM;
        DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE);
        DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
        DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
        DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
        DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
        DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE);
        DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
        SSMFrame *f1, *f2;
        float tween;
        SelectFrames(h, m_HuntConfig.m_bInterpAnims, f1, f2, tween);
        m_pRaster->SetCameraPos(vm->m_fOffsetPos[0], vm->m_fOffsetPos[1], vm->m_fOffsetPos[2]);
        m_pRaster->SetCameraDir(vm->m_fOffsetDir[0], vm->m_fOffsetDir[1], vm->m_fOffsetDir[2]);
        if (h->m_iPrimGroup != -1) {
            float s1 = f1->m_Vectors[h->m_iPrimGroup].m_fScale;
            if (f2 && tween != 0) s1 += (f2->m_Vectors[h->m_iPrimGroup].m_fScale - s1) * tween;
            h->m_fScale = h->m_fNormal / s1;
            m_pRaster->SetCameraScale(vm->m_fOffsetScale[0] * h->m_fScale * 10, vm->m_fOffsetScale[1] * h->m_fScale * 10,
                                      vm->m_fOffsetScale[2] * h->m_fScale * 10);
        } else {
            m_pRaster->SetCameraScale(vm->m_fOffsetScale[0] * 10, vm->m_fOffsetScale[1] * 10, vm->m_fOffsetScale[2] * 10);
        }
        m_pRaster->CalcCamera();
        for (int k = 0; k < ssm->m_Head.m_nVerts; k++) {
            if (tween != 0 && f2) {
                h->m_Verts[k].x = f1->m_Verts[k].x + (f2->m_Verts[k].x - f1->m_Verts[k].x) * tween;
                h->m_Verts[k].y = f1->m_Verts[k].y + (f2->m_Verts[k].y - f1->m_Verts[k].y) * tween;
                h->m_Verts[k].z = f1->m_Verts[k].z + (f2->m_Verts[k].z - f1->m_Verts[k].z) * tween;
            } else {
                h->m_Verts[k] = f1->m_Verts[k];
            }
        }
        int marked = MarkGroups(h, f1, NULL);
        while (marked) {
            int skin = -1, nv = 0;
            for (int g = 0; g < h->m_Groups.GetSize(); g++) {
                DWORD& fl = h->m_Groups[g]->m_dwFlags;
                if (!(fl & GRP_MARK)) continue;
                if (skin == -1) {
                    skin = h->m_Groups[g]->m_iSkinHandle;
                    Helper_SetTexture(m_Textures[skin]->m_pTexture);
                } else if (h->m_Groups[g]->m_iSkinHandle != skin) {
                    continue;
                }
                fl &= ~GRP_MARK;
                marked--;
                SSMGroup* grp = ssm->m_Groups[g];
                for (int t = 0; t < grp->m_iNumTris; t++) {
                    EmitTri(v + nv, h->m_Verts, ssm->m_Tris[grp->m_Tris[t]]);
                    nv += 3;
                }
            }
            if (nv > 0) {
                DEV->BeginScene();
                DEV->DrawPrimitive(D3DPT_TRIANGLELIST, FVF, v, nv, D3DDP_DONOTLIGHT);
                DEV->EndScene();
            }
        }
    }
    m_pRaster->SetCameraPos(m_Camera.m_fX, m_Camera.m_fY, m_Camera.m_fZ);
    m_pRaster->SetCameraDir(m_Camera.m_fPitch, m_Camera.m_fYaw, m_Camera.m_fRoll);
    m_pRaster->SetCameraScale(m_Camera.m_fSX, m_Camera.m_fSY, m_Camera.m_fSZ);
    m_pRaster->CalcCamera();
    if (m_HuntConfig.m_bUsedFog == 1) DEV->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
}
