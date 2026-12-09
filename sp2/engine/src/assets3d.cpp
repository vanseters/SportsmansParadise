// 3D asset resources of the Sunstorm engine: STexture (palettised MIP
// chains from .mip banks and .skn skins), SModel/SModelFrame, SMesh and
// SSMLoader. Texture pixels are kept as 8-bit indices plus a palette; the
// software renderer samples them directly.
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "SResourceVisitor.h"
#include "SDXDraw.h"
#include "STexture.h"
#include "SModel.h"
#include "SMesh.h"
#include "SSMLoader.h"
#include "texdata.h"
#undef min
#undef max

// ---------------------------------------------------------------------- STexture
IMPLEMENT_SERIAL(STexture, SResource, 4)
BOOL STexture::m_bInMipIO = FALSE;

// Open .mip banks are kept while textures load in a batch (Begin/EndMipIO).
static std::map<std::string, std::vector<uint8_t>> g_mipFiles;

void STexture::BeginMipIO(BOOL)
{
    if (!m_bInMipIO) g_mipFiles.clear();
    m_bInMipIO = TRUE;
}

void STexture::EndMipIO()
{
    g_mipFiles.clear();
    m_bInMipIO = FALSE;
}

STexture::STexture() { Initialize(); }
STexture::~STexture() { CleanUp(); }

void STexture::Initialize()
{
    m_dwFlags = m_dwExFlags = 0;
    m_dwLocationInMipFile = 0;
    m_KillZoneTop = m_KillZoneLeft = m_KillZoneRight = m_KillZoneBottom = 0;
    m_fOffsetX = m_fOffsetY = 0;
    m_iType = Ground;
    memset(m_Color, 0, sizeof(m_Color));
    m_BlockPercentage = 0;
    m_bHardware = TRUE;
    m_iMIPs = 0;
    m_iResX = m_iResY = 0;
    memset(m_aPal, 0, sizeof(m_aPal));
    m_pDraw = NULL;
    m_fScale = 1.0f;
    m_fAgeScale[0] = m_fAgeScale[1] = 1.0f;
    m_fCollideWidth = 0;
    m_pMIPTable = NULL;
    m_iTransIndex = -1;
    m_bMIPsDone = FALSE;
    m_bLowQuality = FALSE;
    m_bLowAniQuality = FALSE;
    m_phImage = NULL;
    m_bAlphaBits = 0;
    m_psImage = NULL;
    m_pCollide = NULL;
    m_iColX = m_iColY = 0;
    m_dwAlpha = m_dwTrans = 0;
}

void STexture::CleanUp()
{
    delete TexDataOf(this);
    m_phImage = NULL;
    delete[] m_pCollide;
    m_pCollide = NULL;
}

int STexture::IdealMIPs(int w, int h)
{
    int n = 1;
    if (w < 4 || h < 4) return n;
    for (;;) {
        w /= 2;
        h /= 2;
        if (w < 4 || h < 4) break;
        n++;
    }
    return n;
}

void STexture::BuildShiftTables() {}
BOOL STexture::Init_DirectX() { return TRUE; }
BOOL STexture::Init_SCS() { return TRUE; }
void STexture::SetPixelFormat(LPDDPIXELFORMAT) {}
BOOL STexture::SetPalette(SDXPalette*) { return TRUE; }
void STexture::AddBitmapFile(CString fName) { m_BitmapFileList.AddTail(fName); }
int STexture::Apply(SResourceVisitor* v) { return v->ApplyToTexture(this); }
int STexture::GetWidth() { return m_iResX; }
int STexture::GetHeight() { return m_iResY; }
void* STexture::GetMIP(int mip)
{
    TexData* t = TexDataOf(this);
    return (t && mip >= 0 && mip < t->mips) ? t->idx[mip].data() : NULL;
}

