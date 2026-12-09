// The collection's title menu. On the CD it is a Macromedia Director 8 projector (Paradise.exe):
// a picture with two titles, Sportsman's Paradise and Sportsman's Paradise 2, that light up under
// the mouse and start the chosen title's installer when clicked. This file shows the same menu
// natively: it reads the pictures out of the projector's compressed ("Afterburner") movie and
// starts the games themselves, each in its own process.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

extern "C" {
char* stbi_zlib_decode_malloc_guesssize_headerflag(const char* buffer, int len, int initial_size, int* outlen, int parse_header);
unsigned char* stbi_load_from_memory(const unsigned char* buffer, int len, int* x, int* y, int* comp, int req_comp);
void stbi_image_free(void* p);
}

#ifndef _WIN32
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace menu {

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgb;
};

// ---------------------------------------------------------------------------
// Director "Afterburner" movies: a header of chunks (Fver, Fcdr, ABMP, FGEI) followed by the
// resources, each zlib-compressed; ABMP is the map of resources, and resource 2 (the "initial
// load segment") packs the small ones together.
namespace {

struct Reader {
    const std::vector<uint8_t>& d;
    size_t p;
    bool ok = true;
    uint32_t varint() {
        uint32_t v = 0;
        for (int i = 0; i < 5; i++) {
            if (p >= d.size()) { ok = false; return 0; }
            uint8_t b = d[p++];
            v = (v << 7) | (b & 0x7f);
            if (!(b & 0x80)) return v;
        }
        ok = false;
        return v;
    }
    std::string tag() {  // stored reversed in little-endian files
        if (p + 4 > d.size()) { ok = false; return ""; }
        std::string t{(char)d[p + 3], (char)d[p + 2], (char)d[p + 1], (char)d[p]};
        p += 4;
        return t;
    }
};

std::vector<uint8_t> inflate(const uint8_t* p, size_t n, size_t expected) {
    int outLen = 0;
    char* out = stbi_zlib_decode_malloc_guesssize_headerflag((const char*)p, (int)n, (int)std::max<size_t>(expected, 256), &outLen, 1);
    std::vector<uint8_t> v;
    if (out) {
        v.assign(out, out + outLen);
        free(out);
    }
    return v;
}

struct Res {
    int32_t off;
    uint32_t comp, size;
    std::string tag;
};

}  // namespace

