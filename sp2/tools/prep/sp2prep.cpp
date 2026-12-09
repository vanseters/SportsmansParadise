// sp2prep: prepares the game sources for the build from the user's own
// Sportsman's Paradise CD. It reads the original C++ sources (Source/) and
// the engine headers (Source/AppHeaders/) from the disc image, applies the
// port's patches and writes the string table from TH2.rc.
//
//   sp2prep <disc image or folder> <patch dir> <output dir>
//
// Output: <out>/game/*.cpp|h, <out>/engine/include/*.h|inl, <out>/strings.cpp
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define MKDIR(p) _mkdir(p)
#else
#include <dirent.h>
#define MKDIR(p) mkdir(p, 0755)
#endif
#include "../../compat/vfs.h"

typedef std::vector<std::string> Lines;

static void Die(const std::string& m)
{
    fprintf(stderr, "sp2prep: %s\n", m.c_str());
    exit(1);
}

static std::string Lower(std::string s)
{
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static bool EndsWith(const std::string& s, const char* e)
{
    size_t n = strlen(e);
    return s.size() >= n && Lower(s.substr(s.size() - n)) == e;
}

// LF line endings and a final newline, as the patches expect.
static Lines SplitText(const std::vector<uint8_t>& d)
{
    Lines out;
    std::string cur;
    for (size_t i = 0; i < d.size(); i++) {
        char c = (char)d[i];
        if (c == '\r') {
            if (i + 1 < d.size() && d[i + 1] == '\n') continue;
            c = '\n';
        }
        if (c == '\n') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

static bool ReadReal(const std::string& path, std::vector<uint8_t>& d)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d.resize(n > 0 ? (size_t)n : 0);
    size_t got = n > 0 ? fread(d.data(), 1, (size_t)n, f) : 0;
    fclose(f);
    return got == d.size();
}

static void WriteLines(const std::string& path, const Lines& l)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) Die("cannot write " + path);
    for (const std::string& s : l) {
        fwrite(s.data(), 1, s.size(), f);
        fputc('\n', f);
    }
    fclose(f);
}

static void MakeDirs(const std::string& p)
{
    std::string cur;
    for (size_t i = 0; i < p.size(); i++) {
        cur += p[i];
        if ((p[i] == '/' || p[i] == '\\') && cur.size() > 1) MKDIR(cur.c_str());
    }
    MKDIR(p.c_str());
}

static std::vector<std::string> ListReal(const std::string& dir)
{
    std::vector<std::string> out;
#ifdef _WIN32
    // Patch folders are listed through the C runtime on Windows.
    struct _finddata_t fd;
    intptr_t h = _findfirst((dir + "\\*").c_str(), &fd);
    if (h != -1) {
        do {
            if (!(fd.attrib & _A_SUBDIR)) out.push_back(fd.name);
        } while (_findnext(h, &fd) == 0);
        _findclose(h);
    }
#else
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d))
        if (e->d_name[0] != '.') out.push_back(e->d_name);
    closedir(d);
#endif
    std::sort(out.begin(), out.end());
    return out;
}

