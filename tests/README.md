# Tests

- `compat_*.cpp` — standalone unit tests of the Linux compat layer (`monolith/src/Common/linux`).
  `@SCRATCH@` marks a temporary directory the test expects to exist (see each file's fixtures).
- `xrcore_smoke.cpp` — links `libxrCore.so`, mounts a real Anomaly tree through `fsgame.ltx`,
  parses `system.ltx`. Run it from a directory holding `fsgame.ltx`, `appdata/`, and symlinks
  `db` and `gamedata` to the (read-only) Anomaly install. Set `XR_NO_MSGBOX=1`.

Last results (2026-11-23): all compat tests pass; smoke test mounts 68 archives / 51099 files in
0.43 s and parses 11871 LTX sections.
- `compat_dds.cpp` — DDS codec; pass a list of .dds paths to also parse real files (read-only):
  `clang++ -std=c++20 -Imonolith/src/Common/linux tests/compat_dds.cpp monolith/src/Common/linux/dds_codec.cpp`
- `compat_d3dx9.cpp` — D3DX9 math/declarations (`d3dx9_linux.cpp`); build with the engine include
  paths (see the d3dx9_linux.cpp entry in build/monolith/compile_commands.json).
- `compat_overlay_write.cpp` — writing through an overlay symlink (fopen "w"/"a") leaves the mod file
  unchanged and creates the overlay's own copy; pass an empty temporary directory.
- `compat_ifloor.cpp` — iFloor/iCeil equal floor/ceil for constants and 642601 run-time values (the
  old bit tricks failed it: iFloor(178.5) = 143 under clang -O2); build line in the file.
- `compat_winapi_ffi.cpp` — libxr_winapi.so (kernel32/user32 for Lua mods, ADR 0002) driven through
  LuaJIT FFI with xlibs' own cdefs: search, attributes, folders, copy/delete over an overlay link,
  CreateFile/ReadFile, code pages, error codes. Target `compat_winapi_ffi` of build/monolith-mt; run
  `compat_winapi_ffi src/xrCore/libxr_winapi.so <empty dir>`.
- `launcher_args.cpp` — launcher game arguments: split_args, launcher.ini round trip, run_game passes
  `-nointro` then the arguments to a stand-in game; build line in the file, run with an empty directory.
- `launcher_overlay.cpp` — launcher overlay with `mods.txt` (replace / disable / top /
  drop-anomaly-gamedata), files MO2 hid (`.mohidden`), the rebuild stamp (profile included), mods.txt
  errors with line numbers, and the Mods page's conflict index (`mods_index.cpp`) over the same layers.
- `launcher_fomod.cpp` — FOMOD installers: ModuleConfig.xml in UTF-8 and UTF-16, display order, plugin
  types and group rules, flags that show steps and change types, conditional installs, priorities, and a
  mod assembled from an archive's choices; real installers given as arguments are parsed and installed
  with their defaults into the scratch dir (15 of GAMMA's downloads checked).
- `launcher_install.cpp` — the Mods page's installs: data folder detection in archives (a wrapping
  folder, options, FOMOD), unsafe paths refused, Windows names merged by case, new / replace / merge
  into an MO2 instance with meta.ini, cancel, remove into the trash, the archive found for a reinstall;
  real archives given as arguments are listed and extracted (read only).
- `launcher_saves.cpp` — saves on the Mods page: DXT1/DXT5 thumbnails decoded, saves grouped by name
  and sorted, the Windows game's saves imported without overwriting and with their times, a save moved
  to the trash; real thumbnails given as arguments are decoded (read only).
- `launcher_gamma.cpp` — the player's mod list through a GAMMA update: switches, own mods and their place, add-ons GAMMA
  dropped or renumbered, an unknown old list, a profile that is not GAMMA's; three real lists given as arguments are merged.
- `launcher_mo2.cpp` — Mod Organizer 2 formats of the launcher's Mods page: `modlist.txt`, `ModOrganizer.ini`
  and `meta.ini` written back byte for byte (also a real instance, read only, as a second argument), Qt ini
  escaping, ordering, enabling, profiles, renaming a mod in every profile, MO2's dated backups.
- `compat_sha0.cpp` — SHA-0 known answers: `clang++ -I"monolith/src/3rd party/crypto" tests/compat_sha0.cpp`

Results 2026-11-24: compat_dds (15618/15626 GAMMA DDS parse; the 8 others are PNG files), compat_d3dx9
and compat_sha0 pass.

Vulkan backend (CMake targets in build/monolith):
- `vk_smoke` — M2: DXGI/D3D11 device, swap chain, clear, present, readback (`XR_VK_VALIDATION=1`).
- `vk_hlsl_rewrite` — unit test of the HLSL compat rules (`xrRenderVK/vkHlslRewrite.cpp`).
- `tools/settings_matrix.sh [variant...]` — every graphics option once on the GAMMA fixture: frame,
  "! vk" lines and crash reports in build/matrix/report.txt (2026-11-27: 20/20 pass; vk_shaders 454/470).
- `vk_draw` — M4: draw path through the D3D11 interface with pixel checks (`XR_VK_VALIDATION=1`).
- `vk_shaders <shader-root> [out-dir]` — M3: every r3 shader through D3DCompile/D3DReflect, spirv-val,
  shader objects/programs on the GPU (`XR_VK_VALIDATION=1`, `XR_VK_GPU=<n>` to pick a GPU); also the
  tessellation pass (dx11/tess.hs|ds with TESS_PN and TESS_HM, linked VS+HS+DS+PS and the shadow
  variant). 2026-12-05 on GAMMA: 461/475 compile, 525 programs, 0 failures, 0 validation errors.
- `reflect_dump_vk <shader-root>` and `tests/reflect_dump_r4.sh build/reflect_dump_r4 <shader-root>`
  — the same reflection dump from both backends; compare with `tools/reflect_compare.py`.
Results 2026-11-24: vk_smoke, vk_hlsl_rewrite pass; vk_shaders on GAMMA: 453/470 compile, 0 reflection,
spirv-val or validation failures on NVIDIA, RADV and llvmpipe; reflect_compare: no type/offset mismatch.
