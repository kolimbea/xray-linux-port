// The launcher's Mods page: the MO2 profile's mod list like Mod Organizer 2 shows it (docs/adr/0003).
#pragma once
#include "install.h"
#include "mo2.h"
#include "mods_index.h"
#include "saves.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace launcher
{
    bool ui_russian(); // main.cpp: the UI language
    // a save's .dds thumbnail as a texture of `renderer`; nullptr when it is missing or not DXT
    SDL_Texture *dds_texture(SDL_Renderer *renderer, const std::filesystem::path &dds);

    struct ModsPage
    {
        mo2::Instance instance;
        mo2::Profile profile;
        std::string loaded_dir, loaded_profile; // what `profile` was read from
        std::string error, notice;
        bool lists_changed = false; // MO2's own lists changed since the launcher's copy took them
        std::vector<char> selected;             // per entry
        std::vector<std::string> versions;      // per entry: meta.ini version
        std::set<std::string> installed_from;   // meta.ini installationFile of every mod (file names)
        std::vector<int> colors;                // per entry: meta.ini color as 0xRRGGBB, -1 none
        std::vector<std::string> comments;      // per entry: meta.ini comments (MO2's Notes column)
        size_t overwrite_files = 0;             // files in overwrite/
        std::set<std::string> collapsed;        // separators folded
        long anchor = -1;                       // shift-click range start
        char search[160] = {};
        int filter = 0; // 0 all, 1 enabled, 2 disabled
        char name_buf[128] = {};
        int name_action = 0; // the profile name popup: 1 new, 2 copy, 3 rename

        // the index, made by a background thread: scanning ~800 mod folders takes seconds
        std::shared_ptr<const ModsIndex> index;
        uint64_t index_gen = 0; // counts the indexes taken, for the views made from one
        std::string index_error;
        std::thread worker;
        std::atomic<bool> worker_busy{false};
        std::atomic<float> worker_progress{0.f};
        std::shared_ptr<const ModsIndex> worker_out; // written by the worker before worker_busy turns false
        std::string worker_error;
        bool index_again = false; // the list changed while the worker ran
        ScanCache scan_cache;     // the worker's only, while it runs
        std::vector<std::string> stale_scans; // mod folders changed meanwhile: dropped from the cache before the next index

        // an install, on a thread of its own (a large archive takes minutes)
        std::thread job;
        std::atomic<bool> job_busy{false}, job_cancel{false};
        std::atomic<float> job_progress{0.f};
        bool job_ok = false;   // written by the job before job_busy turns false
        std::string job_error; // likewise
        std::string job_mod;   // the mod it installs
        bool job_new = false;  // the mod did not exist: enabled once installed

        // the install dialog
        struct InstallDialog
        {
            bool open = false, reinstall = false, pick_root = false;
            fs::path archive;
            mo2::ArchiveInfo info;
            std::vector<std::string> folders; // what the player can pick as the data folder
            int folder = 0;
            // several data folders (SSS: "00 - MAIN FILE", "01 - AO", ...): ticked ones install in list order
            std::vector<char> folder_on;
            char name[256] = {};
            int if_exists = 0; // mo2::IfExists
            // the archive's FOMOD installer, when it has one that parses
            bool use_fomod = false;
            std::string fomod_error;
            fomod::Installer fomod;
            fomod::Session session; // points into `fomod`
            int step = 0;           // among the visible steps
            std::string description; // of the option under the mouse
        } install;
        std::mutex picked_lock;
        std::vector<std::string> picked; // archives from the file dialog's thread or dropped on the window
        struct Download
        {
            fs::path file;
            uint64_t size;
            fs::file_time_type time;
        };
        std::vector<Download> downloads; // newest first
        char downloads_search[160] = {};
        std::string remove_mod; // the mod the remove confirmation is for
        std::string rename_from; // the mod or separator the rename popup is for
        char rename_buf[256] = {};
        // a new mod's name popup: 1 empty mod (placed after row new_mod_at), 2 from overwrite/
        int new_mod_action = 0;
        long new_mod_at = -1;
        char new_mod_name[256] = {};

        // the saves tab
        SDL_Renderer *renderer = nullptr; // for the thumbnails (set by main.cpp)
        std::vector<saves::Save> save_list;
        long save_sel = -1;
        bool save_confirm = false, saves_listed = false;
        size_t proton_new = 0; // saves of the Windows game the native game lacks
        std::string saves_notice, thumb_for;
        SDL_Texture *thumb_tex = nullptr; // freed with the renderer

        // the mod information window
        struct InfoDialog
        {
            bool open = false;
            std::string mod;
            std::vector<fs::path> texts; // readme and other text files of the mod
            int text = -1;
            std::string body; // the chosen text file
            char comments[512] = {};
            std::vector<char> notes = std::vector<char>(64 * 1024, 0);
            std::string version, url, installation_file, saved;
        } info;

        // the right pane
        struct ConflictView
        {
            uint64_t gen = 0; // of index_gen
            std::string mod;
            std::vector<std::pair<std::string, std::string>> wins, loses; // path, the other mods / the winner
            size_t clean = 0;                                             // paths no other layer has
            std::set<std::string> beats, beaten_by;                       // mod names, to tint their rows
        } conflict_view;
        struct DataView
        {
            uint64_t gen = 0; // of index_gen
            std::string key; // search text and options it was made for
            std::vector<const std::pair<const std::string, OverlayFile> *> rows;
        } data_view;
        char data_search[160] = {};
        bool data_conflicts_only = false;
        bool native_open = false; // the mods.txt section unfolded

        ModsPage() = default;
        ModsPage(const ModsPage &) = delete;
        ModsPage &operator=(const ModsPage &) = delete;
        ~ModsPage();

        // (re)reads the instance and the profile of `cfg` when they changed or `force`
        void load(const Config &cfg, bool force = false);
        // writes the list after a change; the overlay is rebuilt before the next start (modlist stamp)
        void commit(const Config &cfg);
        // draws the page; `busy` = a job runs (the list is read only meanwhile); may change cfg.profile
        void draw(Config &cfg, bool busy, float scale);
        // an archive to install (dropped on the window; any thread)
        void offer_archive(const std::string &file);

    private:
        void request_index(const Config &cfg); // a new index of the list on disk
        void poll_index(const Config &cfg);    // takes a finished one
        // MO2's "Hide": the file of `layer` (an MO2 mod's folder only) renamed to .mohidden; the index is made again
        void hide(uint32_t layer, const std::string &rel);
        std::string hidden_in; // the mod a file was hidden in this frame
        size_t hidden_count = 0; // hidden files of the mod whose row menu is open (counted when it opens)
        void draw_conflicts(bool busy, float scale);
        void draw_data(bool busy, float scale);
        void draw_downloads(float scale);
        void draw_install_dialog(const Config &cfg, float scale);
        bool draw_fomod(float scale); // the installer's current step; true on its last one
        void open_info(const std::string &mod);
        void list_saves(const Config &cfg);
        void draw_saves(const Config &cfg, float scale);
        void draw_info_dialog(float scale);
        void set_color(size_t entry, const uint8_t *rgb); // nullptr: none
        void open_install(const fs::path &archive, const std::string &mod_name, bool reinstall);
        void start_install(const Config &cfg);
        // the archive has several data folders: they are ticked, not chosen one of
        bool multi_folder() const { return install.info.roots.size() > 1 && install.folder_on.size() == install.folders.size(); }
        void poll_job(Config &cfg);
        // a mod's files changed without its list changing (an install over a mod, hidden files): the
        // overlay's stamp only follows modlist.txt, so it is cleared and Play builds the overlay again
        void files_changed(Config &cfg);
        void list_downloads();
    };
} // namespace launcher
