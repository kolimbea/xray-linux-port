// Launcher overlay with mods.txt (tools/launcher core.cpp build_overlay): replace / disable / top /
// drop-anomaly-gamedata over a stand-in Anomaly + MO2 instance, the rebuild stamp, and the errors; the
// Mods page's conflicts over the same layers (mods_index.cpp).
//   clang++ -std=c++20 -Itools/launcher -Ibuild/launcher/gen tests/launcher_overlay.cpp tools/launcher/core.cpp tools/launcher/mods_index.cpp \
//       tools/launcher/mo2.cpp -o launcher_overlay
//   ./launcher_overlay <empty scratch dir>   (exit code 0 = pass)
#include "core.h"
#include "mods_index.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

using namespace launcher;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static void put(const fs::path &p, const std::string &text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p) << text;
}
// the file the game sees at `rel` comes from `layer` (a link into that layer)
static std::error_code &ec_unused()
{
    static std::error_code ec;
    return ec;
}

static bool from(const std::string &rel, const fs::path &layer)
{
    std::error_code ec;
    const fs::path p = game_dir() / rel;
    if (!fs::is_symlink(p, ec))
        return false;
    // a mod's files are reached through the launcher's copy of the instance (a link to the original mod
    // until the launcher changes it), so the file is compared, not the link's text
    return fs::canonical(p, ec).string().rfind(fs::canonical(layer, ec).string() + "/", 0) == 0;
}

