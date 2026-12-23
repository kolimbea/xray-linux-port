#include "mods_page.h"
#include "ui.h"

#include "imgui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

namespace launcher
{
    namespace
    {
        const char *t(const char *key)
        {
            static const std::map<std::string, std::pair<const char *, const char *>> s = {
                {"no_gamma", {"Choose the GAMMA folder in Settings first.", "Сначала выберите папку GAMMA в настройках."}},
                {"lists_changed", {"The mod lists in MO2 changed after the launcher made its copy (a GAMMA update?).",
                                   "Списки модов в MO2 изменились после того, как лаунчер сделал свою копию (обновление GAMMA?)."}},
                {"take_lists", {"Take MO2's lists", "Взять списки из MO2"}},
                {"take_lists_tip", {"The launcher's lists are replaced by MO2's (the old ones go to the launcher's trash). Your MO2 is not changed.",
                                    "Списки лаунчера заменяются списками MO2 (старые уходят в корзину лаунчера). Ваш MO2 не меняется."}},
                {"keep_lists", {"Keep the launcher's", "Оставить свои"}},
                {"profile", {"Profile", "Профиль"}},
                {"profile_menu", {"Profile: new, copy, rename, remove, restore", "Профиль: новый, копия, имя, удаление, восстановление"}},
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
                {"refresh", {"Refresh", "Обновить"}},
                {"refresh_tip", {"Read the mods' files again (after changing them outside the launcher)",
                                 "Перечитать файлы модов (если они менялись вне лаунчера)"}},
                {"conflicts", {"Conflicts", "Конфликты"}},
                {"data", {"Data", "Данные"}},
                {"indexing", {"Reading the mods' files", "Чтение файлов модов"}},
                {"pick_mod", {"Select one mod to see what it overwrites and what overwrites it.",
                              "Выберите один мод, чтобы увидеть, что он перезаписывает и что перезаписывает его."}},
                {"not_used", {"This mod is not in the game (disabled), so it conflicts with nothing.",
                              "Этот мод не в игре (выключен), конфликтов нет."}},
                {"conflict_summary", {"%u files: wins %zu, loses %zu, no conflict %zu", "файлов: %u; побеждает %zu, проигрывает %zu, без конфликта %zu"}},
                {"file", {"File", "Файл"}},
                {"wins_over", {"wins over", "поверх"}},
                {"loses_to", {"loses to", "под"}},
                {"from", {"From", "Откуда"}},
                {"only_conflicts", {"Only conflicts", "Только конфликты"}},
                {"data_summary", {"%zu of %zu files", "%zu из %zu файлов"}},
                {"flag_wins", {"Overwrites files of other mods", "Перезаписывает файлы других модов"}},
                {"flag_loses", {"Some of its files are overwritten by other mods", "Часть файлов перезаписана другими модами"}},
                {"flag_both", {"Overwrites other mods and is overwritten by others", "Перезаписывает другие моды и перезаписан другими"}},
                {"flag_redundant", {"Every file is overwritten by other mods: the mod changes nothing",
                                    "Все файлы перезаписаны другими модами: мод ничего не меняет"}},
                {"flag_counts", {"%u files, wins %u, loses %u", "файлов %u, побеждает %u, проигрывает %u"}},
                {"install_archive", {"Install archive...", "Установить архив..."}},
                {"install_title", {"Install mod", "Установка мода"}},
                {"reinstall_title", {"Reinstall mod", "Переустановка мода"}},
                {"mod_name", {"Mod name", "Имя мода"}},
                {"data_folder", {"Folder of the archive to install", "Папка архива для установки"}},
                {"archive_top", {"(top of the archive)", "(корень архива)"}},
                {"pick_folder", {"Choose another folder", "Выбрать другую папку"}},
                {"options_hint", {"The archive has several folders with game data: tick the ones to install. They are installed "
                                  "in this order, a later folder overwrites the files of an earlier one.",
                                  "В архиве несколько папок с данными игры: отметьте нужные. Они ставятся по порядку, "
                                  "файлы следующей папки заменяют файлы предыдущей."}},
                {"none_ticked", {"Tick at least one folder.", "Отметьте хотя бы одну папку."}},
                {"no_data_hint", {"No gamedata, db or appdata folder found: choose the folder that holds the mod's files.",
                                  "Папок gamedata, db или appdata не найдено: выберите папку с файлами мода."}},
                {"no_data_in", {"This folder has no gamedata, db or appdata: the game would not see its files.",
                                "В этой папке нет gamedata, db или appdata: игра не увидит эти файлы."}},
                {"information", {"Information...", "Информация..."}},
                {"info_texts", {"Text files", "Текстовые файлы"}},
                {"info_notes", {"Notes", "Заметки"}},
                {"info_details", {"Details", "Подробности"}},
                {"no_texts", {"The mod has no text files.", "В моде нет текстовых файлов."}},
                {"comment", {"Comment (shown in the list)", "Комментарий (виден в списке)"}},
                {"save", {"Save", "Сохранить"}},
                {"close", {"Close", "Закрыть"}},
                {"url", {"Web page", "Страница"}},
                {"archive", {"Archive", "Архив"}},
                {"folder", {"Folder", "Папка"}},
                {"colour", {"Colour", "Цвет"}},
                {"no_colour", {"No colour", "Без цвета"}},
                {"create_empty", {"Create empty mod after this one...", "Создать пустой мод после этого..."}},
                {"overwrite_row", {"Overwrite", "Overwrite"}},
                {"overwrite_files", {"%zu files written by the game or tools", "файлов, записанных игрой или программами: %zu"}},
                {"from_overwrite", {"Create mod from overwrite...", "Создать мод из overwrite..."}},
                {"saves", {"Saves", "Сохранения"}},
                {"import_saves", {"Import %zu from the Windows game", "Импортировать из Windows-игры: %zu"}},
                {"imported", {"%zu saves imported", "импортировано сохранений: %zu"}},
                {"no_saves", {"The native game has no saves yet:", "У нативной игры пока нет сохранений:"}},
                {"character", {"Character", "Персонаж"}},
                {"save_name", {"Save", "Сохранение"}},
                {"date", {"Date", "Дата"}},
                {"delete_save", {"Delete", "Удалить"}},
                {"confirm_delete", {"Delete: sure?", "Удалить: точно?"}},
                {"use_fomod", {"Use the mod's installer (FOMOD)", "Использовать установщик мода (FOMOD)"}},
                {"fomod_bad", {"The mod's installer (FOMOD) cannot be read; choose the folder by hand:", "Установщик мода (FOMOD) не читается; выберите папку вручную:"}},
                {"fomod_none", {"The installer asks nothing: it installs its required files.", "Установщик ничего не спрашивает: ставит обязательные файлы."}},
                {"back", {"< Back", "< Назад"}},
                {"next", {"Next >", "Далее >"}},
                {"step_of", {"step %d of %d", "шаг %d из %d"}},
                {"t_required", {"required", "обязательно"}},
                {"t_recommended", {"recommended", "рекомендуется"}},
                {"t_notusable", {"not usable", "недоступно"}},
                {"g_one", {"choose one", "выберите один"}},
                {"g_one_or_none", {"one or none", "один или ничего"}},
                {"g_at_least_one", {"at least one", "хотя бы один"}},
                {"g_all", {"all of them", "все"}},
                {"g_any", {"any", "любые"}},
                {"exists", {"A mod with this name exists:", "Мод с таким именем уже есть:"}},
                {"replace", {"Replace (the old folder goes to the trash)", "Заменить (старая папка — в корзину)"}},
                {"merge", {"Merge (write the archive's files over it)", "Объединить (записать файлы архива поверх)"}},
                {"install", {"Install", "Установить"}},
                {"installing", {"Installing %s", "Установка %s"}},
                {"installed_ok", {"Installed: %s", "Установлен: %s"}},
                {"reinstall", {"Reinstall", "Переустановить"}},
                {"reinstall_tip", {"The archive in meta.ini (installationFile) is not in the downloads folder.",
                                   "Архива из meta.ini (installationFile) нет в папке загрузок."}},
                {"remove_mod", {"Remove mod...", "Удалить мод..."}},
                {"rename_mod", {"Rename...", "Переименовать..."}},
                {"hide_file", {"Hide the file in %s", "Скрыть файл в %s"}},
                {"hide_tip", {"MO2's hiding: renamed to .mohidden, the game no longer gets it; \"Unhide files\" in the mod's menu gives it back.",
                              "Скрытие как в MO2: файл переименовывается в .mohidden и больше не попадает в игру; «Вернуть скрытые файлы» в меню мода возвращает его."}},
                {"unhide", {"Unhide files (%zu)", "Вернуть скрытые файлы (%zu)"}},
                {"unhide_kept", {"%zu files stay hidden: a file with the plain name exists", "%zu файлов остались скрытыми: файл с обычным именем уже есть"}},
                {"rename_in_local", {"mods.txt names this mod: change it there first", "mods.txt ссылается на этот мод: сначала измените его там"}},
                {"confirm_remove_mod", {"Remove this mod? Its folder is moved to .launcher-trash in the MO2 folder.",
                                        "Удалить мод? Его папка будет перенесена в .launcher-trash в папке MO2."}},
                {"downloads", {"Downloads", "Загрузки"}},
                {"size", {"Size", "Размер"}},
                {"installed", {"installed", "установлен"}},
                {"downloads_none", {"No archives in the downloads folder:", "В папке загрузок нет архивов:"}},
                {"drop_hint", {"Drop an archive on the window to install it.", "Перетащите архив в окно, чтобы установить."}},
            };
            const auto it = s.find(key);
            return it == s.end() ? key : (ui_russian() ? it->second.second : it->second.first);
        }

