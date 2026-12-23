# Realistic set on its own base (approved by the user 2026-12-22)

Now: our set is a layer over the installed mods (`@mods` includes). It lights only static geometry and models; terrain,
grass, weapons, water keep the mods' lighting, and with neither SSS, Atmospherics nor Enhanced Shaders our light is off.
Goal: every scene pass ours, one light model, usable on plain GAMMA. Off by default until the user likes it.

## Rules
- Main rule (user, 2026-12-22): everything as in real life. Reality is the reference, not the mods: no exaggerated
  gloss, bloom, colour or glow; when a mod and reality differ, follow reality.
- Clean room: SSS 24 has no licence. Mods are read for interfaces only, code comes from published techniques.
- Reference card: GTX 1650 Ti, 4 GB. No feature may need hardware ray tracing. GPU cost at most that of
  SSS 24 + Atmospherics on `build/fixture-rel269` (same binary, interleaved runs or `XR_VK_AB`).
- Temporal passes are written for DLSS/FSR input (jitter, motion vectors) from the start.
- 3DSS lenses, night vision and weapon mods keep the target names and formats they sample.

## Steps, each with pictures (mods / old / new) and GPU ms
1. Base: own common headers, G-buffer with velocity and material for terrain, grass, trees, weapons and hands, skin;
   sun, lamps and ambient from one light model. One level first (l05_bar), then the user decides.
2. Indirect light: ambient from the weather's sky by direction, screen-space bounce, and a world-space probe grid
   lit by the sun so that rooms get light from what is off screen.
3. Shadows: contact hardening, screen-space contact shadows for close detail.
4. Weather: froxel fog lit by the sun and lamps through their shadow maps; wetness that builds up and dries over game
   time, puddles from terrain height, own drop ripples.
5. Reflections and water: hierarchical screen-space trace, probe grid where the screen has no answer.
6. Presets from 4 GB cards up.

## Additions approved 2026-12-22 (in this order)
Eye adaptation (fast to light, slow to dark, no colour in the dark) and aerial haze: first version written. Then wet
materials by kind with running water, close-up micro relief, dirt and dust in corners; one wind gust for grass and
trees; fires and anomalies lighting their surroundings, hot air; dust in the torch beam, breath in the cold. Last, the
expensive ones: volumetric clouds with their shadows, footprints in mud and snow. Not wanted: strong bloom, lens flares,
vignettes; film grain gets a switch.

## New against SSS 24 (needs engine passes, a shader mod cannot add them)
World-space probe grid, froxel fog shared by all lights, wetness with memory over game time, one BRDF for the whole frame.

## Fixes to the current shaders that carry over (written 2026-12-22, not yet run)
AO history compared against the reprojected depth, specular AA after the water film, parallax sampled with the
surface's derivatives.

## Plan, 2026-12-23 (order set by the user)
Base first:
- Smoke and speed results of the current set (`xray_vk_m8`); anything slower than the mods is fixed first.
- Finish the Bar: dry under roofs, streaks on walls, white specks on the right bush, blue haze in the room, walking noise,
  scopes. Winter and no-SSS builds, other levels (Cordon, Swamps, an underground one) day and night.
- Set into `src/shaders_realistic/r3`, build, smoke test, local commit, off by default.

Then, each part checked for picture and speed, dropped if too slow:
1. Reflected light: room corners and shade are too black, the most visible flaw.
2. Volumetric fog: sun and torch beams in haze, fog in hollows.
3. Effects, all as in real life, no show: wind gusts; lightning that lights the scene; moon phases; dew and hoarfrost;
   breath in the cold; eyes adapting fast to light and slowly to the dark; tracks in mud and snow; drops on glass and
   scope; heat haze over fires and hot barrels; dust in the torch beam and from bullet hits; wet clothes on NPCs; rare
   meteors. Never draw twice what the mods already do (drops on mask and weapon, thunder delay are there).
4. Water: lakes and swamps are still drawn by the mods' shaders.
5. Gradual wetting and drying of the ground.
6. Small things: distant trees, bullet marks, smoke, glass, light of a camp fire.
7. Quality levels for weaker cards.

## State, 2026-12-23 evening
Engine branch `ai/merge-exes-1221`, not pushed, off by default (`r__shader_set realistic`). Replaced since the morning: all
screen-space passes of SSS 24 (contact shadows, occlusion, reflections, bloom, TAA, motion blur, rain, wind), the vertex
shaders of grass and trees, blood. New, each with its switch:

| What | Files | Console |
|---|---|---|
| Occlusion and reflected light in one pass | `xrn_bounce*.ps` | `r__realistic_bounce` |
| Light probes: 2 grids of 24x12x24 points, rays cast on the CPU, last level kept in `realistic_probes.bin` | `r4_rendertarget_xrn_probes.cpp`, `xrn_probes.h` | `r__realistic_probes` |
| Air as a grid of 160x90x48 cells; smoke and fire stand in it | `xrn_air*.ps`, `xrn_air_sum.cs`, `particle.ps` | `r__realistic_air` |
| Fire and screens light their surroundings | `xrn_glow.ps`, `xrn_bounce_source.ps` | with the bounce |
| Sky from the air itself, clouds with a body and their shadows, lightning inside them | `r4_rendertarget_xrn_sky.cpp`, `xrn_atmosphere.h`, `xrn_cloud*` | `r__realistic_sky` |
| Footprints in soft ground, rings on water | `r4_rendertarget_xrn_steps.cpp`, `xrn_steps.h` | `r__realistic_steps` |
| Stochastic reflections, probes where the picture ends (floors, water) | `ssfx_ssr*.ps`, `xrn_water.ps` | |
| Trees turn into their pictures dot by dot | `lod.ps`, `deffer_trunk_*.ps` | |
| Cloth, hair, eyes | `xrn_light.h` | |
| Rain beyond the engine's drops: three walls of streaks, soft curtains and a grey veil, none under roofs | `xrn_downpour.ps` | `r__realistic_rain` |
| Shadows of grass in the near sun cascade | `R_sun.cpp`, `DetailManager.cpp` | `r__realistic_grass_shadow` |
| Fewer rays when the frame takes longer than so many ms | | `r__realistic_budget` |
| Geometry at 2x2 while the view turns fast | `vrs_scope.h` | `r__vrs 256` |

