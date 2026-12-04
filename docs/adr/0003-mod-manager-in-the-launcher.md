# ADR 0003 — Mod Organizer 2 replaced by a mod manager in the launcher

Date: 2026-12-04. Status: accepted (the user: "максимальна заміна щоб мо2 був непотрібним", after
choosing "a window like MO2, but ours" over running the real MO2 through Wine).

## Context
GAMMA is installed and updated by stalker-gamma-cli into a Mod Organizer 2 instance (`mods/`,
`profiles/<name>/modlist.txt`, `overwrite/`, `downloads/`). The launcher only reads that list (plus its
own `mods.txt`) and links the native game together from it. Changing mods meant running the Windows
MO2 through Wine.

## Decision
- A "Mods" page in the launcher works directly on the MO2 instance, in MO2's own formats, so the real
  MO2 and stalker-gamma-cli keep working on the same instance: `modlist.txt` (CRLF, header line, `+`
  enabled / `-` disabled / `*` unmanaged, highest priority first, `<name>_separator`), profile folders,
  `selected_profile` in `ModOrganizer.ini`, `mods/<name>/meta.ini` (Qt settings, BOM kept), files
  hidden by a `.mohidden` suffix. Unknown keys and lines are kept as they are.
- Writes are atomic (temporary file + rename); the first write of a profile's `modlist.txt` by the
  launcher keeps a copy as `modlist.txt.launcher-backup`, and every write adds a dated backup that the
  page can restore (MO2 keeps the same kind of backups).
- Scope (MO2 features GAMMA players use): mod list with separators, enable/disable, drag order,
  search, filters, categories, notes, colours; profiles; conflicts per mod and the resulting data tree;
  hidden files; create mod from overwrite / empty mod; mod info (readme, pictures, files, meta);
  archive install (zip, 7z, rar), reinstall, remove; FOMOD installer; downloads list; saves of the
  native game; backups of the list.
- Not reproduced: Bethesda plugins (esp/esm, LOOT, BAIN, OMOD), USVFS (the launcher's linked `game/`
  folder does its job), Nexus integration (GAMMA's mods come from ModDB, which has no API for it), MO2's
  Python plugins. GAMMA itself is still installed and updated by stalker-gamma-cli.
- `mods.txt` stays a native-only layer on top of the MO2 profile (its replacements must not reach the
  Proton game) and is shown and edited on the page.
- New dependencies, fetched pinned by tools/fetch_deps.sh and compiled into the launcher:
  libarchive 3.8.11 (BSD-2-Clause; zip, 7z, rar/rar5; with the system zlib, liblzma and libzstd, which
  every distribution has under the same names) and pugixml 1.16 (MIT; FOMOD's ModuleConfig.xml).

## Consequences
- MO2 is no longer needed for the native game. An instance changed by the launcher opens unchanged in
  MO2 (verified with MO2 2.5.2 through Wine on a copy).
- The launcher now writes into the player's MO2 instance, but only on the player's actions on the Mods
  page; building the game still only reads it.
- tests/launcher_mo2.cpp covers the formats byte for byte, profiles, ordering, conflicts, archive
  install and FOMOD.