        // the launcher's tokens (ui.h): separators in the accent, missing mods as failures, native-only layers neutral
        const ImVec4 kNotice = ui::kAccent, kMissing = ui::kError, kNative = ui::kSilver;

        std::string lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(tolower(c)); });
            return s;
        }

        const ImVec4 kWins = ui::kOk, kLoses = ui::kError;

        // MO2's conflict flag of a row: wins = up (green), loses = down (red), every file lost = a cross
        void draw_conflict_flag(uint32_t files, uint32_t won, uint32_t lost)
        {
            const float h = ImGui::GetTextLineHeight();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(h * 1.6f, h));
            if (won == 0 && lost == 0)
                return;
            ImDrawList *dl = ImGui::GetWindowDrawList();
            const float s = h * 0.8f, cy = p.y + h * 0.5f;
            const char *tip = nullptr;
            if (lost == files)
            {
                ui::icon(dl, ui::Icon::Cross, ImVec2(p.x + h * 0.8f, cy), s, ui::u32(kLoses));
                tip = t("flag_redundant");
            }
            else
            {
                if (won)
                    ui::icon(dl, ui::Icon::Up, ImVec2(p.x + h * 0.4f, cy), s, ui::u32(kWins));
                if (lost)
                    ui::icon(dl, ui::Icon::Down, ImVec2(p.x + h * 1.2f, cy), s, ui::u32(kLoses));
                tip = won && lost ? t("flag_both") : won ? t("flag_wins") : t("flag_loses");
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(tip);
                ImGui::TextDisabled(t("flag_counts"), files, won, lost);
                ImGui::EndTooltip();
            }
        }

    } // namespace

    ModsPage::~ModsPage()
    {
        job_cancel = true;
        if (job.joinable())
            job.join();
        if (worker.joinable())
            worker.join();
    }

    namespace
    {
        bool is_archive(const fs::path &f)
        {
            const std::string n = lower(f.filename().string());
            for (const char *e : {".zip", ".7z", ".rar", ".tar", ".tgz", ".tar.gz", ".tar.xz", ".tar.zst", ".tar.bz2"})
                if (n.size() > strlen(e) && n.compare(n.size() - strlen(e), strlen(e), e) == 0)
                    return true;
            return false;
        }

        std::string human_size(uint64_t b)
        {
            char buf[32];
            if (b >= (1ull << 30))
                snprintf(buf, sizeof buf, "%.1f GB", double(b) / double(1ull << 30));
            else if (b >= (1ull << 20))
                snprintf(buf, sizeof buf, "%.1f MB", double(b) / double(1ull << 20));
            else
                snprintf(buf, sizeof buf, "%.0f KB", double(b) / 1024.0);
            return buf;
        }
    } // namespace

    void ModsPage::offer_archive(const std::string &file)
    {
        std::lock_guard<std::mutex> g(picked_lock);
        picked.push_back(file);
    }

    void ModsPage::list_downloads()
    {
        downloads.clear();
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(instance.downloads_dir(), ec))
            if (e.is_regular_file(ec) && is_archive(e.path()))
                downloads.push_back({e.path(), uint64_t(e.file_size(ec)), e.last_write_time(ec)});
        std::sort(downloads.begin(), downloads.end(), [](const Download &a, const Download &b) { return a.time > b.time; });
    }

    void ModsPage::open_install(const fs::path &archive, const std::string &mod_name, bool reinstall)
    {
        install = {};
        std::string err;
        if (!mo2::inspect_archive(archive, install.info, err))
        {
            error = err;
            return;
        }
        install.open = true;
        install.reinstall = reinstall;
        install.archive = archive;
        snprintf(install.name, sizeof install.name, "%s", mod_name.c_str());
        // the folders to choose from: the data folders when there are, otherwise every folder
        install.folders = install.info.roots;
        if (install.folders.empty())
        {
            install.folders.push_back("");
            for (const auto &i : install.info.items)
                if (i.dir)
                    install.folders.push_back(i.path);
        }
        install.pick_root = !install.info.root_found || install.info.has_fomod;
        if (install.info.has_fomod)
        {
            std::string xml;
            const std::string at = (install.info.fomod.empty() ? "" : install.info.fomod + "/") + "fomod/ModuleConfig.xml";
            if (archive::read_file(archive, at, xml, err) && fomod::parse(xml, install.fomod, err))
            {
                install.use_fomod = true;
                // fileDependency: the game's files as the overlay has them now
                const std::shared_ptr<const ModsIndex> ix = index;
                install.session.start(install.fomod, [ix](const std::string &p) {
                    return ix && (ix->plan.winners.count(lower(p)) || ix->plan.appdata.count(lower(p)));
                });
                if (install.fomod.module_name.size() && !reinstall && mod_name == mo2::guess_mod_name(archive))
                    snprintf(install.name, sizeof install.name, "%s", install.fomod.module_name.c_str());
            }
            else
                install.fomod_error = err;
        }
        const auto at = std::find(install.folders.begin(), install.folders.end(), install.info.root);
        install.folder = at == install.folders.end() ? 0 : int(at - install.folders.begin());
        install.folder_on.assign(install.folders.size(), 0);
        if (!install.folders.empty())
            install.folder_on[size_t(install.folder)] = 1;
    }

    void ModsPage::start_install(const Config &cfg)
    {
        (void)cfg;
        if (job_busy)
            return;
        if (job.joinable())
            job.join();
        job_mod = install.name;
        std::error_code ec;
        job_new = !fs::exists(instance.mods_dir() / job_mod, ec);
        job_cancel = false;
        job_progress = 0.f;
        job_busy = true;
        const fs::path archive = install.archive;
        std::string root = install.folders.empty() ? "" : install.folders[size_t(install.folder)];
        const auto how = mo2::IfExists(install.if_exists);
        const mo2::Instance in = instance;
        const std::string name = job_mod;
        bool use_fomod = install.use_fomod;
        std::vector<fomod::FileOp> ops = use_fomod ? install.session.files() : std::vector<fomod::FileOp>{};
        std::string base = install.info.fomod;
        if (!use_fomod && multi_folder())
        {
            // the ticked folders as FOMOD folder copies into the mod's top, in list order
            std::vector<std::string> on;
            for (size_t i = 0; i < install.folders.size(); ++i)
                if (install.folder_on[i])
                    on.push_back(install.folders[i]);
            if (on.size() == 1)
                root = on[0];
            else
            {
                use_fomod = true;
                base.clear();
                for (const std::string &f : on)
                {
                    fomod::FileOp op;
                    op.source = f;
                    op.folder = true;
                    ops.push_back(op);
                }
            }
        }
        job = std::thread([this, in, archive, root, name, how, use_fomod, ops, base] {
            std::string err;
            const auto progress = [this](uint64_t d, uint64_t t) {
                job_progress = t ? float(double(d) / double(t)) : 0.f;
                return !job_cancel;
            };
            const bool ok = use_fomod ? mo2::install_fomod(in, archive, base, ops, name, how, err, progress)
                                      : mo2::install_mod(in, archive, root, name, how, err, progress);
            job_ok = ok;
            job_error = err;
            job_busy = false; // publishes job_ok and job_error
        });
    }

    void ModsPage::files_changed(Config &cfg)
    {
        if (cfg.overlay_stamp.empty())
            return;
        cfg.overlay_stamp.clear();
        save_config(cfg);
    }

    void ModsPage::poll_job(Config &cfg)
    {
        if (job_busy || !job.joinable())
            return;
        job.join();
        stale_scans.push_back(job_mod);
        if (!job_ok)
        {
            error = job_error;
            return;
        }
        if (!job_new) // replaced or merged: the game's links may point at files that are gone
            files_changed(cfg);
        // a new mod: listed (disabled, highest priority, by load) and enabled, the player installed it to use it
        load(cfg, true);
        if (job_new)
            if (const long i = profile.find(job_mod); i >= 0)
            {
                profile.set_enabled(size_t(i), true);
                commit(cfg);
            }
        char buf[512];
        snprintf(buf, sizeof buf, t("installed_ok"), job_mod.c_str());
        notice = buf;
    }

    void ModsPage::request_index(const Config &cfg)
    {
        if (worker_busy)
        {
            index_again = true;
            return;
        }
        if (worker.joinable())
            worker.join();
        for (const auto &m : stale_scans) // installed or removed meanwhile: scanned again
            scan_cache.erase((instance.mods_dir() / m).string());
        stale_scans.clear();
        index_again = false;
        worker_progress = 0.f;
        worker_busy = true;
        worker = std::thread([this, cfg] {
            auto out = std::make_shared<ModsIndex>();
            std::string err;
            const bool ok = make_mods_index(cfg, *out, err, &scan_cache, [this](float f) { worker_progress = f; });
            worker_out = ok ? std::move(out) : nullptr;
            worker_error = err;
            worker_busy = false; // publishes worker_out and worker_error
        });
    }

    void ModsPage::poll_index(const Config &cfg)
    {
        if (worker_busy || !worker.joinable())
            return;
        worker.join();
        if (worker_out)
        {
            index = std::move(worker_out);
            ++index_gen;
            index_error.clear();
        }
        else
            index_error = worker_error;
        worker_out = nullptr;
        if (index_again)
            request_index(cfg);
    }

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
        installed_from.clear();
        colors.clear();
        comments.clear();
        if (cfg.mo2_dir.empty())
            return;
        // the launcher's copy of the instance; the player's MO2 instance is only read
        if (!prepare_mo2(cfg, &lists_changed, error) || !instance.open(mo2_copy_dir(), error))
            return;
        if (!profile.load(instance, cfg.profile, error))
            return;
        // mods installed meanwhile (by stalker-gamma-cli or by hand) are listed disabled, as MO2 does on
        // start; written with the player's next change only (opening the page changes no file)
        if (const size_t added = profile.add_new_mods(instance))
            notice = std::to_string(added) + (ui_russian() ? " новых модов добавлено выключенными" : " new mods added, disabled");
        request_index(cfg);
        selected.assign(profile.list.entries.size(), 0);
        versions.assign(profile.list.entries.size(), {});
        colors.assign(profile.list.entries.size(), -1);
        comments.assign(profile.list.entries.size(), {});
        overwrite_files = 0;
        {
            std::error_code ec;
            for (auto it = fs::recursive_directory_iterator(instance.overwrite_dir(), ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
                overwrite_files += it->is_regular_file(ec);
        }
        for (size_t i = 0; i < profile.list.entries.size(); ++i)
        {
            mo2::QtIni meta;
            std::string ignored;
            if (meta.load(instance.mods_dir() / profile.list.entries[i].name / "meta.ini", ignored))
            {
                versions[i] = meta.get("General", "version");
                comments[i] = meta.get("General", "comments");
                uint8_t rgb[3];
                if (mo2::read_color(meta.get_raw("General", "color"), rgb))
                    colors[i] = rgb[0] << 16 | rgb[1] << 8 | rgb[2];
                const std::string f = meta.get("General", "installationFile");
                if (!f.empty())
                    installed_from.insert(f.substr(f.find_last_of("/\\") == std::string::npos ? 0 : f.find_last_of("/\\") + 1));
            }
        }
        list_downloads();
    }

    void ModsPage::commit(const Config &cfg)
    {
        if (!profile.dirty)
            return;
        std::string err;
        if (!profile.save(err))
            error = err;
        else
            request_index(cfg);
    }

    void ModsPage::draw(Config &cfg, bool busy, float scale)
    {
        if (cfg.mo2_dir.empty())
        {
            ImGui::TextDisabled("%s", t("no_gamma"));
            return;
        }
        load(cfg);
        poll_job(cfg);
        poll_index(cfg);
        busy = busy || job_busy;
        {
            std::lock_guard<std::mutex> g(picked_lock);
            if (!picked.empty() && !install.open && !job_busy)
            {
                const fs::path a = picked.front();
                picked.erase(picked.begin());
                open_install(a, mo2::guess_mod_name(a), false);
            }
        }
        auto &entries = profile.list.entries;
        // denser than the other pages: a list of ~800 rows, as in MO2
        const float bar = 38 * scale; // the height of the toolbar's controls
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8 * scale, 4 * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * scale, 6 * scale));
        struct PopStyle
        {
            ~PopStyle() { ImGui::PopStyleVar(2); }
        } pop_style;

        // ---- profile bar ----
        const auto names = instance.profiles();
        ImGui::BeginDisabled(busy);
        const auto tall = [bar] { ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x * 1.5f, (bar - ImGui::GetFontSize()) / 2)); };
        ImGui::SetNextItemWidth(260 * scale);
        tall();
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
        ImGui::PopStyleVar();
        ImGui::SetItemTooltip("%s", t("profile"));
        ImGui::SameLine();
        const char *next = nullptr; // opened from here: a popup belongs to the window that opens it
        auto ask_name = [&](int action, const std::string &initial) {
            name_action = action;
            snprintf(name_buf, sizeof name_buf, "%s", initial.c_str());
            next = "##profile_name";
        };
        if (ui::button("##profile_menu", ui::Kind::Secondary, ImVec2(bar, bar), t("profile_menu"), ui::Icon::More))
            ImGui::OpenPopup("##profile_actions");
        if (ImGui::BeginPopup("##profile_actions"))
        {
            if (ImGui::MenuItem(t("new")))
                ask_name(1, "");
            if (ImGui::MenuItem(t("copy")))
                ask_name(2, cfg.profile + " 2");
            if (ImGui::MenuItem(t("rename")))
                ask_name(3, cfg.profile);
            if (ImGui::MenuItem(t("restore")))
                next = "##restore";
            ImGui::Separator();
            if (ImGui::MenuItem(t("remove"), nullptr, false, names.size() > 1))
                next = "##remove_profile";
            ImGui::EndPopup();
        }
        if (next)
            ImGui::OpenPopup(next);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(worker_busy); // the worker uses the scan cache
        if (ui::button("##refresh", ui::Kind::Secondary, ImVec2(bar, bar), t("refresh_tip"), ui::Icon::Refresh))
        {
            scan_cache.clear();
            load(cfg, true);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(busy);
        if (ui::button(t("install_archive"), ui::Kind::Secondary, ImVec2(0, bar), t("drop_hint"), ui::Icon::Add))
        {
            static const SDL_DialogFileFilter filters[] = {{"Archives", "zip;7z;rar;tar;tgz;gz;xz;zst;bz2"}};
            const std::string where = instance.downloads_dir().string();
            SDL_ShowOpenFileDialog(
                [](void *page, const char *const *files, int) {
                    for (; files && *files; ++files)
                        static_cast<ModsPage *>(page)->offer_archive(*files);
                },
                this, nullptr, filters, 1, where.c_str(), false);
        }
        ImGui::EndDisabled();
        if (job_busy)
        {
            char buf[512];
            snprintf(buf, sizeof buf, t("installing"), job_mod.c_str());
            ImGui::ProgressBar(job_progress, ImVec2(400 * scale, 0), buf);
            ImGui::SameLine();
            if (ImGui::SmallButton(t("cancel")))
                job_cancel = true;
        }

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
        if (lists_changed)
        {
            // a GAMMA update or a change in MO2 itself: the copy's lists are the launcher's until asked
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(kNotice, "%s", t("lists_changed"));
            ImGui::SameLine();
            ImGui::BeginDisabled(busy);
            std::string err;
            if (ImGui::SmallButton(t("take_lists")))
            {
                if (mo2::take_lists(cfg.mo2_dir, mo2_copy_dir(), err))
                {
                    files_changed(cfg);
                    load(cfg, true);
                }
                else
                    error = err;
            }
            ImGui::SetItemTooltip("%s", t("take_lists_tip"));
            ImGui::SameLine();
            if (ImGui::SmallButton(t("keep_lists")))
            {
                if (mo2::keep_lists(cfg.mo2_dir, mo2_copy_dir(), err))
                    lists_changed = false;
                else
                    error = err;
            }
            ImGui::EndDisabled();
        }
        if (!profile.dir.empty() && entries.empty() && error.empty())
            return;

        // ---- search and filter ----
        ImGui::SetNextItemWidth(260 * scale);
        tall();
        ImGui::InputTextWithHint("##search", t("search"), search, sizeof search);
        ImGui::PopStyleVar();
        ImGui::SameLine();
        ui::segmented("##filter", filter, {t("all"), t("enabled"), t("disabled")}, bar);
        ImGui::SameLine();
        if (ui::button("##fold_all", ui::Kind::Secondary, ImVec2(bar, bar), t("collapse_all"), ui::Icon::Fold))
            for (const auto &e : entries)
                if (e.separator())
                    collapsed.insert(e.name);
        ImGui::SameLine();
        if (ui::button("##unfold_all", ui::Kind::Secondary, ImVec2(bar, bar), t("expand_all"), ui::Icon::Unfold))
            collapsed.clear();
        size_t n_mods = 0, n_on = 0;
        for (const auto &e : entries)
            if (!e.separator())
                ++n_mods, n_on += e.enabled();
        ImGui::SameLine(0, 16 * scale);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (bar - ImGui::GetTextLineHeight()) / 2);
        ImGui::TextColored(ui::kText2, t("summary"), n_mods, n_on);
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
        // folded to its header unless opened: the list needs the height (native_open is last frame's state)
        const float native_h = ImGui::GetFrameHeightWithSpacing() *
                               (native_open ? float(std::max<size_t>(std::min<size_t>(local_lines, 6), 1) + 1.5f) : 1.2f);

        // the conflicts of the one selected mod, for the pane and to tint the rows it beats or loses to
        std::string sel_mod;
        if (sel_rows.size() == 1 && !entries[sel_rows[0]].separator())
            sel_mod = entries[sel_rows[0]].name;
        if (index && (conflict_view.gen != index_gen || conflict_view.mod != sel_mod))
        {
            conflict_view = {};
            conflict_view.gen = index_gen;
            conflict_view.mod = sel_mod;
            const auto li = index->layer_of.find(sel_mod);
            if (!sel_mod.empty() && li != index->layer_of.end())
                for (const auto &f : *index->plan.files[li->second])
                {
                    const auto pr = index->providers.find(f.first);
                    if (pr == index->providers.end())
                    {
                        ++conflict_view.clean;
                        continue;
                    }
                    const auto &w = f.first.rfind("appdata/", 0) == 0 ? index->plan.appdata : index->plan.winners;
                    const auto win = w.find(f.first);
                    const uint32_t winner = win == w.end() ? pr->second.back() : win->second.layer;
                    if (winner == li->second)
                    {
                        std::string others;
                        for (uint32_t l : pr->second)
                            if (l != winner)
                            {
                                const std::string m = layer_mod(index->plan.layers[l].name);
                                others += (others.empty() ? "" : ", ") + m;
                                conflict_view.beats.insert(m);
                            }
                        conflict_view.wins.push_back({f.first, others});
                    }
                    else
                    {
                        const std::string m = layer_mod(index->plan.layers[winner].name);
                        conflict_view.loses.push_back({f.first, m});
                        conflict_view.beaten_by.insert(m);
                    }
                }
        }

        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        ImGui::BeginChild("##left", ImVec2(ImGui::GetContentRegionAvail().x * 0.57f, -native_h));
        if (ImGui::BeginTable("##mods", 5, tf))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 28 * scale);
            ImGui::TableSetupColumn(t("mod"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetTextLineHeight() * 1.6f);
            // the names need the room more in a small window
            ImGui::TableSetupColumn(t("version"), ImGuiTableColumnFlags_WidthFixed | (ImGui::GetWindowWidth() < 500 * scale ? ImGuiTableColumnFlags_Disabled : 0), 96 * scale);
            ImGui::TableSetupColumn(t("priority"), ImGuiTableColumnFlags_WidthFixed, 84 * scale);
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
                if (i < colors.size() && colors[i] >= 0)
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(colors[i] >> 16, (colors[i] >> 8) & 255, colors[i] & 255, 60));
                if (conflict_view.beats.count(e.name))
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, IM_COL32(70, 140, 60, 70));
                else if (conflict_view.beaten_by.count(e.name))
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, IM_COL32(170, 60, 50, 70));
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
                    ImGui::PushStyleColor(ImGuiCol_FrameBg, ui::kHover); // an empty box stays visible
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
                    ImGui::PushStyleColor(ImGuiCol_Text, ui::kText), ImGui::PushFont(ui::font(ui::Font::Strong));
                else if (profile.missing[i])
                    ImGui::PushStyleColor(ImGuiCol_Text, kMissing);
                else if (!e.enabled())
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                const std::string label = e.separator()           ? e.display()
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
                if (e.separator())
                    ImGui::PopFont();
                ImGui::PopStyleColor(e.separator() || profile.missing[i] || !e.enabled() ? 1 : 0);
                if (!e.separator() && !profile.missing[i] && e.state != '*' && ImGui::IsItemHovered() &&
                    ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    open_info(e.name);
                if (i < comments.size() && !comments[i].empty())
                    ImGui::SetItemTooltip("%s", comments[i].c_str());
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
                    if (!e.separator() && e.state != '*' && !profile.missing[i] && ImGui::MenuItem(t("information")))
                        open_info(e.name);
                    if (e.state != '*' && !profile.missing[i] && ImGui::BeginMenu(t("colour")))
                    {
                        static const uint8_t palette[][3] = {{200, 60, 50},  {220, 140, 40}, {210, 200, 60}, {80, 170, 70},
                                                             {60, 160, 170}, {70, 110, 210}, {150, 90, 200}, {200, 90, 150}};
                        for (const auto &c : palette)
                        {
                            ImGui::PushID(&c);
                            if (ImGui::ColorButton("##c", ImVec4(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, 1.f), ImGuiColorEditFlags_NoTooltip,
                                                   ImVec2(22 * scale, 22 * scale)))
                                for (size_t r : sel_rows)
                                    set_color(r, c);
                            ImGui::PopID();
                            ImGui::SameLine();
                        }
                        ImGui::NewLine();
                        if (ImGui::MenuItem(t("no_colour")))
                            for (size_t r : sel_rows)
                                set_color(r, nullptr);
                        ImGui::EndMenu();
                    }
                    if (e.state != '*' && !profile.missing[i])
                    {
                        ImGui::Separator();
                        ImGui::BeginDisabled(busy);
                        if (ImGui::MenuItem(t("create_empty")))
                            new_mod_action = 1, new_mod_at = long(i), new_mod_name[0] = 0;
                        if (!e.separator())
                        {
                            const fs::path from = mo2::installation_archive(instance, e.name);
                            ImGui::BeginDisabled(from.empty());
                            if (ImGui::MenuItem(t("reinstall")))
                                open_install(from, e.name, true);
                            ImGui::EndDisabled();
                            if (from.empty())
                                ImGui::SetItemTooltip("%s", t("reinstall_tip"));
                        }
                        if (!e.separator())
                        {
                            if (ImGui::IsWindowAppearing())
                                hidden_count = mo2::hidden_files(instance.mods_dir() / e.name).size();
                            char unhide_label[96];
                            snprintf(unhide_label, sizeof unhide_label, t("unhide"), hidden_count);
                            if (hidden_count && ImGui::MenuItem(unhide_label))
                            {
                                size_t restored = 0, kept = 0;
                                std::string err;
                                if (!mo2::unhide_all(instance.mods_dir() / e.name, restored, kept, err))
                                    error = err;
                                else if (kept)
                                {
                                    snprintf(unhide_label, sizeof unhide_label, t("unhide_kept"), kept);
                                    notice = unhide_label;
                                }
                                stale_scans.push_back(e.name);
                                files_changed(cfg);
                                request_index(cfg);
                            }
                        }
                        if (ImGui::MenuItem(t("rename_mod")))
                        {
                            rename_from = e.name;
                            snprintf(rename_buf, sizeof rename_buf, "%s", e.display().c_str());
                        }
                        if (ImGui::MenuItem(t("remove_mod")))
                            remove_mod = e.name;
                        ImGui::EndDisabled();
                    }
                    ImGui::EndPopup();
                }
                ImGui::TableSetColumnIndex(2);
                if (index && !e.separator())
                    if (const auto l = index->layer_of.find(e.name); l != index->layer_of.end())
                    {
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y); // level with the names
                        draw_conflict_flag(index->files[l->second], index->won[l->second], index->lost[l->second]);
                    }
                ImGui::TableSetColumnIndex(3);
                if (!e.separator() && i < versions.size())
                    ImGui::TextDisabled("%s", versions[i].c_str());
                ImGui::TableSetColumnIndex(4);
                if (!e.separator())
                    ImGui::TextDisabled("%zu", i);
                ImGui::PopID();
            }
            if (!searching) // MO2's last row: what the game and tools wrote, above every mod
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(1);
                ImGui::PushStyleColor(ImGuiCol_Text, overwrite_files ? kNotice : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::Selectable(t("overwrite_row"), false, ImGuiSelectableFlags_SpanAllColumns);
                ImGui::PopStyleColor();
                ImGui::SetItemTooltip(t("overwrite_files"), overwrite_files);
                if (ImGui::BeginPopupContextItem("##overwrite"))
                {
                    ImGui::BeginDisabled(busy || overwrite_files == 0);
                    if (ImGui::MenuItem(t("from_overwrite")))
                        new_mod_action = 2, new_mod_name[0] = 0;
                    ImGui::EndDisabled();
                    if (ImGui::MenuItem(t("open_folder")))
                        SDL_OpenURL(("file://" + instance.overwrite_dir().string()).c_str());
                    ImGui::EndPopup();
                }
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##right", ImVec2(0, -native_h));
        if (ImGui::BeginTabBar("##tabs"))
        {
            if (ImGui::BeginTabItem(t("conflicts")))
            {
                draw_conflicts(busy, scale);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(t("data")))
            {
                draw_data(busy, scale);
                ImGui::EndTabItem();
            }
            if (!hidden_in.empty())
            {
                files_changed(cfg);
                stale_scans.push_back(hidden_in);
                hidden_in.clear();
                request_index(cfg);
            }
            if (ImGui::BeginTabItem(t("saves")))
            {
                draw_saves(cfg, scale);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(t("downloads")))
            {
                ImGui::BeginDisabled(busy);
                draw_downloads(scale);
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndChild();

        draw_install_dialog(cfg, scale);
        draw_info_dialog(scale);
        if (new_mod_action && !ImGui::IsPopupOpen("###new_mod"))
            ImGui::OpenPopup("###new_mod");
        const std::string new_title = std::string(t(new_mod_action == 2 ? "from_overwrite" : "create_empty")) + "###new_mod";
        if (ImGui::BeginPopupModal(new_title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::SetNextItemWidth(400 * scale);
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            const bool enter = ImGui::InputText(t("mod_name"), new_mod_name, sizeof new_mod_name, ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::Button(t("ok")) || enter)
            {
                std::string err;
                const std::string n = new_mod_name;
                if (mo2::create_mod(instance, n, new_mod_action == 2, err))
                {
                    const long after = new_mod_action == 1 ? new_mod_at : -1;
                    const std::string after_name = after >= 0 && size_t(after) < entries.size() ? entries[size_t(after)].name : "";
                    load(cfg, true); // lists the new mod (highest priority, disabled)
                    const long at = profile.find(n);
                    if (at >= 0)
                    {
                        profile.set_enabled(size_t(at), true);
                        if (const long a = after_name.empty() ? -1 : profile.find(after_name); a >= 0)
                            profile.move({size_t(at)}, size_t(a) + 1);
                        commit(cfg);
                        load(cfg, true);
                    }
                }
                else
                    error = err;
                new_mod_action = 0;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
                new_mod_action = 0, ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (!rename_from.empty() && !ImGui::IsPopupOpen("###rename_mod"))
            ImGui::OpenPopup("###rename_mod");
        const std::string rename_title = std::string(t("rename_mod")) + "###rename_mod";
        if (ImGui::BeginPopupModal(rename_title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::SetNextItemWidth(400 * scale);
            if (ImGui::IsWindowAppearing())
                ImGui::SetKeyboardFocusHere();
            const bool enter = ImGui::InputText(t("mod_name"), rename_buf, sizeof rename_buf, ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::Button(t("ok")) || enter)
            {
                const bool sep = mo2::Entry{rename_from, '+'}.separator();
                const std::string to = std::string(rename_buf) + (sep ? "_separator" : "");
                std::string err;
                // the native game's changes name MO2 mods: a rename would silently drop them
                if (have_local && (local.replace.count(rename_from) || local.disable.count(rename_from)))
                    error = std::string(t("rename_in_local")) + ": " + rename_from;
                else if (commit(cfg); profile.dirty) // the list's pending change could not be written
                    ;
                else if (instance.rename_mod(rename_from, to, err))
                {
                    stale_scans.push_back(rename_from);
                    if (collapsed.erase(rename_from))
                        collapsed.insert(to);
                    load(cfg, true);
                }
                else
                    error = err;
                rename_from.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
                rename_from.clear(), ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (!remove_mod.empty() && !ImGui::IsPopupOpen("###remove_mod"))
            ImGui::OpenPopup("###remove_mod");
        const std::string remove_title = std::string(t("remove_mod")) + "###remove_mod";
        if (ImGui::BeginPopupModal(remove_title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted(t("confirm_remove_mod"));
            ImGui::TextColored(kNotice, "%s", remove_mod.c_str());
            if (ImGui::Button(t("remove")))
            {
                std::string err;
                if (mo2::remove_mod(instance, remove_mod, err))
                {
                    stale_scans.push_back(remove_mod);
                    // the list drops it (MO2 drops a missing mod when it writes the list)
                    if (const long i = profile.find(remove_mod); i >= 0)
                        profile.missing[size_t(i)] = true, profile.dirty = true;
                    commit(cfg);
                    load(cfg, true);
                }
                else
                    error = err;
                remove_mod.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
            {
                remove_mod.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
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
            commit(cfg);
        }

        // ---- the native layer (mods.txt) ----
        const std::string native_label = std::string(t("native")) + (have_local ? ": " + std::to_string(local_lines) : std::string()) + "###native";
        if (!have_local)
            ImGui::SetNextItemOpen(true); // a mistake in mods.txt stops the game: shown, not folded away
        ImGui::PushStyleColor(ImGuiCol_Header, ui::kRaised);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ui::kHover);
        native_open = ImGui::CollapsingHeader(native_label.c_str());
        ImGui::PopStyleColor(2);
        if (!native_open)
            return;
        if (!have_local)
            ImGui::TextColored(kMissing, "%s", local_error.c_str());
        else if (local_lines == 0)
            ImGui::TextDisabled("%s", t("native_none"));
        else
        {
            ImGui::BeginChild("##native", ImVec2(0, 0));
            for (const auto &[m, p] : local.replace)
                ImGui::TextColored(kNative, "%s  ->  %s %s", m.c_str(), t("replaced_by"), p.filename().c_str());
            for (const auto &m : local.disable)
                ImGui::TextColored(kNative, "%s  —  %s", m.c_str(), t("disabled_native"));
            for (const auto &p : local.top)
                ImGui::TextColored(kNative, "%s  —  %s", p.filename().c_str(), t("top"));
            if (local.drop_anomaly_gamedata)
                ImGui::TextColored(kNative, "%s", t("drop"));
            ImGui::EndChild();
        }
    }

    namespace
    {
        // false while there is no index yet: says why instead
        bool index_ready(const ModsPage &page)
        {
            if (page.index)
                return true;
            if (!page.index_error.empty())
                ImGui::TextColored(kMissing, "%s", page.index_error.c_str());
            else
            {
                ImGui::TextDisabled("%s", t("indexing"));
                ImGui::ProgressBar(page.worker_progress, ImVec2(-1, 0));
            }
            return false;
        }
    } // namespace

    void ModsPage::hide(uint32_t layer, const std::string &rel)
    {
        const auto &l = index->plan.layers[layer];
        std::string err;
        if (l.dir != instance.mods_dir() / l.name) // Anomaly, overwrite/, a mods.txt folder: not MO2's to hide
            return;
        if (mo2::hide_file(l.dir, rel, err))
            hidden_in = l.name;
        else
            error = err;
    }

    // a row's menu in the Conflicts and Data tabs: hide the file in a layer that is an MO2 mod
    static bool hide_menu_item(const ModsIndex &index, const mo2::Instance &instance, uint32_t layer, bool busy)
    {
        const auto &l = index.plan.layers[layer];
        if (l.dir != instance.mods_dir() / l.name)
            return false;
        char label[512];
        snprintf(label, sizeof label, t("hide_file"), l.name.c_str());
        ImGui::BeginDisabled(busy);
        const bool clicked = ImGui::MenuItem(label);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", t("hide_tip"));
        return clicked;
    }

    void ModsPage::draw_conflicts(bool busy, float scale)
    {
        if (!index_ready(*this))
            return;
        const auto &v = conflict_view;
        if (v.mod.empty())
            return ImGui::TextWrapped("%s", t("pick_mod"));
        const auto li = index->layer_of.find(v.mod);
        if (li == index->layer_of.end())
            return ImGui::TextWrapped("%s", t("not_used"));
        ImGui::TextUnformatted(v.mod.c_str());
        ImGui::TextDisabled(t("conflict_summary"), index->files[li->second], v.wins.size(), v.loses.size(), v.clean);
        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_ScrollX | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        if (!ImGui::BeginTable("##conflicts", 3, tf))
            return;
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(t("file"), ImGuiTableColumnFlags_WidthFixed, 440 * scale);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 80 * scale);
        ImGui::TableSetupColumn(t("mod"), ImGuiTableColumnFlags_WidthFixed, 400 * scale);
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;
        clip.Begin(int(v.wins.size() + v.loses.size()));
        while (clip.Step())
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r)
            {
                const bool win = size_t(r) < v.wins.size();
                const auto &row = win ? v.wins[size_t(r)] : v.loses[size_t(r) - v.wins.size()];
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::PushID(r);
                ImGui::Selectable(row.first.c_str(), false, ImGuiSelectableFlags_SpanAllColumns);
                ImGui::SetItemTooltip("%s", row.first.c_str());
                if (ImGui::BeginPopupContextItem("##file"))
                {
                    if (hide_menu_item(*index, instance, li->second, busy))
                        hide(li->second, row.first);
                    ImGui::EndPopup();
                }
                ImGui::PopID();
                ImGui::TableSetColumnIndex(1);
                ImGui::TextColored(win ? kWins : kLoses, "%s", t(win ? "wins_over" : "loses_to"));
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(row.second.c_str());
            }
        ImGui::EndTable();
    }

    void ModsPage::draw_data(bool busy, float scale)
    {
        if (!index_ready(*this))
            return;
        ImGui::SetNextItemWidth(260 * scale);
        ImGui::InputTextWithHint("##data_search", t("search"), data_search, sizeof data_search);
        ImGui::SameLine();
        ImGui::Checkbox(t("only_conflicts"), &data_conflicts_only);
        const std::string needle = lower(data_search);
        const std::string key = needle + (data_conflicts_only ? "\n1" : "\n0");
        const auto &plan = index->plan;
        if (data_view.gen != index_gen || data_view.key != key)
        {
            data_view = {};
            data_view.gen = index_gen;
            data_view.key = key;
            // appdata/ sorts before db/ and gamedata/: the two maps one after the other stay in order
            for (const auto *m : {&plan.appdata, &plan.winners})
                for (const auto &f : *m)
                    if ((needle.empty() || f.first.find(needle) != std::string::npos) &&
                        (!data_conflicts_only || index->providers.count(f.first)))
                        data_view.rows.push_back(&f);
        }
        ImGui::TextDisabled(t("data_summary"), data_view.rows.size(), plan.appdata.size() + plan.winners.size());
        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_ScrollX | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        if (!ImGui::BeginTable("##data", 2, tf))
            return;
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(t("file"), ImGuiTableColumnFlags_WidthFixed, 440 * scale);
        ImGui::TableSetupColumn(t("from"), ImGuiTableColumnFlags_WidthFixed, 400 * scale);
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;
        clip.Begin(int(data_view.rows.size()));
        while (clip.Step())
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r)
            {
                const auto &[rel, from] = *data_view.rows[size_t(r)];
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::PushID(r);
                ImGui::Selectable(rel.c_str(), false, ImGuiSelectableFlags_SpanAllColumns);
                ImGui::SetItemTooltip("%s", from.file.c_str());
                if (ImGui::BeginPopupContextItem("##file"))
                {
                    if (hide_menu_item(*index, instance, from.layer, busy))
                        hide(from.layer, rel);
                    ImGui::EndPopup();
                }
                ImGui::PopID();
                ImGui::TableSetColumnIndex(1);
                const std::string &layer = plan.layers[from.layer].name;
                const ImVec4 c = from.layer == 0                      ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)
                                 : layer.rfind("mods.txt:", 0) == 0 ||
                                           layer.rfind("engine:", 0) == 0 ? kNative
                                                                          : ImGui::GetStyleColorVec4(ImGuiCol_Text);
                const auto pr = index->providers.find(rel);
                if (pr == index->providers.end())
                    ImGui::TextColored(c, "%s", layer.c_str());
                else
                    ImGui::TextColored(c, "%s  (+%zu)", layer.c_str(), pr->second.size() - 1);
            }
        ImGui::EndTable();
    }

    void ModsPage::draw_downloads(float scale)
    {
        ImGui::SetNextItemWidth(260 * scale);
        ImGui::InputTextWithHint("##dl_search", t("search"), downloads_search, sizeof downloads_search);
        ImGui::SameLine();
        if (ImGui::SmallButton(t("refresh")))
            list_downloads();
        if (downloads.empty())
        {
            ImGui::TextDisabled("%s", t("downloads_none"));
            ImGui::TextDisabled("%s", instance.downloads_dir().c_str());
            return;
        }
        const std::string needle = lower(downloads_search);
        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        if (!ImGui::BeginTable("##downloads", 3, tf))
            return;
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(t("file"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(t("size"), ImGuiTableColumnFlags_WidthFixed, 80 * scale);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < downloads.size(); ++i)
        {
            const auto &d = downloads[i];
            const std::string name = d.file.filename().string();
            if (!needle.empty() && lower(name).find(needle) == std::string::npos)
                continue;
            ImGui::PushID(int(i));
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const bool done = installed_from.count(name) != 0;
            if (done)
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            if (ImGui::Selectable(name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick) &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                open_install(d.file, mo2::guess_mod_name(d.file), false);
            if (done)
                ImGui::PopStyleColor();
            ImGui::TableSetColumnIndex(1);
            ImGui::TextDisabled("%s", human_size(d.size).c_str());
            ImGui::TableSetColumnIndex(2);
            if (done)
                ImGui::TextColored(kWins, "%s", t("installed"));
            else if (ImGui::SmallButton(t("install")))
                open_install(d.file, mo2::guess_mod_name(d.file), false);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    void ModsPage::set_color(size_t entry, const uint8_t *rgb)
    {
        if (entry >= profile.list.entries.size())
            return;
        const fs::path m = instance.mods_dir() / profile.list.entries[entry].name / "meta.ini";
        mo2::QtIni meta;
        std::string err;
        if (!meta.load(m, err))
            return void(error = err);
        meta.set_raw("General", "color", mo2::color_raw(rgb));
        if (!mo2::own_mod(m.parent_path(), err) || !meta.save(m, err))
            return void(error = err);
        colors[entry] = rgb ? rgb[0] << 16 | rgb[1] << 8 | rgb[2] : -1;
    }

    void ModsPage::open_info(const std::string &mod)
    {
        info = {};
        info.open = true;
        info.mod = mod;
        const fs::path dir = instance.mods_dir() / mod;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        {
            if (it.depth() > 3)
            {
                it.disable_recursion_pending();
                continue;
            }
            const std::string n = lower(it->path().filename().string());
            const std::string ext = lower(it->path().extension().string());
            if (it->is_regular_file(ec) && n != "meta.ini" &&
                (ext == ".txt" || ext == ".md" || n.rfind("readme", 0) == 0 || n.rfind("changelog", 0) == 0))
                info.texts.push_back(it->path());
        }
        std::sort(info.texts.begin(), info.texts.end());
        mo2::QtIni meta;
        std::string err;
        meta.load(dir / "meta.ini", err);
        snprintf(info.comments, sizeof info.comments, "%s", meta.get("General", "comments").c_str());
        snprintf(info.notes.data(), info.notes.size(), "%s", meta.get("General", "notes").c_str());
        info.version = meta.get("General", "version");
        info.url = meta.get("General", "url");
        info.installation_file = meta.get("General", "installationFile");
    }

    void ModsPage::draw_info_dialog(float scale)
    {
        if (info.open && !ImGui::IsPopupOpen("###info"))
            ImGui::OpenPopup("###info");
        ImGui::SetNextWindowSize(ImVec2(820 * scale, 560 * scale), ImGuiCond_Appearing);
        const std::string title = info.mod + "###info";
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr))
            return;
        const fs::path dir = instance.mods_dir() / info.mod;
        const float bottom = ImGui::GetFrameHeightWithSpacing() * 1.5f;
        if (ImGui::BeginTabBar("##info_tabs"))
        {
            if (ImGui::BeginTabItem(t("info_texts")))
            {
                if (info.texts.empty())
                    ImGui::TextDisabled("%s", t("no_texts"));
                else
                {
                    ImGui::BeginChild("##texts", ImVec2(220 * scale, -bottom), ImGuiChildFlags_Borders);
                    for (size_t i = 0; i < info.texts.size(); ++i)
                        if (ImGui::Selectable(info.texts[i].lexically_relative(dir).c_str(), info.text == int(i)))
                        {
                            info.text = int(i);
                            std::ifstream f(info.texts[i], std::ios::binary);
                            std::ostringstream ss;
                            ss << f.rdbuf();
                            info.body = ss.str().substr(0, 1 << 20);
                        }
                    ImGui::EndChild();
                    ImGui::SameLine();
                    // read only: the text is the mod's own file
                    ImGui::InputTextMultiline("##body", info.body.data(), info.body.size() + 1, ImVec2(-1, -bottom),
                                              ImGuiInputTextFlags_ReadOnly);
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(t("info_notes")))
            {
                ImGui::TextUnformatted(t("comment"));
                ImGui::SetNextItemWidth(-1);
                ImGui::InputText("##comments", info.comments, sizeof info.comments);
                ImGui::InputTextMultiline("##notes", info.notes.data(), info.notes.size(), ImVec2(-1, -bottom * 1.8f));
                if (ImGui::Button(t("save")))
                {
                    mo2::QtIni meta;
                    std::string err;
                    if (meta.load(dir / "meta.ini", err))
                    {
                        meta.set("General", "comments", info.comments);
                        meta.set("General", "notes", info.notes.data());
                        if (mo2::own_mod(dir, err) && meta.save(dir / "meta.ini", err))
                        {
                            info.saved = t("saved");
                            if (const long i = profile.find(info.mod); i >= 0 && size_t(i) < comments.size())
                                comments[size_t(i)] = info.comments;
                        }
                    }
                    if (!err.empty())
                        info.saved = err;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s", info.saved.c_str());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(t("info_details")))
            {
                ImGui::TextDisabled("%s", t("version"));
                ImGui::TextUnformatted(info.version.empty() ? "-" : info.version.c_str());
                ImGui::TextDisabled("%s", t("url"));
                if (info.url.rfind("http://", 0) == 0 || info.url.rfind("https://", 0) == 0)
                {
                    if (ImGui::TextLink(info.url.c_str()))
                        SDL_OpenURL(info.url.c_str());
                }
                else
                    ImGui::TextUnformatted("-");
                ImGui::TextDisabled("%s", t("archive"));
                ImGui::TextUnformatted(info.installation_file.empty() ? "-" : info.installation_file.c_str());
                ImGui::TextDisabled("%s", t("folder"));
                if (ImGui::TextLink(dir.c_str()))
                    SDL_OpenURL(("file://" + dir.string()).c_str());
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetFrameHeightWithSpacing() - ImGui::GetStyle().WindowPadding.y);
        if (ImGui::Button(t("close")))
        {
            info.open = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    namespace
    {
        // where the Windows game under Proton keeps its saves: the profile's own folder when MO2's
        // LocalSaves is on, else Anomaly's appdata
        fs::path proton_saves(const Config &cfg, const mo2::Profile &profile)
        {
            mo2::QtIni ini;
            std::string err;
            if (!profile.dir.empty() && ini.load(profile.dir / "settings.ini", err) && ini.get("General", "LocalSaves") == "true")
                return profile.dir / "saves";
            return fs::path(cfg.anomaly_dir) / "appdata" / "savedgames";
        }
    } // namespace

    SDL_Texture *dds_texture(SDL_Renderer *renderer, const fs::path &dds)
    {
        std::ifstream f(dds, std::ios::binary);
        std::ostringstream ss;
        ss << f.rdbuf();
        int w = 0, h = 0;
        std::vector<uint8_t> px;
        std::string err;
        if (!f || !saves::decode_dds(ss.str(), w, h, px, err))
            return nullptr;
        SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
        if (tex) // the home page stretches it into a banner: smooth, not blocky
            SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
        if (tex && !SDL_UpdateTexture(tex, nullptr, px.data(), w * 4))
        {
            SDL_DestroyTexture(tex);
            return nullptr;
        }
        return tex;
    }

    void ModsPage::list_saves(const Config &cfg)
    {
        save_list = saves::list(game_dir() / "appdata" / "savedgames");
        save_sel = -1;
        save_confirm = false;
        proton_new = 0;
        std::error_code ec;
        for (const auto &s : saves::list(proton_saves(cfg, profile)))
            proton_new += !fs::exists(game_dir() / "appdata" / "savedgames" / s.scop.filename(), ec);
        saves_listed = true;
    }

    void ModsPage::draw_saves(const Config &cfg, float scale)
    {
        if (!saves_listed)
            list_saves(cfg);
        const fs::path native = game_dir() / "appdata" / "savedgames";
        if (ImGui::SmallButton(t("refresh")))
            list_saves(cfg);
        ImGui::SameLine();
        if (ImGui::SmallButton(t("open_folder")))
            SDL_OpenURL(("file://" + native.string()).c_str());
        ImGui::SameLine();
        ImGui::BeginDisabled(proton_new == 0);
        char label[160];
        snprintf(label, sizeof label, t("import_saves"), proton_new);
        if (ImGui::SmallButton(label))
        {
            std::vector<std::string> copied;
            std::string err;
            if (saves::import(proton_saves(cfg, profile), native, copied, err))
            {
                list_saves(cfg);
                snprintf(label, sizeof label, t("imported"), copied.size());
                saves_notice = label;
            }
            else
                saves_notice = err;
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", proton_saves(cfg, profile).c_str());
        if (!saves_notice.empty())
            ImGui::TextColored(kNative, "%s", saves_notice.c_str());
        if (save_list.empty())
        {
            ImGui::TextDisabled("%s", t("no_saves"));
            ImGui::TextDisabled("%s", native.c_str());
            return;
        }
        const float thumb = 128 * scale;
        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit;
        if (ImGui::BeginTable("##saves", 3, tf, ImVec2(0, -(thumb + ImGui::GetStyle().ItemSpacing.y * 2))))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn(t("character"), ImGuiTableColumnFlags_WidthFixed, 110 * scale);
            ImGui::TableSetupColumn(t("save_name"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(t("date"), ImGuiTableColumnFlags_WidthFixed, 130 * scale);
            ImGui::TableHeadersRow();
            for (size_t i = 0; i < save_list.size(); ++i)
            {
                const auto &s = save_list[i];
                ImGui::PushID(int(i));
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                if (ImGui::Selectable(s.character.c_str(), save_sel == long(i), ImGuiSelectableFlags_SpanAllColumns))
                    save_sel = long(i), save_confirm = false;
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(s.title.c_str());
                ImGui::TableSetColumnIndex(2);
                const std::time_t tt = std::time_t(s.time);
                std::tm tm{};
                localtime_r(&tt, &tm);
                char when[32];
                std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", &tm);
                ImGui::TextDisabled("%s", when);
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (save_sel < 0 || size_t(save_sel) >= save_list.size())
            return;
        const auto &s = save_list[size_t(save_sel)];
        // the thumbnail, made once per chosen save
        if (renderer && thumb_for != s.name)
        {
            if (thumb_tex)
                SDL_DestroyTexture(thumb_tex);
            thumb_tex = nullptr;
            thumb_for = s.name;
            fs::path d = s.scop;
            d.replace_extension(".dds");
            thumb_tex = dds_texture(renderer, d);
        }
        if (thumb_tex)
            ImGui::Image(ImTextureID(intptr_t(thumb_tex)), ImVec2(thumb, thumb));
        else
            ImGui::Dummy(ImVec2(thumb, thumb));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextUnformatted(s.name.c_str());
        ImGui::TextDisabled("%.1f MB", double(s.size) / (1 << 20));
        if (!save_confirm)
        {
            if (ImGui::Button(t("delete_save")))
                save_confirm = true;
        }
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ui::rgb(0xB8734E, 0.55f));
            if (ImGui::Button(t("confirm_delete")))
            {
                std::string err;
                if (saves::remove(s, data_dir() / "trash" / "saves", err))
                {
                    saves_notice.clear();
                    list_saves(cfg);
                }
                else
                    saves_notice = err;
            }
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::Button(t("cancel")))
                save_confirm = false;
        }
        ImGui::EndGroup();
    }

    bool ModsPage::draw_fomod(float scale)
    {
        auto &d = install;
        auto &ses = d.session;
        std::vector<size_t> shown;
        for (size_t i = 0; i < d.fomod.steps.size(); ++i)
            if (ses.visible(i))
                shown.push_back(i);
        if (!d.fomod.module_name.empty())
            ImGui::SeparatorText(d.fomod.module_name.c_str());
        if (shown.empty())
        {
            ImGui::TextDisabled("%s", t("fomod_none"));
            return true;
        }
        d.step = std::clamp(d.step, 0, int(shown.size()) - 1);
        const size_t s = shown[size_t(d.step)];
        const fomod::Step &step = d.fomod.steps[s];
        ImGui::TextUnformatted(step.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled(t("step_of"), d.step + 1, int(shown.size()));
        const auto flags = ses.flags_before(s);
        const float h = 300 * scale;
        ImGui::BeginChild("##fomod_options", ImVec2(360 * scale, h), ImGuiChildFlags_Borders);
        for (size_t g = 0; g < step.groups.size(); ++g)
        {
            const fomod::Group &group = step.groups[g];
            static const char *const kinds[] = {"g_one", "g_one_or_none", "g_at_least_one", "g_all", "g_any"};
            ImGui::TextColored(kNotice, "%s", group.name.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("(%s)", t(kinds[group.kind]));
            const bool radio = group.kind == fomod::Group::ExactlyOne || group.kind == fomod::Group::AtMostOne;
            for (size_t p = 0; p < group.plugins.size(); ++p)
            {
                const fomod::Plugin &pl = group.plugins[p];
                const fomod::Type type = ses.type_of(pl, flags);
                std::string label = pl.name;
                if (type == fomod::Type::Required)
                    label += std::string("  (") + t("t_required") + ")";
                else if (type == fomod::Type::Recommended)
                    label += std::string("  (") + t("t_recommended") + ")";
                else if (type == fomod::Type::NotUsable)
                    label += std::string("  (") + t("t_notusable") + ")";
                label += "##" + std::to_string(g) + "_" + std::to_string(p);
                bool on = ses.chosen[s][g][p] != 0;
                ImGui::BeginDisabled(!ses.can_choose(s, g, p));
                if (radio ? ImGui::RadioButton(label.c_str(), on) : ImGui::Checkbox(label.c_str(), &on))
                    ses.toggle(s, g, p);
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    d.description = pl.description.empty() ? pl.name : pl.description;
            }
            ImGui::Spacing();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##fomod_description", ImVec2(260 * scale, h), ImGuiChildFlags_Borders);
        ImGui::TextWrapped("%s", d.description.c_str());
        ImGui::EndChild();
        ImGui::BeginDisabled(d.step == 0);
        if (ImGui::Button(t("back")))
            --d.step, d.description.clear();
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool last = d.step + 1 >= int(shown.size());
        ImGui::BeginDisabled(last);
        if (ImGui::Button(t("next")))
            ++d.step, d.description.clear();
        ImGui::EndDisabled();
        return last;
    }

    void ModsPage::draw_install_dialog(const Config &cfg, float scale)
    {
        if (install.open && !ImGui::IsPopupOpen("###install"))
            ImGui::OpenPopup("###install");
        ImGui::SetNextWindowSize(ImVec2(640 * scale, 0), ImGuiCond_Appearing);
        const std::string title = std::string(t(install.reinstall ? "reinstall_title" : "install_title")) + "###install";
        if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;
        auto &d = install;
        ImGui::TextDisabled("%s", d.archive.filename().c_str());
        ImGui::Spacing();
        ImGui::BeginDisabled(d.reinstall);
        ImGui::SetNextItemWidth(460 * scale);
        ImGui::InputText(t("mod_name"), d.name, sizeof d.name);
        ImGui::EndDisabled();

        bool last_step = true;
        if (d.info.has_fomod && !d.fomod_error.empty())
        {
            ImGui::PushTextWrapPos(620 * scale);
            ImGui::TextColored(kMissing, "%s %s", t("fomod_bad"), d.fomod_error.c_str());
            ImGui::PopTextWrapPos();
        }
        else if (d.info.has_fomod)
            ImGui::Checkbox(t("use_fomod"), &d.use_fomod);
        const auto folder_label = [&](const std::string &f) { return f.empty() ? std::string(t("archive_top")) : f; };
        if (d.use_fomod)
            last_step = draw_fomod(scale);
        else
            ImGui::SeparatorText(t("data_folder"));
        if (!d.use_fomod && !d.pick_root)
        {
            ImGui::TextUnformatted(folder_label(d.folders[size_t(d.folder)]).c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton(t("pick_folder")))
                d.pick_root = true;
        }
        else if (!d.use_fomod)
        {
            if (!d.info.has_fomod)
                ImGui::TextDisabled("%s", t(d.info.roots.empty() ? "no_data_hint" : "options_hint"));
            ImGui::BeginChild("##folders", ImVec2(620 * scale, std::min(float(d.folders.size()), 10.f) * ImGui::GetFrameHeightWithSpacing() + 8 * scale),
                              ImGuiChildFlags_Borders);
            for (size_t i = 0; i < d.folders.size(); ++i)
            {
                const std::string label = folder_label(d.folders[i]) + "##" + std::to_string(i);
                if (multi_folder())
                {
                    bool on = d.folder_on[i] != 0;
                    if (ImGui::Checkbox(label.c_str(), &on))
                        d.folder_on[i] = on;
                }
                else if (ImGui::RadioButton(label.c_str(), d.folder == int(i)))
                    d.folder = int(i);
            }
            ImGui::EndChild();
        }
        const bool none_ticked = !d.use_fomod && d.pick_root && multi_folder() &&
                                 std::find(d.folder_on.begin(), d.folder_on.end(), 1) == d.folder_on.end();
        if (none_ticked)
            ImGui::TextColored(kMissing, "%s", t("none_ticked"));
        const std::string chosen = d.folders.empty() ? "" : d.folders[size_t(d.folder)];
        if (!d.use_fomod && std::find(d.info.roots.begin(), d.info.roots.end(), chosen) == d.info.roots.end())
            ImGui::TextColored(kMissing, "%s", t("no_data_in"));

        std::error_code ec;
        const std::string name = d.name;
        const bool valid = mo2::valid_name(name);
        const bool exists = valid && fs::exists(instance.mods_dir() / name, ec);
        if (exists)
        {
            ImGui::Spacing();
            ImGui::TextColored(kNotice, "%s %s", t("exists"), name.c_str());
            ImGui::RadioButton(t("replace"), &d.if_exists, int(mo2::IfExists::Replace));
            ImGui::RadioButton(t("merge"), &d.if_exists, int(mo2::IfExists::Merge));
        }
        ImGui::Spacing();
        ImGui::BeginDisabled(!valid || job_busy || !last_step || none_ticked);
        if (ImGui::Button(t("install")))
        {
            start_install(cfg);
            d.open = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(t("cancel")))
        {
            d.open = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
} // namespace launcher