void STexture::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    int type = m_iType;
    BYTE pal[0x300];
    if (ar.IsStoring()) {
        for (int i = 0; i < 256; i++) { pal[i * 3] = m_aPal[i][0]; pal[i * 3 + 1] = m_aPal[i][1]; pal[i * 3 + 2] = m_aPal[i][2]; }
        ar.Write(pal, 0x300);
        ar << m_iMIPs << m_iResX << m_iResY << type << m_sTitle << m_BlockPercentage << m_Color[0] << m_Color[1]
           << m_Color[2] << m_fScale << m_fAgeScale[0] << m_fAgeScale[1] << m_bMIPsDone << m_MIPFile << m_fOffsetX
           << m_fOffsetY << m_KillZoneTop << m_KillZoneLeft << m_KillZoneBottom << m_KillZoneRight
           << m_dwLocationInMipFile << m_iTransIndex << m_dwFlags << m_dwExFlags;
    } else {
        ar.Read(pal, 0x300);
        ar >> m_iMIPs >> m_iResX >> m_iResY >> type >> m_sTitle >> m_BlockPercentage >> m_Color[0] >> m_Color[1]
           >> m_Color[2] >> m_fScale >> m_fAgeScale[0] >> m_fAgeScale[1] >> m_bMIPsDone >> m_MIPFile >> m_fOffsetX
           >> m_fOffsetY >> m_KillZoneTop >> m_KillZoneLeft >> m_KillZoneBottom >> m_KillZoneRight
           >> m_dwLocationInMipFile;
        if (m_iSchema == 2) {
            m_iTransIndex = 0xfd;
        } else {
            ar >> m_iTransIndex;
        }
        if (m_iTransIndex < 0) m_iTransIndex = -1;
        if (m_iSchema == 4) ar >> m_dwFlags >> m_dwExFlags;
        for (int i = 0; i < 256; i++) {
            m_aPal[i][0] = pal[i * 3];
            m_aPal[i][1] = pal[i * 3 + 1];
            m_aPal[i][2] = pal[i * 3 + 2];
            m_aPal[i][3] = 0;
        }
    }
    m_iSchema = 4;
    m_iType = (TextureType)type;
    m_BitmapFileList.Serialize(ar);
}

void STexture::LoadResources(CString& pathPrefix, LPVOID)
{
    m_bHardware = FALSE;
    m_sPathPrefix = pathPrefix;
}

SResource* STexture::Duplicate(SResource* pExisting)
{
    STexture* t = pExisting ? (STexture*)pExisting : new STexture;
    SResource::Duplicate(t);
    t->m_dwFlags = m_dwFlags;
    t->m_dwExFlags = m_dwExFlags;
    t->m_dwLocationInMipFile = m_dwLocationInMipFile;
    t->m_KillZoneTop = m_KillZoneTop;
    t->m_KillZoneLeft = m_KillZoneLeft;
    t->m_KillZoneRight = m_KillZoneRight;
    t->m_KillZoneBottom = m_KillZoneBottom;
    t->m_fOffsetX = m_fOffsetX;
    t->m_fOffsetY = m_fOffsetY;
    t->m_sPathPrefix = m_sPathPrefix;
    t->m_sTitle = m_sTitle;
    t->m_iType = m_iType;
    memcpy(t->m_Color, m_Color, sizeof(m_Color));
    t->m_BlockPercentage = m_BlockPercentage;
    t->m_iMIPs = m_iMIPs;
    t->m_iResX = m_iResX;
    t->m_iResY = m_iResY;
    memcpy(t->m_aPal, m_aPal, sizeof(m_aPal));
    t->m_fScale = m_fScale;
    t->m_fAgeScale[0] = m_fAgeScale[0];
    t->m_fAgeScale[1] = m_fAgeScale[1];
    t->m_iTransIndex = m_iTransIndex;
    t->m_MIPFile = m_MIPFile;
    t->m_bMIPsDone = m_bMIPsDone;
    for (POSITION p = m_BitmapFileList.GetHeadPosition(); p;) t->m_BitmapFileList.AddTail(m_BitmapFileList.GetNext(p));
    return t;
}