// Applies a single-file unified diff. Hunks are matched at their stated
// position first and otherwise searched for nearby.
static bool ApplyPatch(Lines& text, const Lines& patch, std::string& err)
{
    size_t i = 0;
    long shift = 0;
    while (i < patch.size() && patch[i].compare(0, 2, "@@") != 0) i++;
    while (i < patch.size()) {
        int oldStart = 0, oldLen = 1, newStart = 0, newLen = 1;
        const char* h = patch[i].c_str();
        if (sscanf(h, "@@ -%d,%d +%d,%d @@", &oldStart, &oldLen, &newStart, &newLen) < 4) {
            oldLen = newLen = 1;
            if (sscanf(h, "@@ -%d +%d,%d @@", &oldStart, &newStart, &newLen) < 3 &&
                sscanf(h, "@@ -%d,%d +%d @@", &oldStart, &oldLen, &newStart) < 3 && sscanf(h, "@@ -%d +%d @@", &oldStart, &newStart) < 2) {
                err = "bad hunk header: " + patch[i];
                return false;
            }
        }
        i++;
        Lines before, after;
        for (; i < patch.size() && patch[i].compare(0, 2, "@@") != 0; i++) {
            const std::string& l = patch[i];
            if (l.empty()) {
                before.push_back("");
                after.push_back("");
                continue;
            }
            if (l[0] == '\\') continue;
            std::string body = l.substr(1);
            if (l[0] == ' ') {
                before.push_back(body);
                after.push_back(body);
            } else if (l[0] == '-') {
                before.push_back(body);
            } else if (l[0] == '+') {
                after.push_back(body);
            }
        }
        long want = (oldLen == 0 ? oldStart : oldStart - 1) + shift;
        auto matches = [&](long at) {
            if (at < 0 || at + (long)before.size() > (long)text.size()) return false;
            for (size_t k = 0; k < before.size(); k++)
                if (text[at + k] != before[k]) return false;
            return true;
        };
        long found = -1;
        for (long d = 0; d < 2000 && found < 0; d++) {
            if (matches(want + d)) found = want + d;
            else if (d && matches(want - d)) found = want - d;
        }
        if (found < 0) {
            char b[64];
            snprintf(b, sizeof(b), "hunk at line %d does not match", oldStart);
            err = b;
            return false;
        }
        text.erase(text.begin() + found, text.begin() + found + before.size());
        text.insert(text.begin() + found, after.begin(), after.end());
        shift += (long)after.size() - (long)before.size();
    }
    return true;
}

// ---------------------------------------------------------------- strings
static std::string CEscape(const std::string& s)
{
    std::string r;
    for (unsigned char c : s) {
        if (c == '"') r += "\\\"";
        else if (c < 32 || c > 126) {
            char b[8];
            snprintf(b, sizeof(b), "\\%03o", c);
            r += b;
        } else r += (char)c;
    }
    return r;
}

static void WriteStrings(const Lines& rc, const Lines& hdr, const std::string& out)
{
    std::map<std::string, unsigned> ids;
    for (const std::string& l : hdr) {
        char name[256], val[64];
        if (sscanf(l.c_str(), " #define %255s %63s", name, val) == 2) ids[name] = (unsigned)strtoul(val, NULL, 0);
    }
    ids["AFX_IDS_APP_TITLE"] = 0xE000;
    ids["AFX_IDS_IDLEMESSAGE"] = 0xE001;
    std::vector<std::pair<unsigned, std::string>> entries;
    bool inTable = false, inBlock = false;
    for (size_t i = 0; i < rc.size(); i++) {
        std::string l = rc[i];
        size_t p = l.find_first_not_of(" \t");
        std::string t = p == std::string::npos ? "" : l.substr(p);
        if (!inTable) {
            if (t.compare(0, 11, "STRINGTABLE") == 0) inTable = true;
            continue;
        }
        if (!inBlock) {
            if (t == "BEGIN" || t == "{") inBlock = true;
            continue;
        }
        if (t == "END" || t == "}") {
            inTable = inBlock = false;
            continue;
        }
        // NAME [,] "text" ["more"]...
        size_t n = 0;
        while (n < t.size() && (isalnum((unsigned char)t[n]) || t[n] == '_')) n++;
        if (!n) continue;
        std::string name = t.substr(0, n);
        std::string rest = t.substr(n);
        size_t q = rest.find('"');
        if (q == std::string::npos) {
            // The text may start on the next line.
            if (i + 1 < rc.size()) {
                rest = rc[++i];
                q = rest.find('"');
            }
            if (q == std::string::npos) continue;
        }
        std::string s;
        size_t k = q;
        while (k < rest.size() && rest[k] == '"') {
            k++;
            for (; k < rest.size(); k++) {
                if (rest[k] == '"') {
                    if (k + 1 < rest.size() && rest[k + 1] == '"') {
                        s += '"';
                        k++;
                        continue;
                    }
                    break;
                }
                s += rest[k];
            }
            k++;
            while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t')) k++;
        }
        auto it = ids.find(name);
        if (it == ids.end()) continue;
        entries.push_back(std::make_pair(it->second, s));
    }
    FILE* f = fopen(out.c_str(), "wb");
    if (!f) Die("cannot write " + out);
    fprintf(f, "// Generated by sp2prep from TH2.rc\n#include <stddef.h>\nstruct StringEntry { unsigned id; const char* text; };\n");
    fprintf(f, "extern const StringEntry g_sp2StringTable[] = {\n");
    for (auto& e : entries) fprintf(f, "    {%u, \"%s\"},\n", e.first, CEscape(e.second).c_str());
    fprintf(f, "};\nextern const int g_sp2StringCount = %d;\n", (int)entries.size());
    fclose(f);
    printf("sp2prep: %d strings\n", (int)entries.size());
}

