#!/bin/bash
# Portable build of the game and the launcher inside the Debian 13 container (Containerfile.debian13):
# the result needs glibc >= 2.41 instead of the build host's. Output: build/portable/monolith/xray_vk,
# build/portable/launcher/xray-launcher, and the SDL 3 they use in build/portable/sdl3 (bundled by
# make_packages.sh). Rootless podman; the project is mounted at the same path so
# CMake paths (build/deps, monolith/) stay valid. lld with --no-dependent-libraries: the sources carry
# MSVC "#pragma comment(lib, ...)" lines (winmm.lib, ...) that lld would otherwise try to link.
#   tools/packaging/build_portable.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)
IMAGE=xray-native-build:debian13
podman build -q -t "$IMAGE" -f "$ROOT/tools/packaging/Containerfile.debian13" "$ROOT/tools/packaging" > /dev/null
"$ROOT/tools/fetch_deps.sh" > /dev/null
# build/pgo/release.profdata (tools/pgo.sh): profile-guided optimisation, ~9 % less frame time
PROF=$ROOT/build/pgo/release.profdata
# the engine commit the package is built from (tools/package.sh compares it with the release branch)
if [ -n "$(git -C "$ROOT/monolith" status --porcelain --untracked-files=no)" ]; then
    echo "monolith/ has uncommitted changes: commit or reset them before a release build" >&2
    exit 1
fi
ENGINE=$(git -C "$ROOT/monolith" rev-parse HEAD)
[ -f "$PROF" ] && echo "using the profile $PROF ($(date -r "$PROF" +%F))" || PROF=""
podman run --rm -v "$ROOT:$ROOT:z" -w "$ROOT" -e PROF="$PROF" "$IMAGE" bash -euo pipefail -c '
    B=build/portable
    # SDL from build/deps (tools/fetch_deps.sh): shared, backends loaded at run time, no tests
    if [ ! -f $B/sdl3/lib/libSDL3.so.0 ] || ! grep -q "3.4.20" $B/sdl3/lib/cmake/SDL3/SDL3ConfigVersion.cmake; then
        cmake -S build/deps/SDL3-3.4.20 -B $B/sdl3-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_C_COMPILER=clang -DCMAKE_INSTALL_PREFIX=$PWD/$B/sdl3 -DCMAKE_INSTALL_LIBDIR=lib \
            -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF > /dev/null
        ninja -C $B/sdl3-build install > /dev/null
    fi
    # OpenAL Soft 1.19.1 (ADR 0005): old CMake minimum and C globals defined in headers (-fcommon)
    if [ ! -f $B/openal/lib/libopenal.so.1 ]; then
        CMAKE_POLICY_VERSION_MINIMUM=3.5 cmake -S build/deps/openal-soft-1.19.1 -B $B/openal-build -G Ninja \
            -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_FLAGS=-fcommon \
            -DCMAKE_INSTALL_PREFIX=$PWD/$B/openal -DCMAKE_INSTALL_LIBDIR=lib -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF \
            -DALSOFT_UTILS=OFF -DALSOFT_NO_CONFIG_UTIL=ON -DALSOFT_REQUIRE_PULSEAUDIO=ON -DALSOFT_REQUIRE_ALSA=ON > /dev/null
        ninja -C $B/openal-build install > /dev/null
    fi
    F="" L=""
    [ -n "$PROF" ] && F="-fprofile-use=$PROF -Wno-profile-instr-out-of-date -Wno-profile-instr-unprofiled -Wno-backend-plugin" \
        && L="-fprofile-use=$PROF"
    cmake -S monolith -B $B/monolith -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DXR_THINLTO=ON "-DCMAKE_C_FLAGS=$F" "-DCMAKE_CXX_FLAGS=$F" \
        -DSDL3_DIR=$PWD/$B/sdl3/lib/cmake/SDL3 \
        "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -Wl,--no-dependent-libraries $L" \
        "-DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld -Wl,--no-dependent-libraries $L" > /dev/null
    # ninja does not track the profile: objects built with another one keep its ProfileSummary and ThinLTO
    # refuses to link them with new ones ("IDs have conflicting values"), so a new profile rebuilds all
    STAMP=$( [ -n "$PROF" ] && sha256sum "$PROF" | cut -c1-64 || echo none )
    if [ "$(cat $B/monolith/.profile_stamp 2>/dev/null)" != "$STAMP" ]; then
        ninja -C $B/monolith -t clean > /dev/null
        echo "$STAMP" > $B/monolith/.profile_stamp
    fi
    ninja -C $B/monolith xray_vk
    cmake -S tools/launcher -B $B/launcher -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DSDL3_DIR=$PWD/$B/sdl3/lib/cmake/SDL3 > /dev/null
    ninja -C $B/launcher
    ldd --version | sed -n 1p
'
ls -la "$ROOT/build/portable/monolith/xray_vk" "$ROOT/build/portable/launcher/xray-launcher"
echo "$ENGINE" > "$ROOT/build/portable/monolith/.engine_rev"
echo "engine $ENGINE"
