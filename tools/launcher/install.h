// Installing, reinstalling and removing mods of an MO2 instance from archives, as MO2 does it, for the
// launcher's Mods page (docs/adr/0003). No UI here.
#pragma once
#include "fomod.h"
#include "mo2.h"
#include "mod_archive.h"

#include <functional>

namespace launcher::mo2
{
    // What an archive holds, for the install dialog.
    struct ArchiveInfo
    {
        std::vector<archive::Item> items;
        std::vector<std::string> roots; // folders with gamedata/, db/ or appdata/ (any case) right in them; "" = the top
        std::string root;               // the one to install: the top or the only shallowest of `roots`; empty roots = none
        bool root_found = false;        // `root` was found, not guessed (the player picks otherwise)
        std::string fomod;              // the folder holding fomod/ModuleConfig.xml ("" = the top), when has_fomod
        bool has_fomod = false;
    };
    bool inspect_archive(const fs::path &file, ArchiveInfo &out, std::string &error);

    // "Some Mod-1234-1-2-1600000000.7z" -> "Some Mod" (Nexus's file name suffix and the extensions dropped)
    std::string guess_mod_name(const fs::path &archive);

    enum class IfExists
    {
        Replace, // the old folder goes to the trash
        Merge,   // the archive's files are written over the old folder's
    };
    // Installs the files under `root` of `archive` as mods/<name>. A new or replaced mod is extracted into
    // mods/.launcher-install/ first and put in place by a rename, so a failed or cancelled install leaves
    // the mods as they were. meta.ini names the archive (installationFile, as MO2), so Reinstall finds it
    // in the downloads; an existing mod's meta.ini is kept with its notes, colour and category.
    bool install_mod(const Instance &instance, const fs::path &archive, const std::string &root, const std::string &name,
                     IfExists if_exists, std::string &error, const std::function<bool(uint64_t, uint64_t)> &progress = {});
    // A FOMOD installer's result: the archive under `base` (the folder holding fomod/) extracted aside,
    // then `ops` (fomod::Session::files(), later ones win) copied into the mod, then as install_mod.
    bool install_fomod(const Instance &instance, const fs::path &archive, const std::string &base,
                       const std::vector<fomod::FileOp> &ops, const std::string &name, IfExists if_exists, std::string &error,
                       const std::function<bool(uint64_t, uint64_t)> &progress = {});
    // a new mod: empty, or with everything in overwrite/ moved into it (MO2's "Create mod" of the overwrite)
    bool create_mod(const Instance &instance, const std::string &name, bool from_overwrite, std::string &error);
    // moves mods/<name> into the trash; profiles drop it from their lists on their next save, as in MO2
    bool remove_mod(const Instance &instance, const std::string &name, std::string &error);
    // <instance>/.launcher-trash: removed and replaced mods (same disk as mods/, so moving is instant)
    fs::path trash_dir(const Instance &instance);
    // the archive the mod was installed from, when it is still there (empty otherwise)
    fs::path installation_archive(const Instance &instance, const std::string &mod);
} // namespace launcher::mo2