// Returns the JPEG pictures of the movie in resource order.
static bool readMoviePictures(const std::string& path, std::vector<Image>& pics, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
    if (d.size() < 16) { err = "cannot read " + path; return false; }
    size_t off = std::string::npos;
    for (size_t i = 0; i + 12 <= d.size(); i++)
        if (!memcmp(&d[i], "XFIR", 4) && !memcmp(&d[i + 8], "MDGF", 4)) { off = i; break; }
    if (off == std::string::npos) { err = "no compressed Director movie found"; return false; }
    Reader r{d, off + 12};
    if (r.tag() != "Fver") { err = "unexpected movie header"; return false; }
    r.p += r.varint();
    if (r.tag() != "Fcdr") { err = "unexpected movie header"; return false; }
    r.p += r.varint();
    if (r.tag() != "ABMP") { err = "no resource map"; return false; }
    uint32_t abmpLen = r.varint();
    size_t abmpEnd = r.p + abmpLen;
    r.varint();
    uint32_t abmpSize = r.varint();
    if (!r.ok || abmpEnd > d.size()) { err = "bad resource map"; return false; }
    std::vector<uint8_t> abmp = inflate(&d[r.p], abmpEnd - r.p, abmpSize);
    r.p = abmpEnd;
    Reader a{abmp, 0};
    a.varint();
    a.varint();
    uint32_t count = a.varint();
    std::map<uint32_t, Res> res;
    for (uint32_t i = 0; i < count && a.ok; i++) {
        uint32_t id = a.varint();
        Res e;
        e.off = (int32_t)a.varint();
        e.comp = a.varint();
        e.size = a.varint();
        a.varint();  // compression type
        e.tag = a.tag();
        res[id] = e;
    }
    if (!a.ok) { err = "bad resource map"; return false; }
    if (r.tag() != "FGEI") { err = "no resource data"; return false; }
    r.varint();
    size_t body = r.p;
    auto raw = [&](const Res& e, const uint8_t* p) -> std::vector<uint8_t> {
        if (e.comp != e.size) return inflate(p, e.comp, e.size);
        return std::vector<uint8_t>(p, p + e.comp);
    };
    std::map<uint32_t, std::vector<uint8_t>> data;
    auto ils = res.find(2);
    if (ils != res.end() && ils->second.off >= 0 && body + ils->second.off + ils->second.comp <= d.size()) {
        std::vector<uint8_t> seg = raw(ils->second, &d[body + ils->second.off]);
        Reader s{seg, 0};
        while (s.p < seg.size() && s.ok) {
            uint32_t id = s.varint();
            auto it = res.find(id);
            if (it == res.end() || s.p + it->second.comp > seg.size()) break;
            data[id] = raw(it->second, &seg[s.p]);
            s.p += it->second.comp;
        }
    }
    for (auto& kv : res) {
        if (kv.second.tag != "ediM" || data.count(kv.first)) continue;
        if (kv.second.off < 0 || body + kv.second.off + kv.second.comp > d.size()) continue;
        data[kv.first] = raw(kv.second, &d[body + kv.second.off]);
    }
    for (auto& kv : res) {
        if (kv.second.tag != "ediM") continue;
        auto& v = data[kv.first];
        if (v.size() < 4 || v[0] != 0xff || v[1] != 0xd8) continue;  // JPEG only
        int w, h, c;
        unsigned char* px = stbi_load_from_memory(v.data(), (int)v.size(), &w, &h, &c, 3);
        if (!px) continue;
        Image im;
        im.w = w;
        im.h = h;
        im.rgb.assign(px, px + (size_t)w * h * 3);
        stbi_image_free(px);
        pics.push_back(std::move(im));
    }
    return true;
}

// ---------------------------------------------------------------------------
// child processes

std::string selfPath() {
#ifdef _WIN32
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    return fs::path(std::wstring(buf, n)).u8string();
#elif defined(__APPLE__)
    char buf[4096];
    uint32_t n = sizeof buf;
    if (_NSGetExecutablePath(buf, &n) == 0) {
        std::error_code ec;
        fs::path p = fs::canonical(buf, ec);
        return ec ? std::string(buf) : p.string();
    }
    return "";
#else
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec).string();
#endif
}