// Builds the runtime image from one MIP-bank record: width, height, MIP
// count, data size, a 256-entry RGBQUAD palette, then the MIP levels (rows
// stored bottom-up).
static TexData* DecodeMipRecord(STexture* t, const uint8_t* d, size_t n)
{
    if (n < 16 + 1024) return NULL;
    int32_t w, h, mips;
    uint32_t size;
    memcpy(&w, d, 4);
    memcpy(&h, d + 4, 4);
    memcpy(&mips, d + 8, 4);
    memcpy(&size, d + 12, 4);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || mips <= 0 || mips > 12) return NULL;
    const uint8_t* pal = d + 16;
    const uint8_t* px = d + 16 + 1024;
    if (16 + 1024 + (size_t)size > n) size = (uint32_t)(n - 16 - 1024);
    TexData* td = new TexData;
    td->trans = t->m_iTransIndex;
    for (int i = 0; i < 256; i++) {
        uint32_t a = (i == td->trans) ? 0 : 0xFF000000u;
        td->pal[i] = a | (pal[i * 4 + 2] << 16) | (pal[i * 4 + 1] << 8) | pal[i * 4];
    }
    size_t off = 0;
    int cw = w, ch = h;
    td->mips = 0;
    for (int m = 0; m < mips && m < TexData::kMaxMips; m++) {
        if (off + (size_t)cw * ch > size) break;
        td->w[m] = cw;
        td->h[m] = ch;
        td->idx[m].resize((size_t)cw * ch);
        for (int y = 0; y < ch; y++) memcpy(&td->idx[m][(size_t)y * cw], px + off + (size_t)(ch - 1 - y) * cw, cw);
        off += (size_t)cw * ch;
        td->mips++;
        cw /= 2;
        ch /= 2;
        if (cw < 1 || ch < 1) break;
    }
    if (!td->mips) { delete td; return NULL; }
    return td;
}

// Collision mask for pixel-accurate hits (STexture::m_pCollide): one bit
// per texel of the top level actually used, set where the texel is opaque.
// As in Init_DirectX, a single-level texture of 256 or more has none.
static void BuildCollideMask(STexture* t, TexData* td)
{
    delete[] t->m_pCollide;
    t->m_pCollide = NULL;
    t->m_iColX = t->m_iColY = -1;
    int w = td->w[0], h = td->h[0];
    if (td->mips == 1 && (w >= 256 || h >= 256)) return;
    t->m_pCollide = new DWORD[((size_t)w * h + 31) / 32 + 16];
    memset(t->m_pCollide, 0, (((size_t)w * h + 31) / 32 + 16) * sizeof(DWORD));
    t->m_iColX = (short)w;
    t->m_iColY = (short)h;
    td->solid.assign((size_t)w * h, 0);
    for (int i = 0; i < w * h; i++) {
        bool solid = td->idx[0].size() ? (td->idx[0][i] != (uint8_t)td->trans || td->trans < 0) : (td->px[0][i] >> 24) != 0;
        td->solid[i] = solid;
        if (solid) t->m_pCollide[i >> 5] |= 1u << (i & 31);
    }
}

static int IdealMipCount(int w, int h)
{
    int n = 1;
    if (w < 4 || h < 4) return n;
    for (;;) {
        w >>= 1;
        h >>= 1;
        if (w < 4 || h < 4) break;
        n++;
    }
    return n;
}

// Applies the quality settings the way STexture::Load did: the MIP count is
// the ideal one for the size, low quality drops the top level (animals use
// their own setting), and shallow textures keep a single level.
static void FinishTexture(STexture* t, TexData* td)
{
    delete TexDataOf(t);
    t->m_phImage = (LPD3DTEXT)(void*)td;
    td->buildARGB();
    if (td->px[0].size() && td->mips == 1) td->generateMips(IdealMipCount(td->w[0], td->h[0]));
    int ideal = IdealMipCount(td->w[0], td->h[0]);
    if (td->mips > ideal) td->mips = ideal;
    if (!(t->m_dwFlags & TEX_FORCESIZE) && td->mips > 1 &&
        ((t->m_bLowQuality && t->m_iType != STexture::Animal) || (t->m_bLowAniQuality && t->m_iType == STexture::Animal)))
        td->dropTop();
    if (t->m_dwFlags & TEX_SHALLOW) td->mips = 1;
    BuildCollideMask(t, td);
    t->m_iResX = td->w[0];
    t->m_iResY = td->h[0];
    t->m_iMIPs = td->mips;
    td->buildAverages();
}

