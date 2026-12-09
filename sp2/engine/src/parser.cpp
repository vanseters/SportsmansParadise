// SD3D6Parser: the Upland engine's hunt-view world. Ported from the
// original SD3D6Parser: it loads the map, seeds trees, registers models,
// textures and SSM meshes, tracks objects per map quad and renders the
// terrain, trees, actors, overlays, sky and view models through the
// (software) Direct3D device. Collision (VerifyMove) is in collide.cpp.
#include <math.h>
#include <float.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "SD3D6Parser.h"
#include "SCatalog.h"
#include "SFileHandler.h"
#include "softd3d.h"
#include "texdata.h"
#include "parser_util.h"
#include "SResourceTypes.h"
#undef min
#undef max

extern SCatalog* g_pCatalog;

IMPLEMENT_DYNAMIC(SParser, CObject)
IMPLEMENT_DYNAMIC(SD3D6Parser, SParser)

// The logo window unlocked the engine: InitSession does nothing until it
// has been shown. The animated logo itself is not ported yet.
static BOOL s_bLogoShown = FALSE;

void SParser::ShowLogoScreen(void) { s_bLogoShown = TRUE; }

// ---------------------------------------------------------------- helpers
static unsigned long s_holdrand = 1;
void ParserSrand(unsigned int seed) { s_holdrand = seed; }
int ParserRand() { return (int)(((s_holdrand = s_holdrand * 214013L + 2531011L) >> 16) & 0x7fff); }

CString StripPath(CString s)
{
    int last = -1;
    for (int i = 0; i < s.GetLength(); i++)
        if (s[i] == '\\' || s[i] == '/') last = i;
    return s.Right(s.GetLength() - (last + 1));
}

CString StripName(CString s)
{
    int last = -1;
    for (int i = 0; i < s.GetLength(); i++)
        if (s[i] == '\\' || s[i] == '/') last = i;
    return s.Left(last + 1);
}

// Splits "R G B" into a colour.
static DWORD ParseRGB(CString s)
{
    CString r, g, b, rest;
    int p = s.Find(' ');
    r = s.Left(p);
    rest = s.Right(s.GetLength() - (p + 1));
    p = rest.Find(' ');
    g = rest.Left(p);
    b = rest.Right(rest.GetLength() - (p + 1));
    BYTE R = (BYTE)atoi(r), G = (BYTE)atoi(g), B = (BYTE)atoi(b);
    return ((DWORD)R << 16) | ((DWORD)G << 8) | B;
}

#define DEV (m_pRaster->m_pd3dDev)

// SSMHandle* stored in an SModel's animation list (the parser reuses it).
static inline SSMHandle*& ModelHandle(SModel* m, int i) { return *(SSMHandle**)&m->m_Anims.ElementAt(i); }

// ---------------------------------------------------------------- SParser
SSMHandle* SParser::RegisterSSM(CString sClass, CString sName)
{
    CString path;
    SFileHandler* fh = (SFileHandler*)g_pCatalog->GetResource(SSRSRC_FILEHANDLER, sClass, sName);
    if (fh) {
        fh->GetFile(CString("SSM"), path);
        g_pCatalog->FreeResource(fh);
    }
    return RegisterSSM(path);
}

// ---------------------------------------------------------------- SD3D6Parser
SD3D6Parser::SD3D6Parser()
{
    m_pParserConfig = NULL;
    m_pRasterConfig = NULL;
    m_pSessData = NULL;
    m_iSessType = Idle;
    m_bError = FALSE;
    m_sErrorDesc = "No Error";
    m_pSwapData = NULL;
    m_pRaster = NULL;
    m_pMap = NULL;
    m_Quads = NULL;
    m_SortTrees = NULL;
    m_fHeight = NULL;
    m_fHeight2 = NULL;
    m_bRenderActive = FALSE;
    memset(m_pBackPanes, 0, sizeof(m_pBackPanes));
    m_TraceLines = NULL;
    m_iNumTraceLines = -1;
    m_Camera.m_fX = m_Camera.m_fY = m_Camera.m_fZ = 0;
    m_Camera.m_fSX = m_Camera.m_fSY = m_Camera.m_fSZ = 1.0f;
    m_Camera.m_fPitch = m_Camera.m_fYaw = m_Camera.m_fRoll = 0;
    m_Camera.m_fFOV = 0;
    m_Camera.m_fNear = 1.0f;
    m_Camera.m_fFar = 3000.0f;
    m_Triangles = NULL;
    m_VInds = NULL;
    m_QuadList = m_QuadList2 = m_QuadList3 = m_SortQuads = m_SwapQuads = NULL;
    m_iNumQuads = m_iNumQuads2 = m_iNumQuads3 = 0;
    m_Overlays = NULL;
    m_iCurOverlay = m_iNumOverlays = 0;
    DescCall = NULL;
    ProgCall = NULL;
    ViewCall = NULL;
    memset(m_pObjects, 0, sizeof(m_pObjects));
    memset(mark, 0, sizeof(mark));
    m_dwBackColor = 0x6497da;
    m_dwFogColor = 0;
    m_fFogNear = m_fFogFar = 0;
    m_iMIPFilter = m_iMIPFilterA = D3DTFP_POINT;
    m_iMinFilter = m_iMinFilterA = D3DTFN_LINEAR;
    m_iMagFilter = m_iMagFilterA = D3DTFG_LINEAR;
    memset(&m_TexNoAlpha, 0, sizeof(m_TexNoAlpha));
    memset(&m_TexAlpha, 0, sizeof(m_TexAlpha));
}

SD3D6Parser::~SD3D6Parser()
{
    CleanParser();
    CleanRasterizer();
}

BOOL SD3D6Parser::InitParser(void* ParserConfig)
{
    m_pParserConfig = (SParserInitData*)ParserConfig;
    return TRUE;
}

BOOL SD3D6Parser::CleanParser(void) { return TRUE; }

// The software device supports trilinear filtering but not anisotropy, so
// the anisotropic setting falls back to the trilinear one.
BOOL SD3D6Parser::InitRasterizer(void* RasterConfig)
{
    m_pRasterConfig = (SRasterInitData*)RasterConfig;
    if (m_pRaster) {
        delete m_pRaster;
        m_pRaster = NULL;
    }
    m_pRaster = new SD3D6Raster;
    if (!m_pRaster->Init(RasterConfig)) {
        delete m_pRaster;
        m_pRaster = NULL;
        return FALSE;
    }
    m_iMIPFilter = D3DTFP_LINEAR;
    m_iMinFilter = D3DTFN_POINT;
    m_iMagFilter = D3DTFG_POINT;
    m_iMIPFilterA = D3DTFP_LINEAR;
    m_iMinFilterA = D3DTFN_POINT;
    m_iMagFilterA = D3DTFG_POINT;
    if (m_pParserConfig && m_pParserConfig->m_iTextureFilter == 4) m_pParserConfig->m_iTextureFilter = 3;
    DEV->SetTextureStageState(0, D3DTSS_MAXANISOTROPY, 1);
    switch (m_pParserConfig ? m_pParserConfig->m_iTextureFilter : 0) {
    case 0:
        m_iMIPFilter = 2; m_iMinFilter = 1; m_iMagFilter = 1;
        m_iMIPFilterA = 2; m_iMinFilterA = 1; m_iMagFilterA = 1;
        break;
    case 1:
        m_iMIPFilter = 3; m_iMinFilter = 1; m_iMagFilter = 1;
        m_iMIPFilterA = 3; m_iMinFilterA = 1; m_iMagFilterA = 1;
        break;
    case 2:
        m_iMIPFilter = 3; m_iMinFilter = 1; m_iMagFilter = 1;
        m_iMIPFilterA = 2; m_iMinFilterA = 2; m_iMagFilterA = 2;
        break;
    case 3:
        m_iMIPFilter = 3; m_iMinFilter = 1; m_iMagFilter = 1;
        m_iMIPFilterA = 3; m_iMinFilterA = 2; m_iMagFilterA = 2;
        break;
    case 4:
        m_iMIPFilter = 3; m_iMinFilter = 1; m_iMagFilter = 1;
        m_iMIPFilterA = 3; m_iMinFilterA = 3; m_iMagFilterA = 5;
        DEV->SetTextureStageState(0, D3DTSS_MAXANISOTROPY, 2);
        break;
    }
    return TRUE;
}

