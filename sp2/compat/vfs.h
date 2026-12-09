// Virtual file system: the game's files are read from the original CD
// (an ISO 9660/Joliet image or a folder with its contents); anything the game
// writes goes to a per-user folder that overlays the disc. Paths are
// case-insensitive and may use '\' like the original Windows code.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace vfs {

struct Entry {
    std::string name;
    bool isDir;
    uint64_t size;
    int64_t mtime;
};

// Opens a disc image (.iso, .bin with 2352-byte sectors, or a directory).
bool mount_disc(const std::string& path, std::string* error = NULL);
bool disc_mounted();
std::string disc_path();
void set_user_dir(const std::string& dir);
const std::string& user_dir();

// Path helpers (virtual paths are relative to the disc root, '/' separated).
std::string normalize(const std::string& path);
void set_cwd(const std::string& path);
std::string cwd();

bool exists(const std::string& path);
bool is_dir(const std::string& path);
bool stat(const std::string& path, Entry& out);
bool read_file(const std::string& path, std::vector<uint8_t>& out);
bool write_file(const std::string& path, const void* data, size_t n);
bool remove(const std::string& path);
bool rename(const std::string& from, const std::string& to);
bool make_dir(const std::string& path);
// Lists a directory (disc and user entries merged, user entries win).
bool list(const std::string& dir, std::vector<Entry>& out);
// Real filesystem path for a virtual path in the user folder.
std::string user_path(const std::string& path);
// Canonical-cased virtual path if the file exists on disc or in the user folder.
std::string canonical(const std::string& path);

}
