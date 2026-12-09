// SSM ("Sunstorm model") animated meshes and the per-instance SSMHandle
// that plays their animations. Ported from the original SSMObject.cpp
// behaviour: frame-by-frame vertex animation, groups with skin pools,
// "vectored" marker groups that define an orientation per frame, and the
// Collide-High / Collide-Fence / Collide-Killzone vertex sets.
#include <math.h>
#include <float.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "SSMObject.h"
#undef min
#undef max

IMPLEMENT_SERIAL(SSMObject, CObject, 1)

// --------------------------------------------------------------------- SSMHandle
SSMHandle::SSMHandle()
{
    m_pSSM = NULL;
    m_iCurAnim = -1;
    m_iManFrame = 0;
    m_iPrimGroup = -1;
    m_dwFlags = 0;
    m_dwExFlags = 0;
    m_bShared = FALSE;
    m_bAutoAlign = FALSE;
    m_iNumMarked = 0;
    m_iLastFrame = 0;
    m_pFrame = NULL;
    m_pFrame2 = NULL;
    memset(&m_PrimVector, 0, sizeof(m_PrimVector));
    m_Verts = NULL;
    m_iVertOffset = 0;
    memset(m_fPitchAngN, 0, sizeof(m_fPitchAngN));
    memset(m_fYawAngN, 0, sizeof(m_fYawAngN));
    memset(m_fRollAngN, 0, sizeof(m_fRollAngN));
    memset(m_fPitchAng, 0, sizeof(m_fPitchAng));
    memset(m_fYawAng, 0, sizeof(m_fYawAng));
    memset(m_fRollAng, 0, sizeof(m_fRollAng));
    memset(m_fCenter, 0, sizeof(m_fCenter));
    memset(m_fPos, 0, sizeof(m_fPos));
    m_fScale = 1.0f;
    m_fNormal = 1.0f;
    m_fTween = 0;
}

// Owners delete their handles; as in the original, a handle takes itself off its object's list.
SSMHandle::~SSMHandle()
{
    if (m_pSSM) m_pSSM->DestroyHandle(this);
    CleanSSMHandle();
}

void SSMHandle::CleanSSMHandle()
{
    for (int i = 0; i < m_Groups.GetSize(); i++) delete m_Groups[i];
    for (int i = 0; i < m_Anims.GetSize(); i++) delete m_Anims[i];
    m_Groups.RemoveAll();
    m_Anims.RemoveAll();
    delete[] m_Verts;
    m_Verts = NULL;
}

short SSMHandle::FindGroup(CString Grp)
{
    if (!m_pSSM) return -1;
    for (int i = 0; i < m_pSSM->m_Groups.GetSize(); i++)
        if (m_pSSM->m_Groups[i]->m_sName == Grp) return (short)i;
    return -1;
}

void SSMHandle::ShowGroup(short Grp, BOOL Show)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return;
    if (Show) m_Groups[Grp]->m_dwFlags |= SSMG_VISIBLE;
    else m_Groups[Grp]->m_dwFlags &= ~SSMG_VISIBLE;
}

void SSMHandle::SetScaleNormal(float Normal) { m_fNormal = Normal; }
float SSMHandle::GetScaleNormal() { return m_fNormal; }

BOOL SSMHandle::IsGroupVisible(short Grp)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return FALSE;
    return (m_Groups[Grp]->m_dwFlags & SSMG_VISIBLE) != 0;
}

BOOL SSMHandle::IsGroupVectored(short Grp)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return FALSE;
    return (m_Groups[Grp]->m_dwFlags & SSMG_VECTORED) != 0;
}

void SSMHandle::GetGroupVector(short Grp, short Frm, SSMVector*& Vct)
{
    Vct = NULL;
    if (!m_pSSM || Grp < 0 || Grp >= m_pSSM->m_Groups.GetSize() || Frm < 0 || Frm >= m_pSSM->m_Frames.GetSize()) return;
    Vct = &m_pSSM->m_Frames[Frm]->m_Vectors[Grp];
}

short SSMHandle::FindGroupSkin(short Grp, CString Skn)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return -1;
    SSMGroup* g = m_pSSM->m_Groups[Grp];
    for (int i = 0; i < g->m_Pool.GetSize(); i++)
        if (g->m_Pool[i]->m_sName == Skn) return (short)i;
    return -1;
}

void SSMHandle::SetGroupSkin(short Grp, short Skn)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return;
    SSMGroup* g = m_pSSM->m_Groups[Grp];
    if (Skn < 0 || Skn >= g->m_Pool.GetSize()) return;
    m_Groups[Grp]->m_iSkin = Skn;
    m_Groups[Grp]->m_iSkinHandle = m_pSSM->m_Skins[g->m_Pool[Skn]->m_iIndex]->m_iHandle;
    m_Groups[Grp]->m_dwFlags &= ~SSMG_CUSTOMSKIN;
}

