# ADR 0006: Engine-owned scene shader set (r__shader_set)

Date: 2026-12-16. Status: accepted (M1 of docs/prompts/realistic-graphics-full.md).

## Context
GAMMA's look comes from shader mods (SSS 24, Atmospherics) that replace files under `gamedata/shaders/r3`. We want
our own realistic set without touching mods and without losing them: a player must be able to go back to the mods'
look at any time, and every mod shader we do not replace (3DSS lenses, HUD, NV, UI) must keep working.

## Decision
- `xrCore/ShaderSet` answers "do we have our own source for `r3\<name>.<ext>`?". It is consulted at every place the
  renderer reads shader source: `_CreateVS/PS/GS`, the templated HS/DS/CS loader (`ShaderResourceTraits.h`),
  `CSCompiler`, the `#include` handler in `r4.cpp` and the include walk of the source CRC. A missing name falls back
  to `$game_shaders$`, so the set can grow one file at a time.
- Sources live in `src/shaders_realistic` (the gamedata layout) and are compiled into libxrCore by
  `cmake/embed_shaders.cmake`. `XR_SHADER_SET_DIR` reads a working copy first, for iteration without rebuilding.
- `r__shader_set mods|realistic` (default `mods`) is read when the renderer is created; a change needs a restart.
  The ImGui window "Realistic graphics" and the launcher show it.
- `realistic` compiles into `shaders_cache/r4_realistic` and never takes a mod's precompiled shader, so the two sets
  never share binaries.
- The SSS feature probes (`o.ssfx_*`) see files of the active set as well as gamedata.

## Consequences
- `mods` is byte-for-byte the old path: `ShaderSet::open` returns nullptr while the set is off.
- No mod file is changed or shadowed on disk; the set is in the engine only.
- Restart instead of a live switch: compiled shaders and SSS pass flags are fixed per renderer instance.
- Owned files must be our own work (clean-room rule of the master prompt); the repo never carries mod shader code.
