# Slop-Ray Engine v0.7.9-dev: what is worth taking

Source: github.com/smoke-0n-the-water/stalker-dlss-fg-bodycam-pip, tag v0.7.9-dev (e6d1907c, 2026-12-18), local copy
`build/research/dlss-fg-bodycam-pip-v0.7.9/` (src = git, assets = full pack, not unpacked or run). Same base as ours
(Modded Exes MT); GSC licence, non-commercial. Credit the author of each ported commit.
Read: shadow cache, sun cache, save loader, scheduler, render wait, streaming notes, commit texts since v0.5.
Second pass: scopes, Steam Audio, Bodycam, grass, streaming, job system, readmes (notes and key files, not every line).
Not read line by line: DX12 bridge internals, installer scripts, Bodycam maths. "Ours" = _integration.

## Missing in ours (by reading; nothing reproduced yet)
1. Forgiving save loader (5e76dc29, `alife_save_object_guard.h`): a bad record, a missing parent or squad member is
   skipped with a log line; ours asserts or dereferences null. Save format unchanged. More than 16 damaged records stop.
2. Scheduler (83d3c2e0): ours keeps only the last op per object, so Unregister + Register of one pointer in a frame
   queues it twice; the Registration list has no lock; self-unregister inside shedule_Update spins forever.
3. Render wait (57b04ea5): GameThread changes blends and models while the scene render reads them. Check ours first,
   the thread layout differs.
4. `hud_loading` and `force_hands_bone_parts` are plain globals while a prefetch thread loads models (295b6f04).
5. Grass just off screen casts no sun shadow (0fa383b9). Check against our GPU grass culling.
6. Middle sun cascade reuse (3f7e750c): ours caches the far one only. They report 64.6 -> 71.2 fps for both cascades.

## Ours already has
Lamp shadow cache (stricter: MT_NORMAL only, off when the GPU has no room), far sun cascade cache, UI textures out of
streaming, 4-aligned mips, override animation reset, missing monster motions.

## Lesson
NET_Packet reads past the end must keep returning the buffer (d6136b11): zero-filling broke lamp placement.

## Stutter fixes (measured by the author, not by us)
- db816f4f: script shader calls on items not in hand build no HUD model (9-112 ms per weapon, about 25 on opening a stash).
- aaf4ca1e: HUD models of carried weapons load behind the loading screen (50-90 ms at first draw).
- 37705573: spawns in play spread over frames, 4 ms each; a picked up weapon's model loads on a worker.
- 79bfc166: an NPC's Lua hear callback skips repeats of one source within 1 s (changes what scripts see: opt-in at most).

## Big features
- Steam Audio (1e9221b7, `src/xrSound/steam_audio*`): occlusion by level geometry, reflections, paths round corners, room
  reverb, HRTF, sound delay by distance, outdoor echoes. Needs phonon and data baked per level; 106 files, about 85k
  lines with third-party code. Costs FPS on big levels, off by default there.
- scope_vslr: cube map with distances round the camera, traced as a distance impostor (Szirmay-Kalos 2005). Idea for
  glass, water and puddle reflections of things off screen, no ray tracing hardware.
- Lens after the upscaler, rain on the objective, no DOF in the lens. Author: the sharp lens costs a lot of FPS.
- Bodycam camera: gameplay change, not planned.
- DX12 frame generation, DLSS 5, OptiScaler: Windows and RTX, no use here.
