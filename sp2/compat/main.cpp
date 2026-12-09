// Program entry: finds the Sportsman's Paradise CD image, mounts it, opens
// the window and runs the original MFC application object.
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <fstream>
#include "vfs.h"
#include "platform.h"
#include "afxwin.h"

static std::string ReadLine(const std::string& path)
{
    std::ifstream in(path);
    std::string s;
    std::getline(in, s);
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
    return s;
}

static bool TryMount(const std::string& path)
{
    if (path.empty()) return false;
    std::string err;
    if (vfs::mount_disc(path, &err)) {
        // The game's own files sit at the root of the CD.
        if (vfs::exists("Sportsman's Paradise 2.cat")) return true;
        fprintf(stderr, "%s is not the Sportsman's Paradise CD\n", path.c_str());
        return false;
    }
    fprintf(stderr, "Cannot open %s: %s\n", path.c_str(), err.c_str());
    return false;
}

static std::string FindDisc(int argc, char** argv)
{
    std::string remembered = plat::user_data_dir() + "disc_location.txt";
    std::vector<std::string> candidates;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a.size() && a[0] != '-') candidates.push_back(a);
    }
    if (const char* e = getenv("SP2_ISO")) candidates.push_back(e);
    candidates.push_back(ReadLine(remembered));
    std::vector<std::string> dirs = {plat::exe_dir()};
    // In a macOS app bundle, also look next to the .app.
    size_t app = dirs[0].find(".app/Contents/");
    if (app != std::string::npos) {
        size_t slash = dirs[0].rfind('/', app);
        dirs.push_back(slash == std::string::npos ? std::string("./") : dirs[0].substr(0, slash + 1));
    }
    for (const std::string& d : dirs)
        for (const char* n : {"SportsmansParadise.iso", "Sportsmans Paradise.iso", "SPORTSMANS_PARADISE.iso", "disc.iso", "disc"})
            candidates.push_back(d + n);
    for (auto& c : candidates)
        if (TryMount(c)) return c;
    for (;;) {
        std::string pick = plat::choose_disc_image();
        if (pick.empty()) return "";
        if (TryMount(pick)) {
            std::ofstream(remembered) << pick << "\n";
            return pick;
        }
        plat::message_box("That file is not the Sportsman's Paradise CD image (an .iso).",
                          "Sportsman's Paradise", 0);
    }
}

#ifdef _WIN32
#include <windows.h>
#undef main
#endif

extern "C" int main(int argc, char** argv)
{
    if (!plat::init("Sportsman's Paradise 2", 640, 480)) {
        fprintf(stderr, "Unable to open a window\n");
        return 1;
    }
    vfs::set_user_dir(plat::user_data_dir());
    std::string disc = FindDisc(argc, argv);
    if (disc.empty()) {
        plat::message_box("Sportsman's Paradise needs its CD image (.iso) to run.", "Sportsman's Paradise", 0);
        plat::shutdown();
        return 1;
    }
    vfs::set_cwd("");
    CWinApp* app = AfxGetApp();
    if (!app) {
        fprintf(stderr, "No application object\n");
        return 1;
    }
    int rc = 0;
    if (app->InitInstance()) rc = app->Run();
    else rc = app->ExitInstance();
    plat::shutdown();
    return rc;
}
