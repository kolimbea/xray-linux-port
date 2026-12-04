// The launcher's Mods page: the MO2 profile's mod list like Mod Organizer 2 shows it (docs/adr/0003).
#pragma once
#include "core.h"
#include "mo2.h"

#include <set>
#include <string>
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

        // (re)reads the instance and the profile of `cfg` when they changed or `force`
        void load(const Config &cfg, bool force = false);
        // writes the list after a change; the overlay is rebuilt before the next start (modlist stamp)
        void commit();
        // draws the page; `busy` = a job runs (the list is read only meanwhile); may change cfg.profile
        void draw(Config &cfg, bool busy, float scale);
    };
} // namespace launcher
