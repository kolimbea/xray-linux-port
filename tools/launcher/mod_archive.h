// Mod archives (zip, 7z, rar, tar.*) through libarchive, for the Mods page's installs. Archives are
// downloads from anywhere: nothing in one is ever run, and a path that would leave the target folder or a
// link is refused.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace launcher::archive
{
    namespace fs = std::filesystem;

    struct Item
    {
        std::string path; // '/'-separated, no "./" and no trailing '/'
        bool dir = false;
        uint64_t size = 0;
    };

    // The entries, folders included even when the archive only implies them. Fails on an unreadable or
    // password-protected archive and on unsafe paths (absolute, "..").
    bool list(const fs::path &file, std::vector<Item> &out, std::string &error);

    // Extracts the files under `prefix` (a folder of the archive; "" = everything) into `dest`, without the
    // prefix. Folders and files whose names differ only in case from ones already there are merged into
    // those, as on Windows where the mods are made. progress(done bytes, total bytes) returning false
    // cancels; returns false on any error or a cancel (what was written stays, the caller drops `dest`).
    bool extract(const fs::path &file, const std::string &prefix, const fs::path &dest, std::string &error,
                 const std::function<bool(uint64_t done, uint64_t total)> &progress = {});

    // One file of the archive into memory (at most `limit` bytes; the path compared without regard to case).
    bool read_file(const fs::path &file, const std::string &path, std::string &out, std::string &error, size_t limit = 16 << 20);

    // "a\b/./c/" -> "a/b/c"; false for an absolute path or one with ".."
    bool clean_path(std::string &path);

    // Paths under `root` resolved without regard to case, as on Windows: "Gamedata/x" lands in an existing
    // "gamedata" folder. Remembers each folder's names, so placing thousands of files stays fast.
    class CaseTree
    {
    public:
        explicit CaseTree(fs::path root) : root_(std::move(root)) {}
        // the path for `rel` ('/'-separated, clean), its folders created; `dir`: rel itself is a folder
        fs::path place(const std::string &rel, bool dir, std::error_code &ec);
        // the existing path for `rel`, or empty
        fs::path find(const std::string &rel);

    private:
        std::map<std::string, std::string> &names(const fs::path &folder);
        fs::path root_;
        std::map<fs::path, std::map<std::string, std::string>> names_; // folder -> lower-case name -> name
    };
} // namespace launcher::archive