void SSMHandle::SetGroupSkinExternal(short Grp, short Skn)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return;
    m_Groups[Grp]->m_iSkinHandle = Skn;
    m_Groups[Grp]->m_dwFlags |= SSMG_CUSTOMSKIN;
}

BOOL SSMHandle::IsGroupSkinExternal(short Grp)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return FALSE;
    return (m_Groups[Grp]->m_dwFlags & SSMG_CUSTOMSKIN) != 0;
}

short SSMHandle::GetGroupSkin(short Grp)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return -1;
    if (IsGroupSkinExternal(Grp)) return (short)m_Groups[Grp]->m_iSkinHandle;
    return (short)m_Groups[Grp]->m_iSkin;
}

short SSMHandle::GetGroupSkinHandle(short Grp, short Skn)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return -1;
    SSMGroup* g = m_pSSM->m_Groups[Grp];
    if (Skn < 0 || Skn >= g->m_Pool.GetSize()) return -1;
    return m_pSSM->m_Skins[g->m_Pool[Skn]->m_iIndex]->m_iHandle;
}

// The first handle to pick a primary group re-orients every frame of the
// shared model so that group's vector becomes the model's frame of
// reference.
void SSMHandle::SetPrimaryGroup(short Grp)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_Groups.GetSize()) return;
    m_iPrimGroup = Grp;
    if (m_pSSM->m_iPrimGroup != -1) return;
    m_pSSM->m_iPrimGroup = Grp;
    for (int f = 0; f < m_pSSM->m_Frames.GetSize(); f++) {
        SSMFrame* fr = m_pSSM->m_Frames[f];
        SSMVertex* v = fr->m_Verts;
        SSMVector& vec = fr->m_Vectors[Grp];
        m_fCenter[0] = vec.m_fPos[0];
        m_fCenter[1] = vec.m_fPos[1];
        m_fCenter[2] = vec.m_fPos[2];
        m_fPitchAngN[0] = (float)cos(vec.m_fDir[0]);
        m_fPitchAngN[1] = (float)sin(vec.m_fDir[0]);
        m_fYawAngN[0] = (float)cos(vec.m_fDir[1]);
        m_fYawAngN[1] = (float)sin(vec.m_fDir[1]);
        m_fRollAngN[0] = (float)cos(vec.m_fDir[2]);
        m_fRollAngN[1] = (float)sin(vec.m_fDir[2]);
        for (int i = 0; i < m_pSSM->m_Head.m_nVerts; i++) {
            float x = v[i].x + m_fCenter[0];
            float y = v[i].y + m_fCenter[1];
            float z = v[i].z + m_fCenter[2];
            float a = m_fRollAngN[0] * x - m_fRollAngN[1] * y;
            float b = m_fRollAngN[1] * x + m_fRollAngN[0] * y;
            float c = m_fPitchAngN[0] * z - m_fPitchAngN[1] * b;
            float ny = m_fPitchAngN[1] * z + m_fPitchAngN[0] * b;
            v[i].y = ny;
            v[i].z = m_fYawAngN[0] * c - m_fYawAngN[1] * a;
            v[i].x = m_fYawAngN[1] * c + m_fYawAngN[0] * a;
        }
    }
}

short SSMHandle::GetPrimaryGroup() { return m_iPrimGroup; }
BOOL SSMHandle::IsAutomatic() { return m_pSSM ? (m_dwFlags & SSMH_AUTOMATIC) : 0; }

void SSMHandle::SetAutomatic(BOOL Auto)
{
    if (!m_pSSM) return;
    if (Auto == TRUE) m_dwFlags |= SSMH_AUTOMATIC;
    else m_dwFlags &= ~SSMH_AUTOMATIC;
}

void SSMHandle::SetManualFrame(short Frm)
{
    if (!m_pSSM || Frm < 0 || Frm >= m_pSSM->m_Frames.GetSize()) return;
    m_iManFrame = Frm;
}

short SSMHandle::GetManualFrame() { return m_iManFrame; }

short SSMHandle::FindAnim(CString Ani)
{
    if (!m_pSSM) return -1;
    for (int i = 0; i < m_pSSM->m_Anims.GetSize(); i++)
        if (m_pSSM->m_Anims[i]->m_sName == Ani) return (short)i;
    return -1;
}

void SSMHandle::PlayAnim(short Ani, float TScale, DWORD ActFlags, float TTime, short TFrame, short TLoop)
{
    if (!IsAutomatic() || Ani < 0 || Ani >= m_Anims.GetSize()) return;
    SSMAnimHandle* h = m_Anims[Ani];
    h->m_dwFlags |= SSMAH_PLAYING;
    h->m_fTimeScale = TScale;
    h->m_bActFlags = (BYTE)ActFlags;
    h->m_bRepFlags = 0;
    h->m_fTrgTime = TTime;
    h->m_iTrgFrame = TFrame;
    h->m_iTrgLoop = TLoop;
    h->m_iCurLoop = 0;
    h->m_iCurFrame = 0;
    h->m_fCurTime = 0;
    h->m_fCurFTime = 0;
    m_iCurAnim = Ani;
}

