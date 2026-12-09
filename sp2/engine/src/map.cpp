// SMapUpland: the hunting-area map (.gmx). A 256x256 grid of quads, each
// 256 world units wide, with vertex heights, ground textures, up to four
// trees per quad, placed models/sound sources and string tags.
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "SParseTypes.h"
#include "smapupland.h"
#undef min
#undef max

IMPLEMENT_DYNAMIC(SMapUpland, CObject)

SMapUpland::SMapUpland()
{
    m_iAccess = GameServer;
    memset(m_fHeight, 0, sizeof(m_fHeight));
    m_Quads = new SMapUplandQuad[65536];
    memset(m_Quads, 0, sizeof(SMapUplandQuad) * 65536);
}

SMapUpland::~SMapUpland()
{
    Cleanup();
    delete[] m_Quads;
}

BOOL SMapUpland::Cleanup()
{
    m_sTexOut.RemoveAll();
    m_sTreeOut.RemoveAll();
    m_ModOut.RemoveAll();
    m_Tags.RemoveAll();
    return TRUE;
}

BOOL SMapUpland::Init(CString Database)
{
    CFile f;
    if (!f.Open(Database, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("SMapUpland: cannot open %s\n", (LPCTSTR)Database);
        return FALSE;
    }
    SetAccess(GameServer);
    m_Tags.RemoveAll();
    m_sTexOut.RemoveAll();
    CArchive ar(&f, CArchive::load);
    Serialize(ar);
    return m_Tags.GetSize() > 0 || m_sTexOut.GetSize() > 0;
}

// Reads a map file (the game server loads maps through Init; the location menu serializes them
// with QuickScan access to read their names and descriptions).
void SMapUpland::Serialize(CArchive& ar)
{
    if (!ar.IsLoading() || !ar.GetFile()) return;
    CFile& f = *ar.GetFile();
    m_Tags.RemoveAll();
    std::vector<uint8_t> d((size_t)f.GetLength());
    f.SeekToBegin();
    f.Read(d.data(), (UINT)d.size());
    size_t p = 0;
    auto need = [&](size_t n) { return p + n <= d.size(); };
    auto u8 = [&]() -> uint8_t { return need(1) ? d[p++] : 0; };
    auto u16 = [&]() -> uint16_t { uint16_t v = 0; if (need(2)) memcpy(&v, &d[p], 2); p += 2; return v; };
    auto i16 = [&]() -> int16_t { int16_t v = 0; if (need(2)) memcpy(&v, &d[p], 2); p += 2; return v; };
    auto i32 = [&]() -> int32_t { int32_t v = 0; if (need(4)) memcpy(&v, &d[p], 4); p += 4; return v; };
    auto f32 = [&]() -> float { float v = 0; if (need(4)) memcpy(&v, &d[p], 4); p += 4; return v; };
    auto str = [&](size_t n) -> CString {
        std::string s;
        if (need(n)) s.assign((const char*)&d[p], n);
        p += n;
        return CString(s.c_str());
    };
    if (d.size() < 14 || memcmp(d.data(), "SMAP", 4)) {
        TRACE("SMapUpland: not a map\n");
        return;
    }
    p = 4;
    uint8_t ver = u8();
    u8();
    int nChunks = i32();
    int offset = i32();
    if (ver != 2) {
        TRACE("SMapUpland: unsupported version\n");
        return;
    }
    p = offset;
    for (int c = 0; c < nChunks && p < d.size(); c++) {
        uint8_t type = u8();
        u8();
        int size = i32();
        size_t start = p;
        switch (type) {
        case 1: {
            int n = i32();
            for (int i = 0; i < n; i++) {
                SMapUplandTag t;
                uint16_t kl = u16();
                t.m_bFlags = u8();
                uint16_t vl = u16();
                t.m_sTag = str(kl);
                t.m_sValue = str(vl);
                m_Tags.Add(t);
            }
            break;
        }
        case 2:
            if (need(0x40000)) memcpy(m_fHeight, &d[p], 0x40000);
            p += 0x40000;
            break;
        case 5: {
            int n = i32();
            for (int i = 0; i < n; i++) {
                SMapUplandModel_Output m;
                m.m_sCatID = str(u16());
                m.m_fX = f32();
                m.m_fY = f32();
                m.m_fAngle = f32();
                m.m_fRise = f32();
                m.m_fScale = f32();
                m.m_bType = u8();
                m.m_bRepeat = i32();
                m.m_bVolume = u8();
                m.m_fMinDelay = f32();
                m.m_fMaxDelay = f32();
                m.m_iSkin = i16();
                m_ModOut.Add(m);
            }
            break;
        }
        case 6: {
            int n = i32();
            for (int i = 0; i < n; i++) m_sTexOut.Add(str(u16()));
            n = i32();
            for (int i = 0; i < n; i++) m_sTreeOut.Add(str(u16()));
            break;
        }
        case 8:
            for (int i = 0; i < 65536; i++) {
                SMapUplandQuad& q = m_Quads[i];
                for (int j = 0; j < 4; j++) {
                    q.m_bTreeAge[j] = u8();
                    q.m_bTreeType[j] = u8();
                    q.m_bTreeDens[j] = u8();
                    q.m_bTreeLoc[j][0] = u8();
                    q.m_bTreeLoc[j][1] = u8();
                }
                q.m_bUV = u8();
                q.m_bTexture = u8();
            }
            break;
        default:
            p = start + size;
            break;
        }
    }
    if (m_iAccess == GameServer) {
        // Heights are stored in eighths; rows are flipped so +Z runs north,
        // and quads (which sit between vertex rows) move up one row.
        for (int i = 0; i < 65536; i++) m_fHeight[i] *= 8.0f;
        for (int r = 0; r < 128; r++) {
            int a = r << 8, b = (255 - r) << 8;
            for (int c = 0; c < 256; c++, a++, b++) {
                float t = m_fHeight[a];
                m_fHeight[a] = m_fHeight[b];
                m_fHeight[b] = t;
                SMapUplandQuad q = m_Quads[a];
                m_Quads[a] = m_Quads[b];
                m_Quads[b] = q;
            }
        }
        for (int r = 0; r < 255; r++)
            for (int c = 0; c < 256; c++) m_Quads[(r << 8) + c] = m_Quads[(r << 8) + c + 256];
        for (int i = 0; i < 65536; i++)
            for (int j = 0; j < 4; j++) m_Quads[i].m_bTreeLoc[j][1] = 255 - m_Quads[i].m_bTreeLoc[j][1];
        for (int i = 0; i < m_ModOut.GetSize(); i++) m_ModOut[i].m_fY = 65536.0f - m_ModOut[i].m_fY - 256.0f;
    }
    return;
}


// Height of the ground at a world position: each quad is split into two
// triangles along its diagonal and interpolated within the triangle.
double SMapUpland::HitGround(double X, double Y)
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
    if ((double)ix == fx && (double)iz == fz) return m_fHeight[i00];
    double v = fz - (double)iz;
    double u = (double)ix1 - fx;
    double a, b, t;
    if (u > v) {
        a = (m_fHeight[i00] - m_fHeight[i01]) * (u - v) + m_fHeight[i01];
        b = (m_fHeight[i00] - m_fHeight[i10]) * (u - v) + m_fHeight[i10];
        t = v / (1.0 - (u - v));
    } else {
        a = (m_fHeight[i11] - m_fHeight[i01]) * (v - u) + m_fHeight[i01];
        b = (m_fHeight[i11] - m_fHeight[i10]) * (v - u) + m_fHeight[i10];
        t = u / (1.0 - (v - u));
    }
    return (b - a) * t + a;
}

BOOL SMapUpland::FindTag(CString TagName, SMapUplandTag& Tag)
{
    for (int i = 0; i < m_Tags.GetSize(); i++) {
        if (m_Tags[i].m_sTag == TagName) {
            Tag = m_Tags[i];
            return TRUE;
        }
    }
    return FALSE;
}
