// SDXDrawDrivers: the DirectDraw/Direct3D driver enumeration the original
// used to pick a 3D card. The port has a single "driver" (its own renderer)
// with one hardware device and the 640x480 modes the game supports.
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>
#include <afxtempl.h>
#include <afxcmn.h>

#include "SDXDraw.h"
#include "SDXDrawDrivers.h"
#undef min
#undef max

IMPLEMENT_DYNAMIC(SDXDrawDrivers, CObject)

SDXModeInfo::SDXModeInfo() { Init(); }
SDXModeInfo::~SDXModeInfo() {}
BOOL SDXModeInfo::Init() { m_dwListPos = 0; memset(&m_ddsd, 0, sizeof(m_ddsd)); return TRUE; }
BOOL SDXModeInfo::CleanUp() { return TRUE; }

SDXDeviceInfo::SDXDeviceInfo() { m_pModes = new SDXModeInfoList; Init(); }
SDXDeviceInfo::~SDXDeviceInfo() { CleanUp(); delete m_pModes; }
BOOL SDXDeviceInfo::Init()
{
    m_dwListPos = 0;
    m_bIsHardware = TRUE;
    memset(&m_GUID, 0, sizeof(m_GUID));
    m_pGUID = NULL;
    memset(&m_d3ddd, 0, sizeof(m_d3ddd));
    return TRUE;
}
BOOL SDXDeviceInfo::CleanUp() { while (!m_pModes->IsEmpty()) delete m_pModes->RemoveHead(); return TRUE; }

SDXDriverInfo::SDXDriverInfo() { m_pDevices = new SDXDeviceInfoList; Init(); }
SDXDriverInfo::~SDXDriverInfo() { CleanUp(); delete m_pDevices; }
BOOL SDXDriverInfo::Init()
{
    m_dwListPos = 0;
    memset(&m_GUID, 0, sizeof(m_GUID));
    m_pGUID = NULL;
    memset(&m_ddCaps, 0, sizeof(m_ddCaps));
    m_dwSurfaceMem = 64 * 1024 * 1024;
    m_dwTextureMem = 64 * 1024 * 1024;
    m_dwZBufferMem = 64 * 1024 * 1024;
    return TRUE;
}
BOOL SDXDriverInfo::CleanUp() { while (!m_pDevices->IsEmpty()) delete m_pDevices->RemoveHead(); return TRUE; }

SDXDrawDrivers::SDXDrawDrivers()
{
    m_pDrivers = new SDXDriverInfoList;
    m_psdxdriCurrent = NULL;
    m_psdxdviCurrent = NULL;
    m_psdxmiCurrent = NULL;
}

SDXDrawDrivers::~SDXDrawDrivers()
{
    CleanUp();
    delete m_pDrivers;
}

BOOL SDXDrawDrivers::Init()
{
    CleanUp();
    SDXDriverInfo* drv = new SDXDriverInfo;
    drv->m_szName = "Primary Display Driver";
    drv->m_szDesc = "Display";
    SDXDeviceInfo* dev = new SDXDeviceInfo;
    dev->m_szName = "Direct3D HAL";
    dev->m_bIsHardware = TRUE;
    static const int bpp[] = {16, 32};
    for (int i = 0; i < 2; i++) {
        SDXModeInfo* m = new SDXModeInfo;
        m->m_ddsd.dwWidth = 640;
        m->m_ddsd.dwHeight = 480;
        m->m_ddsd.ddpfPixelFormat.dwRGBBitCount = bpp[i];
        m->m_szDesc.Format("640 x 480 x %d", bpp[i]);
        m->m_dwListPos = i;
        dev->m_pModes->AddTail(m);
    }
    drv->m_pDevices->AddTail(dev);
    m_pDrivers->AddTail(drv);
    m_psdxdriCurrent = drv;
    m_psdxdviCurrent = dev;
    m_psdxmiCurrent = dev->m_pModes->GetHead();
    return TRUE;
}

BOOL SDXDrawDrivers::CleanUp()
{
    while (!m_pDrivers->IsEmpty()) delete m_pDrivers->RemoveHead();
    m_psdxdriCurrent = NULL;
    m_psdxdviCurrent = NULL;
    m_psdxmiCurrent = NULL;
    return TRUE;
}

BOOL SDXDrawDrivers::AcceptModeCaps(const DDSURFDESC&, const DDSURFDESC&) const { return TRUE; }
BOOL SDXDrawDrivers::AcceptDeviceCaps(const D3DDEVDESC&, const D3DDEVDESC&) const { return TRUE; }
BOOL SDXDrawDrivers::AcceptDriverCaps(const DDCAPS&, const DDCAPS&) const { return TRUE; }

BOOL SDXDrawDrivers::ComboBoxListDrivers(CComboBox* cb, const DDCAPS&) const
{
    if (!cb) return FALSE;
    cb->ResetContent();
    for (POSITION p = m_pDrivers->GetHeadPosition(); p;) cb->AddString(m_pDrivers->GetNext(p)->m_szName);
    return TRUE;
}

BOOL SDXDrawDrivers::ComboBoxListDevices(CString, CComboBox* cb, const D3DDEVDESC&) const
{
    if (!cb || !m_psdxdriCurrent) return FALSE;
    cb->ResetContent();
    for (POSITION p = m_psdxdriCurrent->m_pDevices->GetHeadPosition(); p;)
        cb->AddString(m_psdxdriCurrent->m_pDevices->GetNext(p)->m_szName);
    return TRUE;
}

BOOL SDXDrawDrivers::ComboBoxListModes(CString, CString, CComboBox* cb, const DDSURFDESC&) const
{
    if (!cb || !m_psdxdviCurrent) return FALSE;
    cb->ResetContent();
    for (POSITION p = m_psdxdviCurrent->m_pModes->GetHeadPosition(); p;)
        cb->AddString(m_psdxdviCurrent->m_pModes->GetNext(p)->m_szDesc);
    return TRUE;
}

BOOL SDXDrawDrivers::SelectCurrent(const CString, const CString, const CString szMode)
{
    if (!m_psdxdviCurrent) return FALSE;
    for (POSITION p = m_psdxdviCurrent->m_pModes->GetHeadPosition(); p;) {
        SDXModeInfo* m = m_psdxdviCurrent->m_pModes->GetNext(p);
        if (m->m_szDesc == szMode) m_psdxmiCurrent = m;
    }
    return TRUE;
}

BOOL SDXDrawDrivers::SaveUserDriver() const { return TRUE; }
BOOL SDXDrawDrivers::LoadUserDriver() { return TRUE; }