BOOL SD3D6Parser::CleanRasterizer(void)
{
    delete m_pRaster;
    m_pRaster = NULL;
    return TRUE;
}

BOOL SD3D6Parser::VerifyTextureFormat(LPDDPIXELFORMAT) { return TRUE; }

int SD3D6Parser::CountInitStages(SessionID) { return 1; }
int SD3D6Parser::CountEndStages(SessionID) { return 1; }
void* SD3D6Parser::PreSwapParser(void) { return NULL; }
BOOL SD3D6Parser::PostSwapParser(void*) { return TRUE; }

BOOL SD3D6Parser::InitSession(SessionID SessType, void* SessData, int InitStage)
{
    if (s_bLogoShown != TRUE) return FALSE;
    if (SessType != HuntView) return FALSE;
    m_iSessType = HuntView;
    SParserHuntInit* h = (SParserHuntInit*)SessData;
    switch (InitStage) {
    case 0:
        m_bRenderActive = FALSE;
        m_HuntConfig.m_iOverlayCount = h->m_iOverlayCount;
        m_HuntConfig.m_iTexQuality = h->m_iTexQuality;
        m_HuntConfig.m_iTreeDens = h->m_iTreeDens;
        m_HuntConfig.m_iTerrainDist = h->m_iTerrainDist;
        m_HuntConfig.m_iSkyQuality = h->m_iSkyQuality;
        m_HuntConfig.m_bInterpAnims = h->m_bInterpAnims;
        m_HuntConfig.m_bAllowWBuf = h->m_bAllowWBuf;
        m_HuntConfig.m_bForce16BitZ = h->m_bForce16BitZ;
        m_HuntConfig.m_iFullScreenBPP = h->m_iFullScreenBPP;
        m_HuntConfig.m_bUseAlpha = h->m_bUseAlpha;
        m_HuntConfig.m_iSoftenLevel = h->m_iSoftenLevel;
        m_HuntConfig.m_iTreeOverlap = h->m_iTreeOverlap;
        m_HuntConfig.m_bUseFog = h->m_bUseFog;
        m_HuntConfig.m_sMapName = h->m_sMapName;
        m_HuntConfig.m_bUsedFog = FALSE;
        m_HuntConfig.m_bUsedSoften = FALSE;
        m_HuntConfig.m_bUsedAlpha = FALSE;
        Hunt_SizeBuffers();
        SetCameraLens(60.0f, m_Camera.m_fNear, (float)m_HuntConfig.m_iWorldClip);
        return Hunt_Init();
    case 1:
        Hunt_SetupModels();
        Hunt_SetupBackground();
        Hunt_SetupRasterizer();
        return TRUE;
    case 2:
        Hunt_CleanInit();
        m_bRenderActive = TRUE;
        return TRUE;
    }
    return FALSE;
}

void SD3D6Parser::Hunt_SizeBuffers(void)
{
    int n = m_HuntConfig.m_iOverlayCount + 32;
    m_Overlays = new SParseOverlay[n];
    m_iNumOverlays = 0;
    m_iCurOverlay = 0;
    m_HuntConfig.m_iWorldClip = (m_HuntConfig.m_iTerrainDist << 7) - 256;
    m_HuntConfig.m_iWorldClip = ParserFtol((double)m_HuntConfig.m_iWorldClip * 0.899999976);
    int quads = ParserQuadCapacity(m_HuntConfig.m_iTerrainDist);
    m_QuadList = new unsigned short[quads];
    m_QuadList2 = new unsigned short[quads];
    m_QuadList3 = new unsigned short[quads];
    m_SortQuads = new unsigned short[quads * 8];
    m_SwapQuads = new unsigned short[quads * 8];
    m_SortTrees = new SD3D6Tree[quads * 4];
    m_Triangles = new SD3D6Vert[0xa0000 / sizeof(SD3D6Vert)];
}

BOOL SD3D6Parser::Hunt_Init(void)
{
    delete m_pMap;
    m_pMap = new SMapUpland;
    m_pMap->Init(m_HuntConfig.m_sMapName);
    delete[] m_fHeight2;
    m_fHeight2 = new float[65536];
    m_fHeight = new float[65536];
    memcpy(m_fHeight2, m_pMap->m_fHeight, 0x40000);
    memcpy(m_fHeight, m_pMap->m_fHeight, 0x40000);
    m_Quads = new SD3D6Quad[65536];
    memset(m_Quads, 0, sizeof(SD3D6Quad) * 65536);
    // Raise the outer ten rows and columns into walls.
    float rise = 0;
    for (int i = 0; i < 10; i++) {
        int e = 9 - i;
        rise = rise * 0.0500000007f + 64.0f + rise;
        for (int j = 0; j < 256; j++) {
            m_fHeight[(j << 8) + e] += rise;
            m_fHeight[(j << 8) + (0xff - e)] += rise;
            m_fHeight[(e << 8) + j] += rise;
            m_fHeight[((0xff - e) << 8) + j] += rise;
        }
    }
    // Texture formats: every format is available here, so alpha is used
    // whenever it is asked for and softening follows the soften level.
    m_HuntConfig.m_bUsedAlpha = TRUE;
    m_HuntConfig.m_bUsedSoften = TRUE;
    if (m_HuntConfig.m_bUseAlpha == 1) {
        if (m_HuntConfig.m_iSoftenLevel == 0) m_HuntConfig.m_bUsedSoften = FALSE;
    } else {
        m_HuntConfig.m_bUsedAlpha = FALSE;
        m_HuntConfig.m_bUsedSoften = FALSE;
    }
    if (m_HuntConfig.m_bUsedAlpha && m_HuntConfig.m_bUsedSoften == 1)
        m_HuntConfig.m_iTreeOverlap = (m_HuntConfig.m_iTreeOverlap * 3) / 4;

    CArray<int, int> handles;
    m_Textures.RemoveAll();
    for (int i = 0; i < m_pMap->m_sTexOut.GetSize(); i++) handles.Add(RegisterTexture(m_pMap->m_sTexOut[i]));
    for (int i = 0; i < 65536; i++) {
        m_Quads[i].m_bUV = m_pMap->m_Quads[i].m_bUV;
        int t = m_pMap->m_Quads[i].m_bTexture < handles.GetSize() ? handles[m_pMap->m_Quads[i].m_bTexture] : -1;
        m_Quads[i].m_iTexture = (short)t;
        if (m_Quads[i].m_iTexture == -1) m_Quads[i].m_iTexture = 0;
    }
    m_Tags.RemoveAll();
    for (int i = 0; i < m_pMap->m_Tags.GetSize(); i++) m_Tags.Add(m_pMap->m_Tags[i]);
    m_pMap->m_Tags.RemoveAll();
    Hunt_SeedTrees();
    memset(m_pObjects, 0, sizeof(m_pObjects));
    CStringArray ids;
    for (int i = 0; i < m_pMap->m_ModOut.GetSize(); i++) {
        if (!(m_pMap->m_ModOut[i].m_bType & MODOUT_VISIBLE)) continue;
        BOOL found = FALSE;
        for (int j = 0; j < ids.GetSize(); j++)
            if (ids[j] == m_pMap->m_ModOut[i].m_sCatID) {
                found = TRUE;
                break;
            }
        if (!found) ids.Add(m_pMap->m_ModOut[i].m_sCatID);
    }
    for (int i = 0; i < ids.GetSize(); i++) RegisterModel(ids[i]);
    m_iCurOverlay = 0;
    return TRUE;
}