struct Child {
#ifdef _WIN32
    HANDLE h = nullptr;
#else
    pid_t pid = 0;
#endif
    bool start(const std::string& exe, const std::vector<std::string>& args) {
#ifdef _WIN32
        std::wstring cmd;
        auto quote = [&](const std::string& s) {
            std::wstring w = fs::u8path(s).wstring();
            cmd += L"\"" + w + L"\" ";
        };
        quote(exe);
        for (auto& a : args) quote(a);
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        std::wstring wexe = fs::u8path(exe).wstring();
        if (!CreateProcessW(wexe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
        CloseHandle(pi.hThread);
        h = pi.hProcess;
        return true;
#else
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(exe.c_str()));
        for (auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        return posix_spawn(&pid, exe.c_str(), nullptr, nullptr, argv.data(), environ) == 0;
#endif
    }
    bool running() {
#ifdef _WIN32
        if (!h) return false;
        if (WaitForSingleObject(h, 0) == WAIT_TIMEOUT) return true;
        CloseHandle(h);
        h = nullptr;
        return false;
#else
        if (!pid) return false;
        int st;
        if (waitpid(pid, &st, WNOHANG) == 0) return true;
        pid = 0;
        return false;
#endif
    }
};

// ---------------------------------------------------------------------------

static SDL_Texture* makeTexture(SDL_Renderer* r, const Image& im) {
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, im.w, im.h);
    if (t) SDL_UpdateTexture(t, nullptr, im.rgb.data(), im.w * 3);
    return t;
}

static std::string sp2Executable(const std::string& self) {
    fs::path dir = fs::path(self).parent_path();
    for (const char* n : {"SportsmansParadise2.exe", "SportsmansParadise2", "sportsmans-paradise-2"}) {
        std::error_code ec;
        if (fs::exists(dir / n, ec)) return (dir / n).string();
    }
    return "";
}

bool available(const std::string& dataDir) {
    std::error_code ec;
    return fs::exists(fs::path(dataDir) / "Paradise.exe", ec);
}

// Shows the menu until the window is closed. Returns the process exit code.
int run(const std::string& dataDir) {
    std::vector<Image> pics;
    std::string err;
    if (!readMoviePictures((fs::path(dataDir) / "Paradise.exe").string(), pics, err)) {
        fprintf(stderr, "title menu: %s\n", err.c_str());
        return -1;
    }
    // The background is the full-screen picture right before the four title buttons (normal and
    // lit versions of each); the movie also contains an unused picture from another title.
    int first = -1;
    for (size_t i = 0; i + 3 < pics.size(); i++)
        if (pics[i].h == 130 && pics[i + 1].h == 130 && pics[i + 2].h == 130 && pics[i + 3].h == 130) { first = (int)i; break; }
    int bgi = -1;
    for (int i = first - 1; i >= 0; i--)
        if (pics[i].h >= 590) { bgi = i; break; }
    if (first < 0 || bgi < 0) {
        fprintf(stderr, "title menu: pictures not recognised\n");
        return -1;
    }
    const SDL_Rect stage = {0, 0, 800, 600};
    // Sprite positions on the 800x600 stage, as in the movie's score.
    int bgx = (stage.w - pics[bgi].w) / 2;
    SDL_Rect area[2] = {{bgx + 118, 434, pics[first].w, pics[first].h}, {bgx + 428, 434, pics[first + 2].w, pics[first + 2].h}};

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) return -1;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_Window* win = SDL_CreateWindow("Sportsman's Paradise", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, stage.w, stage.h,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!ren && win) ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) { SDL_Quit(); return -1; }
    SDL_RenderSetLogicalSize(ren, stage.w, stage.h);
    SDL_Texture* bg = makeTexture(ren, pics[bgi]);
    SDL_Texture* btn[4];
    for (int i = 0; i < 4; i++) btn[i] = makeTexture(ren, pics[first + i]);

    std::string self = selfPath();
    std::string disc;
    {
        std::ifstream f(fs::path(dataDir) / "disc.txt");
        std::getline(f, disc);
    }
    Child child;
    int hover = -1, pressed = -1;
    bool quit = false, hidden = false;
    auto hit = [&](int x, int y) {
        for (int i = 0; i < 2; i++)
            if (x >= area[i].x && y >= area[i].y && x < area[i].x + area[i].w && y < area[i].y + area[i].h) return i;
        return -1;
    };
    auto launch = [&](int which) {
        bool ok = false;
        if (which == 0) {
            ok = child.start(self, {"--sp1", "--data", dataDir});
        } else {
            std::string sp2 = sp2Executable(self);
            if (sp2.empty()) {
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Sportsman's Paradise 2",
                    "Sportsman's Paradise 2 isn't part of this download: it is built from the game's source code on your "
                    "CD, which may not be shared. See \"Sportsman's Paradise 2\" in the README to build it on your "
                    "computer with one command.", win);
                return;
            }
            std::vector<std::string> args;
            if (!disc.empty()) args.push_back(disc);
            ok = child.start(sp2, args);
        }
        if (!ok) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sportsman's Paradise", "The game could not be started.", win);
            return;
        }
        SDL_HideWindow(win);
        hidden = true;
    };
    const char* autostart = getenv("SP_MENU_AUTOSTART");  // tests: start a title, quit when it ends
    bool autoDone = false;
    while (!quit) {
        if (autostart && !autoDone) { autoDone = true; launch(atoi(autostart)); if (!hidden) quit = true; }
        SDL_Event ev;
        while (SDL_WaitEventTimeout(&ev, hidden ? 200 : 16)) {
            switch (ev.type) {
                case SDL_QUIT: if (!hidden) quit = true; break;
                case SDL_MOUSEMOTION: hover = hit(ev.motion.x, ev.motion.y); break;
                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_LEAVE) hover = -1;
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (ev.button.button == SDL_BUTTON_LEFT) pressed = hit(ev.button.x, ev.button.y);
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        int h = hit(ev.button.x, ev.button.y);
                        if (h >= 0 && h == pressed && !hidden) launch(h);
                        pressed = -1;
                    }
                    break;
                case SDL_KEYDOWN: {
                    SDL_Keycode k = ev.key.keysym.sym;
                    if (k == SDLK_ESCAPE) quit = true;
                    if (k == SDLK_F11 || (k == SDLK_RETURN && (ev.key.keysym.mod & KMOD_ALT))) {
                        bool fsOn = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                        SDL_SetWindowFullscreen(win, fsOn ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    }
                    break;
                }
            }
            if (quit) break;
        }
        if (hidden && !child.running()) {
            if (autostart) break;
            SDL_ShowWindow(win);
            SDL_RaiseWindow(win);
            hidden = false;
            hover = -1;
        }
        if (hidden) continue;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_Rect bgr = {(stage.w - pics[bgi].w) / 2, 0, pics[bgi].w, pics[bgi].h};
        SDL_RenderCopy(ren, bg, nullptr, &bgr);
        for (int i = 0; i < 2; i++) SDL_RenderCopy(ren, btn[2 * i + (hover == i ? 1 : 0)], nullptr, &area[i]);
        SDL_RenderPresent(ren);
    }
    for (auto* t : btn) SDL_DestroyTexture(t);
    SDL_DestroyTexture(bg);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

