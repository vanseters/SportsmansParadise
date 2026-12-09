// smisc library: timers, the game clock, vector/matrix math and logging.
// The vector routines follow the original's operation order exactly; the
// hunting code (turning, aiming, AI headings) depends on their results.
#include <math.h>
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "STimer.h"
#include "SClock.h"
#include "svector.h"
#include "Misc.h"
#undef min
#undef max

static const double kPi = 3.1415926535;

// ----------------------------------------------------------------------- STimer
IMPLEMENT_SERIAL(STimer, CObject, 1)

STimer::STimer()
{
    m_nFPS = 0;
    m_dwCurrentTime = 0;
    m_dwLastTimeCalled = timeGetTime();
    m_dMaxDelay = S_DEFAULT_MAX_DELAY;
    m_dTimeScale = 0;
    m_nPausedTime = 0;
    m_nElapsedTime = 0;
    Update(1.0);
}

STimer::~STimer() {}

void STimer::Update(double dScale)
{
    DWORD now = timeGetTime();
    int64_t elapsed = (int64_t)(uint32_t)(now - m_dwLastTimeCalled);
    UINT scaled = (UINT)(int64_t)((double)elapsed * dScale);
    m_dwCurrentTime += scaled;
    m_nElapsedTime = scaled;
    m_nFPS = m_nElapsedTime ? 1000 / m_nElapsedTime : 1;
    m_dTimeScale = (double)(int64_t)m_nElapsedTime / 1000.0;
    if (m_dTimeScale > m_dMaxDelay) m_dTimeScale = m_dMaxDelay;
    m_dwLastTimeCalled = now;
}

void STimer::Pause() { if (!m_nPausedTime) m_nPausedTime = timeGetTime(); }
void STimer::UnPause() { m_dwLastTimeCalled = timeGetTime(); m_nPausedTime = 0; }

// ----------------------------------------------------------------------- SClock
IMPLEMENT_SERIAL(SClock, CObject, 1)

SClock::SClock(STimer* pTimer) : m_pTimer(NULL), m_iNextUpdate(1000), m_nTotalTime(0) { SetTimer(pTimer); }
SClock::~SClock() {}
void SClock::SetTimer(STimer* pTimer) { m_pTimer = pTimer; }
int SClock::GetSeconds() { return (m_nTotalTime / 1000) % 60; }
int SClock::GetMinutes() { return (m_nTotalTime / 60000) % 60; }
int SClock::GetHours() { return (m_nTotalTime / 3600000) % 24; }
void SClock::SetSecond(int s) { m_nTotalTime = GetHours() * 3600000 + GetMinutes() * 60000 + s * 1000; }
void SClock::SetMinute(int m) { m_nTotalTime = GetHours() * 3600000 + m * 60000 + GetSeconds() * 1000; }
void SClock::SetHour(int h) { m_nTotalTime = h * 3600000 + GetMinutes() * 60000 + GetSeconds() * 1000; }

// Hunting days run from 6:00 to 20:00, then start over.
void SClock::Update()
{
    if (!m_pTimer) return;
    m_nTotalTime += m_pTimer->GetElapsedTime();
    m_iNextUpdate -= m_pTimer->GetElapsedTime();
    if (m_iNextUpdate <= 0) m_iNextUpdate = 1000;
    if (GetHours() > 19) SetHour(6);
}

// ---------------------------------------------------------------------- SMatrix
IMPLEMENT_SERIAL(SMatrix, CObject, 1)

SMatrix::SMatrix() { Identity(); }
SMatrix::SMatrix(double m00, double m01, double m02, double m03, double m10, double m11, double m12, double m13,
                 double m20, double m21, double m22, double m23, double m30, double m31, double m32, double m33)
{
    double v[16] = {m00, m01, m02, m03, m10, m11, m12, m13, m20, m21, m22, m23, m30, m31, m32, m33};
    memcpy(m, v, sizeof(m));
}
SMatrix::SMatrix(const SMatrix& o) : CObject() { memcpy(m, o.m, sizeof(m)); }
SMatrix& SMatrix::Zero() { for (int i = 0; i < 16; i++) m[i] = 0.0; return *this; }
SMatrix& SMatrix::Identity() { Zero(); m[0] = m[5] = m[10] = m[15] = 1.0; return *this; }

