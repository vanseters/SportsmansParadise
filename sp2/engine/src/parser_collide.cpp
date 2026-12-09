// SD3D6Parser::VerifyMove and its geometry helpers: tests a move from one
// point to another against trees, the map's static models, actors (SSM
// meshes), the map limits and the terrain, and records the nearest hit in
// DescCollide. Ported from the original line by line.
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "SD3D6Parser.h"
#include "parser_util.h"
#undef min
#undef max

// Distance (squared) from the segment 0..d to point p, with the segment
// parameter of the closest point; FALSE when that falls outside the segment.
static BOOL LineIntersectAndDist(float px, float py, float pz, float dx, float dy, float dz, float& t, float& dist2)
{
    float len = dx * dx + dy * dy + dz * dz;
    if (len == 0) return FALSE;
    t = (px * dx + py * dy + pz * dz) / len;
    if (t < 0 || t > 1) return FALSE;
    float x = dx * t, y = dy * t, z = dz * t;
    dist2 = (px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z);
    return TRUE;
}

// First point where the segment X[0],Z[0] -> X[1],Z[1] (relative to the
// circle's centre) enters a circle; written back into X[0], Z[0].
static BOOL SMPLineXCircle(float r, float* X, float* Z)
{
    float dx = X[1] - X[0], dz = Z[1] - Z[0];
    float a = dx * dx + dz * dz;
    float b = (dx * X[0] + dz * Z[0]) + (dx * X[0] + dz * Z[0]);
    float c = (X[0] * X[0] + Z[0] * Z[0]) - r * r;
    float disc = b * b - a * 4 * c;
    if (disc < 0) return FALSE;
    disc = (float)sqrt(disc);
    float inv = 1 / (a + a);
    float t1 = (-b + disc) * inv, t2 = (-b - disc) * inv, t;
    if (t1 > 0 && t1 <= 1) {
        if (t2 > 0 && t2 <= 1) t = t1 < t2 ? t1 : t2;
        else t = t1;
    } else if (t2 > 0 && t2 <= 1) {
        t = t2;
    } else {
        return FALSE;
    }
    X[0] = dx * t + X[0];
    Z[0] = dz * t + Z[0];
    return TRUE;
}

// Crossing of the segment P0->P1 with the segment P3->P2 (in x/z); the
// crossing point replaces P0.
static BOOL SMPLineXLine(float* X, float* Z)
{
    float x0 = X[0] - X[3], x1 = X[1] - X[3], x2 = X[2] - X[3];
    float z0 = Z[0] - Z[3], z1 = Z[1] - Z[3], z2 = Z[2] - Z[3];
    float ang = (float)(atan2(z2, x2) * -1.0);
    float c = (float)cos(ang), s = (float)sin(ang);
    float rx0 = x0 * c - z0 * s, rz0 = x0 * s + z0 * c;
    float rx1 = x1 * c - z1 * s, rz1 = x1 * s + z1 * c;
    float rx2 = x2 * c - z2 * s;
    if (!(rz0 * rz1 <= 1e-07)) return FALSE;
    float dzz = rz1 - rz0;
    if (dzz == 0) return FALSE;
    float at = rx0 - (rz0 * (rx1 - rx0)) / dzz;
    if (at < 0 || at > rx2) return FALSE;
    c = (float)cos(ang * -1.0);
    s = (float)sin(ang * -1.0);
    X[0] = at * c + X[3];
    Z[0] = at * s + Z[3];
    return TRUE;
}

// Ray/triangle intersection (Moller-Trumbore) in doubles.
static BOOL Tri_Intersect(const double* o, const double* d, const double* v0, const double* v1, const double* v2, double* t, double* u,
                          double* v)
{
    double e1[3] = {v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]};
    double e2[3] = {v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]};
    double p[3] = {e2[2] * d[1] - e2[1] * d[2], e2[0] * d[2] - e2[2] * d[0], e2[1] * d[0] - e2[0] * d[1]};
    double det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
    if (det > -1e-09 && det < 1e-09) return FALSE;
    double inv = 1 / det;
    double tv[3] = {o[0] - v0[0], o[1] - v0[1], o[2] - v0[2]};
    *u = (tv[0] * p[0] + tv[1] * p[1] + tv[2] * p[2]) * inv;
    if (*u < 0 || *u > 1) return FALSE;
    double q[3] = {tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0]};
    *v = (q[0] * d[0] + q[1] * d[1] + q[2] * d[2]) * inv;
    if (*v < 0 || *u + *v > 1) return FALSE;
    *t = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * inv;
    return TRUE;
}

