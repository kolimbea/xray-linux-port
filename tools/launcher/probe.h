// What the launcher's dashboard and Game page show about this computer and the installed game, all read
// from the system (nothing assumed): the Vulkan device, the CPU, memory, the engine, Anomaly and GAMMA
// versions, a loading screen of the game for the backdrop, and a check of the linked game folder.
#pragma once
#include "core.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace launcher::probe
{
    struct Gpu
    {
        std::string name, type, driver, api; // type: discrete, integrated, virtual, cpu
    };
    struct System
    {
        bool vulkan = false;
        std::string vulkan_error;   // why there is no Vulkan device
        std::string instance_api;   // the loader's Vulkan version
        std::vector<Gpu> gpus;      // the discrete one first
        std::string cpu, os, kernel;
        unsigned threads = 0;
        uint64_t ram = 0; // bytes
    };
    // Creates a Vulkan instance through the loader (dlopen, no link-time dependency): tens to hundreds of
    // milliseconds, so it is called on a thread.
    System system();

    struct Game
    {
        std::string anomaly;      // "1.5.3", from Anomaly's changes<a>to<b>.txt files
        std::string gamma;        // GAMMA's gamma/version.txt
        std::string engine;       // the installed engine's tag
        std::string engine_built; // the date of its bin/xray_vk
        bool engine_installed = false;
    };
    Game game(const Config &cfg);

    struct Picture
    {
        std::vector<uint8_t> rgba;
        int width = 0, height = 0;
        float aspect = 1.f; // as it is meant to be shown: the pixels are not square
    };
    // One of the game's loading screens (gamedata/textures/intro/*.dds of the linked game folder, or of a mod in
    // `mods` when the game's are blank), picked at random.
    bool backdrop(const fs::path &game, const fs::path &mods, Picture &out);

    struct Check
    {
        size_t files = 0, links = 0, broken = 0;
        std::vector<std::string> examples; // the first broken paths
        bool engine_ok = false;            // the chosen version's bin/xray_vk exists and is executable
        std::string error;
    };
    // Walks the linked game folder: links whose target is gone (a mod removed or moved since the build).
    Check verify(const Config &cfg, const std::atomic<bool> &cancel, std::atomic<float> &progress);
} // namespace launcher::probe
