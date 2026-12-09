// DirectX 6 type names used by the original headers. COM interfaces are
// opaque: the rebuilt engine never calls DirectX; these names only keep the
// original declarations compiling. Structures that the game fills in or
// reads keep their Win32 field names.
#pragma once
#include "wintypes.h"

#define DECLARE_COM(n) struct n; typedef n* LP##n
struct IUnknown { virtual ~IUnknown() {} };
typedef IUnknown* LPUNKNOWN;
DECLARE_COM(DIRECTDRAW);
DECLARE_COM(DIRECTDRAW4);
DECLARE_COM(DIRECTDRAWSURFACE);
DECLARE_COM(DIRECTDRAWSURFACE4);
DECLARE_COM(DIRECTDRAWPALETTE);
DECLARE_COM(DIRECTDRAWCLIPPER);
DECLARE_COM(DIRECT3D2);
DECLARE_COM(DIRECT3D3);
DECLARE_COM(DIRECT3DDEVICE2);
DECLARE_COM(DIRECT3DDEVICE3);
DECLARE_COM(DIRECT3DVIEWPORT2);
DECLARE_COM(DIRECT3DVIEWPORT3);
DECLARE_COM(DIRECT3DTEXTURE2);
DECLARE_COM(DIRECT3DMATERIAL2);
DECLARE_COM(DIRECT3DMATERIAL3);
DECLARE_COM(DIRECT3DLIGHT);
DECLARE_COM(DIRECTSOUND);
DECLARE_COM(DIRECTSOUNDBUFFER);
DECLARE_COM(DIRECTSOUND3DBUFFER);
DECLARE_COM(DIRECTSOUND3DLISTENER);
DECLARE_COM(DIRECTINPUT);
DECLARE_COM(DIRECTINPUTDEVICE);
DECLARE_COM(DIRECTINPUTDEVICE2);
DECLARE_COM(DIRECTINPUTEFFECT);
typedef LPDIRECTSOUND3DBUFFER LPDS3DBUFFER;
typedef LPDIRECTSOUND3DLISTENER LPDS3DLISTENER;
typedef LPDIRECTDRAW4 LPDDRAW;
typedef LPDIRECTDRAWSURFACE4 LPDDSURF;

typedef float D3DVALUE;
typedef D3DVALUE* LPD3DVALUE;
typedef DWORD D3DCOLOR;
typedef DWORD D3DTEXTUREHANDLE;
typedef DWORD D3DMATERIALHANDLE;
#define D3DVAL(v) ((float)(v))
enum { D3DCOLOR_MONO = 1, D3DCOLOR_RGB = 2 };
#define D3DRGB(r, g, b) (0xff000000L | (((long)((r) * 255)) << 16) | (((long)((g) * 255)) << 8) | (long)((b) * 255))
#define D3DRGBA(r, g, b, a) ((((long)((a) * 255)) << 24) | (((long)((r) * 255)) << 16) | (((long)((g) * 255)) << 8) | (long)((b) * 255))

