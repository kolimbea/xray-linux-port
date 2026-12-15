# fxc_scan.py — compile mod shaders with Microsoft FXC under wine

Checks shaders the way the Windows engine (Modded Exes) compiles them: D3DCompileFromFile, sm 5.0,
flags 8 (PACK_MATRIX_ROW_MAJOR), standard include handler. Finds errors our DXC path does not report
(X4014 gradients in branches, X4580 output not written on all paths).

Setup (once, outside the repo): a Windows embeddable Python (python-3.x-embed-amd64.zip) unpacked in a folder,
`d3dcompiler_47.dll` copied next to fxc_scan.py there (GAMMA: `<gamma>/dlls/d3dcompiler_47.dll` 10.0.26100;
GAMMA-Linux winetricks: 10.0.17134).

    WINEDLLOVERRIDES="d3dcompiler_47=n" WINEPREFIX=<prefix> WINEDEBUG=-all \
      FXC_BASE="<defines>" FXC_DEFS="<extra>" FXC_FLAGS=8 \
      wine python.exe fxc_scan.py "Z:<merged shader tree>/r3" accum_sun.ps rain_patch_normal.ps   # or ALL

Without the `=n` override wine uses its builtin vkd3d compiler (errors look like E5000, not Xnnnn).
Defines: decode a player's `appdata/shaders_cache` folder name with r4.cpp sh_name order
(SM_5, SMAP_size, USE_HWSMAP, ..., SSFX_* values, SHADER_BUS). Output: `FAIL <file> | <first errors>`, then a count.
