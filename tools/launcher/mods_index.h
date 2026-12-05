// What the Mods page shows of the native game's overlay: which layer gives each file and MO2's conflicts
// between the mods (no UI here, tests/launcher_overlay.cpp checks it).
#pragma once
#include "core.h"

#include <functional>

namespace launcher
{
    // The files of the native game's overlay for the list on disk, and who conflicts with whom: MO2's
    // conflict flags, over the layers of the overlay (the enabled mods with mods.txt's changes, overwrite/,
    // the engine's own layers; Anomaly's files are the base and do not count as conflicts).
    struct ModsIndex
    {
        OverlayPlan plan;
        std::map<std::string, std::vector<uint32_t>> providers; // paths more than one layer has: the layers, lowest first
        std::vector<uint32_t> files, won, lost;                 // per layer: its paths, the conflicts it wins, it loses
        std::map<std::string, uint32_t> layer_of;               // mod folder name -> its layer (a mods.txt replacement too)
    };
    // `cache` keeps the scans of the layer folders between calls
    bool make_mods_index(const Config &config, ModsIndex &out, std::string &error, ScanCache *cache,
                         const std::function<void(float)> &progress = {});

    // the mod folder a layer comes from ("mods.txt:<mod>" replaces that mod at its place)
    std::string layer_mod(const std::string &layer);
} // namespace launcher