// ---------------------------------------------------------------- main
static int CopySet(const std::string& discDir, const std::string& outDir, const std::string& patchDir, const char* const* exts)
{
    MakeDirs(outDir);
    std::vector<vfs::Entry> ents;
    if (!vfs::list(discDir, ents)) Die("the disc has no " + discDir + " folder");
    std::map<std::string, std::string> written;
    int n = 0;
    for (const vfs::Entry& e : ents) {
        if (e.isDir) continue;
        bool want = false;
        for (const char* const* x = exts; *x; x++)
            if (EndsWith(e.name, *x)) want = true;
        if (!want) continue;
        std::vector<uint8_t> d;
        if (!vfs::read_file(discDir + "/" + e.name, d)) Die("cannot read " + e.name);
        Lines text = SplitText(d);
        std::vector<uint8_t> p;
        std::string patch = patchDir + "/" + e.name + ".diff";
        if (ReadReal(patch, p)) {
            std::string err;
            if (!ApplyPatch(text, SplitText(p), err)) Die(e.name + ": " + err + " (is this the same CD release?)");
        }
        WriteLines(outDir + "/" + e.name, text);
        written[Lower(e.name)] = e.name;
        n++;
    }
    // Every patch must have found its file.
    for (const std::string& p : ListReal(patchDir)) {
        if (!EndsWith(p, ".diff")) continue;
        std::string name = p.substr(0, p.size() - 5);
        if (!written.count(Lower(name))) Die("the disc is missing " + discDir + "/" + name);
    }
    return n;
}

int main(int argc, char** argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: sp2prep <disc image or folder> <patch dir> <output dir>\n");
        return 2;
    }
    std::string err;
    if (!vfs::mount_disc(argv[1], &err)) Die("cannot open " + std::string(argv[1]) + ": " + err);
    if (!vfs::exists("Sportsman's Paradise 2.cat")) Die(std::string(argv[1]) + " is not the Sportsman's Paradise CD");
    std::string patches = argv[2], out = argv[3];
    static const char* const srcExt[] = {".cpp", ".h", NULL};
    static const char* const hdrExt[] = {".h", ".inl", NULL};
    int a = CopySet("Source", out + "/game", patches + "/game", srcExt);
    int b = CopySet("Source/AppHeaders", out + "/engine/include", patches + "/engine", hdrExt);
    printf("sp2prep: %d game files, %d engine headers\n", a, b);
    std::vector<uint8_t> rc, hdr;
    if (!vfs::read_file("Source/TH2.rc", rc) || !vfs::read_file("Source/resource.h", hdr)) Die("TH2.rc or resource.h missing");
    WriteStrings(SplitText(rc), SplitText(hdr), out + "/strings.cpp");
    FILE* stamp = fopen((out + "/prep.stamp").c_str(), "wb");
    if (stamp) {
        fprintf(stamp, "%s\n", argv[1]);
        fclose(stamp);
    }
    return 0;
}
