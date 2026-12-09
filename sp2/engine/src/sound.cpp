// DirectSound wrappers (SWave, SDXSound, SDXSoundBuffer, SDXSound3DBuffer,
// SDXSound3DListener), the SSoundEmitter catalog resource and the Win32
// PlaySound call, on a small software mixer. Volumes are DirectSound
// hundredths of a decibel; 3D buffers use DirectSound's inverse-distance
// rolloff between their minimum and maximum distances.
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "SResourceVisitor.h"
#include "ssound.h"
#include "SDXSound3DBuffer.h"
#include "SDXSound3DListener.h"
#include "SSoundEmitter.h"
#include "platform.h"
#undef min
#undef max

// ------------------------------------------------------------------- mixer
namespace {

const int kOutRate = 44100;

// Decoded PCM shared by a buffer and its duplicates.
struct Pcm {
    int refs = 1;
    std::vector<int16_t> s;  // interleaved
    int channels = 1;
    int rate = 22050;
    int blockAlign = 2;      // of the original data, for byte positions
    size_t frames() const { return s.size() / channels; }
};

struct Voice {
    Pcm* pcm = nullptr;
    double pos = 0;          // in frames
    bool playing = false;
    bool looping = false;
    long volume = 0;         // hundredths of dB
    long pan = 0;
    DWORD freq = 0;          // 0 = original rate
    bool is3D = false;
    float x = 0, y = 0, z = 0;
    float minDist = 1.0f, maxDist = 1e9f;
    bool muteAtMax = false;
};

struct Listener {
    float x = 0, y = 0, z = 0;
    float fx = 0, fy = 0, fz = 1;
    float tx = 0, ty = 1, tz = 0;
};

std::vector<Voice*> g_voices;
Listener g_listener;
bool g_audioOpen = false;

double DbToGain(long hundredthsDb)
{
    if (hundredthsDb <= -10000) return 0.0;
    return pow(10.0, (double)hundredthsDb / 2000.0);
}

void Mix(int16_t* out, int frames, void*)
{
    std::vector<float> acc((size_t)frames * 2, 0.0f);
    for (Voice* v : g_voices) {
        if (!v->playing || !v->pcm || v->pcm->s.empty()) continue;
        Pcm* p = v->pcm;
        double gain = DbToGain(v->volume);
        double gl = gain, gr = gain;
        if (v->is3D) {
            const Listener& L = g_listener;
            float dx = v->x - L.x, dy = v->y - L.y, dz = v->z - L.z;
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);
            if (v->muteAtMax && dist > v->maxDist) continue;
            float d = std::min(std::max(dist, v->minDist), v->maxDist);
            double att = v->minDist / d;
            // Right = top x front in DirectSound's left-handed space.
            float rx = L.ty * L.fz - L.tz * L.fy, ry = L.tz * L.fx - L.tx * L.fz, rz = L.tx * L.fy - L.ty * L.fx;
            float rl = sqrtf(rx * rx + ry * ry + rz * rz);
            double side = 0;
            if (dist > 1e-4f && rl > 1e-6f) side = (dx * rx + dy * ry + dz * rz) / (dist * rl);
            double a = (side + 1.0) * 0.25 * M_PI;  // equal-power pan
            gl = gain * att * cos(a) * 1.41421356;
            gr = gain * att * sin(a) * 1.41421356;
            gl = std::min(gl, gain * att);
            gr = std::min(gr, gain * att);
        } else if (v->pan) {
            if (v->pan > 0) gl *= DbToGain(-v->pan);
            else gr *= DbToGain(v->pan);
        }
        double step = (double)(v->freq ? v->freq : p->rate) / kOutRate;
        size_t n = p->frames();
        int ch = p->channels;
        for (int i = 0; i < frames; i++) {
            if (v->pos >= n) {
                if (v->looping) v->pos = fmod(v->pos, (double)n);
                else { v->playing = false; v->pos = 0; break; }
            }
            size_t i0 = (size_t)v->pos;
            size_t i1 = i0 + 1 < n ? i0 + 1 : (v->looping ? 0 : i0);
            double f = v->pos - i0;
            float l0 = p->s[i0 * ch], l1 = p->s[i1 * ch];
            float r0 = ch > 1 ? p->s[i0 * ch + 1] : l0, r1 = ch > 1 ? p->s[i1 * ch + 1] : l1;
            float l = (float)(l0 + (l1 - l0) * f), r = (float)(r0 + (r1 - r0) * f);
            if (v->is3D && ch > 1) l = r = (l + r) * 0.5f;
            acc[i * 2] += (float)(l * gl);
            acc[i * 2 + 1] += (float)(r * gr);
            v->pos += step;
        }
    }
    for (int i = 0; i < frames * 2; i++) {
        float s = acc[i];
        out[i] = (int16_t)(s > 32767.f ? 32767 : (s < -32768.f ? -32768 : s));
    }
}

