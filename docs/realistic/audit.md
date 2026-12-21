# X-Ray Native Realistic — M0 audit (2026-12-16)

Engine `build/mt-wt` at c83f8f622 (upstream dev-mt 2026-12-15, before SSS24 renderer). Read-only audit; paths are
relative to `src/Layers`. Purpose: where an engine-owned shader set plugs in, what it must produce, what it may use.

## 1. R4 frame graph (main view, `xrRenderPC_R4/r4_R_render.cpp` → `r4_rendertarget_phase_combine.cpp`)
| # | Step | Code | SSS/Atmos replaces? |
|---|------|------|---------------------|
| 1 | bus frame lanes, terrain height build (ours) | `phase_bus`, `ssfx_terrain_heights_build` | SSS24 terrain |
| 2 | scene prepare, HUD z | `phase_scene_prepare`, `r_dsgraph_render_hud` | — |
| 3 | sun cascades begin (async) | `render_sun_cascades_begin` | — |
| 4 | G-buffer: static, dynamic, HUD, grass, trees | `phase_scene_begin` … `Details->Render` … `phase_scene_end` | **all deffer_* shaders** |
| 5 | wallmarks, special pos, rain occlusion map | `phase_wallmarks`, `phase_ssfx_special_pos`, `render_rain` | wallmarks/blood |
| 6 | SSS (subsurface/contact shadows) | `phase_ssfx_sss`, `_ext` | SSS |
| 7 | sun cascades, accumulator, lights normal/pending | `render_sun_cascades`, `phase_accumulator`, `render_lights` | accum_* shaders |
| 8 | volumetric blur | `phase_ssfx_volumetric_blur` | SSS |
| 9 | combine: AO (hdao/ssao/ssfx_ao), IL, combine_1 | `phase_combine` 171–482 | ssfx_ao, ssfx_il, combine |
| 10 | SSR, water, rain refraction, glass, volumetric combine | 488–614 | ssfx_ssr/water/rain/glass |
| 11 | bloom, distortion, sunshafts, fog scattering, motion blur | 633–719 | ssfx_bloom/fog/mblur |
| 12 | blur, ssfx bloom, pp bloom, DOF, LUT | 742–767 | — |
| 13 | gasmask, NV, heatvision, fakescope, SMAA, SSFX TAA | 767–815 | ssfx_taa |
| 14 | upscaler (our VK FSR/DLSS path, `dlss::`), 3DSS scope pass, UI | `dlss_post_twin`, `vkScopeOptics.cpp` | — |

Feature detection = file probes in `xrRenderPC_R4/r4.cpp:499–518` (`o.ssfx_core` … `o.ssfx_glass`): a set of
`r3\*.ps/.h` files switches each SSS pass on. In `realistic` mode these flags must come from our set instead.

## 2. Where shaders are chosen and loaded (the single switch point)
- Names are composed by blenders: `xrRender/uber_deffer.cpp` (`deffer_<v/p spec>[_aref][_bump][params][_lmh]`),
  `Blender_BmmD.cpp` (terrain, `impl_*`), `Blender_tree.cpp`, `Blender_detail_still.cpp` (grass `detail*`),
  `Blender_Model_EbB.cpp`, `Blender_Lm(EbB).cpp`, `Blender_Particle.cpp`, shadow `shadow_direct_*`; post passes in
  `xrRenderPC_R4/r4_rendertarget_*.cpp` blender classes.
- Source is read in exactly two places: `xrRenderDX10/dx10ResourceManager_Resources.cpp` `_CreateVS`/`_CreatePS`
  (and GS/HS/DS/CS siblings) via `FS.r_open("$game_shaders$", "r3\\<name>.<ext>")`, and the `#include` handler
  `class includer` in `xrRenderPC_R4/r4.cpp:1267`. **An override at these two points serves our embedded source
  for owned names and leaves every other name on gamedata** — the registry the master prompt asks for. Compilation
  then goes through the existing D3DCompile→DXC→SPIR-V path and shader caches (cache key must include the set).

