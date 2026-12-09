#include "vfs.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <map>
#include <mutex>
#include <algorithm>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

namespace vfs {

static std::mutex g_lock;
static std::string g_userDir;
static std::string g_cwd;           // virtual, normalized
static std::string g_discPath;

static std::string lower(const std::string& s) {
    std::string r = s;
    for (auto& c : r) c = (char)tolower((unsigned char)c);
    return r;
}

// ------------------------------------------------------------ disc backends
struct DiscNode {
    std::string name;                 // original case
    bool isDir = false;
    uint32_t lba = 0;
    uint32_t size = 0;
    std::vector<std::string> children; // lowercase full paths
};

class Disc {
public:
    virtual ~Disc() {}
    virtual bool read(const std::string& lpath, std::vector<uint8_t>& out) = 0;
    virtual bool find(const std::string& lpath, DiscNode& n) = 0;
    virtual bool list(const std::string& lpath, std::vector<Entry>& out) = 0;
};

class IsoDisc : public Disc {
public:
    FILE* f = NULL;
    int sectorSize = 2048, dataOffset = 0;
    std::map<std::string, DiscNode> nodes; // key: lowercase path ("" = root)
    ~IsoDisc() { if (f) fclose(f); }
    bool readSectors(uint32_t lba, uint32_t bytes, std::vector<uint8_t>& out) {
        out.resize(bytes);
        uint32_t done = 0;
        while (done < bytes) {
            uint32_t sec = lba + done / 2048;
            uint32_t n = std::min<uint32_t>(2048, bytes - done);
#ifdef _WIN32
            _fseeki64(f, (int64_t)sec * sectorSize + dataOffset, SEEK_SET);
#else
            fseeko(f, (off_t)sec * sectorSize + dataOffset, SEEK_SET);
#endif
            if (fread(out.data() + done, 1, n, f) != n) return false;
            done += n;
        }
        return true;
    }
    bool open(const std::string& path, std::string* err) {
        f = fopen(path.c_str(), "rb");
        if (!f) { if (err) *err = "Cannot open " + path; return false; }
        // Detect raw 2352-byte sectors (BIN) vs cooked 2048 (ISO).
        static const struct { int size, off; } layouts[] = { {2048, 0}, {2352, 16}, {2352, 24} };
        uint8_t buf[2048];
        bool ok = false;
        for (auto& l : layouts) {
            sectorSize = l.size; dataOffset = l.off;
#ifdef _WIN32
            _fseeki64(f, (int64_t)16 * sectorSize + dataOffset, SEEK_SET);
#else
            fseeko(f, (off_t)16 * sectorSize + dataOffset, SEEK_SET);
#endif
            if (fread(buf, 1, 2048, f) == 2048 && buf[0] == 1 && memcmp(buf + 1, "CD001", 5) == 0) { ok = true; break; }
        }
        if (!ok) { if (err) *err = "Not an ISO 9660 image: " + path; return false; }
        // Prefer the Joliet supplementary descriptor for long file names.
        bool joliet = false;
        uint8_t root[34];
        memcpy(root, buf + 156, 34);
        for (uint32_t s = 17; s < 32; s++) {
            std::vector<uint8_t> d;
            if (!readSectors(s, 2048, d)) break;
            if (d[0] == 255) break;
            if (d[0] == 2 && d[88] == 0x25 && d[89] == 0x2F && (d[90] == 0x40 || d[90] == 0x43 || d[90] == 0x45)) {
                memcpy(root, d.data() + 156, 34); joliet = true; break;
            }
        }
        DiscNode r; r.isDir = true; r.name = "";
        r.lba = root[2] | root[3] << 8 | root[4] << 16 | (uint32_t)root[5] << 24;
        r.size = root[10] | root[11] << 8 | root[12] << 16 | (uint32_t)root[13] << 24;
        nodes[""] = r;
        walk("", r.lba, r.size, joliet, 0);
        return true;
    }
    void walk(const std::string& lpath, uint32_t lba, uint32_t size, bool joliet, int depth) {
        if (depth > 16) return;
        std::vector<uint8_t> d;
        if (!readSectors(lba, size, d)) return;
        size_t i = 0;
        while (i < d.size()) {
            uint8_t len = d[i];
            if (len == 0) { i = (i / 2048 + 1) * 2048; continue; }
            if (i + len > d.size()) break;
            const uint8_t* r = &d[i];
            uint32_t el = r[2] | r[3] << 8 | r[4] << 16 | (uint32_t)r[5] << 24;
            uint32_t sz = r[10] | r[11] << 8 | r[12] << 16 | (uint32_t)r[13] << 24;
            uint8_t flags = r[25], nl = r[32];
            i += len;
            if (nl == 1 && (r[33] == 0 || r[33] == 1)) continue;
            std::string name;
            if (joliet) {
                for (int k = 0; k + 1 < nl; k += 2) {
                    unsigned c = (r[33 + k] << 8) | r[34 + k];
                    if (c < 0x80) name += (char)c;
                    else if (c < 0x800) { name += (char)(0xC0 | (c >> 6)); name += (char)(0x80 | (c & 0x3F)); }
                    else { name += (char)(0xE0 | (c >> 12)); name += (char)(0x80 | ((c >> 6) & 0x3F)); name += (char)(0x80 | (c & 0x3F)); }
                }
            } else {
                name.assign((const char*)r + 33, nl);
            }
            size_t semi = name.find(';');
            if (semi != std::string::npos) name.resize(semi);
            if (!joliet && !name.empty() && name.back() == '.') name.pop_back();
            DiscNode n; n.name = name; n.isDir = (flags & 2) != 0; n.lba = el; n.size = sz;
            std::string lp = lpath.empty() ? lower(name) : lpath + "/" + lower(name);
            nodes[lpath].children.push_back(lp);
            nodes[lp] = n;
            if (n.isDir) walk(lp, el, sz, joliet, depth + 1);
        }
    }
    bool read(const std::string& lp, std::vector<uint8_t>& out) override {
        auto it = nodes.find(lp);
        if (it == nodes.end() || it->second.isDir) return false;
        return readSectors(it->second.lba, it->second.size, out);
    }
    bool find(const std::string& lp, DiscNode& n) override {
        auto it = nodes.find(lp);
        if (it == nodes.end()) return false;
        n = it->second; return true;
    }
    bool list(const std::string& lp, std::vector<Entry>& out) override {
        auto it = nodes.find(lp);
        if (it == nodes.end() || !it->second.isDir) return false;
        for (auto& c : it->second.children) {
            auto& n = nodes[c];
            out.push_back(Entry{n.name, n.isDir, n.size, 0});
        }
        return true;
    }
};

// Real directory with case-insensitive lookup.
static bool real_list(const std::string& dir, std::vector<Entry>& out) {
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        Entry e; e.name = fd.cFileName; e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        e.size = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow; e.mtime = 0;
        out.push_back(e);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return true;
#else
    DIR* d = opendir(dir.c_str());
    if (!d) return false;
    while (dirent* de = readdir(d)) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        Entry e; e.name = de->d_name;
        struct stat st;
        std::string full = dir + "/" + de->d_name;
        if (::stat(full.c_str(), &st) == 0) { e.isDir = S_ISDIR(st.st_mode); e.size = st.st_size; e.mtime = st.st_mtime; }
        else { e.isDir = false; e.size = 0; e.mtime = 0; }
        out.push_back(e);
    }
    closedir(d);
    return true;
#endif
}
static char sep() {
#ifdef _WIN32
    return '\\';
#else
    return '/';
#endif
}
// Resolves "a/b/c" (lowercase-insensitive) under base; returns real path or "".
static std::string real_resolve(const std::string& base, const std::string& vpath, bool wantExisting) {
    std::string cur = base;
    if (!cur.empty() && (cur.back() == '/' || cur.back() == '\\')) cur.pop_back();
    if (vpath.empty()) return cur;
    size_t i = 0;
    while (i <= vpath.size()) {
        size_t j = vpath.find('/', i);
        if (j == std::string::npos) j = vpath.size();
        std::string comp = vpath.substr(i, j - i);
        std::vector<Entry> es;
        std::string match;
        if (real_list(cur, es)) {
            for (auto& e : es) if (lower(e.name) == lower(comp)) { match = e.name; break; }
        }
        if (match.empty()) {
            if (wantExisting) return "";
            match = comp;
        }
        cur += sep(); cur += match;
        i = j + 1;
    }
    return cur;
}