struct AudioLock {
    AudioLock() { if (g_audioOpen) plat::audio_lock(); }
    ~AudioLock() { if (g_audioOpen) plat::audio_unlock(); }
};

void AddVoice(Voice* v) { AudioLock l; g_voices.push_back(v); }
void RemoveVoice(Voice* v)
{
    AudioLock l;
    g_voices.erase(std::remove(g_voices.begin(), g_voices.end(), v), g_voices.end());
}

void ReleasePcm(Pcm* p) { if (p && --p->refs == 0) delete p; }

Pcm* MakePcm(const WAVEFORMATEX& wf, const BYTE* data, DWORD len)
{
    Pcm* p = new Pcm;
    p->channels = std::max<int>(1, wf.nChannels);
    p->rate = wf.nSamplesPerSec ? wf.nSamplesPerSec : 22050;
    p->blockAlign = wf.nBlockAlign ? wf.nBlockAlign : p->channels * wf.wBitsPerSample / 8;
    if (wf.wBitsPerSample == 8) {
        p->s.resize(len);
        for (DWORD i = 0; i < len; i++) p->s[i] = (int16_t)(((int)data[i] - 128) << 8);
    } else {
        p->s.resize(len / 2);
        memcpy(p->s.data(), data, (len / 2) * 2);
    }
    p->s.resize(p->s.size() - p->s.size() % p->channels);
    return p;
}

inline Voice* V(LPDIRECTSOUNDBUFFER b) { return (Voice*)(void*)b; }

}  // namespace

// ------------------------------------------------------------------------ SWave
IMPLEMENT_SERIAL(SWave, SResource, 1)

void SWave::Initialize()
{
    memset(&m_waveFormat, 0, sizeof(m_waveFormat));
    m_pWaveData = NULL;
    m_dwDataLength = 0;
    m_hModule = NULL;
    m_nResId = 0;
    m_bResource = FALSE;
}

void SWave::Cleanup()
{
    free(m_pWaveData);
    m_pWaveData = NULL;
    m_dwDataLength = 0;
}

SWave::SWave() { Initialize(); }
SWave::SWave(const CString& sFileName, BOOL bAllocMem) { Initialize(); Load(sFileName, bAllocMem); }
SWave::SWave(const CFile& file, BOOL) { Initialize(); Load((CFile*)&file); }
SWave::SWave(UINT nResID, HMODULE hModule, BOOL) { Initialize(); m_nResId = nResID; m_hModule = hModule; m_bResource = TRUE; }
SWave::~SWave() { Cleanup(); }

