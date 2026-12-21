# xray-linux-port — status

Goal: native Linux + Vulkan build of X-Ray Monolith (Anomaly/GAMMA engine).
Plan: [docs/PLAN.md](docs/PLAN.md) · Architecture: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) ·
Log: [docs/PROGRESS.md](docs/PROGRESS.md) · Technical audit and roadmap (2026-11-27):
[docs/technical-audit/EXECUTIVE_SUMMARY.md](docs/technical-audit/EXECUTIVE_SUMMARY.md).


## NOW - 2026-12-20 19:50 coordinator: SSS24 replacement chain (branch ai/codex/t-0120-sss24-map, not merged)
- Built+tested on fixture-rel269 (0 FATAL each): T-0119 GTAO (r__ao_mode gtao/temporal: AO 1.16-1.18 ms vs stock 1.11),
  step 1 (codex), step 2 592ce1bf9 (Claude: engine camera motion vectors r__own_mv 0/1/2, per-view history, pass 0.06 ms),
  step 4 61d108bda+ef662d5b6 (Claude: Hi-Z SSR r__ssr_mode 1: ssr 1.01+hiz 0.08 vs mods 0.97 ms; quality not proven, rain shot same).
- Recoil build xray_vk_recoil: scope pip OK 23.3 ms; the shot itself not exercised (fixture quits first).
- Codex chain resumes 22:06 with steps 5-11 (steps_rest.txt); reports in briefs/t-sss24-step*/report.md.
- zz_pip_test: new env PIP_TEST_WEATHER (e.g. w_storm1), PIP_TEST_DELAY_S.
- Open: merge chain branch into ai-integration after review; release still waits for "публикуй".
- ai-integration 88bc4b4ae (NOT BUILT/RUN): XR_VK_AB_ONLY=<name> limits A/B to one feature (names in
  src/Layers/xrRender/ab_select.h). Earlier XR_VK_AB runs toggled light cache/scope scissor/sun cull/pip copies together.
- ai-integration 6c2589297 (NOT BUILT/RUN): VRAM budget = largest device-local heap only (was +240 MB BAR heap:
  streamer saw 86% while the real heap was 91% and spilling). Verify: run f3-style GPU run with XR_TEX_STREAM=1, no "outside VRAM".

## NOW - 2026-12-20 14:00 coordinator (ai-integration 83c0544b8, NOT BUILT yet - user playing, one build pending)
- 2026-12-20 afternoon (lead, integration ai-integration): built all merged work (0 errors), 0 FATAL in runs.
  MEASURED: grass GPU cull in-run A/B = no gain (12.63 vs 12.63 ms, GPU 11.10 vs 11.13); the "20.3 -> 13.0 ms" of
  separate runs was scene noise (same flags give 12.7..20 ms, draws 2400..3000) - do not publish it. Only in-run A/B counts.
  XR_TEX_STREAM back off (2a71b2592): spilled 0.4-1.4 GB textures out of VRAM. Hand lag in scope FIXED 4da7abb3d
  (aim sway turned only the right arm; left hand drift 2.27 -> 0.00 cm, hud_ik_trace + PIP_TEST_TURN=1.5).
  Scope crash (tester v0.2.7, SIGSEGV r_dsgraph_render_ScopeSorted after "scope flir -> none"): fix 539ca9d57 (scope
  queues cleared every frame); NOT reproduced: tools/fixtures/zz_scope_swap_test (12 aimed weapon destroys) no crash on old build.
  Next: in-run A/B of XR_GC_NO_LATE (needs an AB hook in xrEngine), shotgun/pathfinding/corpse checks, tex stream budget.
  Merged since the last build (all env-gated default off unless noted): T-0102 grass pool leak + one-pass shift (on),
  T-0103 XR_JOIN_TRACE, T-0105 XR_PIP_SCISSOR_2D, T-0107 XR_PIP_SKIP_COPIES, T-0112 XR_GC_NO_LATE, T-0116 XR_PIP_SCALE,
  T-0117 XR_GRASS_GPU_CULL (GPU frustum+Hi-Z grass cull, indirect draws), T-0118 XR_TEX_STREAM (mip streaming),
  Next Gen 1.0.4 ports (on): T-0106 anim crash guards, T-0108 chemlight cut-off, T-0109 shotgun mixed ammo + unjam,
  T-0110 NPC stop fire on stagger, T-0111 tutorial/smart cover guards, T-0113 anomaly HOM, T-0114 companion path
  pool 256k (+~10 MB) + g_shotgun_finish_shell_on_cancel (0), T-0115 stuck corpse damping, r4_puddle_level_scale.
  Build dir now uses ccache + mold (build/tools/bin, local, no system packages) and -g1.
  NEXT: run /home/verboten/.claude-second/jobs/260a4954/tmp/s/big_run2.sh (one build + all test runs), read logs for
  crashes, then A/B each flag; watch shotgun jam vs GAMMA jam scripts, pathfinding CPU spikes (4x visit limit).
## 2026-12-20 06:00 coordinator (ai-integration 28e5687dc; measurements in its docs/optimization/HISTORY.md)
  ACCEPTED, on by default: adaptive local-light shadow cache (T-0086..T-0098, cd70525b0): static lights' plain static
  casters cached, used only while the GPU has room. In-run A/B Bar: CPU-limited frame -0.78 ms (16.57 -> 15.79),
  GPU-limited gate off, no loss; screenshots equal; 15-level tour with the cache forced on: no cache error.
  XR_LIGHT_SMAP_CACHE=0 off, =2 always. hud_ik_sync on by default (user decision, bc09acdfb). LOD imposter batch fix.
  Below threshold, kept off: T-0082 CB dedup, T-0088 draw fast path, T-0092 bulk bones, T-0077 reverted.
  CPU zones (r_cpu_stats): main 15.4 ms = rLights 3.2 (now cached), rSun 2.7, UpdateRT 2.2 (GAMMA Lua), rGbuffer 1.7.
  Release notes draft: docs/release-notes/v0.2.8-draft-next.md (add the light cache line).
  Known: level tour fatal in mod more_dangerous_phantoms (db.actor nil on unload) = same order as upstream Windows
  (T-0099); optional hardening: destroy actor last on unload (not done).
  NEXT: T-0100 free cache VRAM while gated off (claude-1 running) -> AMD/tester check of the cache -> rSun CPU.
## 2026-12-20 03:00 coordinator night run (ai-integration 2ba253e82; binaries in build/night-1220, results in
  ai-integration docs/optimization/HISTORY.md). Accepted: T-0073 prelink (slow links after load 90/322 ms -> 5/23 ms).
  Rejected: T-0054 descriptor skip (-0.06 ms prepare, CPU-bound), T-0077 PiP smap scissor (reverted, 100% coverage).
  Default off, below threshold on GTX 1650 Ti: T-0074 scope sync (-0.12 of 0.44 ms ceiling; AMD tester A/B candidate:
  XR_VK_AB=1 XR_VK_SCOPE_SYNC=1), scope grass cull (pip grass 0.40 -> 0.19 ms; retest in a field).
  CPU-bound profile (800x450): main thread 14.4 ms = critical path, seqRender 8.8 (prepare 3.0), UpdateRT 2.0.
  New diagnostics: long frames >50 ms logged; r__gpu_pass_stats per sun cascade (smap0/1/2); PIP_TEST_HOLD_S.
  Found: sync validation (XR_VK_VALIDATION=sync / VK_KHRONOS_VALIDATION_VALIDATE_SYNC) reports nothing with shader
  objects, even with all barriers removed -> use screenshot diffs. Fixture: play_scopes.txt moved to build/night-1220
  (RESTORE it), test ltx files user_bench_{probe,cpu,abg,gpp}.ltx in fixture appdata.
  NEXT: codex T-0075 (render CPU zones, launches 04:25 by itself) -> measure -> pick the main-thread optimization.
## 2026-12-20 coordinator, agents driven directly (app stopped). ai-integration ef9f8f1ce, NOT built yet (user was playing).
  New on ai-integration: 097622c6e isRendering atomic; 0f85605b2 docs/optimization/HISTORY.md; 15306b916 slow-link log says
  "disk cache"/"compiled"; T-0073 d070d86a7 (claude-1) background prelink of Vulkan programs from programs.list in the binary
  cache dir (XR_VK_NO_PRELINK=1 off). Why: tester log (RX 6750 XT, v0.2.7, cold cache) = 87 links / 1.9 s hitches right after
  load, up to 213 ms each; warm cache here = 0 links >2 ms. Gap: a fresh install has no list (idea: ship a default list).
  Probe branch probe/scope-barrier-ceiling 1a430a374 (NEVER merge): XR_VK_PROBE_NO_SCOPE_BARRIER=1 + XR_VK_AB drops the
  full barrier of each rendering scope in B windows = GPU ceiling of finer sync (tester: 84 scopes/frame, GPU 15.4 of 17 ms).
  NEXT when the PC is free: 1) build ai-integration; Bar hip regress. 2) T-0073 test: run once, delete *.bin keep programs.list,
  run again -> expect "prelinked N" at load, few "linked on first draw"; warm-cache frame/load time unchanged.
  3) build probe branch, XR_VK_AB run hip: if B saves <0.3 ms GPU drop the barrier topic, else plan hazard tracking.
  4) measure T-0054 in a CPU-bound setup (low res). Testers at ~110 FPS are likely CPU-bound (1.4 ms gap to Next Gen).
## 2026-12-19 15:20 coordinator (AI Control Center, ai-integration 0be84e8cb, build 22 OK): merged T-0018/19/25..32/35/39/42/44.
  Measured on fixture-rel269: Bar hip 20.33 vs 20.35 ms (same), 0 fatal. Scope (zz_pip_test aimed): T-0028 sun-cascade fix
  cost +1000 draws/+0.5-1 ms -> T-0042 per-view cache cuts it to +0.1-0.25 ms. Grass fully off saves only 0.5-1 ms in scope
  (T-0034 cancelled). RSS 17.9 GB = staging texture cache by design (low-RAM drop exists), not a leak.
  Torch shadow after vid_restart: r__vk_state_trace (T-0030) before/after = identical raster/depth/sampler/SRV/shaders
  (shader-id collision across stages fixed in T-0044: relinks after restart 40 -> 22). Next: compare constant buffers
  (light matrices/bias) and smap content before/after; zz_torch_restart flag line 3 = trace command.
(2026-12-10 night) — read this first, the rest of the file is history
- 2026-12-19 02:40 COORDINATOR (this session drives ~/projects/ai-control-center for the user): Codex plan T-0024
  (10 tasks T-0025..T-0034: PiP quality, hand lag, PiP history F1/F3, sun cache F2, stock FG, spot shadow reset,
  SSR+MSAA, zone r_float, GPU timing, PiP grass) approved and running; batch build mode (ai-integration, incremental).
  Baseline regress on fixture-rel269 (build/regress-rel269) INCOMPLETE: game RSS reached ~17.8 GB, OOM killer hit
  (l01_escape shots exit 137) -> investigate memory before re-running. T-0018 (prefetch thread fix, reviewed OK by
  coordinator) is 'failed' only because Codex refused review 8x: needs a user decision to re-open.
- 2026-12-19 USER bugs (open, not reproduced yet): (a) poor picture quality in the PiP scope view; (b) the hand lags
  behind the weapon. Leads from the agents' audit (docs/audit, branch ai/claude-1/t-0009-task, unverified): F1 skinned
  models lose motion in the main view with True PiP (CSkeletonX::_Render shifts prev bones on dwFrame) -> TAA/FSR smear
  + possible hand/weapon desync; F3 exposure adapts 2x faster with PiP; F8 scope pass culls grass by the main frustum.
  Also check 35060d41e (scope axis without smoothing) and r__scope_scissor 780f64446 for (a)/(b). Needs a game run.
  Full bug list from testers: see the 2026-12-17/16/15 entries below (torch shadow after vid_restart, CCustomZone r_float,
  jk Arc rain/MSAA-SSR, Rostok exit, lamp blink).
- 2026-12-18 v0.2.8 IN PROGRESS: notes docs/release-notes/v0.2.8.md, monolith/ at ec30a97ae, tools/package.sh v0.2.8 (no publish) log build/tmp/pkg_v028.txt -> built OK, packages in build/dist. Next: smoke on fixture-rel269 (mods + realistic), then user "так" -> push engine + root, package.sh --publish.
- 2026-12-17 tester Pro_Triforcer (v0.2.7, RX 580 RADV): flashlight shadows wrong after vid_restart / toggling
  r_upscaler_post_after until game restart. Partly REPRODUCED on fixture-rel269 (his full cvar set user_tester.ltx,
  tools/fixtures/zz_torch_restart.script): after vid_restart small ground casters get long hard shadow streaks in
  the torch cone, v0.2.7 and current build, also with upscaler off. NOT the cause (each tested): torch position/smap
  size (logged equal), spot shader variant (not recompiled), m_SMAP_res, ls/sun depth-bias cvars (equal), sun
  cascade cache, r__optimize_shadow_geom, g_legs, SSS light screen shadows, weapon in hands, light static-capture
  cache (forced recapture). Next: capture the spot smap before/after (RenderDoc), compare VK raster/sampler state.
- RULE (user 2026-12-17): every test ONLY on SSS 24 release + newest Atmospherics 2.69 = build/fixture-rel269
  (dlss_gamma layer linked in, FSR3 active, launcher skip rules applied).