class DirDisc : public Disc {
public:
    std::string root;
    bool read(const std::string& lp, std::vector<uint8_t>& out) override {
        std::string p = real_resolve(root, lp, true);
        if (p.empty()) return false;
        FILE* f = fopen(p.c_str(), "rb");
        if (!f) return false;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        out.resize(n > 0 ? n : 0);
        size_t got = n > 0 ? fread(out.data(), 1, n, f) : 0;
        fclose(f);
        return (long)got == n;
    }
    bool find(const std::string& lp, DiscNode& n) override {
        std::string p = real_resolve(root, lp, true);
        if (p.empty()) return false;
        struct stat st;
        if (::stat(p.c_str(), &st) != 0) return false;
        size_t k = p.find_last_of("/\\");
        n.name = k == std::string::npos ? p : p.substr(k + 1);
        n.isDir = (st.st_mode & S_IFDIR) != 0; n.size = (uint32_t)st.st_size;
        return true;
    }
    bool list(const std::string& lp, std::vector<Entry>& out) override {
        std::string p = real_resolve(root, lp, true);
        if (p.empty()) return false;
        return real_list(p, out);
    }
};

static Disc* g_disc = NULL;

bool mount_disc(const std::string& path, std::string* error) {
    std::lock_guard<std::mutex> l(g_lock);
    delete g_disc; g_disc = NULL;
    struct stat st;
    if (::stat(path.c_str(), &st) != 0) { if (error) *error = "Not found: " + path; return false; }
    if (st.st_mode & S_IFDIR) {
        DirDisc* d = new DirDisc; d->root = path; g_disc = d;
    } else {
        std::string p = path;
        // A .cue sheet points at the .bin next to it.
        if (lower(p).size() > 4 && lower(p).substr(p.size() - 4) == ".cue") {
            FILE* f = fopen(p.c_str(), "rb");
            std::string bin;
            if (f) {
                char line[1024];
                while (fgets(line, sizeof line, f)) {
                    const char* q = strchr(line, '"');
                    if (strstr(line, "FILE") && q) { const char* e = strchr(q + 1, '"'); if (e) { bin.assign(q + 1, e - q - 1); break; } }
                }
                fclose(f);
            }
            if (!bin.empty()) {
                size_t k = p.find_last_of("/\\");
                p = (k == std::string::npos ? std::string() : p.substr(0, k + 1)) + bin;
            }
        }
        IsoDisc* d = new IsoDisc;
        if (!d->open(p, error)) { delete d; return false; }
        g_disc = d;
    }
    g_discPath = path;
    return true;
}
bool disc_mounted() { return g_disc != NULL; }
std::string disc_path() { return g_discPath; }
void set_user_dir(const std::string& d) {
    g_userDir = d;
    if (!g_userDir.empty() && g_userDir.back() != '/' && g_userDir.back() != '\\') g_userDir += sep();
}
const std::string& user_dir() { return g_userDir; }