// Reads a RIFF/WAVE file: the fmt chunk and the data chunk.
static bool ParseWav(const uint8_t* d, size_t n, WAVEFORMATEX& wf, PBYTE& data, DWORD& len)
{
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return false;
    bool haveFmt = false;
    size_t p = 12;
    while (p + 8 <= n) {
        uint32_t sz = d[p + 4] | (d[p + 5] << 8) | (d[p + 6] << 16) | ((uint32_t)d[p + 7] << 24);
        const uint8_t* c = d + p + 8;
        size_t avail = n - (p + 8);
        if (!memcmp(d + p, "fmt ", 4) && avail >= 16) {
            memset(&wf, 0, sizeof(wf));
            wf.wFormatTag = c[0] | (c[1] << 8);
            wf.nChannels = c[2] | (c[3] << 8);
            wf.nSamplesPerSec = c[4] | (c[5] << 8) | (c[6] << 16) | ((uint32_t)c[7] << 24);
            wf.nAvgBytesPerSec = c[8] | (c[9] << 8) | (c[10] << 16) | ((uint32_t)c[11] << 24);
            wf.nBlockAlign = c[12] | (c[13] << 8);
            wf.wBitsPerSample = c[14] | (c[15] << 8);
            haveFmt = true;
        } else if (!memcmp(d + p, "data", 4)) {
            len = (DWORD)std::min<size_t>(sz, avail);
            data = (PBYTE)malloc(len ? len : 1);
            memcpy(data, c, len);
            return haveFmt;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}

BOOL SWave::Load(CFile* fp)
{
    Cleanup();
    DWORD len = (DWORD)(fp->GetLength() - fp->GetPosition());
    std::vector<uint8_t> buf(len);
    if (fp->Read(buf.data(), len) != len) return FALSE;
    if (!ParseWav(buf.data(), buf.size(), m_waveFormat, m_pWaveData, m_dwDataLength)) {
        TRACE("SWave: not a wave file %s\n", (LPCTSTR)fp->GetFilePath());
        return FALSE;
    }
    m_sFileName = fp->GetFilePath();
    return TRUE;
}

BOOL SWave::Load(const CString& sFileName, BOOL)
{
    m_sFileName = sFileName;
    CFile f;
    if (!f.Open(sFileName, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("SWave: cannot open %s\n", (LPCTSTR)sFileName);
        return FALSE;
    }
    BOOL r = Load(&f);
    m_sFileName = sFileName;
    return r;
}

BOOL SWave::Load(UINT, HMODULE, BOOL) { return FALSE; }

DWORD SWave::Read(LPVOID lpBuffer, DWORD dwLength, int, DWORD dwOffset)
{
    if (!m_pWaveData || dwOffset >= m_dwDataLength) return 0;
    DWORD n = std::min(dwLength, m_dwDataLength - dwOffset);
    memcpy(lpBuffer, m_pWaveData + dwOffset, n);
    return n;
}

int SWave::Apply(SResourceVisitor* rv) { return rv->ApplyToWave(this); }
void SWave::Serialize(CArchive& ar) { SResource::Serialize(ar); }
void SWave::LoadResources(CString&, LPVOID) {}
void SWave::PlaySound() { ::PlaySound(m_sFileName, NULL, SND_ASYNC | SND_FILENAME); }
BOOL SWave::GetWaveFormat(HMMIO) { return TRUE; }
BOOL SWave::GetWaveDataLength(HMMIO) { return TRUE; }
BOOL SWave::GetWaveData(HMMIO) { return TRUE; }

// ---------------------------------------------------------------------- SDXSound
IMPLEMENT_DYNAMIC(SDXSound, CObject)

SDXSound::SDXSound()
{
    m_pDSObj = NULL;
    m_pGUID = NULL;
    m_dwSamplesPerSec = 22050;
    m_bStereo = TRUE;
    m_wBitsPerSample = 16;
    m_lErrorCode = 0;
    m_pEdit = NULL;
}

SDXSound::~SDXSound() { Cleanup(); }

BOOL SDXSound::Create(LPGUID lpGUID, DWORD)
{
    m_pGUID = lpGUID;
    if (!g_audioOpen) g_audioOpen = plat::audio_open(kOutRate, Mix, NULL);
    m_pDSObj = g_audioOpen ? (LPDIRECTSOUND)(void*)this : NULL;
    return m_pDSObj != NULL;
}

BOOL SDXSound::CreateEx(LPGUID lpGuid, DWORD dwFrequency, WORD wBitsPerSample, BOOL bStereo)
{
    if (!Create(lpGuid, DSSCL_PRIORITY)) return FALSE;
    return SetFormat(dwFrequency, wBitsPerSample, bStereo);
}

BOOL SDXSound::SetFormat(DWORD f, WORD b, BOOL s) { m_dwSamplesPerSec = f; m_wBitsPerSample = b; m_bStereo = s; return TRUE; }

BOOL SDXSound::EnumDrivers()
{
    RemoveDrivers();
    DSDriver* d = new DSDriver;
    memset(&d->guidDriver, 0, sizeof(GUID));
    d->sDriverDescription = "Primary Sound Driver";
    d->sModuleName = "";
    m_Drivers.AddTail(d);
    return TRUE;
}

void SDXSound::RemoveDrivers() { while (!m_Drivers.IsEmpty()) delete m_Drivers.RemoveHead(); }
BOOL SDXSound::DoesDriverSupport3DHW(CString&) { return FALSE; }
int SDXSound::GetNumberHwBuffers(int) { return 0; }
BOOL SDXSound::AddDriversToComboBox(CComboBox*) { return TRUE; }
BOOL SDXSound::AddCapsToTreeView(CWnd*) { return TRUE; }
void SDXSound::DisplayCaps(CTreeCtrl*, const DS_Caps*, int, LPCTSTR, DWORD, HTREEITEM) {}
void SDXSound::WriteString(const char*) {}
CString SDXSound::GetLastErrorString() { return m_sErrorMsg; }
void SDXSound::GetDSError(HRESULT, CString& s) { s = "DS_OK"; }
void SDXSound::TRACEHWInfo() {}

CString SDXSound::GetModuleName(int i) { DSDriver* d = GetDriver(i); return d ? d->sModuleName : CString(""); }
GUID SDXSound::GetDriverGuid(int i) { DSDriver* d = GetDriver(i); GUID g; memset(&g, 0, sizeof(g)); return d ? d->guidDriver : g; }
DSDriver* SDXSound::GetDriver(int i)
{
    POSITION p = m_Drivers.FindIndex(i);
    return p ? m_Drivers.GetAt(p) : NULL;
}
int SDXSound::GetDriverIndexFromString(CString& name)
{
    int i = 0;
    for (POSITION p = m_Drivers.GetHeadPosition(); p; i++)
        if (m_Drivers.GetNext(p)->sDriverDescription == name) return i;
    return -1;
}
GUID SDXSound::GetDriverGuidFromName(CString& name)
{
    int i = GetDriverIndexFromString(name);
    return GetDriverGuid(i < 0 ? 0 : i);
}
void SDXSound::Release() { Cleanup(); }
void SDXSound::Cleanup() { RemoveDrivers(); m_pDSObj = NULL; }

void GetDSErrorMsg(long, CString& s) { s = "DS_OK"; }
void TraceDSErrorMsg(HRESULT) {}

// ---------------------------------------------------------------- SDXSoundBuffer
IMPLEMENT_SERIAL(SDXSoundBuffer, SWave, 1)
int SDXSoundBuffer::m_nNumOfBuffers = 0;
DWORD SDXSoundBuffer::m_dwMemoryTotal = 0;

void SDXSoundBuffer::Initialize()
{
    m_bIsDuplicate = FALSE;
    m_pDxSnd = NULL;
    m_pDxSndBuffer = NULL;
    m_bLoaded = FALSE;
    m_dwFlags = DSBCAPS_CTRLDEFAULT | DSBCAPS_STATIC;
    m_uiAppId = 0;
    m_uiPriority = (SDXSND_PRIORITY)0;
    m_uiSoundType = (SDXSND_TYPE)0;
    m_uiAlloc = (SDXSND_ALLOC)0;
    m_iProbability = 0;
    m_iInterval = 0;
    m_dwLastPlayTime = 0;
    m_lErrorCode = 0;
    m_pEdit = NULL;
}

SDXSoundBuffer::SDXSoundBuffer() { Initialize(); }

SDXSoundBuffer::SDXSoundBuffer(SDXSound* lpDxSnd, const CString& sFileName, BOOL bAllocMem, DWORD dwFlags)
    : SWave(sFileName, bAllocMem)
{
    Initialize();
    m_pDxSnd = lpDxSnd;
    m_dwFlags = dwFlags;
    if (bAllocMem) Load();
}

SDXSoundBuffer::SDXSoundBuffer(SDXSound* lpDxSnd, const CFile& file, BOOL bAllocMem, DWORD dwFlags)
    : SWave(file, bAllocMem)
{
    Initialize();
    m_pDxSnd = lpDxSnd;
    m_dwFlags = dwFlags;
    if (bAllocMem) Load();
}

SDXSoundBuffer::SDXSoundBuffer(SDXSound* lpDxSnd, UINT nResId, BOOL, DWORD dwFlags, HMODULE hModule)
    : SWave(nResId, hModule)
{
    Initialize();
    m_pDxSnd = lpDxSnd;
    m_dwFlags = dwFlags;
}

SDXSoundBuffer::~SDXSoundBuffer() { Cleanup(); }

void SDXSoundBuffer::Cleanup() { Unload(); }

BOOL SDXSoundBuffer::Load()
{
    if (m_bLoaded) return TRUE;
    if (!m_pDxSnd || !m_pDxSnd->Obj() || !m_pWaveData) return FALSE;
    Voice* v = new Voice;
    v->pcm = MakePcm(m_waveFormat, m_pWaveData, m_dwDataLength);
    v->is3D = (m_dwFlags & DSBCAPS_CTRL3D) != 0;
    v->muteAtMax = (m_dwFlags & DSBCAPS_MUTE3DATMAXDISTANCE) != 0;
    AddVoice(v);
    m_pDxSndBuffer = (LPDIRECTSOUNDBUFFER)(void*)v;
    m_bLoaded = TRUE;
    m_nNumOfBuffers++;
    m_dwMemoryTotal += m_dwDataLength;
    return TRUE;
}

BOOL SDXSoundBuffer::Load(SDXSound* lpDxSnd, DWORD dwFlags)
{
    m_pDxSnd = lpDxSnd;
    m_dwFlags = dwFlags;
    return Load();
}

BOOL SDXSoundBuffer::Unload()
{
    if (!m_bLoaded) return FALSE;
    Voice* v = V(m_pDxSndBuffer);
    if (v) {
        RemoveVoice(v);
        ReleasePcm(v->pcm);
        delete v;
    }
    m_nNumOfBuffers--;
    m_dwMemoryTotal -= m_dwDataLength;
    m_pDxSndBuffer = NULL;
    m_bLoaded = FALSE;
    return TRUE;
}

BOOL SDXSoundBuffer::GetCaps(LPDSBCAPS) { return m_pDxSndBuffer != NULL; }

BOOL SDXSoundBuffer::GetCurrentPlayPosition(LPDWORD p)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    *p = (DWORD)v->pos * v->pcm->blockAlign;
    return TRUE;
}
BOOL SDXSoundBuffer::GetCurrentWritePosition(LPDWORD p) { return GetCurrentPlayPosition(p); }
BOOL SDXSoundBuffer::GetFormat(LPWAVEFORMATEX f) { *f = m_waveFormat; return TRUE; }

BOOL SDXSoundBuffer::GetFrequency(LPDWORD f)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    *f = v->freq ? v->freq : v->pcm->rate;
    return TRUE;
}

BOOL SDXSoundBuffer::GetPan(LPLONG p) { Voice* v = V(m_pDxSndBuffer); if (!v) return FALSE; *p = v->pan; return TRUE; }

BOOL SDXSoundBuffer::GetStatus(LPDWORD s)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) { *s = 0; return FALSE; }
    AudioLock l;
    *s = (v->playing ? DSBSTATUS_PLAYING : 0) | (v->playing && v->looping ? DSBSTATUS_LOOPING : 0);
    return TRUE;
}

