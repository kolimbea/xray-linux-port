// iFloor / iCeil (xrCore/_bitwise.h) agree with floor/ceil for run-time and compile-time arguments.
// The original bit tricks shift by negative counts (undefined behaviour); clang folded them into garbage
// for constants, which made the cloud wind direction random every frame (monolith 7722cec5).
//   clang++ -std=c++20 -O2 -include tests/compat_ifloor_prelude.h tests/compat_ifloor.cpp \
//       -Imonolith/src/xrCore -o /tmp/compat_ifloor && /tmp/compat_ifloor
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "_bitwise.h"

static int failures = 0;

static void check(float x, const char *where)
{
    const int f = iFloor(x), c = iCeil(x);
    if (f != int(std::floor(x)) || c != int(std::ceil(x)))
    {
        if (++failures <= 10)
            printf("FAIL %s: x=%.9g iFloor=%d (floor %d) iCeil=%d (ceil %d)\n", where, double(x), f, int(std::floor(x)), c,
                   int(std::ceil(x)));
    }
}

int main()
{
    // compile-time constants, as in dxEnvironmentRender.cpp (iFloor of a constant colour * 255)
    constexpr float k[] = {0.f, -0.f, 0.5f, -0.5f, 1.f, -1.f, 254.99f, 255.f, 1e-30f, -1e-30f, 123456.7f, -123456.7f};
    for (float v : k)
        check(v, "constant");
    check(0.7f * 255.f, "constant expression");
    // every float bit pattern with |x| < 2^30 in steps (run time)
    volatile uint32_t step = 4099;
    uint64_t n = 0;
    for (uint64_t bits = 0; bits <= 0xFFFFFFFFull; bits += step)
    {
        uint32_t b = uint32_t(bits);
        float x;
        std::memcpy(&x, &b, 4);
        if (!std::isfinite(x) || std::fabs(x) >= 1073741824.f)
            continue;
        check(x, "run time");
        ++n;
    }
    printf("%s: %llu run-time values, %d failures\n", failures ? "FAIL" : "PASS", (unsigned long long)n, failures);
    return failures ? 1 : 0;
}
