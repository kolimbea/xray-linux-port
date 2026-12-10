#!/bin/bash
# Fetch pinned third-party binaries into build/deps (user-local, no root).
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
d="$root/build/deps/dxvk-native-3.1.1"
if [ ! -f "$d/usr/include/dxvk/windows_base.h" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d/dxvk-native.tar.gz" \
    https://github.com/doitsujin/dxvk/releases/download/v3.1.1/dxvk-native-3.1.1-steamrt-sniper.tar.gz
  echo "506fa1ea5bb6ce9a89e11436f7ab5191bc0196e8a577e0cf0b16a45bbc9991b7  $d/dxvk-native.tar.gz" | sha256sum -c -
  tar xzf "$d/dxvk-native.tar.gz" -C "$d"
fi
echo "dxvk-native 3.1.1: $d/usr"

# DXC (DirectX Shader Compiler) v1.9.2609, official Linux build: HLSL -> SPIR-V for xrRender_VK.
# sha256 as published by GitHub for the release asset.
d="$root/build/deps/dxc-1.9.2609"
if [ ! -x "$d/bin/dxc" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d/dxc.tar.gz" \
    https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2609/linux_dxc_2026_09_28.x86_x64.tar.gz
  echo "96faadc7f5c282d2ffda49804beb4c3ee38127bc252b723234e3c5cdf7aa39a1  $d/dxc.tar.gz" | sha256sum -c -
  tar xzf "$d/dxc.tar.gz" -C "$d"
fi
echo "dxc 1.9.2609: $d/bin/dxc"

# SPIRV-Reflect, tag vulkan-sdk-1.4.363.0 (commit f3e261fda74ca81b44d1941931c6b7b5fe236d0e), Apache-2.0:
# reflection of the SPIR-V the Vulkan renderer compiles (replaces D3DReflect). Source only; built in.
# sha256 of the GitHub tag tarball, recorded when first fetched (2026-11-24).
d="$root/build/deps/spirv-reflect-1.4.363.0"
if [ ! -f "$d/spirv_reflect.c" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d/src.tar.gz" \
    https://github.com/KhronosGroup/SPIRV-Reflect/archive/refs/tags/vulkan-sdk-1.4.363.0.tar.gz
  echo "e0b2914648ab2eac1c83851911199e73f868d966e183531e4c227a258ea07bc6  $d/src.tar.gz" | sha256sum -c -
  tar xzf "$d/src.tar.gz" -C "$d" --strip-components=1
fi
echo "spirv-reflect 1.4.363.0: $d"

# OpenAL Soft 1.19.1 (LGPL-2.0), built by tools/packaging/build_portable.sh and shipped instead of the
# distribution's: the Windows Anomaly/GAMMA engine uses this version (soft_oal.dll), and 1.20+ scales the
# EAX late reverb differently (6-11 dB louder for the room presets mods use, ADR 0005).
# sha256 of the GitHub tag tarball, recorded when first fetched (2026-12-06).
d="$root/build/deps/openal-soft-1.19.1"
if [ ! -f "$d/CMakeLists.txt" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d/src.tar.gz" \
    https://github.com/kcat/openal-soft/archive/refs/tags/openal-soft-1.19.1.tar.gz
  echo "9f3536ab2bb7781dbafabc6a61e0b34b17edd16bd6c2eaf2ae71bc63078f98c7  $d/src.tar.gz" | sha256sum -c -
  tar xzf "$d/src.tar.gz" -C "$d" --strip-components=1
fi
echo "openal-soft 1.19.1: $d"

# AMD FidelityFX Super Resolution 1.0 (commit a21ffb8f6c13233ba336352bdff293894c706575, MIT): EASU/RCAS
# upscaling of the presented frame (xrRenderVK/vkPresent.cpp). Two headers, compiled in. sha256 of the
# GitHub commit tarball, recorded when first fetched (2026-11-27).
d="$root/build/deps/fsr1-a21ffb8"
if [ ! -f "$d/ffx-fsr/ffx_fsr1.h" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d/src.tar.gz" \
    https://github.com/GPUOpen-Effects/FidelityFX-FSR/archive/a21ffb8f6c13233ba336352bdff293894c706575.tar.gz
  echo "b529a31d21971ee9f2a3231bbe17e31d183ccbb7fb6e3f7b0508b2624f61c2d9  $d/src.tar.gz" | sha256sum -c -
  tar xzf "$d/src.tar.gz" -C "$d" --strip-components=1
fi
echo "fsr1 a21ffb8: $d"

# NVIDIA NGX SDK v310.4.0 for Linux (the version of the headers in the engine's sdk/DLSS; NVIDIA RTX SDKs
# license, sdk/DLSS/LICENSE.txt): libnvsdk_ngx.a is linked into xrRender_VK for DLSS on Vulkan, and the
# DLSS runtimes go beside the game binary: libnvidia-ngx-dlss.so (upscaling), libnvidia-ngx-dlssg.so (frame
# generation). sha256 recorded when first fetched (2026-12-10).
d="$root/build/deps/ngx-310.4.0"
mkdir -p "$d"
while read -r sum f url; do
  if [ ! -f "$d/$f" ]; then
    curl -sSfL -o "$d/$f" "https://raw.githubusercontent.com/NVIDIA/DLSS/v310.4.0/lib/Linux_x86_64/$url"
  fi
  echo "$sum  $d/$f" | sha256sum -c --quiet -
done <<'NGX'
f62ad10369fe2bb5baf26ec132a48ddf1b0c4365c5d88e728516bd75aeba7e90 libnvsdk_ngx.a libnvsdk_ngx.a
4548c1b28a541988df7ef926b263a0668a2ee76edac652d28a5a9bbdbe4b6d94 libnvidia-ngx-dlss.so.310.4.0 rel/libnvidia-ngx-dlss.so.310.4.0
2651db487d0960d283466f684307ae2cef74b1d8d058766d059a0fafba08707a libnvidia-ngx-dlssg.so.310.4.0 rel/libnvidia-ngx-dlssg.so.310.4.0
NGX
echo "ngx 310.4.0: $d"

# Dear ImGui 1.91.8 SDL3 + SDL_Renderer backends (MIT), the version compiled into the engine: the
# launcher (tools/launcher) draws its window with them. sha256 recorded when first fetched (2026-11-27).
d="$root/build/deps/imgui-sdl3-1.91.8"
mkdir -p "$d"
while read -r sum f; do
  if [ ! -f "$d/$f" ]; then
    curl -sSfL -o "$d/$f" "https://raw.githubusercontent.com/ocornut/imgui/v1.91.8/backends/$f"
  fi
  echo "$sum  $d/$f" | sha256sum -c --quiet -
done <<'SUMS'
72ef28868e34ee88a65c9af368e4d3e643b8b1847407e5961011758aa411ad7c imgui_impl_sdl3.cpp
a6866cb9f9d9eb69ad64d49075fbcc247cadb9c872fcdfb0569f4b93ccb802a6 imgui_impl_sdl3.h
1cb0265c5878bc0337709aa59b62d2e217af9e29a3b4abe84a34fb72d5dd4fd3 imgui_impl_sdlrenderer3.cpp
3e356dd91a17f4210e2aab5d4e28aa55adb0c95c26dc87c5dd5a806d46bad52f imgui_impl_sdlrenderer3.h
SUMS
[ -f "$d/LICENSE.txt" ] || curl -sSfL -o "$d/LICENSE.txt" https://raw.githubusercontent.com/ocornut/imgui/v1.91.8/LICENSE.txt
echo "c80c5789748d955c4a650562baa0d750494e2c7128c2ca66aaebe2e3c4e198bf  $d/LICENSE.txt" | sha256sum -c --quiet -
echo "imgui sdl3 backends 1.91.8: $d"

# SDL 3.4.20 (zlib) for the portable release (tools/packaging/build_portable.sh builds it in the container
# and bundles it): Debian 13's libsdl3 is 3.2.10, whose Wayland/X11 frame pacing lags on newer desktops.
# sha256 as published by GitHub for the release asset.
d="$root/build/deps/SDL3-3.4.20"
if [ ! -f "$d/CMakeLists.txt" ]; then
  mkdir -p "$d"
  curl -sSfL -o "$d.tar.gz" https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
  echo "f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f  $d.tar.gz" | sha256sum -c -
  tar xzf "$d.tar.gz" -C "$d" --strip-components=1
  rm -f "$d.tar.gz"
fi
echo "SDL 3.4.20: $d"

# libarchive 3.8.11 (BSD-2-Clause, some files public domain): the launcher's Mods page installs mod archives
# (zip, 7z, rar, tar.*) with it, built in statically with the system's zlib, liblzma and libzstd
# (tools/launcher/CMakeLists.txt). sha256 recorded when first fetched (2026-12-04).
d="$root/build/deps/libarchive-3.8.11"
if [ ! -f "$d/CMakeLists.txt" ]; then
  mkdir -p "$d"
  [ -f "$d/src.tar.xz" ] || curl -sSfL -o "$d/src.tar.xz" \
    https://github.com/libarchive/libarchive/releases/download/v3.8.11/libarchive-3.8.11.tar.xz
  echo "a3dc0872b1b39da34dc18ef1b944f0f11ffd37425d70ae04be679279f1cf43d2  $d/src.tar.xz" | sha256sum -c -
  tar xJf "$d/src.tar.xz" -C "$d" --strip-components=1
fi
echo "libarchive 3.8.11: $d"

# pugixml 1.16 (MIT): reads the FOMOD installers' ModuleConfig.xml in the launcher's Mods page. Compiled in.
# sha256 recorded when first fetched (2026-12-04).
d="$root/build/deps/pugixml-1.16"
if [ ! -f "$d/src/pugixml.cpp" ]; then
  mkdir -p "$d"
  [ -f "$d/src.tar.gz" ] || curl -sSfL -o "$d/src.tar.gz" https://github.com/zeux/pugixml/releases/download/v1.16/pugixml-1.16.tar.gz
  echo "4cee1ca4aad395170f4c7a07824f3bdd41f28316c6e1e1090a1425b278ec0b4b  $d/src.tar.gz" | sha256sum -c -
  tar xzf "$d/src.tar.gz" -C "$d" --strip-components=1
fi
echo "pugixml 1.16: $d"
