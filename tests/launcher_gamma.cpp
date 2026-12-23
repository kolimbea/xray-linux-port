// Launcher: the player's mod list through a GAMMA update (tools/launcher gamma.cpp merge_modlist).
//   clang++ -std=c++20 -Itools/launcher tests/launcher_gamma.cpp tools/launcher/gamma.cpp tools/launcher/core.cpp \
//       tools/launcher/mods_index.cpp tools/launcher/mo2.cpp -Ibuild/launcher/gen -o launcher_gamma
//   ./launcher_gamma [<old GAMMA modlist> <player's modlist> <new GAMMA modlist>]   (exit code 0 = pass; real
//   lists are merged and the differences to the new one printed)
#include "gamma.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using launcher::gamma::merge_modlist;

static int fails = 0;
static void eq(const std::string &what, const std::string &base, const std::string &mine, const std::string &theirs, std::string want)
{
    std::string got;
    std::istringstream in(merge_modlist(base, mine, theirs).text);
    for (std::string l; std::getline(in, l);)
        if (l[0] != '#')
            got += l.substr(0, l.find('\r')) + "\n";
    if (got != want)
        ++fails, std::printf("FAIL %s\n--- got\n%s--- want\n%s", what.c_str(), got.c_str(), want.c_str());
}
static std::string get(const char *p)
{
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

int main(int argc, char **argv)
{
    if (argc == 4)
    {
        const auto m = merge_modlist(get(argv[1]), get(argv[2]), get(argv[3]));
        std::fwrite(m.text.data(), 1, m.text.size(), stdout);
        std::fprintf(stderr, "kept %zu, follows %d\n", m.kept, m.follows);
        return 0;
    }
    eq("new install", "", "", "+a\n-b\n", "+a\n-b\n");
    eq("nothing changed by the player", "+a\n+b\n-c\n", "+a\n+b\n-c\n", "+n\n+a\n-b\n+c\n", "+n\n+a\n-b\n+c\n");
    eq("the player's switches stay", "+a\n+b\n-c\n+d\n+e\n", "-a\n+b\n+c\n+d\n+e\n", "+a\n+b\n-c\n+n\n+d\n+e\n", "-a\n+b\n+c\n+n\n+d\n+e\n");
    eq("own mods stay where they were", "+a\n+b\n+c\n", "+top\n+a\n+mine\n-mine2\n+b\n+c\n", "+a\n+n\n+b\n+c\n", "+top\n+a\n+mine\n-mine2\n+n\n+b\n+c\n");
    eq("dropped by GAMMA, dropped here", "+a\n+old\n+b\n", "+a\n+old\n+b\n", "+a\n+b\n", "+a\n+b\n");
    eq("removed by the player", "+a\n+b\n+c\n", "+a\n+c\n", "+a\n+b\n+c\n", "+a\n-b\n+c\n");
    eq("renumbered add-ons keep the switch", "+5- X - me\n+6- Y - me\n+z\n+w\n", "-5- X - me\n+6- Y - me\n+own\n+z\n+w\n",
       "+5- N - me\n+6- X - me\n+7- Y - me\n+z\n+w\n", "+5- N - me\n-6- X - me\n+7- Y - me\n+own\n+z\n+w\n");
    eq("old list unknown", "", "+own\n-a\n+7- Gone - me\n+b\n+c\n", "+a\n+b\n+c\n", "+own\n-a\n-7- Gone - me\n+b\n+c\n");
    eq("spaces and tabs at the end of GAMMA's lines", "+a\t\n+b \n+c\n", "+a\n-b\n+c\n", "+a\t\n+b \n+c\n", "+a\n-b\n+c\n");
    eq("Windows line ends", "+a\r\n+b\r\n", "# head\r\n-a\r\n+b\r\n", "# head\n+a\n+b\n", "-a\n+b\n");
    if (merge_modlist("+a\n+b\n+c\n", "-a\n-b\n+c\n+own\n", "+a\n+b\n+c\n+n\n").follows)
        ++fails, std::printf("FAIL a profile of the player's own is left alone\n");
    std::printf(fails ? "%d failed\n" : "all pass\n", fails);
    return fails != 0;
}