void SSMHandle::PlayAnimTime(short Ani, float StartTime)
{
    PlayAnim(Ani);
    if (m_iCurAnim == Ani && Ani >= 0) UpdateAnim(StartTime);
}

void SSMHandle::PlayAnimFrame(short Ani, short StartFrame)
{
    PlayAnim(Ani);
    if (m_iCurAnim != Ani || Ani < 0) return;
    SSMAnim* a = m_pSSM->m_Anims[Ani];
    if (StartFrame >= 0 && StartFrame < a->m_iNumFrames) {
        float t = 0;
        for (int i = 0; i < StartFrame; i++) t += a->m_Times[i];
        m_Anims[Ani]->m_iCurFrame = StartFrame;
        m_Anims[Ani]->m_fCurTime = t;
    }
}

void SSMHandle::SetAnimTimeScale(short Ani, float TScale)
{
    if (Ani == -1) Ani = m_iCurAnim;
    if (m_pSSM && Ani >= 0 && Ani < m_Anims.GetSize()) m_Anims[Ani]->m_fTimeScale = TScale;
}

float SSMHandle::GetAnimTimeScale(short Ani)
{
    if (Ani == -1) Ani = m_iCurAnim;
    if (m_pSSM && Ani >= 0 && Ani < m_Anims.GetSize()) return m_Anims[Ani]->m_fTimeScale;
    return 1.0f;
}

void SSMHandle::SetAnimTriggers(DWORD ActFlags, float TTime, short TFrame, short TLoop)
{
    if (!IsAutomatic() || m_iCurAnim < 0 || m_iCurAnim >= m_Anims.GetSize()) return;
    SSMAnimHandle* h = m_Anims[m_iCurAnim];
    h->m_bActFlags = (BYTE)ActFlags;
    h->m_bRepFlags = 0;
    h->m_fTrgTime = TTime;
    h->m_iTrgFrame = TFrame;
    h->m_iTrgLoop = TLoop;
}

BOOL SSMHandle::IsAnimTriggered()
{
    if (!IsAutomatic() || m_iCurAnim < 0 || m_iCurAnim >= m_Anims.GetSize()) return FALSE;
    if (IsAnimPlaying() == TRUE) return FALSE;
    return m_Anims[m_iCurAnim]->m_bRepFlags != 0;
}

// Advances the current animation. CycleTime is in seconds; an animation
// that was started without action flags plays once and holds its last frame.
void SSMHandle::UpdateAnim(float CycleTime)
{
    if (!IsAutomatic() || m_iCurAnim < 0 || m_iCurAnim >= m_Anims.GetSize()) return;
    if (!IsAnimPlaying()) return;
    SSMAnimHandle* h = m_Anims[m_iCurAnim];
    SSMAnim* a = m_pSSM->m_Anims[m_iCurAnim];
    double loops;
    double frac = modf((double)CycleTime / a->m_fTimeSpan, &loops);
    float dt = (float)(a->m_fTimeSpan * frac);
    h->m_iCurLoop = (short)(int)((double)h->m_iCurLoop + loops);
    h->m_fCurFTime += dt;
    h->m_fCurTime = (float)fmod((double)(h->m_fCurTime + dt), (double)a->m_fTimeSpan);
    if (h->m_iCurFrame < 0 || h->m_iCurFrame >= a->m_iNumFrames) return;
    while (h->m_fCurFTime >= a->m_Times[h->m_iCurFrame]) {
        h->m_fCurFTime -= a->m_Times[h->m_iCurFrame];
        h->m_iCurFrame++;
        if (h->m_iCurFrame >= a->m_iNumFrames) {
            h->m_iCurFrame = 0;
            h->m_iCurLoop++;
        }
    }
    if (h->m_bActFlags == 0 && h->m_iCurLoop > 0) {
        StopAnim();
        h->m_iCurFrame = a->m_iNumFrames - 1;
    }
}

BOOL SSMHandle::IsAnimPlaying()
{
    if (!IsAutomatic() || m_iCurAnim < 0 || m_iCurAnim >= m_Anims.GetSize()) return FALSE;
    return (m_Anims[m_iCurAnim]->m_dwFlags & SSMAH_PLAYING) != 0;
}

void SSMHandle::StopAnim()
{
    if (!IsAutomatic() || m_iCurAnim < 0 || m_iCurAnim >= m_Anims.GetSize()) return;
    m_Anims[m_iCurAnim]->m_dwFlags &= ~SSMAH_PLAYING;
}

short SSMHandle::GetAnimLoop(short Ani)
{
    if (!m_pSSM) return -1;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_Anims.GetSize()) return -1;
    return m_Anims[Ani]->m_iCurLoop;
}

short SSMHandle::GetAnimFrame(short Ani)
{
    if (!m_pSSM) return -1;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_Anims.GetSize()) return -1;
    return m_Anims[Ani]->m_iCurFrame;
}

