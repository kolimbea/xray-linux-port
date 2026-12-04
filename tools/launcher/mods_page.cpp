#include "mods_page.h"

#include "imgui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <map>

namespace launcher
{
    namespace
    {
        const char *t(const char *key)
        {
            static const std::map<std::string, std::pair<const char *, const char *>> s = {
                {"no_gamma", {"Choose the GAMMA folder in Settings first.", "Сначала выберите папку GAMMA в настройках."}},
                {"profile", {"Profile", "Профиль"}},
                {"new", {"New", "Новый"}},
                {"copy", {"Copy", "Копия"}},
                {"rename", {"Rename", "Переименовать"}},
                {"remove", {"Remove", "Удалить"}},
                {"search", {"Search", "Поиск"}},
                {"all", {"All", "Все"}},
                {"enabled", {"Enabled", "Включённые"}},
                {"disabled", {"Disabled", "Выключенные"}},
                {"restore", {"Restore backup", "Восстановить копию"}},
                {"no_backups", {"no backups yet", "копий пока нет"}},
                {"mod", {"Mod", "Мод"}},
                {"priority", {"Priority", "Приоритет"}},
                {"version", {"Version", "Версия"}},
                {"missing", {"folder missing", "нет папки"}},
                {"enable_sel", {"Enable selected", "Включить выбранные"}},
                {"disable_sel", {"Disable selected", "Выключить выбранные"}},
                {"to_top", {"Move to the lowest priority", "В начало (низший приоритет)"}},
                {"to_bottom", {"Move to the highest priority", "В конец (высший приоритет)"}},
                {"open_folder", {"Open folder", "Открыть папку"}},
                {"enable_group", {"Enable all in this separator", "Включить все в разделе"}},
                {"disable_group", {"Disable all in this separator", "Выключить все в разделе"}},
                {"collapse_all", {"Collapse all", "Свернуть все"}},
                {"expand_all", {"Expand all", "Развернуть все"}},
                {"name", {"Profile name", "Имя профиля"}},
                {"ok", {"OK", "OK"}},
                {"cancel", {"Cancel", "Отмена"}},
                {"confirm_remove", {"Remove this profile? It is moved to the launcher's trash folder.",
                                    "Удалить профиль? Он будет перенесён в корзину лаунчера."}},
                {"summary", {"%zu mods, %zu enabled", "модов: %zu, включено: %zu"}},
                {"drag_hint", {"Drag rows to change the order; lower rows win. Ctrl/Shift-click selects several.",
                               "Перетаскивайте строки, чтобы менять порядок; нижние побеждают. Ctrl/Shift-клик — несколько."}},
                {"native", {"Native game only (mods.txt)", "Только для нативной игры (mods.txt)"}},
                {"native_none", {"No changes: the native game uses the MO2 list as it is.",
                                 "Изменений нет: нативная игра использует список MO2 как есть."}},
                {"replaced_by", {"replaced by", "заменён на"}},
                {"disabled_native", {"left out", "исключён"}},
                {"top", {"above every mod", "поверх всех модов"}},
                {"drop", {"Anomaly's loose gamedata left out except configs/", "свободная gamedata Anomaly исключена, кроме configs/"}},
                {"saved", {"saved", "сохранено"}},
            };
            const auto it = s.find(key);
            return it == s.end() ? key : (ui_russian() ? it->second.second : it->second.first);
        }

        const ImVec4 kSepColor(0.82f, 0.62f, 0.30f, 1.f), kMissing(0.95f, 0.45f, 0.35f, 1.f), kNative(0.45f, 0.75f, 0.95f, 1.f);