// Places up to four trees per quad from the map's tree slots. A slot with a
// fixed location keeps it; otherwise up to ten random spots are tried and
// the first one clear of every nearby tree (by the textures' radii, scaled
// by the tree-overlap setting) is used. MapRandom seeds the generator, so
// layouts match the original game.
void SD3D6Parser::Hunt_SeedTrees(void)
{
    CArray<int, int> treeHandles;
    SMapUplandTag tag;
    if (FindTag("MapRandom", tag)) {
        int seed = atoi(tag.m_sValue);
        if (seed == 0) ParserSrand(CTime::GetCurrentTime().GetSecond());
        else ParserSrand(seed);
    } else {
        ParserSrand(CTime::GetCurrentTime().GetSecond());
    }
    for (int i = 0; i < m_pMap->m_sTreeOut.GetSize(); i++) treeHandles.Add(RegisterTexture(m_pMap->m_sTreeOut[i]));
    int dens = m_HuntConfig.m_iTreeDens;
    double overlap = (double)(100 - m_HuntConfig.m_iTreeOverlap) / 100.0;
    struct Circle { double x, z, r; };
    std::vector<Circle> circles;
    for (int q = 0; q < 0x10000; q++) {
        BYTE qx = (BYTE)(q % 256), qz = (BYTE)(q >> 8);
        float bx = (float)((double)qx * 256.0), bz = (float)((double)qz * 256.0);
        SD3D6Quad& Q = m_Quads[q];
        const SMapUplandQuad& M = m_pMap->m_Quads[q];
        int placed = 0;
        for (int s = 0; s < 4; s++) {
            if (dens == 0) {
                int r = ParserRand();
                if (r % 2 != 0) {
                    Q.m_iTreeType[s] = -1;
                    continue;
                }
            }
            int type = M.m_bTreeType[s] < treeHandles.GetSize() ? treeHandles[M.m_bTreeType[s]] : -1;
            short tex = (short)type;
            if (tex == -1) continue;
            Q.m_iTreeType[s] = -1;
            if (ParserRand() % 256 >= M.m_bTreeDens[s]) continue;
            STexture* t = m_Textures[tex]->m_pTexture;
            double age = (double)M.m_bTreeAge[s];
            double grow = (double)(t->m_fAgeScale[1] - t->m_fAgeScale[0]) * age / 255.0;
            float scale = (float)((grow + t->m_fAgeScale[0]) * 8.0 * t->m_fScale);
            if (scale == 0) continue;
            if (!(M.m_bTreeLoc[s][0] == 0 && M.m_bTreeLoc[s][1] == 0xff)) {
                if (ParserRand() % 2 != 0) scale *= -1.0f;
                Q.m_iTreeType[placed] = tex;
                Q.m_bTreeLoc[placed][0] = M.m_bTreeLoc[s][0];
                Q.m_bTreeLoc[placed][1] = M.m_bTreeLoc[s][1];
                Q.m_fTreeY[placed] = (float)HitGround((double)M.m_bTreeLoc[s][0] + bx, (double)M.m_bTreeLoc[s][1] + bz);
                Q.m_fTreeScale[placed] = scale;
                placed++;
                continue;
            }
            double radius = (double)t->GetWidth() * scale / 256.0;
            circles.clear();
            auto addQuad = [&](int nq, double ox, double oz, int count) {
                for (int k = 0; k < count; k++) {
                    const SD3D6Quad& N = m_Quads[nq];
                    if (nq == q && N.m_iTreeType[k] == -1) continue;
                    Circle c;
                    c.x = ox + (double)N.m_bTreeLoc[k][0];
                    c.z = oz + (double)N.m_bTreeLoc[k][1];
                    c.r = (double)m_Textures[N.m_iTreeType[k]]->m_pTexture->GetWidth() * N.m_fTreeScale[k] / 256.0;
                    if (c.r < 0) c.r *= -1.0;
                    circles.push_back(c);
                }
            };
            if (qz > 0) {
                if (qx > 0) addQuad(q - 0x101, bx - 256.0, bz - 256.0, m_Quads[q - 0x101].m_bNumTrees);
                addQuad(q - 0x100, bx, bz - 256.0, m_Quads[q - 0x100].m_bNumTrees);
                if (qx < 0xff) addQuad(q - 0xff, bx + 256.0, bz - 256.0, m_Quads[q - 0xff].m_bNumTrees);
            }
            if (qx > 0) addQuad(q - 1, bx - 256.0, bz, m_Quads[q - 1].m_bNumTrees);
            addQuad(q, bx, bz, placed);
            for (int tries = 0; tries < 10; tries++) {
                BYTE rx = (BYTE)(ParserRand() % 0xe0 + 16);
                BYTE rz = (BYTE)(ParserRand() % 0xe0 + 16);
                double px = (double)rx + bx, pz = (double)rz + bz;
                bool hit = false;
                for (const Circle& c : circles) {
                    double dx = (px - c.x) * (px - c.x);
                    double dz = (pz - c.z) * (pz - c.z);
                    double rr = (radius + c.r) * overlap;
                    rr = rr * rr;
                    if (dx + dz < rr) {
                        hit = true;
                        break;
                    }
                }
                if (hit) continue;
                if (ParserRand() % 2 != 0) scale *= -1.0f;
                Q.m_iTreeType[placed] = tex;
                Q.m_bTreeLoc[placed][0] = rx;
                Q.m_bTreeLoc[placed][1] = rz;
                Q.m_fTreeY[placed] = (float)HitGround((double)rx + bx, (double)rz + bz);
                Q.m_fTreeScale[placed] = scale;
                placed++;
                break;
            }
        }
        for (int s = placed; s < 4; s++) Q.m_iTreeType[s] = -1;
        Q.m_bNumTrees = (BYTE)placed;
    }
    CTime now = CTime::GetCurrentTime();
    ParserSrand(now.GetSecond() * now.GetHour());
}

