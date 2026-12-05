// X-Ray native launcher: installs and updates the Linux build from GitHub releases, builds the Mod
// Organizer 2 overlay of the player's GAMMA install and starts the game. SDL3 + SDL_Renderer + Dear ImGui.
#include "core.h"
#include "mods_page.h"

#include <SDL3/SDL.h>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <mutex>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <thread>
#include <vector>

using namespace launcher;

namespace
{
    // ---- text: English or Russian (Settings; "auto" follows LANG), Russian only with a Cyrillic font ----
    bool g_ru = false;
    bool g_cyrillic = false; // a font with Cyrillic was found
    void apply_lang(const std::string &lang)
    {
        bool ru = lang == "ru";
        if (lang != "en" && lang != "ru")
        {
            // auto: Russian for the languages whose speakers usually read it, English for all others
            const char *l = getenv("LC_ALL");
            if (!l || !*l)
                l = getenv("LC_MESSAGES");
            if (!l || !*l)
                l = getenv("LANG");
            ru = false;
            for (const char *p : {"ru", "uk", "be", "kk"})
                ru = ru || (l && !strncmp(l, p, 2));
        }
        g_ru = ru && g_cyrillic;
    }
    const char *tr(const char *key)
    {
        static const std::map<std::string, std::pair<const char *, const char *>> t = {
            {"play", {"PLAY", "ИГРАТЬ"}},
            {"last_save", {"Last save", "Последнее сохранение"}},
            {"no_save", {"No saves of the native game yet.", "У нативной игры пока нет сохранений."}},
            {"mods_summary", {"Profile %s: %zu of %zu mods enabled", "Профиль %s: включено %zu из %zu модов"}},
            {"to_mods", {"Mods...", "Моды..."}},
            {"playing", {"The game is running", "Игра запущена"}},
            {"updates", {"Updates", "Обновления"}},
            {"settings", {"Settings", "Настройки"}},
            {"home", {"Game", "Игра"}},
            {"version", {"Version", "Версия"}},
            {"none", {"not installed", "не установлена"}},
            {"check", {"Check for updates", "Проверить обновления"}},
            {"install", {"Install", "Установить"}},
            {"installed", {"installed", "установлена"}},
            {"current", {"current", "текущая"}},
            {"use", {"Use this version", "Использовать"}},
            {"newer", {"Update available: ", "Доступно обновление: "}},
            {"gamma", {"GAMMA folder", "Папка GAMMA"}},
            {"choose", {"Choose...", "Выбрать..."}},
            {"need_gamma", {"Settings: choose the GAMMA folder (Mod Organizer 2 with mods/ and profiles/), or the folder that holds "
                            "both anomaly/ and gamma/. A separate Anomaly folder is found automatically or can be chosen next.",
                            "Настройки: выберите папку GAMMA (Mod Organizer 2 с mods/ и profiles/) или папку, где лежат anomaly/ и "
                            "gamma/. Отдельная папка Anomaly найдётся сама или её можно выбрать следующей."}},
            {"overlay", {"Rebuild mod overlay", "Пересобрать моды"}},
            {"overlay_need", {"The mod list changed: the overlay is rebuilt before the game starts.",
                              "Список модов изменился: перед запуском моды будут пересобраны."}},
            {"logs", {"Open logs folder", "Открыть папку логов"}},
            {"saves", {"Open saves folder", "Открыть папку сейвов"}},
            {"desktop", {"Add to applications menu", "Добавить в меню приложений"}},
            {"crash", {"The game crashed. The report below helps to fix it — attach it to a bug report.",
                       "Игра вылетела. Отчёт ниже помогает это исправить — приложите его к сообщению об ошибке."}},
            {"copy", {"Copy report", "Скопировать отчёт"}},
            {"close", {"Close", "Закрыть"}},
            {"alpha", {"Alpha: expect bugs. Your GAMMA install is changed only from the Mods page.",
                       "Альфа: возможны ошибки. Установка GAMMA меняется только со страницы «Моды»."}},
            {"mods", {"Mods", "Моды"}},
            {"no_releases", {"No releases found yet.", "Релизов пока нет."}},
            {"profile", {"MO2 profile", "Профиль MO2"}},
            {"lang", {"Language / Язык", "Язык / Language"}},
            {"lang_auto", {"Automatic (system)", "Автоматически (как в системе)"}},
            {"game_args", {"Game arguments", "Аргументы игры"}},
            {"game_args_hint", {"Added after -nointro at every start, e.g. -dbg (debug mode). \"Quotes\" keep spaces.",
                                "Добавляются после -nointro при каждом запуске, например -dbg (режим отладки). \"Кавычки\" сохраняют пробелы."}},
        };
        auto it = t.find(key);
        return it == t.end() ? key : (g_ru ? it->second.second : it->second.first);
    }

    std::string fc_match(const char *pattern)
    {
        std::string path;
        if (FILE *p = popen((std::string("fc-match -f '%{file}' '") + pattern + "' 2>/dev/null").c_str(), "r"))
        {
            char buf[1024] = {};
            if (fgets(buf, sizeof(buf), p))
                path = buf;
            pclose(p);
        }
        return !path.empty() && fs::exists(path) ? path : std::string();
    }

