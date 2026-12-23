# Launcher and releases (design, 2026-11-27)

Goal: players install and update the native build without building it. Decided with the user:
a standalone, good-looking launcher; public releases on GitHub (pre-release while alpha).

## Release package (tools/package.sh -> tools/packaging/)
Built in a Debian 13 container (glibc 2.41 baseline, `build_portable.sh`); libraries that distributions
name or version differently are bundled in `lib/` (RUNPATH `$ORIGIN/../lib`), the system keeps glibc,
libstdc++, the Vulkan loader, display/audio client libraries. Formats made from the same package
(`make_packages.sh`, `store_files.sh`): tar.gz, AppImage, .deb, Flatpak bundle, AUR `xray-native-bin`.
`xray-native-<version>-linux-x86_64.tar.gz`:
```
xray-native/
  bin/xray_vk            game (Release, ThinLTO)
  bin/xray-launcher      launcher
  lib/libxrCore.so  lib/libdxcompiler.so   (found through LD_LIBRARY_PATH set by the launcher)
  share/licenses/        GSC License.txt, FidelityFX FSR 1 (MIT), Dear ImGui (MIT), DXC (LLVM/NCSA)
  VERSION
```
Published as a GitHub release of kolimbea/xray-linux-port with a `.sha256` file next to it.
Verified 2026-11-27: the game from the package and from the Flatpak renders the GAMMA save (GTX 1650 Ti,
Fedora 44); the .deb installs on Ubuntu 25.04, the AUR package builds and installs on Arch, all
libraries resolve. Debian's SDL3 links X11/Wayland/PipeWire/Pulse/libdecor/gbm directly, so the .deb
and PKGBUILD depend on them (every desktop has them). Older distributions (glibc < 2.41) would need a
Steam Runtime build.

## Launcher (tools/launcher, C++20, SDL3 + SDL_Renderer + Dear ImGui 1.91.8)
- No new dependencies for players: SDL3 is already needed by the game; ImGui is compiled in (its SDL3
  backends are fetched pinned by tools/fetch_deps.sh).
- Installs to `~/.local/share/xray-native/`: `versions/<tag>/` (unpacked releases, previous one kept
  for rollback), `current` symlink, `game/` (the MO2 overlay with the player's appdata: saves,
  settings, logs), `launcher.ini` (GAMMA path, chosen version).
- Update: GitHub API `releases` (curl CLI) → newest tag vs installed → download asset with progress →
  sha256 check (OpenSSL EVP, already a game dependency) → unpack (tar CLI) → switch `current`.
- First run: pick the GAMMA folder (contains `anomaly/` and `gamma/profiles/G.A.M.M.A/modlist.txt`);
  the overlay is built as in tools/make_fixture_gamma.py (symlinks to the winning file of each path,
  lower-case, copies of writable files, appdata copied once and never overwritten afterwards).
  Rebuild the overlay when modlist.txt changed. Layers, lowest first: Anomaly; the engine version's
  own gamedata (`share/xray-native/base`, the engine repository's gamedata/: scripts such as axr_main
  and pda_dynamic_tabs, option menus, configs, shaders; where an engine update puts it on Windows, so
  mods override it and its files are no conflicts); the MO2 mods; overwrite; mods.txt's top folders;
  the engine feature layers (`share/xray-native/gamedata/*`).
- Play: starts `bin/xray_vk -nointro` in `game/` with LD_LIBRARY_PATH=<version>/lib; shows the last
  crash report (logs/crash_*.log) if the game ended with one.
