// Saves of the launcher's Mods page (tools/launcher/saves.cpp): DXT thumbnails decoded, saves grouped and
// sorted, the Proton game's saves imported without overwriting, a save moved to the trash.
//   clang++ -std=c++20 -Itools/launcher tests/launcher_saves.cpp tools/launcher/saves.cpp -o launcher_saves
//   ./launcher_saves <empty scratch dir> [real .dds thumbnails, read only...]
#include "saves.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>

using namespace launcher::saves;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static void put(const fs::path &p, const std::string &text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static std::string get(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}
// a 4x4 DDS with one block
static std::string dds(const char *fourcc, const std::string &block)
{
    std::string d(128, '\0');
    d.replace(0, 4, "DDS ");
    d[12] = 4, d[16] = 4;
    d.replace(84, 4, fourcc);
    return d + block;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: launcher_saves <empty scratch dir> [real .dds...]\n"), 2;
    const fs::path dir = fs::absolute(argv[1]);
    std::string err;
    int w = 0, h = 0;
    std::vector<uint8_t> px;

    // red (0xF800) and blue (0x001F); indices: pixel 0 -> c0, pixel 1 -> c1, pixel 2 -> 2/3 c0 + 1/3 c1, rest 0
    const std::string four = std::string("\x00\xF8\x1F\x00", 4) + std::string("\x24\x00\x00\x00", 4);
    check(decode_dds(dds("DXT1", four), w, h, px, err) && w == 4 && h == 4, "DXT1 decodes: " + err);
    check(px[0] == 255 && px[2] == 0 && px[3] == 255, "pixel 0 red");
    check(px[4] == 0 && px[6] == 255, "pixel 1 blue");
    check(px[8] == 170 && px[10] == 85, "pixel 2 between them");
    // c0 < c1: three colours and transparent black (index 3)
    const std::string three = std::string("\x1F\x00\x00\xF8", 4) + std::string("\x03\x00\x00\x00", 4);
    check(decode_dds(dds("DXT1", three), w, h, px, err) && px[3] == 0, "DXT1 transparent texel");
    check(decode_dds(dds("DXT5", std::string(8, '\xff') + four), w, h, px, err) && px[0] == 255 && px[3] == 255, "DXT5 colour");
    check(!decode_dds(dds("DXT1", "x"), w, h, px, err), "a short file refused");
    check(!decode_dds("nope", w, h, px, err), "not a DDS");

    // saves
    const fs::path native = dir / "native", proton = dir / "proton";
    put(native / "Ivan - quicksave.scop", "n1");
    put(native / "Ivan - quicksave.scoc", "n1c");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    put(native / "Ivan - autosave.scop", "n2");
    put(native / "Ivan - autosave.dds", dds("DXT1", four));
    put(native / "notes.txt", "x");
    auto l = list(native);
    check(l.size() == 2 && l[0].title == "autosave" && l[0].character == "Ivan", "grouped by name, newest first");
    check(l.size() == 2 && l[1].size == 5 && files_of(l[1]).size() == 2, "the files of a save");

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    put(proton / "Ivan - quicksave.scop", "p1"); // same name: the native one stays
    put(proton / "Vanya - old.scop", "p2");
    put(proton / "Vanya - old.scoc", "p2c");
    put(proton / "Vanya - old.dds", "p2d");
    std::vector<std::string> copied;
    check(import(proton, native, copied, err) && copied == std::vector<std::string>{"Vanya - old"}, "imported the new one: " + err);
    check(get(native / "Ivan - quicksave.scop") == "n1" && get(native / "Vanya - old.dds") == "p2d", "nothing overwritten, all parts copied");
    check(import(proton, native, copied, err) && copied.empty(), "importing again copies nothing");
    check(fs::last_write_time(native / "Vanya - old.scop") == fs::last_write_time(proton / "Vanya - old.scop"), "the save's time kept");

    l = list(native);
    Save old;
    for (const auto &s : l)
        if (s.name == "Vanya - old")
            old = s;
    check(remove(old, dir / "trash", err) && !fs::exists(native / "Vanya - old.scop") && !fs::exists(native / "Vanya - old.dds"), "removed: " + err);
    size_t trashed = 0;
    for (const auto &e : fs::recursive_directory_iterator(dir / "trash"))
        trashed += e.is_regular_file();
    check(trashed == 3, "its three files in the trash");

    for (int i = 2; i < argc; ++i)
    {
        const bool ok = decode_dds(get(argv[i]), w, h, px, err);
        check(ok, std::string("real thumbnail: ") + argv[i] + ": " + err);
        if (ok)
        {
            unsigned long sum = 0;
            for (size_t k = 0; k < px.size(); k += 4)
                sum += px[k] + px[k + 1] + px[k + 2];
            std::printf("%s: %dx%d, mean %.1f\n", fs::path(argv[i]).filename().c_str(), w, h, double(sum) / double(px.size() / 4 * 3));
        }
    }
    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
