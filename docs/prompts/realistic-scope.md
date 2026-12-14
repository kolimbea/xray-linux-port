# Task: the most realistic optical scope in X-Ray Native (engine only)

You are the lead engineer on X-Ray Native (GAMMA on Linux, Vulkan port of the X-Ray Monolith engine),
repo /home/verboten/projects/xray-linux-port, engine worktree build/mt-wt (branch stage-4-upscale).
Read CLAUDE.md and STATUS.md `## NOW` first. Goal: make aiming through a magnified optic look and behave like
a real riflescope, without breaking any mod, save or Windows compatibility.

## Hard constraints (never break)
- Engine-only. Never edit GAMMA mods (scripts, shaders, configs) or ~/Games/gamma. New effects are engine
  shaders/passes behind cvars, default OFF until the user approves; every one can be turned off alone.
- GAMMA's lens shaders (model_scope_lense / models_lense_scope, Boomsticks) keep working unchanged: they
  sample `$user$viewport2` (rtSVP) at the lens mesh UVs, x squeezed by the aspect. 3D shader scopes (3DSS,
  phase_3DSSReticle) and stock 2D scopes must look exactly as today when the new cvars are off.
- Builds on what exists: r__true_pip (scope view rendered every frame, RenderScopePass in r4_R_render.cpp),
  r__true_pip_vrs (coarse shading of the scope view by lens minification, svp_lens.h), the scope twins
  (svp_rtset.cpp). Do not regress r__true_pip 0.
- Performance: aimed frame time may grow at most 10 % over r__true_pip 1 today (wpn_val_tac_pka aimed,
  zz_pip_test hold: ~780 frames / 20 s on the GTX 1650 Ti). Prove with in-run A/B or >= 2 runs per variant.
- Verify everything: screenshots (zz_pip_test lowest/highest zoom, turned), tools/regress.sh, validation
  layers (XR_VK_VALIDATION=1, sync validation) 0 messages, ASan run of the PiP fixture.

## Realism features (each its own cvar and commit, in this order; measure and screenshot each)
1. Exit pupil / eye box: a dark ring that narrows and shifts when the eye is off the optical axis (weapon
   sway, recoil, movement, aim-in transition); full black-out when far off. Driven by the HUD weapon's lens
   position relative to the screen centre, not by a fixed vignette.
2. Parallax: the reticle drifts against the target when the eye is off axis, scaled by the distance from
   the scope's parallax-free range (default 100 m) to the aimed point.
3. Reticle planes: first focal plane reticles scale with magnification, second focal plane ones stay fixed.
   Use the existing per-weapon zoom data; no new mod data required (fall back to today's look).
4. Optical image: slight barrel distortion and edge softness, lateral chromatic aberration at the edge,
   light transmission loss (~5-10 %), all strongest at the lens rim, zero in the centre.
5. Focus / depth of field inside the scope view only: sharp at the aimed distance, near objects blurred at
   high magnification (separate from the SSS weapon DOF the user turns off in MCM).
6. Scope shadow at the eyepiece when turning fast, glare/flare when looking near the sun, optional lens
   dirt. Night: no brightness gain beyond what the scene gives (no free night vision).
7. Magnification-correct field of view and mouse sensitivity scaling (zoom fov from the weapon's data;
   sensitivity scaled by real-FOV ratio, behind a cvar).

## Deliverables
- Each feature: commit (author kolimbea, no Co-Authored-By / Claude-Session trailers), cvar documented,
  before/after screenshot pair, A/B numbers, regress OK. STATUS.md updated after each step.
- A short tester note (English, Discord-ready) listing the cvars and how to turn them on.
- Never push or publish without the user's explicit "так"/"пуш".
