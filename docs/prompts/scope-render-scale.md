# Task for Sonnet: scope pass at a lower render scale (implement + verify)

Read first: `CLAUDE.md` (binding rules), `STATUS.md` section `## NOW` (first ~30 lines only). Reply to the user in
Ukrainian, short. Engine worktree `build/mt-wt` (branch `stage-4-upscale`), build `build/monolith-mt`.

## Goal
With true PiP (`r__true_pip 1`) the scope view is a second full scene render at the full render size, but the lens
shows it as a small disc (minified ~3-8x). Render the scope view at a smaller size and gain frame time, with no
visible loss on the lens. New cvar `r__svp_scale` (float 0.25..1, default 1 = today's behaviour exactly), later a
launcher slider. Success = measurable gain (A/B, >= 2 runs) at `r__svp_scale 0.5`, lens picture equal to the eye,
0 validation errors, no change at all with the default 1.

## What already exists (do not rebuild it)
- `src/Layers/xrRenderPC_R4/svp_rtset.{h,cpp}`: `SvpRtSet` makes "twins" of every screen-size render target for
  the scope pass and swaps them in (`Swap()`). `Build(owner, w, h, scale)` ALREADY takes a scale (twins are created
  at w*scale x h*scale), but both callers pass `1.f`: `r4_R_render.cpp:149-150` and `:873`.
- `shared_target()` in svp_rtset.cpp: targets NOT twinned (stay full size): `rt_secondVP` (the scope result the
  lens samples), ui, smap, tonemap/lum, ssfx bloom/blur. The scope pass still samples some of these.
- The scope pass: `r4_R_render.cpp` ~880-1000 (`RenderScene(); RenderToTarget(rtSVP); scope_optics::apply(...)`),
  VRS for it: `scope_shading_rate()` (already coarser shading by lens minify; keep it working with the scale).
- Lens minify estimate: `scope_lens_minify()` in `src/Layers/xrRender/r__dsgraph_render.cpp:1082` (`g_svp_lens`).
  Use it for an automatic scale later (step 5), not in the first version.
- Lens shaders (GAMMA 3DSS, stock lense_scope) sample `rt_secondVP` with mesh UVs 0..1, so a smaller source is fine
  for them as long as the copy into `rt_secondVP` fills it (or `rt_secondVP` itself is scaled — decide in step 1).

## IMPORTANT (lead, 2026-12-15): GAMMA's scopes are 3DSS, and a 3DSS lens does NOT minify
All GAMMA scopes are 3DSS (mod 410). Its lens shader (models_scope_reticle.ps:787-791) samples the frame copy at the
lens's own SCREEN position: scope_tc = (screen_tc - 0.5) / IMAGE_SIZE + 0.5 (+ a small parallax shift), with
IMAGE_SIZE = 0.2 * s3ds_param_2.w + 0.8 (~1.1 at full aim; GAMMA log: s3ds_param_2.w = 1.501). So the lens shows the
scope pass about 1:1 in pixels, only the disc it covers. A lower render scale would visibly blur 3DSS lenses
(g_svp_lens.minify stays 0 for them: they are drawn from mapScopeHUDSorted, not mapHUDSorted).
=> For 3DSS the gain is NOT a lower scale but rendering only the part of the scope view the lens samples: a scissor /
smaller viewport around the lens disc (its screen bounds from mapScopeHUDSorted + the IMAGE_SIZE/shift margin).
Do step 1 for BOTH ideas, measure how big the lens disc is on screen (share of pixels) and report before coding;
the lower scale stays only for stock second-viewport lenses (rare in GAMMA).

## The real work: everything that assumes "screen size"
A smaller twin set only works if every pass of the scope frame uses the twin size. Audit (grep) and fix:
1. Viewport/scissor: `u_setrt` and friends in `r4_rendertarget*.cpp` — must follow the bound target's size, not
   `Device.dwWidth/dwHeight` (grep counts: r4_rendertarget.cpp 23, phase_PP 17, phase_combine 9, accum_direct 4).
2. Shader constants: `screen_res` (`src/Layers/xrRender/Blender_Recorder_StandartBinding.cpp:639`) and any other
   binder built from Device size (pos_decompression, ssfx constants, `ogse`, rain/water). During the scope pass
   they must give the twin size. Mod shaders (SSS 23/24, Atmospherics, 3DSS) read `screen_res` — never change the
   shaders (GAMMA mods are read-only); make the constants right instead.
3. Depth: the scope pass depth buffer must be the twin size (check `HW` depth / `rt_Base_Depth` twinning).
4. Full-screen quads whose UVs are computed on the CPU from Device size (`RCache`/`Fvector2 p0,p1` + `w/h`).
5. Shared (full-size) targets sampled during the scope pass: sampling them by UV is fine; by pixel (`Load()`,
   `SV_Position` without scaling) is not — list them and handle each (twin it, or skip that pass in the scope).
6. Upscalers: with FSR/DLSS the scope pass already runs at render size (`dlss::BeginSecondView`); the scale must
   multiply the render size, and the upscaler must stay off for the scope view as today.
7. `RenderToTarget(rtSVP)` / the copy into `rt_secondVP`: from a smaller source it must stretch (a draw, not
   `CopyResource`, which needs equal sizes; the Vulkan backend logs dropped copies as bugs).
8. vid_restart / resolution change / `r__svp_scale` change at runtime: rebuild twins (`Matches()` takes the scale).

## Steps (commit after each green step; small logical commits; author rules from CLAUDE.md)
1. Read the code above, write a short list (in this file, section "Findings") of every place from the audit that
   must change, with file:line. Decide how `rt_secondVP` is filled. No code yet. Send it to the user/critic first.
2. Add `r__svp_scale` (CCC_Float 0.25..1, default 1) in `xrRender_console.cpp`, pass it to both `Build` calls.
   With 1 nothing may change: run the regress shots (below) and compare with the last good run, 0 differences.
3. Make the audit fixes one group at a time (viewport -> constants -> depth -> quads -> copy). After each group:
   build, one aimed run at 0.5 with screenshots, look at the lens (and compare to 1.0).
4. Verify (all must pass, report numbers):
   - Aimed screenshots at 1.0 / 0.5 / 0.35 with SSS 23 (`build/fixture-gamma`) and SSS 24 (`build/fixture-sss24rel`):
     lens picture correct (no offset, no stretched quarter, fog/shadows/water in place, reticle in place).
   - `XR_VK_VALIDATION=1` run aimed at 0.5: 0 VUID errors.
   - Performance: same aimed hold, 0.5 vs 1.0, >= 2 runs each (or in-run A/B), frames per 20 s and GPU ms.
   - Without true PiP (`r__true_pip 0`) and not aimed: identical to before (regress shots 16/16, perf within noise).
   - vid_restart and a resolution change while aimed: no crash, lens still right (fixtures `zz_vidmode*`, see STATUS).
5. Only after 4 is green: optional auto scale from `g_svp_lens.minify` (e.g. scale = clamp(2/minify, 0.35, 1) with
   hysteresis like `scope_shading_rate`), and a launcher slider "Scope render scale" next to the other scope
   settings (`tools/launcher/main.cpp`, section "Fine-tune the scope"; test in `tests/launcher_upscaling.cpp`).
6. Update `STATUS.md` `## NOW` (done / numbers / open issues). Do not push or publish; leave the push commands.

## Test recipes (from CLAUDE.md and STATUS; do not rediscover)
- Aimed scope run: `echo aim > build/fixture-gamma/appdata/pip_test.txt` (fixture `tools/fixtures/zz_pip_test.script`,
  copy it into `build/fixture-gamma/gamedata/scripts/` if missing), then
  `XR_BIN=$PWD/build/monolith-mt/xray_vk tools/run_level.sh 2 300` (XR_BIN absolute). Unlink the flag afterwards.
  Cvars for a run: append CRLF lines to `build/fixture-gamma/appdata/user_bench.ltx` (back it up, restore after).
- Regress: `tools/regress.sh` (shots + perf); screenshots compare with the stored baseline.
- Logs: grep only (`FATAL|ERROR|! vk|VUID|\[SVP\]`), never read whole. `XR_SCOPE_DEBUG=1` logs the scope state.
- Build: `TMPDIR=$PWD/build/tmp nice -n 19 ninja -C build/monolith-mt xray_vk` in the background. Header change
  ~25 min, .cpp ~2 min: keep changes in .cpp where you can (extern declarations in .cpp instead of headers).
- Edit C++ with python/sed (a formatter hook rewrites whole files on Edit).

## Stop and ask (write to the user, do not guess) if
- a mod shader reads a full-size target by pixel and the only fix would be changing the shader;
- the gain at 0.5 is below ~5 % of frame time (then the change is not worth its risk: report and stop);
- anything changes with `r__svp_scale 1`.

## Findings
(Sonnet fills this in at step 1.)