BOOL SDXSoundBuffer::GetVolume(LPLONG p) { Voice* v = V(m_pDxSndBuffer); if (!v) return FALSE; *p = v->volume; return TRUE; }
BOOL SDXSoundBuffer::Lock(LPVOID*, DWORD) { return FALSE; }
BOOL SDXSoundBuffer::Unlock(LPVOID, DWORD) { return FALSE; }

// Starts (or keeps) playing from the current position, as DirectSound does.
BOOL SDXSoundBuffer::Play(DWORD dwFlags)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->looping = (dwFlags & DSBPLAY_LOOPING) != 0;
    v->playing = true;
    m_dwLastPlayTime = GetTickCount();
    return TRUE;
}

BOOL SDXSoundBuffer::Restore() { return TRUE; }

BOOL SDXSoundBuffer::Duplicate(SDXSoundBuffer* n)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v || !m_pDxSnd || !n) return FALSE;
    n->m_pDxSnd = m_pDxSnd;
    n->m_bLoaded = m_bLoaded;
    n->m_uiAppId = m_uiAppId;
    n->m_iInterval = m_iInterval;
    n->m_dwLastPlayTime = 0;
    n->m_dwFlags = m_dwFlags;
    n->m_uiPriority = m_uiPriority;
    n->m_uiSoundType = m_uiSoundType;
    n->m_uiAlloc = m_uiAlloc;
    n->m_iProbability = m_iProbability;
    n->m_waveFormat = m_waveFormat;
    n->m_sFileName = m_sFileName;
    n->m_bIsDuplicate = TRUE;
    Voice* d = new Voice;
    {
        AudioLock l;
        d->pcm = v->pcm;
        d->pcm->refs++;
        d->is3D = v->is3D;
        d->muteAtMax = v->muteAtMax;
        d->volume = v->volume;
        d->pan = v->pan;
        d->freq = v->freq;
    }
    AddVoice(d);
    n->m_pDxSndBuffer = (LPDIRECTSOUNDBUFFER)(void*)d;
    m_nNumOfBuffers++;
    return TRUE;
}

