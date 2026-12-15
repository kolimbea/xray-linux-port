# Finding shader problems (mod shaders: SSS, Atmospherics...)

Tools for "the picture is wrong with mod X". In-game tools need the native build; none of them changes the game.

| What | How | Finds |
|---|---|---|
| Shader audit | console `r_shader_audit` (`r_shader_audit full` = per pass); fixture `zz_shader_audit` (flag `appdata/shader_audit.txt`, first line = seconds in level) | constants no engine code ever sets (read 0), texture slots with nothing bound and render targets never created (read black), for the passes drawn so far |
| NaN/Inf scan | env `XR_VK_CAPTURE=nan` (`_FRAME`, `_EVERY`, `_COUNT`) | the first rendering scope whose target has NaN/Inf, by target name and render phase (PIX_EVENT names) |
| Frame dump | env `XR_VK_CAPTURE=dump` (`_FRAME`, `_DIR`, default `rtdump`) | every color target after every scope as PNG + `index.txt` (phase, target, format, min/max, NaN/Inf; NaN/Inf painted magenta): where the picture breaks |
| Settings variants | `tools/shader_variants.sh <game-dir>` (variants in `tools/shader_variants.txt`) | compile errors that only some options show (MSAA, sun/SSAO quality, SSFX quality, skinning, post effects), before a player meets them at load |
| Vulkan validation | env `XR_VK_VALIDATION=1` / `gpu` (GPU-assisted: out-of-bounds reads in shaders) / `sync` (hazards) | API misuse; each message id is logged 5 times, then every 1000th with its count |

Notes
- A captured frame reads every target back and waits for the GPU after each scope: seconds per frame, nothing on
  other frames. Multisampled targets, depth and compute-written (UAV) targets are not read.
- A dump at 1920x1080 is ~550 MB (uncompressed PNG).
- The audit's constant check is per name: our reflection marks every cbuffer member as read, so a constant set in
  some passes and not in others is usually just not read there (`full` lists those too).
- Before calling a finding an engine bug, check CnRJay's engine (remote `cnrjay`): what it does not provide either
  behaves the same on Windows.