BOOL STexture::Load(CFile* fp, DWORD position)
{
    if (position != (DWORD)-1) fp->Seek(position, CFile::begin);
    std::vector<uint8_t> rec(88420);
    UINT got = fp->Read(rec.data(), (UINT)rec.size());
    TexData* td = DecodeMipRecord(this, rec.data(), got);
    if (!td) return FALSE;
    FinishTexture(this, td);
    return TRUE;
}

BOOL STexture::Load(CString*)
{
    return Load();
}

// Loads from the texture's MIP bank (the CD ships every texture pre-mipped).
BOOL STexture::Load()
{
    if (!m_bMIPsDone || m_MIPFile.IsEmpty()) return FALSE;
    CString path = m_sPathPrefix.IsEmpty() ? m_MIPFile : m_sPathPrefix + "\\" + m_MIPFile;
    std::string key = (LPCTSTR)path;
    auto it = g_mipFiles.find(key);
    if (it == g_mipFiles.end()) {
        CFile f;
        if (!f.Open(path, CFile::modeRead | CFile::shareDenyNone)) {
            TRACE("STexture: cannot open %s\n", (LPCTSTR)path);
            return FALSE;
        }
        std::vector<uint8_t> all((size_t)f.GetLength());
        f.Read(all.data(), (UINT)all.size());
        it = g_mipFiles.emplace(key, std::move(all)).first;
    }
    const std::vector<uint8_t>& d = it->second;
    if (m_dwLocationInMipFile >= d.size()) return FALSE;
    TexData* td = DecodeMipRecord(this, d.data() + m_dwLocationInMipFile, d.size() - m_dwLocationInMipFile);
    if (!m_bInMipIO) g_mipFiles.clear();
    if (!td) return FALSE;
    FinishTexture(this, td);
    return TRUE;
}

BOOL STexture::Create(LPDDRAW Draw, BOOL Hardware, int MIPs, int Width, int Height, BOOL)
{
    m_pDraw = Draw;
    m_bHardware = Hardware;
    TexData* td = new TexData;
    td->trans = -1;
    for (int i = 0; i < 256; i++) td->pal[i] = 0xFF000000u | (i << 16) | (i << 8) | i;
    int w = Width, h = Height;
    td->mips = 0;
    for (int m = 0; m < MIPs && m < TexData::kMaxMips && w >= 1 && h >= 1; m++) {
        td->w[m] = w; td->h[m] = h;
        td->idx[m].assign((size_t)w * h, 0);
        td->mips++;
        w /= 2; h /= 2;
    }
    td->direct.assign((size_t)Width * Height, 0xFF000000u);
    FinishTexture(this, td);
    return TRUE;
}

void STexture::SetTransparency() {}

// .skn skins: "SKNM", 256x256 with 7 MIPs and a 768-byte palette.
BOOL STexture::MIPFromSKN(CString name)
{
    CFile f;
    if (!f.Open(name, CFile::modeRead | CFile::shareDenyNone)) return FALSE;
    std::vector<uint8_t> d((size_t)f.GetLength());
    f.Read(d.data(), (UINT)d.size());
    if (d.size() < 8 || memcmp(d.data(), "SKNM", 4)) return FALSE;
    TexData* td = SknDecode(d, m_iTransIndex);
    if (!td) return FALSE;
    FinishTexture(this, td);
    return TRUE;
}