void SD3D6Parser::Hunt_SetupModels(void)
{
    for (int i = 0; i < m_Models.GetSize(); i++) {
        SModel* model = m_Models[i] ? m_Models[i]->m_pModel : NULL;
        if (!model) continue;
        TRACE("[SD3D6Parser::SetupModels] Processing %s....\n", (LPCTSTR)model->m_Title);
        model->m_Skins.RemoveAll();
        for (int j = 0; j < model->m_Anims.GetSize(); j++) delete model->m_Anims[j];
        model->m_Anims.RemoveAll();
        BOOL any = FALSE;
        for (int f = 0; f < model->m_Frames.GetSize(); f++) {
            SModelFrame* fr = model->m_Frames[f];
            if (fr->m_FrameName.Left(3) != "SSM") {
                TRACE("[SD3D6Parser::SetupModels] -    Skipping %s - Type %s!\n", (LPCTSTR)fr->m_FrameCatID, (LPCTSTR)fr->m_FrameName);
                continue;
            }
            CString path;
            BOOL align = FALSE;
            SFileHandler* fh = (SFileHandler*)g_pCatalog->GetResourceByID(SSRSRC_FILEHANDLER, fr->m_FrameCatID);
            if (fh) {
                fh->GetFile(CString("SSM"), path);
                if (fh->m_dwFlags & 1) align = TRUE;
                g_pCatalog->FreeResource(fh);
            }
            SSMHandle* h = RegisterSSM(path);
            if (!h) {
                TRACE("[SD3D6Parser::SetupModels] -    Register SSM %s Failed!\n", (LPCTSTR)fr->m_FrameCatID);
                continue;
            }
            h->m_bAutoAlign = align;
            h->m_bShared = TRUE;
            h->SetAutomatic(FALSE);
            h->SetManualFrame(0);
            h->SetPrimaryGroup(h->FindGroup("Normal"));
            h->SetScaleNormal(16.0f);
            model->m_Anims.Add((SModelAnimation*)(void*)h);
            any = TRUE;
        }
        if (!any) {
            g_pCatalog->FreeResource(model);
            delete m_Models[i];
            m_Models[i] = NULL;
            TRACE("[SD3D6Parser::SetupModels] Model Empty, Removing...\n");
        }
    }
    for (int i = 0; i < m_pMap->m_ModOut.GetSize(); i++) {
        SMapUplandModel_Output& mo = m_pMap->m_ModOut[i];
        if (!(mo.m_bType & MODOUT_VISIBLE)) continue;
        short idx = FindModel(mo.m_sCatID);
        if (idx == -1 || !m_Models[idx]->m_pModel) {
            TRACE("[SD3D6Parser::SetupModels] -    Failed to load %s!\n", (LPCTSTR)mo.m_sCatID);
            continue;
        }
        ActorDesc* d = new ActorDesc;
        d->m_pNext = NULL;
        d->m_iNumMarked = 0;
        d->m_pStatic = NULL;
        float x = d->m_fPos[0] = mo.m_fX;
        float z = d->m_fPos[2] = mo.m_fY;
        SSMHandle* h = ModelHandle(m_Models[idx]->m_pModel, 0);
        if (h->m_bAutoAlign == 1) {
            double a = mo.m_fAngle;
            double x1 = cos(a) * 32 + x, z1 = (double)z - sin(a) * 32;
            double x2 = (double)x - cos(a) * 32, z2 = sin(a) * 32 + z;
            double dx = x1 - x2, dz = z1 - z2;
            double dist = sqrt(dx * dx + dz * dz);
            double h1 = HitGround(x1, z1), h2 = HitGround(x2, z2);
            d->m_fRotation[2] = (float)atan2(h1 - h2, dist);
            d->m_fRotation[1] = mo.m_fAngle;
            x1 = (double)x - cos(a + 1.570796) * 32;
            z1 = sin(a + 1.570796) * 32 + z;
            x2 = cos(a + 1.570796) * 32 + x;
            z2 = (double)z - sin(a + 1.570796) * 32;
            dx = x1 - x2;
            dz = z1 - z2;
            dist = sqrt(dx * dx + dz * dz);
            h1 = HitGround(x1, z1);
            h2 = HitGround(x2, z2);
            d->m_fRotation[0] = (float)atan2(h1 - h2, dist);
        } else {
            d->m_fRotation[0] = 0;
            d->m_fRotation[1] = mo.m_fAngle;
            d->m_fRotation[2] = 0;
        }
        d->m_fPos[1] = (float)(mo.m_fRise + HitGround(d->m_fPos[0], d->m_fPos[2]));
        d->m_iFlags = ADESC_VISIBLE | ADESC_COLLIDE | ADESC_SSMHANDLE | ADESC_STATIC | ADESC_CONCRETE;
        d->m_fScale = mo.m_fScale;
        d->m_hSSM = h;
        d->m_pStatic = new StaticDesc;
        d->m_pStatic->m_pGroups = new DWORD[h->m_Groups.GetSize() > 0 ? h->m_Groups.GetSize() : 1];
        memset(d->m_pStatic->m_pGroups, 0, sizeof(DWORD) * (h->m_Groups.GetSize() > 0 ? h->m_Groups.GetSize() : 1));
        d->m_pStatic->m_pVerts = new SSMVertex[h->m_pSSM->m_Head.m_nVerts > 0 ? h->m_pSSM->m_Head.m_nVerts : 1];
        d->m_pStatic->m_iLastFrame = -1;
        PlaceObjectW(d, 0, x, z);
        BYTE bx = (BYTE)ParserFtol(x / 256.0), bz = (BYTE)ParserFtol(z / 256.0);
        m_Quads[(bz << 8) + bx].m_bNumTrees = 0;
        SSMObject* ssm = h->m_pSSM;
        SSMFrame* fr = ssm->m_Frames[h->m_iManFrame];
        SSMVertex* src = fr->m_Verts;
        if (h->m_iPrimGroup != -1) {
            h->m_pFrame = fr;
            const SSMVector& v = fr->m_Vectors[h->m_iPrimGroup];
            h->m_fCenter[0] = v.m_fPos[0];
            h->m_fCenter[1] = v.m_fPos[1];
            h->m_fCenter[2] = v.m_fPos[2];
            h->m_fScale = (h->m_fNormal / v.m_fScale) * d->m_fScale;
        } else {
            h->m_fCenter[0] = h->m_fCenter[1] = h->m_fCenter[2] = 0;
            h->m_fScale = d->m_fScale;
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
        SSMVertex* dst = d->m_pStatic->m_pVerts;
        for (int k = 0; k < ssm->m_Head.m_nVerts; k++) {
            float vx = src[k].x * h->m_fScale, vy = src[k].y * h->m_fScale, vz = src[k].z * h->m_fScale;
            float a = h->m_fRollAng[0] * vx - h->m_fRollAng[1] * vy;
            float b = h->m_fRollAng[1] * vx + h->m_fRollAng[0] * vy;
            float c = h->m_fPitchAng[0] * vz - h->m_fPitchAng[1] * b;
            vy = h->m_fPitchAng[1] * vz + h->m_fPitchAng[0] * b;
            vz = h->m_fYawAng[0] * c - h->m_fYawAng[1] * a;
            vx = h->m_fYawAng[1] * c + h->m_fYawAng[0] * a;
            dst[k].x = h->m_fPos[0] + vx;
            dst[k].y = h->m_fPos[1] + vy;
            dst[k].z = h->m_fPos[2] + vz;
        }
        m_Statics.Add(d);
    }
    if (ProgCall) ProgCall(1, 0, TRUE);
    m_pMap->m_ModOut.RemoveAll();
}

void SD3D6Parser::Hunt_SetupBackground(void)
{
    BOOL failed = FALSE;
    memset(m_pBackPanes, 0, sizeof(m_pBackPanes));
    m_HuntConfig.m_bUsedFog = FALSE;
    SMapUplandTag tag;
    if (m_HuntConfig.m_bUseFog == 1) {
        m_HuntConfig.m_bUsedFog = TRUE;
        if (FindTag("FogColorRGB", tag)) m_dwFogColor = ParseRGB(tag.m_sValue);
        else m_HuntConfig.m_bUsedFog = FALSE;
        if (m_HuntConfig.m_bUsedFog == 1) {
            if (FindTag("FogNear", tag)) m_fFogNear = (float)atof(tag.m_sValue);
            else m_HuntConfig.m_bUsedFog = FALSE;
        }
        if (m_HuntConfig.m_bUsedFog == 1) {
            if (FindTag("FogFar", tag)) m_fFogFar = (float)atof(tag.m_sValue);
            else m_HuntConfig.m_bUsedFog = FALSE;
        }
        if (m_HuntConfig.m_bUsedFog == 1) {
            double k = 35.0 / (double)m_HuntConfig.m_iTerrainDist;
            m_fFogNear = (float)((double)m_HuntConfig.m_iWorldClip * m_fFogNear);
            m_fFogFar = (float)((double)m_HuntConfig.m_iWorldClip * m_fFogFar);
            m_fFogNear = (float)(m_fFogNear * k);
            m_fFogFar = (float)(m_fFogFar * k);
            DEV->SetRenderState(D3DRENDERSTATE_FOGTABLEMODE, D3DFOG_LINEAR);
            DEV->SetRenderState(D3DRENDERSTATE_FOGCOLOR, m_dwFogColor);
            DEV->SetRenderState(D3DRENDERSTATE_FOGSTART, D3DFloatState(m_fFogNear));
            DEV->SetRenderState(D3DRENDERSTATE_FOGEND, D3DFloatState(m_fFogFar));
            DEV->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
        }
    }
    if (m_HuntConfig.m_iSkyQuality != 0) {
        CString paths[5];
        BOOL found = FindTag(m_HuntConfig.m_bUsedFog == 1 ? "FogBackground" : "MapBackground", tag);
        if (found) {
            SFileHandler* fh = (SFileHandler*)g_pCatalog->GetResource(SSRSRC_FILEHANDLER, CString("Sky_Background"), tag.m_sValue);
            if (fh) {
                fh->GetFile(CString("Front"), paths[0]);
                fh->GetFile(CString("Left"), paths[1]);
                fh->GetFile(CString("Back"), paths[2]);
                fh->GetFile(CString("Right"), paths[3]);
                fh->GetFile(CString("Top"), paths[4]);
                g_pCatalog->FreeResource(fh);
            }
            for (int i = 0; i < 5; i++) {
                STexture* t = new STexture;
                t->m_bLowQuality = t->m_bLowAniQuality = m_HuntConfig.m_iSkyQuality != 2;
                t->m_bHardware = TRUE;
                t->m_pDraw = m_pRaster->m_pdd;
                t->m_iResX = t->m_iResY = -1;
                t->m_dwFlags = TEX_SHALLOW;
                memcpy(&t->m_TexNoAlpha, &m_TexNoAlpha, sizeof(DDPIXELFORMAT));
                memcpy(&t->m_TexAlpha, &m_TexNoAlpha, sizeof(DDPIXELFORMAT));
                if (!t->MIPFromDisk(paths[i])) {
                    TRACE("[SD3D6Parser::Hunt_Init::BackPanes] STexture MIPFromDisk() Failed!\n");
                    delete t;
                    m_pBackPanes[i] = NULL;
                    failed = TRUE;
                } else {
                    m_pBackPanes[i] = t;
                }
            }
            if (failed == 1) {
                for (int i = 0; i < 5; i++) {
                    delete m_pBackPanes[i];
                    m_pBackPanes[i] = NULL;
                }
                m_HuntConfig.m_iSkyQuality = 0;
            }
        } else {
            m_HuntConfig.m_iSkyQuality = 0;
        }
    }
    if (m_HuntConfig.m_iSkyQuality == 0) {
        memset(m_pBackPanes, 0, sizeof(m_pBackPanes));
        if (FindTag("SolidColorRGB", tag)) m_dwBackColor = ParseRGB(tag.m_sValue);
        else m_dwBackColor = 0x6497da;
    }
}

void SD3D6Parser::Hunt_SetupRasterizer(void)
{
    for (int i = 0; i < 256; i++) m_XYLookup[i] = (float)(i << 8);
    for (int i = 0; i < 256; i++) m_TreeLookup[i] = (float)i;
    for (int i = 0; i < 256; i++)
        for (int b = 0; b < 8; b++) m_UVLookup[i][b] = (i & (1 << b)) ? 0.995999992f : 0.00400000019f;
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREADDRESS, 3);
    DEV->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_ZENABLE, m_pRaster->m_dwDepthType);
    DEV->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL);
    DEV->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_FILLMODE, 3);
    DEV->SetRenderState(D3DRENDERSTATE_SHADEMODE, 2);
    DEV->SetRenderState(D3DRENDERSTATE_MONOENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
    DEV->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, FALSE);
    DEV->SetRenderState(D3DRENDERSTATE_SUBPIXEL, TRUE);
    DEV->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
}