struct D3DVECTOR {
    union { D3DVALUE x; D3DVALUE dvX; };
    union { D3DVALUE y; D3DVALUE dvY; };
    union { D3DVALUE z; D3DVALUE dvZ; };
    D3DVECTOR() {}
    D3DVECTOR(D3DVALUE a, D3DVALUE b, D3DVALUE c) : x(a), y(b), z(c) {}
    D3DVECTOR(const D3DVALUE f[3]) : x(f[0]), y(f[1]), z(f[2]) {}
    D3DVALUE& operator[](int i) { return (&x)[i]; }
    const D3DVALUE& operator[](int i) const { return (&x)[i]; }
    D3DVECTOR& operator+=(const D3DVECTOR& v) { x += v.x; y += v.y; z += v.z; return *this; }
    D3DVECTOR& operator-=(const D3DVECTOR& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
    D3DVECTOR& operator*=(const D3DVECTOR& v) { x *= v.x; y *= v.y; z *= v.z; return *this; }
    D3DVECTOR& operator/=(const D3DVECTOR& v) { x /= v.x; y /= v.y; z /= v.z; return *this; }
    D3DVECTOR& operator*=(D3DVALUE s) { x *= s; y *= s; z *= s; return *this; }
    D3DVECTOR& operator/=(D3DVALUE s) { x /= s; y /= s; z /= s; return *this; }
};
typedef D3DVECTOR* LPD3DVECTOR;
inline D3DVECTOR operator+(const D3DVECTOR& v) { return v; }
inline D3DVECTOR operator-(const D3DVECTOR& v) { return D3DVECTOR(-v.x, -v.y, -v.z); }
inline D3DVECTOR operator+(const D3DVECTOR& a, const D3DVECTOR& b) { return D3DVECTOR(a.x + b.x, a.y + b.y, a.z + b.z); }
inline D3DVECTOR operator-(const D3DVECTOR& a, const D3DVECTOR& b) { return D3DVECTOR(a.x - b.x, a.y - b.y, a.z - b.z); }
inline D3DVECTOR operator*(const D3DVECTOR& a, const D3DVECTOR& b) { return D3DVECTOR(a.x * b.x, a.y * b.y, a.z * b.z); }
inline D3DVECTOR operator/(const D3DVECTOR& a, const D3DVECTOR& b) { return D3DVECTOR(a.x / b.x, a.y / b.y, a.z / b.z); }
inline D3DVECTOR operator*(const D3DVECTOR& a, D3DVALUE s) { return D3DVECTOR(a.x * s, a.y * s, a.z * s); }
inline D3DVECTOR operator*(D3DVALUE s, const D3DVECTOR& a) { return D3DVECTOR(a.x * s, a.y * s, a.z * s); }
inline D3DVECTOR operator/(const D3DVECTOR& a, D3DVALUE s) { return D3DVECTOR(a.x / s, a.y / s, a.z / s); }
inline int operator==(const D3DVECTOR& a, const D3DVECTOR& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
inline int operator!=(const D3DVECTOR& a, const D3DVECTOR& b) { return !(a == b); }
inline D3DVALUE SquareMagnitude(const D3DVECTOR& v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
inline D3DVALUE Magnitude(const D3DVECTOR& v) { return (D3DVALUE)sqrt(SquareMagnitude(v)); }
inline D3DVECTOR Normalize(const D3DVECTOR& v) { return v / Magnitude(v); }
inline D3DVALUE DotProduct(const D3DVECTOR& a, const D3DVECTOR& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3DVECTOR CrossProduct(const D3DVECTOR& a, const D3DVECTOR& b) {
    return D3DVECTOR(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
inline D3DVALUE Min(const D3DVECTOR& v) { D3DVALUE r = v.x; if (v.y < r) r = v.y; if (v.z < r) r = v.z; return r; }
inline D3DVALUE Max(const D3DVECTOR& v) { D3DVALUE r = v.x; if (v.y > r) r = v.y; if (v.z > r) r = v.z; return r; }

struct D3DMATRIX {
    D3DVALUE _11, _12, _13, _14, _21, _22, _23, _24, _31, _32, _33, _34, _41, _42, _43, _44;
    D3DVALUE& operator()(int r, int c) { return (&_11)[r * 4 + c]; }
    const D3DVALUE& operator()(int r, int c) const { return (&_11)[r * 4 + c]; }
};
typedef D3DMATRIX* LPD3DMATRIX;
struct D3DLVERTEX { D3DVALUE x, y, z; DWORD dwReserved; D3DCOLOR color, specular; D3DVALUE tu, tv; };
struct D3DTLVERTEX { D3DVALUE sx, sy, sz, rhw; D3DCOLOR color, specular; D3DVALUE tu, tv; };
struct D3DVIEWPORT2 { DWORD dwSize, dwX, dwY, dwWidth, dwHeight; D3DVALUE dvClipX, dvClipY, dvClipWidth, dvClipHeight, dvMinZ, dvMaxZ; };
typedef D3DVIEWPORT2* LPD3DVIEWPORT2;
struct D3DMATERIAL { DWORD dwSize; float diffuse[4], ambient[4], specular[4], emissive[4]; float power; DWORD hTexture; DWORD dwRampSize; };
struct D3DLIGHT { DWORD dwSize; DWORD dltType; float color[4]; D3DVECTOR pos, dir; float range, falloff, a0, a1, a2, theta, phi; };
typedef D3DLIGHT D3DLIGHT2;
struct D3DDEVICEDESC { DWORD dwSize, dwFlags, dcmColorModel, dwDevCaps; DWORD dwDeviceRenderBitDepth, dwDeviceZBufferBitDepth; DWORD reserved[60]; };
typedef D3DDEVICEDESC* LPD3DDEVICEDESC;
typedef D3DDEVICEDESC D3DDEVDESC;
typedef D3DDEVICEDESC* LPD3DDEVDESC;
#define D3DDD_COLORMODEL 1
#define D3DDD_DEVCAPS 2
#define D3D_OK 0
#define D3DRENDERSTATE_TEXTUREHANDLE 1
#define D3DLIGHTSTATE_MATERIAL 1

struct DDCOLORKEY { DWORD dwColorSpaceLowValue, dwColorSpaceHighValue; };
struct DDPIXELFORMAT {
    DWORD dwSize, dwFlags, dwFourCC;
    union { DWORD dwRGBBitCount; DWORD dwZBufferBitDepth; DWORD dwAlphaBitDepth; };
    union { DWORD dwRBitMask; DWORD dwStencilBitDepth; };
    union { DWORD dwGBitMask; DWORD dwZBitMask; };
    union { DWORD dwBBitMask; DWORD dwStencilBitMask; };
    union { DWORD dwRGBAlphaBitMask; DWORD dwRGBZBitMask; };
};
typedef DDPIXELFORMAT* LPDDPIXELFORMAT;
struct DDSCAPS2 { DWORD dwCaps, dwCaps2, dwCaps3, dwCaps4; };
typedef DDSCAPS2 DDSCAPS;
struct DDSURFACEDESC2 {
    DWORD dwSize, dwFlags, dwHeight, dwWidth;
    union { LONG lPitch; DWORD dwLinearSize; };
    DWORD dwBackBufferCount;
    union { DWORD dwMipMapCount; DWORD dwRefreshRate; };
    DWORD dwAlphaBitDepth, dwReserved;
    void* lpSurface;
    DDCOLORKEY ddckCKDestOverlay, ddckCKDestBlt, ddckCKSrcOverlay, ddckCKSrcBlt;
    DDPIXELFORMAT ddpfPixelFormat;
    DDSCAPS2 ddsCaps;
    DWORD dwTextureStage;
};
typedef DDSURFACEDESC2* LPDDSURFACEDESC2;
typedef DDSURFACEDESC2 DDSURFDESC;
typedef DDSURFACEDESC2* LPDDSURFDESC;
typedef DDSURFACEDESC2 DDSURFACEDESC;
struct DDCAPS { DWORD dwSize, dwCaps, dwCaps2, dwCKeyCaps, dwFXCaps, dwFXAlphaCaps, dwPalCaps, dwSVCaps; DWORD dwVidMemTotal, dwVidMemFree; DWORD reserved[64]; DDSCAPS2 ddsCaps; };
typedef DDCAPS* LPDDCAPS;
struct DDBLTFX { DWORD dwSize, dwDDFX, dwROP, dwDDROP, dwRotationAngle, dwZBufferOpCode, dwZBufferLow, dwZBufferHigh, dwZBufferBaseDest, dwZDestConstBitDepth; DWORD dwFillColor; DDCOLORKEY ddckDestColorkey, ddckSrcColorkey; };
struct DDDEVICEIDENTIFIER { char szDriver[512]; char szDescription[512]; LONGLONG liDriverVersion; DWORD dwVendorId, dwDeviceId, dwSubSysId, dwRevision; GUID guidDeviceIdentifier; };
#define DD_OK 0
#define DS_OK 0
#define DI_OK 0
#define DDERR_GENERIC E_FAIL
#define DDERR_SURFACELOST ((HRESULT)0x887601C2)
#define DDERR_WASSTILLDRAWING ((HRESULT)0x8876021C)
#define DDERR_NOEXCLUSIVEMODE ((HRESULT)0x887600E1)
#define DDERR_WRONGMODE ((HRESULT)0x8876024B)
#define DDERR_NOTPALETTIZED ((HRESULT)0x887600F5)
#define DDERR_INVALIDPARAMS E_INVALIDARG
#define DDERR_INVALIDOBJECT ((HRESULT)0x88760082)
#define DDERR_EXCLUSIVEMODEALREADYSET ((HRESULT)0x88760245)
#define DDSD_CAPS 0x1
#define DDSD_HEIGHT 0x2
#define DDSD_WIDTH 0x4
#define DDSD_PITCH 0x8
#define DDSD_PIXELFORMAT 0x1000
#define DDSD_CKSRCBLT 0x10000
#define DDSCAPS_BACKBUFFER 0x4
#define DDSCAPS_COMPLEX 0x8
#define DDSCAPS_FLIP 0x10
#define DDSCAPS_OFFSCREENPLAIN 0x40
#define DDSCAPS_PRIMARYSURFACE 0x200
#define DDSCAPS_SYSTEMMEMORY 0x800
#define DDSCAPS_TEXTURE 0x1000
#define DDSCAPS_3DDEVICE 0x2000
#define DDSCAPS_VIDEOMEMORY 0x4000
#define DDSCAPS_ZBUFFER 0x20000
#define DDSCAPS_MIPMAP 0x400000
#define DDCAPS_3D 0x1
#define DDCAPS_BLTDEPTHFILL 0x40000000
#define DDCAPS_COLORKEY 0x400000
#define DDCAPS2_CANRENDERWINDOWED 0x80000
#define DDLOCK_WAIT 0x1
#define DDLOCK_SURFACEMEMORYPTR 0
#define DDLOCK_READONLY 0x10
#define DDLOCK_WRITEONLY 0x20
#define DDBLT_COLORFILL 0x400
#define DDBLT_KEYSRC 0x8000
#define DDBLT_WAIT 0x1000000
#define DDBLT_DDFX 0x800
#define DDBLTFAST_NOCOLORKEY 0
#define DDBLTFAST_SRCCOLORKEY 1
#define DDBLTFAST_WAIT 0x10
#define DDBLTFX_MIRRORLEFTRIGHT 0x2
#define DDBLTFX_MIRRORUPDOWN 0x4
#define DDCKEY_SRCBLT 0x8
#define DDPF_RGB 0x40
#define DDPF_PALETTEINDEXED8 0x20
#define DDPF_ALPHAPIXELS 0x1
#define DDBD_8 0x800
#define DDBD_16 0x400
#define DDBD_24 0x200
#define DDBD_32 0x100
#define DDSCL_NORMAL 0x8
#define DDSCL_FULLSCREEN 0x1
#define DDSCL_EXCLUSIVE 0x10
#define DDPCAPS_8BIT 0x4
#define DDPCAPS_ALLOW256 0x40
#define DDENUMRET_OK 1
#define DDENUMRET_CANCEL 0
#define DDCREATE_EMULATIONONLY ((GUID*)(intptr_t)2)
typedef DDSCAPS2 DDOBJCAPS;
static const GUID GUID_NULL = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
DEFINE_GUID(IID_IDirectDraw4, 0x9c59509a, 0x39bd, 0x11d1, 0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5);
DEFINE_GUID(IID_IDirect3D3, 0xbb223240, 0xe72b, 0x11d0, 0xa9, 0xb4, 0x00, 0xaa, 0x00, 0xc0, 0x99, 0x3e);
DEFINE_GUID(IID_IDirect3DNullDevice, 0x8767df22, 0xbacc, 0x11d1, 0x89, 0x69, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8);
DEFINE_GUID(IID_IDirect3DHALDevice, 0x84e63de0, 0x46aa, 0x11cf, 0x81, 0x6f, 0x00, 0x00, 0xc0, 0x20, 0x15, 0x6e);
DEFINE_GUID(IID_IDirect3DRGBDevice, 0xa4665c60, 0x2673, 0x11cf, 0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56);
HRESULT DirectDrawCreate(GUID*, LPDIRECTDRAW*, IUnknown*);

// DirectSound
struct DSBUFFERDESC { DWORD dwSize, dwFlags, dwBufferBytes, dwReserved; LPWAVEFORMATEX lpwfxFormat; GUID guid3DAlgorithm; };
typedef DSBUFFERDESC* LPDSBUFFERDESC;
struct DSBCAPS { DWORD dwSize, dwFlags, dwBufferBytes, dwUnlockTransferRate, dwPlayCpuOverhead; };
typedef DSBCAPS* LPDSBCAPS;
struct DSCAPS { DWORD dwSize, dwFlags; DWORD reserved[24]; };
typedef DSCAPS* LPDSCAPS;
struct DS3DBUFFER { DWORD dwSize; D3DVECTOR vPosition, vVelocity; DWORD dwInsideConeAngle, dwOutsideConeAngle; D3DVECTOR vConeOrientation; LONG lConeOutsideVolume; D3DVALUE flMinDistance, flMaxDistance; DWORD dwMode; };
struct DS3DLISTENER { DWORD dwSize; D3DVECTOR vPosition, vVelocity, vOrientFront, vOrientTop; D3DVALUE flDistanceFactor, flRolloffFactor, flDopplerFactor; };
#define DSBCAPS_PRIMARYBUFFER 0x1
#define DSBCAPS_STATIC 0x2
#define DSBCAPS_LOCHARDWARE 0x4
#define DSBCAPS_LOCSOFTWARE 0x8
#define DSBCAPS_CTRL3D 0x10
#define DSBCAPS_CTRLFREQUENCY 0x20
#define DSBCAPS_CTRLPAN 0x40
#define DSBCAPS_CTRLVOLUME 0x80
#define DSBCAPS_CTRLDEFAULT 0xE0
#define DSBCAPS_CTRLPOSITIONNOTIFY 0x100
#define DSBCAPS_STICKYFOCUS 0x4000
#define DSBCAPS_GLOBALFOCUS 0x8000
#define DSBCAPS_GETCURRENTPOSITION2 0x10000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x20000
#define DSBPLAY_LOOPING 0x1
#define DSBSTATUS_PLAYING 0x1
#define DSBSTATUS_BUFFERLOST 0x2
#define DSBSTATUS_LOOPING 0x4
#define DSBVOLUME_MIN (-10000)
#define DSBVOLUME_MAX 0
#define DSBPAN_LEFT (-10000)
#define DSBPAN_RIGHT 10000
#define DSBPAN_CENTER 0
#define DS3D_IMMEDIATE 0
#define DS3D_DEFERRED 1
#define DS3DMODE_NORMAL 0
#define DS3DMODE_HEADRELATIVE 1
#define DS3DMODE_DISABLE 2
#define DSSCL_NORMAL 1
#define DSSCL_PRIORITY 2
#define DSSCL_EXCLUSIVE 3
#define DSCAPS_PRIMARYMONO 0x1
#define DSCAPS_PRIMARYSTEREO 0x2
#define DSCAPS_PRIMARY8BIT 0x4
#define DSCAPS_PRIMARY16BIT 0x8
#define DSCAPS_CONTINUOUSRATE 0x10
#define DSCAPS_EMULDRIVER 0x20
#define DSCAPS_CERTIFIED 0x40
#define DSCAPS_SECONDARYMONO 0x100
#define DSCAPS_SECONDARYSTEREO 0x200
#define DSCAPS_SECONDARY8BIT 0x400
#define DSCAPS_SECONDARY16BIT 0x800
#define DSERR_BUFFERLOST ((HRESULT)0x88780096)

// DirectInput
struct DIDEVICEOBJECTDATA { DWORD dwOfs, dwData, dwTimeStamp, dwSequence; };
typedef DIDEVICEOBJECTDATA* LPDIDEVICEOBJECTDATA;
struct DIMOUSESTATE { LONG lX, lY, lZ; BYTE rgbButtons[4]; };
struct DIJOYSTATE { LONG lX, lY, lZ, lRx, lRy, lRz; LONG rglSlider[2]; DWORD rgdwPOV[4]; BYTE rgbButtons[32]; };
struct DIDEVICEINSTANCE { DWORD dwSize; GUID guidInstance, guidProduct; DWORD dwDevType; char tszInstanceName[260]; char tszProductName[260]; GUID guidFFDriver; WORD wUsagePage, wUsage; };
typedef DIDEVICEINSTANCE* LPDIDEVICEINSTANCE;
typedef const DIDEVICEINSTANCE* LPCDIDEVICEINSTANCE;
struct DIENVELOPE { DWORD dwSize, dwAttackLevel, dwAttackTime, dwFadeLevel, dwFadeTime; };
struct DICONSTANTFORCE { LONG lMagnitude; };
struct DIPERIODIC { DWORD dwMagnitude; LONG lOffset; DWORD dwPhase, dwPeriod; };
struct DIEFFECT { DWORD dwSize, dwFlags, dwDuration, dwSamplePeriod, dwGain, dwTriggerButton, dwTriggerRepeatInterval, cAxes; LPDWORD rgdwAxes; LPLONG rglDirection; DIENVELOPE* lpEnvelope; DWORD cbTypeSpecificParams; LPVOID lpvTypeSpecificParams; };
struct DIEFFECTINFO { DWORD dwSize; GUID guid; DWORD dwEffType, dwStaticParams, dwDynamicParams; char tszName[260]; };
#define DIMOFS_X 0
#define DIMOFS_Y 4
#define DIMOFS_Z 8
#define DIMOFS_BUTTON0 12
#define DIMOFS_BUTTON1 13
#define DIMOFS_BUTTON2 14
#define DIMOFS_BUTTON3 15
#define DISCL_EXCLUSIVE 1
#define DISCL_NONEXCLUSIVE 2
#define DISCL_FOREGROUND 4
#define DISCL_BACKGROUND 8
#define DIPH_DEVICE 0
#define DIPH_BYOFFSET 1

#define DIK_ESCAPE 0x01
#define DIK_1 0x02
#define DIK_2 0x03
#define DIK_3 0x04
#define DIK_4 0x05
#define DIK_5 0x06
#define DIK_6 0x07
#define DIK_7 0x08
#define DIK_8 0x09
#define DIK_9 0x0A
#define DIK_0 0x0B
#define DIK_MINUS 0x0C
#define DIK_EQUALS 0x0D
#define DIK_BACK 0x0E
#define DIK_TAB 0x0F
#define DIK_Q 0x10
#define DIK_W 0x11
#define DIK_E 0x12
#define DIK_R 0x13
#define DIK_T 0x14
#define DIK_Y 0x15
#define DIK_U 0x16
#define DIK_I 0x17
#define DIK_O 0x18
#define DIK_P 0x19
#define DIK_LBRACKET 0x1A
#define DIK_RBRACKET 0x1B
#define DIK_RETURN 0x1C
#define DIK_LCONTROL 0x1D
#define DIK_A 0x1E
#define DIK_S 0x1F
#define DIK_D 0x20
#define DIK_F 0x21
#define DIK_G 0x22
#define DIK_H 0x23
#define DIK_J 0x24
#define DIK_K 0x25
#define DIK_L 0x26
#define DIK_SEMICOLON 0x27
#define DIK_APOSTROPHE 0x28
#define DIK_GRAVE 0x29
#define DIK_LSHIFT 0x2A
#define DIK_BACKSLASH 0x2B
#define DIK_Z 0x2C
#define DIK_X 0x2D
#define DIK_C 0x2E
#define DIK_V 0x2F
#define DIK_B 0x30
#define DIK_N 0x31
#define DIK_M 0x32
#define DIK_COMMA 0x33
#define DIK_PERIOD 0x34
#define DIK_SLASH 0x35
#define DIK_RSHIFT 0x36
#define DIK_MULTIPLY 0x37
#define DIK_LMENU 0x38
#define DIK_SPACE 0x39
#define DIK_CAPITAL 0x3A
#define DIK_F1 0x3B
#define DIK_F2 0x3C
#define DIK_F3 0x3D
#define DIK_F4 0x3E
#define DIK_F5 0x3F
#define DIK_F6 0x40
#define DIK_F7 0x41
#define DIK_F8 0x42
#define DIK_F9 0x43
#define DIK_F10 0x44
#define DIK_NUMLOCK 0x45
#define DIK_SCROLL 0x46
#define DIK_NUMPAD7 0x47
#define DIK_NUMPAD8 0x48
#define DIK_NUMPAD9 0x49
#define DIK_SUBTRACT 0x4A
#define DIK_NUMPAD4 0x4B
#define DIK_NUMPAD5 0x4C
#define DIK_NUMPAD6 0x4D
#define DIK_ADD 0x4E
#define DIK_NUMPAD1 0x4F
#define DIK_NUMPAD2 0x50
#define DIK_NUMPAD3 0x51
#define DIK_NUMPAD0 0x52
#define DIK_DECIMAL 0x53
#define DIK_F11 0x57
#define DIK_F12 0x58
#define DIK_F13 0x64
#define DIK_F14 0x65
#define DIK_F15 0x66
#define DIK_KANA 0x70
#define DIK_CONVERT 0x79
#define DIK_NOCONVERT 0x7B
#define DIK_YEN 0x7D
#define DIK_NUMPADEQUALS 0x8D
#define DIK_CIRCUMFLEX 0x90
#define DIK_AT 0x91
#define DIK_COLON 0x92
#define DIK_UNDERLINE 0x93
#define DIK_KANJI 0x94
#define DIK_STOP 0x95
#define DIK_AX 0x96
#define DIK_UNLABELED 0x97
#define DIK_NUMPADENTER 0x9C
#define DIK_RCONTROL 0x9D
#define DIK_NUMPADCOMMA 0xB3
#define DIK_DIVIDE 0xB5
#define DIK_SYSRQ 0xB7
#define DIK_RMENU 0xB8
#define DIK_HOME 0xC7
#define DIK_UP 0xC8
#define DIK_PRIOR 0xC9
#define DIK_LEFT 0xCB
#define DIK_RIGHT 0xCD
#define DIK_END 0xCF
#define DIK_DOWN 0xD0
#define DIK_NEXT 0xD1
#define DIK_INSERT 0xD2
#define DIK_DELETE 0xD3
#define DIK_LWIN 0xDB
#define DIK_RWIN 0xDC
#define DIK_APPS 0xDD
#define DIK_BACKSPACE DIK_BACK
#define DIK_NUMPADSTAR DIK_MULTIPLY
#define DIK_LALT DIK_LMENU
#define DIK_CAPSLOCK DIK_CAPITAL
#define DIK_NUMPADMINUS DIK_SUBTRACT
#define DIK_NUMPADPLUS DIK_ADD
#define DIK_NUMPADPERIOD DIK_DECIMAL
#define DIK_NUMPADSLASH DIK_DIVIDE
#define DIK_RALT DIK_RMENU
#define DIK_UPARROW DIK_UP
#define DIK_PGUP DIK_PRIOR
#define DIK_LEFTARROW DIK_LEFT
#define DIK_RIGHTARROW DIK_RIGHT
#define DIK_DOWNARROW DIK_DOWN
#define DIK_PGDN DIK_NEXT

// dsetup.h
#define DSETUPERR_SUCCESS 0
INT DirectXSetupGetVersion(DWORD* ver, DWORD* rev);
typedef const WAVEFORMATEX* LPCWAVEFORMATEX;
typedef const DS3DBUFFER* LPCDS3DBUFFER;
typedef const DS3DLISTENER* LPCDS3DLISTENER;
typedef void* HMMIO;
#define RGBA_GETALPHA(rgb) ((D3DCOLOR)(rgb) >> 24)
#define RGBA_GETRED(rgb) (((rgb) >> 16) & 0xff)
#define RGBA_GETGREEN(rgb) (((rgb) >> 8) & 0xff)
#define RGBA_GETBLUE(rgb) ((rgb) & 0xff)
#define RGB_GETRED(rgb) (((rgb) >> 16) & 0xff)
#define RGB_GETGREEN(rgb) (((rgb) >> 8) & 0xff)
#define RGB_GETBLUE(rgb) ((rgb) & 0xff)
#define RGB_MAKE(r, g, b) ((D3DCOLOR)(((r) << 16) | ((g) << 8) | (b)))
#define RGBA_MAKE(r, g, b, a) ((D3DCOLOR)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))

// ---- Concrete stand-ins for the DirectDraw objects the game touches directly.
// DirectDraw itself: every query succeeds.
struct DIRECTDRAW4 {
    HRESULT TestCooperativeLevel() { return DD_OK; }
    HRESULT RestoreAllSurfaces() { return DD_OK; }
    HRESULT FlipToGDISurface() { return DD_OK; }
    HRESULT GetCaps(DDCAPS* hw, DDCAPS* hel) {
        if (hw) { hw->dwCaps = DDCAPS_3D | DDCAPS_COLORKEY | DDCAPS_BLTDEPTHFILL; hw->dwCaps2 = DDCAPS2_CANRENDERWINDOWED; }
        if (hel) { hel->dwCaps = hw ? hw->dwCaps : 0; hel->dwCaps2 = DDCAPS2_CANRENDERWINDOWED; }
        return DD_OK;
    }
    ULONG Release() { return 0; }
};
// A surface is a 32-bit XRGB8888 pixel buffer (pitch in bytes = width * 4).
struct DIRECTDRAWSURFACE4 {
    int width, height;
    uint32_t* pixels;
    DIRECTDRAWSURFACE4() : width(0), height(0), pixels(NULL) {}
    HRESULT Lock(RECT* r, DDSURFACEDESC2* d, DWORD, HANDLE) {
        if (!d || !pixels) return DDERR_INVALIDPARAMS;
        d->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
        d->dwWidth = width; d->dwHeight = height; d->lPitch = width * 4;
        d->lpSurface = r ? (void*)(pixels + r->top * width + r->left) : (void*)pixels;
        memset(&d->ddpfPixelFormat, 0, sizeof(d->ddpfPixelFormat));
        d->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
        d->ddpfPixelFormat.dwFlags = DDPF_RGB;
        d->ddpfPixelFormat.dwRGBBitCount = 32;
        d->ddpfPixelFormat.dwRBitMask = 0x00FF0000;
        d->ddpfPixelFormat.dwGBitMask = 0x0000FF00;
        d->ddpfPixelFormat.dwBBitMask = 0x000000FF;
        return DD_OK;
    }
    HRESULT Unlock(RECT*) { return DD_OK; }
    HRESULT IsLost() { return DD_OK; }
    HRESULT Restore() { return DD_OK; }
    ULONG Release() { return 0; }
};
struct DIRECTDRAWPALETTE {
    PALETTEENTRY entries[256];
    DIRECTDRAWPALETTE() { memset(entries, 0, sizeof(entries)); }
    HRESULT GetEntries(DWORD, DWORD start, DWORD n, PALETTEENTRY* p) { memcpy(p, entries + start, n * sizeof(PALETTEENTRY)); return DD_OK; }
    HRESULT SetEntries(DWORD, DWORD start, DWORD n, const PALETTEENTRY* p) { memcpy(entries + start, p, n * sizeof(PALETTEENTRY)); return DD_OK; }
    ULONG Release() { return 0; }
};