// "C:\\Foo\\..\\Bar\\x.bmp" -> "bar/x.bmp" (relative to the disc root).
std::string normalize(const std::string& in) {
    std::string p = in;
    for (auto& c : p) if (c == '\\') c = '/';
    bool absolute = false;
    if (p.size() >= 2 && p[1] == ':') { p = p.substr(2); absolute = true; }
    if (!p.empty() && p[0] == '/') absolute = true;
    std::vector<std::string> parts;
    if (!absolute && !g_cwd.empty()) {
        size_t i = 0;
        while (i <= g_cwd.size()) { size_t j = g_cwd.find('/', i); if (j == std::string::npos) j = g_cwd.size(); parts.push_back(g_cwd.substr(i, j - i)); i = j + 1; }
    }
    size_t i = 0;
    while (i <= p.size()) {
        size_t j = p.find('/', i);
        if (j == std::string::npos) j = p.size();
        std::string c = p.substr(i, j - i);
        i = j + 1;
        if (c.empty() || c == ".") continue;
        if (c == "..") { if (!parts.empty()) parts.pop_back(); continue; }
        parts.push_back(c);
    }
    std::string r;
    for (size_t k = 0; k < parts.size(); k++) { if (k) r += '/'; r += parts[k]; }
    return r;
}
void set_cwd(const std::string& path) { g_cwd = normalize(path); }
std::string cwd() { return g_cwd; }

static bool user_stat(const std::string& vp, Entry& e) {
    if (g_userDir.empty()) return false;
    std::string p = real_resolve(g_userDir, vp, true);
    if (p.empty()) return false;
    struct stat st;
    if (::stat(p.c_str(), &st) != 0) return false;
    size_t k = vp.find_last_of('/');
    e.name = k == std::string::npos ? vp : vp.substr(k + 1);
    e.isDir = (st.st_mode & S_IFDIR) != 0; e.size = st.st_size; e.mtime = st.st_mtime;
    return true;
}
// Tries the path, then (for absolute paths from the original install) with
// leading directories removed, so "C:\\Sportsman's Paradise 2\\Maps\\x" works.
static std::string locate(const std::string& path, Entry* out) {
    std::string vp = normalize(path);
    for (int attempt = 0; attempt < 4; attempt++) {
        Entry e;
        if (user_stat(vp, e)) { if (out) *out = e; return vp; }
        DiscNode n;
        if (g_disc && g_disc->find(lower(vp), n)) {
            if (out) { out->name = n.name; out->isDir = n.isDir; out->size = n.size; out->mtime = 0; }
            return vp;
        }
        // The catalog refers to "Sounds\..." while the CD keeps them in "Sound".
        if (g_disc && lower(vp).compare(0, 7, "sounds/") == 0) {
            std::string alt = "Sound/" + vp.substr(7);
            if (g_disc->find(lower(alt), n)) {
                if (out) { out->name = n.name; out->isDir = n.isDir; out->size = n.size; out->mtime = 0; }
                return alt;
            }
        }
        size_t k = vp.find('/');
        if (k == std::string::npos) break;
        vp = vp.substr(k + 1);
    }
    return "";
}