void SD3D6Parser::Hunt_CleanInit(void)
{
    delete m_pMap;
    m_pMap = NULL;
}

BOOL SD3D6Parser::EndSession(int)
{
    if (m_iSessType != HuntView) return TRUE;
    delete[] m_Quads;
    m_Quads = NULL;
    delete[] m_SortTrees;
    m_SortTrees = NULL;
    delete[] m_fHeight;
    m_fHeight = NULL;
    delete[] m_fHeight2;
    m_fHeight2 = NULL;
    delete[] m_Triangles;
    m_Triangles = NULL;
    delete[] m_Overlays;
    m_Overlays = NULL;
    delete[] m_QuadList;
    delete[] m_QuadList2;
    delete[] m_QuadList3;
    delete[] m_SortQuads;
    delete[] m_SwapQuads;
    m_QuadList = m_QuadList2 = m_QuadList3 = m_SortQuads = m_SwapQuads = NULL;
    for (int i = 0; i < 0x10000; i++) {
        while (m_pObjects[i]) {
            LLObject* o = m_pObjects[i];
            m_pObjects[i] = o->m_pNext;
            delete o;
        }
    }
    for (int i = 0; i < m_Statics.GetSize(); i++) {
        ActorDesc* d = m_Statics[i];
        if (!d) continue;
        if (d->m_pStatic) {
            delete[] d->m_pStatic->m_pGroups;
            delete[] d->m_pStatic->m_pVerts;
            delete d->m_pStatic;
        }
        delete d;
    }
    m_Statics.RemoveAll();
    for (int i = 0; i < m_Models.GetSize(); i++) {
        if (!m_Models[i]) continue;
        SModel* m = m_Models[i]->m_pModel;
        if (m) {
            // The handles belong to the SSM objects, which free them below.
            for (int j = 0; j < m->m_Anims.GetSize(); j++) m->m_Anims[j] = NULL;
            m->m_Anims.RemoveAll();
            g_pCatalog->FreeResource(m);
            m_Models[i]->m_pModel = NULL;
        }
        delete m_Models[i];
    }
    m_Models.RemoveAll();
    for (int i = 0; i < m_SSMs.GetSize(); i++) {
        delete m_SSMs[i]->m_pSSM;
        delete m_SSMs[i];
    }
    m_SSMs.RemoveAll();
    for (int i = 0; i < m_Textures.GetSize(); i++) {
        delete m_Textures[i]->m_pTexture;
        delete m_Textures[i];
    }
    m_Textures.RemoveAll();
    for (int i = 0; i < 5; i++) {
        delete m_pBackPanes[i];
        m_pBackPanes[i] = NULL;
    }
    m_bRenderActive = FALSE;
    m_iSessType = Idle;
    return TRUE;
}

// ---------------------------------------------------------------- registration
SSMHandle* SD3D6Parser::RegisterSSM(CString SSMID)
{
    for (int i = 0; i < m_SSMs.GetSize(); i++)
        if (m_SSMs[i]->m_sName == SSMID) return m_SSMs[i]->m_pSSM->GetHandle();
    SParseSSMItem* item = new SParseSSMItem;
    SSMObject* ssm = new SSMObject;
    if (!ssm->LoadSSM(SSMID)) {
        delete ssm;
        delete item;
        return NULL;
    }
    BYTE map[3] = {1, 2, 0};
    float mult[3] = {-1.0f, 1.0f, 1.0f};
    ssm->SwapCoords(map, mult);
    ssm->BuildVectors();
    item->m_pSSM = ssm;
    item->m_sName = SSMID;
    for (int i = 0; i < ssm->m_Skins.GetSize(); i++) {
        CString name = ssm->m_Skins[i]->m_sResource;
        if (name.Left(5) == "file;") {
            CString rest = name.Right(name.GetLength() - 5);
            name = CString("file;") + StripName(SSMID) + rest;
        }
        ssm->m_Skins[i]->m_iHandle = RegisterTexture(name, ssm->m_Skins[i]->m_dwFlags);
    }
    m_SSMs.Add(item);
    return ssm->GetHandle();
}

