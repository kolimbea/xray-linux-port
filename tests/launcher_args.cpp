// Launcher game arguments (tools/launcher core.cpp): split_args, the launcher.ini round trip, and
// run_game starting a stand-in game (a shell script that writes its arguments) with -nointro followed by
// the configured arguments.
//   clang++ -std=c++20 -Itools/launcher -Ibuild/launcher/gen tests/launcher_args.cpp tools/launcher/core.cpp \
//       tools/launcher/mo2.cpp tools/launcher/mods_index.cpp -o launcher_args
//   ./launcher_args <empty scratch dir>   (exit code 0 = pass)
#include "core.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace launcher;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static std::string joined(const std::vector<std::string> &v)
{
    std::string s;
    for (const auto &x : v)
        s += "[" + x + "]";
    return s;
}
static std::string read_all(const fs::path &p)
{
    std::ifstream r(p);
    std::stringstream s;
    s << r.rdbuf();
    return s.str();
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: launcher_args <empty scratch dir>\n"), 2;
    const fs::path dir = fs::absolute(argv[1]);

    // splitting
    check(split_args("").empty(), "empty");
    check(split_args("   \t ").empty(), "blanks");
    check(joined(split_args("-dbg")) == "[-dbg]", "one");
    check(joined(split_args("  -dbg   -ltx user2.ltx ")) == "[-dbg][-ltx][user2.ltx]", "several with extra blanks");
    check(joined(split_args("-ltx \"my settings.ltx\" -dbg")) == "[-ltx][my settings.ltx][-dbg]", "quoted spaces");
    check(joined(split_args("-a \"\" -b")) == "[-a][][-b]", "empty quoted argument");
    check(joined(split_args("pre\"fix x\"y")) == "[prefix xy]", "quotes inside a word");

    // launcher.ini keeps the arguments (data_dir follows XDG_DATA_HOME)
    setenv("XDG_DATA_HOME", dir.c_str(), 1);
    Config c;
    c.version = "vtest";
    c.game_args = "-dbg -ltx \"a b.ltx\"";
    save_config(c);
    check(load_config().game_args == c.game_args, "launcher.ini round trip: " + load_config().game_args);

    // run_game: a stand-in game that writes one argument per line
    const fs::path bin = dir / "xray-native" / "versions" / "vtest" / "bin";
    fs::create_directories(bin);
    fs::create_directories(dir / "xray-native" / "game");
    const fs::path out = dir / "args.txt";
    {
        std::ofstream s(bin / "xray_vk");
        s << "#!/bin/sh\nfor a in \"$@\"; do printf '%s\\n' \"$a\"; done > '" << out.string() << "'\n";
    }
    fs::permissions(bin / "xray_vk", fs::perms::owner_all);
    check(run_game(c) == 0, "run_game exit status");
    check(read_all(out) == "-nointro\n-dbg\n-ltx\na b.ltx\n", "game argv: " + read_all(out));

    c.game_args.clear();
    check(run_game(c) == 0, "run_game without arguments");
    check(read_all(out) == "-nointro\n", "game argv without arguments: " + read_all(out));

    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
