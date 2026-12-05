// The game's saves for the launcher's Mods page: the native game's list, their thumbnails, removing one,
// and bringing over the saves of the Windows game under Proton. No UI here.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace launcher::saves
{
    namespace fs = std::filesystem;

    // one save: <name>.scop with its .scoc and .dds thumbnail beside it
    struct Save
    {
        std::string name;      // the file name without extension: "<character> - <save>"
        std::string character; // before " - " (empty when the name has none)
        std::string title;     // after it
        fs::path scop;
        int64_t time = 0;  // the .scop's modification time, seconds since the epoch
        uint64_t size = 0; // of all its files
    };
    std::vector<Save> list(const fs::path &folder);   // newest first
    std::vector<fs::path> files_of(const Save &save); // the files that exist of .scop, .scoc, .dds

    // A DDS image the game writes as a save thumbnail (DXT1, also DXT3/DXT5 colour) to RGBA8.
    bool decode_dds(const std::string &data, int &width, int &height, std::vector<uint8_t> &rgba, std::string &error);

    // Copies the saves of `from` that `to` does not have (by name); returns the names copied.
    bool import(const fs::path &from, const fs::path &to, std::vector<std::string> &copied, std::string &error);
    // Moves the save's files into `trash` (a folder of the launcher).
    bool remove(const Save &save, const fs::path &trash, std::string &error);
} // namespace launcher::saves