bool exists(const std::string& path) { std::lock_guard<std::mutex> l(g_lock); return !locate(path, NULL).empty() || normalize(path).empty(); }
bool is_dir(const std::string& path) {
    std::lock_guard<std::mutex> l(g_lock);
    if (normalize(path).empty()) return true;
    Entry e; return !locate(path, &e).empty() && e.isDir;
}
bool stat(const std::string& path, Entry& out) { std::lock_guard<std::mutex> l(g_lock); return !locate(path, &out).empty(); }

bool read_file(const std::string& path, std::vector<uint8_t>& out) {
    std::lock_guard<std::mutex> l(g_lock);
    Entry e;
    std::string vp = locate(path, &e);
    if (vp.empty() || e.isDir) return false;
    if (!g_userDir.empty()) {
        std::string p = real_resolve(g_userDir, vp, true);
        if (!p.empty()) {
            FILE* f = fopen(p.c_str(), "rb");
            if (f) {
                fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
                out.resize(n > 0 ? n : 0);
                size_t got = n > 0 ? fread(out.data(), 1, n, f) : 0;
                fclose(f);
                return (long)got == n;
            }
        }
    }
    return g_disc && g_disc->read(lower(vp), out);
}

static void make_dirs_for(const std::string& real) {
    for (size_t i = 1; i < real.size(); i++) {
        if (real[i] == '/' || real[i] == '\\') {
            std::string d = real.substr(0, i);
            if (d.size() == 2 && d[1] == ':') continue;
#ifdef _WIN32
            _mkdir(d.c_str());
#else
            mkdir(d.c_str(), 0755);
#endif
        }
    }
}
std::string user_path(const std::string& path) {
    std::string vp = normalize(path);
    // Keep the disc's spelling for files that exist there.
    std::string canon;
    {
        std::string cur, acc;
        size_t i = 0;
        while (i <= vp.size() && !vp.empty()) {
            size_t j = vp.find('/', i); if (j == std::string::npos) j = vp.size();
            std::string comp = vp.substr(i, j - i);
            acc = acc.empty() ? comp : acc + "/" + comp;
            DiscNode n;
            if (g_disc && g_disc->find(lower(acc), n)) comp = n.name;
            canon = canon.empty() ? comp : canon + "/" + comp;
            i = j + 1;
        }
    }
    std::string p = real_resolve(g_userDir, canon, false);
    return p;
}
bool write_file(const std::string& path, const void* data, size_t n) {
    std::lock_guard<std::mutex> l(g_lock);
    if (g_userDir.empty()) return false;
    std::string p = user_path(path);
    make_dirs_for(p);
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = n == 0 || fwrite(data, 1, n, f) == n;
    fclose(f);
    return ok;
}
bool remove(const std::string& path) {
    std::lock_guard<std::mutex> l(g_lock);
    if (g_userDir.empty()) return false;
    std::string p = real_resolve(g_userDir, normalize(path), true);
    if (p.empty()) return false;
    return ::remove(p.c_str()) == 0;
}
bool rename(const std::string& from, const std::string& to) {
    std::vector<uint8_t> d;
    if (!read_file(from, d)) return false;
    if (!write_file(to, d.data(), d.size())) return false;
    remove(from);
    return true;
}
bool make_dir(const std::string& path) {
    std::lock_guard<std::mutex> l(g_lock);
    if (g_userDir.empty()) return false;
    std::string p = user_path(path) + sep();
    make_dirs_for(p);
    return true;
}
bool list(const std::string& dir, std::vector<Entry>& out) {
    std::lock_guard<std::mutex> l(g_lock);
    std::string vp = normalize(dir);
    std::vector<Entry> disc, user;
    bool any = false;
    if (g_disc && g_disc->list(lower(vp), disc)) any = true;
    if (!g_userDir.empty()) {
        std::string p = real_resolve(g_userDir, vp, true);
        if (!p.empty() && real_list(p, user)) any = true;
    }
    std::map<std::string, Entry> merged;
    for (auto& e : disc) merged[lower(e.name)] = e;
    for (auto& e : user) merged[lower(e.name)] = e;
    out.clear();
    for (auto& kv : merged) out.push_back(kv.second);
    return any;
}
std::string canonical(const std::string& path) {
    std::lock_guard<std::mutex> l(g_lock);
    return locate(path, NULL);
}

}
