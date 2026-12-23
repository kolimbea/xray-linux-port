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
    check(read_upscaling(ltx) == Upscaling::Dlss, "DLSS without a generation line reads as DLSS");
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

    // the switch of the engine's own shader set
    check(read_ltx_string(ltx, "r__shader_set").empty(), "no shader set chosen yet");
    check(write_ltx_string(ltx, "r__shader_set", "realistic", error), "write the shader set: " + error);
    check(read_ltx_string(ltx, "r__shader_set") == "realistic", "reads realistic");
    check(write_ltx_string(ltx, "r__shader_set", "mods", error), "write the shader set: " + error);
    check(read_ltx_string(ltx, "r__shader_set") == "mods", "reads mods");
    check(get(ltx).find("r__shader_set") == get(ltx).rfind("r__shader_set"), "one line for the shader set");

    // DLSS: r_dlss_quality off would keep it from starting, so the launcher sets Quality; a chosen level is kept
    std::ofstream(ltx, std::ios::app | std::ios::binary) << "r_dlss_quality off\r\n";
    check(write_upscaling(ltx, Upscaling::DlssFrameGeneration, error), "write DLSS + FG: " + error);
    check(read_upscaling(ltx) == Upscaling::DlssFrameGeneration, "reads DLSS + FG");
    check(get(ltx).find("r_upscaler dlss\r\n") != std::string::npos && get(ltx).find("r_frame_generation dlss\r\n") != std::string::npos,
          "DLSS lines: [" + get(ltx) + "]");
    check(get(ltx).find("r_dlss_quality quality\r\n") != std::string::npos && get(ltx).find("r_dlss_quality off") == std::string::npos,
          "r_dlss_quality off -> quality in place");
    {
        std::string t = get(ltx);
        t.replace(t.find("r_dlss_quality quality"), 22, "r_dlss_quality balanced");
        std::ofstream(ltx, std::ios::binary) << t;
    }
    check(write_upscaling(ltx, Upscaling::Dlss, error), "write DLSS: " + error);
    check(read_upscaling(ltx) == Upscaling::Dlss, "reads DLSS");
    check(get(ltx).find("r_dlss_quality balanced\r\n") != std::string::npos, "chosen DLSS quality kept");
    std::ofstream(ltx, std::ios::app | std::ios::binary) << "r_frame_generation dlss4x\r\n";
    check(read_upscaling(ltx) == Upscaling::Other, "DLSS 4x generation reads as Other");
    check(write_upscaling(ltx, Upscaling::Off, error) && read_upscaling(ltx) == Upscaling::Off, "back to Off");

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

    // true PiP (read_true_pip / write_true_pip): the engine's r__true_pip line
    check(!read_true_pip(ltx), "no r__true_pip line reads as off");
    check(write_true_pip(ltx, true, error) && read_true_pip(ltx), "write true PiP on: " + error);
    check(get(ltx).find("r__true_pip 1\r\n") != std::string::npos, "r__true_pip appended, CRLF");
    check(write_true_pip(ltx, false, error) && !read_true_pip(ltx), "write true PiP off: " + error);
    check(get(ltx).find("r__true_pip 0\r\n") != std::string::npos && read_vrs(ltx) == false, "off in place, VRS untouched");

    // realistic scope switches (read_ltx_flag / write_ltx_flag): one line per cvar, others untouched
    check(!read_ltx_flag(ltx, "g_scope_breath"), "no g_scope_breath line reads as off");
    check(write_ltx_flag(ltx, "g_scope_breath", true, error) && read_ltx_flag(ltx, "g_scope_breath"), "breath on: " + error);
    check(write_ltx_flag(ltx, "r__scope_axis", true, error) && read_ltx_flag(ltx, "r__scope_axis"), "axis on: " + error);
    check(write_ltx_flag(ltx, "g_scope_breath", false, error) && !read_ltx_flag(ltx, "g_scope_breath") &&
              read_ltx_flag(ltx, "r__scope_axis") && !read_true_pip(ltx),
          "breath off in place, axis and true PiP untouched");

    // number settings (the scope strength sliders)
    check(read_ltx_float(ltx, "g_scope_sway_breath", 1.f) == 1.f, "a missing number reads as its default");
    check(write_ltx_float(ltx, "g_scope_sway_breath", 0.35f, error) && read_ltx_float(ltx, "g_scope_sway_breath", 1.f) == 0.35f,
          "a number is written and read back: " + error);
    check(get(ltx).find("g_scope_sway_breath 0.35\r\n") != std::string::npos, "written as 0.35 with the file's CRLF");
    std::ofstream(ltx, std::ios::app) << "r__scope_objective abc\r\n";
    check(read_ltx_float(ltx, "r__scope_objective", 0.f) == 0.f,
          "a line that is not a number reads as the default");

    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
