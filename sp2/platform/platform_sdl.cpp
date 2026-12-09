// SDL2 platform layer: window, frame presentation (scaled with the 4:3
// aspect kept), keyboard/mouse input translated to the Windows and
// DirectInput codes the game expects, audio output, and per-user folders.
#include "platform.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <deque>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

namespace plat {
namespace {

SDL_Window* g_win = nullptr;
SDL_Renderer* g_ren = nullptr;
SDL_Texture* g_tex = nullptr;
int g_w = 640, g_h = 480;
std::deque<Event> g_events;
int g_mx = 320, g_my = 240;
int g_dx = 0, g_dy = 0;
bool g_captured = false;
uint8_t g_dik[256], g_vk[256];
SDL_AudioDeviceID g_audio = 0;
MixFn g_mix = nullptr;
void* g_mixUser = nullptr;
uint64_t g_freq = 1, g_start = 0;

struct KeyMap {
    SDL_Scancode sc;
    uint8_t vk, dik;
};

// SDL scancode -> Windows virtual key, DirectInput scan code.
const KeyMap kKeys[] = {
    {SDL_SCANCODE_ESCAPE, 0x1B, 0x01}, {SDL_SCANCODE_1, '1', 0x02}, {SDL_SCANCODE_2, '2', 0x03}, {SDL_SCANCODE_3, '3', 0x04},
    {SDL_SCANCODE_4, '4', 0x05}, {SDL_SCANCODE_5, '5', 0x06}, {SDL_SCANCODE_6, '6', 0x07}, {SDL_SCANCODE_7, '7', 0x08},
    {SDL_SCANCODE_8, '8', 0x09}, {SDL_SCANCODE_9, '9', 0x0A}, {SDL_SCANCODE_0, '0', 0x0B}, {SDL_SCANCODE_MINUS, 0xBD, 0x0C},
    {SDL_SCANCODE_EQUALS, 0xBB, 0x0D}, {SDL_SCANCODE_BACKSPACE, 0x08, 0x0E}, {SDL_SCANCODE_TAB, 0x09, 0x0F},
    {SDL_SCANCODE_Q, 'Q', 0x10}, {SDL_SCANCODE_W, 'W', 0x11}, {SDL_SCANCODE_E, 'E', 0x12}, {SDL_SCANCODE_R, 'R', 0x13},
    {SDL_SCANCODE_T, 'T', 0x14}, {SDL_SCANCODE_Y, 'Y', 0x15}, {SDL_SCANCODE_U, 'U', 0x16}, {SDL_SCANCODE_I, 'I', 0x17},
    {SDL_SCANCODE_O, 'O', 0x18}, {SDL_SCANCODE_P, 'P', 0x19}, {SDL_SCANCODE_LEFTBRACKET, 0xDB, 0x1A},
    {SDL_SCANCODE_RIGHTBRACKET, 0xDD, 0x1B}, {SDL_SCANCODE_RETURN, 0x0D, 0x1C}, {SDL_SCANCODE_LCTRL, 0x11, 0x1D},
    {SDL_SCANCODE_A, 'A', 0x1E}, {SDL_SCANCODE_S, 'S', 0x1F}, {SDL_SCANCODE_D, 'D', 0x20}, {SDL_SCANCODE_F, 'F', 0x21},
    {SDL_SCANCODE_G, 'G', 0x22}, {SDL_SCANCODE_H, 'H', 0x23}, {SDL_SCANCODE_J, 'J', 0x24}, {SDL_SCANCODE_K, 'K', 0x25},
    {SDL_SCANCODE_L, 'L', 0x26}, {SDL_SCANCODE_SEMICOLON, 0xBA, 0x27}, {SDL_SCANCODE_APOSTROPHE, 0xDE, 0x28},
    {SDL_SCANCODE_GRAVE, 0xC0, 0x29}, {SDL_SCANCODE_LSHIFT, 0x10, 0x2A}, {SDL_SCANCODE_BACKSLASH, 0xDC, 0x2B},
    {SDL_SCANCODE_Z, 'Z', 0x2C}, {SDL_SCANCODE_X, 'X', 0x2D}, {SDL_SCANCODE_C, 'C', 0x2E}, {SDL_SCANCODE_V, 'V', 0x2F},
    {SDL_SCANCODE_B, 'B', 0x30}, {SDL_SCANCODE_N, 'N', 0x31}, {SDL_SCANCODE_M, 'M', 0x32}, {SDL_SCANCODE_COMMA, 0xBC, 0x33},
    {SDL_SCANCODE_PERIOD, 0xBE, 0x34}, {SDL_SCANCODE_SLASH, 0xBF, 0x35}, {SDL_SCANCODE_RSHIFT, 0x10, 0x36},
    {SDL_SCANCODE_KP_MULTIPLY, 0x6A, 0x37}, {SDL_SCANCODE_LALT, 0x12, 0x38}, {SDL_SCANCODE_SPACE, 0x20, 0x39},
    {SDL_SCANCODE_CAPSLOCK, 0x14, 0x3A}, {SDL_SCANCODE_F1, 0x70, 0x3B}, {SDL_SCANCODE_F2, 0x71, 0x3C},
    {SDL_SCANCODE_F3, 0x72, 0x3D}, {SDL_SCANCODE_F4, 0x73, 0x3E}, {SDL_SCANCODE_F5, 0x74, 0x3F}, {SDL_SCANCODE_F6, 0x75, 0x40},
    {SDL_SCANCODE_F7, 0x76, 0x41}, {SDL_SCANCODE_F8, 0x77, 0x42}, {SDL_SCANCODE_F9, 0x78, 0x43}, {SDL_SCANCODE_F10, 0x79, 0x44},
    {SDL_SCANCODE_NUMLOCKCLEAR, 0x90, 0x45}, {SDL_SCANCODE_SCROLLLOCK, 0x91, 0x46}, {SDL_SCANCODE_KP_7, 0x67, 0x47},
    {SDL_SCANCODE_KP_8, 0x68, 0x48}, {SDL_SCANCODE_KP_9, 0x69, 0x49}, {SDL_SCANCODE_KP_MINUS, 0x6D, 0x4A},
    {SDL_SCANCODE_KP_4, 0x64, 0x4B}, {SDL_SCANCODE_KP_5, 0x65, 0x4C}, {SDL_SCANCODE_KP_6, 0x66, 0x4D},
    {SDL_SCANCODE_KP_PLUS, 0x6B, 0x4E}, {SDL_SCANCODE_KP_1, 0x61, 0x4F}, {SDL_SCANCODE_KP_2, 0x62, 0x50},
    {SDL_SCANCODE_KP_3, 0x63, 0x51}, {SDL_SCANCODE_KP_0, 0x60, 0x52}, {SDL_SCANCODE_KP_PERIOD, 0x6E, 0x53},
    {SDL_SCANCODE_F11, 0x7A, 0x57}, {SDL_SCANCODE_F12, 0x7B, 0x58}, {SDL_SCANCODE_KP_ENTER, 0x0D, 0x9C},
    {SDL_SCANCODE_RCTRL, 0x11, 0x9D}, {SDL_SCANCODE_KP_DIVIDE, 0x6F, 0xB5}, {SDL_SCANCODE_RALT, 0x12, 0xB8},
    {SDL_SCANCODE_HOME, 0x24, 0xC7}, {SDL_SCANCODE_UP, 0x26, 0xC8}, {SDL_SCANCODE_PAGEUP, 0x21, 0xC9},
    {SDL_SCANCODE_LEFT, 0x25, 0xCB}, {SDL_SCANCODE_RIGHT, 0x27, 0xCD}, {SDL_SCANCODE_END, 0x23, 0xCF},
    {SDL_SCANCODE_DOWN, 0x28, 0xD0}, {SDL_SCANCODE_PAGEDOWN, 0x22, 0xD1}, {SDL_SCANCODE_INSERT, 0x2D, 0xD2},
    {SDL_SCANCODE_DELETE, 0x2E, 0xD3}, {SDL_SCANCODE_PAUSE, 0x13, 0xC5},
};

const KeyMap* FindKey(SDL_Scancode sc)
{
    for (const KeyMap& k : kKeys)
        if (k.sc == sc) return &k;
    return nullptr;
}

void Push(const Event& e) { g_events.push_back(e); }

void AudioCallback(void*, Uint8* stream, int len)
{
    if (g_mix) g_mix((int16_t*)stream, len / 4, g_mixUser);
    else memset(stream, 0, len);
}

}  // namespace

bool init(const char* title, int width, int height)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "0");
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    g_freq = SDL_GetPerformanceFrequency();
    g_start = SDL_GetPerformanceCounter();
    g_w = width;
    g_h = height;
    // Open at twice the game's size when the screen has room.
    int scale = 1;
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w >= width * 2 + 80 && dm.h >= height * 2 + 120) scale = 2;
    g_win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width * scale, height * scale,
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!g_win) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return false;
    }
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, 0);
    if (!g_ren) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return false;
    }
    SDL_RenderSetLogicalSize(g_ren, width, height);
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    SDL_ShowCursor(SDL_DISABLE);
    SDL_StartTextInput();
    memset(g_dik, 0, sizeof(g_dik));
    memset(g_vk, 0, sizeof(g_vk));
    return g_tex != nullptr;
}

