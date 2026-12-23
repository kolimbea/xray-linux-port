# ADR 0004 — The launcher works on its own copy of the MO2 instance

Date: 2026-12-05. Status: accepted (the user, on the risk that the Mods page writes into the player's
MO2 instance: "Най копіює і працює вже з копією"). Since ADR 0007 a GAMMA update
the player starts does change it. Changes ADR 0003, which had the Mods page write the
instance directly.

## Context
ADR 0003's Mods page changed the player's MO2 instance in place (lists, meta.ini, hidden files,
installs). Backups and atomic writes made that recoverable, but a launcher bug or an interrupted job
could still damage the instance the player's Windows MO2 and stalker-gamma-cli rely on. GAMMA's
`mods/` is 87 GB, so a full copy is only cheap on file systems with reflinks.

## Decision
- The launcher makes a copy at `$XDG_DATA_HOME/xray-native/mo2` (`mo2::sync_copy`): `ModOrganizer.ini`,
  `profiles/` and `overwrite/` copied, `downloads/` linked (only read), each `mods/<name>` a symbolic
  link to the original mod folder. Every reader and writer of the launcher (Mods page, overlay, home
  page) uses the copy; `Config::mo2_dir` keeps naming the player's instance, which is only read.
- A mod becomes the copy's own folder when the launcher is about to change it (`mo2::own_mod`: meta.ini,
  hiding files, merge installs); its files are copied as reflinks where the file system has them
  (btrfs, XFS), else copied. Renaming or removing a linked mod moves only the link.
- `mo2::set_write_root(data_dir())`: the writes of mo2.cpp refuse a folder outside the launcher's data,
  resolved through links, so a missed `own_mod` fails instead of writing into the original.
- Each use brings the copy up to date with the original's mod folders: new ones linked (a GAMMA update),
  links to removed ones dropped; a mod the copy renamed or removed is not linked again. The lists stay
  the copy's: when a `modlist.txt` of the original changes, the Mods page offers "take MO2's lists"
  (the copy's go to its trash) or "keep the launcher's". Choosing another instance sets the old copy
  aside (`mo2-old.<time>`), never deleting it.

## Consequences
- The player's MO2 instance is never changed by the launcher; checked with the real GAMMA instance
  mounted read-only: copy in 2 s, 520 KB, 774 mod links, overlay of 61369 files, the level loads.
- Changes made in the launcher are not seen by the Windows MO2, and changes made in MO2 to the lists
  need "take MO2's lists". Changing a large mod on a file system without reflinks copies it in full.
