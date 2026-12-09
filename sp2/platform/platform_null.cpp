// Headless platform for automated tests. Frames are kept in memory and can
// be written out as PPM screenshots; input comes from a script given in the
// SP2_SCRIPT environment variable, one command per line:
//   <ms> move <x> <y>        <ms> click <x> <y>       <ms> rclick <x> <y>
//   <ms> key <vk> <dik>      <ms> char <c>            <ms> shot <file.ppm>
//   <ms> look <dx> <dy>      <ms> hold <button 0..2> <0|1>   <ms> quit
// Times are milliseconds since start. SP2_FAST=1 makes time run 4x faster.
#include "platform.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace plat {
namespace {

struct ScriptCmd {
    uint32_t t;
    std::string op;
    std::vector<std::string> args;
};

std::chrono::steady_clock::time_point g_start;
double g_speed = 1.0;
std::deque<Event> g_events;
std::deque<ScriptCmd> g_script;
std::vector<uint32_t> g_frame;
int g_fw = 0, g_fh = 0;
int g_mx = 320, g_my = 240, g_dx = 0, g_dy = 0, g_buttons = 0;
uint8_t g_dik[256], g_vk[256];
bool g_fullscreen = false;
MixFn g_mix = nullptr;
std::recursive_mutex g_audio;
uint64_t g_framesPresented = 0;

void WritePPM(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f || g_frame.empty()) { if (f) fclose(f); return; }
    fprintf(f, "P6\n%d %d\n255\n", g_fw, g_fh);
    std::vector<uint8_t> row((size_t)g_fw * 3);
    for (int y = 0; y < g_fh; y++) {
        for (int x = 0; x < g_fw; x++) {
            uint32_t p = g_frame[(size_t)y * g_fw + x];
            row[x * 3] = (p >> 16) & 255; row[x * 3 + 1] = (p >> 8) & 255; row[x * 3 + 2] = p & 255;
        }
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
    fprintf(stderr, "[null] wrote %s after %llu frames\n", path.c_str(), (unsigned long long)g_framesPresented);
}

void LoadScript()
{
    const char* p = getenv("SP2_SCRIPT");
    if (!p) return;
    std::ifstream in(p);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        ScriptCmd c;
        ss >> c.t >> c.op;
        std::string a;
        while (ss >> a) c.args.push_back(a);
        g_script.push_back(c);
    }
}

void RunScript()
{
    uint32_t now = ticks_ms();
    while (!g_script.empty() && g_script.front().t <= now) {
        ScriptCmd c = g_script.front();
        g_script.pop_front();
        Event e;
        memset(&e, 0, sizeof(e));
        auto arg = [&](size_t i) { return i < c.args.size() ? atoi(c.args[i].c_str()) : 0; };
        if (c.op == "move") {
            g_mx = arg(0); g_my = arg(1);
            e.type = EV_MOUSEMOVE; e.x = g_mx; e.y = g_my; g_events.push_back(e);
        } else if (c.op == "click" || c.op == "rclick") {
            g_mx = arg(0); g_my = arg(1);
            int b = c.op == "click" ? 0 : 1;
            e.type = EV_MOUSEMOVE; e.x = g_mx; e.y = g_my; g_events.push_back(e);
            e.type = EV_BUTTONDOWN; e.button = b; g_events.push_back(e);
            e.type = EV_BUTTONUP; g_events.push_back(e);
        } else if (c.op == "hold") {
            int b = arg(0);
            if (arg(1)) g_buttons |= 1 << b; else g_buttons &= ~(1 << b);
            e.type = arg(1) ? EV_BUTTONDOWN : EV_BUTTONUP; e.button = b; e.x = g_mx; e.y = g_my;
            g_events.push_back(e);
        } else if (c.op == "key" || c.op == "keydown" || c.op == "keyup") {
            e.vk = arg(0); e.dik = arg(1);
            if (c.op != "keyup") { e.type = EV_KEYDOWN; g_events.push_back(e); g_vk[e.vk & 255] = 1; g_dik[e.dik & 255] = 1; }
            if (c.op != "keydown") { e.type = EV_KEYUP; g_events.push_back(e); g_vk[e.vk & 255] = 0; g_dik[e.dik & 255] = 0; }
        } else if (c.op == "char") {
            e.type = EV_CHAR; e.ch = c.args.empty() ? ' ' : (unsigned char)c.args[0][0]; g_events.push_back(e);
        } else if (c.op == "look") {
            g_dx += arg(0); g_dy += arg(1);
        } else if (c.op == "shot") {
            WritePPM(c.args.empty() ? "shot.ppm" : c.args[0]);
        } else if (c.op == "quit") {
            e.type = EV_QUIT; g_events.push_back(e);
        } else if (c.op == "exit") {
            fprintf(stderr, "[null] exit by script\n");
            fflush(stderr);
            _Exit(0);
        }
    }
}

}  // namespace

bool init(const char*, int width, int height)
{
    g_start = std::chrono::steady_clock::now();
    if (getenv("SP2_FAST")) g_speed = 4.0;
    memset(g_dik, 0, sizeof(g_dik));
    memset(g_vk, 0, sizeof(g_vk));
    g_fw = width; g_fh = height;
    g_frame.assign((size_t)width * height, 0);
    LoadScript();
    return true;
}

void shutdown() {}

void present(const uint32_t* pixels, int width, int height, int pitchPixels)
{
    g_fw = width; g_fh = height;
    g_frame.resize((size_t)width * height);
    for (int y = 0; y < height; y++) memcpy(&g_frame[(size_t)y * width], pixels + (size_t)y * pitchPixels, width * 4);
    g_framesPresented++;
}

void set_fullscreen(bool on) { g_fullscreen = on; }
bool is_fullscreen() { return g_fullscreen; }
void set_title(const char*) {}
void pump() { RunScript(); }

bool poll_event(Event& e)
{
    if (g_events.empty()) return false;
    e = g_events.front();
    g_events.pop_front();
    return true;
}

uint32_t ticks_ms() { return (uint32_t)(seconds() * 1000.0); }
double seconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count() * g_speed;
}
void sleep_ms(uint32_t ms) { std::this_thread::sleep_for(std::chrono::microseconds((int64_t)(ms * 1000 / g_speed))); }

void get_mouse(int& x, int& y) { x = g_mx; y = g_my; }
void warp_mouse(int x, int y) { g_mx = x; g_my = y; }
void take_mouse_delta(int& dx, int& dy) { dx = g_dx; dy = g_dy; g_dx = g_dy = 0; }
int mouse_buttons() { return g_buttons; }
void set_mouse_captured(bool) {}
const uint8_t* dik_state() { return g_dik; }
const uint8_t* vk_state() { return g_vk; }

bool audio_open(int, MixFn fn, void*)
{
    g_mix = fn;
    return getenv("SP2_NOAUDIO") == nullptr;
}
void audio_lock() { g_audio.lock(); }
void audio_unlock() { g_audio.unlock(); }

int message_box(const char* text, const char* caption, unsigned)
{
    fprintf(stderr, "[message] %s: %s\n", caption ? caption : "", text ? text : "");
    return 1;  // IDOK
}

std::string user_data_dir()
{
    const char* d = getenv("SP2_DATA");
    return d ? std::string(d) + "/" : std::string("./");
}
std::string exe_dir() { return "./"; }
std::string choose_disc_image() { return ""; }

}  // namespace plat
