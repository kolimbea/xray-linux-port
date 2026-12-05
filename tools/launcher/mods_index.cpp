#include "mods_index.h"

namespace launcher
{
    std::string layer_mod(const std::string &layer)
    {
        static const std::string p = "mods.txt:";
        return layer.rfind(p, 0) == 0 && layer.rfind("mods.txt:top ", 0) != 0 ? layer.substr(p.size()) : layer;
    }

    bool make_mods_index(const Config &config, ModsIndex &out, std::string &error, ScanCache *cache,
                         const std::function<void(float)> &progress)
    {
        if (!plan_overlay(config, out.plan, error, cache, progress))
            return false;
        const auto &layers = out.plan.layers;
        const size_t n = layers.size();
        out.files.assign(n, 0);
        out.won.assign(n, 0);
        out.lost.assign(n, 0);
        std::map<std::string, std::vector<uint32_t>> all;
        // layer 0 is Anomaly (and engine:base after it): the base the mods change, like the game's own files in MO2
        for (uint32_t li = 1; li < n; ++li)
        {
            out.files[li] = uint32_t(out.plan.files[li]->size());
            // the engine's own gamedata is base data too: a mod changing it is not a conflict, like in Anomaly's files
            if (layers[li].name == "engine:base")
                continue;
            for (const auto &f : *out.plan.files[li])
                all[f.first].push_back(li);
            const std::string &name = layers[li].name;
            if (name != "overwrite" && name.rfind("engine:", 0) != 0 && name.rfind("mods.txt:top ", 0) != 0)
                out.layer_of[layer_mod(name)] = li;
        }
        for (auto &[rel, ls] : all)
        {
            if (ls.size() < 2)
                continue;
            // the winner is the plan's: an engine override left out does not win
            const auto &w = rel.rfind("appdata/", 0) == 0 ? out.plan.appdata : out.plan.winners;
            const auto it = w.find(rel);
            const uint32_t winner = it == w.end() ? ls.back() : it->second.layer;
            for (uint32_t l : ls)
                ++(l == winner ? out.won[l] : out.lost[l]);
            out.providers.emplace(rel, std::move(ls));
        }
        return true;
    }
} // namespace launcher