void shutdown()
{
    if (g_audio) SDL_CloseAudioDevice(g_audio);
    if (g_tex) SDL_DestroyTexture(g_tex);
    if (g_ren) SDL_DestroyRenderer(g_ren);
    if (g_win) SDL_DestroyWindow(g_win);
    g_audio = 0;
    g_tex = nullptr;
    g_ren = nullptr;
    g_win = nullptr;
    SDL_Quit();
}

void present(const uint32_t* pixels, int width, int height, int pitchPixels)
{
    if (!g_ren) return;
    if (width != g_w || height != g_h || !g_tex) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        g_w = width;
        g_h = height;
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
        SDL_RenderSetLogicalSize(g_ren, width, height);
    }
    SDL_UpdateTexture(g_tex, nullptr, pixels, pitchPixels * 4);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, nullptr, nullptr);
    SDL_RenderPresent(g_ren);
}

void set_fullscreen(bool on)
{
    if (g_win) SDL_SetWindowFullscreen(g_win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

bool is_fullscreen() { return g_win && (SDL_GetWindowFlags(g_win) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0; }

void set_title(const char* title)
{
    if (g_win) SDL_SetWindowTitle(g_win, title);
}

void pump()
{
    SDL_Event s;
    while (SDL_PollEvent(&s)) {
        Event e;
        memset(&e, 0, sizeof(e));
        switch (s.type) {
        case SDL_QUIT:
            e.type = EV_QUIT;
            Push(e);
            break;
        case SDL_WINDOWEVENT:
            if (s.window.event == SDL_WINDOWEVENT_FOCUS_GAINED || s.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                e.type = EV_FOCUS;
                e.gained = s.window.event == SDL_WINDOWEVENT_FOCUS_GAINED;
                if (!e.gained) {
                    memset(g_dik, 0, sizeof(g_dik));
                    memset(g_vk, 0, sizeof(g_vk));
                }
                Push(e);
            }
            break;
        case SDL_MOUSEMOTION:
            g_dx += s.motion.xrel;
            g_dy += s.motion.yrel;
            if (!g_captured) {
                g_mx = s.motion.x < 0 ? 0 : (s.motion.x >= g_w ? g_w - 1 : s.motion.x);
                g_my = s.motion.y < 0 ? 0 : (s.motion.y >= g_h ? g_h - 1 : s.motion.y);
            }
            e.type = EV_MOUSEMOVE;
            e.x = g_mx;
            e.y = g_my;
            e.dx = s.motion.xrel;
            e.dy = s.motion.yrel;
            Push(e);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (!g_captured) {
                g_mx = s.button.x < 0 ? 0 : (s.button.x >= g_w ? g_w - 1 : s.button.x);
                g_my = s.button.y < 0 ? 0 : (s.button.y >= g_h ? g_h - 1 : s.button.y);
            }
            e.type = s.type == SDL_MOUSEBUTTONDOWN ? EV_BUTTONDOWN : EV_BUTTONUP;
            e.button = s.button.button == SDL_BUTTON_LEFT ? 0 : s.button.button == SDL_BUTTON_RIGHT ? 1 : 2;
            e.x = g_mx;
            e.y = g_my;
            Push(e);
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            // Alt+Enter toggles full screen.
            if (s.type == SDL_KEYDOWN && s.key.keysym.scancode == SDL_SCANCODE_RETURN && (s.key.keysym.mod & KMOD_ALT)) {
                set_fullscreen(!is_fullscreen());
                break;
            }
            const KeyMap* k = FindKey(s.key.keysym.scancode);
            if (!k) break;
            bool down = s.type == SDL_KEYDOWN;
            g_vk[k->vk] = down;
            g_dik[k->dik] = down;
            e.type = down ? EV_KEYDOWN : EV_KEYUP;
            e.vk = k->vk;
            e.dik = k->dik;
            e.repeat = s.key.repeat;
            Push(e);
            // Keys that produce WM_CHAR without text input.
            if (down && (k->vk == 0x0D || k->vk == 0x08 || k->vk == 0x1B || k->vk == 0x09)) {
                Event c;
                memset(&c, 0, sizeof(c));
                c.type = EV_CHAR;
                c.ch = k->vk;
                Push(c);
            }
            break;
        }
        case SDL_TEXTINPUT:
            for (const char* p = s.text.text; *p; p++) {
                unsigned char ch = (unsigned char)*p;
                if (ch < 32 || ch > 126) continue;
                e.type = EV_CHAR;
                e.ch = ch;
                Push(e);
            }
            break;
        }
    }
}

bool poll_event(Event& e)
{
    if (g_events.empty()) return false;
    e = g_events.front();
    g_events.pop_front();
    return true;
}

double seconds() { return (double)(SDL_GetPerformanceCounter() - g_start) / (double)g_freq; }
uint32_t ticks_ms() { return (uint32_t)(seconds() * 1000.0); }
void sleep_ms(uint32_t ms) { SDL_Delay(ms); }

void get_mouse(int& x, int& y)
{
    x = g_mx;
    y = g_my;
}

// Moves the OS pointer to a game position (the renderer's logical scaling
// is undone here).
void warp_mouse(int x, int y)
{
    g_mx = x;
    g_my = y;
    if (!g_win || !g_ren || g_captured) return;
    SDL_Rect vp;
    float sx = 1, sy = 1;
    SDL_RenderGetViewport(g_ren, &vp);
    SDL_RenderGetScale(g_ren, &sx, &sy);
    int ww, wh, dw, dh;
    SDL_GetWindowSize(g_win, &ww, &wh);
    SDL_GetRendererOutputSize(g_ren, &dw, &dh);
    float hx = dw ? (float)ww / dw : 1, hy = dh ? (float)wh / dh : 1;
    int wx = (int)(((x + 0.5f) + vp.x) * sx * hx), wy = (int)(((y + 0.5f) + vp.y) * sy * hy);
    SDL_WarpMouseInWindow(g_win, wx, wy);
}

void take_mouse_delta(int& dx, int& dy)
{
    dx = g_dx;
    dy = g_dy;
    g_dx = g_dy = 0;
}

int mouse_buttons()
{
    Uint32 b = SDL_GetMouseState(nullptr, nullptr);
    int r = 0;
    if (b & SDL_BUTTON(SDL_BUTTON_LEFT)) r |= 1;
    if (b & SDL_BUTTON(SDL_BUTTON_RIGHT)) r |= 2;
    if (b & SDL_BUTTON(SDL_BUTTON_MIDDLE)) r |= 4;
    return r;
}

void set_mouse_captured(bool captured)
{
    if (captured == g_captured) return;
    g_captured = captured;
    SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE);
    g_dx = g_dy = 0;
    if (!captured) warp_mouse(g_mx, g_my);
}

const uint8_t* dik_state() { return g_dik; }
const uint8_t* vk_state() { return g_vk; }

bool audio_open(int rate, MixFn fn, void* user)
{
    g_mix = fn;
    g_mixUser = user;
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = AudioCallback;
    g_audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (!g_audio) {
        fprintf(stderr, "SDL_OpenAudioDevice: %s\n", SDL_GetError());
        return false;
    }
    SDL_PauseAudioDevice(g_audio, 0);
    return true;
}

void audio_lock()
{
    if (g_audio) SDL_LockAudioDevice(g_audio);
}

void audio_unlock()
{
    if (g_audio) SDL_UnlockAudioDevice(g_audio);
}

// Win32 MessageBox flags: MB_OK 0, MB_OKCANCEL 1, MB_YESNOCANCEL 3,
// MB_YESNO 4, MB_RETRYCANCEL 5; results IDOK 1, IDCANCEL 2, IDRETRY 4,
// IDYES 6, IDNO 7.
int message_box(const char* text, const char* caption, unsigned type)
{
    bool wasCaptured = g_captured;
    if (wasCaptured) set_mouse_captured(false);
    SDL_ShowCursor(SDL_ENABLE);
    SDL_MessageBoxButtonData buttons[3];
    int n = 0;
    auto add = [&](int id, const char* label, Uint32 flags) {
        buttons[n].buttonid = id;
        buttons[n].text = label;
        buttons[n].flags = flags;
        n++;
    };
    switch (type & 0xF) {
    case 1: add(1, "OK", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT); add(2, "Cancel", SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT); break;
    case 3:
        add(6, "Yes", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT);
        add(7, "No", 0);
        add(2, "Cancel", SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT);
        break;
    case 4: add(6, "Yes", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT); add(7, "No", SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT); break;
    case 5: add(4, "Retry", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT); add(2, "Cancel", SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT); break;
    default: add(1, "OK", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT); break;
    }
    SDL_MessageBoxData data;
    SDL_zero(data);
    data.flags = (type & 0x10) ? SDL_MESSAGEBOX_ERROR : (type & 0x30) ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION;
    data.window = g_win;
    data.title = caption ? caption : "Sportsman's Paradise 2";
    data.message = text ? text : "";
    data.numbuttons = n;
    data.buttons = buttons;
    int hit = buttons[0].buttonid;
    if (SDL_ShowMessageBox(&data, &hit) != 0) hit = buttons[0].buttonid;
    if (hit < 0) hit = 2;
    SDL_ShowCursor(SDL_DISABLE);
    if (wasCaptured) set_mouse_captured(true);
    return hit;
}

std::string user_data_dir()
{
    char* p = SDL_GetPrefPath("Sunstorm", "Sportsmans Paradise 2");
    std::string s = p ? p : "./";
    SDL_free(p);
    return s;
}

std::string exe_dir()
{
    char* p = SDL_GetBasePath();
    std::string s = p ? p : "./";
    SDL_free(p);
    return s;
}

// Asks for the disc image with the system's file dialog.
std::string choose_disc_image()
{
    std::string result;
#ifdef _WIN32
    char file[1024] = "";
    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "Disc images (*.iso;*.bin;*.cue)\0*.iso;*.bin;*.cue\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrTitle = "Locate the Sportsman's Paradise CD image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn)) result = file;
#else
#ifdef __APPLE__
    const char* cmd =
        "osascript -e 'POSIX path of (choose file with prompt \"Locate the Sportsmans Paradise CD image (.iso)\")' 2>/dev/null";
#else
    const char* cmd = "zenity --file-selection --title=\"Locate the Sportsman's Paradise CD image\" 2>/dev/null";
#endif
    if (FILE* f = popen(cmd, "r")) {
        char buf[1024];
        if (fgets(buf, sizeof(buf), f)) result = buf;
        pclose(f);
        while (!result.empty() && (result.back() == '\n' || result.back() == '\r')) result.pop_back();
    }
#endif
    if (result.empty()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Sportsman's Paradise 2",
                                 "The game needs the Sportsman's Paradise CD.\n\nPut SportsmansParadise.iso next to the game, "
                                 "or start it with the image's path as its argument.",
                                 g_win);
    }
    return result;
}

}  // namespace plat
