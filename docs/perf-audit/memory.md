# Texture memory and streaming (research 2026-12-08, not measured unless stated)

Fixture log: VRAM 2901/3707 MB, textures 2327 MB (1112), staging 5197 MB (2225 textures, ~2.3 MB each).
Staged copy = zero-filled std::vector Image::host (vkTexture.cpp init_image), freed at first use or never.
Archive reads are already mmapped for uncompressed .db entries (LocatorAPI.cpp file_from_archive, CPackReader);
compressed entries are decoded into a buffer (rtc_decompress). CTexture::Apply binds a null view when the
3 ms/frame ProcessStaging budget is spent (existing pop-in source). Eviction exists but is off
(ps_r__tex_evict_enabled=0, r4_R_render.cpp:130).

Ranked options
1. Idle-frame promotion to VRAM within vmaGetHeapBudgets (~1 ms/frame while device-local < ~75 % of budget),
   next to EvictStalledTextures; order by dwLastUsedFrame. Low risk; removes first-use hitches; on 8 GB cards
   clears most of a 3.7 GB staging set, ~25 % of the 13 GB case (estimate). Not for 4 GB cards.
2. No host copy for mmapped archive entries + background decode on promote, keeping the small mip tail (~6 %)
   as a placeholder instead of a null view. Biggest RAM win, medium risk (texture_load, CTexture::Load,
   ProcessStaging, a new staged state).
3. Cheap: swizzle in pack() instead of dds_swap_red_blue copies; no zero-fill before pack(); decode straight
   into img.host (one memcpy less).
4. texture_lod for staging: opt-in only (changes the look).
5. Lazy load at first Apply on the render thread: no (I/O and decode on the frame path).

Measure first: per-stage load timers in texture_load; share of compressed archive entries; anonymous vs
file-backed RSS (/proc/self/smaps_rollup); staged bytes never used after 10 min; null-view binds per minute.