BOOL SDXSoundBuffer::SetCurrentPosition(DWORD pos)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->pos = (double)(pos / std::max(1, v->pcm->blockAlign));
    return TRUE;
}

BOOL SDXSoundBuffer::SetFormat(LPCWAVEFORMATEX) { return TRUE; }

BOOL SDXSoundBuffer::SetFrequency(DWORD f)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->freq = f;
    return TRUE;
}

BOOL SDXSoundBuffer::SetPan(LONG p)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->pan = std::max(-10000L, std::min(10000L, (long)p));
    return TRUE;
}

BOOL SDXSoundBuffer::SetVolume(LONG vol)
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->volume = std::max(-10000L, std::min(0L, (long)vol));
    return TRUE;
}

BOOL SDXSoundBuffer::Stop()
{
    Voice* v = V(m_pDxSndBuffer);
    if (!v) return FALSE;
    AudioLock l;
    v->playing = false;
    return TRUE;
}

CString SDXSoundBuffer::GetLastErrorString() { return m_sErrorMsg; }
void SDXSoundBuffer::WriteString(const char*) {}
void SDXSoundBuffer::Serialize(CArchive& ar) { SWave::Serialize(ar); }

// -------------------------------------------------------------- SDXSound3DBuffer
IMPLEMENT_SERIAL(SDXSound3DBuffer, SDXSoundBuffer, 1)

SDXSound3DBuffer::SDXSound3DBuffer()
{
    m_pDS3DBuffer = NULL;
    m_lErrorCode = 0;
    m_pEdit = NULL;
    m_dwInsideConeAngle = 360;
    m_dwOutsideConeAngle = 360;
    m_dwOutsideConeVolume = 0;
    m_flMaxDistance = 1e9f;
    m_flMinDistance = 1.0f;
}