- Look (ui.h / ui.cpp, the design system), taken from the logo: soot backgrounds, steel text, one copper accent
  (#DB8B45) for the primary action, the active page and selections; green, yellow and red only for states.
  Primary buttons have the logo's cut corners, the home page its sight, which closes in on Play.
  Exo 2 for titles, Golos Text for the rest, Lucide icons, all built in with the wordmark
  (`tools/launcher/assets`, made by tools/packaging/make_launcher_assets.py): no system font is needed.
  ImGui's font sizes are line heights, 1.2 of the letters' size.
  The home page's picture is a loading screen of the player's own game, cropped to its content; blank ones
  (Project INVERNO's are white) are passed over for those of the other mods.
  The icon (tools/packaging/xray-native.svg: an X of a silver and a copper chevron in a crosshair,
  vector art made by tools/packaging/make_logo.py after the design xray-native-design.png;
  xray-native-256.png rendered from it with Inkscape, built into the launcher and the engine) is the
  windows' icon; both windows carry the app id `xray-native` ($FLATPAK_ID in a Flatpak) so the desktop
  matches them to the menu entry. The MO2 profile is chosen on the Mods page only.
  The window's minimum is 960x620; `XR_LAUNCHER_SIZE=WxH` sets its size for layout tests. Take pictures on the
  graphics card (gamescope --backend headless, or SDL_VIDEO_DRIVER=offscreen with SDL_RENDER_DRIVER=opengl at
  1280x800): SDL's software renderer drops triangles of large pictures.
- GAMMA itself (gamma.cpp, ADR 0007): the home page installs it while there is none, the Updates page checks and
  updates it; `--install-gamma <folder>`, `--check-gamma`, `--update-gamma`, `--save-space` without the window.
- Facts come from the system (probe.h / probe.cpp, on a thread): the Vulkan loader (dlopen, an
  instance and its devices with the driver string), /proc/cpuinfo, /proc/meminfo, os-release,
  Anomaly's changes*.txt, GAMMA's version.txt, the engine binary's date. Nothing is hardcoded.
- Screens: Dashboard (the picture with GAMMA's version, the last save, Play and Configure; System and Game
  cards), Game (engine versions with their
  build dates, folders, install state, a file check that looks for links of the
  game folder whose file is gone, game arguments such as `-dbg`, the sun shadow map size passed as
  `-smap<N>` (1536-4096, as in the Windows Anomaly launcher; left out when the arguments carry one) and
  Clear shader cache, which deletes `appdata/shaders_cache`), Mods (below), Updates (release
  cards with their notes; the check runs on its own thread, so it never holds up Play), About
  (project, licenses, language, menu entry). Ends of jobs (install, overlay, update check, file
  check) are reported as toasts.

## Mods page (ADR 0003: the launcher replaces MO2 for the native game)
Works on the launcher's own copy of the MO2 instance (ADR 0004: `~/.local/share/xray-native/mo2`, mods
linked to the original until changed, then copied as reflinks), in MO2's formats (mo2.cpp); writes only on
the player's actions and never into the player's instance. When MO2's lists change (a GAMMA update), the
page offers to take them or keep the launcher's.
- List: separators (fold), tick, drag (several rows with Ctrl/Shift), search, filters, colours,
  comments, the overwrite row; row menu: enable/disable selection or group, move to top/bottom,
  information, colour, new empty mod, reinstall, rename (the folder and its line in every profile,
  after MO2's dated backup of each list), unhide files, remove, open folder.
- Profiles: switch (the launcher's own choice, not `selected_profile`), new, copy, rename, remove (to the
  launcher's trash), restore a dated backup of the list.
- Right pane: Conflicts of the selected mod (files it wins and loses, rows of the other mods tinted),
  Data (every file the game gets and its layer, as the overlay is built; in both, a file's menu hides
  it in its mod as MO2 does, renamed to `.mohidden`), Saves (the native game's,
  with their thumbnails; delete to the launcher's trash; import the Windows game's saves, from the
  profile when MO2's LocalSaves is on), Downloads (archives in the MO2 downloads folder, installed ones
  marked).
- Installs (install.cpp, mod_archive.cpp with libarchive; fomod.cpp with pugixml): from the file dialog,
  a drop on the window or Downloads; the data folder is found (or picked), FOMOD steps are shown;
  new / replace / merge; extracted beside `mods/` and moved in, so a failure changes nothing.
- Mods folder (Settings, Folders): where the launcher's copy of the MO2 instance lives (the mods it
  installs or changes; the player's mods are links in it). Change moves it to `<folder>/xray-native-mods`
  (a rename, or across file systems a copy checked by file count and size, the old folder removed only
  after the new place is saved as `store=` in launcher.ini); Default place moves it back. Refused: an
  existing target, a folder inside the copy, a folder without symbolic links (FAT/exFAT) or not writable
  (the Flatpak sees the home folder read-only). The overlay is rebuilt on the next Play. Test:
  tests/launcher_store.cpp.
- The index of files (mods_index.cpp, plan_overlay in core.cpp) is made on a background thread and keeps
  each folder's scan until it changes; Refresh reads everything again.
- `mods.txt` (native-only changes) is shown folded at the bottom.
- The overlay's stamp follows modlist.txt only, so changes to a mod's files that leave the list as it
  was (an install over a mod, hidden or unhidden files) clear it: Play links the game again first.