    // A font with Cyrillic (Russian UI); `cyrillic` reports whether one was found. The engine's ImGui has
    // no embedded font, so some system font is always needed.
    std::string find_font(bool &cyrillic)
    {
        cyrillic = true;
        std::string path = fc_match("sans:lang=ru");
        if (!path.empty())
            return path;
        for (const char *f : {"/usr/share/fonts/google-noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
                              "/usr/share/fonts/noto/NotoSans-Regular.ttf", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
                              "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf"})
            if (fs::exists(f))
                return f;
        cyrillic = false;
        return fc_match("sans");
    }

    void style()
    {
        ImGuiStyle &s = ImGui::GetStyle();
        ImGui::StyleColorsDark();
        s.WindowRounding = 0.f;
        s.FrameRounding = 6.f;
        s.ChildRounding = 8.f;
        s.GrabRounding = 6.f;
        s.FramePadding = ImVec2(14, 8);
        s.ItemSpacing = ImVec2(10, 10);
        s.WindowPadding = ImVec2(0, 0);
        ImVec4 *c = s.Colors;
        const ImVec4 bg(0.075f, 0.078f, 0.07f, 1.f), panel(0.11f, 0.115f, 0.10f, 1.f), amber(0.82f, 0.55f, 0.16f, 1.f);
        c[ImGuiCol_WindowBg] = bg;
        c[ImGuiCol_ChildBg] = panel;
        c[ImGuiCol_PopupBg] = panel;
        c[ImGuiCol_Text] = ImVec4(0.90f, 0.88f, 0.82f, 1.f);
        c[ImGuiCol_TextDisabled] = ImVec4(0.55f, 0.53f, 0.48f, 1.f);
        c[ImGuiCol_Button] = ImVec4(0.20f, 0.20f, 0.18f, 1.f);
        c[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.29f, 0.25f, 1.f);
        c[ImGuiCol_ButtonActive] = amber;
        c[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.16f, 0.14f, 1.f);
        c[ImGuiCol_PlotHistogram] = amber;
        c[ImGuiCol_Header] = ImVec4(0.25f, 0.21f, 0.13f, 1.f);
        c[ImGuiCol_HeaderHovered] = ImVec4(0.35f, 0.28f, 0.15f, 1.f);
        c[ImGuiCol_Separator] = ImVec4(0.25f, 0.24f, 0.21f, 1.f);
    }