SMatrix& SMatrix::RotateX(const double rads)
{
    double c = cos(rads), s = sin(rads);
    for (int r = 0; r < 4; r++) {
        double t = c * m[r * 4 + 1] + -s * m[r * 4 + 2];
        m[r * 4 + 2] = s * m[r * 4 + 1] + c * m[r * 4 + 2];
        m[r * 4 + 1] = t;
    }
    return *this;
}

SMatrix& SMatrix::RotateY(const double rads)
{
    double c = cos(rads), s = sin(rads);
    for (int r = 0; r < 4; r++) {
        double t = c * m[r * 4 + 0] + s * m[r * 4 + 2];
        m[r * 4 + 2] = -s * m[r * 4 + 0] + c * m[r * 4 + 2];
        m[r * 4 + 0] = t;
    }
    return *this;
}

SMatrix& SMatrix::RotateZ(const double rads)
{
    double c = cos(rads), s = sin(rads);
    for (int r = 0; r < 4; r++) {
        double t = c * m[r * 4 + 0] + -s * m[r * 4 + 1];
        m[r * 4 + 1] = s * m[r * 4 + 0] + c * m[r * 4 + 1];
        m[r * 4 + 0] = t;
    }
    return *this;
}

SMatrix& SMatrix::Translate(const double dx, const double dy, const double dz)
{
    m[3] += dx; m[7] += dy; m[11] += dz;
    return *this;
}

SMatrix& SMatrix::Concat(const SMatrix& a, const SMatrix& b)
{
    double r[16];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            double s = 0;
            for (int k = 0; k < 4; k++) s += a.m[i * 4 + k] * b.m[k * 4 + j];
            r[i * 4 + j] = s;
        }
    memcpy(m, r, sizeof(r));
    return *this;
}

SMatrix& SMatrix::Transpose()
{
    for (int i = 0; i < 4; i++)
        for (int j = i + 1; j < 4; j++) {
            double t = m[i * 4 + j];
            m[i * 4 + j] = m[j * 4 + i];
            m[j * 4 + i] = t;
        }
    return *this;
}

// ---------------------------------------------------------------------- SVector
IMPLEMENT_SERIAL(SVector, CObject, 1)

double SVector::GetLength() { return sqrt(m_xPos * m_xPos + m_yPos * m_yPos + m_zPos * m_zPos); }

CString SVector::Format() const
{
    CString s;
    s.Format("[%10.05f, %10.05f, %10.05f]", m_xPos, m_yPos, m_zPos);
    return s;
}

// Pitch and yaw in degrees (0..360). The original normalised the vector in
// place and scaled it back afterwards; that is kept for identical rounding.
SVector SVector::GetNaturalAngles() const
{
    SVector* self = const_cast<SVector*>(this);
    SVector ret;
    double len = self->GetLength();
    self->Normalize();
    double yaw, pitch;
    if (m_zPos == 0.0 && m_xPos == 0.0) {
        yaw = 0.0;
        pitch = (m_yPos > 0.0) ? 90.0 : 270.0;
    } else {
        yaw = atan2(m_xPos, m_zPos) * 180.0 / kPi;
        if (yaw < 0.0) yaw += 360.0;
        pitch = atan2(m_yPos, sqrt(m_xPos * m_xPos + m_zPos * m_zPos)) * 180.0 / kPi;
        if (pitch < 0.0) pitch += 360.0;
    }
    ret.Set(pitch, yaw, 0.0);
    self->SetLength(len);
    return ret;
}

void SVector::NormalizeAngles()
{
    while (Pitch() < 0.0) Pitch() += 360.0;
    while (Pitch() >= 360.0) Pitch() -= 360.0;
    if (Pitch() == 360.0) Pitch() = 0.0;
    while (Yaw() < 0.0) Yaw() += 360.0;
    while (Yaw() >= 360.0) Yaw() -= 360.0;
    if (Yaw() == 360.0) Yaw() = 0.0;
}

SVector SVector::GetAngles() const
{
    SVector a;
    a = GetNaturalAngles();
    a.NormalizeAngles();
    return a;
}

