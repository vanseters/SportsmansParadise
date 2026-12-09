// Services the port needs from the operating system. Implemented with SDL2
// (platform_sdl.cpp) for the real game, and headlessly (platform_null.cpp)
// for automated tests.
#pragma once
#include <stdint.h>
#include <string>

namespace plat {

enum EventType { EV_NONE, EV_MOUSEMOVE, EV_BUTTONDOWN, EV_BUTTONUP, EV_KEYDOWN, EV_KEYUP, EV_CHAR, EV_QUIT, EV_FOCUS };
struct Event {
    int type;
    int x, y;        // game coordinates (0..639, 0..479) for mouse events
    int dx, dy;      // raw relative motion for mouse events
    int button;      // 0 left, 1 right, 2 middle
    int vk;          // Windows virtual-key code for key events
    int dik;         // DirectInput scan code for key events
    unsigned ch;     // character for EV_CHAR
    int repeat;      // key auto-repeat
    int gained;      // EV_FOCUS: 1 gained, 0 lost
};

bool init(const char* title, int width, int height);
void shutdown();

// Shows a frame. Pixels are 0x00RRGGBB.
void present(const uint32_t* pixels, int width, int height, int pitchPixels);
void set_fullscreen(bool on);
bool is_fullscreen();
void set_title(const char* title);

// Moves OS events into the internal queue; poll_event() drains it.
void pump();
bool poll_event(Event& e);

uint32_t ticks_ms();
double seconds();
void sleep_ms(uint32_t ms);

// Mouse: the game draws its own cursor; the OS cursor stays hidden over the window.
void get_mouse(int& x, int& y);
void warp_mouse(int x, int y);
// Accumulated relative motion since the last call.
void take_mouse_delta(int& dx, int& dy);
int mouse_buttons();                       // bit0 left, bit1 right, bit2 middle
void set_mouse_captured(bool captured);    // relative mode while hunting
const uint8_t* dik_state();                // 256 entries, nonzero = down
const uint8_t* vk_state();                 // 256 entries, nonzero = down

// Audio: the callback mixes signed 16-bit stereo frames.
typedef void (*MixFn)(int16_t* out, int frames, void* user);
bool audio_open(int rate, MixFn fn, void* user);
void audio_lock();
void audio_unlock();

int message_box(const char* text, const char* caption, unsigned type);

// Writable per-user directory for saves/config (ends with a separator).
std::string user_data_dir();
// Directory containing the executable (ends with a separator).
std::string exe_dir();
// Asks the user to locate the CD image; returns "" if cancelled.
std::string choose_disc_image();

// Native text rendering is not needed: all text uses the game's bitmap fonts.
}