short SD3D6Parser::RegisterTexture(CString TextureID, DWORD Flags)
{
    for (int i = 0; i < m_Textures.GetSize(); i++)
        if (m_Textures[i]->m_sName == TextureID) return (short)i;
    STexture* t = NULL;
    if (TextureID.Left(5) == "file;") {
        CString file = TextureID.Right(TextureID.GetLength() - 5);
        t = new STexture;
        t->m_bLowQuality = t->m_bLowAniQuality = m_HuntConfig.m_iTexQuality == 0;
        t->m_bHardware = TRUE;
        t->m_pDraw = m_pRaster ? m_pRaster->m_pdd : NULL;
        t->m_iResX = t->m_iResY = -1;
        t->m_dwFlags = Flags;
        if (Flags & TEX_SHALLOW) t->m_bLowQuality = t->m_bLowAniQuality = m_HuntConfig.m_iSkyQuality == 0;
        t->m_iTransIndex = (Flags & TEX_HASTRANS) ? (short)(Flags & TEX_TRANSMASK) : (short)-1;
        memcpy(&t->m_TexNoAlpha, &m_TexNoAlpha, sizeof(DDPIXELFORMAT));
        memcpy(&t->m_TexAlpha, &m_TexAlpha, sizeof(DDPIXELFORMAT));
        if (!t->MIPFromDisk(file)) {
            TRACE("[SD3D6Parser::RegisterTexture] STexture MIPFromDisk() Failed - %s\n", (LPCTSTR)file);
            delete t;
            return -1;
        }
    } else {
        t = (STexture*)g_pCatalog->GetResourceByID(SSRSRC_TEXTURE, TextureID);
        if (!t) {
            if (getenv("SP2_DEBUG_TEX")) fprintf(stderr, "[tex] missing %s\n", (LPCTSTR)TextureID);
            return -1;
        }
        g_pCatalog->Detach(t);
        t->m_bLowQuality = t->m_bLowAniQuality = m_HuntConfig.m_iTexQuality == 0;
        t->m_bHardware = TRUE;
        t->m_pDraw = m_pRaster ? m_pRaster->m_pdd : NULL;
        t->m_iResX = t->m_iResY = -1;
        t->m_dwFlags |= Flags;
        if (t->m_dwFlags & TEX_SHALLOW) t->m_bLowQuality = t->m_bLowAniQuality = m_HuntConfig.m_iSkyQuality == 0;
        memcpy(&t->m_TexNoAlpha, &m_TexNoAlpha, sizeof(DDPIXELFORMAT));
        memcpy(&t->m_TexAlpha, &m_TexAlpha, sizeof(DDPIXELFORMAT));
        if (!t->Load()) {
            TRACE("[SD3D6Parser::RegisterTexture] STexture Load() Failed - %s\n", (LPCTSTR)TextureID);
            if (getenv("SP2_DEBUG_TEX")) fprintf(stderr, "[tex] load failed %s\n", (LPCTSTR)TextureID);
            delete t;
            return -1;
        }
    }
    SParseTextureItem* item = new SParseTextureItem;
    item->m_pTexture = t;
    item->m_sName = TextureID;
    item->m_pTreeAccel = NULL;
    m_Textures.Add(item);
    if (getenv("SP2_DEBUG_TEX")) {
        TexData* td = TexDataOf(t);
        fprintf(stderr, "[tex] %d %s %dx%d mips=%d trans=%d avg=%08x\n", (int)m_Textures.GetSize() - 1, (LPCTSTR)TextureID,
                td ? td->w[0] : -1, td ? td->h[0] : -1, td ? td->mips : -1, (int)t->m_iTransIndex, td ? td->average : 0);
    }
    return (short)(m_Textures.GetSize() - 1);
}

short SD3D6Parser::RegisterModel(CString ModelID)
{
    for (int i = 0; i < m_Models.GetSize(); i++) {
        if (!m_Models[i] || !m_Models[i]->m_pModel) continue;
        if (m_Models[i]->m_sName == ModelID) return (short)i;
    }
    SModel* m = (SModel*)g_pCatalog->GetResourceByID(SSRSRC_MODEL, ModelID);
    if (!m) return -1;
    SParseModelItem* item = new SParseModelItem;
    item->m_pModel = m;
    item->m_sName = ModelID;
    m_Models.Add(item);
    return (short)(m_Models.GetSize() - 1);
}

short SD3D6Parser::FindModel(CString ModelID)
{
    for (int i = 0; i < m_Models.GetSize(); i++) {
        if (!m_Models[i] || !m_Models[i]->m_pModel) continue;
        if (m_Models[i]->m_sName == ModelID) return (short)i;
    }
    return -1;
}

BOOL SD3D6Parser::VerifyModel(short h)
{
    if (h >= m_Models.GetSize() || h < 0) return FALSE;
    return m_Models[h] && m_Models[h]->m_pModel != NULL;
}

BOOL SD3D6Parser::FindTag(CString TagName, SMapUplandTag& Tag)
{
    for (int i = 0; i < m_Tags.GetSize(); i++) {
        if (m_Tags[i].m_sTag != TagName) continue;
        Tag.m_sTag = m_Tags[i].m_sTag;
        Tag.m_sValue = m_Tags[i].m_sValue;
        Tag.m_bFlags = m_Tags[i].m_bFlags;
        return TRUE;
    }
    return FALSE;
}

short SD3D6Parser::GetTagSize(void) { return (short)m_Tags.GetSize(); }

BOOL SD3D6Parser::GetTag(short Idx, SMapUplandTag& Tag)
{
    if (Idx < 0 || Idx >= m_Tags.GetSize()) return FALSE;
    Tag.m_sTag = m_Tags[Idx].m_sTag;
    Tag.m_sValue = m_Tags[Idx].m_sValue;
    Tag.m_bFlags = m_Tags[Idx].m_bFlags;
    return TRUE;
}

STexture* SD3D6Parser::GetTexture(short Texture)
{
    if (Texture < 0 || Texture >= m_Textures.GetSize()) return NULL;
    return m_Textures[Texture]->m_pTexture;
}

// Copies a 32-bit surface into a texture (the GPS and map screens draw
// into textures this way).
BOOL SD3D6Parser::BltToTexture(short Texture, void* Surface)
{
    if (Texture < 0 || Texture >= m_Textures.GetSize()) return FALSE;
    STexture* t = m_Textures[Texture]->m_pTexture;
    TexData* td = TexDataOf(t);
    LPDIRECTDRAWSURFACE4 s = (LPDIRECTDRAWSURFACE4)Surface;
    if (!td || !s || !s->pixels) {
        TRACE("[SD3D6Parser::BltToTexture] Target Texture is not valid...\n");
        return FALSE;
    }
    int w = t->m_iResX, h = t->m_iResY;
    if (w > td->w[0]) w = td->w[0];
    if (h > td->h[0]) h = td->h[0];
    int count = td->mips;
    td->px[0].resize((size_t)td->w[0] * td->h[0]);
    for (int y = 0; y < h && y < s->height; y++)
        for (int x = 0; x < w && x < s->width; x++)
            td->px[0][(size_t)y * td->w[0] + x] = 0xFF000000u | (s->pixels[(size_t)y * s->width + x] & 0xFFFFFF);
    td->mips = 1;
    td->generateMips(count);
    return TRUE;
}

// ---------------------------------------------------------------- quads
BYTE SD3D6Parser::Quad_GetNumTrees(WORD Adrs) { return m_Quads ? m_Quads[Adrs].m_bNumTrees : 0; }

short SD3D6Parser::Quad_GetTreeHandle(WORD Adrs, BYTE Tree) { return m_Quads ? m_Quads[Adrs].m_iTreeType[Tree] : -1; }

