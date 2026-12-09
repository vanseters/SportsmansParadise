// DirectInput wrappers (SDXInput, SDXMouse, SDXKeyboard, SDXJoystick,
// SDXEffect) on top of the platform layer. The mouse keeps the original's
// buffered-input semantics: per-frame deltas, optional averaging with the
// previous frame, and a PRESS -> HOLD -> RELEASE -> UP state per button.
#include <string.h>
#include <string>
#include <vector>
#include <afxwin.h>

#include "SDXInput.h"
#include "SDXMouse.h"
#include "SDXKeyboard.h"
#include "SDXJoystick.h"
#include "platform.h"
#undef min
#undef max

// The mouse is exclusive (hidden, relative) only while the game polls it
// every frame, i.e. while aiming in the field. When polling stops the
// pointer is released so menus get ordinary cursor messages again.
static uint32_t g_lastMousePoll = 0;
static bool g_mouseCaptured = false;

void SDXInput_Tick()
{
    if (g_mouseCaptured && plat::ticks_ms() - g_lastMousePoll > 250) {
        plat::set_mouse_captured(false);
        g_mouseCaptured = false;
    }
}

// ------------------------------------------------------------------- SDXInput
SDXInput::SDXInput()
{
    m_lpDirectInput = NULL;
    m_lpDIKeyboard = NULL;
    m_lpDIMouse = NULL;
    m_hInstance = NULL;
    m_hMainWnd = NULL;
    m_iNumDevices = 0;
    m_bJoystickAvailable = false;
    m_bFFJoystickAvailable = false;
    m_LastErrorValue = 0;
}

SDXInput::~SDXInput() { CleanUp(); }

bool SDXInput::Create(HINSTANCE hInstance, HWND hMainWnd)
{
    m_hInstance = hInstance;
    m_hMainWnd = hMainWnd;
    m_lpDirectInput = (LPDIRECTINPUT)this;  // non-null marks the device as created
    return true;
}

void SDXInput::CleanUp() { m_lpDirectInput = NULL; }
bool SDXInput::EnumDevices() { m_iNumDevices = 2; return true; }
bool SDXInput::EnumAttachedDevices() { return true; }
bool SDXInput::EnumAttachedJoysticks() { m_bJoystickAvailable = false; return true; }
bool SDXInput::EnumAttachedFFJoysticks() { m_bFFJoystickAvailable = false; return true; }
void SDXInput::TrackError(const char* fn, HRESULT hr) { m_sLastErrorFunction = fn; m_LastErrorValue = hr; }

// ------------------------------------------------------------------- SDXMouse
SDXMouse::SDXMouse()
{
    m_lpDirectInput = NULL;
    m_lpDIDevice = NULL;
    m_hMouseEvent = NULL;
    m_bAcquired = false;
    m_bAvgInput = false;
    Clear();
}

SDXMouse::~SDXMouse() { CleanUp(); }

void SDXMouse::Clear()
{
    m_iDX = m_iDY = 0;
    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) { m_iButton[i] = DI_BUTTONUP; m_iCurrentButtonState[i] = 0; }
}

bool SDXMouse::Create(SDXInput* di)
{
    m_lpDirectInput = di;
    di->m_lpDIMouse = this;
    return true;
}

void SDXMouse::CleanUp()
{
    Unacquire();
    m_lpDirectInput = NULL;
}

bool SDXMouse::Acquire()
{
    Clear();
    int dx, dy;
    plat::take_mouse_delta(dx, dy);  // discard motion from before acquisition
    if (!g_mouseCaptured) {
        plat::set_mouse_captured(true);
        g_mouseCaptured = true;
    }
    g_lastMousePoll = plat::ticks_ms();
    m_bAcquired = true;
    return true;
}

bool SDXMouse::Unacquire()
{
    if (m_bAcquired && g_mouseCaptured) {
        plat::set_mouse_captured(false);
        g_mouseCaptured = false;
    }
    m_bAcquired = false;
    return true;
}

bool SDXMouse::SetEventNotification() { return true; }
bool SDXMouse::SetBufferedInput() { return true; }

