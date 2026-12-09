// Launcher upscaling and VRS settings (tools/launcher core.cpp read_/write_upscaling, read_/write_vrs): the two console lines of
// the player's user.ltx are replaced in place, appended when missing, line endings kept, other lines untouched.
//   clang++ -std=c++20 -Itools/launcher -Ibuild/launcher/gen tests/launcher_upscaling.cpp tools/launcher/core.cpp \
//       tools/launcher/mods_index.cpp tools/launcher/mo2.cpp -o launcher_upscaling
//   ./launcher_upscaling <empty scratch dir>   (exit code 0 = pass)
#include "core.h"

#include <cstdio>
#include <fstream>

using namespace launcher;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static std::string get(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    const fs::path dir = argv[1];
    std::string error;

    // GAMMA's file: CRLF, DLSS chosen in the game, no frame generation line yet
    const fs::path ltx = dir / "appdata" / "user.ltx";
    fs::create_directories(ltx.parent_path());
    std::ofstream(ltx, std::ios::binary) << "r_upscaler dlss\r\nr_upscaler_automipmap 1\r\nvid_mode 1600x900\r\n";
    check(read_upscaling(ltx) == Upscaling::Other, "DLSS reads as Other");
    check(!write_upscaling(ltx, Upscaling::Other, error), "Other is not written");

    check(write_upscaling(ltx, Upscaling::FsrFrameGeneration, error), "write FSR + FG: " + error);
    check(get(ltx) == "r_upscaler fsr3\r\nr_upscaler_automipmap 1\r\nvid_mode 1600x900\r\nr_frame_generation fsr\r\n",
          "replaced in place, appended, CRLF kept: [" + get(ltx) + "]");
    check(read_upscaling(ltx) == Upscaling::FsrFrameGeneration, "reads FSR + FG");

    check(write_upscaling(ltx, Upscaling::Fsr, error), "write FSR: " + error);
    check(read_upscaling(ltx) == Upscaling::Fsr, "reads FSR");
    check(write_upscaling(ltx, Upscaling::Off, error), "write Off: " + error);
    check(read_upscaling(ltx) == Upscaling::Off, "reads Off");
    check(get(ltx).find("r_upscaler_automipmap 1\r\n") != std::string::npos, "other upscaler line untouched");

    // first start: no user.ltx yet
    const fs::path fresh = dir / "fresh" / "user.ltx";
    check(read_upscaling(fresh) == Upscaling::Other, "missing file reads as Other");
    check(write_upscaling(fresh, Upscaling::Fsr, error), "write into a missing file: " + error);
    check(get(fresh) == "r_upscaler fsr3\nr_frame_generation off\n", "new file, LF: [" + get(fresh) + "]");
    check(!fs::exists(fresh.string() + ".tmp"), "no temp file left");

    // variable rate shading (read_vrs / write_vrs): the engine's r__vrs line
    check(!read_vrs(ltx), "no r__vrs line reads as off");
    check(write_vrs(ltx, true, error), "write VRS on: " + error);
    check(read_vrs(ltx), "reads VRS on");
    check(get(ltx).find("r__vrs " + std::to_string(kVrsMask) + "\r\n") != std::string::npos, "r__vrs appended, CRLF");
    std::ofstream(ltx, std::ios::app | std::ios::binary) << "r__vrs_other 1\r\n";
    check(write_vrs(ltx, false, error), "write VRS off: " + error);
    check(!read_vrs(ltx) && get(ltx).find("r__vrs 0\r\n") != std::string::npos, "VRS off in place");
    check(get(ltx).find("r__vrs_other 1\r\n") != std::string::npos, "longer key untouched");
    check(read_upscaling(ltx) == Upscaling::Off, "upscaling lines untouched");

    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