void SD3D6Parser::Quad_GetTreePos(WORD Adrs, BYTE Tree, float& WorldX, float& WorldY)
{
    if (!m_Quads) return;
    BYTE x = (BYTE)(Adrs % 256), y = (BYTE)(Adrs / 256);
    WorldX = (float)((double)x * 256.0 + (double)m_Quads[Adrs].m_bTreeLoc[Tree][0]);
    WorldY = (float)((double)y * 256.0 + (double)m_Quads[Adrs].m_bTreeLoc[Tree][1]);
}

short SD3D6Parser::Quad_GetTexture(WORD Adrs) { return m_Quads ? m_Quads[Adrs].m_iTexture : -1; }
BYTE SD3D6Parser::Quad_GetContent(WORD Adrs) { return m_Quads ? m_Quads[Adrs].m_bContent : 0xff; }

void SD3D6Parser::Quad_SetContent(WORD Adrs, BYTE Cont)
{
    if (m_Quads) m_Quads[Adrs].m_bContent = Cont;
}

float SD3D6Parser::Quad_GetHeight(WORD Adrs) { return m_fHeight ? m_fHeight[Adrs] : 0; }

void SD3D6Parser::Quad_SetTexture(WORD Adrs, short Tex)
{
    if (m_Quads && Tex >= 0) m_Quads[Adrs].m_iTexture = Tex;
}

void SD3D6Parser::Quad_SetTreeHandle(WORD Adrs, BYTE Tree, short Hand)
{
    if (m_Quads && Hand >= 0 && Tree <= 4) m_Quads[Adrs].m_iTreeType[Tree] = Hand;
}

float* SD3D6Parser::Pre_GetBaseHeights(void) { return m_fHeight2; }

short SD3D6Parser::Pre_GetModOutSize(void) { return m_pMap ? (short)m_pMap->m_ModOut.GetSize() : 0; }

SMapModOut* SD3D6Parser::Pre_GetModOut(short Mod)
{
    if (!m_pMap || Mod < 0 || Mod >= m_pMap->m_ModOut.GetSize()) return NULL;
    return &m_pMap->m_ModOut[Mod];
}

// Hides (Type -1) or restores a tree in a quad. Hidden trees move past the
// active count so they can be brought back.
void SD3D6Parser::SetTreeType(int Address, BYTE TreeNum, short Type)
{
    SD3D6Quad* q = &m_Quads[Address];
    if (Type == -1) {
        if (TreeNum >= q->m_bNumTrees) return;
        short t = q->m_iTreeType[TreeNum];
        float sc = q->m_fTreeScale[TreeNum];
        BYTE lx = q->m_bTreeLoc[TreeNum][0], ly = q->m_bTreeLoc[TreeNum][1];
        float ty = q->m_fTreeY[TreeNum];
        for (int i = TreeNum; i < q->m_bNumTrees - 1; i++) {
            q->m_iTreeType[i] = q->m_iTreeType[i + 1];
            q->m_fTreeScale[i] = q->m_fTreeScale[i + 1];
            q->m_bTreeLoc[i][0] = q->m_bTreeLoc[i + 1][0];
            q->m_bTreeLoc[i][1] = q->m_bTreeLoc[i + 1][1];
            q->m_fTreeY[i] = q->m_fTreeY[i + 1];
        }
        q->m_bNumTrees--;
        BYTE n = q->m_bNumTrees;
        q->m_iTreeType[n] = t;
        q->m_fTreeScale[n] = sc;
        q->m_bTreeLoc[n][0] = lx;
        q->m_bTreeLoc[n][1] = ly;
        q->m_fTreeY[n] = ty;
    } else {
        BYTE n = q->m_bNumTrees;
        float sc = q->m_fTreeScale[n];
        BYTE lx = q->m_bTreeLoc[n][0], ly = q->m_bTreeLoc[n][1];
        float ty = q->m_fTreeY[n];
        for (int i = n; i > 0; i--) {
            q->m_iTreeType[i] = q->m_iTreeType[i - 1];
            q->m_fTreeScale[i] = q->m_fTreeScale[i - 1];
            q->m_bTreeLoc[i][0] = q->m_bTreeLoc[i - 1][0];
            q->m_bTreeLoc[i][1] = q->m_bTreeLoc[i - 1][1];
            q->m_fTreeY[i] = q->m_fTreeY[i - 1];
        }
        q->m_iTreeType[0] = Type;
        q->m_fTreeScale[0] = sc;
        q->m_bTreeLoc[0][0] = lx;
        q->m_bTreeLoc[0][1] = ly;
        q->m_fTreeY[0] = ty;
        q->m_bNumTrees++;
    }
}

BOOL SD3D6Parser::VerifyPlace(SVector&) { return TRUE; }
void SD3D6Parser::PreVerifyMove(void) { memset(mark, 0, sizeof(mark)); }

void SD3D6Parser::SetTraceLines(TraceLine* Lines, int NumLines)
{
    m_TraceLines = Lines;
    m_iNumTraceLines = NumLines;
}

// ---------------------------------------------------------------- objects
void SD3D6Parser::PlaceObject(void* Obj, BYTE type, BYTE x, BYTE y)
{
    int a = (y << 8) + x;
    LLObject* o = new LLObject;
    o->m_pNext = m_pObjects[a];
    o->m_bType = type;
    o->m_pData = Obj;
    m_pObjects[a] = o;
}

void SD3D6Parser::PlaceObjectW(void* Obj, BYTE type, double x, double y)
{
    PlaceObject(Obj, type, (BYTE)ParserFtol(x / 256.0), (BYTE)ParserFtol(y / 256.0));
}