short SSMHandle::GetAnimFrameGlobal(short Ani, short Frm)
{
    if (!m_pSSM) return -1;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_Anims.GetSize()) return -1;
    SSMAnim* a = m_pSSM->m_Anims[Ani];
    if (Frm < 0 || Frm >= a->m_iNumFrames) return -1;
    return a->m_Frames[Frm];
}

float SSMHandle::GetAnimTime(short Ani)
{
    if (!m_pSSM) return 0;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_Anims.GetSize()) return 0;
    return m_Anims[Ani]->m_fCurTime;
}

float SSMHandle::GetAnimTimespan(short Ani)
{
    if (!m_pSSM) return 0;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_pSSM->m_Anims.GetSize()) return 0;
    return m_pSSM->m_Anims[Ani]->m_fTimeSpan;
}

short SSMHandle::GetAnimFramespan(short Ani)
{
    if (!m_pSSM) return 0;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_pSSM->m_Anims.GetSize()) return 0;
    return m_pSSM->m_Anims[Ani]->m_iNumFrames;
}

float SSMHandle::GetAnimFrameDuration(short Ani, short Frm)
{
    if (!m_pSSM) return 0;
    if (Ani == -1) Ani = m_iCurAnim;
    if (Ani < 0 || Ani >= m_pSSM->m_Anims.GetSize()) return 0;
    SSMAnim* a = m_pSSM->m_Anims[Ani];
    if (Frm < 0 || Frm >= a->m_iNumFrames) return 0;
    return a->m_Times[Frm];
}

short SSMHandle::FindGroupTag(short Grp, CString Tag)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_pSSM->m_Groups.GetSize()) return -1;
    SSMGroup* g = m_pSSM->m_Groups[Grp];
    for (int i = 0; i < g->m_Tags.GetSize(); i++)
        if (g->m_Tags[i]->m_sTag == Tag) return (short)i;
    return -1;
}

// The original passes the tag by value, so nothing reaches the caller.
BOOL SSMHandle::GetGroupTag(short Grp, short Tag, SSMTag TagOut)
{
    if (!m_pSSM || Grp < 0 || Grp >= m_pSSM->m_Groups.GetSize()) return FALSE;
    SSMGroup* g = m_pSSM->m_Groups[Grp];
    if (Tag < 0 || Tag >= g->m_Tags.GetSize()) return FALSE;
    TagOut.m_sTag = g->m_Tags[Tag]->m_sTag;
    return TRUE;
}

short SSMHandle::FindTag(CString Tag)
{
    if (!m_pSSM) return -1;
    for (int i = 0; i < m_pSSM->m_Tags.GetSize(); i++)
        if (m_pSSM->m_Tags[i]->m_sTag == Tag) return (short)i;
    return -1;
}

BOOL SSMHandle::GetTag(short Tag, SSMTag TagOut)
{
    if (!m_pSSM || Tag < 0 || Tag >= m_pSSM->m_Tags.GetSize()) return FALSE;
    TagOut.m_sTag = m_pSSM->m_Tags[Tag]->m_sTag;
    return TRUE;
}

BOOL SSMHandle::IsHandleAttached() { return m_pSSM != NULL; }

BOOL SSMHandle::SelectNormal(CString Name, float Normal)
{
    if (!m_pSSM) return FALSE;
    int i;
    for (i = 0; i < m_pSSM->m_Groups.GetSize(); i++)
        if (m_pSSM->m_Groups[i]->m_sName == Name) break;
    if (i >= m_pSSM->m_Groups.GetSize()) return FALSE;
    m_iPrimGroup = (short)i;
    m_fNormal = Normal;
    return TRUE;
}

short SSMHandle::GetNumFrames() { return m_pSSM ? (short)m_pSSM->m_Frames.GetSize() : 0; }