## 3. Inputs available without SSS
| Input | Status |
|-------|--------|
| G-buffer | `rt_Position` (RGBA16F, eye pos + packed normal/material), `rt_Color` (RGBA8 or 16F: albedo + gloss); layout is defined by the shaders, so ours may redefine it inside the 2 targets (+ new ones) |
| Motion vectors | `rt_ssfx_motion_vectors` (RGBA16F) is created always, but **only SSS G-buffer shaders write velocity**; `rt_ssfx_prevPos` exists. Ours must write velocity in our G-buffer shaders (`m_prev_to_curr` is already set by the engine) |
| Rain occlusion | `render_rain` → `phase_smap_direct(SE_SUN_RAIN_SMAP)`: a depth map from the rain direction, size `min(smapsize, r3_dynamic_wet_surfaces_sm_res)` (128–256 px) over `r3_dynamic_wet_surfaces_near/far` (10–70 m). **Too coarse for puddle edges**; fine for wetness occlusion |
| Sun shadows | cascades `rt_smap_depth` (+ our far-cascade cache `rt_smap_depth_far`) |
| Weather | env descriptor (sun/hemi/ambient/fog/rain density, wind) + shader-bus lanes; time of rain is not tracked → needs an engine accumulator (wetness over game time) |
| History | `rt_ssfx_prev_frame` (RGBA8 or 16F with HDR10), `rt_ssfx_taa`; our upscaler keeps its own history |
| Terrain heights | `s_terrain_h` built by us (SSS24 Release layout) |

## 4. GAMMA texture inputs (engine conventions)
- `<tex>`: albedo RGB, alpha = alpha-test/opacity (aref variants).
- `<tex>_bump`: normal (swizzled, `xyz` from `agb`), alpha = gloss/specular. `<tex>_bump#`: normal error
  correction RGB, alpha = height (parallax). Roughness must be derived from gloss (no metalness channel → material
  class decides metal/dielectric).
- Detail textures per material (`detail_replace`, `_detail_scaler`); terrain: `mask` RGBA = 4 layer weights, each
  layer has albedo + `_bump` (+ `_height` for SSS terrain). Grass/trees: albedo + bump, hemi/sun per instance.
- No material IDs beyond what blenders know (static/model/tree/grass/terrain/particle) and the gamemtl of a surface
  (not on the GPU today). Porosity/wetness classes need a mapping table (blender + texture-name rules) — risk R3.

## 5. Risks
1. **Scale.** dozens of `deffer_*` permutations (bump, aref, lmh, tess, hq/lq, detail) + accum/shadow variants:
   the registry must generate permutations from one source, not hand-write each.
2. **Velocity without SSS**: our G-buffer must write it everywhere (static, skinned, grass, trees, HUD), or temporal
   effects ghost.
3. **Material classes**: no PBR metal/porosity data; heuristics from texture names/blenders can misclassify.
4. **Mod expectations**: SSS/Atmos scripts set `ssfx_*` cvars and bus lanes; 3DSS lenses read scene targets
   (`rt_Generic_0`, depth): our targets must keep the names/formats those mod shaders sample.
5. **Rain occlusion resolution** (128–256 px over ≤70 m): puddle masks need a separate, finer source.
6. **Intel Arc**: avoid derivatives of computed values and gradients in branches (Atmos grass/splash suspects).
7. **Shader cache**: SPIR-V/binary caches keyed by name+source must include the shader-set id, or modes mix.
8. **Budget reference**: `mods` baseline must be measured first on `build/fixture-rel269` (SSS 24 + Atmos 2.69).

## 6. M1 entry conditions
Baseline numbers (`gpu_timeline` on fixture-rel269, 4 views), pixel-diff tool for `mods` vs pass-through, list of
owned names (first: none — pass-through), ADR draft for the registry at the two load points above.