Not done: a second drawing of the scene for water (costs about as much as the scene itself; probes stand in for it).
Tessellation is the engine's own (`r4_enable_tessellation`), not looked at with this set. With MSAA the installed shaders
draw most surfaces and the new passes are off.
Found on the way: the light history (`xrn_bounce*.ps`) kept broken numbers and spread them until the ground was black
(Zaton, storm); `xrn_sane` stops them. Where the first one comes from is not known. Haze before the sky was added as display
values and came out a third as bright as before trees; `xrn_real_sky.ps` adds it as light now.
Known gaps: INVERNO shows its own temperature, ours comes from the date; the beams of all lamps share one mean colour;
Zaton pulsed bright and dark during a psi warning, not compared with the mods.

Speed at 1920x1080, Dark Hollow at noon (w_partly1), GTX 1650 Ti, no upscaler, standing still, two runs each, mean fps:

| View | SSS 24 + Atmospherics 2.69 | Ours |
|---|---|---|
| Barrels by the bridge | 27.2, 27.1 | 38.9, 39.2 |
| Road and rocks | 28.6, 29.1 | 42.9, 42.2 |

Measure with `views 3,8 hold 40` of `tools/fixtures/zz_level_shots.script`: the eight ordinary shots lag one turn behind.
Shadows of the sun showed a fixed net of dots without an upscaler (six blocker and ten filter taps): now a quarter of the
taps finds the edges and only those take the rest (20 at medium), and the pattern turns every frame when an upscaler runs.

Flicker: the clouds took lumps finer than their steps (they become their mean now, `xrn_cloud_lump`), the sun's beams
looked at the shadow map once a cell (four times now), a lamp's contact shadow changed its slot at once (it fades now).

Reading of all 188 shaders, 2026-12-23, defects fixed: a seam of the rain curtains where the angle around the eye starts
again; the gloom of a cloudburst also in rooms; a line where far clouds ended; a step of the sky's light at horizontal
normals; a hard edge on hair; probes darker where the wide grid knows nothing; thin things missed by reflections after a
leap over a block; a guard against a zero normal of plain leaves.

Memory: the placement of new textures (`vkTexture.cpp`) kept more of the card free than the streamer believed, so what it
brought in could land in system memory for good. Both use `xrvk::vram_texture_ceiling` now, and the streamer reads a
texture again that lies outside once there is room. `XR_VRAM_REPORT=1` logs what lies where.

## 2026-12-23, evening: shadows, ground, geometry, top settings against SSS24

- Sun shadows: the softness is limited to 4 cm (`XRN_SUN_SOFT`, xrn_shadow.h). The true width under 10-20 m crowns was
  wider than the gaps of the leaf cards and melted the pattern into a haze. Found with a picture of the raw map next to
  the filtered one. No change in frame time.
- Ground: 16 % darker, a little more colour, deeper hollows (xrn_terrain.h).
- Geometry pass at 1080p without upscaler, top settings: 7.3 -> 5.6 ms (alpha test first for leaves, cheap height reads).
- Puddles mirror up to 200 m; wet ground keeps the short ray. FSR gets a mask of drops and lightning
  (`$user$xrn_reactive`, off with `XR_XRN_NO_REACTIVE=1`).
- Dark Hollow, noon, 1080p, top settings, 60 s, two runs each: SSS24 + Atmospherics 19.8 / 19.8 fps, ours 40.8 / 40.9.
  Grass in the near shadow map costs 0.65 ms; SSS24 drew none in that test.
- Engine: `CQuadTree::remove` survives an object that is not where its position says (crash of a player's dump).
- Turning the camera by day: the mean blink is under 0.25 of 255 levels, the worst frame under 1.
- Open: coloured lamps at night, grain of the puddle mirror, MSAA, storm 42.6 fps against 44.2 before the puddle work.

### Later the same evening

- Rain: the walls of drops are cylinders around the axis the drops fall along, so slanted rain has straight streaks
  (calculated bend at 1080p: 46 px before, 0 now).
- Mist after rain: a thinner one (0.15 of the wetness) was tried and taken back at the user's wish; it stays at 0.5.
- Switch: Launcher > Settings, "X-Ray Native Realistic graphics" writes `r__shader_set realistic|mods` to user.ltx.
- Game menu: Settings > Video > Realistic, only while the set is on. Page and texts are in
  `extras/linux_gamma/gamedata` (`modxml_xrn_options.script`, `st_xrlinux_realistic.xml`), which the package already
  ships above the mods; no file of GAMMA is replaced. Test: `tools/fixtures/modxml_zz_options_shot.script`.