// Per-frame bounding boxes (min, max pairs) of the visible groups, in the
// primary group's normalised frame of reference.
BOOL SSMHandle::BuildBounds(SSMVertex* BoxList)
{
    if (!m_pSSM) return FALSE;
    int nv = m_pSSM->m_Head.m_nVerts;
    std::vector<SSMVertex> tv(nv);
    for (int f = 0; f < m_pSSM->m_Frames.GetSize(); f++) {
        double mn[3] = {DBL_MAX, DBL_MAX, DBL_MAX};
        double mx[3] = {DBL_MIN, DBL_MIN, DBL_MIN};
        SSMFrame* fr = m_pSSM->m_Frames[f];
        SSMVector& vec = fr->m_Vectors[m_iPrimGroup < 0 ? 0 : m_iPrimGroup];
        float s = m_fNormal / vec.m_fScale;
        double cp = cos(vec.m_fDir[0]), sp = sin(vec.m_fDir[0]);
        double cy = cos(vec.m_fDir[1]), sy = sin(vec.m_fDir[1]);
        double cr = cos(vec.m_fDir[2]), sr = sin(vec.m_fDir[2]);
        for (int i = 0; i < nv; i++) {
            double x = (fr->m_Verts[i].x + vec.m_fPos[0]) * s;
            double y = (fr->m_Verts[i].y + vec.m_fPos[1]) * s;
            double z = (fr->m_Verts[i].z + vec.m_fPos[2]) * s;
            double a = x * cr - y * sr;
            double b = x * sr + y * cr;
            double c = z * cp - b * sp;
            tv[i].y = (float)(z * sp + b * cp);
            tv[i].z = (float)(c * cy - a * sy);
            tv[i].x = (float)(c * sy + a * cy);
        }
        for (int g = 0; g < m_pSSM->m_Groups.GetSize(); g++) {
            if (!(m_Groups[g]->m_dwFlags & SSMG_VISIBLE)) continue;
            SSMGroup* gr = m_pSSM->m_Groups[g];
            for (int t = 0; t < gr->m_iNumTris; t++) {
                SSMTriangle& tri = m_pSSM->m_Tris[gr->m_Tris[t]];
                for (int k = 0; k < 3; k++) {
                    const SSMVertex& p = tv[tri.v[k]];
                    for (int c = 0; c < 3; c++) {
                        if (p.v[c] < mn[c]) mn[c] = p.v[c];
                        else if (p.v[c] > mx[c]) mx[c] = p.v[c];
                    }
                }
            }
        }
        for (int c = 0; c < 3; c++) {
            BoxList[f * 2].v[c] = (float)mn[c];
            BoxList[f * 2 + 1].v[c] = (float)mx[c];
        }
    }
    return TRUE;
}

// --------------------------------------------------------------------- SSMObject
SSMObject::SSMObject()
{
    m_Tris = NULL;
    memset(&m_Head, 0, sizeof(m_Head));
    m_pCVerts = NULL;
    m_iNumCVerts = -1;
    m_iCGroup = -1;
    m_pFVerts = NULL;
    m_iNumFVerts = -1;
    m_iFGroup = -1;
    m_pKVerts = NULL;
    m_iNumKVerts = -1;
    m_iKGroup = -1;
    m_iPrimGroup = -1;
}

SSMObject::~SSMObject() { CleanSSM(); }

void SSMObject::CleanSSM()
{
    // Handles belong to their owners (who delete them); they are only emptied here.
    for (int i = 0; i < m_Handles.GetSize(); i++) {
        m_Handles[i]->CleanSSMHandle();
        m_Handles[i]->m_pSSM = NULL;
    }
    m_Handles.RemoveAll();
    for (int i = 0; i < m_Groups.GetSize(); i++) {
        SSMGroup* g = m_Groups[i];
        delete[] g->m_Tris;
        for (int j = 0; j < g->m_Pool.GetSize(); j++) delete g->m_Pool[j];
        for (int j = 0; j < g->m_Tags.GetSize(); j++) delete g->m_Tags[j];
        delete g;
    }
    m_Groups.RemoveAll();
    for (int i = 0; i < m_Frames.GetSize(); i++) {
        SSMFrame* f = m_Frames[i];
        delete[] f->m_Verts;
        delete[] f->m_Vectors;
        delete[] f->m_Groups;
        delete[] f->m_GrpMins;
        delete[] f->m_GrpMaxs;
        delete f;
    }
    m_Frames.RemoveAll();
    for (int i = 0; i < m_Anims.GetSize(); i++) {
        delete[] m_Anims[i]->m_Frames;
        delete[] m_Anims[i]->m_Times;
        delete m_Anims[i];
    }
    m_Anims.RemoveAll();
    for (int i = 0; i < m_Skins.GetSize(); i++) delete m_Skins[i];
    m_Skins.RemoveAll();
    for (int i = 0; i < m_Tags.GetSize(); i++) delete m_Tags[i];
    m_Tags.RemoveAll();
    delete[] m_Tris;
    m_Tris = NULL;
    delete[] m_pCVerts;
    delete[] m_pFVerts;
    delete[] m_pKVerts;
    m_pCVerts = m_pFVerts = m_pKVerts = NULL;
    m_iNumCVerts = m_iNumFVerts = m_iNumKVerts = -1;
    m_iCGroup = m_iFGroup = m_iKGroup = -1;
    m_iPrimGroup = -1;
    memset(&m_Head, 0, sizeof(m_Head));
}

static CString ReadSSMString(CArchive& ar)
{
    short n;
    ar >> n;
    std::vector<char> b((size_t)(n > 0 ? n : 0) + 1, 0);
    if (n > 0) ar.Read(b.data(), n);
    return CString(b.data());
}

static void WriteSSMString(CArchive& ar, const CString& s)
{
    short n = (short)s.GetLength();
    ar << n;
    ar.Write((LPCTSTR)s, n);
}