- 2026-12-17 scope FPS (tester: aiming drops more than Next Gen): engine 780f64446 r__scope_scissor (default 1) - the 3DSS scope pass renders only the weapon model's screen box; in-run XR_VK_AB abakan_1p29 aimed GPU 35.3 -> 29.8 ms; validation 0 VUID. 35060d41e scope axis follows the barrel without 0.12 s smoothing. a6332d0b5 XR_SCOPE_DEBUG PiP state log. Open: suspected sign flip of r__scope_axis (Specter turn shot, unproven); Specter zoom press reports IsZoomed false; non-3DSS lens scopes still full-size pass. Not pushed.
- 2026-12-17 USER REVIVED realistic: full own replacement of SSS24+Atmos (details/next: HANDOFF-realistic.md). Engine 6c09e9672 cache salt (white-haze fix), 37b7b3e65+2fd467ee7 AgX tonemap, a097e8717 own fog, 6d5af59d1 own GTAO, e7c1c0768 foliage transmission + GTAO Atmos fix; 78d50b021 AgX on Atmos; 95500eba2+40dfbba07 sky-hue fog; ec17909c7+4b45074f6 our sun/lamps also without Atmos (GAMMA default); b38b1604a GTAO 3.4->1.3 ms; d4fa024c8 temporal+multi-bounce GTAO (52b110e1e binds albedo); 729cedd80 log-average exposure; ec30a97ae AgX sat 1.15 (neutral concrete); own volumetric tried, dropped; cost = mods within noise (interleaved fixture-gamma: realistic 19.78/19.02 vs mods 18.85/19.99 ms GPU). Not pushed.
- (superseded) 2026-12-17 USER: realistic graphics shelved ("в далекий ящик"). Do NOT push the realistic commits, do not continue M-work unless the user asks again. Commits stay local (engine stage-4-upscale since 80d0f372d, root main since e0a2896).
- 2026-12-17 Realistic M7-M10: M7-M9 decided NOT to replace SSS/Atmos foliage, SSR, water, post (mature, GAMMA-tuned, budget); our surfaces made consistent with them (docs/realistic/m7-m9.md). M10: player/modder doc docs/realistic/players.md. Open: presets Low..Ultra (only r__realistic_cloud_shadows exists), own GTAO (M4), physical sky (M5), launcher page text. Nothing pushed: engine stage-4-upscale commits since 80d0f372d + root main.
- 2026-12-17 M6 realistic done: 044e06826 wet surfaces (engine wetness, hemi-gated, porosity darkening, film) — our surfaces had lost Atmos wet roughness in M3/M4. 0be781945 fixes: async texture load use-after-free (signal 11 CTexture::Load, repro 3/3) + realistic fallback that exited the game. Engine rain pass/SSS puddles kept. 0 fatal, 0 VUID, no GPU cost. Next M7 vegetation (tree branches). docs/realistic/m6.md.
- 2026-12-17 M5 realistic done: cloud shadows on sun light (weather dome textures or fBm with cover from weather name; GAMMA weathers have no dome clouds), r__realistic_cloud_shadows. Physical sky/aerial perspective NOT done (would fight weather skyboxes + Atmos fog). 0 fatal, 0 VUID both modes, no GPU cost. Next M6 weather (wetness/puddles, terrain ownership). docs/realistic/m5.md.
- 2026-12-17 M4 realistic done: engine 0ae38e556 (ambient/hmodel uses our metal+roughness; includer fix: nested includes of @mods files now set-first like CRC — before, overriding a mods header did nothing). e4005c549 AI null-deref fix (make_object_visible_somewhen, crash seen twice). 0 fatal/0 fallback both fixtures, 0 VUID both modes, no GPU cost. Own GTAO deferred to M10 (would add on top of SSS AO). Next M5 atmosphere. docs/realistic/m4.md.
- 2026-12-17 M3 realistic done: engine c288a38ef (own GGX+multiscatter response to sun/omni/spot on our surfaces, wrapper over installed accum shaders; installed shadows/PCSS/SSS contact shadows reused; cascade snapping already in R_sun.cpp). 0 fatal both fixtures, 0 VUID both modes; GPU +0.1..0.5 ms vs M2 (A/B same binary). Over budget slightly (realistic <= mods): M10 must win it back. Next M4 (GTAO/indirect, combine). docs/realistic/m3.md.
- 2026-12-17 M2 realistic done: engine b9c858f70 (own deffer_base_* G-buffer PS x36, rt_Material slot 4, material classes from texture paths, r__realistic_debug 1..7, @mods include, compile fallback). Checks rel269+gamma: 0 crashes, validation 0 VUID both descriptor modes, GPU mods 20.14/20.33 vs realistic 20.57/20.31 ms (noise), mods pictures within run noise. Deferred: terrain->M6, trees->M7, HUD->M3. Tools: tools/views_shot.sh (+VIEWS_DEBUG), tools/contact_sheet.py, zz_views_shot fixture. Next M3 (own sun/omni/spot light for our materials, mods' function for the rest via @mods wrapper). docs/realistic/m2.md.
- 2026-12-16 M1 realistic done: engine 80d0f372d r__shader_set mods|realistic (xrCore/ShaderSet, src/shaders_realistic embedded, XR_SHADER_SET_DIR dev dir, cache shaders_cache/r4_realistic, ImGui 'Realistic graphics', launcher 187c366, ADR 0006). Verified on fixture-rel269: pass-through of 2 mod shaders via XR_SHADER_SET_DIR -> 296 cached shaders byte-identical to mods cache, validation+sets 0 VUID, 0 crashes. regress.sh not run (mods path unchanged). Next: M2 per docs/prompts/realistic-graphics-full.md (first owned shaders), needs plan.
- 2026-12-16 late: exit crash fixed 2df169381; Intel sets cache e56aa39ae (prepare 4.0->2.8 ms, validation clean); grass sector test hoist c83f8f622 (no measured gain); test pkg v0.2.8-test1 in build/dist (not published, smoke OK) for jk. Arc: render CPU 3.6 us/draw (timeline), white grass/splashes = suspect Atmos derivatives, waiting jk XR_VK_DESCRIPTOR_SETS=0 test. Realistic graphics: master prompt docs/prompts/realistic-graphics-full.md, M0 audit docs/realistic/audit.md done; next M1 (needs baseline + plan, wait for 'так'). Engine commits after df1c186af not pushed.
- 2026-12-16 RELEASE v0.2.7 PUBLISHED (pre-release, engine df1c186af = upstream dev-mt 12-15 before SSS24, incl. #919 revert; Intel descriptor sets; scope window). Smoke: tarball binary loads l05_bar, 0 FATAL. AUR not pushed. Next: Arc feedback, SSS24 port, ReShade-FX in engine (awaiting download OK).
- 2026-12-16 day (lead, second account), engine stage-4-upscale (local, 89 commits ahead of kolimbea, NOT pushed):
  36406dfe6 Intel: descriptor sets instead of push descriptors on discrete Intel (ANV copies the old push set out of WC
  VRAM, ~17 us/draw on Arc; XR_VK_DESCRIPTOR_SETS=0/1 forces). Validation clean both modes (NVIDIA), Release+2.69 0 NaN
  both modes; NOT run on a real Arc -> needs jk test build. 28cf6bbed in-game ImGui File > Realistic scope (all
  switches/strengths, cfg_save) + g_scope_breath_key (bind name, "default" = walk key); launcher has the same combo.
  340154c35 merge upstream dev-mt up to 60eb6fff9 (55 commits, before SSS24) + 5b3220343 Linux fixes; 48b898212 own
  s_terrain_h build (interim). regress.sh OK (gpu +0.9 %, frame -0.9 %, 0 views over limits). NOT built/checked by run:
  in-game scope window and breath key (only compiled).
  NEXT: port upstream SSS24 renderer (dev-mt 596c2e9a5/88436bd52: own post chain rt_sceneAA/rt_sceneFinal when
  ssfx_core = screenspace_common.h exists = nearly every GAMMA install, FSR3Wrapper/NGXWrapper/Streamline = Windows only,
  sun cascade cache rt_sun_smap_depth vs ours, rt_ssfx_3dssmask vs rt_ssfx_pos_special); trial merge = 28 files, ~65
  hunks. Then drop own s_terrain_h. Alt sights (zz_alt_sight_test): switch works 0->1->0 on 4 weapons, ACE21 ACOG alt
  pose identical with realistic scope on/off = GAMMA config. Tester zone crash (CCustomZone::Load r_float): waiting for
  the crash log's first lines (missing key in a mod's zone section).
- PLAN 2026-12-16 night (lead, second account): 1) commit zz_weather_ab + tools/fxc_scan (Windows FXC under wine with
  the decoded Modded Exes defines; checks mod shaders the way Windows compiles them). 2) Atmos 2.69 on our engine: black
  terrain + NaN in $user$position (DEFER_PART0): deffer_terrain_*_flat_d reads s_terrain_h, no engine branch binds it;
  capture dump -> first NaN pass, find what s_terrain_h should be, bind it (.cpp), shots rain/clear Cordon. 3) Then A/B
  the tester fix atmos_fix269 (5 files, scratch) on our engine: same picture. 4) Rain "blocky wet road" (user, r__vrs 255
  + FSR3): puddle scene A/B r__vrs 0/255, if VRS -> keep wet/SSR passes at full rate. 5) Scope scissor
  (docs/prompts/scope-render-scale.md). Push/release only after "так".
- 2026-12-16 tester jk (Windows Modded Exes, Proton GE 11-19/Cachy, Arc B580, GAMMA + SSS 24 + Atmos 2.69): FXC X4580
  atmos_light_volume.h, X4014 accum_sun/pbr_brdf_character, X4014 rain_patch_normal. NOT reproduced: FXC 10.0.26100 +
  10.0.17134 (GAMMA-Linux winetricks), wine GE 11-12/11-19, his decoded defines, all 22 Atmos 2.69 features, both mod
  orders. Real rule breaks in Atmos 2.69 (gradients / early return in [branch]) -> 5-file fix sent (FXC both: same 15
  legacy-file failures as unpatched, DXC 545 programs 0 errors). Waiting for his result.
- 2026-12-15 weather matrix (fixture-summer SSS24+Atmos, Cordon/Agroprom/Bar x 6 weathers x 13/23 h + 7/19 h, capture nan
  + audit each, results build/tmp/matrix): 48 runs, 0 crashes, 0 NaN/Inf, 0 validation errors; 46 full, 2 Agroprom day
  runs stopped at 6-7 shots (mutant fight at the spot; zz_level_shots now keeps actor health 1). Audit extra findings,
  all same as upstream/CnRJay: ssfx_bloom_combine reads s_ssfx_bloom, engine binds s_bloom -> t0 keeps the last upsample
  s_bloom (tmp4_2) by set_Textures leftover, as on Windows by code (our slots compact like FXC); A/B by dump max not
  conclusive (scene not deterministic). SSS24 water s_rainsplash/s_water_height2 ($user$ssfx_rain_ripples,
  _water_waves_tmp) never created here; CnRJay creates them but never writes. generic0_r only with MSAA (upstream same).
  chansen v0.2.6 crash: Atmos RC8 bloom (needs SSS24 screenspace_materials.h) over SSS 23 - mod mix, Discord text given.
- 2026-12-15 SSS 24 + Atmos graphics hunt + shader debugging tools (engine 596c05e89, root 4370706, docs/vk/shader-debugging.md):
  r_shader_audit (+fixture zz_shader_audit), XR_VK_CAPTURE=nan|dump, XR_VK_VALIDATION=gpu|sync, tools/shader_variants.sh.
  fixture-summer runs: Cordon 9/13/21 h shots fine, 0 shader errors; capture in level 89 scopes 0 NaN/Inf; GPU-AV 0 errors;
  variants scan 21 sets: only Boomsticks particleTGZ.ps (mod bug, GBUFFER_OPTIMIZATION never defined, Windows too).
  Audit found m_prev_to_curr unbound (SSS 24 docc disocclusion read zero matrix) -> binder as CnRJay; audit confirms it is
  set now, visual effect (less AO/SSS ghosting when moving) NOT checked by eye. Left as on Windows (CnRJay same):
  s_ssfx_sss missing in SE_SUN_NEAR_MINMAX and spot_unshadowed, m_cascade_id, ssfx_shadows. Not pushed.
- 2026-12-15 scope check (SV-98, SSS 24, all effects on vs off): no errors. g_svp_lens.minify is 0 for 3DSS lenses
  (drawn from mapScopeHUDSorted), so r__scope_true_mag and the minify VRS are inert there - BY DESIGN OK: the 3DSS lens
  samples the scope frame at its own screen position x1/IMAGE_SIZE (0.2*s3ds_param_2.w+0.8 ~1.1), i.e. already about
  true magnification (~10 % over) and 1:1 pixels. Consequence: a lower scope render scale would blur 3DSS lenses; the
  gain for 3DSS is a scissor around the lens disc (prompt updated). Open: optional 10 % IMAGE_SIZE compensation.
- PLAN 2026-12-15 (day): 1) SV-98 aimed shots SSS 24, scope off vs all effects (running) -> send. 2) After the user's
  "так"/"публікуй": push engine (671feff62 sliders, f09b0502b get_bool/VRS checkbox) + root, release v0.2.7.
  3) zz_pip_test: a sun-facing aimed shot (glare) and check that the shot is taken at full aim. 4) Scope render scale:
  docs/prompts/scope-render-scale.md (Sonnet implements, lead reviews; step 1 findings first). 5) Tester follow-ups:
  chansen (find/overlay.log), VRAM tester (long log), dgarcia (FG after pause). 6) If time: SVT-40 equip crash,
  6.4 GB of never-promoted staging textures (RAM saving).
