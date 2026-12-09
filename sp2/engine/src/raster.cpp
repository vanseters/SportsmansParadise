// SD3D6Raster: owns the (software) Direct3D device that draws into the back
// buffer, the viewport and the camera transforms. Follows the original
// SD3D6Raster: the view is translate * scale * yaw * pitch * roll (row
// vectors) and the projection uses the horizontal field of view, with the
// viewport's clip rectangle supplying the aspect ratio.
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>

#include "SD3D6Raster.h"
#include "softd3d.h"
#undef min
#undef max

static D3DMATRIX IdentityMatrix()
{
    D3DMATRIX m;
    memset(&m, 0, sizeof(m));
    m._11 = m._22 = m._33 = m._44 = 1.0f;
    return m;
}

static D3DMATRIX RotateXMatrix(float a)
{
    D3DMATRIX m = IdentityMatrix();
    float c = (float)cos(a), s = (float)sin(a);
    m(1, 1) = c;
    m(2, 2) = c;
    m(1, 2) = -s;
    m(2, 1) = s;
    return m;
}

static D3DMATRIX RotateYMatrix(float a)
{
    D3DMATRIX m = IdentityMatrix();
    float c = (float)cos(a), s = (float)sin(a);
    m(0, 0) = c;
    m(2, 2) = c;
    m(0, 2) = s;
    m(2, 0) = -s;
    return m;
}

static D3DMATRIX RotateZMatrix(float a)
{
    D3DMATRIX m = IdentityMatrix();
    float c = (float)cos(a), s = (float)sin(a);
    m(0, 0) = c;
    m(1, 1) = c;
    m(0, 1) = -s;
    m(1, 0) = s;
    return m;
}

static D3DMATRIX TranslateMatrix(float x, float y, float z)
{
    D3DMATRIX m = IdentityMatrix();
    m(3, 0) = x;
    m(3, 1) = y;
    m(3, 2) = z;
    return m;
}

static D3DMATRIX ScaleMatrix(float x, float y, float z)
{
    D3DMATRIX m = IdentityMatrix();
    m(0, 0) = x;
    m(1, 1) = y;
    m(2, 2) = z;
    return m;
}

// The original helper returns b * a.
static D3DMATRIX MatrixMult(const D3DMATRIX& a, const D3DMATRIX& b)
{
    D3DMATRIX r;
    memset(&r, 0, sizeof(r));
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++) r(i, j) += b(i, k) * a(k, j);
    return r;
}

SD3D6Raster::SD3D6Raster()
{
    m_pd3d = NULL;
    m_pd3dDev = NULL;
    m_pd3dView = NULL;
    m_pd3dMat = NULL;
    m_pddsZBuf = NULL;
    m_pddsBackground = NULL;
    m_pdd = NULL;
    m_pSDXDraw = NULL;
    m_pddsPrimary = NULL;
    m_pddsBack = NULL;
    m_pddsAux = NULL;
    memset(&m_DeviceGUID, 0, sizeof(m_DeviceGUID));
    m_pDevice = NULL;
    memset(&m_TextureFormat, 0, sizeof(m_TextureFormat));
    memset(&m_ZBufferFormat, 0, sizeof(m_ZBufferFormat));
    m_dwDepthType = D3DZB_TRUE;
    m_pVBuf = NULL;
    m_iVBDepth = 0;
    memset(&m_InitData, 0, sizeof(m_InitData));
    memset(&m_CameraPos, 0, sizeof(m_CameraPos));
    memset(&m_CameraDir, 0, sizeof(m_CameraDir));
    memset(&m_CameraLens, 0, sizeof(m_CameraLens));
    m_CameraScale.m_fSX = m_CameraScale.m_fSY = m_CameraScale.m_fSZ = 1.0f;
}

SD3D6Raster::~SD3D6Raster() { Cleanup(); }

BOOL SD3D6Raster::CreateZBuffer(int) { return TRUE; }
BOOL SD3D6Raster::DeleteZBuffer() { return TRUE; }

BOOL SD3D6Raster::ClearZBuffer()
{
    CRect r;
    if (!m_pd3dDev || !GetViewport(r)) return FALSE;
    D3DRECT d = {r.left, r.top, r.right, r.bottom};
    return m_pd3dDev->Clear(1, &d, D3DCLEAR_ZBUFFER, 0, 1.0f) == D3D_OK;
}