BOOL SD3D6Parser::BumpObject(void* Obj, BYTE x, BYTE y)
{
    int a = (y << 8) + x;
    LLObject* o = m_pObjects[a];
    if (!o) return FALSE;
    if (o->m_pData == Obj) {
        m_pObjects[a] = o->m_pNext;
        delete o;
        return TRUE;
    }
    for (LLObject* prev = o; (o = prev->m_pNext) != NULL; prev = o) {
        if (o->m_pData == Obj) {
            prev->m_pNext = o->m_pNext;
            delete o;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL SD3D6Parser::BumpObjectW(void* Obj, double x, double y)
{
    return BumpObject(Obj, (BYTE)ParserFtol(x / 256.0), (BYTE)ParserFtol(y / 256.0));
}

BOOL SD3D6Parser::MoveObject(void* Obj, BYTE sx, BYTE sy, BYTE ex, BYTE ey)
{
    if (sx == ex && sy == ey) return TRUE;
    int a = (sy << 8) + sx, b = (ey << 8) + ex;
    LLObject* o = m_pObjects[a];
    if (!o) return FALSE;
    if (o->m_pData == Obj) {
        m_pObjects[a] = o->m_pNext;
        o->m_pNext = m_pObjects[b];
        m_pObjects[b] = o;
        return TRUE;
    }
    for (LLObject* prev = o; (o = prev->m_pNext) != NULL; prev = o) {
        if (o->m_pData == Obj) {
            prev->m_pNext = o->m_pNext;
            o->m_pNext = m_pObjects[b];
            m_pObjects[b] = o;
            return TRUE;
        }
    }
    TRACE("[SD3D6Parser::MoveObject] Failed to locate object!\n");
    return FALSE;
}

BOOL SD3D6Parser::MoveObjectW(void* Obj, double sx, double sy, double ex, double ey)
{
    return MoveObject(Obj, (BYTE)ParserFtol(sx / 256.0), (BYTE)ParserFtol(sy / 256.0), (BYTE)ParserFtol(ex / 256.0),
                      (BYTE)ParserFtol(ey / 256.0));
}

// Lays a ground decal (blood, tracks) on the terrain under Desc.
void SD3D6Parser::PlaceOverlay(ActorDesc Desc, BYTE Type)
{
    if (Desc.m_iTexture == -1) return;
    if (m_iCurOverlay >= m_HuntConfig.m_iOverlayCount) m_iCurOverlay = 0;
    SParseOverlay* o;
    if (m_iCurOverlay >= m_iNumOverlays) {
        o = &m_Overlays[m_iNumOverlays];
        o->m_Desc.m_iNumDecals = (short)m_iNumOverlays;
        m_iNumOverlays++;
        m_iCurOverlay = m_iNumOverlays;
    } else {
        BumpObjectW(&m_Overlays[m_iCurOverlay], m_Overlays[m_iCurOverlay].m_Desc.m_fPos[0], m_Overlays[m_iCurOverlay].m_Desc.m_fPos[2]);
        o = &m_Overlays[m_iCurOverlay];
        o->m_Desc.m_iNumDecals = (short)m_iCurOverlay;
        m_iCurOverlay++;
    }
    o->m_bType = Type;
    o->m_Desc.m_iFlags = ADESC_VISIBLE | ADESC_OVERLAY;
    for (int i = 0; i < 3; i++) {
        o->m_Desc.m_fPos[i] = Desc.m_fPos[i];
        o->m_Desc.m_fRotation[i] = Desc.m_fRotation[i];
    }
    o->m_Desc.m_fScale = Desc.m_fScale;
    o->m_Desc.m_iTexture = Desc.m_iTexture;
    o->m_Desc.m_sName = "\xe5";
    STexture* t = m_Textures[Desc.m_iTexture]->m_pTexture;
    float s = Desc.m_fScale * t->m_fScale * 8.0f;
    int w = t->GetWidth(), h = t->GetHeight();
    double top = (double)h * s / 128.0;
    double off = top * t->m_fOffsetY;
    top -= off;
    double half = (double)w * s / 256.0;
    double cx[4] = {-half, half, half, -half};
    double cz[4] = {top, top, -off, -off};
    double sn = sin(o->m_Desc.m_fRotation[1]), cs = cos(o->m_Desc.m_fRotation[1]);
    double px = Desc.m_fPos[0], pz = Desc.m_fPos[2];
    double mx = 0, mz = 0;
    for (int i = 0; i < 4; i++) {
        double x = cx[i], z = cz[i];
        cx[i] = x * cs - z * sn + px;
        cz[i] = x * sn + z * cs + pz;
        mx += cx[i];
        mz += cz[i];
    }
    mx /= 4;
    mz /= 4;
    if (mx < 0) mx += 65536;
    if (mz < 0) mz += 65536;
    if (mx >= 65536) mx -= 65536;
    if (mz >= 65536) mz -= 65536;
    if (mx > 65280) mx = 65280;
    if (mz > 65280) mz = 65280;
    for (int i = 0; i < 4; i++) {
        double y = HitGround(cx[i], cz[i]) + 0.200000003;
        o->m_Mesh[i][0] = (float)cx[i];
        o->m_Mesh[i][1] = (float)y;
        o->m_Mesh[i][2] = (float)cz[i];
    }
    o->m_Desc.m_fPos[0] = (float)mx;
    o->m_Desc.m_fPos[1] = (float)(HitGround(mx, mz) + 0.200000003);
    o->m_Desc.m_fPos[2] = (float)mz;
    PlaceObjectW(o, 0, o->m_Desc.m_fPos[0], o->m_Desc.m_fPos[2]);
}

// Height of the (walled) terrain at a world position.
double SD3D6Parser::HitGround(double X, double Y)
{
    if (X < 0) X += 65536.0;
    if (Y < 0) Y += 65536.0;
    if (X >= 65536.0) X -= 65536.0;
    if (Y >= 65536.0) Y -= 65536.0;
    if (X > 65278.0) X = 65278.0;
    if (Y > 65278.0) Y = 65278.0;
    double fx = X / 256.0;
    int ix = (int)floor(fx);
    int ix1 = ix + 1;
    double fz = Y / 256.0;
    int iz = (int)floor(fz);
    int iz1 = iz + 1;
    int i00 = (iz << 8) + ix, i01 = (iz << 8) + ix1, i10 = (iz1 << 8) + ix, i11 = (iz1 << 8) + ix1;
    const float* H = m_fHeight;
    if ((double)ix == fx && (double)iz == fz) return H[i00];
    double v = fz - (double)iz;
    double u = (double)ix1 - fx;
    double a, b, t;
    if (u > v) {
        a = (H[i00] - H[i01]) * (u - v) + H[i01];
        b = (H[i00] - H[i10]) * (u - v) + H[i10];
        t = v / (1.0 - (u - v));
    } else {
        a = (H[i11] - H[i01]) * (v - u) + H[i01];
        b = (H[i11] - H[i10]) * (v - u) + H[i10];
        t = u / (1.0 - (v - u));
    }
    return (b - a) * t + a;
}

// ---------------------------------------------------------------- camera
void SD3D6Parser::SetCameraPos(float X, float Y, float Z)
{
    m_Camera.m_fX = X;
    m_Camera.m_fY = Y;
    m_Camera.m_fZ = Z;
    if (m_pRaster) m_pRaster->SetCameraPos(X, Y, Z);
}

void SD3D6Parser::SetCameraDir(float Pitch, float Yaw, float Roll)
{
    m_Camera.m_fPitch = Pitch;
    m_Camera.m_fYaw = Yaw;
    m_Camera.m_fRoll = Roll;
    if (m_pRaster) m_pRaster->SetCameraDir(Pitch, Yaw, Roll);
}

void SD3D6Parser::SetCameraLens(float FOV, float Near, float Far)
{
    m_Camera.m_fFOV = FOV;
    m_Camera.m_fNear = Near;
    m_Camera.m_fFar = Far;
    if (m_pRaster) m_pRaster->SetCameraLens(FOV, Near, Far);
}

// The original passes the scale to the rasteriser's SetCameraPos (a slip
// that only matters until the next SetCameraPos); kept as it was.
void SD3D6Parser::SetCameraScale(float SX, float SY, float SZ)
{
    m_Camera.m_fSX = SX;
    m_Camera.m_fSY = SY;
    m_Camera.m_fSZ = SZ;
    if (m_pRaster) m_pRaster->SetCameraPos(SX, SY, SZ);
}

void SD3D6Parser::SetCameraView(CRect View, CRect Clip)
{
    m_Camera.m_View = View;
    m_Camera.m_Clip = Clip;
    if (m_pRaster) m_pRaster->SetViewport(View, Clip);
}

void SD3D6Parser::GetCameraPos(float& X, float& Y, float& Z)
{
    X = m_Camera.m_fX;
    Y = m_Camera.m_fY;
    Z = m_Camera.m_fZ;
}

void SD3D6Parser::GetCameraDir(float& P, float& Y, float& R)
{
    P = m_Camera.m_fPitch;
    Y = m_Camera.m_fYaw;
    R = m_Camera.m_fRoll;
}

void SD3D6Parser::GetCameraLens(float& F, float& N, float& Fa)
{
    F = m_Camera.m_fFOV;
    N = m_Camera.m_fNear;
    Fa = m_Camera.m_fFar;
}

void SD3D6Parser::GetCameraScale(float& X, float& Y, float& Z)
{
    X = m_Camera.m_fSX;
    Y = m_Camera.m_fSY;
    Z = m_Camera.m_fSZ;
}

void SD3D6Parser::GetCameraView(CRect& View, CRect& Clip)
{
    View = m_Camera.m_View;
    Clip = m_Camera.m_Clip;
}

void SD3D6Parser::DynamicSizeView(CRect NView)
{
    SetCameraView(NView, m_Camera.m_Clip);
    CalcCamera();
}

void SD3D6Parser::CalcCamera(void)
{
    if (m_pRaster) m_pRaster->CalcCamera();
}
