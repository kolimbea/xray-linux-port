# Install and launcher (native Linux build of S.T.A.L.K.E.R. GAMMA)

Alpha. The launcher installs Anomaly + GAMMA itself (150 GB, or 100 GB without keeping the archives) or uses
the one you have (MO2 under Wine/Proton, or stalker-gamma-cli). It changes that installation only when you
press "Update GAMMA". Russian: [INSTALL.ru.md](INSTALL.ru.md).

## Requirements
- 64-bit Linux with glibc 2.41 or newer: Debian 13, Ubuntu 25.04, Fedora 42, Arch and newer
  (`ldd --version`).
- A Vulkan 1.3 driver with `VK_EXT_shader_object`: NVIDIA proprietary, Mesa RADV/ANV for AMD/Intel
  (`vulkaninfo --summary`).
- Every other library ships inside the package.

## Packages (from [Releases](https://github.com/kolimbea/xray-linux-port/releases))
| Format | Install / run |
|---|---|
| AppImage | `chmod +x xray-native-*-x86_64.AppImage && ./xray-native-*-x86_64.AppImage` |
| tar.gz | `tar xf xray-native-<ver>-linux-x86_64.tar.gz && ./xray-native/bin/xray-launcher` |
| Debian/Ubuntu | `sudo apt install ./xray-native-<ver>-amd64.deb`, then `xray-launcher` or the menu entry |
| Arch | `xray-native-bin` (AUR publication pending): `cd tools/packaging/aur && makepkg -si` |
| Flatpak | `flatpak install --user xray-native-<ver>.flatpak && flatpak run io.github.kolimbea.XrayNative` |

The Flatpak sees home, `/mnt`, `/media` and `/run/media` read-only, so it cannot install or update GAMMA there; its data is in
`~/.var/app/io.github.kolimbea.XrayNative/`.

## First start
1. **Install GAMMA...** downloads Anomaly and GAMMA into a folder you choose; it can be stopped and continued.
   Have them already? **I already have it...**: the folder with `anomaly/` and `gamma/`, e.g. `~/Games/gamma`.
2. Optionally **Add to applications menu**.
3. **Play**. The first start builds the game folder from your mod list the way MO2 does (order of
   `gamma/profiles/G.A.M.M.A/modlist.txt`); saves and settings are copied once and then kept apart from
   the GAMMA installation. A changed mod list is picked up before the next start.

**Game arguments** (Game) are added after `-nointro` at every start: `-dbg` starts Anomaly's debug
mode (debug console commands such as `g_god 1`). "Double quotes" keep spaces inside one argument.

## Updates
The launcher checks GitHub releases. **Updates** shows the changelog, installs (download, sha256 check,
unpack) and rolls back to the previous version, which is kept.

## Without the window (terminal)
Everything the window does is also available on the command line; options run in the order given:

```
xray-launcher --gamma ~/Games/gamma --install --play
```

`--gamma <folder>` (repeat with the second folder if GAMMA and Anomaly are apart), `--releases`,
`--install [tag]` (default: newest), `--versions`, `--use <tag>`, `--args "<arguments>"` (game arguments
from now on, `--args ""` clears them), `--overlay`, `--play`, `--help`. Example: `xray-launcher --args -dbg --play`.

## Files
| What | Where |
|---|---|
| Game versions, game folder, launcher settings | `~/.local/share/xray-native/` |
| Saves and game settings | `~/.local/share/xray-native/game/appdata/` |
| Logs and crash reports | `~/.local/share/xray-native/game/appdata/logs/` |

## Problems
Attach the crash report the launcher shows (`crash_*.log`) and `xray_<user>.log` to an
[issue](https://github.com/kolimbea/xray-linux-port/issues), or ask in the
project's [Discord](https://discord.gg/UsChkrMeNE) (#help).

## Known alpha limitations
With MSAA the SSFX passes (TAA, motion vectors, SSS) are
off (keep MSAA off); Windows ReShade does not apply — vkBasalt (`ENABLE_VKBASALT=1`) works as a Vulkan
layer.

## Mods with Windows libraries
Lua mods that call kernel32 / user32 through LuaJIT's FFI (xlibs, JitProfiler) work: the engine gives
them a Linux implementation of those functions. Not available: WinHTTP (mods report "no network
support" and go on without it) and a mod's own Windows DLLs. A mod that ships a Linux build of its
library loads it on Linux: TALKER looks for `pollnet/libpollnet.so` in the game folder (from the
[pollnet](https://github.com/probable-basilisk/pollnet) releases) instead of `pollnet.dll` (not tested yet).