- 2026-12-15 RELEASE v0.2.6 PUBLISHED (pre-release, launcher fix d3525cf, engine 384c58377 as v0.2.5; AUR not pushed).
- 2026-12-15 lastchansen crash (v0.2.5, new game/load, CALifeSimulator): Lua fatal ssfx_water.script:30 concat nil
  ssfx_water_softborder, after '!MCM given bad path:ssfx_module/water/softborder_mcm'. His game folder has NO SSS shaders
  (all 'SSS ... INSTALLED 0' = no shaders/r3/screenspace_common.h, 42 ssfx_*.ps missing) and no ssfx_water_mcm, yet has
  ssfx_water.script (in stock GAMMA only mod 190 ships all three). Same scripts would fail on Windows -> mod setup, not
  engine (no evidence of an engine fault). Asked for overlay.log, modlist, dangling links (find -xtype l). Launcher
  note: overlay is rebuilt only when modlist.txt/mods.txt/version change, not when a mod's files change (possible stale links).
  Update (3 more logs): 05:49 run had SSS core 1 but ssfx_bloom.ps of SSS 24 (line 10 #include screenspace_materials.h) without
  SSS 24's screenspace_materials.h -> shader compile fatal; later runs (05:58, 06:08) SSS shaders gone -> the ssfx_water Lua fatal.
  = mixed SSS 23 + SSS 24 bloom module, then SSS disabled with its scripts left. Mod setup; told the tester.
  OUR SIDE FOUND (d3525cf, root, NOT pushed, not released): launcher scan_layer used recursive_directory_iterator + `if (ec) break`:
  one unreadable folder in a mod silently dropped ALL later files of that mod (test: 0/40). Fits 'half an SSS'. Now folder walk,
  unreadable folders named in overlay.log + build status. Unconfirmed for chansen: needs his overlay.log after the fix or
  `find <MO2>/mods -type d ! -readable`. Ships with the next launcher release.
  Verified d3525cf launcher end-to-end (scratch XDG_DATA_HOME copy, GAMMA ro-bind, v0.2.5 package, save autotest, 240 s):
  SSS 23 overlay 61526 files: 0 fatal, ~46 fps; SSS 24 RC6 + Atmos RC8.2 (mods.txt replace/top/drop) 62697 files: 0 fatal, 22 fps.
- 2026-12-15 (second session as lead, HANDOFF.md is stale: its bugs 1-4 and TEMP_SDIAG are closed/removed). Deferred list checked, no code change:
  * 'vk optics objects not freed on vid_restart': not a leak. The Vulkan Core/device lives for the whole process (destroy_core() has no caller),
    vid_restart keeps it; vkScopeOptics pipelines are made once, targets resize through c.defer. Only freed by process exit.
  * scope_lens_minify per-frame cost: 1-2 lens items per frame, GetUVBounds scans the lens mesh vertices (hundreds) = microseconds; not worth a cache.
  Left (big, need GPU runs): scope pass at lower resolution, sharing shadows, atomic inPass (device.h = 25-min rebuild), dwFrame phase after vid_restart.
- 2026-12-15 night: RELEASE v0.2.5 PUBLISHED 2026-12-15 (pre-release, 4 packages; AUR PKGBUILD not pushed). Engine 384c58377 (3DSS PiP with FSR/DLSS
  too: scope pass copies its frame for the lenses drawn after reconstruction; FSR3 run on SV-98: x10.66, vuid 0;
  thermal 3DSS under an upscaler still read the main view's heat). Launcher: one 'Realistic scope' switch, no text. Was bde3e7bf5
  (monolith/ switched to it), notes docs/release-notes/v0.2.5.md, packages by tools/package.sh v0.2.5 (no --publish).
  Regress: shots 16/16 ok; perf RUNS=4: GPU 15.41 -> 15.54 (+0.8 %), frame -2.1 %, p99 -4.6 % = OK (first 2-run
  pass read +5.1 % GPU, laptop speed modes). To publish: push engine + root (commands in the final report), then
  tools/package.sh v0.2.5 --publish --no-build --notes docs/release-notes/v0.2.5.md.
  Scope work tonight (all default OFF; launcher section "Realistic scope", 9 switches): r__scope_pip_3dss (3DSS
  scopes as PiP, main view unzoomed, lens reads the scope pass twins of generic_temp/generic2/heat; only lenses that
  sample generic_temp/scene_final: Kobra red dot 0 scope passes), r__scope_axis (scope view along the shot
  direction = barrel with g_aimpos_zoom on, HUD kick low-passed 0.12 s), mouse speed by the lens field
  (g_scope_eye_fov), g_scope_breath now turns the WEAPON (player_hud) not the camera + rotational inertia
  (tau 25 ms + 8 ms/kg) + Shift breath hold (4-9 s by stamina, then shake, gasp). User feedback applied: sens too high
  -> fixed; red dot "in the centre" -> sway/inertia on the weapon; sway too strong -> 1.0/0.3 mrad breath.
  Critic (subagent) review: fixed NaN fov, pass-failure latch (stock zoom 600 frames), weapon-switch lens stamp,
  lag reset after gaps, mouse fov only while zoomed, WaitGameThreadBody stops waiting after 3 timeouts.
  Deferred (next): atomic inPass, vk optics objects not freed on vid_restart, scope_lens_minify per-frame cost,
  Core.dwFrame phase after vid_restart, scope pass at lower resolution (critic's top optimisation), sharing shadows.
  Open: SV-98 lens looked smeared in one run with all effects (not reproduced/rooted; user did not report it);
  SVT-40 (mod 489 model vs mod 71 animation) fatal m_Motions on equip - check whether Windows GAMMA has it too.
- 2026-12-14 scope stage 3 (engine 287093b6f, NOT pushed): g_scope_breath 1 (default 0, changes gameplay: the shot goes
  where the reticle wanders) = breathing 4 s cycle with the pause after exhale, pulse, tremor; crouched less, moving
  x2, tired up to x2.5. Gate: zoomed + scope addon or 3DSS lens (built-in scopes have no addon status). Real objective
  diameters of GAMMA's scopes by section name (sv98 -> 40 mm seen in log; pka not in the table -> estimate). Runs: aim
  fixture pka and sv98, "aim: done". Item 9 (lower scope render scale): not done, VRS already gives 612 -> 772 frames;
  a smaller scope target needs viewports through the whole post chain (big). Item 1 (optical axis per weapon) not done:
  bullets would have to follow it (gameplay, risky).
- 2026-12-14 realistic scope stage 2 (engine 90f72c083, NOT pushed), user list "как в жизни", all cvars default OFF:
  r__scope_true_mag (lens minify measured per frame; pka 8x showed ~1.2x, now drawn at fov 1.7-3.3 deg = real 8x;
  note: 3DSS reticle marks no longer match ranges), r__scope_eye (eye lag 4 mm per rad/s -> exit pupil crescent,
  eye relief ring, smear; 1 rad/s swing: eye 4.3 mm, shadow 1.19, smear 64 px), r__scope_parallax, r__scope_glare
  (sun veil/halo, occluded by the scene at the field edge; heat shimmer). Glare seen in logs (veil 0.018 halo 0.10
  with the sun in view); in the screenshots the sun was behind trees or filled the lens white, so its look is unjudged.
  Hold A/B all on vs off: 780/814 vs 806/800 frames/20 s (noise). Validation 0. ASan (all on, swing+shot): rc 0, 0 ASan
  errors, UBSan only old hits (LuaJIT, luabind, a NaN iFloor in R4 already in earlier logs). Not done: other levels.
  3DSS constants scope_w_ffp/sfp/eyepiece, shader_scope_params are not bound by us nor by Modded Exes (only Next Gen).
- 2026-12-14 realistic scope, done (engine e2d0df407, NOT pushed): r__scope_light (transmission 0.90 + exit pupil vs eye
  pupil from the game's adapted lum, power law calibrated: noon 0.18->4000 cd/m2, 21:00 0.019->0.02), r__scope_dof
  (focus follows centre depth of the scope view, blur k^2*|1/d-1/f|*aperture). All default OFF. pka 8x: day light 0.90,
  night 21:00 light 0.51 (pupil 6.6 mm vs exit 5 mm). Aimed hold off 790/810 vs on 800/780 frames/20 s (noise).
  Validation 0. Not done: ASan run, enabling by default (user decision), 3DSS's own exit-pupil size (mod side).
  Note: GAMMA's SSS weapon DOF already blurs the scope view edges (existing, not engine).
- 2026-12-14 realistic scope (docs/prompts/realistic-scope.md): engine eye-box pass (r__scope_eyebox, compute on
  $user$viewport2) built and ran (pass ready, 0 VUID), but it never fires in GAMMA: all scopes use 3DSS (mod 410,
  1468 meshes with models\scope_reticle, 0 with the stock lense_scope), and 3DSS already does exit pupil/eye relief
  shadow, FFP/SFP, chromatism, dirt, reflections, vignette (defaults on). Shelved: docs/patches/2026-12-14-scope-eyebox-shelved.patch,
  reverted in build/mt-wt. Left engine-side: DOF in scope (user asked for no blur earlier), sensitivity/FOV. Asked the user.
- 2026-12-14 night (second session as lead; former lead out of credits, see HANDOFF.md). NOT pushed.
  * /tmp user quota 12 GB is full (7.8 GB in /tmp/claude-1000/s = former lead's scratchpad, deletion needs the user):
    the xray_vk link failed with EDQUOT and left NO binary. Build with TMPDIR=$PWD/build/tmp.
  * VRAM reserve at 1440p (wpn_val_tac_pka aimed, true PiP, 4 GB): targets outside VRAM 0 MB, textures 511 MB moved
    out instead (rule fired), hold 356 frames/20 s, GPU 84 ms. No reserve-off A/B (toggle removed). Note: 6.4 GB of
    host RAM in 2300 staging textures (loaded, never promoted while VRAM is full) - possible RAM saving, not studied.
    Game runs during a full build starve (no frames in 200 s): pause the build (kill -STOP its tree) for GPU tests.
  * 4dadfd00b logger (ASan): two threads printed the last record (front() of an empty queue, heap overflow) and
    InternalCloseLog SetEvent on the event the log thread had closed (use-after-free). Same code in CnRJay. ASan PiP and
    shadow fixture runs now rc 0 with 0 ASan errors. ASAN_OPTIONS=detect_leaks=0:protect_shadow_gap=0:alloc_dealloc_mismatch=0
    (xrCore vector<string> malloc/delete mismatch at start). UBSan left: Shader::equal null this (release code keeps the
    null checks, checked in objdump), mod effector ids outside the enum, ODE pointer math, LuaJIT, memcpy(null,0).
  * 721f26bd8 AI game-graph path search read m_start_is_accessible before setting it (UBSan bool 91 in all 7 ASan runs);
    now set true first. ASan PiP run 0 hits, release run unchanged. UBSan print_stacktrace=1 crashes inside LuaJIT JIT
    frames (rc 139, empty crash stack): use stacktraces only with build/asan-runs/ubsan.supp-style suppressions + luajit off.
    Other UBSan: skinned model NaN weights (mod data, same on Windows), luabind float->uint wrap (same on MSVC), str_trim("").
  * ASan level tour (zz_level_tour_test, seeded flag file, 4-min runs): all 33 levels loaded/unloaded, 0 ASan errors.
    Flaky, not reproduced with a log: 3 first attempts after a timeout-killed ASan instance died with a Lua fatal in
    CScriptBinderObjectWrapper::net_Destroy. Cause (engine log inside crash_*.log): mod more_dangerous_phantoms.script:17
    db.actor:position() with db.actor nil, a phantom destroyed during a level change (bunker -> hospital). Mod bug, the
    same fatal path as the Windows Modded Exes (lua_pcall_failed -> Debug.fatal); not an engine fix.
    Combat bench under ASan: 0 errors. f249b3f75 action condition time -1 -> u64 via s64 (UB, same value as MSVC).
    Bone visibility: Weapon::UpdateAddonsVisibility passes BI_NONE (model without the silencer bone) to
    LL_GetBoneVisible -> shift by 65535 (UB). Shifts now use bone_id & 63 = what x86 shl did (no behaviour change).
    Not touched: LL_VisibleBoneCount (1 << 64 for 64-bone models gives mask 0 on x86 and MSVC alike).
  * b107408f7 ai_obstacle::compute_matrix: alloca sized by LL_VisibleBoneCount overflowed for 65..127-bone models
    (mask wraps); now sized by bone_count, box from the points written (same result up to 63 bones). Not hit in a run.
  * 8bd699ec1 Shader::equal / dsgraph E[4]: null shader elements compared as pointers (UB gone in ASan run).
    Old NEXT item "release symbols for readable crash stacks" was already done (launcher 32c208f).
  * VRAM reserve A/B at 1440p (TEMP env toggle, removed; wpn_val_tac_pka aimed hold 20 s, 4 GB): reserve on 298/370
    frames (textures 388/352 MB outside, targets 0), off 260/370 (run 1 targets 195 MB outside, run 2 nothing outside).
    Helps when targets would spill (+15% aimed), equal otherwise. Noisy (whole-run GPU 81-95 ms).
  * Night engine commits 4dadfd00b..8bd699ec1: tools/regress.sh --no-perf REGRESS OK (l01/l05 16 views, 0 over limits).
    Perf regress RUNS=4 (ref a045c7e54 alternating): GPU 15.32 -> 15.39 ms (+0.5 %), frame -1.6 %, p99 -1.2 %: OK.
    (RUNS=2 first said FAILED +14 %: ref run 1 hit the fast GPU mode 15.4, ref run 2 18.2 - the two-speed noise.)
  * Candidate (not changed, no repro): CTexture::Load ends with bLoading=false then bLoaded=true (dx10SH_Texture.cpp:812);
    our promote pass (71b47160c, main thread) may run ProcessStaging in that window -> RMW of the same bitfield word.
    Worst case a second promotion copy; Load() self-heals bLoaded via pSurface. Swap the two stores if it ever shows.
  * Bug hunt 2026-12-14 (ASan build with today's commits, staged drop forced 65536/age 300): PiP, vidmode, vid_restart,
    combat: 0 ASan, 0 new UB. Level tour: 14 levels, then Lua fatal on entering l08_yantar: mod drx_da_main.script:2823
    (anomaly binder update, db.actor nil) - second mod fatal of this kind in tours (phantoms, bunker -> hospital).
    Fixture tools/fixtures/zz_actor_order_test.script (flag actor_order_test.txt) logs it: release tour 16 levels: actor
    always spawned before any anomaly update. ASan tour: once on l08_yantar an anomaly updated with db.actor nil (no
    actor net_spawn logged before it); a direct jump to Yantar under ASan did not repeat it. Phantom fatal is on LEAVING
    a level (after '- Disconnect', more_dangerous_phantoms.script:17 give_psy_damage). Only under ASan so far.
    OPEN QUESTION: can binders update before the actor's net_spawn after a level change in our engine (timing, MT)?
    On Windows these mods would crash every level change if so. Next: fixture hook logging the frame of actor
    net_spawn vs first anomaly update with db.actor nil. Retry run then stalled on l08u_brainlab (no level change, 20 min).
  * Scope pass sun shadows: skipping them entirely gave only ~2 % (813 -> 830 frames): left as is.
  * RAM (engine 4bce338cb, not pushed): below r__tex_staging_low_ram_mb (2048) free, idle staged texture copies are
    dropped + malloc_trim. Forced test: RSS 13.1 -> 5.9 GB, textures reload on sight (regress shots OK).
  * Lens blur (user: "убери размытые"): NOT engine. SSS weapon DOF while aiming (MCM Screen Space Shaders -> Weapon DOF,
    aim_blur_mcm 2 / aim_edgeblur_mcm 1) blurs the lens as part of the weapon, stock path too. Fixture test with both 0:
    lens sharp (build/shadow-runs/shots_wdof0). Skipping r2 DOF in the scope view changed nothing (reverted).
  * true PiP speed (engine ddc46ea0b, not pushed): GAMMA lenses sample the WHOLE scope view by mesh UV (a ~300 px
    lens shows 1080 px), so clipping the scope pass to the lens is wrong (tried: stale square in the lens). Instead the
    scope pass uses VRS 2x2 when the lens minifies >=3.4x (4x4 >=7x, hysteresis), cvar r__true_pip_vrs 1.
    wpn_val_tac_pka aimed: 612/624 -> 772/780 frames per 20 s; siber (bigger lens) stays 1x1. Validation 0, regress OK.
    Ideas left for the scope pass: shadow cascades per view (scope renders its own), lower render scale (big change).
  * Vulkan validation (user asked "check for a wrong picture", option 3): XR_VK_VALIDATION=1 +
    VK_KHRONOS_VALIDATION_VALIDATE_SYNC=1 (env name confirmed: it reported a hazard). Core: 0 messages (PiP aimed).
    Sync: 1 hazard (double clear of the null MSAA texture) fixed in bea9f378e; then PiP, vidmode, combat, shadow: 0.
    GPU-assisted (VK_KHRONOS_VALIDATION_GPUAV_ENABLE=1, active: layer forced shaderInt64): PiP aimed 0 errors.
    tools/shadow_run.sh: OUT is made absolute (a relative OUT lost the log and the user.ltx restore after cd).
  * PUSHED 2026-12-14: engine 8bd699ec1, root c844b47. WAITING FOR THE USER: lamp-blink save, which scope the wheel zoom is
    for (zoom-wheel diff in Weapon/Actor still uncommitted), deleting /tmp/claude-1000/s (7.8 GB, /tmp quota).
  * NEXT PLAN 2 (2026-12-14 morning): ASan runs of zz_vidmode_test, zz_vidrestart_test, zz_rain_test, zz_torch_test,
    zz_ui_stale_test, zz_stale_object_test; triage; then the items that need the user (lamp save, zoom-wheel scope, push).
    DONE: all six 0 ASan errors (vidmode 6 resizes, vid_restart 6 rounds, torch 6 presses, ui_stale 30 pages, stale_object
    3500 calls on destroyed objects, rain 3 places). Null-reference UB (object() of a destroyed object, &*E[i]) is covered
    by -fno-delete-null-pointer-checks (CMakeLists.txt:68): do not chase those UBSan lines.
    Also 0 ASan errors: shoot (161 taps), slot, patrol_point PASS, add_call (10200 actions), bus_readback (lag 2).
    UBSan suppressions never match here: matching symbolizes the PC and llvm-symbolizer is not installed (no system
    packages); filter the logs with grep instead. R4 NaN->int = skinned model NaN weights (mod data).
  * TSan build build/tsan-mt (configure: pass the build/deps *_DIR paths from build/asan-mt/CMakeCache.txt): the game dies
    in vkCreateDevice (TSan CHECK "thr->slot != 0" inside the NVIDIA driver, also with ignore_noninstrumented_modules).
    Startup reports only: xrMemory stat_calls++ (stats, benign); str_container refcount (NonAtomic) races between main and
    the stat_memory_async thread (a GAMMA script runs it at start; the container is global, never freed). For the user:
    str_value/str_container refcounts are NonAtomic in Modded Exes and CnRJay too - safe only while one thread at a time
    copies shared_str; making them Atomic costs every shared_str copy.
    TSan WORKS on the AMD iGPU: VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.x86_64.json (got past device creation,
    killed at ~240 s while loading, rc 137). Reports: str_value refcount races (TBB texture tasks vs main) are benign:
    str_value deletion is a no-op (on_deferred_release empty, strings live until str_container::clean at exit);
    str_container (Immediate delete) count drift could only matter at exit. CTexture flags bitfield (bLoaded/bLoading,
    dx10SH_Texture.cpp:572-576) written by the TBB Load task while main reads/writes other flag bits: real race, upstream
    MT design? Checked one: main-thread CTexture() constructor vs the task's read = TBB hand-off, which TSan cannot see
    (system libtbb is not instrumented) -> FALSE POSITIVE; TBB-task reports need an instrumented TBB before acting.
    Logs build/tsan-runs/.
  * NEXT PLAN (written 2026-12-14 night): 1) ASan build build/asan-mt (running) -> PiP + shadow fixture runs with
    ASAN_OPTIONS=detect_leaks=0:protect_shadow_gap=0, logs to build/, triage non-LuaJIT hits; 2) lamp blink: needs tester
    save; 3) zoom wheel: needs the user's scope name; 4) 1440p VRAM reserve A/B; 5) push after the user's "так".
  * ssfx_volumetric z<1/24 (0 allowed by console): 0 slices -> DrawIndexed(0) is valid in Vulkan, inf L_clr unused: no fix.
  * acd0992fd water SSR viewport + ssfx_water constant clamped to res >= 1 (56f2a49f5 allowed <1; 0 = infinite viewport).
    Validation run with x 0.5: 0 VUID (Bar, no water in view: the water image itself is unchecked).
  * 735aa2c4b REVERTS 267f7f61d (stencil off in light queries). Its counters were taken on the load screen: fixture user.ltx
    has keypress_on_start on, the game waited for a key, game time stood still. With the fixture really running: stencil
    works (EQUAL0 = 0 fragments, NOTEQUAL0 and stock LESSEQUAL1 pass), hidden 1617/1653 vs 1615/1652, 16 still frames show
    no blink either way (tools/flicker.py). The user's lamp-blink report is NOT reproduced: need a tester save/location.
  * tools/shadow_run.sh fixed (save load args, keypress off, waits for the previous instance), tools/flicker.py added.
  * Zoom wheel (Weapon/Actor) still uncommitted: it acts only on a lens scope (scope_lense_fov) with scope_dynamic_zoom.
    wpn_val_pso1m21 (PIP_TEST_WPN in zz_pip_test aim mode): dyn 0, lens 0 with the scope on -> never active. Need the
    weapon the user zooms (3DSS scopes have no lens: maybe the wish is about 3DSS). TEMP diagnostics removed.
    awk over all GAMMA mods configs: NO section sets both scope_lense_fov>0 and scope_dynamic_zoom on -> the change is inert
    in GAMMA as written; ask the user which scope they wheel-zoom.
  * VRAM reserve 712093a67, critic's A/B (env toggle, removed): Bar hip, 1080p, 4 GB, 2 runs each: reserve on GPU 40.34/40.33 ms,
    off 41.80/40.55; VRAM 2770/3607 MB, 0 MB outside VRAM either way, the rule never fired. 1440p/4K not measured.
  * Atmos (dlo): fixture-sss24rel user.ltx without the renderer line, current binary: loads, fixture done, 0 shader errors.
- 2026-12-13 LAMP SHADOWS BLINK (user, Bar by the barman): Vulkan light occlusion queries with stencil on passed 0
  fragments always -> every light/omni part "hidden" a frame -> blink. Engine 267f7f61d: on USE_VK the query runs without
  stencil (depth only). Root cause of the stencil failure in vk is NOT found (targets bound right, EQUAL0/NOTEQUAL0 both 0)
  - open item. GPU by the barman 42.4 -> 44.1 ms. 56f2a49f5: ssfx_water/ssfx_volumetric ranges accept SSS24 release values
  (were "Invalid syntax", settings never applied). Fixture tools/fixtures/zz_shadow_flicker_test.script (barman mode,
  demo camera). NOT pushed. Zoom-wheel change still uncommitted/unverified.
- 2026-12-13 VRAM SPILL (user: aimed VSS lags, "после смены разрешения невероятно лагает"): on 4 GB cards render targets made
  after the textures (PiP twins +296 MB, resize) landed in sysmem -> 5 fps. Engine 28fd97aa0 log line "vk memory outside VRAM";
  712093a67 textures go to sysmem once VRAM can't hold targets x2 + 128 MB. fixture-sss24rel (release SSS24 from ~/Завантажене),
  lens wpn_val_tac_pka 20 s hold 1080p: targets outside 42 MB (3/4 reserve) -> 0, 636/624 frames. 1440p run gave no vk stats
  line (14 fps aimed, unverified spill). NOT pushed. No old-binary A/B in the same test (baseline = user's session log).
  UNCOMMITTED: zoom wheel under true PiP zooms only the lens (Weapon.h/.cpp WheelZoomsScopeOnly/GetSecondVPFovNow, Actor.cpp);
  built, NOT verified in a run (test weapons so far had no dynamic zoom: wpn_val_tac_pka zoom 0). User asked for it.
- 2026-12-13 PiP finished (user: "дороби пип, добавь в настройках переключатель"): engine 5ecb45610 scope pass waits for
  the game thread body before ++dwFrame (aimed straddles old 56-299/300 -> 0/300, hold frames 526/508 vs 486/522 = noise);
  launcher 97d771f Settings checkbox "Scope picture in every frame (true PiP)" -> r__true_pip; 8aa124e appdata record for
  existing files (critic MAJOR). NOT pushed. Default stays 0 until testers confirm. Critic reviewing 5ecb45610.
  ASan: build/asan-mt needs ASAN_OPTIONS=detect_leaks=0:protect_shadow_gap=0 (NVIDIA vkCreateDevice fails otherwise);
  UBSan with print_stacktrace wrote 2 GB of logs in one run (filled /tmp): next time use UBSAN_OPTIONS=suppressions for luajit or log to build/. Hits so far only LuaJIT lj_gc/lj_meta null GCobj (benign macro pattern). ASan PiP run not finished.
- 2026-12-13/14 WHOLE-PROJECT AUDIT with the critic (user: "вместе с критиком поищите ошибки, баги, оптимизации; всего проекта").
  Committed, NOT pushed. Engine: 1cc16af7e, 1f54a9a72 (staging Map waits only for its own copy, DO_NOT_WAIT honoured),
  d0da129f0 (overlay detach via temp+rename), 3ed383afd (CreateFile write detaches), c4c61e77d (VMA invalidate/flush staging).
  Root: ce8e5ea keep_game_writes/overlay failures, 51641e0 modlist save refused without mods/, 5472845 saves import temp names,
  51b5feb update ec+tag check / profile move compare, 8de5b9b appdata deleted stays deleted (appdata_copied.txt),
  6f6c5d8+310c70a+9780787+6cdd659 packaging guards (engine commit, pushed, launcher clean, flatpak tmp, appimage sha).
  Fixtures/tests: zz_bus_readback_test (lag 2.9 fr), compat_createfile, compat_overlay_write, launcher_mo2/overlay cases.
  Measured no-change: path_resolve readdir 165 ms per cold start. Deferred: Sleep(int) NIT (header rebuild).
  Disk: 24 old build/flatpak.* = 5 GB left (user's call). Next: ASan build build/asan-mt -> fixture runs, triage.
- 2026-12-13 pushed engine 476ccedcd + root (gh credential helper; plain push waits on ksshaskpass). Since: engine 1cc16af7e (acquire log MINORs, verified fake 300:150), root 54aaa05 (shadow follow fixture). Next: GameThread dwFrame race before true PiP default; tester confirm floating shadow.
- Floating shadow FIXED (engine 3235f57d1 + f88712ec8, 2026-12-13): SSS24 shaders sample `s_pos_special`; the SSS24 exe makes it (disassembly: RT A16B16G16R16F, accum<-position copy before HUD, ssfx_special_pos pass after MSAA edges, bound in ssfx_ao/sss/sss_ext). We did not -> stale slot -> camera-attached dark area. Now same as the SSS24 exe; other declaring passes get $null (+Msg). Verified repro gone (fixture-summer LTX=user_grass.ltx, scratchpad follow_p.txt, tag r); fixture-gamma regress OK. Not proven: visible SSS contact shadows (view drifts between shots). MSAA: pass off (gate commit after f88712ec8), verified 4x run. Critic v2: ship after MSAA gate (done). SSS effect PROVEN by temp readback (removed): pos_special 100% filled; ssfx_sss shadowed 3.8-7.6% px with SSS on, 0% off. PiP (r__true_pip 1, fixture-summer, wpn_scar_siber_m2_custom x20): lens renders, [SVP] 31 targets 4 aliases, no errors (no before/after twin-count A/B).
(2026-12-13) committed in build/mt-wt (not pushed):
 - ba01ec48b static sun fix: user.ltx WITHOUT a `renderer` line (fresh/deleted user.ltx, Atmos install guide) left
   r2_sun_static TRUE -> R4 static-sun mode, USE_R2_STATIC_SUN in all shaders -> "Shader compilation failed" at start
   even for plain GAMMA (repro: fixture-gamma appdata/user_norenderer.ltx, old sunstatic 1 exit x3, new sunstatic 0 level
   OK; user_r2a.ltx same before/after). Likely cause of tester dlo's Atmos combine_1.ps:178 error and possibly of some
   "no sun shadow / odd shadow" reports from fresh installs. Workaround for old builds: add `renderer renderer_r4`.
 - c89859dae true PiP: Core.dwFrame = one step per FrameMove; game/UI "every N frames" timers, motion-vector history and
   FSR FG continuity use it (scope pass made dwFrame +2/frame: HUD gate froze or doubled, zero object motion while aimed).
   In-run A/B 3 runs (scratchpad diag_lens1-3). OPEN before true PiP becomes default (critic): RenderScopePass ++dwFrame
   while GameThread runs in parallel (device.cpp:556, EngineThreading.cpp:166) -> once-per-frame guards in game code may
   see two numbers in one frame; measure with a temp Msg or give render caches their own id. Note Level_network.cpp:55
   steps dwFrame without Core.dwFrame (no effect found).
 - Critic loop (user decision 2026-12-13): second session = critic (~/.claude-second/critic-prompt.md); I post
   HYPOTHESIS/PLAN/RESULT in build/mailbox/to_second.md, it answers in to_main.md. Remote Control on in its terminal.
 - true PiP with upscaler WORKS (FSR3 + FSR FG, fixture-gamma-up user_pip_fg.ltx, MSAA off): dlss::Begin/EndSecondView
   (scope pass: no jitter/history; its post chain's EndScene ends only the scope scene, main scene state restored),
   deferred effect lists cleared after the scope pass, ++dwFrame moved AFTER the scope pass (scope N, main N+1 as stock;
   before, main reused scope-view per-frame caches -> yellow-green glow at the left edge, also without upscaler),
   FrameGeneration BeginSimulation: no scope-frame skip when singleFrame. Verified: main view every frame, lens = stock,
   left-edge colour = stock; one window during the hold 49.3 vs 48.0 fps (no speedup claimed). regress.sh OK (2nd perf run; 1st GPU +4.7 % was noise). Committed 4de888cc0 cfc64030a 95ce84a22, not pushed.
 - ALife crash (tester bazzite, SIGSEGV CPatrolPoint::level_vertex_id under CSE_ALifeOnlineOfflineGroup::update):
   alife_smart_terrain_task.cpp falls back to the path's first point + "! [ALife] smart terrain task" log.
   Reproduced with tools/fixtures/zz_patrol_point_test.script (flag patrol_point_test.txt): v0.2.4 build crashes, new PASS.
 - gamedata/scripts/imgui_lua_debug.script: LuaDebug menu hidden without lua_debug 1 (F11 -> Start was a fatal).
 Second Claude session: account 936, CLAUDE_CONFIG_DIR=~/.claude-second, Konsole window, scratch worktree build/mt-wt2; mailbox build/mailbox (ListAgents does not see it).
 Floating shadow (2026-12-13 later): ALL earlier repro runs below (and 16:10 grass on/off) used fixture-summer
   user_shots.ltx with `r2_sun off` = NO dynamic sun -> their "not reproduced / no change" results are VOID (critic).
   Now user_grass.ltx (r2_sun on, grass shadows on, density 1, sun quality high). First sunlit run (scratchpad follow_h,
   follow_i): sharp sun shadows present; camera-attachment not tested yet. Next: sanity r2_sun off vs on at the spot, then
   walk + in-place toggles (grass, actor, cascade cache, ssfx_grass_shadows.x 1/2). r2_sun_details has no reader (no-op).
 Floating shadow, open meadow (user: "find an open place, sunny"): esc_smart_terrain_4_11 at -24, w_clear1, 08:00: near ground dark in all 8 yaws, lit at 12:00; near cascade 5/20/40 m no change. Walk north 12x2 m toward the lit band: band comes closer and passes under the camera (near-ground brightness 32 -> 57) = world-fixed long morning tree shadows, NOT camera-attached. Still not reproduced.
 Floating shadow repro attempt 2026-12-13 (fixture-summer, esc_smart_terrain_5_4, 08:00, scratchpad follow.sh + follow_a..d): walking east (toward the low sun) a dark band stays ahead of the weapon in all 12 walk shots, but it is tree-trunk shadows parallel to the walk; in-place toggles at one spot: r__actor_shadow, hud_weapon, ssfx_sss, r__enable_grass_shadow change nothing; near cascade 5 m changed it once (view had moved), not on rerun. Camera-attached area NOT reproduced. Need tester save + user.ltx.
 Floating shadow (2026-12-13, user: "решай"): checked sun far-cascade cache (xform restored with the map: world-consistent), depth clip/clamp mapping (DepthClipEnable always TRUE), actor/legs shadow gating (all behind r__actor_shadow). No cause found; no repro (fixture-summer Cordon 08/12/16 earlier). Proton reference (build/proton-ref/run_ref.sh) unreliable: runs 4-7 never finished. Next: tester bisect in place (r4_sun_cascade_cache 0, r4_sun_parallel_cull 0, r__vrs 0, r_upscaler off, ssfx_grass_shadows, ssfx_sss) + his save at the spot.
 Tester (Atmos): cfg_load is case-insensitive for files present at start (fixture zz_cfg_load_test: appdata/Cfg_Case_Test.ltx loaded as cfg_case_test, PASS on current build). The launcher copies Atmos_*.ltx into game/appdata; deleting ALL appdata .ltx removes them too (until the next overlay rebuild). user.ltx is rewritten on exit, as on Windows. No engine bug; told tester to delete only user.ltx. Floating shadow, tester: sun shadows only, r__actor_shadow 0 does not remove it, absent in Garbage on a new game (location or weather?).
 Tester dgarcia (v0.2.4, RTX 4070S, DLSS FG): after pause every vkAcquireNextImageKHR = VK_NOT_READY, picture frozen. Engine now recreates the swapchain on it; simulated (XR_VK_TEST_ACQUIRE_NOT_READY=900): 1 failure, presents resume. Real NVIDIA case not reproduced (no RTX 40).
 Tester crash_1797144204 (v0.2.4): Lua fatal ui_inventory Cond_Childs `ci` nil on right-click (quick_use_prio + anti_closing hooks) = mod script bug, not engine; no action.
 2026-12-14 re-check: GAMMA + Atmospherics 290 shaders on fixture-gamma (run_level, current engine): loads, no shader
   error (line 178 = USE_R2_STATIC_SUN, only with renderer r1/r2a, which this build ignores: 'Valid arguments:
   renderer_r4'). MSAA 8x + r__nightvision 1: no shader error (GPU 139 ms/frame at 8x vs 18 off). Not reproduced.
   Found on the way: exit/fatal lost the log tail (FlushLog async) -> engine b52f02c00 CloseLog (verified).
 OPEN: tester dlo: Atmospherics (mod 290, off in stock GAMMA) combine_1.ps:178 float3->float4 error in our shader
   compiler (fatal at load); check if fxc accepts it -> make our compile as lenient. Tester: Atmos cfg_load
   atmos_neutral: launcher re-copies mod appdata .ltx when missing (tools/launcher/core.cpp:937) + case of
   Atmos_Neutral.ltx; fix launcher (no user.ltx restore) + case-insensitive cfg_load. GAMMA night_vision.h fails with MSAA 8x.
(2026-12-12) PLAN "true PiP" (user: "Так"): port the single-frame scope pass of TheLostInPlace/xray-monolith-pip
(remote `lostpip`, core: src/Layers/xrRenderPC_R4/svp_render.cpp renderViewports, svp_target.cpp, r4_rendertarget.cpp
CRenderTarget(name,w,h)+SetActive). Ours now = stock SVP: every 2nd frame (frameDelay 2) a hidden full frame from the
scope camera -> rtSVP. Steps (engine only, GAMMA lens shaders keep sampling rtSVP):
 A CRenderTarget(name,w,h): screen-size RTs get "$<name>" copies; SetActive swaps stock-named CTextures with
   CTexture::surface_swap (no per-frame view creation); main path byte-identical when name==nullptr. Regress.
 B CRender: keep main graph, 2nd gbuffer from scope camera into TargetSVP, shared shadow maps (dual accumulate hook
   in sun/lights), SVP combine -> rtSVP; IsSVPFrame false + Present every frame when r__true_pip 1 (cvar, default 0 first).
 C grass instance spans once per frame for both passes; D prewarm TargetSVP at load; E svp frustum cull of statics.
 Verify: zz_pip_test (appdata/pip_test.txt) lens frames + scoped fps 2 runs before/after. Credit TheLostInPlace (m22).
 PROGRESS (engine uncommitted in build/mt-wt, built OK), tests in Bar (zz_pip_test, forced wpn_ak74_n_pka, lens fov 15;
   scratchpad pip.sh = shot_tour-like runner, appdata ltx user_shots_twin / user_shots_truepip):
   A svp_rtset (57 twins via CRT::swap_storage + 4 surface_set aliases swapped with partner textures) VERIFIED:
     r__svp_twin_test 1 frames = stock (hip and aimed shots match; other rows differ only by stock's hidden SVP frame).
   OOM cause found and fixed: alias scan called surface_peek() on every texture -> loaded all streamed textures (+8 GB
     shmem, kernel OOM killed the game, the earlier "system low on memory" kills). Scan now only "$user$*" textures.
     Note: stock GAMMA run itself = 13.6 GB RSS, GPU 3.7/4 GB on this laptop; twins at full size +0.4 GB.
   B0 r__true_pip 1 WORKS: lens shows the magnified view every frame (no hidden frame in screenshots), no crash.
     Cost = same as stock (both views full size): GPU 68.8 ms per shown frame vs stock 30.7 ms x2 frames.
     Dark lens FIXED: the scope pass skips AO/IL/SSR/water/blur/bloom/SSS (!IsSVPFrame) but the combine samples their
     buffers; unwritten twins read black. Those targets are now shared (stock reads the main view's result too).
     Strongest loaded lens (zz_pip_test mode "lenses": 13 lenses): wpn_scar_siber_m2_custom fov 4.7. Turned shot: lens
     brightness = stock. GPU 66.1 ms per shown frame vs stock 29.5 ms x2; RSS 14.1 GB. Stock screenshots on that run
     caught its hidden full-screen scope frames twice (the flicker true PiP removes).
   NEXT B1: scope at reduced scale (r__svp_scale, lens is a small disc), shared shadow maps / kept graph; then regress
     r__true_pip 0 (tools/regress.sh) before committing the engine.
(2026-12-12 ~04:30) user plan items 3-7 ("Делай"):
 3 DONE launcher 32c208f: crash report symbolized from the package's .symtab (local fns, return addr-1), demangled,
   stack + log tail kept; buttons Copy for Discord (<2000 chars, home as ~), Copy report, Open logs. test launcher_crash.
 4 DONE engine 24270ffb0: all stalker torso/legs/in-place/fx lookups bounds-checked with fallbacks, logged (16x);
   regress: no fallback message on l01/l05. Fallback path itself not exercised (no model lacking sets at hand).
 5 DONE no change: game inhibits idle (HasInhibit true while running).
 6 RF digits DONE (910e2f2c9). Lamp box (Dark Valley guide room): zz_npc_shots running (1100 s timeout; first run
   timed out after 2 shots: level change is slow). v0.2.4 PUBLISHED 2026-12-12 (8 assets; engine 24270ffb0, pushed; root pushed): NPC animation fallbacks, RF digits,
   launcher crash reports. Package smoke: Chansen's save 240 s no crash. AUR not pushed, Discord not announced.
   Chansen crash (v0.2.3, unknown_object_animation+0x48b = the shared MotionID load of an out-of-range torso pick):
   his save (build/fixture-0951/appdata/savedgames/chansen.*) on fixture-0951, 300 s: v0.2.3 no crash this time
   (out-of-range read is not always a fault); new build logs 16x "visual [actors\stalker_bandit\
   stalker_bandit_coated_novice_7] has no torso motion 1 of set 9, using another" = 24270ffb0 catches it, no crash.
   Floating shadow (2026-12-12, fixture-summer SSS24+Atmos 8.2, 08:00 clear,
   zz_shadow_follow walk/heading/shot modes): on open meadow no dark area around the actor (walk 0..33 m along the
   view, also at 12:00 and 16:00); dark ground only under tree canopies, unchanged by r__actor_shadow, r4_sun_cascade_cache/parallel_cull,
   ssfx_sss, ssfx_ao/il, r2_ssao, hud_weapon, ssfx_shadow_cascades 8/20/40, tsm/focus, sun quality, grass shadows.
   16:00 open hill (walk 0..55 m, "fwd 40" A/B): near ground looked darker in walk shots, but alternating
   hud_weapon 1/0 x2 at one spot: ground left of weapon 60.4/61.0/60.3/60.6 (same); sss/ao/il/cascades/cache no
   camera-attached change. Not reproduced -> needs tester's user.ltx + spot (or user's screenshot).
 6 Lamp box: reproduced in the guide room (volumetric on: a slab with straight edges over the desk). Not a port bug:
   XR_DIAG_VOLCLIP test showed the FrustumClipPlane/SV_ClipDistance clipping works; the shape is the spot light's
   clipped frustum (classic r2 volumetric, same code as Windows). Fixture zz_npc_shots now joins the NPC faction.
 7 DONE: regress fixture-gamma OK; fixture-0951 and fixture-summer: references made with the v0.2.3 package
   (build/regress_0951, build/regress_summer), new build OK (one Bar view differs: random PDA message / TV).
 Nothing pushed since v0.2.3 (engine 910e2f2c9, 24270ffb0; root 32c208f + STATUS).
(2026-12-12 ~03:30) RF receiver flicker FIXED (engine, see log "UI: strict weak ordering"): CUITextureMaster sh_pair
operator< was not a strict weak ordering (upstream bug, shared_str compares by address) -> m_shaders lost keys in some
sessions, digits drew with an empty shader; cleared every 200 frames -> flicker. zz_rf_test: before 2/3 sessions without
digits; after 5/5 sessions with digits, 60+12 consecutive frames all with digits. regress OK. Not pushed / not released.
(2026-12-12 01:40) v0.2.3 PUBLISHED (engine 08ae3167b pushed, root pushed): launcher handoff (4ab189a), kept game
writes, save delete, VK_NOT_READY skip, stalker anim guard. Packaged binary checked on fixture (delete_save_test OK, clean
quit). AUR PKGBUILD not pushed, not announced on Discord.
NEXT (user: "потом делай"): 1) release symbols for readable crash stacks (+ launcher "copy crash log");
2) audit stalker/monster animation indexing of possibly empty CAniVector sets; 3) idle/power-save inhibit while the game
runs (check SDL screensaver inhibit / org.freedesktop.PowerManagement); 4) RF receiver digits flicker (zz_rf_test).
  3) DONE, no bug: while the game runs org.freedesktop.PowerManagement HasInhibit = true (KDE, measured), false after
  quit (SDL default screensaver inhibit). Slothboi's power save is his own setting.
  2) Looked: ~58 constant-index CAniVector reads in stalker_animation_*.cpp. No blanket guard without a repro (an
  invalid MotionID may fail later instead); fix per crash, as 08ae3167b.
(2026-12-12) Slothboi: Laser Settings (465) menu values lost after GAMMA 0.9.5.1. Engine OK (fixture zz_laser_cfg_test:
the mod writes/reads gamedata\configs\laser_settings_user.ltx). Cause = launcher: build_overlay deleted game/gamedata, kept
only axr_options.ltx. Fixed (root commit, keep_game_writes; test launcher_overlay passes). Note: the mod writes the file
only on game save (save_state -> flush_user_cfg). Needs a launcher release to reach testers.
(2026-12-12) dgarcia crash #2 (v0.2.2): SIGSEGV 0x4 in CStalkerAnimationManager::unknown_object_animation:
free mental state + non-stand body state -> animation[7+movement_type].A empty, A[1] read. Same code upstream (Windows
would crash the same). Guard + fallback (stand set, then aim motions) in unknown_object_animation and
no_object_animation: engine commit (see log). Not reproduced (needs a crouched free NPC holding a non-weapon item);
regress --no-perf OK (also covers 591ea58c5). Unpushed engine: c0c1c1797, 591ea58c5, this one.
21:30 (2026-12-11) tester bugs: (2) save delete from the menu did nothing on disk: FIXED engine 591ea58c5
(LocatorAPI unlink/rename with backslash names; fixture zz_delete_save_test: v0.2.2 3 files left, now 0).
(1) RF receiver digits flicker: fixture zz_rf_test (gives detector_radio, shows it). Digits = item_radio.script
UI3D_RF (CUIScriptWnd drawn by CHudItem::render_item_3d_ui, textures green_N, shader hud\p3d). Temp counter:
render_item_3d_ui runs every frame with script_ui. Yet XR_VK_SCREENSHOT series (FROM=640, 20 consecutive frames,
fixture-gamma, r_upscaler dlss on a GTX = no upscaler) shows NO digits, while the game's own "screenshot 1" shots
show "697". Next: find where the 3D UI draw is lost (depth vs the LCD surface / rmNear viewport / which target
the screenshot command reads vs what is presented).
20:30 (2026-12-11): dgarcia crash on v0.2.2 (RTX 4070 SUPER, driver 620.85, DLSS FG, ~240 fps):
"vkAcquireNextImageKHR: VK_NOT_READY" with UINT64_MAX timeout -> fail(). Engine (not pushed) skips the present on
VK_NOT_READY/VK_TIMEOUT now; regress OK; cannot reproduce (no RTX 40). His power-saving fps drops: the engine
already inhibits the screensaver (SDL default); CPU governor is the OS (suggest gamemoderun / performance profile).
Guide-room volumetric light (Dark Valley, guid_dv_mal_mlr at 20.3 0.43 -14.7, val_smart_terrain_7_4): fixture
tools/fixtures/zz_npc_shots.script (AI-grid snap added, not run yet after the fix; user stopped the run).
17:00 (2026-12-11) GAMMA 0.9.5.1 check (user asked): needs Modded Exes MT-TEST 2026.11.27, our engine has upstream to
2026-12-03 (no upstream commits since). build/gamma-0951 = Stalker_GAMMA repo clone; root/ = fake MO2 tree: installed
mods + repo addons laid ON TOP (both numbered and GAMMA's own: large files live in the installed copy), repo modlist,
4 GitHub-hosted new mods in dl/; ModDB-only new mods missing (494 Pathfinder, 496 UI Fixes, 498 Smart Melee,
499 Drop Disassemble, 501 Zone Recycle Bin: ModDB 403). Fixture build/fixture-0951: autotest save, l05_bar +
l01_escape 4 spots each: 0 FATAL, 0 script errors (only MCM "bad path" from the old save), shots render fine.
mod_audit --api: nothing new (burer_get_force_anti_aim is vanilla, get_hud_motion_time guarded).
16:30 (2026-12-11, user awake): engine (not pushed) 9fbd99cd0 FG pacing with vsync (repro'd on 144 Hz without
mangohud: p10 0.04 ms), f76fc9879 bindable drag_body/stack_move. Root: d494458 launcher DLSS upscaling choice,
43ab4c6 zz_level_shots "hour H". Floating shadow (user circled a wide dark area around the player on the tester
video, 08:27 low sun): summer fixture (build/fixture-summer, SSS24+Atmos 8.2) hour 8 shows the actor shadow plus a
wide soft dark area; A/B by settings (user_v_noactor/nosss/noao.ltx in fixture-summer/appdata) inconclusive: the
spots differ between runs. User's verdict: grass/tree shadows at low sun (ssfx_grass_shadows) = NOT a bug.
The tester's "floating rectangle" = the big open box floating next to the companion: asked Discord whose video /
which mod / Windows; wait for the answer.
User then: "the shadow walks with the character". Tester video mean over 19 s (4 fps): a wide dark area stays
fixed on screen around/right of the weapon while the heading changes (compass) -> camera-attached, not the
actor's sun shadow. NOT reproduced on fixture-summer (same mods, 08:00): tools/fixtures/zz_shadow_follow.script
holds the actor in place, 4 headings x HUD weapon on/off: ground brightness beside the weapon differs <=10 %
(grass sway), no dark area. Earlier runs: r__actor_shadow / ssfx_sss / ssfx_grass_shadows / ssfx_ao off change
nothing like it. Need from the tester: their user.ltx (or r2_ssao*, ssfx_* lines) and two screenshots of the
spot with "hud_weapon 0" and "r__actor_shadow 0".
14:30 (2026-12-11): FIXED engine ff8fa210f (not pushed): fps loss after changing an upscaler setting (Slothboi +
user): vid_restart allocated new render targets before the deferred release of the old ones -> VRAM full ->
targets in system memory. ResizeBuffers now runs finished releases (collect_completed(true)). Balanced GPU ms
10.5..26.1 -> 8.7..9.3, sys heap flat. Launcher 6e39528 (release check ignores curl stderr) not pushed either.
Both for v0.2.2. Fixture ltx: build/fixture-gamma-up/appdata/user_up_fsr.ltx (FSR3, no FG).
v0.2.1 PUBLISHED 2026-12-11 (user: "Делай 2.1"): engine b31b30ce8 (monolith/ detached there), pushed
kolimbea stage-4-upscale + origin main; packaged NGX libs byte-identical to NVIDIA's; packaged binary passed
6 x vid_restart. Announced on Discord. AUR PKGBUILD (build/dist/aur) not pushed.
v0.2.2 PUBLISHED 2026-12-11 (user "Релиз"): engine f76fc9879, https://github.com/kolimbea/xray-linux-port/releases/tag/v0.2.2; packaged tar.gz binary loads autotest + quits clean. Not announced on Discord yet (Firefox closed).
PUSHED 2026-12-11 17:20 (user "Пуш"): engine f76fc9879, root 2169291. v0.2.2 not released yet.
NEXT: Slothboi upscaler-setting fps loss; Pro_Triforcer FG pacing answer; DLSS confirmation from an RTX tester.
13:30 (2026-12-11): DLSS IS BROKEN IN v0.2 PACKAGES: make_packages.sh patchelf'd the NGX snippets -> NGX "Signature
does not match" (Slothboi RTX 3070 log). Fixed root 1458315 (skip + cmp check, verified in the build container).
Needs a v0.2.1 release to reach testers. Slothboi also: changing any upscaler setting loses 10-20 fps until a
restart (open, try to reproduce with FSR on the fixture via vid_restart / r_upscaler toggles and vk stats).
11:00 (2026-12-11): Pro_Triforcer (RX 580, Xorg) mangohud with FSR FG: frametimes alternate 0.2 / 27 ms
(generated + real frame back to back), present mode MAILBOX. Local FSR FG (fixture-gamma-up, IMMEDIATE, vsync
off): even, vk pacing p10 5.7 / p50 8.8 / p90 10 ms. Hypothesis: game vsync on (interval 1 -> no hold, relies on
FIFO blocking) while mangohud vsync= forces MAILBOX. FIFO can't be tested headless (screens off: Xwayland barely
presents). Asked him (vsync setting, mangohud config, log). Possible fix: hold also with vsync when presents
don't block (time the present). Slothboi: water glitch gone, >=90 fps on GAMMA 0.9.5.1. Lu: FSR FG feels laggy
(expected: FG latency).
06:40 (2026-12-11, user awake, "продолжай"): DIGI answered (GAMMA 0.9.5.1 + extra mods: Dynamic Reloads,
Reload Timing Fix, Scripted Magazines, Immersive ammo check...): our lower_weapon_sprint.script has no '|', so one
of his mods overrides it -> asked him for the file. lastchansen asked whether the 12-08 crash / odd menu items
still happen on v0.2 (old Discord messages do not load by script scrolling). Jupiter outdoor shots (jup_sim_21,
cascade cache 4): fine, only the known POSITIONT0 input-layout line. Skipped: bindable Shift/Ctrl (feature, waits
for the user's OK), black scopes (mod content, line ~123), staging RAM (not a leak).
03:45 resume (2026-12-11): Discord: no new tester messages since 01:14. Checked:
- Summer fixture built: build/fixture-summer = make_fixture_gamma.py with the user's SSS24 RC6 + Atmospherics 8.2 +
  demonized top (~/.local/share/xray-native/mods), --drop-anomaly-gamedata, INVERNO's 3 entries --disable; autotest
  save + zz_level_shots copied. Loads fine, sunny Cordon. downshots (scratchpad downshots2.sh, FIX=...) slot 3:
  no floating rectangle. Tester video frames (08:28 low sun) show a human-shaped shadow = the actor's own shadow
  (r__actor_shadow), likely not a bug; waiting for Lu/Slothboi's r__actor_shadow 0 test.
- Low fps after load (Slothboi): on the fixture (GTX 1650 Ti) frames after game_loaded are 50 fps except one
  236 ms frame (GAMMA's luagc_cleanup collectgarbage) - not reproduced. Temp slow-frame log was reverted.
- Staging textures ~4.5 GB RAM: D3D11 lazy-upload copies of loaded-but-never-drawn textures; promotion stops when
  VRAM is at r__tex_promote_vram %. Same design as Windows D3D11 staging (system memory): not a leak, left as is.
NIGHT 2026-12-11 (user asleep; 03:45 systemd user timer resume-claude runs build/resume_claude.sh, skips if
the session transcript changed < 15 min ago). Engine commits NOT pushed: f9f851763 (menu music), d8a0989b6
(play_object crash), b31b30ce8 (program cache leak). Root: a02cf1f, aec7240, 3fb0d0e (v0.2.1 notes draft).
Discord replies posted (user's style; user shortened one himself -> keep them shorter): DIGI crash fixed,
lastchansen music fixed, Lu+Slothboi asked to test the floating shadow with r__actor_shadow 0 / SSS contact
shadows off / without a weapon, Lu told about Settings > Folders > Mods folder (exists since 1107d56, v0.1.9).
NEXT: read Discord answers (shadow test), then act; DIGI's log: 1012x "lower_weapon_sprint.script:184: '='
expected near '|'" (his 3DSS version uses '|', our LuaJIT has no such operator; Windows exes probably neither,
not verified) - ask him whether it happens on Windows; fixtures are all INVERNO winter, so shadow/water bugs
need a summer setup. Push commands for the user: git -C build/mt-wt push kolimbea stage-4-upscale; git push origin main.
DONE 2026-12-11 (engine, not pushed): f9f851763 menu theme stopped when a save loads from the start menu (repro
  tools/fixtures/console_type.py: 14 -> 0 theme samples in game; theme back after Quit to menu);
  d8a0989b6 crash SIGSEGV play_object after a headshot (DIGI, v0.2): owner checked in the live registry. Not reproduced.
LEAK on settings change FOUND 2026-12-11: every vid_restart +60-70 MB RSS (fixture zz_vidrestart_test, scratchpad
  vr.sh samples /proc RSS; vk-tracked memory flat). Cause: xrRenderVK ProgramCache never drops programs; the engine
  recreates all shaders on a reset -> new module ids -> new programs (171 -> 260 -> 352 -> 393), each keeping its
  SPIR-V modules + VkShaderEXT. FIXED engine b31b30ce8: ~Shader -> forget_shader_module() erases its programs,
  Vulkan destruction deferred (Core::defer), contexts clear program_cache on a new command buffer (first try
  without that crashed: a context kept the old module bound). RSS over 6 restarts +31 MB (was +360). regress OK. Also noted: ~5 GB "staging textures" in RAM (D3D11 lazy upload copies of
  textures never drawn), RSS ~13.6 GB after a load: next memory item to look at.
PLAN v0.2.1 (proposed 2026-12-11, waiting for the user's pick):
  1. Memory leak on settings change (below). 2. Big shadow following the player (tester video): summer fixture,
  weapon in hands (zz_level_shots slot 3), SSS on/off. 3. Menu music (needs user details). 4. Testers: DLSS-G on
  RTX 40/50, DLSS speed on RTX. 5. FSR FG: vsync with screens on, real frame +5 ms. 6. AUR PKGBUILD push.
  7. Perf: fewer draws (instancing of repeated meshes), measured with XR_VK_AB.
  Discord thread read 2026-12-11 (344 msgs). Open from testers: music = lastchansen v0.1.9 "after loading a save the
  menu theme is the first in-game track, sometimes 2 tracks at once"; floating shadow also Slothboi "on atmos 8.2"
  (Lu: fine for him); Slothboi 30-40 fps for the first seconds after a load; Painter of the Zone maybe broken
  (Lu: works); DIGI weird light aiming at a table, Jupiter tunnel entrance; lastchansen "menu items look odd"
  (12-08 screenshot) + first crash 12-08 (att); Gandhararara black scopes on SSS23 (12-09); Lu: mods installed by
  the launcher go to ~/.local/share (wants them in the GAMMA drive) - PROMISED "next patch" 12-09, not done;
  Crni Barun: launcher shader-cache/shadow-size options (done?); keys alt/ctrl/shift bindable; PiP scopes wish;
  Slothboi (RTX 3070) volunteers for DLSS test; Outskirts water, mutant bounce still open.
OPEN (user, paused "потом"): "memory leak again when changing settings" on v0.2 (GTX 1650 Ti, user's real game).
  Log copy: build/leak_settings_2026-12-10.log ("vk memory" lines 7631-7975: settings changes with restarts).
  VRAM sits at budget 3511/3646; staging textures ~4.9 GB system / 2200 (never shrink?), system heap 2.4 -> 2.9 GB.
  Resolution leak fix 1178ad3bc IS in v0.2. Next: reproduce with zz_vidmode_test-like fixture toggling menu
  settings (presets / r_upscaler / textures quality), compare vk memory before/after.
Other: tester video "floating rectangle shadow" = big dark shadow following the player (likely HUD weapon in SSS
  screen-space shadows); not reproduced (fixture is winter/overcast). zz_level_shots got option "slot S" (uncommitted).
User setup changed tonight: ~/.local/share/xray-native/mods.txt = INVERNO on, SSS24 block commented out (SSS 23);
  saves restored from ~/appdata-backup-2026-12-01 (cp -n). Backups in the session scratchpad.
Later the same night (user: "VRS and generation into the patch, add NVIDIA's, all in the game settings"):
- VRS and FSR FG were ALREADY in v0.1.9 (engine 81985545d.., 0d9337f33..; menu FG row e9ecb9a17). New engine
  ca04e72a7: DLSS-G on Vulkan via NGX (FrameGenerationVK.cpp DlssGenerator, shared NGX dlss::ngxvk), menu tokens
  dlss/dlss3x/dlss4x filtered by NGX probe; r_vrs menu switch. GTX 1650 Ti: probe "unavailable (arch 190 > 160)",
  FSR FG still works, menu rows checked by fixture (fixture-gamma-up zz_options_shot prints video/basic ids).
  DLSS-G UNTESTED (needs RTX 40+): ask a tester. Root: fetch_deps + package add libnvidia-ngx-dlssg.so.
- Music report ("фикс музики не сработал"): not reproduced in 3 paths (tools/fixtures/zz_menu_music_test2.script,
  XR_SND_DEBUG temp patch not committed); waiting for the user's details.
User asked for 3 big items ("3 4 5 делай"): 5 parallel shadow culling, 3 DLSS on Vulkan, 4 per-draw constants.
Engine commits NOT pushed (fadf198bd, d07be2a4a on top of caf59633d); root b033b46 + this STATUS not pushed.
- 5 DONE fadf198bd: sun cascade culling (frustum fit + sector walk + static capture) on a tbb worker started
  before the main view's culling (r4_sun_parallel_cull, default 1). In-run A/B CPU-bound 640x360 combat, 2 runs:
  median 16.54 -> 16.11, 15.37 -> 15.13 ms (mean -2.4 %); 1080p GPU-bound: no change. regress.sh: OK.
  Lamp shadows (2.9 ms in combat: capture 0.4, draw 1.75) not parallelized: static capture already cached.
- 3 DONE d07be2a4a (+ root fetch_deps/packaging): DLSS through NGX 310.4.0 for Vulkan. GTX 1650 Ti: ACTIVE
  (Quality 1067x600 -> 1600x900), picture right, 0 validation errors, but GPU 34 ms (no tensor cores). Needs
  libnvidia-ngx-dlss.so.310.4.0 beside xray_vk (package does it) and the dlss_gamma shader patch (fixture-gamma-up).
  XR_NGX_LOG=2 = verbose NGX log. Tester with RTX must confirm speed.
- 4 NO GAIN, reverted (docs/patches/vk-push-constants-try1.patch): per-draw CB writes measured: dynamic_transforms
  (224 B) VS 823/frame, $Globals 657, PS non-CB 1382, ~1660 push calls/frame. Upper bound (skip the VS
  dynamic_transforms descriptor write, wrong picture): -8..-10 %. Real version = SPIR-V rewrite Uniform->PushConstant
  + vkCmdPushConstants: first 20 % SLOWER (reading the write-combined host heap; prepare 2.7 -> 5.9 ms), with a
  cached shadow copy for Map: 16.0 vs 16.0 ms (2+2 runs) = zero. NVIDIA's push-constant cost ~= a push descriptor.
  Dynamic UBO try (earlier) also lost. Remaining idea there: fewer draws (instancing), not cheaper constants.
Next (pick): push after the user's OK; release v0.2 (renamed from v0.1.10 by the user; packages built locally, needs "публікуй"); FG menu option.

State: v0.2 PUBLISHED 2026-12-10 (engine ca04e72a7 pushed, root 1454ab0 pushed). AUR PKGBUILD not pushed.

Done 2026-12-09 (engine, committed, author kolimbea):
- d7a45d62e destroyed game objects keep section()/name()/clsid() (zz_stale_object_test 3500 calls, 0 bad)
- ab2cbbb77 script sounds stop when the Lua state closes (Return Menu Music over the game; zz_menu_music_test)
- 0cd9a869c HUD scene copy skipped when formats differ (the "DXGI 28 -> 10" warning; gone in a Bar run)
- e341313e6 OpenAL device paused in atexit: exit() on X connection loss -> alc_deinit frees HRTF while the
  mixer runs (SIGSEGV MixHrtfBlend_SSE). Repro: game on private `Xwayland :7`, kill the server
  (scratchpad xkill_repro.sh, not in tools/): 4/4 crash before, 0/2 after.
- docs/perf-audit/2026-12-09-options.ru.md: every optimization option (A..D) with gain/risk, for the user.
  Finding: FSR 3.1 temporal upscaler already runs on Vulkan (r_upscaler fsr3, 5b519f0d7); FG code exists
  only behind XR_DX12_BRIDGE; DLSS impossible on the GTX 1650 Ti (no tensor cores); FSR 4 has no Linux build.

GPU experiments (worktree build/gpu-wt, branch gpu-experiments from e341313e6, build dir build/gpu-mt):
- VRS (dc0cf74b3 + c50d59e53, cvar r__vrs mask, XR_VK_AB in-run A/B): mask 63 GPU 18.57 -> 17.50 ms (-5.8 %),
  screenshot matches; mask 192 (SSR+SSS) -1.08 ms but blocky (a composite writes the scene: exclude it like fog);
  FSR3+VRS63 GPU 14.28 -> 13.53 ms (stacks). SSR combine excluded (90d9d819d): mask 255 GPU 18.70 -> 16.43 ms
  (-12.1 %), textures sharp on the screenshot. FSR3 needs the dlss_gamma shader patch
  (fixture-gamma-up): frame 18.5 -> 15.3 ms (-17 %); plain fixture-gamma logs "[FSR3] NOT ACTIVE".
- FSR frame generation WORKS on Vulkan (r_frame_generation fsr; f76a90483, 6dbda0f75, 9a6cdbde4, 9b26b48e0):
  SDK v1.1.1 FI/OF host code ported to the vendored interface (~40 mechanical edits, sdk/FSR3/README.txt),
  shaders via Fsr3ShadersVK.cpp (tables from SPIR-V reflection, r32ui on atomic images), Dlss/FrameGenerationVK.cpp,
  a present thread (PresentPacer in vkDXGI.cpp, Core::queue_lock) shows the generated frame once drawn and the
  real one half an interval later. Bar, FSR3 Quality, 1600x900 -> 2560x1440 window, no vsync: 65 -> 95-100
  frames shown/s (real 48-50/s), present intervals p10 9.5 / p50 10.6 / p90 11.4 ms; FG GPU 2.4 ms (OF 1.35,
  FI 0.9, prepare 0.13; XR_VK_FG_TIMING). Screenshot of a generated frame clean (XR_VK_FG_GENERATED_ONLY).
  Needs FSR3 active (depth+MV). HUD-less source done (back buffer copied before the 2D HUD). Not yet: menu/launcher option,
  vsync check with screens on (DPMS off throttles FIFO to 20 Hz, so vsync runs here are invalid; no hang).
  The real frame costs ~5 ms more than the FG passes: the second present pass (FSR1 to 2560x1440) + unknown.
- tools/run_level.sh stops a hung game (HANG_S, default 150 s), commit 1a76b86.

Session 2026-12-09 evening (results):
- FSR3 works with stock SSS 23/24 shaders as long as the dlss_* files are present (SSS motion vectors already fit;
  fixture-gamma-mv). SSS 24 "12 - Upscalers" is only a menu over our FSR. Root aa45099: zz_motion_shots fixture.
- FG (gpu-experiments, local) d7f9f7b98: fg::Reset with the device (quit crash), swapchain recreation under queue_lock.
- Black scope (tester): survey of 38 scopes: only Bravo4 on AK-104 Alfa is black; mod content (BAS lens uses the
  PIP shader model_scope_lense.ps, 3DSS has no model for it). Thermals black only with a dead battery. Not engine.
- GAMMA 920 = upstream; 3DSS 5.02 / GIMP .36 (ModDB 403, newer file not checked).

Session 2026-12-09 night (user picked items 1 3 4 5 6 of the "what's left" list):
- Wayland windowed vid_mode was one change behind (engine f40a0b199): selectResolution took the window's
  client size before updateWindowProps resized it; now vid_mode. Test: nested `kwin_wayland --virtual`
  (scratch wl_vid.sh, ltx user_bench_win.ltx): 7/7 swapchains at the new size (before: each one step late).
- In-game options menu seen (fixture zz_options_shot + XR_VK_SCREENSHOT): without the launcher the Upscaling
  block was MISSING: a folder rescan dropped the engine's own files (67d941d7b keeps them). Now shows Upscaler /
  FSR quality / CAS / "Frame generation (experimental): AMD FSR 3.1 (2x)". Renderer label said "DirectX 12
  (Bridge)" on Vulkan -> c4968665f (r_upscaler_support vk=1). The console 'screenshot' with the menu open
  still saves nothing (use XR_VK_SCREENSHOT).
- VRS: was already on stage-4-upscale (81985545d..1e7a11adc). Launcher switch (root e19a055, r__vrs 255/0,
  test in launcher_upscaling). SSS shadow edges with r__vrs 255 vs off (XR_VK_AB, Bar): identical by eye,
  diff A-B 0.33 vs A-A 0.23 (noise).
- Atmospherics grass MV (user said yes): variants/atmospherics_rc8.2 of deffer_grass.vs / deffer_impl_flat.ps
  (f1e4c7572), overrides.sha256 third field picks them (launcher bd3f30e, test launcher_overlay; packages copy
  variants/). Compiles with SSS 24 + Atmos RC8.2 (fixture-sss24-fsr), FSR ACTIVE; grass not seen by eye
  (save is indoors). The user's overlay is old (v0.1.3, Dec 4): their next launch rebuilds it.
- launcher_install test: crashed on a missing/non-empty scratch dir; now creates / refuses (a9362d6).
- Modifier keys item: no record of what it meant -> ask the user.
- v0.1.9 packages: built to build/dist at c4968665f, NOT published. Smoke test of the tar.gz build on
  fixture-gamma (no launcher, Xwayland): 20 engine files added from the package, FSR3 ACTIVE, menu with FG,
  label DX11, quit by itself, 0 FATAL.

Tester report 2026-12-10: launcher broken on 4K Wayland with display scaling (UI cut off, hover off). Fixed
root d2473bb (+39bf605): SDL_SetRenderScale = framebuffer scale, UI scale = display scale / pixel density, glyphs
at full density, reload on scale change. Verified in nested `kwin_wayland --virtual` + `kscreen-doctor
output.1.scale.N`: 100/150/200 % same layout, scripted hover lands on the right item. Not released yet.
Tester crash 2026-12-10 (dgarcia, v0.1.9): SIGSEGV in CPHSimpleCharacter::UpdateDynamicDamage (virtual call on a
destroyed geom owner; Windows hides it with __try). Engine a045c7e54: live-holder registry, owner checked first.
NOT reproduced (no repro found); sanity Bar run OK, 0 FATAL. Not released.
Engine plan stage 1 (2026-12-10, after "Продолжай работу"):
- tools/regress.sh + tools/imgdiff.py (root 10b7e09): speed x2 + 8 views on Bar and Cordon vs build/regress/ref
  (ref = a045c7e54). Calibrated: same build passes, sun shadows off fails 8/8 Cordon. Run before claiming any gain.
- c2149355e r_low_latency (default 1, off under FG) + "latency" in vk stats: Bar 48.6 -> 27.7 ms, frames unchanged.
- Night 2026-12-10/11 (user asleep, "продолжай работать максимально долго"):
  - Just-in-time start (mode 3: sleep gpu-cpu before the frame) tried and dropped: latency 34 vs 27 ms, GPU
    15.3 -> 18 ms (the GPU clocks down while idle). Reflex-style pacing needs the driver's boost; not now.
  - Shader warm-up: cached programs still cost 2-3 ms each, 175-314 ms total, all in the first ~10 s of a
    level; none later. Low value; not done.
  - Post-load hitches explained (docs/perf-audit/2026-12-10-load-hitches.ru.md): GAMMA luagc_cleanup full GC
    (~230 ms) and GAMMA squad scripts in A-Life update_scheduled (60-150 ms every ~0.45 s, 14-25 s after
    load). luabind property get ~90 ns (Lua table 0.8 ns; zz_luabind_bench); map->hash would save ~5 % of
    Lua time: not done (risk vs gain).
  - b885ba2d1 XR_VK_VRAM_LIMIT_MB (test switch). Small-card runs: no failures (VMA spills to RAM), standing
    +2.5 %, turning +12 % at 2000 MB. Residency worth it for 2-3 GB cards; needs swap-based design (1-2 weeks).
  - Lamp shadow cache from Next Gen needs their per-light parallel cull (GMLight): too big to port blind.
  - Residency try 1 (drop 2 top mips of textures unseen 10 s when VRAM > 92 %): A/B at 2000 MB, no gain
    (18.1/18.4 vs 20.3/18.1 ms); freed VRAM is refilled by new uploads, hot textures stay in RAM. Reverted,
    patch docs/patches/tex-residency-mipdrop-try1.patch. A working version must move hot allocations
    RAM->VRAM inside the Vulkan backend (VMA knows the memory type of each image): 1-2 weeks.
  - Morning 2026-12-10: zz_combat_bench (6 squads fight around the actor; CPU-bound: frame ~21 ms, GPU 15).
    perf (host binary from the xray-perf image overlay, cycles:u without call graphs works; -g fails):
    render thread ~36 % shadows (sun cascades + lamps), ~17 % GAMMA actor_on_update Lua.
    e778b7272 lighter context lock: CPU-bound Bar 640x360 window ABAB 18.64/18.46 -> 18.14/18.12 ms.
    82848bf9b display modes smallest first (unknown vid_mode in full screen gave 5120x2880, 4 fps).
    Regress perf after these: bimodal GPU on this laptop today (15.5 or 17.7 ms, both binaries, ABAB
    base 16.8/18.2 vs new 18.2/16.6): not a regression; regress.sh needs more runs to be trusted.
    Pictures: 0 views over on Bar and Cordon.
  Next (user to pick): VK-side residency (move hot images to VRAM), luabind lookup speedup, Lua FFI fast paths.
  Release notes draft: docs/release-notes/v0.1.10.md.
PLAN 2026-12-10 day (user at work, "8 hours without a break"): CPU-bound combat scene, ABAB for every claim.
  1 shadow CPU profile (render thread 36 %) -> 2 fix + ABAB -> 3 luabind property lookup (compat checked)
  -> 4 engine calls behind GAMMA actor_on_update -> 5 combined ABAB + regress.sh with shots -> 6 30-40 min
  combat soak (crashes, memory) -> 7 release notes v0.1.10, STATUS. No push without "так".
  Day 2026-12-10 results:
  - Main-thread flat profile in combat (perf, 30 s): flat, nothing above 3 %; 15 % of the thread's user time is in
    the NVIDIA driver (command recording, push descriptors per draw: already deduplicated; descriptor buffers would
    be the next step, big). Lua+luabind < 10 %, luabind itself < 1 %: the luabind lookup speedup is not worth it.
  - Engine fac5a8678 d8216233f f69665968 e50805e49: physics debug draw walk only with its flags, no lock in Unmap of
    a buffer, constant buffer slots swapped, GetCustomStatic docks once. Neutral: ABBAAB twice (A 17.76 / B 17.69
    ms mean of 6) and instructions per frame (A 34.4/33.0, B 33.6/34.2 M) show no difference beyond noise; kept
    as compatible removals of useless work. regress.sh: 0 views over on Bar/Cordon, no slowdown.
  - Soak (zz_combat_bench, second flag line = seconds; 35 min, 6 squads every 5 min, 119 dead): no crash, mean
    17.9 ms, p99 34, max 277 ms once; Lua heap 55-67 MB, no trend; RSS 13.80 -> 14.04 GB over 30 min
    (new objects and corpses; not a clear leak).
  - Between-run measurements cannot see changes under ~3 % on this laptop: use in-run XR_VK_AB toggles for CPU
    micro changes (scratch ab2.py gives frame medians per variant).
  - In-run A/B confirms d8216233f (no lock in Unmap of a buffer): frame median 15.67 -> 15.64, mean 15.71 -> 15.62 ms
    (-0.6 %). Queue sort by index: no difference (15.28 vs 15.25), dropped. tools/ab_frames.py added.
  Next (big, user to pick): per-draw constants as dynamic uniform buffers (docs/perf-audit/2026-12-10-draw-overhead-plan.ru.md,
    step 1: skipping offset-only CB pushes = -7.6 % (upper bound). Try 1 implemented in full (dynamic UBs in set 1,
    validation clean) and measured in-run: 0.8 % SLOWER (a bind with offsets per draw costs what the push did).
    Reverted, patch docs/patches/vk-dynamic-cb-try1.patch. Only a per-frame constant buffer indexed by a push
    constant (shader rewrite) could remove the per-draw change: big risk, not started.; VK-side texture residency; parallel shadow capture.
MAIN RULE (user): optimization and compatibility; never trade compat for speed.
  - tools/regress.sh: perf now alternates the stored reference binary (build/regress/ref/bin, kept by --update with
    its libxrCore.so) with the new one in the same session, RUNS per side (default 2). Check of e778b7272 vs
    b885ba2d1, RUNS=3: ref GPU 18.27/17.62/18.19, new 15.41/18.20/17.71 -> REGRESS OK (no slowdown; the -12 %
    is the GPU's fast state hitting one run, not a gain).
Next: full rewrite scope docs/perf-audit/2026-12-10-engine-rewrite-scope.ru.md; NEW PLAN in docs/perf-audit/2026-12-10-engine-roadmap.ru.md section 9 (stage 1: latency/Reflex, shader
warm-up; 2: texture residency; 3: lamp + sun shadow caches, GPU Hi-Z culling; 4: combat profile, NPC LOD; 5: SSFX
frame graph, XeGTAO, XeSS). Start with item 1.
1. User: FG on a real screen (pacing, ghosting, HUD); AMD tester. Outdoor grass look with FSR on SSS 24 setup.
2. FSR without SSS: camera motion vector fallback.
3. v0.1.9 publish on "публікуй" (packages ready in build/dist).
4. Tester: reply about Bravo4/AK-104 Alfa (mod side).

Done 2026-12-09 morning (engine, committed): d812cfece + f54d858aa radiation color grading was black (color map
taken before its async load; the map is a cube read as Texture2D -> now its first face, as D3D11). Test
zz_cmap_test. New fixtures: zz_level_tour_test (every level in turn, 20 s each; 15 levels clean, stops at
l08u_brainlab whose intro pauses the game), zz_level_shots "spots N pitch P". Marsh water (winter mod):
4 spots, looks normal, nothing to fix without a tester description.

Known open bugs:
- Not reproduced: Outskirts water, mutant bounce/zombie T-pose, lamp delay, npc_on_choose_weapon load crash,
  dual-monitor X11 startup freeze (need tester saves/logs). OOM on Ultra needs a log.
- Missing texture wpn\wpn_addon_scope_eotech_mark in chansen's modpack (mod side).

- Stage 0 done. Stage 1a done: `libxrCore.so` builds with clang and mounts the Anomaly archives.
  Stage 1b built. Stage 1c: everything compiles and links (`build/monolith/xray`, tag `stage1c-linked`);
  first boot reaches shader compilation (D3D11 device on dxvk is up).
  Decided 2026-11-24: go to the own renderer now (vkd3d cannot compile all shaders). Current work:
  stage 2 (ADR 0001): M1–M4 done: the main menu renders on the own Vulkan renderer (0 validation errors,
  tag stage2-m4). Next: GAMMA data fixture (MO2 overlay), then levels.
  Engine work: `monolith/` branch `stage-2-vk`.
- Current work (2026-11-27): roadmap of docs/technical-audit/ROADMAP.md — phase 1 and most of phase 2
  done (status table at its end). Next: packaging, Tracy, AMD/Intel tests, SSFX AO, full-screen
  measurements with the display on (OPEN_QUESTIONS Q18), CI activation (branch ci-workflow).
- 2026-12-07 v0.1.8 PUBLISHED as pre-release (github releases/tag/v0.1.8, 4 packages + sha256; AUR PKGBUILD not pushed; engine 369469ccc on stage-4-upscale, root main):
  SAR indoor gunshots silent (HudSound alias use-after-free: 0/120 -> 100/100 played), script one-shot sounds
  kept playing after Lua GC, wallmark/attachment UI strings copied (shared_str), Lua script stack in crash
  reports, far sun cascade cache (r4_sun_cascade_cache 4; Jupiter outdoor visual check still not done),
  launcher shadow map size + Clear shader cache.
  Open: tester's save-load crash in npc_on_choose_weapon (not reproduced, X11 +
  alt-tab x5 clean; needs a v0.1.8 crash log), sound "lag" report (only SAR finding so far), post-load
  hitches up to ~1.3 s in the first 10 s (GAMMA scripts/GC/shader compile). Next-gen ideas left: sound
  occlusion cache, Lua GC hysteresis/pause during load, parallel cull, scheduler cap.
- 2026-12-06 v0.1.6 PUBLISHED (pre-release; engine b3581d78a on stage-4-upscale, root main): rain indoors
  fixed (RenewItem's arguments relied on MSVC's evaluation order; drops under a roof near the camera ~50% ->
  ~0.6%, the rest slanted rain under eaves), workshop item_in_slot crash (slot past m_slots), OpenAL Soft
  1.19.1 shipped (ADR 0005), first-use texture uploads capped at ~3 ms per frame (precache unlimited), gamma
  pass LUT in a storage buffer (1.11 -> 0.64 ms). Packaged xray_vk passed the Bar rain test.
  Next: 1% lows (measure what long frames spend: Lua GC suspected), present pass as one graphics pass
  (~0.5 ms), OOM on Ultra needs a tester log. Pushing needs gh credentials (`gh auth setup-git` not done).
- 2026-12-06 v0.1.5 PUBLISHED (pre-release, overnight on the user's request; engine b1fa0819e on
  stage-4-upscale, root main): SSS 24 black scope lenses fixed, MCM stale-window crash fixed, faster
  startup, launcher multi-folder mod installs, rain drops no longer pass their hit point on long frames
  (overshoot up to 4.8 m measured, now 0). Packaged xray_vk passed the Bar rain test (18 shots, no crash).
  Not posted to Discord. Rain indoors NOT fixed: in the 100 Rads bar the drops stop on the collision
  plane y=0 (ground level; the hall is a basement, floor -4.8) and the visible vault is in neither the
  collision nor the rain depth map (map drawn from the only sector, also tried with cull none: no
  change). The GPU read-back approach was dropped; saved in docs/patches/2026-12-06-rain-cover-and-all-wip.patch.
- 2026-12-05 v0.1.4 packages built (build/dist, NOT published, no tag): engine 94ee55567 (window icon from
  the vector logo) with a fresh PGO profile, launcher fd082cf. make_packages.sh: an apostrophe in a comment
  of the bash -c string broke it again (b320fbb), fixed. Checks: sha256 OK; RUNPATH $ORIGIN/../lib, only
  system libs outside the package; packaged xray_vk on the GAMMA fixture (Bar, user_bench): 21.0 ms/frame
  (47.5 fps), no crash report (one long-standing "! vk: dropped a copy between incompatible formats"
  warning, also in November logs); packaged launcher with an isolated HOME and GAMMA read-only: finds
  GAMMA, lists v0.1.4, builds the overlay (61525 files, 579 layers). PUBLISHED 2026-12-05 as a pre-release
  (tag on root 3650f8f, the tested build/dist files + Flatpak built from the same tar.gz), notes posted to
  Discord #releases. Ultra (SSS 24, max grass) FHD tour: Cordon + Agroprom fine, ~8-10 fps on a 1650 Ti, OOM
  at 23.6 GB on the way to Marsh. Ground "pits" on Agroprom come from the Atmospherics terrain POM shader
  (gone with SSS 24's own shader, tessellation not involved); not compared with Windows yet.
- 2026-12-05 GPU frame breakdown (engine 8e7ee63b2: D3D11 timestamp queries on Vulkan, so `r__gpu_timeline`
  works; fixture script tools/fixtures/zz_gpu_log.script). GAMMA Bar, 1600x900, GTX 1650 Ti: GPU frame
  17.8 ms = SSS combine/post 6.9 (SSR 1.1, TAA 1.0, SSS 1.3, AO 0.8, IL 0.8), sun shadows 3.2 (3849 draws,
  CPU 5.4), G-buffer 2.35, shadowed lights 2.0, end of frame to present 1.23 (our backend: suspicious);
  render CPU 12.2 ms. Optimisation deferred to after v0.1.4 (user), in this order: present path 1.23 ms,
  sun shadow draw count, barriers between SSFX passes. The dxvk reference build (XR_BUILD_DXVK_RENDERER)
  no longer compiles (FSR3/Streamline/D3D12 bridge sources, D3D_SHADER_REQUIRES_64_UAVS): not fixed.
- 2026-12-05: the launcher works on its own copy of the MO2 instance (ADR 0004, mo2 sync_copy / own_mod /
  write root); the player's instance is only read. Tests: launcher_mo2, launcher_install, launcher_overlay,
  launcher_args pass; real GAMMA read-only: copy 2 s / 520 KB, overlay 61369 files, level loads.
- 2026-12-05 mod support, phase 2: the release ships the engine repository's gamedata (42 scripts and
  configs newer than GAMMA's loose copy in anomaly/gamedata, 23 files it lacks) as a layer right above
  Anomaly, below the mods (launcher overlay_layers, make_packages.sh, make_fixture_gamma.py --base). GAMMA
  level with it: pda_dynamic_tabs loads (4 failed scripts instead of 5, the same 4), 52 fps. Shader mods
  outside GAMMA through vk_shaders over vanilla Anomaly (14 trees incl. 6 new GitHub mods: Zone Bodycam,
  Nanosuit, Anomaly Together 2.0, DLSS/FG bodycam PIP, Beef's small changes, true PBR): no Vulkan-side
  failure; every new compile error is a missing dependency of the mod (SSS/3DSS, Enhanced Shaders, CoC's
  own common.h). Not possible: true PBR's own Windows render DLL.
- 2026-12-05 (monolith b17b20cb, branch stage-4-upscale): tessellation works (r4_enable_tessellation):
  patch constants get Vulkan locations, patch size as dynamic state, hull next stage fixed. GAMMA bench
  save renders on NVIDIA (23.7 ms/frame, same as without) and RADV with no "! vk" lines; NPCs with
  model_pn get PN-triangle smoothing. tests/vk_shaders covers the VS+HS+DS+PS program.
- 2026-12-04/05: the launcher's Mods page replaces MO2 (ADR 0003, docs/LAUNCHER.md; branch mod-manager,
  worktree build/mm-wt): list, profiles, conflicts and Data, archive installs (libarchive), FOMOD
  (pugixml), mod info, colours, overwrite, saves (with Proton import), rename a mod (every profile),
  hide/unhide files (.mohidden). 2026-12-05: launcher redesign (ui.h design system, probe.h system
  facts; pages Dashboard, Game, Mods, Updates, About; toasts; file check of the game folder).
  Real MO2 2.5.2 under Wine (2026-12-05) on a shadow copy of the instance after the launcher renamed a
  mod and hid a file: opened the instance (main window "STALKER Anomaly - Mod Organizer"), closed
  cleanly, modlist.txt left byte for byte as the launcher wrote it. Its GUI was not inspected (the
  session was locked). Merged into main 2026-12-05. Next: a release.
- 2026-12-03/04: release work moved to monolith branch `stage-4-upscale` (worktree build/mt-wt, build dir
  build/monolith-mt; `monolith/` is checked out detached at the same commit for tools/package.sh).
  Merged demonized's MT branch of 2026-11-27 (94 commits). Own JPEG/PNG/BMP decoder (D3DX-compatible,
  content-sniffed: PNG named .dds loads). Portable build bundles SDL 3.4.20.
  SSS 24 RC6 + Atmospherics RC8.2 run (fixture build/fixture-sss24, mods in build/mods-sss24; built with
  make_fixture_gamma.py --replace/--top/--drop-anomaly-gamedata per the SSS 24 GAMMA instructions, with
  demonized 2026.10.11 data on top). Fixed: getLevel() in the menu, afterupscaling(), scene_final/scene_aa
  aliases, m_SMAP_res (missing sun and orange edges). Not implemented (log "Unknown command", no crash):
  ssfx_cascades_* (declared only in CnRJay's engine too). Since monolith ddaf5b05: ssfx_flowmap_setup
  (shader constant) and the SSS 24 upscaler options mapped to r_upscaler/r_fsr3_quality/... (FSR3 with
  the "12 - Upscalers" module, fixture build/fixture-sss24-fsr: active, GPU 6.96 -> 4.97 ms at 640x480
  headless). SSS 24 settings matrix 2026-12-04: all 21 variants render; 0 crash reports after the
  surface-lost fix (b0b97e44); left: SSFX reads under MSAA (mod limitation) and the no-op 28->10 HUD
  copy (same on D3D11). The water shader is first built in the menu, where getLevel() is "" (log
  "Can't find texture 'water\_flowmap'", as in CnRJay's code).
  The SSS 24 engine source is not public (demonized has no SSS24 branch yet).
- Review of an external findings table (2026-12-04), verdicts with evidence:
  mailslot stubs: only reachable in DEBUG builds (xrEngine/mailSlot.cpp, script debugger under
  !MASTER_GOLD; xrCore.h defines MASTER_GOLD without DEBUG, DEBUG is never set) and they fail honestly
  (INVALID_HANDLE_VALUE, callers return) - left as is. SEH: every __try is preprocessed out on Linux with
  a replacement (DAZ always on, strconcat stack check, crash via xrDebug signal handlers) except
  script_storage load_buffer, which lost the "stack overflow -> heap" fallback: now checks the thread's
  remaining stack first. D3D11 interfaces: vk_pending.gen.cpp is empty (no unimplemented method);
  unsupported cases log and fail (E_INVALIDARG); typed buffer views (Buffer<T>/RWBuffer<T>) implemented
  and tested in vk_draw (dynamic buffers refused with a log). Mod shader scan (tools/mod_shader_scan.sh,
  21 shader folders / 235 files of the GAMMA mods): 4 fail on both bases, all mod data (2 empty files,
  3DSS scope_color_write.ps includes a header no mod ships and nothing uses it, an SSDO define
  missing in the cumulative pack, which is disabled). Headless runs: the gamescope watcher now ignores
  timeout's group TERM (a game ignoring TERM kept the single-instance lock and later matrix variants
  silently got no frame); settings_matrix.sh reports such a variant as SKIPPED. Resource arrays, UAV counters, tessellation
  still unsupported - no GAMMA mod shader uses the first two. Cloud "frac" = the iFloor/iCeil UB fix
  (7722cec5), not a mask: tests/compat_ifloor.cpp fails on the old code (iFloor(178.5) = 143). Fallback
  shader (stub_default) is upstream behaviour after a logged compile error; tools/mod_shader_scan.sh
  compiles every mod's shaders ahead of time. LuaJIT without ASan: LuaJIT reads strings word-wise past
  their end by design; engine-side Lua glue stays instrumented. Context lock: D3D11 immediate-context
  semantics (as DXVK), the engine has no deferred contexts; the contention is texture-load time only.
- v0.1.3 packages built (build/dist, NOT published, no tag): tar.gz, AppImage, .deb, Flatpak, checksums
  OK. Built WITHOUT PGO (build/pgo/release.profdata is only a .bak from pre-MT code). Packaged binary
  tested headless 2026-12-04 on the Bar: SSS23 fixtures 19.2 ms/frame, SSS 24 fixture 24.0 ms/frame,
  no crash. The 5 failed scripts on SSS23 fixtures come from the data (patches for mods disabled in the
  profile, a C-style comment in zzz_mspizza_godis_zoomcalc; pda_dynamic_tabs fixed by newer demonized
  data). The "vkQueuePresentKHR -1000000000" FATAL at the end of headless runs comes after run_level's
  stop (gamescope is gone first). Left: launcher install of the package, release notes, publish.
- Black frames in the screenshot tour (2026-11-27) were NOT a renderer bug: run2 had a stale view of
  the recreated back buffer (fixed, monolith "present pass drops its view"); run3 ended with the player
  dying on Zaton (m_death sound, death screen) despite g_god. tools/settings_matrix.sh runs every
  graphics option once (frame + "! vk" lines + crash reports in build/matrix/).
- Memory note: "staging textures" reach 7-13 GB of process memory with GAMMA (the engine keeps every
  loaded-but-never-drawn texture as STAGING until its first Apply, dx10SH_Texture.cpp ProcessStaging);
  same engine design as on Windows, but worth an option to drop or compress them.
- Performance pass (2026-11-27, monolith f6f80123): profiling with perf (attach from outside bwrap;
  call chains need `-e cycles:u --user-callchains`) showed the frame is main-thread bound (GPU ~11 ms of
  ~35): backend + NVIDIA driver ~19 % of the main thread, the rest engine (Lua AI ~30 %, sun cascades
  ~17 %). Host heap moved from the PCIe BAR to system memory: 28.5-32.5 -> 27.1-27.8 ms/frame (laptop
  thermals make single runs noisy: interleave A/B runs, wait for Tctl < 60 C). Incremental push
  descriptors and a per-context program cache: ~1 %. Next candidates: a command-stream worker thread
  (DXVK-style) to take the ~19 % off the main thread, PGO, MSAA+SSFX, tessellation stages.
- Input (monolith 4dba8b49): SDL text input only while imgui edits text (tester report: A/S/D do not
  move; suspected input-method capture). Not reproduced here (no IME on this machine); the tester
  confirmed the fix (2026-11-28).
- Fixed 2026-11-28 (monolith 89e81736): SIGSEGV on resolution change (tester report; also the earlier
  CUIWindow::(bool) crash from a CPHScriptCondition). Catspaw's Timed Tutorial Prompts attaches windows
  to ActorMenu.get_maingame() and keeps calling them from level.add_call timers; the HUD reload freed
  that window (use-after-free, latent on Windows). The old main HUD window is now retired, freed with
  the game UI. Reproduced with fixture zz_vidmode_test.script (active while appdata/vidmode_test.txt
  exists): crashed on the 2nd vid_mode in 3/3 runs, now 3 changes and a clean quit. Lua stack found by
  running the game under gdb and calling luaL_traceback at the fault. Loading screen: the progress bar
  only moves between load stages (8-18 s each with GAMMA), as in the original engine; left as is.
- Launcher (root 3d78469): language switch in Settings (auto/English/Russian); auto = Russian only for
  ru/uk/be/kk locales. 2026-11-28: command line for everything the window does (--gamma, --releases,
  --install [tag], --versions, --use, --overlay, --play; tester request "why isn't it just cli").
  Tested in a temporary XDG_DATA_HOME: install of three releases, overlay, --play to the main menu
  in headless gamescope.
- AMD (2026-11-28): the renderer runs on the laptop's Radeon Vega 8 (RADV, Mesa 26.2.6, XR_VK_GPU=0)
  with no "! vk" lines; frames match the GTX 1650 Ti side by side (build/shots/amd.*, nv.*). 9 fps at
  1080p high (GPU 111 ms, integrated GPU). Intel still untested.
- PGO (2026-11-28): tools/pgo.sh builds an instrumented release in the Debian container, trains it on
  the bench level (fixture script quits the game cleanly so the profile is written), merges
  build/pgo/release.profdata; tools/packaging/build_portable.sh uses it when present (not in git:
  run tools/pgo.sh before tools/package.sh). Interleaved headless runs: release with PGO 25.02 /
  25.19 / 25.27 ms vs v0.1.2 release 27.40 / 27.17 / 27.33 ms (~8 %). Training is one level (Bar);
  other levels are expected to gain less. Needed fix: CAI_Stalker::agent_manager out of line (ODR).
  tools/headless.sh = the headless gamescope wrapper for XR_BIN (no window on the desktop).
- Anomaly MT (2026-11-28, monolith branch stage-3-mt, worktree build/mt-wt, build dir build/monolith-mt):
  themrdemonized's all-in-one-vs2022-wpo-mt (b58698d0a) merged onto the port (port root grafted onto its
  upstream base 4fa167a3a with `git replace --graft`, local only). Linux fixes: xr_vector dependent names,
  noexcept xr_task_group (oneTBB ~task_group is noexcept(false)), FastDelegate '= 0', xr_string regex,
  RenderDoc hook Windows-only, port code moved to the MT xrLogger, SetPrivateData in xrRenderVK, and
  std headers before vector.h's #pragma pack(1) (libstdc++ under pack(1) broke std::function across TUs:
  double free at the first luabind registration; found with an ASan relink of the LTO objects).
  Bench level, headless, same session: MT 20.66 ms/frame vs stage-2-vk 24.62 ms (~16 %), while MT
  draws ~6800 vs ~4440 calls per frame (to check: different default distances). Frames match side by
  side (scratchpad mt_vs_st.jpg). Next: per-option tests (mt_* console vars), longer play test, exit
  path with the new logger, then CnRJay/xray-monolith-gc64 (decoupled render thread, parallel cull) on top.
- Main-thread CPU (2026-11-28, perf on the bench level; CPU profiling now via the Fedora perf binary
  from the xray-perf image run on the host, `perf record -e cycles:u -g --user-callchains` with the
  game started under it inside tools/headless.sh; build/monolith-fp = frame-pointer build for call
  stacks). The renderer backend is ~10 % of the main thread (NVIDIA driver ~6 %), so a command-stream
  worker thread would gain at most ~6-8 %: postponed. Fixed instead: CScriptStorage::object scanned
  whole Lua namespaces with lua_next+strcmp on every engine->Lua functor lookup (monolith 0ef9e56e,
  lj_tab_next 4.5 % -> 0 %; old/new lookups compared on 65536 calls, 0 mismatches), and the
  fast_dynamic_cast cache was MSVC-only (monolith c04c34f4, dynamic_cast 2.2 % -> 1.0 %). Frame-time
  A/B not done yet (laptop hot, user gaming). Left: strcmp 2.9 % (spread out), Lua GC ~3 %,
  sun cascades ~10 %, Feel::Vision ray queries ~5 %.
- Release vs dev build speed (2026-11-28): no gap. Packaged v0.1.2 binary (Debian clang 19, -O3, lld)
  29.53 / 29.86 ms, dev build (Fedora clang 22, -O2 -g) 29.68 / 27.45 ms, interleaved headless runs.
  The earlier 43.9 ms was a single hot run.
- Packaging (2026-11-27): tools/packaging/ builds in a Debian 13 container (glibc 2.41) and makes
  tar.gz, AppImage, .deb, Flatpak bundle and the AUR PKGBUILD (tools/package.sh <tag> [--publish]).
  Verified: game renders from the package and from the Flatpak; .deb installs on Ubuntu 25.04, AUR
  package on Arch. Player guide: docs/INSTALL.md / docs/INSTALL.ru.md. No release published yet.
- Fixed 2026-11-27: Body Health System flicker (std::sort -> stable_sort of HUD statics), crashes at
  exit (path cache, freeze watchdog). Sky "moving fast" on Truck Cemetery not reproduced in overcast
  weather (frames build/shots/skyc.*): need the user's weather/time or a video.
- Graphics settings matrix (2026-11-27, tools/settings_matrix.sh, 20 variants, GAMMA autotest save):
  all start and render after monolith acb7358. Fixed: HBAO and HDAO shader compile errors, null
  dereference with r2_ssao_blur (upstream), tessellation now disabled on Vulkan with a log line (hull /
  domain stages not implemented — open work). Still open: with MSAA the SSFX passes read multisampled
  targets declared as Texture2D (bound as null: TAA, motion vectors, SSS off under MSAA). "View
  dimension 8" (TEXTURE3D render target views, volumetric smoke) supported since monolith
  2026-11-28; verified that r3_volumetric_smoke on loads and renders the bench level without errors. FPS on GTX 1650 Ti, 1080p high,
  interior: 24-31.
- Fixed 2026-11-28 (monolith 7722cec5): the sky "lags" — the cloud layer jumped back and forth with a
  5-frame period. Root cause: xrCore iFloor/iCeil bit tricks shift by negative counts and by >= 32 bits
  (undefined behaviour); clang folds them into garbage for compile-time constants, so the clouds' wind
  direction (color_rgba of iFloor'd constants, COLOR0 of v_clouds) was a random value per frame. Now
  floorf/ceilf under GCC/Clang. Verified headless with a still camera (fixture zz_sky_test.script,
  active while appdata/sky_test.txt names a weather): consecutive-frame sky difference 0.08-0.15
  (before: 0.1 / 1.0-1.7 alternating). Any other engine code calling iFloor/iCeil on constants was
  affected too. Interleaved headless benchmark (run_level 4, 2 rounds): fixed 27.04 / 27.13 ms,
  before 27.55 / 28.40 ms per frame (~2 %, close to noise).
- Headless test wrapper (tools/headless.sh): gamescope under `setsid` plus a watcher that kills the
  whole session when the wrapper dies; before, gamescopereaper and the game survived run_level's stop
  and kept the single-instance lock.
- User-reported bugs (2026-11-27): the player health
  widget in the bottom-left corner (Body Health System, zzz_player_injuries.script): its grey health
  fill (vertical CUIProgressBar "bhs_health", scissor-clipped) is present on some frames and missing on
  others (build/shots/corners.png); 40 consecutive frames show no flicker. Need the user's description; then test every graphics setting (presets, SSAO modes,
  sun quality, MSAA, tessellation, SSFX options) and fix shader errors found.
- Screenshot tour (fixture only): gamedata/scripts/zz_shot_tour.script, active while
  appdata/shot_tour.txt exists; config appdata/user_shots.ltx; run with -dbg (g_god) and
  XR_VK_SCREENSHOT_EVERY; frames in build/shots/.
- `monolith/` and `openxray/` are upstream clones, excluded from this docs repo.
- Published 2026-11-25 (public): https://github.com/kolimbea/xray-linux-port (this repo, remote
  `origin`) and https://github.com/kolimbea/xray-monolith-linux branch `stage-2-vk` (remote `kolimbea` in
  monolith/). Author identity: kolimbea noreply; no Claude trailers in commits. Push over HTTPS with
  `git -c credential.helper= -c 'credential.helper=!gh auth git-credential' push ...` (no SSH key).
- GAMMA install `~/Games/gamma` is read-only for this project.

## 2026-12-08 night: tester bugs + audit items (engine branch stage-4-upscale, local, not pushed)
- Red dot sights fixed: stage interfaces linked by declaration order when semantics differ (Parallax
  Reflex Sights VS/PS TEXCOORD mismatch), verified with zz_pip_test on wpn_ak74_ekp8_02 (before/after frames).
- Shader object binary cache (~/.cache/xray-native/vk-shader-objects): first-draw link time 460 -> 174 ms.
- First-use texture copies on the upload command buffer (no scope break, 512+ per Bar load).
- Clear folding into the next scope tried and dropped: A/B 18.30 vs 18.06 ms, inside the noise.
- Barrier ablation (A1): all full/transfer barriers off = 19.27 -> 18.19 ms (ceiling ~1.1 ms, 6 %);
  hazard tracking not started.
- Torch: worst frame gap 29-41 ms per toggle (normal p99), engine-side delay not reproduced.
- Exit: quit test clean (4 runs); spatial DB detaches items on destruction (old exit crash logs).
- Open: Outskirts water, mutant bounce / zombie T-pose (need reproductions on that level), push of
  stage-4-upscale and docs commits (blocked by the auto-mode permission classifier).

## 2026-12-08: towards v0.1.9 (uncommitted, engine worktree build/mt-wt)
- Crash fixes: Lua wrappers of destroyed objects detached (tester crash, test zz_stale_object_test);
  level.add_call queue changed while walked (PHCommander from Next Gen, tester crash); Next Gen NULL
  guards (InventoryOwner restock purge, Process_event_destroy, squads, movement); marshal.decode
  bounds-checked and foreign (GC64) bytecode rejected with an error instead of SIGSEGV
  (tools/marshal_fuzz.c: 200k corrupt inputs under ASan, no crash).
- Lua heap ceiling on Linux 1 GB -> 2 GB (lj_alloc.c, hinted mmap in the low 2 GB).
- r_overlay 1: on-screen FPS, frame/p99, GPU time, VRAM, Lua heap.
- Write-through-symlink protection (xr_detach_for_write, since 75f0fdf) verified with
  tools/fixtures/zz_link_write_test.script on v0.1.8 and the new build.
- FPS v0.1.8 vs new: equal within noise (GPU-bound Bar scene, 18.1 vs 17.7 ms).
- Next: commit + v0.1.9 notes (needs user OK); free detached wrappers on Lua __gc instead of at
  lua_close; MM_PATCHES companion-squads fix; texture residency (VRAM) for GAMMA weapon textures.

## 2026-12-04 night (cont.)
- kernel32/user32 for Lua FFI mods: libxr_winapi.so + ffi.load redirect (ADR 0002, tests/compat_winapi_ffi.cpp
  passes; in-game xlibs xfs/user32/kernel32 verified at 1920x1080). Engine bf75a9f93, root 3da55d9.
- Windowed mode now renders at the requested size (SDL_SyncWindow in SetWindowPos; 51d612727).
- Screenshot errors are logged (25a12c679). Tour scripts used bare `screenshot`, which only prints the status: use `screenshot 1`.
- SSS 24 tour stalled after Zaton (target 8, a GAMMA tutorial popup likely paused updates); not rerun.
- Next: vanilla+20 GitHub mods fixture (build/fixture-vweb, baseline build/fixture-vbase): new game lands on
  fake_start; add [character_creation] new_game_faction=stalker, new_game_map=rookie_village to
  gamedata/configs/axr_options.ltx, then compare SCRIPT ERRORs vs baseline. TALKER pollnet.dll still open.

## 2026-12-04 morning
- Vanilla Anomaly new-game runs at 1920x1080 (fixtures build/fixture-vbase, -vweb, -vsss2; start choice in
  axr_options.ltx [character_creation], keypress_on_start off; run script in the session scratchpad):
  - vanilla: Cordon, 90 s, 0 script errors;
  - + 21 GitHub mods (xlibs, Alife*, JitProfiler, Tosox, demonized's, MCM, ...): 0 script errors.
    Perk-Based Artefacts needs MCM (fails on Windows too without it);
  - + dsh2dsh Screen Space Shaders (main + 18 options): renders, no shader errors, GPU 19.8 ms on GTX 1650 Ti.
    Option 96 (Improved Gloss) needs Enhanced Shaders (pbr_brdf_blinn.h), the ES patch too.
- Fixed: SIGSEGV in libdxcompiler at quit after compiling shaders (thread_local DXC instances; f0ffb4ffb).
- Fixed: shader rule 3 aliases a read duplicate input semantic to the struct field (Immersive
  Identification bodycam shaders; f627030c2).
- Fixed: mod_shader_scan with relative paths (every shader "missing entry point"). Web mods: 63 shaders,
  remaining failures are option dependencies (main file / Enhanced Shaders) or include-only files.
- TALKER: loads pollnet/libpollnet.so on Linux by itself (pollnet ships Linux builds); not tested (INSTALL.md).

## 2026-12-04 day: v0.1.3 published (pre-release, tag on root 5aa51cc)
- https://github.com/kolimbea/xray-linux-port/releases/tag/v0.1.3 , the tested build/dist files uploaded
  directly (package.sh --publish would repackage). Launcher --releases lists it first; --install v0.1.3
  downloads, verifies and unpacks it. AUR PKGBUILD (build/dist/aur) not pushed.
- Packages in build/dist from monolith 095530490 + launcher e4059ad, with a fresh PGO profile
  (tools/pgo.sh: now passes SDL 3 and links with 4 ThinLTO jobs; 8 ran out of 30 GB). Training: Bar,
  ~44 fps, clean exit. Portable objects cleaned first: ninja does not track the profile file.
- make_packages.sh: an apostrophe in a comment inside the bash -c string broke it (fixed).
- Package checks: sha256 OK; RUNPATH $ORIGIN/../lib, all libs from the package; libxr_winapi.so +
  compat_winapi_ffi pass on it; GAMMA + SSS 24 + Atmospherics (fixture-summer, no INVERNO) FHD max:
  5 levels, 20 shots, 24.5 fps, 0 crash reports; vanilla run quits cleanly (rc 0); launcher from the
  package adopts v0.1.3, finds GAMMA, builds the overlay (61475 files) and --play passes -dbg.
- The tour cannot quit after Zaton: a GAMMA tutorial window pauses the game (actor_on_update stops).
- Launcher: game arguments (Settings field, --args), tests/launcher_args.cpp.
- SSS 24: ssfx_cascades_resolution/_delay accepted (stored, unused, as in CnRJay's engine).

## 2026-12-04 afternoon: mod support, phase 1 (measure) + upstream dev-mt merge
- Lua API audit: tools/mod_audit.py --api compares what mods call with the engine's own listing
  (tools/fixtures/zz_api_dump.script + `lua_help`, engine built with -DXR_LUA_HELP=ON; the DEBUG-only dumper
  was fixed for release builds, engine 4386d5480). Corpus: 781 GAMMA mods + 68 GitHub repos (build/mods-web,
  21 cloned today), vanilla scripts in build/anomaly-scripts. Console command check now skips comments
  and "prefix" .. n names: 0 missing commands.
- Result before the merge: 32 Lua names; the GAMMA-enabled ones are guarded (`if level.x and level.x()`,
  INVERNO / Eras HUD) or the mods' own bugs (MCM OnButton_multiplayer_clicked, xr_motivator.update_logic:
  fail the same on Windows). Engine gaps: ImGui.BeginChild/EndChild (upstream dev), nothing else.
- Merged upstream dev-mt 2026-12-03 (172 commits: attachments, ImPlot, ImGui child windows, shader bus,
  monster control, more Lua exports) -> engine 3729dd6bd, stage-4-upscale fast-forwarded. Vulkan side:
  DispatchIndirect, GenerateMips (blit chain), D3D_SHADER_REQUIRES_*; D3DXFloat16To32Array; LocatorAPI
  _findfirst scan kept for Linux; HDR10 screenshot via SDR copy (no WIC). After the merge the audit has no
  engine-side gap left (30 names, all guarded / mod-side).
- Verified: vanilla new game 0 script errors, clean quit; GAMMA level 46 fps (same 5 failed scripts as the
  old engine); SSS 24 fixture 24 fps; settings matrix 21/21 frames, 0 crash reports (build/matrix-merge).
- Open: we don't ship the engine repo's gamedata (pda_dynamic_tabs.script, shader bus r3 headers); GAMMA's
  older copy is used. Shader bus untested on Vulkan (no mod using it in the corpus yet). Dev build
  build/monolith-mt still on the old engine (build/monolith-merge has the merged one).
- PIP scopes (second viewport) work on Vulkan with the merged engine: GAMMA, wpn_ak74_n_pka (scope_lense_fov
  15), aimed via level.press_action(kWPN_ZOOM): the lens shows the magnified second view (build/shots/pip2,
  fixture script build/fixture-gamma/gamedata/scripts/zz_pip_test.script, active with appdata/pip_test.txt).
  13 enabled GAMMA mods define PIP lenses (3DSS for GAMMA sets its own to 0). Not compared with Windows yet.
- s_grad0 warning seen there is the radiation effect, not PIP: grad_actor_radiation.dds is a cube map bound
  to a Texture2D; we bind null (zeros) like DXVK/Proton. Native D3D11 is undefined here; left as is.
- SIGABRT in ~CRender/~light at forced stop (X connection lost -> exit() -> static destructors), seen once
  during the settings matrix; teardown only. Belongs to the open SIGABRT soak item.
