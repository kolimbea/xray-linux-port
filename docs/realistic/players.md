# Realistic graphics (X-Ray Native) / Реалистичная графика

## EN
- Turn on: launcher → "Realistic graphics", or console `r__shader_set realistic` (restart the level/renderer).
  `r__shader_set mods` = exactly the installed mods' shaders.
- Needs nothing extra: it works on top of the installed shaders, both GAMMA's default (SSS 23 + Enhanced Shaders)
  and SSS 24 + Atmospherics; GAMMA files are not changed.
- What changes: physically based materials for buildings, props, weapons-on-ground (metal/wood/stone/soil/…);
  GGX sun/lamp light with energy compensation; ambient light with the same material; moving cloud shadows;
  wet, darker porous surfaces after rain; ground-truth ambient occlusion (GTAO); AgX tone mapping; height fog
  that thins upward, glows toward the sun and takes the sky's hue at the horizon (Atmos keeps its own fog);
  sunlight through leaves (with Atmos). Terrain, grass, trees, water, sky, HUD keep the mods' look.
- AO quality follows the SSS setting `ssfx_ao_quality` (2..8, default 4).
- Cost: same as the mods' shaders on our test machine (interleaved runs: 19.0-19.8 vs 18.9-20.0 ms GPU).
- `r__realistic_cloud_shadows 0..1` (default 0.6, 0 = off). `r__realistic_debug 1..7`: albedo, normal, gloss,
  metal, porosity, material class, cavity (0 = off).
- A shader of ours that does not compile with your installed mods falls back to the mods' one (log line
  `! [SHADER-SET] ... does not compile, using the mods' shader`) — please send that log.

## RU
- Включить: лаунчер → «Realistic graphics» или консоль `r__shader_set realistic`. `mods` — ровно шейдеры модов.
- Ничего ставить не надо: работает поверх установленных шейдеров — и стандартной GAMMA (SSS 23 + Enhanced
  Shaders), и SSS 24 + Atmospherics; файлы GAMMA не меняются.
- Что меняется: физические материалы зданий и предметов (металл/дерево/камень/грунт…), GGX‑свет солнца и ламп,
  окружение с тем же материалом, движущиеся тени облаков, мокрые и потемневшие пористые поверхности после дождя,
  GTAO‑затенение, тонмап AgX, высотный туман с подсветкой от солнца и цветом неба у горизонта, свет сквозь листву (Atmos).
  Земля, трава, деревья, вода, небо, HUD — как в модах.
- Цена: как у шейдеров модов на тестовой машине. Качество AO — настройка SSS `ssfx_ao_quality` (2..8).
- `r__realistic_cloud_shadows 0..1` (0.6 по умолчанию), `r__realistic_debug 1..7` — отладочные виды.

## Modders
Sources: `src/shaders_realistic/r3` (engine repo). `#include "@mods\r3\<name>"` reaches the installed file;
everything else resolves to our set first, then the installed shaders. Dev iteration: `XR_SHADER_SET_DIR=<dir>`.
Decisions per milestone: docs/realistic/m2.md … m7-m9.md.