SDXSound3DBuffer::SDXSound3DBuffer(SDXSound* lpDxSnd, const CString& sFileName, BOOL bAllocMem, DWORD dwFlags)
    : SDXSoundBuffer(lpDxSnd, sFileName, FALSE, dwFlags | DSBCAPS_CTRL3D)
{
    m_pDS3DBuffer = NULL;
    m_lErrorCode = 0;
    m_pEdit = NULL;
    m_dwInsideConeAngle = 360;
    m_dwOutsideConeAngle = 360;
    m_dwOutsideConeVolume = 0;
    m_flMaxDistance = 1e9f;
    m_flMinDistance = 1.0f;
    if (bAllocMem && Load()) Get3DInterface();
}

SDXSound3DBuffer::~SDXSound3DBuffer() { Cleanup(); }
void SDXSound3DBuffer::Cleanup() { m_pDS3DBuffer = NULL; }

BOOL SDXSound3DBuffer::Get3DInterface()
{
    if (!m_pDxSndBuffer) return FALSE;
    m_pDS3DBuffer = (LPDIRECTSOUND3DBUFFER)(void*)m_pDxSndBuffer;
    Voice* v = V(m_pDxSndBuffer);
    AudioLock l;
    v->is3D = true;
    v->minDist = m_flMinDistance;
    v->maxDist = m_flMaxDistance;
    return TRUE;
}

CString SDXSound3DBuffer::GetLastErrorString() { return m_sErrorMsg; }
void SDXSound3DBuffer::WriteString(const char*) {}
BOOL SDXSound3DBuffer::GetAllParameters(LPDS3DBUFFER) { return FALSE; }
BOOL SDXSound3DBuffer::GetInsideConeAngle(LPDWORD a) { *a = m_dwInsideConeAngle; return TRUE; }
BOOL SDXSound3DBuffer::GetOutsideConeAngle(LPDWORD a) { *a = m_dwOutsideConeAngle; return TRUE; }
BOOL SDXSound3DBuffer::GetConeOrientation(LPD3DVECTOR v) { *v = D3DVECTOR(0, 0, 1); return TRUE; }
BOOL SDXSound3DBuffer::GetConeOutsideVolume(LPLONG v) { *v = m_dwOutsideConeVolume; return TRUE; }
BOOL SDXSound3DBuffer::GetMaxDistance(LPD3DVALUE d) { *d = m_flMaxDistance; return TRUE; }
BOOL SDXSound3DBuffer::GetMinDistance(LPD3DVALUE d) { *d = m_flMinDistance; return TRUE; }
BOOL SDXSound3DBuffer::GetMode(LPDWORD m) { *m = 0; return TRUE; }
BOOL SDXSound3DBuffer::GetPosition(LPD3DVECTOR p) { *p = D3DVECTOR(m_Position.x, m_Position.y, m_Position.z); return TRUE; }
BOOL SDXSound3DBuffer::GetVelocity(LPD3DVECTOR v) { *v = D3DVECTOR(0, 0, 0); return TRUE; }
BOOL SDXSound3DBuffer::SetAllParameters(LPCDS3DBUFFER, DWORD) { return TRUE; }
BOOL SDXSound3DBuffer::SetConeAngles(DWORD in, DWORD out, DWORD) { m_dwInsideConeAngle = in; m_dwOutsideConeAngle = out; return TRUE; }
BOOL SDXSound3DBuffer::SetConeOrientation(D3DVALUE, D3DVALUE, D3DVALUE, DWORD) { return TRUE; }
BOOL SDXSound3DBuffer::SetConeOutsideVolume(LONG v, DWORD) { m_dwOutsideConeVolume = v; return TRUE; }

BOOL SDXSound3DBuffer::SetMaxDistance(D3DVALUE d, DWORD)
{
    m_flMaxDistance = d;
    Voice* v = V(m_pDxSndBuffer);
    if (v) { AudioLock l; v->maxDist = d; }
    return TRUE;
}

BOOL SDXSound3DBuffer::SetMinDistance(D3DVALUE d, DWORD)
{
    m_flMinDistance = d > 0 ? d : 0.001f;
    Voice* v = V(m_pDxSndBuffer);
    if (v) { AudioLock l; v->minDist = m_flMinDistance; }
    return TRUE;
}

BOOL SDXSound3DBuffer::SetMode(DWORD, DWORD) { return TRUE; }

BOOL SDXSound3DBuffer::SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
{
    m_Position = SndPt3D(x, y, z);
    Voice* v = V(m_pDxSndBuffer);
    if (v) { AudioLock l; v->x = x; v->y = y; v->z = z; }
    return TRUE;
}

