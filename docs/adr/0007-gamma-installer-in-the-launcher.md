# ADR 0007 — The launcher installs and updates Anomaly and GAMMA with stalker-gamma-cli

Date: 2026-12-23. Status: accepted (the user: the launcher downloads, installs and updates GAMMA and Anomaly).
Changes ADR 0004 in one point: an update the player starts writes into their MO2 instance.

## Context
A player had to install GAMMA with another program first. An installer resolves some 400 downloads on ModDB and
GitHub, gets past ModDB's Cloudflare check, applies GAMMA's own repositories over them and follows every change of
those sites. Two Linux installers were read: Fleorens/stalker-gamma-linux (Python, GTK, around gamma-launcher, for
Proton) and FaithBeam/stalker-gamma-cli (one program without dependencies, resume, `--json` meant for launchers).

## Decision
- `tools/launcher/gamma.cpp` drives stalker-gamma-cli as a separate program (GPL-3.0): one pinned version, downloaded
  from its release page on first use, checked by SHA-256, with settings and logs of its own in
  `$XDG_DATA_HOME/xray-native/gamma-tool`. `XR_GAMMA_TOOL=<program>` runs another build of it.
- The tool overwrites the profile's `modlist.txt` with GAMMA's. The launcher gives it no list address and merges the
  list itself (`merge_modlist`): GAMMA's new list, the player's switches, their own mods after the mod they followed.
  "The player's" means different from GAMMA's list of the installed version, kept in the instance
  (`.xray-native-modlist.txt`) or read from the tool's git repository. An add-on that only got a new number is the same.
- Every profile of the instance and of the launcher's copy is merged, except one with most of GAMMA switched off.
- `ModOrganizer.ini` is put back with the new version number. Lists, that file and `user.ltx` are copied to
  `gamma-backups/<time>` first. Saves are never touched.
- A crash of the tool (1.52.0: in its curl callback) restarts it with `--resume` while it gets further.
- ModDB's check: the player gives the cookie of their browser; it is passed in the environment and never stored.

## Consequences
- The old GAMMA version cannot be brought back: only the lists are kept, not 87 GB of mods.
- The player's own order of GAMMA's add-ons is replaced by GAMMA's; the place of their own mods is kept.
- When ModDB changes, installs may fail until a launcher release pins a newer tool.
- The Flatpak sees the home folder read-only: it says so and installs nothing there.