namespace {
// The quads a move passes through, each with its eight neighbours.
struct QuadWalk {
    BYTE* mark;
    unsigned short list[5000];
    short count = 0;

    void Add(DWORD q)
    {
        if (q <= 0x100 || q >= 0xfeff) return;
        static const int off[9] = {-0x101, -0x100, -0xff, -1, 0, 1, 0x101, 0x100, 0xff};
        for (int k = 0; k < 9; k++) {
            DWORD n = q + off[k];
            if (mark[n]) continue;
            mark[n] = 1;
            if (count < 5000) list[count++] = (unsigned short)n;
        }
    }
};

// Transforms a world point into an actor's model space (inverse yaw,
// pitch, roll, then the scale).
struct InvXform {
    double pc, ps, yc, ys, rc, rs, scale, px, py, pz;
    void Apply(double x, double y, double z, double& ox, double& oy, double& oz) const
    {
        x -= px;
        y -= py;
        z -= pz;
        double a = z * yc - x * ys;
        double b = z * ys + x * yc;
        double zz = a * pc - y * ps;
        double c = a * ps + y * pc;
        double xx = b * rc - c * rs;
        double yy = b * rs + c * rc;
        ox = xx / scale;
        oy = yy / scale;
        oz = zz / scale;
    }
};
}  // namespace

// Sets up an SSM handle's pose from its actor and returns the inverse
// transform into model space.
static InvXform PoseHandle(SSMHandle* h, ActorDesc* d)
{
    SSMObject* ssm = h->m_pSSM;
    if (h->IsAutomatic()) {
        SSMAnim* a = ssm->m_Anims[h->m_iCurAnim];
        h->m_pFrame = ssm->m_Frames[a->m_Frames[h->m_Anims[h->m_iCurAnim]->m_iCurFrame]];
    } else {
        h->m_pFrame = ssm->m_Frames[h->m_iManFrame];
    }
    h->m_fCenter[0] = h->m_fCenter[1] = h->m_fCenter[2] = 0;
    if (h->m_iPrimGroup != -1) h->m_fScale = (h->m_fNormal / h->m_pFrame->m_Vectors[h->m_iPrimGroup].m_fScale) * d->m_fScale;
    else h->m_fScale = d->m_fScale;
    h->m_fPos[0] = d->m_fPos[0];
    h->m_fPos[1] = d->m_fPos[1];
    h->m_fPos[2] = d->m_fPos[2];
    InvXform x;
    x.pc = cos(-d->m_fRotation[0]);
    x.ps = sin(-d->m_fRotation[0]);
    x.yc = cos(-d->m_fRotation[1]);
    x.ys = sin(-d->m_fRotation[1]);
    x.rc = cos(-d->m_fRotation[2]);
    x.rs = sin(-d->m_fRotation[2]);
    h->m_fPitchAng[0] = (float)cos(d->m_fRotation[0]);
    h->m_fPitchAng[1] = (float)sin(d->m_fRotation[0]);
    h->m_fYawAng[0] = (float)cos(d->m_fRotation[1]);
    h->m_fYawAng[1] = (float)sin(d->m_fRotation[1]);
    h->m_fRollAng[0] = (float)cos(d->m_fRotation[2]);
    h->m_fRollAng[1] = (float)sin(d->m_fRotation[2]);
    x.scale = h->m_fScale;
    x.px = h->m_fPos[0];
    x.py = h->m_fPos[1];
    x.pz = h->m_fPos[2];
    return x;
}