SVector SVector::GetVectorFromAngles() const
{
    double cp = cos(m_xPos * kPi / 180.0);
    double sp = sin(m_xPos * kPi / 180.0);
    double cy = cos(m_yPos * kPi / 180.0);
    double sy = sin(m_yPos * kPi / 180.0);
    return SVector(cp * sy, sp, cp * cy);
}

// Rotates by roll (about z), then pitch (about x), then yaw (about y).
void SVector::Rotate(const SVector& vAngles)
{
    SVector a = vAngles;
    if (!(a.GetLength() > 0.0)) return;
    double cp = cos(a.Pitch() * kPi / 180.0), sp = sin(a.Pitch() * kPi / 180.0);
    double cy = cos(a.Yaw() * kPi / 180.0), sy = sin(a.Yaw() * kPi / 180.0);
    double cr = cos(a.Roll() * kPi / 180.0), sr = sin(a.Roll() * kPi / 180.0);
    SVector t = *this;
    m_yPos = t.m_yPos * cr - t.m_xPos * sr;
    m_xPos = t.m_yPos * sr + t.m_xPos * cr;
    t = *this;
    m_zPos = t.m_zPos * cp - t.m_yPos * sp;
    m_yPos = t.m_zPos * sp + t.m_yPos * cp;
    t = *this;
    m_zPos = t.m_zPos * cy - t.m_xPos * sy;
    m_xPos = t.m_zPos * sy + t.m_xPos * cy;
}

void SVector::RotateTo(const SVector& vAngles)
{
    double len = GetLength();
    *this = vAngles.GetVectorFromAngles();
    SetLength(len);
}

// Pitches relative to the vector's own heading rather than the world axes.
void SVector::RelativeRotate(const SVector& vAngles)
{
    SVector a = vAngles;
    double len = GetLength();
    Normalize();
    double yaw = GetAngles().Yaw();
    Rotate(SVector(0.0, -yaw, 0.0));
    Rotate(SVector(a.Pitch(), 0.0, 0.0));
    Rotate(SVector(0.0, yaw + a.Yaw(), 0.0));
    SetLength(len);
}

void SVector::SetTo180()
{
    if (m_xPos > 180.0) m_xPos -= 360.0;
    if (m_yPos > 180.0) m_yPos -= 360.0;
    if (m_zPos > 180.0) m_zPos -= 360.0;
}

// Turns toward a target direction by at most dDegRate * dTimeScale degrees
// in yaw and in pitch; snaps to it when closer than that.
void SVector::RotateToward(const SVector& vTargetOrientation, double dDegRate, double dTimeScale)
{
    SVector target, turn;
    SVector angles = GetAngles();
    double step = dDegRate * dTimeScale;
    bool turned = false;
    target = vTargetOrientation;
    target.Normalize();
    angles.Invert();
    target.RelativeRotate(angles);
    target = target.GetAngles();
    angles.SetTo180();
    target.SetTo180();
    if (fabs(target.Yaw()) > step) {
        if (target.Yaw() > 0.0) turn.Yaw() = step;
        else if (target.Yaw() < 0.0) turn.Yaw() = -step;
        turned = true;
    }
    if (fabs(target.Pitch()) > step) {
        if (target.Pitch() > 0.0) turn.Pitch() = step;
        else if (target.Pitch() < 0.0) turn.Pitch() = -step;
        turned = true;
    }
    if (turned) {
        RelativeRotate(turn);
    } else {
        double len = GetLength();
        *this = vTargetOrientation;
        SetLength(len);
    }
}

// ------------------------------------------------------------------------- misc
int g_RenderTime = 0;

int SSLog(CString sMsg, bool bCreate, CString sFile)
{
    CFile f;
    UINT mode = CFile::modeWrite | CFile::modeNoTruncate | CFile::modeCreate;
    if (bCreate) mode = CFile::modeWrite | CFile::modeCreate;
    if (!f.Open(sFile, mode)) return 0;
    f.SeekToEnd();
    f.Write((LPCTSTR)sMsg, sMsg.GetLength());
    f.Write("\r\n", 2);
    f.Close();
    return 1;
}

void SVector::Serialize(CArchive& ar)
{
    CObject::Serialize(ar);
    if (ar.IsStoring()) ar << m_xPos << m_yPos << m_zPos;
    else ar >> m_xPos >> m_yPos >> m_zPos;
}