    bool big_button(const char *label, ImVec2 size, bool primary)
    {
        if (primary)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.50f, 0.13f, 1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.60f, 0.20f, 1.f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.40f, 0.10f, 1.f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.07f, 0.05f, 1.f));
        }
        const bool r = ImGui::Button(label, size);
        if (primary)
            ImGui::PopStyleColor(4);
        return r;
    }

    void open_folder(const fs::path &p)
    {
        std::error_code ec;
        fs::create_directories(p, ec);
        SDL_OpenURL(("file://" + p.string()).c_str());
    }

    struct App
    {
        Config cfg = load_config();
        Task task;
        std::thread worker;
        std::vector<Release> releases;
        bool releases_loaded = false;
        enum Page { Home, Mods, Updates, Settings } page = Home;
        ModsPage mods;
        SDL_Renderer *renderer = nullptr;
        std::string gamma_error;
        std::string crash;
        std::atomic<bool> game_running{false};
        std::atomic<int> game_exit{0};
        int64_t game_started = 0;
        std::string picked_folder; // from the folder dialog (SDL thread)
        std::mutex pick_lock;
        bool want_play_after_overlay = false;

        // the update check has a thread of its own: a slow GitHub must not hold up Play
        Task check;
        std::thread check_worker;
        std::vector<Release> fetched; // written by check_worker before check.running turns false

        // the home page's summary, read again every few seconds
        double home_read_at = -100.0;
        bool home_have_save = false;
        saves::Save home_save;
        std::string home_profile;
        size_t home_mods = 0, home_on = 0;
        SDL_Texture *home_thumb = nullptr;
        std::string home_thumb_for; // name and time of the save the texture shows

        bool busy() const { return task.running || game_running; }

        void start(std::function<void()> job)
        {
            if (worker.joinable())
                worker.join();
            task.ok = false;
            task.progress = -1.f;
            {
                std::lock_guard<std::mutex> g(task.lock);
                task.error.clear();
                task.status.clear();
            }
            task.running = true;
            worker = std::thread(std::move(job));
        }

        void check_updates()
        {
            if (check.running)
                return;
            if (check_worker.joinable())
                check_worker.join();
            check.ok = false;
            {
                std::lock_guard<std::mutex> g(check.lock);
                check.error.clear();
                check.status.clear();
            }
            check.running = true;
            check_worker = std::thread([this] { fetch_releases(check, fetched); });
        }
        // on the UI thread: takes the finished check's list (releases is read by the UI only)
        void poll_check()
        {
            if (check.running || !check_worker.joinable())
                return;
            check_worker.join();
            if (check.ok)
                releases = std::move(fetched);
            fetched.clear();
            releases_loaded = true;
        }
        void install(const Release &r)
        {
            start([this, r] { install_release(task, r, cfg); });
        }
        void overlay(bool then_play)
        {
            want_play_after_overlay = then_play;
            start([this] { build_overlay(task, cfg); });
        }
        void play()
        {
            if (overlay_needed(cfg))
                return overlay(true);
            game_running = true;
            game_started = int64_t(time(nullptr));
            {
                std::lock_guard<std::mutex> g(pick_lock);
                crash.clear();
            }
            if (worker.joinable())
                worker.join();
            // a copy: Settings may edit cfg (game arguments) while the game runs
            worker = std::thread([this, run_cfg = cfg] {
                game_exit = run_game(run_cfg);
                if (game_exit != 0)
                {
                    std::string report = crash_report_since(game_started);
                    std::lock_guard<std::mutex> g(pick_lock);
                    crash = report.empty() ? "exit status " + std::to_string(game_exit) : report;
                }
                game_running = false;
            });
        }
    };

    void SDLCALL on_folder(void *userdata, const char *const *files, int)
    {
        auto *app = static_cast<App *>(userdata);
        if (files && files[0])
        {
            std::lock_guard<std::mutex> g(app->pick_lock);
            app->picked_folder = files[0];
        }
    }

    // status texts of core.cpp in the UI language
    std::string tr_status(std::string s)
    {
        if (!g_ru)
            return s;
        static const std::pair<const char *, const char *> parts[] = {
            {"checking for updates", "проверка обновлений"}, {"downloading ", "загрузка "}, {"verifying", "проверка файла"},
            {"unpacking", "распаковка"}, {"installed ", "установлена "}, {"reading the mod list", "чтение списка модов"},
            {"scanning ", "сканирование: "}, {" layers", " слоёв"}, {"linking ", "создание ссылок: "}, {"ready: ", "готово: "},
            {" files from ", " файлов из "}, {" files", " файлов"}, {"cannot reach GitHub", "нет связи с GitHub"},
            {"download failed", "ошибка загрузки"}, {"checksum mismatch: the download is damaged", "контрольная сумма не совпала: файл повреждён"},
            {"unpacking failed", "ошибка распаковки"}};
        for (const auto &[en, ru] : parts)
            for (size_t at; (at = s.find(en)) != std::string::npos;)
                s.replace(at, strlen(en), ru);
        return s;
    }

    void progress_line(Task &task)
    {
        std::string status, error;
        {
            std::lock_guard<std::mutex> g(task.lock);
            status = tr_status(task.status);
            error = tr_status(task.error);
            if (!task.download_path.empty() && task.download_size)
            {
                std::error_code ec;
                const auto have = fs::file_size(task.download_path, ec);
                task.progress = ec ? 0.f : float(double(have) / double(task.download_size));
            }
        }
        if (task.running)
        {
            const float p = task.progress;
            if (p >= 0.f)
                ImGui::ProgressBar(p, ImVec2(-1, 0), status.c_str());
            else
            {
                ImGui::ProgressBar(-1.f * float(ImGui::GetTime()), ImVec2(-1, 0), status.c_str());
            }
        }
        else if (!error.empty())
            ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1.f), "%s", error.c_str());
        else if (!status.empty())
            ImGui::TextDisabled("%s", status.c_str());
    }

    // the last save of the native game with its thumbnail, and the mod profile's counts
    void home_summary(App &a, float scale)
    {
        if (ImGui::GetTime() - a.home_read_at > 3.0)
        {
            a.home_read_at = ImGui::GetTime();
            const auto list = saves::list(game_dir() / "appdata" / "savedgames");
            a.home_have_save = !list.empty();
            if (a.home_have_save)
                a.home_save = list.front();
            a.home_mods = a.home_on = 0;
            a.home_profile.clear();
            mo2::Instance inst;
            mo2::Profile prof;
            std::string err;
            if (!a.cfg.mo2_dir.empty() && inst.open(a.cfg.mo2_dir, err) && prof.load(inst, a.cfg.profile, err))
            {
                a.home_profile = a.cfg.profile;
                for (const auto &e : prof.list.entries)
                    if (!e.separator())
                        ++a.home_mods, a.home_on += e.enabled();
            }
        }
        const std::string key = a.home_have_save ? a.home_save.name + "@" + std::to_string(a.home_save.time) : "";
        if (a.renderer && key != a.home_thumb_for)
        {
            if (a.home_thumb)
                SDL_DestroyTexture(a.home_thumb);
            a.home_thumb = nullptr;
            a.home_thumb_for = key;
            if (a.home_have_save)
            {
                fs::path d = a.home_save.scop;
                d.replace_extension(".dds");
                a.home_thumb = dds_texture(a.renderer, d);
            }
        }
        const float thumb = 128 * scale;
        ImGui::BeginChild("##summary", ImVec2(std::min(ImGui::GetContentRegionAvail().x, 640 * scale), 0),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
        if (a.home_thumb)
            ImGui::Image(ImTextureID(intptr_t(a.home_thumb)), ImVec2(thumb, thumb));
        else
            ImGui::Dummy(ImVec2(thumb, thumb));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextDisabled("%s", tr("last_save"));
        if (a.home_have_save)
        {
            const auto &s = a.home_save;
            ImGui::TextUnformatted(s.character.empty() ? s.title.c_str() : (s.character + " - " + s.title).c_str());
            const std::time_t tt = std::time_t(s.time);
            std::tm tm{};
            localtime_r(&tt, &tm);
            char when[32];
            std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", &tm);
            ImGui::TextDisabled("%s", when);
        }
        else
            ImGui::TextDisabled("%s", tr("no_save"));
        ImGui::Spacing();
        if (!a.home_profile.empty())
        {
            char line[256];
            snprintf(line, sizeof line, tr("mods_summary"), a.home_profile.c_str(), a.home_on, a.home_mods);
            ImGui::TextUnformatted(line);
            if (ImGui::SmallButton(tr("to_mods")))
                a.page = App::Mods;
        }
        ImGui::EndGroup();
        ImGui::EndChild();
    }

    void page_home(App &a, float scale)
    {
        ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]);
        ImGui::TextUnformatted("S.T.A.L.K.E.R. GAMMA");
        ImGui::PopFont();
        ImGui::TextDisabled("X-Ray Monolith · Linux · Vulkan 1.3");
        ImGui::Spacing();
        ImGui::Text("%s: %s", tr("version"), a.cfg.version.empty() ? tr("none") : a.cfg.version.c_str());
        if (a.releases_loaded && !a.releases.empty() && version_newer(a.releases.front().tag, a.cfg.version))
        {
            ImGui::TextColored(ImVec4(0.9f, 0.65f, 0.25f, 1.f), "%s%s", tr("newer"), a.releases.front().tag.c_str());
            ImGui::SameLine();
            if (!a.busy() && ImGui::SmallButton(tr("install")))
                a.install(a.releases.front());
        }
        if (a.cfg.mo2_dir.empty() || a.cfg.anomaly_dir.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.65f, 0.25f, 1.f));
            ImGui::TextWrapped("%s", tr("need_gamma"));
            ImGui::PopStyleColor();
        }
        else if (overlay_needed(a.cfg))
            ImGui::TextDisabled("%s", tr("overlay_need"));
        ImGui::Spacing();
        const bool can_play = !a.busy() && !a.cfg.version.empty() && !a.cfg.mo2_dir.empty() && !a.cfg.anomaly_dir.empty();
        ImGui::BeginDisabled(!can_play);
        if (big_button(a.game_running ? tr("playing") : tr("play"), ImVec2(260, 64), true))
            a.play();
        ImGui::EndDisabled();
        ImGui::Spacing();
        progress_line(a.task);
        ImGui::Spacing();
        home_summary(a, scale);
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("alpha"));
    }

    // GitHub release notes: Markdown headings, bullets, **bold** and [links](url) shown as plain text
    std::string md_inline(std::string t)
    {
        for (size_t at; (at = t.find("**")) != std::string::npos;)
            t.erase(at, 2);
        for (size_t open = 0; (open = t.find('[', open)) != std::string::npos;)
        {
            const size_t close = t.find("](", open);
            const size_t end = close == std::string::npos ? close : t.find(')', close);
            if (end == std::string::npos)
                break;
            t = t.substr(0, open) + t.substr(open + 1, close - open - 1) + t.substr(end + 1);
        }
        for (size_t at; (at = t.find('`')) != std::string::npos;)
            t.erase(at, 1);
        return t;
    }

    void draw_notes(const std::string &notes)
    {
        if (notes.empty())
            return ImGui::TextDisabled("-");
        size_t at = 0;
        while (at <= notes.size())
        {
            size_t nl = notes.find('\n', at);
            if (nl == std::string::npos)
                nl = notes.size();
            std::string line = notes.substr(at, nl - at);
            at = nl + 1;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            size_t indent = line.find_first_not_of(' ');
            if (indent == std::string::npos)
            {
                ImGui::Spacing();
                continue;
            }
            line.erase(0, indent);
            if (line[0] == '#')
            {
                line.erase(0, line.find_first_not_of('#'));
                line.erase(0, line.find_first_not_of(' '));
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.9f, 0.65f, 0.25f, 1.f), "%s", md_inline(line).c_str());
            }
            else if (line.size() > 1 && (line[0] == '-' || line[0] == '*') && line[1] == ' ')
            {
                // Indent(0) would mean the default width: always a positive one, a level per two spaces
                const float w = ImGui::GetStyle().IndentSpacing * float(1 + indent / 2);
                ImGui::Indent(w);
                ImGui::Bullet();
                ImGui::TextWrapped("%s", md_inline(line.substr(2)).c_str());
                ImGui::Unindent(w);
            }
            else
                ImGui::TextWrapped("%s", md_inline(line).c_str());
        }
    }

    void page_updates(App &a)
    {
        ImGui::BeginDisabled(a.check.running);
        if (ImGui::Button(tr("check")))
            a.check_updates();
        ImGui::EndDisabled();
        if (a.check.running || !a.check.ok)
            progress_line(a.check);
        progress_line(a.task);
        if (a.releases_loaded && a.releases.empty())
            ImGui::TextDisabled("%s", tr("no_releases"));
        const auto local = installed_versions();
        for (const Release &r : a.releases)
        {
            ImGui::PushID(r.tag.c_str());
            const bool have = std::find(local.begin(), local.end(), r.tag) != local.end();
            const std::string head = r.tag + (r.name.empty() || r.name == r.tag ? "" : "  " + r.name) + "  (" + r.published + ")" +
                                     (r.prerelease ? "  pre-release" : "") + (r.tag == a.cfg.version ? std::string("  · ") + tr("current") : "");
            if (ImGui::CollapsingHeader(head.c_str(), r.tag == a.releases.front().tag ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            {
                draw_notes(r.notes);
                ImGui::BeginDisabled(a.busy());
                if (!have && ImGui::Button(tr("install")))
                    a.install(r);
                if (have && r.tag != a.cfg.version && ImGui::Button(tr("use")))
                {
                    a.cfg.version = r.tag;
                    save_config(a.cfg);
                }
                ImGui::EndDisabled();
                ImGui::TextDisabled("%s · %.0f MB", r.asset_name.c_str(), double(r.size) / 1048576.0);
            }
            ImGui::PopID();
        }
    }

    void page_settings(App &a, SDL_Window *window)
    {
        ImGui::Text("%s", tr("gamma"));
        ImGui::TextDisabled("Anomaly: %s", a.cfg.anomaly_dir.empty() ? "-" : a.cfg.anomaly_dir.c_str());
        ImGui::TextDisabled("MO2: %s", a.cfg.mo2_dir.empty() ? "-" : a.cfg.mo2_dir.c_str());
        ImGui::TextDisabled("%s: %s", tr("profile"), a.cfg.profile.c_str());
        ImGui::BeginDisabled(a.busy());
        if (ImGui::Button(tr("choose")))
            SDL_ShowOpenFolderDialog(on_folder, &a, window, nullptr, false);
        ImGui::SameLine();
        if (ImGui::Button(tr("overlay")) && !a.cfg.mo2_dir.empty() && !a.cfg.anomaly_dir.empty())
            a.overlay(false);
        ImGui::EndDisabled();
        if (!a.gamma_error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.35f, 1.f));
            ImGui::TextWrapped("%s", a.gamma_error.c_str());
            ImGui::PopStyleColor();
        }
        progress_line(a.task);
        ImGui::Separator();
        if (ImGui::Button(tr("saves")))
            open_folder(game_dir() / "appdata" / "savedgames");
        ImGui::SameLine();
        if (ImGui::Button(tr("logs")))
            open_folder(game_dir() / "appdata" / "logs");
        ImGui::SameLine();
        if (ImGui::Button(tr("desktop")))
            install_desktop_entry();
        ImGui::TextDisabled("%s", data_dir().c_str());
        ImGui::Separator();
        // the language names stay in their own language, so the switch is readable in either UI
        static const char *const codes[] = {"auto", "en", "ru"};
        const char *names[] = {tr("lang_auto"), "English", g_cyrillic ? "Русский" : "Russian (no Cyrillic font)"};
        int cur = 0;
        for (int i = 0; i < 3; ++i)
            if (a.cfg.lang == codes[i])
                cur = i;
        ImGui::SetNextItemWidth(260);
        if (ImGui::Combo(tr("lang"), &cur, names, 3))
        {
            a.cfg.lang = codes[cur];
            save_config(a.cfg);
            apply_lang(a.cfg.lang);
        }
        ImGui::Separator();
        static char args_buf[1024];
        static bool args_loaded = false;
        if (!args_loaded)
        {
            snprintf(args_buf, sizeof args_buf, "%s", a.cfg.game_args.c_str());
            args_loaded = true;
        }
        ImGui::SetNextItemWidth(420);
        ImGui::InputTextWithHint(tr("game_args"), "-dbg", args_buf, sizeof args_buf);
        // saved when the field is left, not on every key press
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            a.cfg.game_args = args_buf;
            save_config(a.cfg);
        }
        ImGui::TextDisabled("%s", tr("game_args_hint"));
    }
} // namespace