static std::string read_all(const fs::path &p)
{
    std::ifstream f(p);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: launcher_overlay <empty scratch dir>\n"), 2;
    const fs::path dir = fs::absolute(argv[1]);
    setenv("XDG_DATA_HOME", (dir / "data").c_str(), 1);

    const fs::path an = dir / "anomaly", mo2 = dir / "mo2", mods = mo2 / "mods";
    put(an / "fsgame.ltx", "fs\n");
    put(an / "gamedata" / "shaders" / "r3" / "base.ps", "anomaly\n");
    put(an / "gamedata" / "configs" / "system.ltx", "anomaly\n");
    put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n+CASE\n");
    put(mods / "Case" / "gamedata" / "scripts" / "case.script", "Case\n"); // spelt otherwise in the list, as on Windows
    put(mods / "A" / "gamedata" / "shaders" / "r3" / "a.ps", "A\n");
    put(mods / "A" / "gamedata" / "scripts" / "a.script", "A\n");
    put(mods / "Old" / "gamedata" / "shaders" / "r3" / "old.ps", "Old\n");
    put(mods / "B" / "gamedata" / "shaders" / "r3" / "a.ps", "B\n");
    put(mods / "B" / "gamedata" / "scripts" / "hid.script.mohidden", "B\n"); // hidden in MO2
    put(mods / "B" / "gamedata" / "sounds.mohidden" / "x.ogg", "B\n");
    fs::create_directories(mo2 / "overwrite");
    // the engine version's own gamedata: above Anomaly, below the mods
    const fs::path eb = dir / "data" / "xray-native" / "versions" / "vtest" / "share" / "xray-native" / "base";
    put(eb / "gamedata" / "configs" / "system.ltx", "engine\n");
    put(eb / "gamedata" / "scripts" / "a.script", "engine\n");
    put(eb / "gamedata" / "scripts" / "engine.script", "engine\n");

    Config c;
    c.anomaly_dir = an.string();
    c.mo2_dir = mo2.string();
    c.profile = "P";
    c.version = "vtest";

    // no mods.txt: the MO2 list as it is (B above A, Old unticked)
    {
        Task t;
        build_overlay(t, c);
        check(t.ok, "plain overlay builds: " + t.error);
    check(from("gamedata/scripts/case.script", mods / "Case"), "a folder that differs from the list in case is found");
        check(from("gamedata/shaders/r3/a.ps", mods / "B"), "B wins over A");
        check(from("gamedata/scripts/a.script", mods / "A"), "A's own file");
        check(!fs::exists(game_dir() / "gamedata/shaders/r3/old.ps"), "unticked Old left out");
        check(from("gamedata/shaders/r3/base.ps", an), "Anomaly's loose gamedata");
        check(from("gamedata/configs/system.ltx", eb) && from("gamedata/scripts/engine.script", eb),
              "the engine's gamedata over Anomaly's");
        check(!fs::exists(game_dir() / "gamedata/scripts/hid.script.mohidden") &&
                  !fs::exists(game_dir() / "gamedata/sounds.mohidden"),
              "files and folders MO2 hid left out");
        check(fs::read_symlink(game_dir() / "gamedata/shaders/r3/a.ps", ec_unused()).string().rfind(mo2_copy_dir().string() + "/", 0) == 0,
              "the overlay links into the launcher's copy, not into the player's instance");
        check(fs::is_symlink(mo2_copy_dir() / "mods" / "B") && fs::exists(mo2_copy_dir() / "profiles" / "P" / "modlist.txt"),
              "the copy: mods linked, lists copied");
        check(hidden_path("a/b.mohidden/c") && !hidden_path("a/.mohidden") && !hidden_path("a/b.mohiddenx"), "hidden_path");
        check(!overlay_needed(c), "no rebuild right after building");

        ModsIndex ix;
        ScanCache cache;
        std::string err;
        check(make_mods_index(c, ix, err, &cache), "index: " + err);
        const uint32_t a = ix.layer_of.count("A") ? ix.layer_of.at("A") : 0, b = ix.layer_of.count("B") ? ix.layer_of.at("B") : 0;
        check(a && b && !ix.layer_of.count("Old") && !ix.layer_of.count("Sep_separator"), "layers of the enabled mods only");
        check(ix.won[b] == 1 && ix.lost[b] == 0 && ix.won[a] == 0 && ix.lost[a] == 1 && ix.files[a] == 2,
              "B overwrites A's a.ps, A keeps its script");
        check(ix.providers.size() == 1 && ix.providers.count("gamedata/shaders/r3/a.ps") &&
                  ix.providers.at("gamedata/shaders/r3/a.ps") == std::vector<uint32_t>{a, b},
              "one conflicted path, its layers lowest first");
        check(ix.files[0] == 0 && ix.won[0] == 0, "Anomaly is the base, not a conflict");
        check(ix.plan.layers[1].name == "engine:base" && ix.won[1] == 0 && ix.lost[1] == 0,
              "the engine's gamedata is base data too: A's a.script over it is no conflict");
        const size_t scans = cache.size();
        ModsIndex again;
        check(make_mods_index(c, again, err, &cache) && cache.size() == scans && again.plan.files[b] == ix.plan.files[b],
              "a second index reuses the scans");
    }

    const fs::path local = dir / "data" / "xray-native" / "mods";
    put(local / "new" / "gamedata" / "shaders" / "r3" / "a.ps", "new\n");
    put(local / "new" / "gamedata" / "shaders" / "r3" / "old.ps", "new\n");
    put(local / "topdir" / "gamedata" / "scripts" / "a.script", "top\n");
    put(mods / "B" / "gamedata" / "scripts" / "a.script", "B\n");
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    put(dir / "data" / "xray-native" / "mods.txt",
        "# test\n\nreplace Old = new\ndisable A\ntop topdir\ndrop-anomaly-gamedata\n");
    check(overlay_needed(c), "mods.txt asks for a rebuild");
    {
        Task t;
        build_overlay(t, c);
        check(t.ok, "overlay with mods.txt builds: " + t.error);
        // Old (unticked, below B) replaced by new at Old's priority, so B still wins a.ps
        check(from("gamedata/shaders/r3/a.ps", mods / "B"), "replacement keeps the replaced mod's priority");
        check(from("gamedata/shaders/r3/old.ps", local / "new"), "replacement used although unticked");
        check(from("gamedata/scripts/a.script", local / "topdir"), "top above every mod");
        check(!fs::exists(game_dir() / "gamedata/shaders/r3/base.ps"), "Anomaly's loose shaders dropped");
        check(from("gamedata/configs/system.ltx", eb), "the engine's configs over Anomaly's kept ones");
        check(from("gamedata/scripts/engine.script", eb), "the engine's gamedata is not Anomaly's loose gamedata");
        check(!overlay_needed(c), "no rebuild after building with mods.txt");

        ModsIndex ix;
        std::string err;
        check(make_mods_index(c, ix, err, nullptr), "index with mods.txt: " + err);
        check(ix.layer_of.count("Old") && ix.plan.layers[ix.layer_of.at("Old")].name == "mods.txt:Old" && !ix.layer_of.count("A") &&
                  !ix.layer_of.count("top topdir"),
              "a replacement stands for its mod, a disabled mod has no layer, a top folder is no mod");
        // a.ps: new (Old's place) under B; a.script: B under topdir
        const uint32_t old = ix.layer_of.at("Old"), b = ix.layer_of.at("B");
        check(ix.lost[old] == 1 && ix.won[b] == 1 && ix.lost[b] == 1, "conflicts with mods.txt's layers: " +
                                                                           std::to_string(ix.lost[old]) + " " + std::to_string(ix.won[b]) + " " + std::to_string(ix.lost[b]));
    }

    // a profile switch asks for a rebuild even when its modlist.txt is an exact copy
    fs::create_directories(mo2 / "profiles" / "Q");
    fs::copy_file(mo2 / "profiles" / "P" / "modlist.txt", mo2 / "profiles" / "Q" / "modlist.txt");
    fs::last_write_time(mo2 / "profiles" / "Q" / "modlist.txt", fs::last_write_time(mo2 / "profiles" / "P" / "modlist.txt"));
    Config q = c;
    q.profile = "Q";
    check(overlay_needed(q), "another profile asks for a rebuild");

    // errors stop the build and name the line
    for (const auto &[text, want] : std::vector<std::pair<std::string, std::string>>{
             {"replace Old\n", "mods.txt:1: replace needs"},
             {"\ntop missing\n", "mods.txt:2: no folder"},
             {"frobnicate x\n", "mods.txt:1: unknown line"},
             {"drop-anomaly-gamedata now\n", "mods.txt:1: unknown line"},
             {"disable Typo\n", "mods.txt: no mod \"Typo\" in profile P"},
             {"replace Typo = new\n", "mods.txt: no mod \"Typo\" in profile P"}})
    {
        put(dir / "data" / "xray-native" / "mods.txt", text);
        Task t;
        build_overlay(t, c);
        check(!t.ok && t.error.rfind(want, 0) == 0, "error for '" + text + "': " + t.error);
    }

    // an engine layer's replacements of mod files (overrides.sha256): only over the version each was made
    // from, a variant of the layer over another version, skipped over an unknown one or a missing mod
    {
        fs::remove(dir / "data" / "xray-native" / "mods.txt");
        const fs::path gl = dir / "data" / "xray-native" / "versions" / "vtest" / "share" / "xray-native" / "gamedata" / "zz";
        put(gl / "gamedata" / "shaders" / "r3" / "a.ps", "zz over A\n");
        put(gl / "variants" / "b" / "gamedata" / "shaders" / "r3" / "a.ps", "zz over B\n");
        put(gl / "gamedata" / "shaders" / "r3" / "old.ps", "zz over Old\n");
        put(gl / "gamedata" / "scripts" / "a.script", "zz over A\n");
        put(gl / "gamedata" / "scripts" / "new.script", "zz new\n");
        put(gl / "overrides.sha256",
            "# comment\r\n"
            "06f961b802bc46ee168555f066d28f4f0e9afdf3f88174c1ee6f9de004fc30a0  gamedata/shaders/r3/a.ps\r\n"
            "c0cde77fa8fef97d476c10aad3d2d54fcc2f336140d073651c2dcccf1e379fd6  gamedata/shaders/r3/a.ps  variants/b/gamedata/shaders/r3/a.ps\r\n"
            "4e82898f7e3ddcf8d4782cee34d28cb9ce960afa34d1494e333a42a2f206fa81  gamedata/shaders/r3/old.ps\r\n"
            "4e82898f7e3ddcf8d4782cee34d28cb9ce960afa34d1494e333a42a2f206fa81  gamedata/scripts/a.script\r\n");
        Task t;
        build_overlay(t, c);
        check(t.ok, "overlay with an engine layer builds: " + t.error);
        check(from("gamedata/shaders/r3/a.ps", gl / "variants" / "b"), "the variant made for B's a.ps over it");
        check(from("gamedata/scripts/new.script", gl), "the layer's new file");
        check(from("gamedata/scripts/a.script", mods / "B"), "B's a.script kept: the override was made for another version");
        check(!fs::exists(game_dir() / "gamedata/shaders/r3/old.ps"), "no override of a mod that is not installed");
        // B unticked: A's a.ps wins below the layer, the layer's own file (made for A's) goes over it
        put(mo2 / "profiles" / "P" / "modlist.txt", "-B\n-Old\n+A\n+Sep_separator\n");
        Task t2;
        build_overlay(t2, c);
        check(t2.ok && from("gamedata/shaders/r3/a.ps", gl), "the layer's own file over the version it was made from");
        put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n");
        fs::remove_all(gl);
    }

    // files the game or a mod wrote inside gamedata survive a rebuild (tester: Laser Settings lost after
    // the GAMMA update rebuilt the overlay), as MO2 keeps them in overwrite/
    {
        const fs::path g = game_dir();
        put(g / "gamedata" / "configs" / "laser_settings_user.ltx", "[wpn]\nbrightness = 0.3\n");
        fs::remove(g / "gamedata" / "scripts" / "a.script"); // a mod's file the game rewrote
        put(g / "gamedata" / "scripts" / "a.script", "written\n");
        std::string kerr;
        check(keep_game_writes(g, dir / "data" / "xray-native" / "kept", kerr), "keep: " + kerr); // what run_game does when the game exits
        Task t;
        build_overlay(t, c);
        check(t.ok, "rebuild: " + t.error);
        check(read_all(g / "gamedata" / "configs" / "laser_settings_user.ltx") == "[wpn]\nbrightness = 0.3\n" &&
                  !fs::is_symlink(g / "gamedata" / "configs" / "laser_settings_user.ltx"),
              "a mod's settings file the game wrote survives the rebuild");
        check(read_all(g / "gamedata" / "scripts" / "a.script") == "written\n" && !fs::is_symlink(g / "gamedata" / "scripts" / "a.script"),
              "a rewritten mod file stays the player's copy");
        check(read_all(local / "topdir" / "gamedata" / "scripts" / "a.script") == "top\n", "the mod's own file untouched");
        put(g / "gamedata" / "configs" / "laser_settings_user.ltx", "[wpn]\nbrightness = 0.5\n");
        Task t2;
        build_overlay(t2, c); // the launcher did not see the game exit: taken before the rebuild deletes it
        check(read_all(g / "gamedata" / "configs" / "laser_settings_user.ltx") == "[wpn]\nbrightness = 0.5\n",
              "a write the launcher did not see is kept by the rebuild itself");
    }

    // a game write that cannot be kept (kept/ not writable, disk full) stops the rebuild before it deletes
    // gamedata (critic: one shared error code ended the keep loop silently, then remove_all lost the file)
    {
        const fs::path g = game_dir();
        const fs::path kept = dir / "data" / "xray-native" / "kept";
        put(g / "gamedata" / "configs" / "zz_new_user.ltx", "[x]\nv = 7\n");
        fs::remove_all(kept);
        fs::create_directories(kept);
        fs::permissions(kept, fs::perms::owner_read | fs::perms::owner_exec);
        Task t;
        build_overlay(t, c);
        fs::permissions(kept, fs::perms::owner_all);
        check(!t.ok, "rebuild refused when a game write cannot be kept");
        check(read_all(g / "gamedata" / "configs" / "zz_new_user.ltx") == "[x]\nv = 7\n", "the unkept game write is not deleted");
        Task t2;
        build_overlay(t2, c);
        check(t2.ok, "rebuild once kept/ is writable: " + t2.error);
        check(read_all(g / "gamedata" / "configs" / "zz_new_user.ltx") == "[x]\nv = 7\n", "the game write survives that rebuild");
    }

    // a mod's appdata file is copied once; one the player deleted stays deleted until the mod ships another
    // version of it (critic: it came back on every rebuild, unlike MO2's overwrite)
    {
        const fs::path g = game_dir();
        put(mods / "A" / "appdata" / "zz_mod_settings.ltx", "v1\n");
        Task t;
        build_overlay(t, c);
        check(t.ok && read_all(g / "appdata" / "zz_mod_settings.ltx") == "v1\n", "a mod's appdata file copied: " + t.error);
        fs::remove(g / "appdata" / "zz_mod_settings.ltx");
        put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n\n"); // forces a rebuild
        Task t2;
        build_overlay(t2, c);
        check(t2.ok && !fs::exists(g / "appdata" / "zz_mod_settings.ltx"), "a deleted appdata file stays deleted");
        put(mods / "A" / "appdata" / "zz_mod_settings.ltx", "v2 longer\n");
        put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n");
        Task t3;
        build_overlay(t3, c);
        check(t3.ok && read_all(g / "appdata" / "zz_mod_settings.ltx") == "v2 longer\n", "a new version of the mod's file copied again");
        // an install whose appdata was filled by an older launcher has no record yet: a file deleted there stays
        // deleted from the first rebuild on (critic)
        put(mods / "A" / "appdata" / "zz_old_launcher.ltx", "old\n");
        put(g / "appdata" / "zz_old_launcher.ltx", "old\n");
        Task t4;
        build_overlay(t4, c);
        fs::remove(g / "appdata" / "zz_old_launcher.ltx");
        put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n\n");
        Task t5;
        build_overlay(t5, c);
        check(t4.ok && t5.ok && !fs::exists(g / "appdata" / "zz_old_launcher.ltx"), "a file an older launcher copied stays deleted");
        put(mo2 / "profiles" / "P" / "modlist.txt", "+B\n-Old\n+A\n+Sep_separator\n");
    }

    // a mod folder the launcher cannot open: only that folder is missing, named in the status and overlay.log
    // (recursive_directory_iterator ended the walk there and the rest of the mod went missing silently)
    {
        const fs::path g = game_dir(), locked = mods / "A" / "gamedata" / "aaa_locked";
        put(locked / "x.ltx", "A\n");
        for (int i = 0; i < 40; ++i)
            put(mods / "A" / "gamedata" / "scripts" / ("z" + std::to_string(i) + ".script"), "A\n");
        fs::permissions(locked, fs::perms::none);
        Task t6;
        build_overlay(t6, c);
        fs::permissions(locked, fs::perms::owner_all);
        int present = 0;
        for (int i = 0; i < 40; ++i)
            present += fs::exists(g / "gamedata" / "scripts" / ("z" + std::to_string(i) + ".script"));
        check(t6.ok && present == 40 && fs::exists(g / "gamedata" / "shaders" / "r3" / "old.ps") == false &&
                  fs::exists(g / "gamedata" / "scripts" / "a.script"),
              "an unreadable mod folder leaves the rest of the mod in (" + std::to_string(present) + "/40)");
        check(t6.status.find("could not be read") != std::string::npos &&
                  read_all(dir / "data" / "xray-native" / "overlay.log").find("unreadable A: ") != std::string::npos,
              "an unreadable mod folder is reported");
        fs::remove_all(locked);
        for (int i = 0; i < 40; ++i)
            fs::remove(mods / "A" / "gamedata" / "scripts" / ("z" + std::to_string(i) + ".script"));
    }

    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
