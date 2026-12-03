// What _bitwise.h expects from xrCore's headers, for the standalone compat_ifloor test.
#pragma once
#include <cmath>
#include <cstdint>
#define IC inline
#define ICF inline __attribute__((always_inline))
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int BOOL;
#define PI_DIV_2 1.5707963267948966f // used by _bitwise.h's apx_acos