bool launcher::ui_russian() { return g_ru; }

// Runs a worker on a thread and prints its status, and the progress or the downloaded size, once a
// second on stderr (a terminal without the window: SSH, minimal desktops).
static bool run_task(Task &task, const std::function<void()> &job)
{
    task.running = true;
    std::thread t(job);
    std::string last, last_status;
    while (task.running)
    {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        std::string line;
        bool downloading = false;
        {
            std::lock_guard<std::mutex> g(task.lock);
            line = last_status = task.status;
            if (!task.download_path.empty())
            {
                downloading = true;
                std::error_code ec;
                const uint64_t got = fs::file_size(task.download_path, ec);
                if (!ec)
                    line += " " + std::to_string(got >> 20) + (task.download_size ? "/" + std::to_string(task.download_size >> 20) : "") + " MB";
            }
        }
        if (!downloading && task.progress > 0.f) // the download reports its size instead
            line += " " + std::to_string(int(task.progress * 100.f)) + " %";
        if (line != last)
            fprintf(stderr, "%s\n", line.c_str()), last = line;
    }
    t.join();
    std::lock_guard<std::mutex> g(task.lock);
    if (!task.ok)
        fprintf(stderr, "%s\n", task.error.empty() ? task.status.c_str() : task.error.c_str());
    else if (task.status != last_status) // finished between two polls
        fprintf(stderr, "%s\n", task.status.c_str());
    return task.ok;
}