        std::string lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(tolower(c)); });
            return s;
        }
    } // namespace

    void ModsPage::load(const Config &cfg, bool force)
    {
        if (!force && loaded_dir == cfg.mo2_dir && loaded_profile == cfg.profile)
            return;
        loaded_dir = cfg.mo2_dir;
        loaded_profile = cfg.profile;
        error.clear();
        profile = {};
        selected.clear();
        versions.clear();
        if (cfg.mo2_dir.empty())
            return;
        if (!instance.open(cfg.mo2_dir, error))
            return;
        if (!profile.load(instance, cfg.profile, error))
            return;
        // mods installed meanwhile (by stalker-gamma-cli or by hand) are listed disabled, as MO2 does on
        // start; written with the player's next change only (opening the page changes no file)
        if (const size_t added = profile.add_new_mods(instance))
            notice = std::to_string(added) + (ui_russian() ? " новых модов добавлено выключенными" : " new mods added, disabled");
        selected.assign(profile.list.entries.size(), 0);
        versions.assign(profile.list.entries.size(), {});
        for (size_t i = 0; i < profile.list.entries.size(); ++i)
        {
            mo2::QtIni meta;
            std::string ignored;
            if (meta.load(instance.mods_dir() / profile.list.entries[i].name / "meta.ini", ignored))
                versions[i] = meta.get("General", "version");
        }
    }

    void ModsPage::commit()
    {
        if (!profile.dirty)
            return;
        std::string err;
        if (!profile.save(err))
            error = err;
    }

    void ModsPage::draw(Config &cfg, bool busy, float scale)
    {
        if (cfg.mo2_dir.empty())
        {
            ImGui::TextDisabled("%s", t("no_gamma"));
            return;
        }
        load(cfg);
        auto &entries = profile.list.entries;
        // denser than the other pages: a list of ~800 rows, as in MO2
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8 * scale, 3 * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6 * scale, 5 * scale));
        struct PopStyle
        {
            ~PopStyle() { ImGui::PopStyleVar(2); }
        } pop_style;

        // ---- profile bar ----
        const auto names = instance.profiles();
        ImGui::BeginDisabled(busy);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(t("profile"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220 * scale);
        if (ImGui::BeginCombo("##profile", cfg.profile.c_str()))
        {
            for (const auto &n : names)
                if (ImGui::Selectable(n.c_str(), n == cfg.profile))
                {
                    cfg.profile = n;
                    save_config(cfg);
                }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        auto ask_name = [&](int action, const std::string &initial) {
            name_action = action;
            snprintf(name_buf, sizeof name_buf, "%s", initial.c_str());
            ImGui::OpenPopup("##profile_name");
        };
        if (ImGui::Button(t("new")))
            ask_name(1, "");
        ImGui::SameLine();
        if (ImGui::Button(t("copy")))
            ask_name(2, cfg.profile + " 2");
        ImGui::SameLine();
        if (ImGui::Button(t("rename")))
            ask_name(3, cfg.profile);
        ImGui::SameLine();
        ImGui::BeginDisabled(names.size() <= 1);
        if (ImGui::Button(t("remove")))
            ImGui::OpenPopup("##remove_profile");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(t("restore")))
            ImGui::OpenPopup("##restore");
        ImGui::EndDisabled();

        if (ImGui::BeginPopup("##profile_name"))
        {
            ImGui::SetNextItemWidth(300 * scale);
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            const bool enter = ImGui::InputText(t("name"), name_buf, sizeof name_buf, ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::Button(t("ok")) || enter)
            {
                std::string err;
                const std::string n = name_buf;
                const bool ok = name_action == 1   ? instance.create_profile(n, "", err)
                                : name_action == 2 ? instance.create_profile(n, cfg.profile, err)
                                                   : instance.rename_profile(cfg.profile, n, err);
                if (ok)
                {
                    cfg.profile = n;
                    save_config(cfg);
                    error.clear();
                    load(cfg, true);
                }
                else
                    error = err;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopup("##remove_profile"))
        {
            ImGui::TextUnformatted(t("confirm_remove"));
            ImGui::TextDisabled("%s", cfg.profile.c_str());
            if (ImGui::Button(t("remove")))
            {
                std::string err;
                if (instance.remove_profile(cfg.profile, data_dir() / "trash" / "profiles", err))
                {
                    const auto left = instance.profiles();
                    cfg.profile = left.empty() ? std::string() : left.front();
                    save_config(cfg);
                    load(cfg, true);
                }
                else
                    error = err;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopup("##restore"))
        {
            const auto b = profile.backups();
            if (b.empty())
                ImGui::TextDisabled("%s", t("no_backups"));
            for (const auto &f : b)
            {
                // modlist.txt.yyyy_MM_dd_hh_mm_ss -> yyyy-MM-dd hh:mm:ss
                std::string d = f.filename().string().substr(12);
                if (d.size() == 19)
                    d[4] = d[7] = '-', d[10] = ' ', d[13] = d[16] = ':';
                if (ImGui::Selectable(d.c_str()))
                {
                    std::string err;
                    if (profile.restore(f, err))
                        load(cfg, true);
                    else
                        error = err;
                }
            }
            ImGui::EndPopup();
        }

        if (!error.empty())
            ImGui::TextColored(kMissing, "%s", error.c_str());
        if (!profile.dir.empty() && entries.empty() && error.empty())
            return;

        // ---- search and filter ----
        ImGui::SetNextItemWidth(300 * scale);
        ImGui::InputTextWithHint("##search", t("search"), search, sizeof search);
        ImGui::SameLine();
        ImGui::RadioButton(t("all"), &filter, 0);
        ImGui::SameLine();
        ImGui::RadioButton(t("enabled"), &filter, 1);
        ImGui::SameLine();
        ImGui::RadioButton(t("disabled"), &filter, 2);
        ImGui::SameLine();
        if (ImGui::SmallButton(t("collapse_all")))
            for (const auto &e : entries)
                if (e.separator())
                    collapsed.insert(e.name);
        ImGui::SameLine();
        if (ImGui::SmallButton(t("expand_all")))
            collapsed.clear();
        size_t n_mods = 0, n_on = 0;
        for (const auto &e : entries)
            if (!e.separator())
                ++n_mods, n_on += e.enabled();
        ImGui::TextDisabled(t("summary"), n_mods, n_on);
        ImGui::SetItemTooltip("%s", t("drag_hint"));
        if (!notice.empty())
            ImGui::TextColored(kNative, "%s", notice.c_str());

        const std::string needle = lower(search);
        const bool searching = !needle.empty() || filter != 0;
        std::vector<size_t> sel_rows;
        for (size_t i = 0; i < entries.size(); ++i)
            if (selected[i])
                sel_rows.push_back(i);

        // rows of a separator: from it to the next separator
        auto group_of = [&](size_t sep) {
            std::vector<size_t> rows;
            for (size_t j = sep + 1; j < entries.size() && !entries[j].separator(); ++j)
                rows.push_back(j);
            return rows;
        };
        bool changed = false;
        long move_before = -1; // a drop: move the selection before this row

        // the native layer takes the bottom part of the page
        LocalMods local;
        std::string local_error;
        const bool have_local = read_local_mods(local, local_error);
        const size_t local_lines = local.replace.size() + local.disable.size() + local.top.size() + (local.drop_anomaly_gamedata ? 1 : 0);
        const float native_h = ImGui::GetFrameHeightWithSpacing() * float(std::min<size_t>(local_lines, 6) + 2);

        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        if (ImGui::BeginTable("##mods", 4, tf, ImVec2(0, -native_h)))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 28 * scale);
            ImGui::TableSetupColumn(t("mod"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(t("version"), ImGuiTableColumnFlags_WidthFixed, 170 * scale);
            ImGui::TableSetupColumn(t("priority"), ImGuiTableColumnFlags_WidthFixed, 70 * scale);
            ImGui::TableHeadersRow();
            bool in_collapsed = false;
            for (size_t i = 0; i < entries.size(); ++i)
            {
                const auto &e = entries[i];
                if (e.separator())
                    in_collapsed = !searching && collapsed.count(e.name);
                else if (in_collapsed)
                    continue;
                if (searching && !e.separator())
                {
                    if (!needle.empty() && lower(e.name).find(needle) == std::string::npos)
                        continue;
                    if ((filter == 1 && !e.enabled()) || (filter == 2 && e.enabled()))
                        continue;
                }
                if (searching && e.separator())
                    continue; // a flat list while searching
                ImGui::PushID(int(i));
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (e.separator())
                {
                    const bool folded = collapsed.count(e.name);
                    if (ImGui::ArrowButton("##fold", folded ? ImGuiDir_Right : ImGuiDir_Down))
                        folded ? (void)collapsed.erase(e.name) : (void)collapsed.insert(e.name);
                }
                else
                {
                    bool on = e.enabled();
                    ImGui::BeginDisabled(busy || e.state == '*');
                    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.27f, 0.26f, 0.23f, 1.f)); // an empty box stays visible
                    const bool clicked = ImGui::Checkbox("##on", &on);
                    ImGui::PopStyleColor();
                    if (clicked)
                    {
                        // toggling a selected row toggles the whole selection, as in MO2
                        if (selected[i])
                            for (size_t r : sel_rows)
                                profile.set_enabled(r, on);
                        else
                            profile.set_enabled(i, on);
                        changed = true;
                    }
                    ImGui::EndDisabled();
                }
                ImGui::TableSetColumnIndex(1);
                if (e.separator())
                    ImGui::PushStyleColor(ImGuiCol_Text, kSepColor);
                else if (profile.missing[i])
                    ImGui::PushStyleColor(ImGuiCol_Text, kMissing);
                else if (!e.enabled())
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                const std::string label = e.separator()           ? "— " + e.display() + " —"
                                          : profile.missing[i] ? e.name + "  (" + t("missing") + ")"
                                                               : e.name;
                if (ImGui::Selectable(label.c_str(), selected[i] != 0, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap))
                {
                    const ImGuiIO &io = ImGui::GetIO();
                    if (io.KeyShift && anchor >= 0)
                    {
                        if (!io.KeyCtrl)
                            std::fill(selected.begin(), selected.end(), 0);
                        for (size_t j = size_t(std::min<long>(anchor, long(i))); j <= size_t(std::max<long>(anchor, long(i))); ++j)
                            selected[j] = 1;
                    }
                    else if (io.KeyCtrl)
                        selected[i] = !selected[i], anchor = long(i);
                    else
                    {
                        std::fill(selected.begin(), selected.end(), 0);
                        selected[i] = 1;
                        anchor = long(i);
                    }
                }
                ImGui::PopStyleColor(e.separator() || profile.missing[i] || !e.enabled() ? 1 : 0);
                if (!busy && e.state != '*' && ImGui::BeginDragDropSource())
                {
                    if (!selected[i])
                    {
                        std::fill(selected.begin(), selected.end(), 0);
                        selected[i] = 1;
                        anchor = long(i);
                    }
                    ImGui::SetDragDropPayload("MO2_ROWS", nullptr, 0);
                    size_t count = 0;
                    for (char s : selected)
                        count += s;
                    ImGui::Text("%s%s", e.display().c_str(), count > 1 ? (" +" + std::to_string(count - 1)).c_str() : "");
                    ImGui::EndDragDropSource();
                }
                if (!busy && ImGui::BeginDragDropTarget())
                {
                    if (ImGui::AcceptDragDropPayload("MO2_ROWS"))
                        move_before = long(i);
                    ImGui::EndDragDropTarget();
                }
                if (ImGui::BeginPopupContextItem("##row"))
                {
                    if (!selected[i])
                    {
                        std::fill(selected.begin(), selected.end(), 0);
                        selected[i] = 1;
                        anchor = long(i);
                        sel_rows = {i};
                    }
                    ImGui::BeginDisabled(busy);
                    if (e.separator())
                    {
                        if (ImGui::MenuItem(t("enable_group")))
                            for (size_t r : group_of(i))
                                profile.set_enabled(r, true), changed = true;
                        if (ImGui::MenuItem(t("disable_group")))
                            for (size_t r : group_of(i))
                                profile.set_enabled(r, false), changed = true;
                    }
                    if (ImGui::MenuItem(t("enable_sel")))
                        for (size_t r : sel_rows)
                            profile.set_enabled(r, true), changed = true;
                    if (ImGui::MenuItem(t("disable_sel")))
                        for (size_t r : sel_rows)
                            profile.set_enabled(r, false), changed = true;
                    if (ImGui::MenuItem(t("to_top")))
                        move_before = 0;
                    if (ImGui::MenuItem(t("to_bottom")))
                        move_before = long(entries.size());
                    ImGui::EndDisabled();
                    if (!e.separator() && e.state != '*' && ImGui::MenuItem(t("open_folder")))
                        SDL_OpenURL(("file://" + (instance.mods_dir() / e.name).string()).c_str());
                    ImGui::EndPopup();
                }
                ImGui::TableSetColumnIndex(2);
                if (!e.separator() && i < versions.size())
                    ImGui::TextDisabled("%s", versions[i].c_str());
                ImGui::TableSetColumnIndex(3);
                if (!e.separator())
                    ImGui::TextDisabled("%zu", i);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        if (move_before >= 0)
        {
            std::vector<size_t> rows;
            for (size_t j = 0; j < entries.size(); ++j)
                if (selected[j])
                    rows.push_back(j);
            // a separator takes its folded mods along
            std::vector<size_t> with_groups = rows;
            for (size_t r : rows)
                if (entries[r].separator() && collapsed.count(entries[r].name))
                    for (size_t g : group_of(r))
                        with_groups.push_back(g);
            std::map<std::string, std::string> ver_by_name;
            for (size_t j = 0; j < entries.size(); ++j)
                ver_by_name[entries[j].name] = versions[j];
            const auto now = profile.move(with_groups, size_t(move_before));
            std::fill(selected.begin(), selected.end(), 0);
            for (size_t r : now) // the moved rows stay selected
                selected[r] = 1;
            for (size_t j = 0; j < entries.size(); ++j)
                versions[j] = ver_by_name[entries[j].name];
            changed = true;
        }
        if (changed)
        {
            notice.clear();
            commit();
        }

        // ---- the native layer (mods.txt) ----
        ImGui::SeparatorText(t("native"));
        if (!have_local)
            ImGui::TextColored(kMissing, "%s", local_error.c_str());
        else if (local_lines == 0)
            ImGui::TextDisabled("%s", t("native_none"));
        else
        {
            ImGui::BeginChild("##native", ImVec2(0, 0));
            for (const auto &[m, p] : local.replace)
                ImGui::TextColored(kNative, "%s  →  %s %s", m.c_str(), t("replaced_by"), p.filename().c_str());
            for (const auto &m : local.disable)
                ImGui::TextColored(kNative, "%s  —  %s", m.c_str(), t("disabled_native"));
            for (const auto &p : local.top)
                ImGui::TextColored(kNative, "%s  —  %s", p.filename().c_str(), t("top"));
            if (local.drop_anomaly_gamedata)
                ImGui::TextColored(kNative, "%s", t("drop"));
            ImGui::EndChild();
        }
    }
} // namespace launcher
