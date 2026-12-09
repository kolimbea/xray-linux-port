// Launcher mods folder (tools/launcher core.cpp move_store): the launcher's copy of the MO2 instance moved to
// a chosen folder and back, within one file system (rename) and across file systems (copy, checked, old one
// removed), links kept as links; the refusals (existing target, inside the old place); the recorded place
// survives a reload and is writable through mo2::writable.
//   clang++ -std=c++20 -Itools/launcher -Ibuild/launcher/gen tests/launcher_store.cpp tools/launcher/core.cpp \
//       tools/launcher/mods_index.cpp tools/launcher/mo2.cpp -o launcher_store
//   ./launcher_store <empty scratch dir>   (exit code 0 = pass; the cross-file-system case needs /dev/shm)
#include "core.h"
#include "mo2.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unistd.h>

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
static std::string get(const fs::path &p)
{
    std::ifstream f(p);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

// a copy as sync_copy leaves it: a mod of the player linked, a mod the launcher installed, a profile
static void make_copy(const fs::path &copy, const fs::path &player_mod)
{
    put(copy / "ModOrganizer.ini", "[General]\n");
    put(copy / "profiles" / "G.A.M.M.A" / "modlist.txt", "+own\n+linked\n");
    put(copy / "mods" / "own" / "gamedata" / "a.ltx", "own mod");
    fs::create_directories(copy / "mods");
    fs::create_directory_symlink(player_mod, copy / "mods" / "linked");
}

static void expect_copy(const fs::path &copy, const fs::path &player_mod, const std::string &where)
{
    std::error_code ec;
    check(get(copy / "mods" / "own" / "gamedata" / "a.ltx") == "own mod", where + ": installed mod moved");
    check(fs::is_symlink(copy / "mods" / "linked", ec) && fs::read_symlink(copy / "mods" / "linked", ec) == player_mod,
          where + ": player's mod still a link to it");
    check(fs::exists(copy / "profiles" / "G.A.M.M.A" / "modlist.txt", ec), where + ": profile moved");
}

static bool run(Config &c, const fs::path &folder)
{
    Task task;
    task.running = true;
    move_store(task, c, folder);
    check(!task.running, "the task ends");
    if (!task.ok)
        std::printf("  (move to %s refused: %s)\n", folder.c_str(), task.error.c_str());
    return task.ok;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: %s <empty scratch dir>\n", argv[0]), 2;
    const fs::path root = fs::absolute(argv[1]);
    std::error_code ec;
    fs::create_directories(root);
    setenv("XDG_DATA_HOME", (root / "data").c_str(), 1);
    mo2::set_write_root(data_dir());
    const fs::path player_mod = root / "player" / "mods" / "linked";
    put(player_mod / "gamedata" / "b.ltx", "player's mod");

    Config c = load_config();
    check(mo2_copy_dir() == data_dir() / "mo2", "default place");
    const fs::path first = data_dir() / "mo2";
    make_copy(first, player_mod);
    c.overlay_stamp = "stamp";
    save_config(c);

    // same file system: a rename
    const fs::path disk = root / "disk";
    check(run(c, disk), "move within the file system");
    const fs::path moved = disk / "xray-native-mods";
    check(mo2_copy_dir() == moved, "the copy is at the new place");
    check(!fs::exists(first, ec), "the old place is gone");
    expect_copy(moved, player_mod, "rename");
    check(c.store_dir == moved.string() && c.overlay_stamp.empty(), "recorded, overlay to rebuild");
    {
        Config again = load_config();
        check(again.store_dir == moved.string() && mo2_copy_dir() == moved, "the place survives a reload");
    }
    std::string err;
    check(mo2::writable(moved / "mods" / "own" / "new.ltx", err), "the new place is writable: " + err);
    check(!mo2::writable(player_mod / "gamedata" / "c.ltx", err), "the player's mod stays refused");

    // refusals change nothing
    fs::create_directories(root / "busy" / "xray-native-mods");
    check(!run(c, root / "busy"), "an existing target is refused");
    check(!run(c, moved / "mods"), "a place inside the copy is refused");
    check(mo2_copy_dir() == moved && c.store_dir == moved.string(), "a refusal keeps the place");
    expect_copy(moved, player_mod, "after refusals");

    // choosing the place it already is: nothing to do
    check(run(c, disk), "the same place again");
    expect_copy(moved, player_mod, "same place");

    // another file system (tmpfs): a copy, checked, then the old place removed
    const fs::path shm = fs::path("/dev/shm") / ("launcher_store_" + std::to_string(getpid()));
    if (fs::is_directory("/dev/shm", ec) && fs::create_directories(shm, ec))
    {
        check(run(c, shm), "move to another file system");
        const fs::path other = shm / "xray-native-mods";
        check(mo2_copy_dir() == other, "the copy is on the other file system");
        check(!fs::exists(moved, ec) && !fs::exists(other.string() + ".partial", ec), "old place and partial copy gone");
        expect_copy(other, player_mod, "copy");
        // and back to the default place
        check(run(c, fs::path()), "back to the default place");
        check(c.store_dir.empty() && mo2_copy_dir() == data_dir() / "mo2", "default recorded");
        expect_copy(data_dir() / "mo2", player_mod, "back");
        fs::remove_all(shm, ec);
    }
    else
        std::printf("skip: no /dev/shm for the cross-file-system case\n");

    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