static const char kUsage[] =
    "usage: %s [options]   (no options: the window)\n"
    "  --gamma <folder>    find Anomaly and the GAMMA (Mod Organizer 2) folder from <folder>;\n"
    "                      repeat with the other folder if they are apart\n"
    "  --releases          list the published versions\n"
    "  --install [tag]     download and install a version (default: the newest)\n"
    "  --versions          list the installed versions (* = the one --play runs)\n"
    "  --use <tag>         run this installed version from now on\n"
    "  --overlay           rebuild the GAMMA mod overlay\n"
    "  --args \"<args>\"     game arguments added after -nointro from now on, e.g. --args -dbg;\n"
    "                      --args \"\" clears them\n"
    "  --play              start the game (rebuilds the overlay first when the mod list changed)\n"
    "Options run in the order given, e.g. --gamma ~/Games/gamma --install --play\n";

// Command line without a window (SSH, scripts, tests).
static int command_line(int argc, char **argv)
{
    Config cfg = load_config();
    adopt_running_package();
    if (cfg.version.empty())
    {
        const auto v = installed_versions();
        if (!v.empty())
            cfg.version = v.front(), save_config(cfg);
    }
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--gamma" && i + 1 < argc)
        {
            std::string error;
            const bool ok = detect_gamma(argv[++i], cfg, error);
            cfg.overlay_stamp.clear();
            save_config(cfg); // a half found is kept, as in the window
            if (!ok)
                return fprintf(stderr, "%s\n", error.c_str()), 1;
            printf("anomaly: %s\nmo2: %s\nprofile: %s\n", cfg.anomaly_dir.c_str(), cfg.mo2_dir.c_str(), cfg.profile.c_str());
        }
        else if (a == "--overlay")
        {
            Task task;
            if (!run_task(task, [&] { build_overlay(task, cfg); }))
                return 1;
        }
        else if (a == "--releases" || a == "--install")
        {
            Task task;
            std::vector<Release> rel;
            if (!run_task(task, [&] { fetch_releases(task, rel); }))
                return 1;
            if (a == "--releases")
            {
                for (const Release &r : rel)
                    printf("%s  %s  %s  %.0f MB\n", r.tag.c_str(), r.published.c_str(), r.asset_name.c_str(), double(r.size) / 1048576.0);
                if (rel.empty())
                    printf("no releases\n");
                continue;
            }
            const std::string want = i + 1 < argc && argv[i + 1][0] != '-' ? argv[++i] : "";
            const Release *pick = nullptr;
            for (const Release &r : rel)
                if (want.empty() ? (!pick || version_newer(r.tag, pick->tag)) : r.tag == want)
                    pick = &r;
            if (!pick)
                return fprintf(stderr, want.empty() ? "no releases\n" : "no release %s\n", want.c_str()), 1;
            Task inst;
            if (!run_task(inst, [&, r = *pick] { install_release(inst, r, cfg); }))
                return 1;
        }
        else if (a == "--versions")
        {
            const auto v = installed_versions();
            for (const std::string &t : v)
                printf("%s %s\n", t == cfg.version ? "*" : " ", t.c_str());
            if (v.empty())
                printf("none installed\n");
        }
        else if (a == "--use" && i + 1 < argc)
        {
            const std::string tag = argv[++i];
            const auto v = installed_versions();
            if (std::find(v.begin(), v.end(), tag) == v.end())
                return fprintf(stderr, "%s is not installed (--versions lists them)\n", tag.c_str()), 1;
            cfg.version = tag;
            save_config(cfg);
        }
        else if (a == "--args" && i + 1 < argc)
        {
            cfg.game_args = argv[++i];
            save_config(cfg);
            printf("game arguments: %s\n", cfg.game_args.empty() ? "(none)" : cfg.game_args.c_str());
        }
        else if (a == "--play")
        {
            if (cfg.version.empty())
                return fprintf(stderr, "no version installed: --install first\n"), 1;
            if (cfg.anomaly_dir.empty() || cfg.mo2_dir.empty())
                return fprintf(stderr, "GAMMA/Anomaly folders not set: --gamma <folder> first\n"), 1;
            if (overlay_needed(cfg))
            {
                Task task;
                if (!run_task(task, [&] { build_overlay(task, cfg); }))
                    return 1;
            }
            const int64_t started = int64_t(time(nullptr));
            fprintf(stderr, "starting %s\n", cfg.version.c_str());
            const int status = run_game(cfg);
            if (status != 0)
            {
                const std::string report = crash_report_since(started);
                fprintf(stderr, "game exit status %d\n%s", status, report.c_str());
                return 1;
            }
        }
        else
            return fprintf(a == "--help" || a == "-h" ? stdout : stderr, kUsage, argv[0]), a == "--help" || a == "-h" ? 0 : 2;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1)
        return command_line(argc, argv);
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window = SDL_CreateWindow("GAMMA native launcher", 1240, 760, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer)
    {
        fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    IMGUI_CHECKVERSION();
    // the engine's imconfig.h disables ImGui's default allocators and embedded font
    ImGui::SetAllocatorFunctions([](size_t n, void *) { return malloc(n); }, [](void *p, void *) { free(p); });
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    const float scale = SDL_GetWindowDisplayScale(window) > 0 ? SDL_GetWindowDisplayScale(window) : 1.f;
    bool cyrillic = false;
    const std::string font = find_font(cyrillic);
    g_cyrillic = cyrillic;
    if (font.empty())
    {
        fprintf(stderr, "no TrueType font found (install fonts-dejavu or noto-fonts)\n");
        return 1;
    }
    {
        static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x04FF, 0x2010, 0x205E, 0};
        io.Fonts->AddFontFromFileTTF(font.c_str(), 18.f * scale, nullptr, ranges);
        io.Fonts->AddFontFromFileTTF(font.c_str(), 34.f * scale, nullptr, ranges);
    }
    style();
    ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    App app;
    app.mods.renderer = renderer; // save thumbnails
    app.renderer = renderer;
    apply_lang(app.cfg.lang);
    adopt_running_package();
    if (app.cfg.version.empty())
    {
        const auto v = installed_versions();
        if (!v.empty())
            app.cfg.version = v.front(), save_config(app.cfg);
    }
    app.check_updates();

    // XR_LAUNCHER_SCREENSHOT=<file.bmp>: render a few frames, save the window, exit (docs, tests);
    // XR_LAUNCHER_PAGE=mods|updates|settings picks the page.
    const char *shot = getenv("XR_LAUNCHER_SCREENSHOT");
    if (const char *pg = getenv("XR_LAUNCHER_PAGE"))
        app.page = strcmp(pg, "updates") == 0    ? App::Updates
                   : strcmp(pg, "settings") == 0 ? App::Settings
                   : strcmp(pg, "mods") == 0     ? App::Mods
                                                 : App::Home;
    // XR_LAUNCHER_INPUT=<file>: scripted input for UI tests, one event per line, "<frame> <event> ...":
    //   move x y | down x y | up x y (left button) | rdown x y | rup x y | wheel dy | key <SDL key name>
    //   | ctrl 0/1 | shift 0/1 | shot <file.bmp> | drop <archive> | quit      (x, y in window pixels)
    struct ScriptedInput
    {
        int frame;
        std::string what, a, b;
    };
    std::vector<ScriptedInput> script;
    if (const char *in = getenv("XR_LAUNCHER_INPUT"))
    {
        FILE *f = fopen(in, "r");
        if (!f)
            return fprintf(stderr, "XR_LAUNCHER_INPUT: cannot read %s\n", in), 1;
        char line[512];
        while (fgets(line, sizeof line, f))
        {
            char what[64] = {}, a[256] = {}, b[64] = {};
            int fr = 0;
            if (line[0] != '#' && sscanf(line, "%d %63s %255s %63s", &fr, what, a, b) >= 2)
                script.push_back({fr, what, a, b});
        }
        fclose(f);
    }
    SDL_Keymod script_mods = SDL_KMOD_NONE;
    int frames = 0;
    bool quit = false;
    while (!quit)
    {
        for (const auto &si : script)
        {
            if (si.frame != frames)
                continue;
            SDL_Event ev{};
            const float x = float(atof(si.a.c_str())), y = float(atof(si.b.c_str()));
            if (si.what == "move" || si.what == "down" || si.what == "up" || si.what == "rdown" || si.what == "rup")
            {
                ev.type = SDL_EVENT_MOUSE_MOTION;
                ev.motion.windowID = SDL_GetWindowID(window);
                ev.motion.x = x, ev.motion.y = y;
                SDL_PushEvent(&ev);
                if (si.what != "move")
                {
                    SDL_Event bt{};
                    bt.type = si.what == "down" || si.what == "rdown" ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                    bt.button.windowID = SDL_GetWindowID(window);
                    bt.button.button = si.what[0] == 'r' ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
                    bt.button.down = bt.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                    bt.button.clicks = 1;
                    bt.button.x = x, bt.button.y = y;
                    SDL_PushEvent(&bt);
                }
            }
            else if (si.what == "wheel")
            {
                ev.type = SDL_EVENT_MOUSE_WHEEL;
                ev.wheel.windowID = SDL_GetWindowID(window);
                ev.wheel.y = float(atof(si.a.c_str()));
                SDL_PushEvent(&ev);
            }
            else if (si.what == "ctrl" || si.what == "shift")
            {
                const SDL_Keymod m = si.what == "ctrl" ? SDL_KMOD_LCTRL : SDL_KMOD_LSHIFT;
                script_mods = atoi(si.a.c_str()) ? SDL_Keymod(script_mods | m) : SDL_Keymod(script_mods & ~m);
                SDL_SetModState(script_mods);
                ev.type = atoi(si.a.c_str()) ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                ev.key.windowID = SDL_GetWindowID(window);
                ev.key.key = si.what == "ctrl" ? SDLK_LCTRL : SDLK_LSHIFT;
                ev.key.mod = script_mods;
                ev.key.down = ev.type == SDL_EVENT_KEY_DOWN;
                SDL_PushEvent(&ev);
            }
            else if (si.what == "key")
            {
                for (bool down : {true, false})
                {
                    SDL_Event k{};
                    k.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                    k.key.windowID = SDL_GetWindowID(window);
                    k.key.key = SDL_GetKeyFromName(si.a.c_str());
                    k.key.scancode = SDL_GetScancodeFromKey(k.key.key, nullptr);
                    k.key.mod = script_mods;
                    k.key.down = down;
                    SDL_PushEvent(&k);
                }
            }
            else if (si.what == "drop")
            {
                app.page = App::Mods;
                app.mods.offer_archive(si.a);
            }
            else if (si.what == "quit")
                quit = true;
        }
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) // an archive dropped on the window: installed from the Mods page
            {
                app.page = App::Mods;
                app.mods.offer_archive(e.drop.data);
            }
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                quit = !app.game_running; // keep the launcher while the game runs (crash report)
        }
        {
            std::lock_guard<std::mutex> g(app.pick_lock);
            if (!app.picked_folder.empty())
            {
                Config c = app.cfg;
                const bool ok = detect_gamma(app.picked_folder, c, app.gamma_error);
                if (ok)
                    app.gamma_error.clear();
                // a half found (Anomaly or GAMMA) is kept so the other folder can be chosen next
                if (c.anomaly_dir != app.cfg.anomaly_dir || c.mo2_dir != app.cfg.mo2_dir || ok)
                {
                    c.overlay_stamp.clear();
                    app.cfg = c;
                    save_config(app.cfg);
                }
                app.picked_folder.clear();
            }
        }
        app.poll_check();
        if (!app.task.running && app.want_play_after_overlay && app.task.ok)
        {
            app.want_play_after_overlay = false;
            app.play();
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        // navigation column
        ImGui::BeginChild("##nav", ImVec2(200 * scale, 0), ImGuiChildFlags_None);
        ImGui::Dummy(ImVec2(0, 16 * scale));
        for (auto [p, key] : {std::pair{App::Home, "home"}, {App::Mods, "mods"}, {App::Updates, "updates"}, {App::Settings, "settings"}})
        {
            ImGui::SetCursorPosX(12 * scale);
            if (ImGui::Selectable(tr(key), app.page == p, 0, ImVec2(176 * scale, 34 * scale)))
                app.page = p;
        }
        ImGui::EndChild();
        ImGui::SameLine(0, 0);
        ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28 * scale, 24 * scale));
        ImGui::Dummy(ImVec2(0, 8 * scale));
        ImGui::Indent(24 * scale);
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x - 24 * scale);
        if (app.page == App::Home)
            page_home(app, scale);
        else if (app.page == App::Mods)
            app.mods.draw(app.cfg, app.busy(), scale);
        else if (app.page == App::Updates)
            page_updates(app);
        else
            page_settings(app, window);
        ImGui::PopTextWrapPos();
        ImGui::Unindent();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::End();

        std::string crash_text;
        {
            std::lock_guard<std::mutex> g(app.pick_lock);
            crash_text = app.crash;
        }
        if (!crash_text.empty())
            ImGui::OpenPopup("crash");
        ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.8f, io.DisplaySize.y * 0.75f));
        if (ImGui::BeginPopupModal("crash", nullptr, ImGuiWindowFlags_NoResize))
        {
            ImGui::TextWrapped("%s", tr("crash"));
            ImGui::BeginChild("##report", ImVec2(0, -50 * scale), ImGuiChildFlags_Borders);
            ImGui::TextUnformatted(crash_text.c_str());
            ImGui::EndChild();
            if (ImGui::Button(tr("copy")))
                SDL_SetClipboardText(crash_text.c_str());
            ImGui::SameLine();
            if (ImGui::Button(tr("close")))
            {
                std::lock_guard<std::mutex> g(app.pick_lock);
                app.crash.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 19, 20, 18, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        for (const auto &si : script)
            if (si.frame == frames && si.what == "shot")
                if (SDL_Surface *s = SDL_RenderReadPixels(renderer, nullptr))
                {
                    SDL_SaveBMP(s, si.a.c_str());
                    SDL_DestroySurface(s);
                }
        if (!script.empty())
            ++frames;
        else if (shot && ++frames == 90 && !app.task.running && !app.check.running)
        {
            if (SDL_Surface *s = SDL_RenderReadPixels(renderer, nullptr))
            {
                SDL_SaveBMP(s, shot);
                SDL_DestroySurface(s);
            }
            quit = true;
        }
        else if (shot && frames >= 90)
            frames = 89; // wait for the update check to finish
        SDL_RenderPresent(renderer);
    }
    if (app.worker.joinable())
        app.worker.join();
    if (app.check_worker.joinable())
        app.check_worker.join();
    if (app.home_thumb)
        SDL_DestroyTexture(app.home_thumb);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