BOOL SDXSound3DBuffer::SetVelocity(D3DVALUE, D3DVALUE, D3DVALUE, DWORD) { return TRUE; }

BOOL SDXSound3DBuffer::Duplicate(SDXSound3DBuffer* n)
{
    if (!SDXSoundBuffer::Duplicate(n)) return FALSE;
    n->m_flMinDistance = m_flMinDistance;
    n->m_flMaxDistance = m_flMaxDistance;
    n->m_dwInsideConeAngle = m_dwInsideConeAngle;
    n->m_dwOutsideConeAngle = m_dwOutsideConeAngle;
    n->m_dwOutsideConeVolume = m_dwOutsideConeVolume;
    return n->Get3DInterface();
}

// ------------------------------------------------------------ SDXSound3DListener
IMPLEMENT_SERIAL(SDXSound3DListener, SDXSoundBuffer, 1)

SDXSound3DListener::SDXSound3DListener() : m_p3DListener(NULL), m_lErrorCode(0), m_pEdit(NULL) {}
SDXSound3DListener::SDXSound3DListener(SDXSound* pSound) : m_p3DListener(NULL), m_lErrorCode(0), m_pEdit(NULL) { Create(pSound); }
SDXSound3DListener::~SDXSound3DListener() { Cleanup(); }

BOOL SDXSound3DListener::Create(SDXSound* pSound)
{
    m_pDxSnd = pSound;
    return Get3DInterface();
}

BOOL SDXSound3DListener::Get3DInterface()
{
    m_p3DListener = (LPDIRECTSOUND3DLISTENER)(void*)&g_listener;
    return m_pDxSnd && m_pDxSnd->Obj();
}

void SDXSound3DListener::Cleanup() { m_p3DListener = NULL; }
CString SDXSound3DListener::GetLastErrorString() { return m_sErrorMsg; }
void SDXSound3DListener::WriteString(const char*) {}
BOOL SDXSound3DListener::CommitDeferredSettings() { return TRUE; }
BOOL SDXSound3DListener::GetAllParameters(LPDS3DLISTENER) { return FALSE; }
BOOL SDXSound3DListener::GetDistanceFactor(LPD3DVALUE f) { *f = 1.0f; return TRUE; }
BOOL SDXSound3DListener::GetDopplerFactor(LPD3DVALUE f) { *f = 1.0f; return TRUE; }
BOOL SDXSound3DListener::GetOrientation(LPD3DVECTOR f, LPD3DVECTOR t)
{
    *f = D3DVECTOR(g_listener.fx, g_listener.fy, g_listener.fz);
    *t = D3DVECTOR(g_listener.tx, g_listener.ty, g_listener.tz);
    return TRUE;
}
BOOL SDXSound3DListener::GetPosition(LPD3DVECTOR p) { *p = D3DVECTOR(g_listener.x, g_listener.y, g_listener.z); return TRUE; }
BOOL SDXSound3DListener::GetRolloffFactor(LPD3DVALUE f) { *f = 1.0f; return TRUE; }
BOOL SDXSound3DListener::GetVelocity(LPD3DVECTOR v) { *v = D3DVECTOR(0, 0, 0); return TRUE; }
BOOL SDXSound3DListener::SetAllParameters(LPCDS3DLISTENER, DWORD) { return TRUE; }
BOOL SDXSound3DListener::SetDistanceFactor(D3DVALUE, DWORD) { return TRUE; }
BOOL SDXSound3DListener::SetDopplerFactor(D3DVALUE, DWORD) { return TRUE; }

BOOL SDXSound3DListener::SetOrientation(D3DVALUE xf, D3DVALUE yf, D3DVALUE zf, D3DVALUE xt, D3DVALUE yt, D3DVALUE zt, DWORD)
{
    AudioLock l;
    g_listener.fx = xf; g_listener.fy = yf; g_listener.fz = zf;
    g_listener.tx = xt; g_listener.ty = yt; g_listener.tz = zt;
    return TRUE;
}

BOOL SDXSound3DListener::SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
{
    AudioLock l;
    g_listener.x = x; g_listener.y = y; g_listener.z = z;
    m_Position = SndPt3D(x, y, z);
    return TRUE;
}

BOOL SDXSound3DListener::SetRolloffFactor(D3DVALUE, DWORD) { return TRUE; }
BOOL SDXSound3DListener::SetVelocity(D3DVALUE, D3DVALUE, D3DVALUE, DWORD) { return TRUE; }

// ---------------------------------------------------------------- SSoundEmitter
IMPLEMENT_SERIAL(SSoundEmitter, SResource, 1)