// Nearest hit (ray parameter in model units) of a ray against one group's
// triangles in the handle's current frame; DBL_MAX when none.
static double RayGroup(SSMHandle* h, short group, const double* o, const double* dir)
{
    SSMObject* ssm = h->m_pSSM;
    const SSMVertex* verts = h->m_pFrame->m_Verts;
    SSMGroup* g = ssm->m_Groups[group];
    double best = DBL_MAX;
    for (int i = 0; i < g->m_iNumTris; i++) {
        const SSMTriangle& tri = ssm->m_Tris[g->m_Tris[i]];
        double a[3] = {verts[tri.v[0]].x, verts[tri.v[0]].y, verts[tri.v[0]].z};
        double b[3] = {verts[tri.v[1]].x, verts[tri.v[1]].y, verts[tri.v[1]].z};
        double c[3] = {verts[tri.v[2]].x, verts[tri.v[2]].y, verts[tri.v[2]].z};
        double t, u, v;
        if (!Tri_Intersect(o, dir, a, b, c, &t, &u, &v)) continue;
        if (t <= 0 || t >= best) continue;
        best = t;
    }
    return best;
}

BOOL SD3D6Parser::VerifyMove(SVector& To, SVector& From, float ObjLow, float ObjHigh, DWORD ObjFlags)
{
    double tx = To.GetX(), ty = To.GetY(), tz = To.GetZ();
    double fx = From.GetX(), fy = From.GetY(), fz = From.GetZ();
    double dx = tx - fx, dy = ty - fy, dz = tz - fz;
    int P[4] = {ParserFtol(fx / 256), ParserFtol(fz / 256), ParserFtol(tx / 256), ParserFtol(tz / 256)};
    memset(mark, 0, sizeof(mark));
    QuadWalk walk;
    walk.mark = mark;

    // Walk the quads under the path from the lower-z end.
    int *s, *e;
    if (P[1] <= P[3]) {
        s = P;
        e = P + 2;
    } else {
        s = P + 2;
        e = P;
    }
    DWORD q = (DWORD)((s[1] << 8) + s[0]);
    walk.Add(q);
    short ddx = (short)(e[0] - s[0]);
    short step;
    if (ddx >= 0) {
        step = 1;
    } else {
        step = -1;
        ddx = (short)-ddx;
    }
    short ddz = (short)(e[1] - s[1]);
    if (ddz == 0) {
        while (ddx-- != 0) {
            q += step;
            walk.Add(q);
        }
    } else if (ddx == 0) {
        do {
            q += 0x100;
            walk.Add(q);
        } while (--ddz != 0);
    } else if (ddx == ddz) {
        do {
            q += step;
            q += 0x100;
            walk.Add(q);
        } while (--ddz != 0);
    } else {
        unsigned short err = 0, adj;
        if (ddz > ddx) {
            adj = (unsigned short)(((DWORD)(int)ddx << 16) / (DWORD)(int)ddz);
            while (--ddz != 0) {
                unsigned short prev = err;
                err = (unsigned short)(err + adj);
                if (err <= prev) q += step;
                q += 0x100;
                walk.Add(q);
            }
        } else {
            adj = (unsigned short)(((DWORD)(int)ddz << 16) / (DWORD)(int)ddx);
            while (--ddx != 0) {
                unsigned short prev = err;
                err = (unsigned short)(err + adj);
                if (err <= prev) q += 0x100;
                q += step;
                walk.Add(q);
            }
        }
        walk.Add((DWORD)((e[1] << 8) + e[0]));
    }

    BOOL hit = FALSE;
    double best = dx * dx + dy * dy + dz * dz;
    CollideDesc& C = DescCollide;
    // Height of the path at a hit point, from the larger horizontal axis.
    auto pathY = [&](double hx, double hz) -> double {
        if (fabs(dz) > fabs(dx)) return (hz - fz) * dy / dz + fy;
        return (hx - fx) * dy / dx + fy;
    };
    auto setActorHit = [&](DWORD flags, BYTE type, ActorDesc* d) {
        C.m_iFlags = flags;
        C.m_bType = type;
        C.m_Desc.m_iFlags = d->m_iFlags;
        for (int i = 0; i < 3; i++) {
            C.m_Desc.m_fPos[i] = d->m_fPos[i];
            C.m_Desc.m_fRotation[i] = d->m_fRotation[i];
        }
        C.m_Desc.m_fScale = d->m_fScale;
        C.m_Desc.m_hSSM = d->m_hSSM;
        C.m_Desc.m_sName = d->m_sName;
        C.m_fHeight = 0;
        C.m_fOffset[0] = C.m_fOffset[1] = 0;
    };

    for (int li = 0; li < walk.count; li++) {
        DWORD quad = walk.list[li];
        float qx = (float)((double)(quad % 256) * 256), qz = (float)((double)(quad >> 8) * 256);
        SD3D6Quad* Q = &m_Quads[quad];
        if (ObjFlags & COL_TREE) {
            for (int t = 0; t < Q->m_bNumTrees; t++) {
                STexture* tex = m_Textures[Q->m_iTreeType[t]]->m_pTexture;
                float px = (float)((double)Q->m_bTreeLoc[t][0] + qx), pz = (float)((double)Q->m_bTreeLoc[t][1] + qz);
                float py = Q->m_fTreeY[t];
                if (!(ObjFlags & COL_TREE_PIXEL)) {
                    if (!(ObjFlags & COL_TREE_KZONE)) continue;
                    float sc = Q->m_fTreeScale[t];
                    if (sc < 0) sc = -sc;
                    tex->GetWidth();
                    float height = (float)(((double)tex->GetHeight() * sc / 128) * (1 - tex->m_KillZoneTop));
                    float half = (tex->m_KillZoneRight - tex->m_KillZoneLeft) / 2;
                    float r = sc * half;
                    float X[2] = {(float)(fx - px), (float)(tx - px)};
                    float Z[2] = {(float)(fz - pz), (float)(tz - pz)};
                    if (!SMPLineXCircle(r, X, Z)) continue;
                    X[0] += px;
                    Z[0] += pz;
                    double d2 = (X[0] - fx) * (X[0] - fx) + (Z[0] - fz) * (Z[0] - fz);
                    if (d2 >= best) continue;
                    float hy = (float)pathY(X[0], Z[0]);
                    float lo = ObjLow + hy, hi = ObjHigh + hy;
                    if (py >= hi) continue;
                    if (py + height <= lo) continue;
                    C.m_Desc.m_iFlags = ADESC_VISIBLE | ADESC_COLLIDE;
                    C.m_Desc.m_fPos[0] = px;
                    C.m_Desc.m_fPos[1] = py;
                    C.m_Desc.m_fPos[2] = pz;
                    C.m_Desc.m_fRotation[0] = C.m_Desc.m_fRotation[1] = C.m_Desc.m_fRotation[2] = 0;
                    C.m_Desc.m_fScale = Q->m_fTreeScale[t];
                    C.m_Desc.m_iNumDecals = -1;
                    C.m_Desc.m_iTexture = Q->m_iTreeType[t];
                    C.m_iFlags = DCOL_TREE | DCOL_TREE_KZONE;
                    C.m_bType = 0;
                    C.m_fHeight = height;
                    C.m_fOffset[0] = C.m_fOffset[1] = 0;
                    C.m_fPosition[0] = X[0];
                    C.m_fPosition[1] = hy;
                    C.m_fPosition[2] = Z[0];
                    C.m_pActor = NULL;
                    C.m_iPushSign = 1;
                    C.m_iTreeType = Q->m_iTreeType[t];
                    C.m_iTreeNum = (BYTE)t;
                    C.m_iTreeQuad = quad;
                    hit = TRUE;
                    best = d2;
                    continue;
                }
                // Pixel test against the billboard as the camera sees it.
                float sc = Q->m_fTreeScale[t];
                float sx = (float)(sin(m_Camera.m_fYaw) * -1.0), cx = (float)cos(m_Camera.m_fYaw);
                if (sc < 0) {
                    sc = -sc;
                    sx *= -1.0f;
                    cx *= -1.0f;
                }
                int th = tex->GetHeight(), tw = tex->GetWidth();
                float height = (float)((double)th * sc / 128);
                float half = (float)((double)tw * sc / 256);
                float ox = half * cx, oz = half * sx;
                float X[4] = {(float)fx, (float)tx, px + ox, px - ox};
                float Z[4] = {(float)fz, (float)tz, pz + oz, pz - oz};
                if (!SMPLineXLine(X, Z)) continue;
                double d2 = (X[0] - fx) * (X[0] - fx) + (Z[0] - fz) * (Z[0] - fz);
                if (d2 >= best) continue;
                double hy = pathY(X[0], Z[0]);
                if (py >= hy) continue;
                if (py + height <= hy) continue;
                float u;
                if (abs(ParserFtol(X[2] - X[3])) > abs(ParserFtol(Z[2] - Z[3]))) u = (X[0] - X[3]) / (X[2] - X[3]);
                else u = (Z[0] - Z[3]) / (Z[2] - Z[3]);
                float v = height != 0 ? (float)((height - (hy - py)) / height) : 1.0f;
                if (v >= 1) v = 0.980000019f;
                if (u >= 1) u = 0.980000019f;
                if (v < 0) v = 0;
                if (u < 0) u = 0;
                if (tex->m_pCollide) {
                    int bx = ParserFtol((double)tex->m_iColX * u), by = ParserFtol((double)tex->m_iColY * v);
                    int bit = by * tex->m_iColX + bx;
                    if (!(tex->m_pCollide[bit >> 5] & (1u << (bit & 31)))) continue;
                }
                if (ObjFlags & COL_TREE_KZONE) {
                    if (u <= tex->m_KillZoneLeft || u >= tex->m_KillZoneRight) continue;
                    if (v >= tex->m_KillZoneBottom || v <= tex->m_KillZoneTop) continue;
                }
                C.m_Desc.m_iFlags = ADESC_VISIBLE | ADESC_COLLIDE;
                C.m_Desc.m_fPos[0] = px;
                C.m_Desc.m_fPos[1] = py;
                C.m_Desc.m_fPos[2] = pz;
                C.m_Desc.m_fRotation[0] = C.m_Desc.m_fRotation[1] = C.m_Desc.m_fRotation[2] = 0;
                C.m_Desc.m_fScale = Q->m_fTreeScale[t];
                C.m_Desc.m_iNumDecals = -1;
                C.m_Desc.m_iTexture = Q->m_iTreeType[t];
                C.m_iFlags = (ObjFlags & COL_TREE_KZONE) ? (DCOL_TREE | DCOL_TREE_PIXEL | DCOL_TREE_KZONE) : (DCOL_TREE | DCOL_TREE_PIXEL);
                C.m_bType = 0;
                C.m_fHeight = height;
                C.m_fOffset[0] = C.m_fOffset[1] = 0;
                C.m_fPosition[0] = X[0];
                C.m_fPosition[1] = (float)hy;
                C.m_fPosition[2] = Z[0];
                C.m_pActor = NULL;
                C.m_iPushSign = 0;
                C.m_iTreeType = Q->m_iTreeType[t];
                C.m_iTreeNum = (BYTE)t;
                C.m_iTreeQuad = quad;
                hit = TRUE;
                best = d2;
            }
        }

        for (LLObject* o = m_pObjects[quad]; o; o = o->m_pNext) {
            ActorDesc* d = NULL;
            if (!(o->m_bType & 1)) {
                d = (ActorDesc*)o->m_pData;
                d->m_iFlags |= ADESC_STATIC;
            } else if (DescCall) {
                d = DescCall(o->m_pData, o->m_bType);
            }
            if (!d) continue;
            if (!(d->m_iFlags & ADESC_VISIBLE) || !(d->m_iFlags & ADESC_COLLIDE) || (d->m_iFlags & ADESC_IGNORE)) continue;
            if (!(d->m_iFlags & ADESC_SSMHANDLE)) continue;
            SSMHandle* h = d->m_hSSM;
            if (!h || !h->m_pSSM) continue;
            SSMObject* ssm = h->m_pSSM;
            bool isStatic = (d->m_iFlags & ADESC_STATIC) != 0;
            if (isStatic) {
                if (!(ObjFlags & COL_STATIC)) continue;
                if (h->m_bShared == 0) continue;
                bool any = false;
                if ((ObjFlags & COL_STATIC_FENCE) && ssm->m_iFGroup >= 0 && ssm->m_iNumFVerts >= 0) any = true;
                if ((ObjFlags & COL_STATIC_PIXEL) && ssm->m_iCGroup >= 0 && ssm->m_iNumCVerts >= 0) any = true;
                if (!any) continue;
            } else {
                if (!(ObjFlags & COL_ACTOR)) continue;
                if (h->m_bShared == 1) continue;
                bool any = false;
                if ((ObjFlags & COL_ACTOR_PERCENT) && ssm->m_iCGroup >= 0 && ssm->m_iNumCVerts >= 0) any = true;
                if ((ObjFlags & COL_ACTOR_PIXEL) && ssm->m_iCGroup >= 0 && ssm->m_iNumCVerts >= 0) any = true;
                if ((ObjFlags & COL_ACTOR_KZONE) && ssm->m_iKGroup >= 0 && ssm->m_iNumKVerts >= 0) any = true;
                if (!any) continue;
            }
            if (h->IsAutomatic() && (h->m_iCurAnim < 0 || h->m_iCurAnim >= ssm->m_Anims.GetSize())) continue;
            InvXform inv = PoseHandle(h, d);
            double ms[3], me[3];
            inv.Apply(fx, fy, fz, ms[0], ms[1], ms[2]);
            inv.Apply(tx, ty, tz, me[0], me[1], me[2]);
            double md[3] = {me[0] - ms[0], me[1] - ms[1], me[2] - ms[2]};
            double mlen = sqrt(md[0] * md[0] + md[1] * md[1] + md[2] * md[2]);
            double dir[3] = {md[0] / mlen, md[1] / mlen, md[2] / mlen};
            double plen = sqrt(dx * dx + dy * dy + dz * dz);
            auto rayHit = [&](short group, DWORD flags) {
                double limit = sqrt(best) / h->m_fScale;
                limit *= limit;
                double t = RayGroup(h, group, ms, dir);
                if (t == DBL_MAX) return;
                if (t * t >= limit) return;
                hit = TRUE;
                setActorHit(flags, o->m_bType, d);
                double w = h->m_fScale * t;
                best = w * w;
                double k = w / plen;
                C.m_fPosition[0] = (float)(dx * k + fx);
                C.m_fPosition[1] = (float)(dy * k + fy);
                C.m_fPosition[2] = (float)(dz * k + fz);
                C.m_pActor = o->m_pData;
                C.m_iPushSign = 0;
            };
            if (isStatic) {
                if ((ObjFlags & COL_STATIC_FENCE) && ssm->m_iFGroup >= 0) rayHit(ssm->m_iFGroup, DCOL_STATIC | DCOL_STATIC_FENCE);
                if ((ObjFlags & COL_STATIC_PIXEL) && ssm->m_iCGroup >= 0) rayHit(ssm->m_iCGroup, DCOL_STATIC | DCOL_STATIC_PIXEL);
                continue;
            }
            if ((ObjFlags & COL_ACTOR_PERCENT) && ssm->m_iNumCVerts > 0) {
                double ax = fx - d->m_fPos[0], ay = fy - d->m_fPos[1], az = fz - d->m_fPos[2];
                double d2 = ax * ax + ay * ay + az * az;
                if (d2 < best) {
                    const SSMVertex* verts = h->m_pFrame->m_Verts;
                    float lo = (float)(ObjLow / h->m_fScale), span = (float)(ObjHigh / h->m_fScale) - lo;
                    int inside = 0;
                    for (int k = 0; k < ssm->m_iNumCVerts; k++) {
                        const SSMVertex& p = verts[ssm->m_pCVerts[k]];
                        float t, dist2;
                        if (!LineIntersectAndDist((float)(p.x - ms[0]), (float)(p.y - ms[1]), (float)(p.z - ms[2]), (float)md[0],
                                                  (float)md[1], (float)md[2], t, dist2))
                            continue;
                        float r = span * t + lo;
                        if (dist2 > r * r) continue;
                        inside++;
                    }
                    if (inside > 0) {
                        setActorHit(DCOL_ACTOR | DCOL_ACTOR_PERCENT, o->m_bType, d);
                        C.m_fPosition[0] = d->m_fPos[0];
                        C.m_fPosition[1] = d->m_fPos[1];
                        C.m_fPosition[2] = d->m_fPos[2];
                        C.m_pActor = o->m_pData;
                        C.m_iPushSign = 0;
                        C.m_fObjPercent = (float)((double)inside / (double)ssm->m_iNumCVerts);
                        hit = TRUE;
                        best = d2;
                    }
                }
            }
            if ((ObjFlags & COL_ACTOR_PIXEL) && ssm->m_iCGroup >= 0) rayHit(ssm->m_iCGroup, DCOL_ACTOR | DCOL_ACTOR_PIXEL);
            if ((ObjFlags & COL_ACTOR_KZONE) && ssm->m_iKGroup >= 0) rayHit(ssm->m_iKGroup, DCOL_ACTOR | DCOL_ACTOR_KZONE);
        }
    }

    // The map limits: four walls 2560 units in from the edges.
    struct Wall { float x2, z2, x3, z3, nx, nz; };
    static const Wall walls[4] = {
        {2560, 2560, 62976, 2560, 0, 0.5f},
        {2560, 62976, 62976, 62976, 0, -0.5f},
        {2560, 2560, 2560, 62976, 0.5f, 0},
        {62976, 2560, 62976, 62976, -0.5f, 0},
    };
    for (const Wall& w : walls) {
        float X[4] = {(float)fx, (float)tx, w.x2, w.x3};
        float Z[4] = {(float)fz, (float)tz, w.z2, w.z3};
        if (!SMPLineXLine(X, Z)) continue;
        double d2 = (X[0] - fx) * (X[0] - fx) + (Z[0] - fz) * (Z[0] - fz);
        if (d2 >= best) continue;
        float hy = (float)pathY(X[0], Z[0]);
        C.m_iFlags = DCOL_LIMITS;
        C.m_bType = 0;
        C.m_fHeight = 0;
        C.m_fOffset[0] = C.m_fOffset[1] = 0;
        C.m_fPosition[0] = X[0] + w.nx;
        C.m_fPosition[1] = hy;
        C.m_fPosition[2] = Z[0] + w.nz;
        C.m_pActor = NULL;
        C.m_iPushSign = 0;
        hit = TRUE;
        best = d2;
    }

    // The terrain, along the path up to the nearest hit so far.
    if (ObjFlags & COL_TERRAIN) {
        double ex = tx, ey = ty, ez = tz;
        if (hit) {
            ex = C.m_fPosition[0];
            ey = C.m_fPosition[1];
            ez = C.m_fPosition[2];
        }
        double o[3] = {fx, fy, fz};
        double dir[3] = {ex - fx, ey - fy, ez - fz};
        double len = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        dir[0] /= len;
        dir[1] /= len;
        dir[2] /= len;
        double plen = sqrt(dx * dx + dy * dy + dz * dz);
        for (int li = 0; li < walk.count; li++) {
            DWORD qd = walk.list[li];
            float x0 = (float)((double)(qd % 256) * 256), z0 = (float)((double)(qd >> 8) * 256);
            int i00 = qd, i01 = qd + 1, i10 = qd + 0x100, i11 = qd + 0x101;
            double tris[2][3][3] = {
                {{x0 + 256.0, m_fHeight[i01], z0}, {x0, m_fHeight[i00], z0}, {x0, m_fHeight[i10], z0 + 256.0}},
                {{x0 + 256.0, m_fHeight[i01], z0}, {x0 + 256.0, m_fHeight[i11], z0 + 256.0}, {x0, m_fHeight[i10], z0 + 256.0}},
            };
            for (int k = 0; k < 2; k++) {
                double t, u, v;
                if (!Tri_Intersect(o, dir, tris[k][0], tris[k][1], tris[k][2], &t, &u, &v)) continue;
                if (t <= 0) continue;
                if (t * t >= best) continue;
                best = t * t;
                double f = t / plen;
                C.m_iFlags = DCOL_TERRAIN;
                C.m_bType = 0;
                C.m_fHeight = 0;
                C.m_fOffset[0] = C.m_fOffset[1] = 0;
                C.m_fPosition[0] = (float)(dx * f + fx);
                C.m_fPosition[1] = (float)(dy * f + fy);
                C.m_fPosition[2] = (float)(dz * f + fz);
                C.m_pActor = NULL;
                C.m_iPushSign = 0;
                hit = TRUE;
            }
        }
    }

    for (int li = 0; li < walk.count; li++) mark[walk.list[li]] = 0;
    if (hit != TRUE) return TRUE;
    if (C.m_iPushSign != 0) {
        double cross = dx * (C.m_Desc.m_fPos[2] - fz) - (C.m_Desc.m_fPos[0] - fx) * dz;
        C.m_iPushSign = cross < 0 ? 1 : -1;
    }
    if (C.m_fPosition[0] < 2560.5) C.m_fPosition[0] = 2560.5f;
    if (C.m_fPosition[2] < 2560.5) C.m_fPosition[2] = 2560.5f;
    if (C.m_fPosition[0] > 62975.5) C.m_fPosition[0] = 62975.5f;
    if (C.m_fPosition[2] > 62975.5) C.m_fPosition[2] = 62975.5f;
    return FALSE;
}