bool SDXMouse::Update()
{
    if (!m_bAcquired || !g_mouseCaptured) Acquire();
    g_lastMousePoll = plat::ticks_ms();
    if (!m_bAvgInput) { m_iDX = 0; m_iDY = 0; }
    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) {
        if (m_iCurrentButtonState[i]) {
            if (m_iButton[i] == DI_BUTTONPRESS) m_iButton[i] = DI_BUTTONHOLD;
        } else if (m_iButton[i] == DI_BUTTONPRESS || m_iButton[i] == DI_BUTTONHOLD) {
            m_iButton[i]++;
        } else if (m_iButton[i] == DI_BUTTONRELEASE) {
            m_iButton[i] = DI_BUTTONUP;
        }
    }
    int dx, dy;
    plat::take_mouse_delta(dx, dy);
    bool gotX = dx != 0, gotY = dy != 0;
    if (gotX) m_iDX = m_bAvgInput ? (int)((double)(dx + m_iDX) / 2.0) : dx;
    if (gotY) m_iDY = m_bAvgInput ? (int)((double)(dy + m_iDY) / 2.0) : dy;
    int b = plat::mouse_buttons();
    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++) {
        bool down = (b >> i) & 1;
        if (down && !m_iCurrentButtonState[i]) {
            if (m_iButton[i] == DI_BUTTONUP || m_iButton[i] == DI_BUTTONRELEASE) m_iButton[i] = DI_BUTTONPRESS;
        }
        m_iCurrentButtonState[i] = down ? 1 : 0;
    }
    if (m_bAvgInput) {
        if (!gotY) m_iDY = (int)((double)m_iDY / 2.0);
        if (!gotX) m_iDX = (int)((double)m_iDX / 2.0);
    }
    return true;
}

// ---------------------------------------------------------------- SDXKeyboard
SDXKeyboard::SDXKeyboard() : m_lpDirectInput(NULL), m_lpDIDevice(NULL), m_bAcquired(false)
{
    memset(m_cSnapshotBuffer, 0, sizeof(m_cSnapshotBuffer));
}
SDXKeyboard::~SDXKeyboard() { CleanUp(); }
bool SDXKeyboard::Create(SDXInput* di) { m_lpDirectInput = di; di->m_lpDIKeyboard = this; return true; }
void SDXKeyboard::CleanUp() { m_lpDirectInput = NULL; m_bAcquired = false; }
bool SDXKeyboard::Acquire() { m_bAcquired = true; return true; }
bool SDXKeyboard::Unacquire() { m_bAcquired = false; return true; }

bool SDXKeyboard::Update()
{
    Acquire();
    const uint8_t* s = plat::dik_state();
    for (int i = 0; i < 256; i++) m_cSnapshotBuffer[i] = s[i] ? 0x80 : 0;
    return true;
}

// ---------------------------------------------------------------- SDXJoystick
// No joystick support: the game's configuration offers it only when one is
// enumerated, and none ever is.
SDXJoystick::SDXJoystick()
{
    m_lpDirectInput = NULL;
    m_lpDIDevice = NULL;
    m_hJoystickEvent = NULL;
    m_bForceFeedback = false;
    m_iX = m_iY = 0;
    memset(m_iButton, 0, sizeof(m_iButton));
    m_bAcquired = false;
}
SDXJoystick::~SDXJoystick() { CleanUp(); }
bool SDXJoystick::Create(SDXInput*) { return false; }
bool SDXJoystick::Create(SDXInput*, DWORD) { return false; }
bool SDXJoystick::CreateForceFeedback(SDXInput*) { return false; }
void SDXJoystick::CleanUp() { m_lpDirectInput = NULL; }
bool SDXJoystick::SetProperties() { return false; }
bool SDXJoystick::SetFFProperties() { return false; }
bool SDXJoystick::SetAutoCenter(bool) { return false; }
bool SDXJoystick::EnumFFEffects() { return false; }
bool SDXJoystick::Acquire() { return false; }
bool SDXJoystick::Unacquire() { return true; }
bool SDXJoystick::Update() { m_iX = m_iY = 0; memset(m_iButton, 0, sizeof(m_iButton)); return false; }

// ------------------------------------------------------------------ SDXEffect
SDXEffect::SDXEffect() { m_pDIEffect = NULL; }
SDXEffect::~SDXEffect() {}