BOOL SD3D6Raster::ClearDrawBuffer(DWORD FillColor)
{
    CRect r;
    if (!m_pd3dDev || !GetViewport(r)) return FALSE;
    D3DRECT d = {r.left, r.top, r.right, r.bottom};
    return m_pd3dDev->Clear(1, &d, D3DCLEAR_TARGET, FillColor, 1.0f) == D3D_OK;
}

void SD3D6Raster::SetVertexBuffer(void* VBuf, int NumVerts)
{
    m_pVBuf = (D3DLVERTEX*)VBuf;
    m_iVBDepth = NumVerts;
}

BOOL SD3D6Raster::DrawTrianglesVB(void*, int) { return TRUE; }
// Lit-vertex lists were only used by debugging code; nothing draws them.
BOOL SD3D6Raster::DrawTrianglesList(void*, int) { return TRUE; }
BOOL SD3D6Raster::DrawLinesVB(void*, int) { return TRUE; }
BOOL SD3D6Raster::DrawLinesList(void*, int) { return TRUE; }

void SD3D6Raster::SetCameraPos(float X, float Y, float Z)
{
    m_CameraPos.m_fX = X;
    m_CameraPos.m_fY = Y;
    m_CameraPos.m_fZ = Z;
}

void SD3D6Raster::SetCameraDir(float Pitch, float Yaw, float Roll)
{
    m_CameraDir.m_fPitch = Pitch;
    m_CameraDir.m_fYaw = Yaw;
    m_CameraDir.m_fRoll = Roll;
}

void SD3D6Raster::SetCameraLens(float FOV, float Near, float Far)
{
    m_CameraLens.m_fFOV = FOV;
    m_CameraLens.m_fNear = Near;
    m_CameraLens.m_fFar = Far;
}

void SD3D6Raster::SetCameraScale(float SX, float SY, float SZ)
{
    m_CameraScale.m_fSX = SX;
    m_CameraScale.m_fSY = SY;
    m_CameraScale.m_fSZ = SZ;
}

void SD3D6Raster::CalcCamera()
{
    if (!m_pd3dDev) return;
    D3DMATRIX world = IdentityMatrix();
    m_pd3dDev->SetTransform(D3DTRANSFORMSTATE_WORLD, &world);
    D3DMATRIX m = MatrixMult(RotateZMatrix(m_CameraDir.m_fRoll), RotateXMatrix(-m_CameraDir.m_fPitch));
    m = MatrixMult(m, RotateYMatrix(m_CameraDir.m_fYaw));
    m = MatrixMult(m, ScaleMatrix(m_CameraScale.m_fSX, m_CameraScale.m_fSY, m_CameraScale.m_fSZ));
    m = MatrixMult(m, TranslateMatrix(-m_CameraPos.m_fX, -m_CameraPos.m_fY, -m_CameraPos.m_fZ));
    m_pd3dDev->SetTransform(D3DTRANSFORMSTATE_VIEW, &m);
    D3DMATRIX p;
    memset(&p, 0, sizeof(p));
    double t = tan(m_CameraLens.m_fFOV * 3.14159265 / 360.0);
    float q = m_CameraLens.m_fFar / (m_CameraLens.m_fFar - m_CameraLens.m_fNear);
    p(0, 0) = (float)(1.0 / t);
    p(1, 1) = (float)(1.0 / t);
    p(2, 2) = q;
    p(3, 2) = -q * m_CameraLens.m_fNear;
    p(2, 3) = 1.0f;
    m_pd3dDev->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &p);
}

void* SD3D6Raster::GetDevice(int) { return m_pd3dDev; }

// The viewport covers the rectangle; x spans -1..1 and y follows the
// rectangle's aspect ratio.
BOOL SD3D6Raster::SetViewport(CRect VPRect)
{
    if (!m_pd3dDev || VPRect.IsRectEmpty()) return FALSE;
    double aspect = (double)VPRect.Height() / (double)VPRect.Width();
    D3DVIEWPORT2 vp;
    memset(&vp, 0, sizeof(vp));
    vp.dwSize = sizeof(vp);
    vp.dwX = VPRect.left;
    vp.dwY = VPRect.top;
    vp.dwWidth = VPRect.Width();
    vp.dwHeight = VPRect.Height();
    vp.dvClipX = -1.0f;
    vp.dvClipY = (float)aspect;
    vp.dvClipWidth = 2.0f;
    vp.dvClipHeight = (float)(aspect + aspect);
    vp.dvMinZ = 0;
    vp.dvMaxZ = 1;
    m_pd3dDev->SetViewport(&vp);
    CalcCamera();
    return TRUE;
}

