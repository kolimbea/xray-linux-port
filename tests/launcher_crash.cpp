// Launcher crash reports (tools/launcher core.cpp): symbolize_crash_report resolves "file(+0x...)" frames with
// the file's symbol table (a local function of this test resolved through its own executable, built as PIE like
// the game, whose frame offsets are its addresses), and
// crash_summary keeps a Discord-sized digest with the FATAL line, the warnings before it, demangled frames
// without the crash handler and start-up frames, the script stack, and the home folder as "~".
//   clang++ -std=c++20 -fPIE -pie -rdynamic -Itools/launcher -Ibuild/launcher/gen tests/launcher_crash.cpp tools/launcher/core.cpp \
//       tools/launcher/mods_index.cpp tools/launcher/mo2.cpp -o launcher_crash
//   ./launcher_crash   (exit code 0 = pass)
#include "core.h"

#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>

using namespace launcher;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}

namespace
{
    __attribute__((noinline)) int local_function_for_the_test(int x)
    {
        return x * 3 + 1;
    }
}

int main()
{
    Dl_info info{};
    void *fn = reinterpret_cast<void *>(&local_function_for_the_test);
    check(dladdr(fn, &info) && info.dli_fname, "dladdr of the test function");
    const uintptr_t off = reinterpret_cast<uintptr_t>(fn) - reinterpret_cast<uintptr_t>(info.dli_fbase) + 2;
    char frame[64];
    std::snprintf(frame, sizeof frame, "(+0x%lx) [0x1234]", (unsigned long)off);
    const std::string exe = fs::read_symlink("/proc/self/exe").string();
    const std::string home = getenv("HOME") ? getenv("HOME") : "/home/someone";
    const std::string report = "X-Ray crash report: SIGSEGV 11\nnative stack:\n" +
                               exe + "/../lib/libxrCore.so(+0x10) [0x1]\n" + // a file that is not there: unchanged
                               "/usr/lib/libc.so.6(+0x44e70) [0x7f]\n" +
                               exe + frame + "\n" +
                               exe + "(_ZN13CRenderDevice3RunEv+0x1d2) [0x2]\n" +
                               exe + "(main+0xfa) [0x3]\n" +
                               exe + "(_start+0x21) [0x4]\n" +
                               "\n--- engine log ---\n* Detected CPU\n! a warning in " + home + "/games/x.ltx\n* noise\n" +
                               "! FATAL: signal 11 (Segmentation fault), address 0x4\nstack trace:\n\n" +
                               "script stack (most recent call first):\n  (no script is running)\n";
    const std::string sym = symbolize_crash_report(report);
    check(sym.find("local_function_for_the_test(int)+0x2)") != std::string::npos, "a local function resolved: " + sym);
    check(sym.find("CRenderDevice::Run()+0x1d2") != std::string::npos, "an exported name demangled");
    check(sym.find("libxrCore.so(+0x10)") != std::string::npos, "a missing file left as it was");
    const std::string sum = crash_summary(sym);
    check(sum.size() < 2000 && sum.rfind("```\n", 0) == 0, "fits a Discord message in a code block");
    check(sum.find("! FATAL: signal 11") != std::string::npos, "the FATAL line");
    check(sum.find("~/games/x.ltx") != std::string::npos && sum.find(home + "/") == std::string::npos, "home shown as ~");
    check(sum.find("libc.so") == std::string::npos && sum.find("_start") == std::string::npos, "no libc or start-up frames");
    check(sum.find("local_function_for_the_test") != std::string::npos, "the game's frame kept");
    check(sum.find("(no script is running)") != std::string::npos, "the script stack");
    std::string big = sym;
    for (int i = 0; i < 3000; ++i)
        big.insert(big.find("! FATAL"), "! warning number " + std::to_string(i) + " with some text to fill the line\n");
    check(crash_summary(big).size() < 2000, "a huge report still fits");
    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