void SSMObject::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) {
        ar.Write("SSMO", 4);
        ar << m_Head.m_iVersion << m_Head.m_iRevision << m_Head.m_nVerts << m_Head.m_nTris << m_Head.m_nSkins
           << m_Head.m_nFrames << m_Head.m_nAnims << m_Head.m_nGroups << m_Head.m_nTags;
        ar.Write(m_Tris, m_Head.m_nTris * 0x24);
        for (int i = 0; i < m_Skins.GetSize(); i++) { ar << m_Skins[i]->m_dwFlags; WriteSSMString(ar, m_Skins[i]->m_sResource); }
        for (int i = 0; i < m_Frames.GetSize(); i++) {
            ar << m_Frames[i]->m_dwFlags << m_Frames[i]->m_dwExFlags;
            WriteSSMString(ar, m_Frames[i]->m_sName);
            ar.Write(m_Frames[i]->m_Groups, m_Head.m_nGroups);
            ar.Write(m_Frames[i]->m_Verts, m_Head.m_nVerts * 12);
        }
        return;
    }
    CleanSSM();
    char tag[5] = {0};
    ar.Read(tag, 4);
    if (strcmp(tag, "SSMO") != 0) return;
    ar >> m_Head.m_iVersion >> m_Head.m_iRevision;
    ar >> m_Head.m_nVerts >> m_Head.m_nTris >> m_Head.m_nSkins;
    ar >> m_Head.m_nFrames >> m_Head.m_nAnims >> m_Head.m_nGroups;
    ar >> m_Head.m_nTags;
    m_Tris = new SSMTriangle[m_Head.m_nTris > 0 ? m_Head.m_nTris : 1];
    // On disk a triangle is 36 bytes: 3 shorts, pad, 6 floats of UV, group.
    for (int i = 0; i < m_Head.m_nTris; i++) {
        uint8_t raw[0x24];
        ar.Read(raw, 0x24);
        memcpy(m_Tris[i].v, raw, 6);
        memcpy(m_Tris[i].m, raw + 8, 24);
        memcpy(&m_Tris[i].g, raw + 32, 2);
    }
    for (int i = 0; i < m_Head.m_nSkins; i++) {
        SSMResource* r = new SSMResource;
        ar >> r->m_dwFlags;
        r->m_sResource = ReadSSMString(ar);
        r->m_iHandle = -1;
        m_Skins.Add(r);
    }
    for (int i = 0; i < m_Head.m_nFrames; i++) {
        SSMFrame* f = new SSMFrame;
        ar >> f->m_dwFlags >> f->m_dwExFlags;
        f->m_sName = ReadSSMString(ar);
        f->m_Groups = new BYTE[m_Head.m_nGroups > 0 ? m_Head.m_nGroups : 1];
        ar.Read(f->m_Groups, m_Head.m_nGroups);
        f->m_Verts = new SSMVertex[m_Head.m_nVerts > 0 ? m_Head.m_nVerts : 1];
        ar.Read(f->m_Verts, m_Head.m_nVerts * 12);
        f->m_Vectors = NULL;
        f->m_GrpMins = NULL;
        f->m_GrpMaxs = NULL;
        m_Frames.Add(f);
    }
    for (int i = 0; i < m_Head.m_nAnims; i++) {
        SSMAnim* a = new SSMAnim;
        ar >> a->m_dwFlags >> a->m_dwExFlags;
        ar >> a->m_iNumFrames;
        a->m_sName = ReadSSMString(ar);
        a->m_Frames = new short[a->m_iNumFrames > 0 ? a->m_iNumFrames : 1];
        ar.Read(a->m_Frames, a->m_iNumFrames * 2);
        a->m_Times = new float[a->m_iNumFrames > 0 ? a->m_iNumFrames : 1];
        ar.Read(a->m_Times, a->m_iNumFrames * 4);
        a->m_fTimeSpan = 0;
        for (int k = 0; k < a->m_iNumFrames; k++) a->m_fTimeSpan += a->m_Times[k];
        m_Anims.Add(a);
    }
    for (int i = 0; i < m_Head.m_nGroups; i++) {
        SSMGroup* g = new SSMGroup;
        ar >> g->m_dwFlags >> g->m_dwExFlags;
        g->m_sName = ReadSSMString(ar);
        short n;
        ar >> n;
        for (int j = 0; j < n; j++) {
            SSMSkin* s = new SSMSkin;
            ar >> s->m_iIndex;
            s->m_sName = ReadSSMString(ar);
            g->m_Pool.Add(s);
        }
        ar >> n;
        for (int j = 0; j < n; j++) {
            SSMTag* t = new SSMTag;
            ar >> t->m_bFlags;
            t->m_sTag = ReadSSMString(ar);
            t->m_sValue = ReadSSMString(ar);
            g->m_Tags.Add(t);
        }
        int cnt = 0;
        for (int t = 0; t < m_Head.m_nTris; t++) if (m_Tris[t].g == i) cnt++;
        g->m_Tris = new short[cnt > 0 ? cnt : 1];
        g->m_iNumTris = (short)cnt;
        cnt = 0;
        for (int t = 0; t < m_Head.m_nTris; t++) if (m_Tris[t].g == i) g->m_Tris[cnt++] = (short)t;
        m_Groups.Add(g);
    }
    for (int i = 0; i < m_Head.m_nTags; i++) {
        SSMTag* t = new SSMTag;
        ar >> t->m_bFlags;
        t->m_sTag = ReadSSMString(ar);
        t->m_sValue = ReadSSMString(ar);
        m_Tags.Add(t);
    }
    for (int f = 0; f < m_Frames.GetSize(); f++) {
        m_Frames[f]->m_Vectors = new SSMVector[m_Groups.GetSize() > 0 ? m_Groups.GetSize() : 1];
        for (int g = 0; g < m_Groups.GetSize(); g++) {
            SSMVector& v = m_Frames[f]->m_Vectors[g];
            memset(&v, 0, sizeof(v));
            v.m_fScale = 1.0f;
        }
    }
}