// A texture from a bitmap: a matching .skn skin is used if there is one,
// otherwise an 8-bit BMP (at most 512x512) is loaded and MIP-mapped here.
BOOL STexture::MIPFromDisk(CString name)
{
    CString skn = name.Left(name.GetLength() - 3) + "skn";
    if (MIPFromSKN(skn)) return TRUE;
    CFile f;
    if (!f.Open(name, CFile::modeRead | CFile::shareDenyNone)) return FALSE;
    std::vector<uint8_t> d((size_t)f.GetLength());
    f.Read(d.data(), (UINT)d.size());
    if (d.size() < 54 || d[0] != 'B' || d[1] != 'M') return FALSE;
    uint32_t pixOff, hdr, ncol;
    int32_t w, h;
    uint16_t bpp;
    memcpy(&pixOff, &d[10], 4);
    memcpy(&hdr, &d[14], 4);
    memcpy(&w, &d[18], 4);
    memcpy(&h, &d[22], 4);
    memcpy(&bpp, &d[28], 2);
    memcpy(&ncol, &d[46], 4);
    if (bpp != 8 || w > 512 || h > 512 || w <= 0 || h <= 0) return FALSE;
    if (!ncol) ncol = 256;
    TexData* td = new TexData;
    td->trans = m_iTransIndex;
    memset(td->pal, 0, sizeof(td->pal));
    for (uint32_t i = 0; i < ncol && i < 256 && 14 + hdr + i * 4 + 3 < d.size(); i++) {
        const uint8_t* q = &d[14 + hdr + i * 4];
        td->pal[i] = ((int)i == td->trans ? 0u : 0xFF000000u) | q[2] << 16 | q[1] << 8 | q[0];
        m_aPal[i][0] = q[0];
        m_aPal[i][1] = q[1];
        m_aPal[i][2] = q[2];
        m_aPal[i][3] = 0;
    }
    int stride = (w + 3) & ~3;
    td->mips = 1;
    td->w[0] = w;
    td->h[0] = h;
    td->idx[0].assign((size_t)w * h, 0);
    for (int y = 0; y < h; y++) {
        size_t row = pixOff + (size_t)(h - 1 - y) * stride;
        if (row + w <= d.size()) memcpy(&td->idx[0][(size_t)y * w], &d[row], w);
    }
    FinishTexture(this, td);
    return TRUE;
}
int STexture::PregenerateMips(CFile*, DWORD) { return 0; }
BOOL STexture::PregenerateMips(CString) { return FALSE; }
BOOL STexture::DeleteMipFile() { return FALSE; }

// ------------------------------------------------------------------ SModelFrame
IMPLEMENT_SERIAL(SModelFrame, CObject, 1)

SModelFrame::SModelFrame()
{
    m_Resource = NULL;
    m_fScale = 1.0f;
    m_fPreRotation = 0;
    m_fOffset[0] = m_fOffset[1] = m_fOffset[2] = 0;
}

void SModelFrame::Serialize(CArchive& ar)
{
    if (ar.IsStoring())
        ar << m_FrameCatID << m_FrameName << m_fScale << m_fPreRotation << m_fOffset[0] << m_fOffset[1] << m_fOffset[2];
    else
        ar >> m_FrameCatID >> m_FrameName >> m_fScale >> m_fPreRotation >> m_fOffset[0] >> m_fOffset[1] >> m_fOffset[2];
}

// ----------------------------------------------------------------------- SModel
IMPLEMENT_SERIAL(SModel, SResource, 1)

SModel::SModel()
{
    m_iCurrentFrame = -1;
    m_bRGBColors[0] = m_bRGBColors[1] = m_bRGBColors[2] = 0;
    m_fBoundBox[0][0] = m_fBoundBox[0][1] = m_fBoundBox[1][0] = m_fBoundBox[1][1] = 0;
    m_bBillboard = m_bOverlay = m_bUse3D = m_bHas3D = FALSE;
}

SModel::~SModel()
{
    for (int i = 0; i < m_Frames.GetSize(); i++) delete m_Frames[i];
    for (int i = 0; i < m_Anims.GetSize(); i++) delete m_Anims[i];
}

