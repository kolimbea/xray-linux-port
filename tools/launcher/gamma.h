// Installing and updating Anomaly and the GAMMA modpack. The downloads, archives and patches are the work of
// stalker-gamma-cli (github.com/FaithBeam/stalker-gamma-cli, GPL-3.0), a separate program the launcher downloads
// from its release page and runs; here is what it does not do: where to install, the player's own changes to the
// mod list kept through an update, backups, and the launcher's copy of the instance brought up to date. No UI.
#pragma once
#include "core.h"

namespace launcher::gamma
{
    struct Options
    {
        bool save_space = false; // archives are deleted after unpacking: about 100 GB instead of 150, slower updates
        std::string cookie, user_agent; // from the browser that passed ModDB's check; never stored
    };

    struct Change
    {
        std::string status, name, from, to; // "Added", "Modified", "Removed"; archive names or commits
    };

    // What the UI shows besides the Task; written by the worker before task.running turns false.
    struct State
    {
        std::atomic<bool> cancel{false};
        std::atomic<bool> needs_browser{false}; // ModDB asked for a browser's check
        std::atomic<bool> checked{false};       // `changes` is an answer
        std::vector<Change> changes;
    };

    // Installs into `folder` (one with other files in it: a new folder inside); one that already holds GAMMA is only
    // taken into the configuration. Interrupted, it goes on where it stopped when called with Config::gamma_root.
    void install(Task &task, Config &config, fs::path folder, const Options &options, State &state);
    void check(Task &task, const Config &config, State &state);
    void update(Task &task, Config &config, const Options &options, State &state);
    bool update_unfinished(const Config &config); // an update stopped half-way: update() goes on

    // The mod list after an update: GAMMA's new list with the player's changes. `base` is GAMMA's list the player
    // started from; empty = unknown, then every difference counts as the player's.
    struct Merged
    {
        std::string text;
        size_t kept = 0;      // the player's switches and own mods kept
        bool follows = true;  // false: not a GAMMA profile, `text` is the player's list untouched
    };
    Merged merge_modlist(const std::string &base, const std::string &mine, const std::string &theirs);
} // namespace launcher::gamma