BOOL SSMObject::SaveSSM(CString FileName)
{
    CFile f;
    if (!f.Open(FileName, CFile::modeCreate | CFile::modeWrite)) return FALSE;
    CArchive ar(&f, CArchive::store);
    Serialize(ar);
    return TRUE;
}

BOOL SSMObject::LoadSSM(CString FileName)
{
    CFile f;
    if (!f.Open(FileName, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("SSMObject: cannot open %s\n", (LPCTSTR)FileName);
        return FALSE;
    }
    CArchive ar(&f, CArchive::load, 0x10000, NULL);
    Serialize(ar);
    return m_Frames.GetSize() > 0;
}

SSMHandle* SSMObject::GetHandle()
{
    SSMHandle* h = new SSMHandle;
    h->m_pSSM = this;
    for (int i = 0; i < m_Groups.GetSize(); i++) {
        SSMGroupHandle* g = new SSMGroupHandle;
        g->m_dwFlags = m_Groups[i]->m_dwFlags;
        g->m_dwExFlags = m_Groups[i]->m_dwExFlags;
        g->m_iSkin = 0;
        g->m_iSkinHandle = m_Groups[i]->m_Pool.GetSize() > 0 ? m_Skins[m_Groups[i]->m_Pool[0]->m_iIndex]->m_iHandle : -1;
        h->m_Groups.Add(g);
    }
    for (int i = 0; i < m_Anims.GetSize(); i++) {
        SSMAnimHandle* a = new SSMAnimHandle;
        memset(a, 0, sizeof(*a));
        a->m_dwFlags = m_Anims[i]->m_dwFlags;
        a->m_dwExFlags = m_Anims[i]->m_dwExFlags;
        a->m_fTimeScale = 1.0f;
        h->m_Anims.Add(a);
    }
    if (m_Anims.GetSize() > 0) h->m_iCurAnim = 0;
    h->m_pFrame = NULL;
    h->m_Verts = new SSMVertex[m_Head.m_nVerts > 0 ? m_Head.m_nVerts : 1];
    h->m_dwFlags = 0;
    h->m_dwExFlags = 0;
    m_Handles.Add(h);
    return h;
}

void SSMObject::DestroyHandle(SSMHandle* Handle)
{
    for (int i = 0; i < m_Handles.GetSize(); i++) {
        if (m_Handles[i] == Handle) {
            m_Handles.RemoveAt(i);
            Handle->CleanSSMHandle();  // the caller still owns (and deletes) the handle
            return;
        }
    }
}

SSMHandle* SSMObject::DuplicateHandle(SSMHandle* src)
{
    SSMHandle* h = new SSMHandle;
    h->m_pSSM = this;
    for (int i = 0; i < src->m_Groups.GetSize(); i++) {
        SSMGroupHandle* g = new SSMGroupHandle;
        *g = *src->m_Groups[i];
        h->m_Groups.Add(g);
    }
    for (int i = 0; i < src->m_Anims.GetSize(); i++) {
        SSMAnimHandle* a = new SSMAnimHandle;
        *a = *src->m_Anims[i];
        h->m_Anims.Add(a);
    }
    h->m_iCurAnim = src->m_iCurAnim;
    h->m_Verts = new SSMVertex[m_Head.m_nVerts > 0 ? m_Head.m_nVerts : 1];
    m_Handles.Add(h);
    return h;
}

// Unique vertex indices used by one group's triangles.
static void GroupVerts(SSMObject* o, const char* name, short*& list, int& count, short& group)
{
    group = -1;
    for (int i = 0; i < o->m_Groups.GetSize(); i++)
        if (o->m_Groups[i]->m_sName == name) group = (short)i;
    if (group < 0) {
        list = NULL;
        count = -1;
        return;
    }
    std::vector<int> used(o->m_Head.m_nVerts, 0);
    SSMGroup* g = o->m_Groups[group];
    for (int t = 0; t < g->m_iNumTris; t++)
        for (int k = 0; k < 3; k++) used[o->m_Tris[g->m_Tris[t]].v[k]] = 1;
    count = 0;
    for (int u : used) count += u;
    list = new short[count > 0 ? count : 1];
    int c = 0;
    for (int i = 0; i < o->m_Head.m_nVerts; i++) if (used[i]) list[c++] = (short)i;
}

void SSMObject::BuildVectors()
{
    int ng = m_Groups.GetSize();
    // Per-frame bounding boxes of each group. Note the original's max
    // starts at FLT_MIN and only updates when the min did not.
    for (int f = 0; f < m_Frames.GetSize(); f++) {
        SSMFrame* fr = m_Frames[f];
        delete[] fr->m_GrpMins;
        delete[] fr->m_GrpMaxs;
        fr->m_GrpMins = new SSMVertex[ng > 0 ? ng : 1];
        fr->m_GrpMaxs = new SSMVertex[ng > 0 ? ng : 1];
        for (int g = 0; g < ng; g++) {
            float mn[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, mx[3] = {FLT_MIN, FLT_MIN, FLT_MIN};
            SSMGroup* gr = m_Groups[g];
            for (int t = 0; t < gr->m_iNumTris; t++) {
                for (int k = 0; k < 3; k++) {
                    const SSMVertex& p = fr->m_Verts[m_Tris[gr->m_Tris[t]].v[k]];
                    for (int c = 0; c < 3; c++) {
                        if (p.v[c] < mn[c]) mn[c] = p.v[c];
                        else if (p.v[c] > mx[c]) mx[c] = p.v[c];
                    }
                }
            }
            for (int c = 0; c < 3; c++) { fr->m_GrpMins[g].v[c] = mn[c]; fr->m_GrpMaxs[g].v[c] = mx[c]; }
        }
    }
    // Vectored groups are two triangles sharing an edge. The shared vertex
    // nearer the first triangle's apex is the origin, the other one sets
    // the direction and length.
    for (int g = 0; g < ng; g++) {
        SSMGroup* gr = m_Groups[g];
        if (!(gr->m_dwFlags & SSMG_VECTORED) || gr->m_iNumTris != 2) {
            for (int f = 0; f < m_Frames.GetSize(); f++) {
                SSMVector& v = m_Frames[f]->m_Vectors[g];
                memset(&v, 0, sizeof(v));
                v.m_fScale = 1.0f;
            }
            continue;
        }
        const short* A = m_Tris[gr->m_Tris[0]].v;
        const short* B = m_Tris[gr->m_Tris[1]].v;
        int sharedA[3], ns = 0, apexA = 0;
        for (int i = 0; i < 3; i++) {
            bool s = A[i] == B[0] || A[i] == B[1] || A[i] == B[2];
            if (s && ns < 3) sharedA[ns++] = i;
            else apexA = i;
        }
        if (ns < 2) continue;
        short p0 = A[sharedA[0]], p1 = A[sharedA[1]], apex = A[apexA];
        const SSMVertex* v0 = m_Frames[0]->m_Verts;
        auto d2 = [&](short a, short b) {
            float dx = v0[a].x - v0[b].x, dy = v0[a].y - v0[b].y, dz = v0[a].z - v0[b].z;
            return dx * dx + dy * dy + dz * dz;
        };
        if (d2(apex, p0) > d2(apex, p1)) { short t = p0; p0 = p1; p1 = t; }
        for (int f = 0; f < m_Frames.GetSize(); f++) {
            const SSMVertex* v = m_Frames[f]->m_Verts;
            SSMVector& out = m_Frames[f]->m_Vectors[g];
            double dx = v[p1].x - v[p0].x, dy = v[p1].y - v[p0].y, dz = v[p1].z - v[p0].z;
            out.m_fScale = (float)sqrt(dx * dx + dy * dy + dz * dz);
            out.m_fPos[0] = -v[p0].x;
            out.m_fPos[1] = -v[p0].y;
            out.m_fPos[2] = -v[p0].z;
            out.m_fDir[1] = (float)(atan2(dx, dz) * -1.0);
            double c = cos(out.m_fDir[1]), s = sin(out.m_fDir[1]);
            double rz = dz * c - dx * s;
            out.m_fDir[0] = (float)(atan2(dy, rz) * -1.0);
            out.m_fDir[2] = 0;
        }
    }
    GroupVerts(this, "Collide-High", m_pCVerts, m_iNumCVerts, m_iCGroup);
    GroupVerts(this, "Collide-Fence", m_pFVerts, m_iNumFVerts, m_iFGroup);
    GroupVerts(this, "Collide-Killzone", m_pKVerts, m_iNumKVerts, m_iKGroup);
}

void SSMObject::SwapCoords(BYTE Map[3], float Mult[3])
{
    for (int f = 0; f < m_Frames.GetSize(); f++) {
        SSMVertex* v = m_Frames[f]->m_Verts;
        for (int i = 0; i < m_Head.m_nVerts; i++) {
            SSMVertex o = v[i];
            for (int c = 0; c < 3; c++) v[i].v[c] = o.v[Map[c]] * Mult[c];
        }
    }
}
