// The launcher's Mods page: the MO2 profile's mod list like Mod Organizer 2 shows it (docs/adr/0003).
#pragma once
#include "mo2.h"
#include "mods_index.h"

#include <atomic>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace launcher
{
    bool ui_russian(); // main.cpp: the UI language

    struct ModsPage
    {
        mo2::Instance instance;
        mo2::Profile profile;
        std::string loaded_dir, loaded_profile; // what `profile` was read from
        std::string error, notice;
        std::vector<char> selected;             // per entry
        std::vector<std::string> versions;      // per entry: meta.ini version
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

    private:
        void request_index(const Config &cfg); // a new index of the list on disk
        void poll_index(const Config &cfg);    // takes a finished one
        void draw_conflicts(float scale);
        void draw_data(float scale);
    };
} // namespace launcher