void SModel::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        ar << m_Title << m_bRGBColors[0] << m_bRGBColors[1] << m_bRGBColors[2] << m_fBoundBox[0][0] << m_fBoundBox[0][1]
           << m_fBoundBox[1][0] << m_fBoundBox[1][1];
    } else {
        ar >> m_Title >> m_bRGBColors[0] >> m_bRGBColors[1] >> m_bRGBColors[2] >> m_fBoundBox[0][0] >> m_fBoundBox[0][1]
           >> m_fBoundBox[1][0] >> m_fBoundBox[1][1];
    }
    m_Frames.Serialize(ar);
}

void SModel::LoadResources(CString&, LPVOID) {}
int SModel::Apply(SResourceVisitor* v) { return v->ApplyToModel(this); }

SModelFrame* SModel::FindFrame(CString name)
{
    for (int i = 0; i < m_Frames.GetSize(); i++)
        if (m_Frames[i]->m_FrameName == name) return m_Frames[i];
    return NULL;
}

// ------------------------------------------------------------------------ SMesh
IMPLEMENT_SERIAL(SMesh, SResource, 1)

SMesh::SMesh() { Initialize(); }
SMesh::~SMesh() { CleanUp(); }

void SMesh::Initialize()
{
    m_bZBuffered = TRUE;
    memset(m_Color, 0, sizeof(m_Color));
    m_BlockPercentage = 0;
    memset(m_BoundingBox, 0, sizeof(m_BoundingBox));
    memset(m_fHighRange, 0, sizeof(m_fHighRange));
    memset(m_fCollideBox, 0, sizeof(m_fCollideBox));
    m_iNumVerts = m_iNumTris = 0;
    m_Verts = NULL;
    m_Tris = NULL;
}

void SMesh::CleanUp()
{
    delete[] m_Verts;
    delete[] m_Tris;
    m_Verts = NULL;
    m_Tris = NULL;
    m_iNumVerts = m_iNumTris = 0;
}

void SMesh::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        ar << m_BlockPercentage << m_sFileName << m_sTitle << m_Color[0] << m_Color[1] << m_Color[2] << m_BoundingBox[0][0]
           << m_BoundingBox[0][1] << m_BoundingBox[1][0] << m_BoundingBox[1][1] << m_bZBuffered;
    } else {
        ar >> m_BlockPercentage >> m_sFileName >> m_sTitle >> m_Color[0] >> m_Color[1] >> m_Color[2] >> m_BoundingBox[0][0]
           >> m_BoundingBox[0][1] >> m_BoundingBox[1][0] >> m_BoundingBox[1][1] >> m_bZBuffered;
    }
}

int SMesh::Apply(SResourceVisitor* v) { return v->ApplyToMesh(this); }
void SMesh::LoadResources(CString& pathPrefix, LPVOID) { m_sPathPrefix = pathPrefix; }
BOOL SMesh::Load() { return Load(m_sPathPrefix.IsEmpty() ? m_sFileName : m_sPathPrefix + "\\" + m_sFileName); }
BOOL SMesh::Load(CString) { return FALSE; }

// -------------------------------------------------------------------- SSMLoader
IMPLEMENT_SERIAL(SSMLoader, SResource, 1)

SSMLoader::SSMLoader() {}
SSMLoader::~SSMLoader() {}
void SSMLoader::SetFileName(CString& newName) { m_szFileName = newName; }

void SSMLoader::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsLoading()) ar >> m_szFileName;
    else ar << m_szFileName;
}

int SSMLoader::Apply(SResourceVisitor* rv) { return rv->ApplyToSSMLoader(this); }
void SSMLoader::LoadResources(CString& prefixPath, LPVOID) { m_szPathPrefix = prefixPath; }

CString SSMLoader::GetFile(BOOL withPath)
{
    if (withPath && !m_szPathPrefix.IsEmpty()) return m_szPathPrefix + "\\" + m_szFileName;
    return m_szFileName;
}
