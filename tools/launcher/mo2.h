// Mod Organizer 2 instance in MO2's own file formats, so the real MO2 and stalker-gamma-cli keep working on
// what the launcher's Mods page changes (docs/adr/0003-mod-manager-in-the-launcher.md). No UI here.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace launcher::mo2
{
    namespace fs = std::filesystem;

    // Qt QSettings ini as MO2 writes it (ModOrganizer.ini, meta.ini, settings.ini): the lines are kept as
    // they are, so a value the launcher does not change stays byte for byte; a UTF-8 BOM and CRLF are kept.
    class QtIni
    {
    public:
        bool load(const fs::path &file, std::string &error); // a missing file is an empty ini
        bool save(const fs::path &file, std::string &error) const;
        // the value decoded: @ByteArray(..) unwrapped, "quotes" and \ escapes resolved; `def` if absent
        std::string get(const std::string &section, const std::string &key, const std::string &def = {}) const;
        std::string get_raw(const std::string &section, const std::string &key) const; // as written
        bool has(const std::string &section, const std::string &key) const;
        void set(const std::string &section, const std::string &key, const std::string &value); // as a string
        void set_raw(const std::string &section, const std::string &key, const std::string &raw);
        std::string text() const;

    private:
        long find(const std::string &section, const std::string &key) const; // line index or -1
        std::vector<std::string> lines_;
        bool bom_ = false, crlf_ = true, final_newline_ = true;
    };

    // Qt's ini string escaping (write) and its reverse (read)
    std::string qt_ini_encode(const std::string &value);
    std::string qt_ini_decode(const std::string &raw);

    // meta.ini color=@Variant(...) (a QColor as MO2 stores it): rgb of a set colour; false for none
    bool read_color(const std::string &raw, uint8_t rgb[3]);
    std::string color_raw(const uint8_t *rgb); // nullptr: no colour, as MO2 writes it

    // One line of modlist.txt.
    struct Entry
    {
        std::string name; // the folder in mods/ (a separator keeps its "_separator" suffix)
        char state = '-'; // '+' enabled, '-' disabled, '*' unmanaged (game files MO2 lists, never moved)
        bool enabled() const { return state == '+'; }
        bool separator() const;
        std::string display() const; // a separator without its suffix
    };

    // modlist.txt: `entries` in priority order, lowest first (as MO2 shows it); the file stores it reversed.
    struct ModList
    {
        std::vector<std::string> header; // the comment lines at the top
        std::vector<Entry> entries;
        bool crlf = true;
    };
    bool read_modlist(const fs::path &file, ModList &out, std::string &error);
    // A mod's folder as it is spelt on the disk. Lists made on Windows may differ from it in case (GAMMA's does).
    std::string folder_name(const fs::path &mods, const std::string &name);
    std::string format_modlist(const ModList &list);

    // Writes through a temporary file in the same folder and a rename: a crash never leaves half a file.
    bool write_file_atomic(const fs::path &file, const std::string &data, std::string &error);

    struct Instance
    {
        fs::path dir; // has ModOrganizer.ini, mods/, profiles/
        fs::path mods_dir() const { return dir / "mods"; }
        fs::path profiles_dir() const { return dir / "profiles"; }
        fs::path overwrite_dir() const { return dir / "overwrite"; }
        fs::path downloads_dir() const; // [Settings] download_directory, else downloads/

        bool open(const fs::path &instance_dir, std::string &error);
        std::vector<std::string> profiles() const; // sorted
        std::string selected_profile() const;      // [General] selected_profile
        bool select_profile(const std::string &name, std::string &error);
        // a new profile: a copy of `copy_from` (without its saves), or with every mod of the instance
        // disabled in the order of the selected profile when `copy_from` is empty
        bool create_profile(const std::string &name, const std::string &copy_from, std::string &error);
        bool rename_profile(const std::string &from, const std::string &to, std::string &error);
        // moved into `trash` (a folder of the launcher), not deleted
        bool remove_profile(const std::string &name, const fs::path &trash, std::string &error);
        std::vector<std::string> mod_folders() const; // folders in mods/, sorted
        // Renames mods/<from> and its line in the modlist.txt of every profile (enabled state and priority
        // kept), as MO2's Rename Mod does. A separator's new name keeps the "_separator" suffix. All or
        // nothing: when a list cannot be written, the folder and the lists written so far are put back.
        bool rename_mod(const std::string &from, const std::string &to, std::string &error);
    };
    // MO2's hidden files: a file of a mod renamed to <name>.mohidden is left out of the game.
    // `rel` is a path inside the mod in any case (the index keeps them lower-case); its real spelling is
    // looked up on disk.
    bool hide_file(const fs::path &mod_dir, const std::string &rel, std::string &error);
    // the mod's hidden files and folders (paths inside it, as on disk)
    std::vector<std::string> hidden_files(const fs::path &mod_dir);
    // gives every hidden file and folder of the mod its name back; one whose plain name is taken is left
    // hidden and counted in `kept`
    bool unhide_all(const fs::path &mod_dir, size_t &restored, size_t &kept, std::string &error);

    // A name MO2 accepts for a profile or a mod folder (no path separators or reserved characters).
    bool valid_name(const std::string &name);

    // ---- the launcher's copy of the player's instance ----
    // The launcher never changes the player's MO2 instance. It works on a copy: ModOrganizer.ini,
    // profiles/ and overwrite/ copied, mods/<name> a symbolic link to the original mod folder until the
    // launcher changes that mod (own_mod then copies it, as reflinks where the file system can).
    // With a write root set, the writes of this module refuse a folder outside it (a link to the original
    // included): a missed own_mod fails instead of changing the player's files.
    void set_write_root(const fs::path &root);
    void add_write_root(const fs::path &root); // a second place the launcher writes (its moved copy, core.h move_store)
    bool writable(const fs::path &target, std::string &error); // may `target` (a file to write or rename) change
    bool own_mod(const fs::path &mod_dir, std::string &error);  // a linked mod becomes the copy's own folder
    struct CopyState
    {
        bool imported = false;      // the copy was made now (first use, or another original instance)
        size_t added = 0, dropped = 0; // mods new in the original linked; links to mods gone from it removed
        bool lists_changed = false; // a modlist.txt of the original changed since the copy took its lists
    };
    // Makes the copy of `origin` at `copy`, or brings an existing one up to date with the original's mod
    // folders (its lists stay the copy's). A copy of another instance is moved aside, not deleted.
    bool sync_copy(const fs::path &origin, const fs::path &copy, CopyState &state, std::string &error);
    // the original's profiles replace the copy's (the copy's old ones go to its trash)
    bool take_lists(const fs::path &origin, const fs::path &copy, std::string &error);
    // the copy keeps its lists; the original's present ones count as seen (lists_changed false until the
    // next change in MO2)
    bool keep_lists(const fs::path &origin, const fs::path &copy, std::string &error);

    struct Profile
    {
        std::string name;
        fs::path dir;
        ModList list;
        std::vector<bool> missing; // per entry: no folder in mods/ (kept, as MO2 keeps it until it saves)
        fs::path mods_dir_gone;    // mods/ itself was not there at load (store on a disk not mounted): save refuses
        bool dirty = false;

        bool load(const Instance &instance, const std::string &profile, std::string &error);
        // mods in mods/ that the list lacks are added disabled with the highest priority, as MO2 does on
        // start; returns how many were added
        size_t add_new_mods(const Instance &instance);
        // keeps a copy of the current file as modlist.txt.<yyyy_MM_dd_hh_mm_ss> (MO2's backup name, which its
        // Restore Backup menu lists) once per launcher run, then writes atomically
        bool save(std::string &error);
        std::vector<fs::path> backups() const; // newest first
        bool restore(const fs::path &backup, std::string &error);

        void set_enabled(size_t index, bool on);
        // moves the rows (indices into entries, any order) together before row `before` (entries.size() =
        // to the end); unmanaged rows do not move; returns the new indices of the moved rows
        std::vector<size_t> move(std::vector<size_t> rows, size_t before);
        long find(const std::string &mod) const;

    private:
        bool backed_up_ = false;
    };
} // namespace launcher::mo2