// Renders the menu (with one title lit) into a PPM file, for tests without a display.
bool snapshot(const std::string& dataDir, const std::string& out, int lit) {
    std::vector<Image> pics;
    std::string err;
    if (!readMoviePictures((fs::path(dataDir) / "Paradise.exe").string(), pics, err)) return false;
    int first = -1, bgi = -1;
    for (size_t i = 0; i + 3 < pics.size(); i++)
        if (pics[i].h == 130 && pics[i + 1].h == 130 && pics[i + 2].h == 130 && pics[i + 3].h == 130) { first = (int)i; break; }
    for (int i = first - 1; i >= 0; i--)
        if (pics[i].h >= 590) { bgi = i; break; }
    if (first < 0 || bgi < 0) return false;
    std::vector<uint8_t> fb(800 * 600 * 3, 0);
    auto blit = [&](const Image& im, int x0, int y0) {
        for (int y = 0; y < im.h; y++)
            for (int x = 0; x < im.w; x++) {
                int X = x0 + x, Y = y0 + y;
                if (X < 0 || Y < 0 || X >= 800 || Y >= 600) continue;
                memcpy(&fb[(Y * 800 + X) * 3], &im.rgb[(y * im.w + x) * 3], 3);
            }
    };
    blit(pics[bgi], (800 - pics[bgi].w) / 2, 0);
    int bgx = (800 - pics[bgi].w) / 2;
    blit(pics[first + (lit == 0 ? 1 : 0)], bgx + 118, 434);
    blit(pics[first + 2 + (lit == 1 ? 1 : 0)], bgx + 428, 434);
    FILE* f = fopen(out.c_str(), "wb");
    if (!f) return false;
    fprintf(f, "P6\n800 600\n255\n");
    fwrite(fb.data(), 1, fb.size(), f);
    fclose(f);
    return true;
}

}  // namespace menu