SSoundEmitter::SSoundEmitter()
{
    m_fMaxDistance = 0;
    m_fMinDistance = 0;
    m_iPriority = 0;
    m_iInterval = 0;
    m_iProbability = 0;
    m_iImplementation = 0;
    m_iStyle = 0;
    m_b3dSound = FALSE;
    m_iFrequency = 0;
    m_iPan = 0;
    m_fInsideConeAngle = 0;
    m_fOutsideConeAngle = 0;
    m_fOutsideConeVolume = 0;
}

SSoundEmitter::~SSoundEmitter() {}

void SSoundEmitter::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsStoring()) {
        ar << m_b3dSound << m_fInsideConeAngle << m_fOutsideConeAngle << m_fOutsideConeVolume << m_iFrequency << m_iPan
           << m_iImplementation << m_iInterval << m_iPriority << m_iProbability << m_iStyle << m_fMinDistance << m_fMaxDistance;
    } else {
        ar >> m_b3dSound >> m_fInsideConeAngle >> m_fOutsideConeAngle >> m_fOutsideConeVolume >> m_iFrequency >> m_iPan
           >> m_iImplementation >> m_iInterval >> m_iPriority >> m_iProbability >> m_iStyle >> m_fMinDistance >> m_fMaxDistance;
    }
    m_SoundList.Serialize(ar);
}

SResource* SSoundEmitter::GetWave() { return m_pAttachments->GetSize() > 0 ? (*m_pAttachments)[0] : NULL; }
int SSoundEmitter::Apply(SResourceVisitor* rv) { return rv->ApplyToSoundEmitter(this); }
void SSoundEmitter::LoadResources(CString& pathPrefix, void*) { m_strPathPrefix = pathPrefix; }
void SSoundEmitter::FreeResources() {}

CString SSoundEmitter::GetSoundFilePath(int i)
{
    if (i < 0 || i > m_SoundList.GetUpperBound()) {
        TRACE("SSoundEmitter::GetSoundFilePath: bad index\n");
        return CString();
    }
    return m_SoundList[i];
}

SSoundEmitter& SSoundEmitter::operator=(const SSoundEmitter& o)
{
    m_fMaxDistance = o.m_fMaxDistance;
    m_fMinDistance = o.m_fMinDistance;
    m_strPathPrefix = o.m_strPathPrefix;
    m_iPriority = o.m_iPriority;
    m_iInterval = o.m_iInterval;
    m_iProbability = o.m_iProbability;
    m_iImplementation = o.m_iImplementation;
    m_iStyle = o.m_iStyle;
    m_SoundList.RemoveAll();
    for (int i = 0; i < o.m_SoundList.GetSize(); i++) m_SoundList.Add(o.m_SoundList[i]);
    m_b3dSound = o.m_b3dSound;
    m_iFrequency = o.m_iFrequency;
    m_iPan = o.m_iPan;
    m_fInsideConeAngle = o.m_fInsideConeAngle;
    m_fOutsideConeAngle = o.m_fOutsideConeAngle;
    m_fOutsideConeVolume = o.m_fOutsideConeVolume;
    return *this;
}

// -------------------------------------------------------------------- PlaySound
// Win32 PlaySound for the title-screen music: one asynchronous sound at a
// time; NULL stops it.
static Voice* g_playSoundVoice = NULL;

BOOL PlaySound(const char* name, HMODULE, DWORD flags)
{
    if (!g_audioOpen) g_audioOpen = plat::audio_open(kOutRate, Mix, NULL);
    if (g_playSoundVoice) {
        RemoveVoice(g_playSoundVoice);
        ReleasePcm(g_playSoundVoice->pcm);
        delete g_playSoundVoice;
        g_playSoundVoice = NULL;
    }
    if (!name || !g_audioOpen) return TRUE;
    SWave w;
    if (!w.Load(CString(name))) return FALSE;
    WAVEFORMATEX* wf;
    w.GetFormat(&wf);
    BYTE* data = (BYTE*)malloc(w.GetDataLength() ? w.GetDataLength() : 1);
    w.Read(data, w.GetDataLength(), 0, 0);
    Voice* v = new Voice;
    v->pcm = MakePcm(*wf, data, w.GetDataLength());
    free(data);
    v->looping = (flags & SND_LOOP) != 0;
    v->playing = true;
    g_playSoundVoice = v;
    AddVoice(v);
    if (!(flags & SND_ASYNC)) {
        while (true) {
            bool playing;
            { AudioLock l; playing = v->playing; }
            if (!playing) break;
            plat::sleep_ms(10);
        }
    }
    return TRUE;
}

BOOL sndPlaySound(const char* name, UINT flags) { return PlaySound(name, NULL, flags | SND_FILENAME); }
