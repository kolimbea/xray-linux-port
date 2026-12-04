# ADR 0002 — Windows API for Lua mods that use LuaJIT's FFI

Date: 2026-12-04. Status: accepted (autonomous decision under the user's goal "compatibility with
every mod, not only GAMMA's").

## Context
Anomaly's modded executables open LuaJIT's `ffi`, and some mods call Windows DLLs through it:
`ffi.load("kernel32")` with Windows prototypes in `ffi.cdef`, sometimes under other names via
`__asm__("FindFirstFileA")`. Found by tools/mod_audit.py in 52 GitHub mod repositories
(build/mods-web): xlibs (`xfs`: file search, attributes, folders, copy; `xnet`: WinHTTP) used by the
Alife* mods, and JitProfiler (`CreateFileA` + `GetFinalPathNameByHandleA`). On Linux the load fails;
xlibs' `xfs` does not guard it, so `xfs.is_file` / `is_folder` raise into the calling script.

## Decision
- A small shared library `libxr_winapi.so` (`src/Common/linux/winapi_ffi.cpp`), built next to
  `libxrCore.so`, exports a curated set of kernel32/user32 functions under their Windows names and
  prototypes: files (CreateFileA, ReadFile, WriteFile, GetFileSize, SetFilePointer, CloseHandle,
  GetFinalPathNameByHandleA, GetFileAttributesA, Create/RemoveDirectoryA, DeleteFileA, CopyFileA,
  MoveFileA, FindFirst/Next/Close), GetLastError/SetLastError, code pages (MultiByteToWideChar /
  WideCharToMultiByte via iconv), time (GetTickCount[64], QueryPerformanceCounter/Frequency, Sleep),
  input (GetAsyncKeyState, GetKeyState, Get/SetCursorPos via SDL), GetSystemMetrics, MessageBoxA (log),
  CF_TEXT clipboard.
- The engine wraps `ffi.load` after opening the Lua libraries (`script_storage.cpp`): the names
  kernel32 / kernelbase / user32 (any case, with or without path or `.dll`) load this library; all
  other names go to the original `ffi.load`.
- Paths go through the engine's `xr_resolve_path` (backslashes, case-insensitive lookup in the MO2
  overlay); writes go through `xr_detach_for_write`, so a write or copy never reaches a mod's file
  behind an overlay symlink (same rule as the engine's own fopen). Drive-letter paths do not exist and
  `GetLogicalDrives` returns 0: the engine hands out absolute Linux paths.
- The library takes `xr_resolve_path` from the libxrCore.so already in the game process (not linked:
  libxrCore needs symbols of the executable, so it cannot be loaded alone).
- Not provided: WinHTTP (would need an HTTP client dependency; xlibs' xnet guards the load and stays
  inert), `ffi.C.<WindowsFunction>` (no mod found using it; would need the library loaded RTLD_GLOBAL),
  native DLLs (`package.loadlib`, `.asi`).

## Consequences
- Mods calling those functions work unchanged; tests/compat_winapi_ffi.cpp drives the library through
  LuaJIT FFI with xlibs' own cdefs (search, attributes, folders, copy over an overlay link, errors,
  code pages).
- `long` is 64-bit on Linux (LP64) and 32-bit on Windows: a mod's cdef with `unsigned long` / `DWORD`
  declared as long gets a 64-bit cdata (`37732ULL`) where Windows gives a Lua number. The value is the
  same (the shim returns 32-bit values, zero-extended) and comparisons with numbers work; only
  `tostring` differs. Pointer outputs declared `unsigned long*` get the low 4 bytes of a zeroed 8-byte
  cell, which reads back correctly.
- Verified in the game (2026-12-04, GAMMA fixture + xlibs from GitHub, 1920x1080): xfs is_folder,
  create_folder, is_file, clone_file, read_disk_entries, remove_file, read_drives; user32 and
  kernel32 through `ffi.load`; winhttp stays unavailable and xnet inert.
- New Windows functions are added when a mod needs them (tools/mod_audit.py lists FFI use); the
  package must ship `lib/libxr_winapi.so`.