BOOL SD3D6Raster::SetViewport(CRect VPRect, CRect ClipRect)
{
    if (VPRect.IsRectEmpty() || ClipRect.IsRectEmpty()) return FALSE;
    CRect both;
    both.IntersectRect(&ClipRect, &VPRect);
    if (both != ClipRect) return FALSE;
    if (ClipRect == VPRect) return SetViewport(VPRect);
    if (!m_pd3dDev) return FALSE;
    D3DVIEWPORT2 vp;
    memset(&vp, 0, sizeof(vp));
    vp.dwSize = sizeof(vp);
    vp.dwX = VPRect.left;
    vp.dwY = VPRect.top;
    vp.dwWidth = VPRect.Width();
    vp.dwHeight = VPRect.Height();
    vp.dvClipX = (float)((double)(ClipRect.left - VPRect.left) * 2.0 / VPRect.Width() - 1.0);
    vp.dvClipY = (float)((double)(ClipRect.top - VPRect.top) * 2.0 / VPRect.Height() - 1.0);
    vp.dvClipWidth = (float)((double)ClipRect.Width() * 2.0 / VPRect.Width());
    vp.dvClipHeight = (float)((double)ClipRect.Height() * 2.0 / VPRect.Height());
    vp.dvMinZ = 0;
    vp.dvMaxZ = 1;
    m_pd3dDev->SetViewport(&vp);
    CalcCamera();
    return TRUE;
}

BOOL SD3D6Raster::Init(void* InitData)
{
    SRasterInitData* d = (SRasterInitData*)InitData;
    if (d) memcpy(&m_InitData, d, sizeof(m_InitData));
    m_pSDXDraw = NULL;
    m_pdd = NULL;
    m_pddsPrimary = NULL;
    m_pddsBack = NULL;
    m_pddsBackground = NULL;
    m_pd3d = NULL;
    m_pd3dDev = NULL;
    if (!d || !d->pdd || !d->pddsPrimary || !d->pddsBack) return FALSE;
    m_pSDXDraw = (SDXDraw*)d->pdd;
    m_pdd = m_pSDXDraw->Obj();
    m_pddsPrimary = (LPDDSURF)d->pddsPrimary;
    m_pddsBack = (LPDDSURF)d->pddsBack;
    m_pDevice = &m_DeviceGUID;
    if (!CreateZBuffer(d->ZDepth)) {
        Cleanup();
        return FALSE;
    }
    m_pd3dDev = new DIRECT3DDEVICE3(m_pddsBack);
    if (!CreateViewport()) {
        Cleanup();
        return FALSE;
    }
    // No W-buffer here, so depth is always a Z-buffer.
    m_dwDepthType = D3DZB_TRUE;
    memset(&m_TextureFormat, 0, sizeof(m_TextureFormat));
    m_TextureFormat.dwSize = sizeof(DDPIXELFORMAT);
    m_TextureFormat.dwFlags = DDPF_RGB;
    m_TextureFormat.dwRGBBitCount = 16;
    m_TextureFormat.dwRBitMask = 0xf800;
    m_TextureFormat.dwGBitMask = 0x7e0;
    m_TextureFormat.dwBBitMask = 0x1f;
    return TRUE;
}

BOOL SD3D6Raster::Cleanup()
{
    DeleteViewport();
    delete m_pd3dDev;
    m_pd3dDev = NULL;
    DeleteZBuffer();
    return TRUE;
}

BOOL SD3D6Raster::CreateViewport()
{
    if (!m_pd3dDev || !m_pddsBack) return FALSE;
    int w = m_pddsBack->width, h = m_pddsBack->height;
    if (w <= 0 || h <= 0) return FALSE;
    return SetViewport(CRect(0, 0, w, h));
}

BOOL SD3D6Raster::GetViewport(CRect& Rect)
{
    D3DVIEWPORT2 vp;
    if (!GetViewport(&vp)) return FALSE;
    Rect.SetRect(vp.dwX, vp.dwY, vp.dwX + vp.dwWidth, vp.dwY + vp.dwHeight);
    return TRUE;
}

BOOL SD3D6Raster::GetViewport(LPD3DVIEWPORT2 pDesc)
{
    if (!m_pd3dDev || !pDesc) return FALSE;
    *pDesc = m_pd3dDev->Viewport();
    return TRUE;
}

BOOL SD3D6Raster::DeleteViewport() { return TRUE; }
