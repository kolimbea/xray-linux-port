# External research (2026-12-08; DXVK master 19ed75f1c / v3.2, Next Gen a124a86e6)

1. Hazard-tracked barriers. DXVK DxvkBarrierTracker (dxvk_barrier.h/.cpp; commits 53b076be61, dd1ca4ce59,
   2c2c72bc6f) barriers only when a new access hits a pending read/write range; DXVK 3.0 notes "overlapping
   multiple independent render passes" (no numbers). For us a flat per-frame written-set at whole-resource
   granularity is enough (88 scopes/frame); barrier only on intersection with bound SRV/RTV/DSV/UAV, masks
   from the producer kind. Ceiling measured here: 1.1 ms. Keep XR_VK_FULLBARRIER fallback; verify with sync
   validation and screenshot diffs.
2. Clear folding: DXVK deferClear/hoistInlineClear/flushClearsInline (dxvk_context.cpp ~2193-2257): pending
   clears become loadOp=CLEAR, discards DONT_CARE. AMD RDNA guide: prefer LOAD_OP_CLEAR, whole-image clears
   for fast clear. Our simpler "begin scope early" variant measured inside the noise on NVIDIA (dropped);
   the real gain is on AMD fast clears (untested).
3. Sun cascade cache: already in our engine (r4_sun_cascade_cache). Next Gen a124a86e6 adds a static
   point/spot light shadow atlas (light.h _smap_cache, lights_render.cpp) + off-frustum omni face culling; no
   published numbers. Shadowed lights cost ~2.1 ms here.
4. Masked occlusion culling (Next Gen e4b7db77c, b7b55481d, ea68be988; Intel MOC, AVX2): fewer draws, CPU
   side. GPU grass/meshlet culling 78e4a6118 (compute, indirect). Unknown gains. Native Graphics (XeGTAO,
   Hi-Z SSGI/SSR) replaces SSFX: not a drop-in for GAMMA.
5. SSFX in GAMMA: AO/IL/SSR render targets are full resolution (r4_rendertarget.cpp ~885-888); quality
   knobs already near minimum. Half-res IL/AO with bilateral upsample needs GAMMA shader edits (opt-in).
6. DXC vs FXC: NVIDIA forum reports DXC SPIR-V 20-40 % slower in some shaders (more FP instructions); check
   OpLoopMerge unroll hints and spirv-opt -O on the SSFX shaders (spirv-opt is installed; dxc CLI is not).
7. Vendors: NVIDIA warns against ALL->ALL memory barriers; RADV keeps HTILE/DCC in GENERAL on recent GPUs
   (layout change not justified without RADV profiling). DXVK moved off descriptor buffers due to an NVIDIA
   GPU-bound penalty: keep push descriptors. No evidence that shader objects are slower than pipelines.
