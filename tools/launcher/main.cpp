// X-Ray native launcher: installs and updates the Linux build from GitHub releases, builds the Mod
// Organizer 2 overlay of the player's GAMMA install and starts the game. SDL3 + SDL_Renderer + Dear ImGui.
#include "core.h"
#include "gamma.h"
#include "mods_page.h"
#include "probe.h"
#include "assets.h"
#include "ui.h"
#include "xray_icon.h"

#include <SDL3/SDL.h>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include <algorithm>
#include <array>
#include <set>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <functional>
#include <sstream>
#include <mutex>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <ctime>
#include <map>
#include <string>
#include <thread>
#include <vector>

using namespace launcher;

namespace
{
    // ---- text: English or Russian (Settings; "auto" follows LANG) ----
    bool g_ru = false;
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
        g_ru = ru;
    }
    const char *tr(const char *key)
    {
        static const std::map<std::string, std::pair<const char *, const char *>> t = {
            {"play", {"Play", "Играть"}},
            {"nav_home", {"Dashboard", "Главная"}},
            {"nav_game", {"Game", "Игра"}},
            {"nav_about", {"About", "О программе"}},
            {"configure", {"Configure", "Настроить"}},
            {"engine", {"Engine", "Движок"}},
            {"channel", {"Channel", "Канал"}},
            {"sys", {"System", "Система"}},
            {"api", {"Graphics API", "Графический API"}},
            {"renderer", {"Renderer", "Рендерер"}},
            {"gpu", {"Graphics card", "Видеокарта"}},
            {"driver", {"Driver", "Драйвер"}},
            {"cpu", {"Processor", "Процессор"}},
            {"threads", {"threads", "потоков"}},
            {"ram", {"Memory", "Память"}},
            {"os", {"OS", "ОС"}},
            {"probing", {"Detecting the system...", "Определение системы..."}},
            {"r_ready", {"Ready: own Vulkan renderer", "Готов: собственный Vulkan-рендерер"}},
            {"r_rebuild", {"Ready, mods are rebuilt at start", "Готов, моды пересоберутся при запуске"}},
            {"no_engine", {"Engine not installed", "Движок не установлен"}},
            {"r_noengine", {"Engine not installed (Updates)", "Движок не установлен (Обновления)"}},
            {"r_nogamma", {"GAMMA folder not chosen (Game)", "Папка GAMMA не выбрана (Игра)"}},
            {"r_novk", {"No Vulkan device", "Нет устройства Vulkan"}},
            {"game_card", {"Game", "Игра"}},
            {"engine_build", {"Engine build", "Сборка движка"}},
            {"gamma_ver_tip", {"From gamma/version.txt of the Mod Organizer 2 folder.", "Из gamma/version.txt в папке Mod Organizer 2."}},
            {"modpack", {"Modpack", "Модпак"}},
            {"ov_need_title", {"The mod list changed", "Список модов изменился"}},
            {"game_sub", {"Engine versions, GAMMA folders and start options.", "Версии движка, папки GAMMA и параметры запуска."}},
            {"versions", {"Engine versions", "Версии движка"}},
            {"built", {"built", "собрана"}},
            {"switched", {"Now running: ", "Теперь запускается: "}},
            {"folders", {"Folders", "Папки"}},
            {"game_folder", {"Game folder", "Папка игры"}},
            {"game_folder_tip", {"The linked game: links to the winning file of every path, your saves and settings.",
                                 "Собранная игра: ссылки на итоговый файл каждого пути, ваши сохранения и настройки."}},
            {"open_game", {"Open the game folder", "Открыть папку игры"}},
            {"store_folder", {"Mods folder", "Папка модов"}},
            {"store_tip", {"Where the mods installed or changed by the launcher are kept. The mods of your MO2 are only linked from "
                           "here and take no space. Change moves everything already there.",
                           "Где хранятся моды, установленные или изменённые лаунчером. Моды вашего MO2 здесь только ссылки и места "
                           "не занимают. При смене всё уже установленное переносится."}},
            {"store_change", {"Change...", "Изменить..."}},
            {"store_default", {"Default place", "Место по умолчанию"}},
            {"store_moved", {"Mods folder: ", "Папка модов: "}},
            {"install_state", {"Installation", "Установка"}},
            {"st_engine", {"Engine", "Движок"}},
            {"st_overlay", {"Mod build", "Сборка модов"}},
            {"ov_ok", {"up to date", "актуальна"}},
            {"ov_need", {"out of date: rebuilt before the start", "устарела: пересоберётся перед запуском"}},
            {"ov_none", {"not built yet", "ещё не собрана"}},
            {"overlay_tip", {"Links the game folder again from Anomaly, the MO2 profile and mods.txt.",
                             "Заново связывает папку игры из Anomaly, профиля MO2 и mods.txt."}},
            {"verify", {"File check", "Проверка файлов"}},
            {"verify_run", {"Check files", "Проверить файлы"}},
            {"verify_tip", {"Looks for links of the game folder whose file is gone, and for the engine's executable.",
                            "Ищет ссылки папки игры, чей файл исчез, и исполняемый файл движка."}},
            {"verify_never", {"Not checked yet: links that lead nowhere appear when a mod folder is removed or moved after the build.",
                              "Ещё не проверялось: битые ссылки появляются, если папку мода удалили или перенесли после сборки."}},
            {"verify_ok", {"%zu files, %zu links: all in place", "%zu файлов, %zu ссылок: всё на месте"}},
            {"verify_bad", {"%zu of %zu links lead nowhere: rebuild the mods", "%zu из %zu ссылок никуда не ведут: пересоберите моды"}},
            {"links", {"Links", "Ссылки"}},
            {"bin_ok", {"executable in place", "исполняемый файл на месте"}},
            {"engine_bin_bad", {"the engine's executable is missing", "исполняемый файл движка не найден"}},
            {"cancel", {"Cancel", "Отмена"}},
            {"launch", {"Start options", "Параметры запуска"}},
            {"args_saved", {"Game arguments saved", "Аргументы игры сохранены"}},
            {"updates_sub", {"The GAMMA modpack and the releases of the native build on GitHub: install, switch back, read what changed.",
                             "Модпак GAMMA и выпуски нативной сборки на GitHub: установка, откат, список изменений."}},
            {"up_to_date", {"The newest version is installed", "Установлена последняя версия"}},
            {"pre", {"pre-release", "пре-релиз"}},
            {"notes_show", {"Show changes", "Показать изменения"}},
            {"notes_hide", {"Hide changes", "Скрыть изменения"}},
            {"about_sub", {"The native Linux build of X-Ray Monolith with its own Vulkan renderer.",
                           "Нативная Linux-сборка X-Ray Monolith с собственным Vulkan-рендерером."}},
            {"project", {"Project", "Проект"}},
            {"about_text", {"Runs S.T.A.L.K.E.R. Anomaly and G.A.M.M.A. natively on Linux, from your own GAMMA install.",
                            "Запускает S.T.A.L.K.E.R. Anomaly и G.A.M.M.A. нативно на Linux из вашей установки GAMMA."}},
            {"repo", {"Repository", "Репозиторий"}},
            {"source", {"Source code", "Исходный код"}},
            {"report_bug", {"Report a bug", "Сообщить об ошибке"}},
            {"licenses", {"Licenses", "Лицензии"}},
            {"open_licenses", {"Open the licenses folder", "Открыть папку лицензий"}},
            {"launcher_settings", {"Launcher", "Лаунчер"}},
            {"open_data", {"Open the data folder", "Открыть папку данных"}},
            {"desktop_done", {"Added to the applications menu", "Добавлено в меню приложений"}},
            {"desktop_fail", {"Could not write the menu entry", "Не удалось записать пункт меню"}},
            {"credits", {"Thanks", "Благодарности"}},
            {"credits_text", {"GSC Game World for X-Ray, the Anomaly team, Grokitach and the G.A.M.M.A. contributors, demonized for the multithreaded Monolith, and every mod author whose work the game is made of.",
                              "GSC Game World за X-Ray, команде Anomaly, Grokitach и авторам G.A.M.M.A., demonized за многопоточный Monolith и всем авторам модов, из работ которых состоит игра."}},
            {"mods_on", {"%zu of %zu mods enabled", "включено %zu из %zu модов"}},
            {"launcher", {"Launcher", "Лаунчер"}},
            {"data_dir", {"Data folder", "Папка данных"}},
            {"to_mods", {"Open the mod list", "Открыть список модов"}},
            {"no_gamma_short", {"GAMMA folder not chosen (Settings).", "Папка GAMMA не выбрана (Настройки)."}},
            {"overlay_need_short", {"Mods are rebuilt before the start.", "Перед запуском моды пересоберутся."}},
            {"playing", {"The game is running", "Игра запущена"}},
            {"updates", {"Updates", "Обновления"}},
            {"settings", {"Settings", "Настройки"}},
            {"home", {"Game", "Игра"}},
            {"version", {"Version", "Версия"}},
            {"last_save", {"Last save: ", "Последнее сохранение: "}},
            {"engine_title", {"Engine", "Движок"}},
            {"none", {"not installed", "не установлена"}},
            {"check", {"Check for updates", "Проверить обновления"}},
            {"install", {"Install", "Установить"}},
            {"installed", {"installed", "установлена"}},
            {"current", {"current", "текущая"}},
            {"use", {"Use this version", "Использовать"}},
            {"gm_title", {"G.A.M.M.A. modpack", "Модпак G.A.M.M.A."}},
            {"gm_install", {"Install GAMMA...", "Установить GAMMA..."}},
            {"gm_have", {"I already have it...", "Она у меня есть..."}},
            {"gm_none", {"GAMMA is not installed yet. The launcher can download and install Anomaly and GAMMA itself, no Windows programs needed.",
                         "GAMMA ещё не установлена. Лаунчер может сам скачать и установить Anomaly и GAMMA, программы Windows не нужны."}},
            {"gm_where", {"Anomaly and GAMMA will be installed in:", "Anomaly и GAMMA будут установлены в:"}},
            {"gm_where2", {"If the folder has other files in it, a STALKER-GAMMA folder is made inside.",
                           "Если в папке есть другие файлы, внутри будет создана папка STALKER-GAMMA."}},
            {"gm_space", {"%d GB needed, %.0f GB free", "Нужно %d ГБ, свободно %.0f ГБ"}},
            {"gm_save", {"Save space: delete the archives after unpacking", "Экономить место: удалять архивы после распаковки"}},
            {"gm_save_tip", {"100 GB instead of 150, but later updates download more.", "100 ГБ вместо 150, но обновления потом скачивают больше."}},
            {"gm_go", {"Install", "Установить"}},
            {"gm_unfinished", {"The installation in %s is not finished. What is already downloaded is kept.",
                               "Установка в %s не закончена. Всё, что уже скачано, сохранено."}},
            {"gm_up_unfinished", {"The last update was interrupted. Finish it before you play.",
                                  "Последнее обновление прервалось. Закончите его, прежде чем играть."}},
            {"gm_continue", {"Continue", "Продолжить"}},
            {"gm_check", {"Check GAMMA", "Проверить GAMMA"}},
            {"gm_update", {"Update GAMMA", "Обновить GAMMA"}},
            {"gm_latest", {"GAMMA is up to date", "Обновлений GAMMA нет"}},
            {"gm_changes", {"GAMMA has an update, parts changed: ", "Есть обновление GAMMA, изменённых частей: "}},
            {"gm_unknown", {"Another program installed this GAMMA, so its version is unknown. The first update goes through every add-on.",
                            "Эту GAMMA ставила другая программа, её версия неизвестна. Первое обновление проверит все дополнения."}},
            {"gm_note", {"Changes the GAMMA folder itself. Your mod list, MCM and game settings are kept, a copy of the lists is made first. "
                         "Saves are not touched. The old version cannot be brought back.",
                         "Меняет саму папку GAMMA. Ваш список модов, настройки MCM и игры остаются, перед началом делается копия списков. "
                         "Сохранения не затрагиваются. Вернуть старую версию нельзя."}},
            {"gm_by", {"Installed and updated with stalker-gamma-cli by FaithBeam (GPL-3.0).",
                       "Установка и обновление: программа stalker-gamma-cli, автор FaithBeam (GPL-3.0)."}},
            {"gm_browser", {"ModDB wants to see a browser. Open the page below in Chrome or Firefox and pass the check. Then press F12 and copy "
                            "two things: in Console, the answer to navigator.userAgent; in Application (Firefox: Storage) > Cookies > "
                            "moddb.com, the value of cf_clearance.",
                            "ModDB требует проверку через браузер. Откройте страницу ниже в Chrome или Firefox и пройдите её. Затем нажмите F12 и "
                            "скопируйте два значения: в Console ответ на navigator.userAgent; в Application (в Firefox Storage) > Cookies > "
                            "moddb.com значение cf_clearance."}},
            {"gm_browser_open", {"Open ModDB", "Открыть ModDB"}},
            {"gm_browser_note", {"Used for this download only, not saved.", "Используется только для этой загрузки и не сохраняется."}},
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
            {"smap", {"Shadow map size", "Размер карты теней"}},
            {"smap_default", {"2048 (default)", "2048 (по умолчанию)"}},
            {"smap_hint", {"Larger is sharper sun shadows at a GPU and video memory cost. Applies at the next start.",
                           "Больше — чётче тени от солнца, но дороже для видеокарты и видеопамяти. Применяется при следующем запуске."}},
            {"smap_saved", {"Shadow map size saved", "Размер карты теней сохранён"}},
            {"upscaling", {"Upscaling", "Масштабирование"}},
            {"up_off", {"Off", "Выкл."}},
            {"up_fsr", {"AMD FSR 3", "AMD FSR 3"}},
            {"up_fsr_fg", {"AMD FSR 3 + frame generation", "AMD FSR 3 + генерация кадров"}},
            {"up_other", {"Set in the game", "Задано в игре"}},
            {"up_dlss", {"NVIDIA DLSS", "NVIDIA DLSS"}},
            {"up_dlss_fg", {"NVIDIA DLSS + frame generation", "NVIDIA DLSS + генерация кадров"}},
            {"upscaling_hint", {"FSR and DLSS render at a lower resolution and rebuild the image (DLSS: NVIDIA RTX cards); frame generation adds an interpolated "
                                "frame between two real ones (smoother picture, a little more input delay). Same as Settings > "
                                "Video in the game. Applies at the next start.",
                                "FSR и DLSS рисуют в меньшем разрешении и восстанавливают картинку (DLSS: карты NVIDIA RTX); генерация кадров добавляет "
                                "промежуточный кадр между двумя настоящими (плавнее, чуть больше задержка ввода). То же, что "
                                "Настройки > Видео в игре. Применяется при следующем запуске."}},
            {"upscaling_saved", {"Upscaling saved", "Масштабирование сохранено"}},
            {"debug", {"Debug mode", "Режим отладки"}},
            {"debug_hint", {"Only on this computer. Starts the game with -dbg and lets you change the weather in it: PageUp / PageDown "
                            "(or Num+ / Num-) the weather, Insert / Delete (or Num* / Num/) the hour. A changed hour stays in your saves. "
                            "The mods are rebuilt at the next start.",
                            "Только на этом компьютере. Запускает игру с -dbg и даёт менять в ней погоду: PageUp / PageDown "
                            "(или Num+ / Num-) погода, Insert / Delete (или Num* / Num/) час. Изменённый час останется в сохранениях. "
                            "Моды пересоберутся при следующем запуске."}},
            {"texstream", {"Texture streaming", "Подгрузка текстур"}},
            {"texstream_2", {"Auto (cards up to 8 GB)", "Авто (карты до 8 ГБ)"}},
            {"texstream_1", {"On", "Включена"}},
            {"texstream_0", {"Off", "Выключена"}},
            {"texstream_hint", {"Loads sharp textures only for what is close: less stutter when video memory is short. Turn it off if "
                                "textures stay blurry. Applies at the next start.",
                                "Чёткие текстуры грузятся только для близкого: меньше рывков, когда не хватает видеопамяти. "
                                "Выключите, если текстуры остаются мыльными. Применяется при следующем запуске."}},
            {"texstream_saved", {"Texture streaming saved", "Подгрузка текстур сохранена"}},
            {"vrs", {"Variable rate shading", "Переменная частота шейдинга"}},
            {"vrs_hint", {"Draws soft full-screen effects (ambient occlusion, fog, bloom, reflections, screen-space shadows) "
                          "at a coarser rate: about 10 % less GPU time, edges stay sharp. Only GPUs with fragment shading "
                          "rate (NVIDIA Turing and newer, AMD RDNA 2 and newer); others ignore it. Applies at the next start.",
                          "Рисует мягкие полноэкранные эффекты (затенение, туман, свечение, отражения, экранные тени) "
                          "с меньшей частотой: около 10 % времени видеокарты, края остаются чёткими. Только видеокарты с "
                          "fragment shading rate (NVIDIA Turing и новее, AMD RDNA 2 и новее); остальные игнорируют. "
                          "Применяется при следующем запуске."}},
            {"vrs_saved", {"Shading rate saved", "Частота шейдинга сохранена"}},
            {"shader_set", {"X-Ray Native Realistic graphics (in development)", "Графика X-Ray Native Realistic (в разработке)"}},
            {"shader_set_hint", {"The engine's own light, sky, rain, water and shadows instead of those of your shader mods; what it does not "
                                 "have still comes from the mods. Its settings are in the game: Settings > Video > Realistic. "
                                 "Applies at the next game start.",
                                 "Собственные свет, небо, дождь, вода и тени движка вместо шейдерных модов; чего в наборе нет, по-прежнему "
                                 "берётся из модов. Настройки в игре: Настройки > Видео > Реалистик. Включается при следующем запуске игры."}},
            {"shader_set_saved", {"Saved: takes effect at the next game start", "Сохранено: заработает при следующем запуске игры"}},
            {"scope_real", {"Realistic scope", "Реалистичный прицел"}},
            {"scope_saved", {"Scope setting saved", "Настройка прицела сохранена"}},
            {"scope_fine", {"Details", "Подробнее"}},
            {"scope_reset", {"Reset strengths", "Сбросить силу эффектов"}},
            {"scope_strength_hint", {"1.00 = as tuned, 0 = off. Applies at the next start (or in the console).",
                                     "1.00 = как настроено, 0 = выключено. Применяется при следующем запуске (или в консоли)."}},
            {"r__true_pip", {"Scope picture every frame (true PiP)", "Картинка прицела каждый кадр (true PiP)"}},
            {"r__scope_pip_3dss", {"3DSS scopes as PiP", "Прицелы 3DSS как PiP"}},
            {"r__scope_true_mag", {"True magnification", "Настоящая кратность"}},
            {"r__scope_axis", {"Scope view along the barrel", "Вид прицела по оси ствола"}},
            {"g_scope_breath", {"Breathing and weapon sway", "Дыхание и покачивание оружия"}},
            {"r__scope_eye", {"Eye behind the scope (exit pupil shadow, smear)", "Глаз за прицелом (тень выходного зрачка, смаз)"}},
            {"r__scope_light", {"Light through the scope", "Свет через прицел"}},
            {"r__scope_dof", {"Focus depth", "Глубина резкости"}},
            {"r__scope_parallax", {"Parallax", "Параллакс"}},
            {"r__scope_glare", {"Sun glare", "Блики от солнца"}},
            {"g_scope_sway_breath", {"Breathing sway", "Покачивание от дыхания"}},
            {"g_scope_sway_tremor", {"Hand tremor", "Дрожь рук"}},
            {"g_scope_sway_pulse", {"Pulse", "Пульс"}},
            {"g_scope_inertia", {"Weapon inertia", "Инерция оружия"}},
            {"g_scope_hold_time", {"Breath hold time (walk key)", "Задержка дыхания (клавиша шага)"}},
            {"r__scope_eye_k", {"Eye lag and smear", "Отставание глаза и смаз"}},
            {"r__scope_dof_k", {"Focus blur", "Размытие вне фокуса"}},
            {"r__scope_glare_k", {"Glare strength", "Сила бликов"}},
            {"r__scope_objective", {"Objective, mm (0 = auto)", "Объектив, мм (0 = авто)"}},
            {"scope_breath_key", {"Breath hold key", "Клавиша задержки дыхания"}},
            {"scope_breath_walk", {"Walk key (default)", "Клавиша шага (по умолчанию)"}},
            {"shader_cache", {"Clear shader cache", "Очистить кэш шейдеров"}},
            {"shader_cache_tip", {"Deletes the compiled shaders; the game compiles them again at the next start, which then takes longer.",
                                  "Удаляет скомпилированные шейдеры; игра скомпилирует их заново при следующем запуске, он будет дольше."}},
            {"shader_cache_done", {"Shader cache cleared", "Кэш шейдеров очищен"}},
            {"shader_cache_failed", {"Could not clear the shader cache: ", "Не удалось очистить кэш шейдеров: "}},
            {"desktop", {"Add to applications menu", "Добавить в меню приложений"}},
            {"crash", {"The game crashed. The report below helps to fix it — attach it to a bug report.",
                       "Игра вылетела. Отчёт ниже помогает это исправить — приложите его к сообщению об ошибке."}},
            {"copy", {"Copy report", "Скопировать отчёт"}},
            {"copy_discord", {"Copy for Discord", "Скопировать для Discord"}},
            {"open_logs", {"Open the logs folder", "Открыть папку логов"}},
            {"close", {"Close", "Закрыть"}},
            {"mods", {"Mods", "Моды"}},
            {"no_releases", {"No releases found yet.", "Релизов пока нет."}},
            {"profile", {"MO2 profile", "Профиль MO2"}},
            {"lang", {"Language / Язык", "Язык / Language"}},
            {"lang_auto", {"Automatic", "Автоматически"}},
            {"game_args", {"Game arguments", "Аргументы игры"}},
            {"game_args_hint", {"Added after -nointro at every start, e.g. -dbg (debug mode). \"Quotes\" keep spaces.",
                                "Добавляются после -nointro при каждом запуске, например -dbg (режим отладки). \"Кавычки\" сохраняют пробелы."}},
        };
        auto it = t.find(key);
        return it == t.end() ? key : (g_ru ? it->second.second : it->second.first);
    }

    // status texts of core.cpp in the UI language
    std::string tr_status(std::string s)
    {
        if (!g_ru)
            return s;
        static const std::pair<const char *, const char *> parts[] = {
            {"checking for updates", "проверка обновлений"},
            {"downloading the GAMMA installer", "загрузка установщика GAMMA"}, {"GAMMA is already there: ", "GAMMA там уже есть: "},
            {"reading GAMMA's list of add-ons", "чтение списка дополнений GAMMA"}, {"GAMMA is installed: ", "GAMMA установлена: "},
            {"making a backup of the mod lists", "копия списков модов"}, {"GAMMA is updated", "GAMMA обновлена"},
            {", your changes to the mod list kept: ", ", сохранено ваших изменений в списке модов: "}, {"in place: ", "уже есть: "},
            {"not enough free space: ", "не хватает места: "}, {" GB needed, ", " ГБ нужно, "}, {" GB free", " ГБ свободно"},
            {" is not empty: choose another folder", " не пуста: выберите другую папку"},
            {"GAMMA's mod list could not be read", "не удалось прочитать список модов GAMMA"}, {"cancelled", "остановлено"},
            {"downloading ", "загрузка "}, {"verifying ", "проверка "}, {"verifying", "проверка файла"},
            {"unpacking failed", "ошибка распаковки"}, {"unpacking", "распаковка"}, {"installed ", "установлена "}, {"reading the mod list", "чтение списка модов"},
            {"scanning ", "сканирование: "}, {" layers", " слоёв"}, {"linking ", "создание ссылок: "}, {"ready: ", "готово: "},
            {" files from ", " файлов из "}, {" files", " файлов"}, {"cannot reach GitHub", "нет связи с GitHub"},
            {"moving the mods folder", "перенос папки модов"}, {"copying ", "копирование: "},
            {"removing the old mods folder", "удаление старой папки модов"},
            {"download failed", "ошибка загрузки"}, {"checksum mismatch: the download is damaged", "контрольная сумма не совпала: файл повреждён"}};
        for (const auto &[en, ru] : parts)
            for (size_t at; (at = s.find(en)) != std::string::npos;)
                s.replace(at, strlen(en), ru);
        return s;
    }

    void open_folder(const fs::path &p)
    {
        std::error_code ec;
        fs::create_directories(p, ec);
        SDL_OpenURL(("file://" + p.string()).c_str());
    }

    std::string gb(uint64_t bytes)
    {
        char b[32];
        snprintf(b, sizeof b, "%.1f GB", double(bytes) / double(1ull << 30));
        return b;
    }

    // a folder as people write it: ~ for the home folder
    std::string short_path(const std::string &p)
    {
        const char *home = getenv("HOME");
        const size_t n = home ? strlen(home) : 0;
        return n > 1 && p.compare(0, n, home) == 0 && (p.size() == n || p[n] == '/') ? "~" + p.substr(n) : p;
    }

    std::string date_time(int64_t t)
    {
        const std::time_t tt = std::time_t(t);
        std::tm tm{};
        localtime_r(&tt, &tm);
        char when[32];
        std::strftime(when, sizeof when, "%Y-%m-%d  %H:%M", &tm);
        return when;
    }

    struct App
    {
        Config cfg = load_config();
        Task task;
        std::thread worker;
        std::vector<Release> releases;
        bool releases_loaded = false;
        enum Page { Home, Game, Mods, Updates, About } page = Home;
        ModsPage mods;
        SDL_Renderer *renderer = nullptr;
        std::string gamma_error;
        std::string crash;
        std::atomic<bool> game_running{false};
        std::atomic<int> game_exit{0};
        int64_t game_started = 0;
        std::string picked_folder; // from the folder dialog (SDL thread)
        std::string picked_store;  // a new mods folder from its dialog (SDL thread); "\n" = the default place
        bool store_moving = false; // move_store runs on the worker
        // GAMMA's installation and updates (gamma.h)
        gamma::State gamma;
        gamma::Options gamma_options;
        bool gamma_job = false;    // the worker installs or updates GAMMA
        bool gamma_task = false;   // `task` speaks of GAMMA: its card shows it, not the page
        std::string picked_gamma;  // where to install, from its dialog (SDL thread)
        std::string gamma_target;  // the same, waiting for the player's yes
        Task gamma_check;          // the update check has a thread of its own, as the engine's
        std::thread gamma_check_worker;
        gamma::State gamma_found; // of the check
        bool gamma_check_manual = false;
        std::mutex pick_lock;
        bool want_play_after_overlay = false;

        // the update check has a thread of its own: a slow GitHub must not hold up Play
        Task check;
        std::thread check_worker;
        std::vector<Release> fetched; // written by check_worker before check.running turns false
        bool check_manual = false;    // started from the button: its failure is a notification
        std::string announced;        // the newer release a notification was shown for

        // this computer and a loading screen, read once on a thread at start
        std::thread probe_worker;
        std::atomic<bool> probe_done{false};
        probe::System sys;                // written before probe_done
        probe::Picture backdrop_px;                       // likewise
        SDL_Texture *backdrop = nullptr;
        SDL_Texture *logo = nullptr; // the application icon (xray_icon.h); nullptr until the first frame or if it fails
        bool logo_tried = false;

        // the dashboard's data, read again every few seconds (the game writes saves while the launcher is open)
        double home_read_at = -100.0;
        probe::Game game_info;
        bool home_have_save = false;
        saves::Save home_save;
        std::string home_profile;
        size_t home_mods = 0, home_on = 0;
        SDL_Texture *home_banner = nullptr; // the last save's screenshot behind the hero when no loading screen is found
        std::string home_thumb_for; // name and time of the save the textures show

        // the file check of the Game page
        std::thread verify_worker;
        std::atomic<bool> verify_running{false}, verify_cancel{false};
        std::atomic<float> verify_progress{0.f};
        probe::Check verify_result; // written before verify_running turns false
        bool verify_have = false, verify_seen = true;

        bool task_was_running = false;
        std::set<std::string> notes_open; // releases whose notes are unfolded ("-tag": folded by the player)

        bool busy() const { return task.running || game_running; }

        void start(std::function<void()> job)
        {
            if (worker.joinable())
                worker.join();
            task.ok = false;
            gamma_task = gamma_job;
            task.progress = -1.f;
            {
                std::lock_guard<std::mutex> g(task.lock);
                task.error.clear();
                task.status.clear();
            }
            task.running = true;
            worker = std::thread(std::move(job));
        }

        void check_updates(bool manual = false)
        {
            if (check.running)
                return;
            if (check_worker.joinable())
                check_worker.join();
            check_manual = manual;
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
            if (!check.ok && check_manual)
            {
                std::lock_guard<std::mutex> g(check.lock);
                ui::toast(ui::Tone::Warn, tr_status(check.error));
            }
            else if (check.ok && !releases.empty() && version_newer(releases.front().tag, cfg.version) && announced != releases.front().tag)
            {
                announced = releases.front().tag;
                ui::toast(ui::Tone::Info, std::string(tr("newer")) + releases.front().tag);
            }
            else if (check.ok && check_manual)
                ui::toast(ui::Tone::Success, tr("up_to_date"));
        }
        void install_gamma(const std::string &folder)
        {
            gamma_start([this, folder] { gamma::install(task, cfg, folder, gamma_options, gamma); });
        }
        void update_gamma()
        {
            gamma_start([this] { gamma::update(task, cfg, gamma_options, gamma); });
        }
        void gamma_start(std::function<void()> job)
        {
            gamma.cancel = false;
            gamma.needs_browser = false;
            gamma_job = true;
            gamma_options.save_space = cfg.gamma_save_space;
            start(std::move(job));
        }
        void check_gamma(bool manual)
        {
            if (gamma_check.running || busy() || cfg.mo2_dir.empty() || cfg.anomaly_dir.empty())
                return;
            if (gamma_check_worker.joinable())
                gamma_check_worker.join();
            gamma_check_manual = manual;
            gamma_check.ok = false;
            gamma_found.cancel = false;
            {
                std::lock_guard<std::mutex> g(gamma_check.lock);
                gamma_check.error.clear();
                gamma_check.status.clear();
            }
            gamma_check.running = true;
            gamma_check_worker = std::thread([this, c = cfg] { gamma::check(gamma_check, c, gamma_found); });
        }
        void poll_gamma()
        {
            if (!gamma_check.running && gamma_check_worker.joinable())
            {
                gamma_check_worker.join();
                std::lock_guard<std::mutex> g(gamma_check.lock);
                if (!gamma_check.ok && gamma_check_manual)
                    ui::toast(ui::Tone::Warn, tr_status(gamma_check.error));
                else if (gamma_check.ok && gamma_check_manual && gamma_found.changes.empty())
                    ui::toast(ui::Tone::Success, tr("gm_latest"));
            }
            if (gamma_job && !task.running)
            {
                gamma_job = false;
                home_read_at = -100;
                if (task.ok)
                {
                    gamma_found.checked = false;
                    gamma_found.changes.clear();
                    gamma_options = {}; // the browser's cookie is not kept
                    gamma_error.clear();
                    if (!cfg.mo2_dir.empty())
                        mods.load(cfg, true); // the page held the old lists open
                }
            }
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
            // a copy: the Game page may edit cfg (game arguments) while the game runs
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

        void start_probe()
        {
            probe_worker = std::thread([this] {
                sys = probe::system();
                probe::backdrop(game_dir(), mo2_copy_dir() / "mods", backdrop_px);
                probe_done = true;
            });
        }
        // on the UI thread: the backdrop's texture once the probe is done
        void poll_probe()
        {
            if (!probe_done || backdrop || backdrop_px.rgba.empty() || !renderer)
                return;
            backdrop = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, backdrop_px.width, backdrop_px.height);
            if (backdrop)
            {
                SDL_SetTextureScaleMode(backdrop, SDL_SCALEMODE_LINEAR);
                if (!SDL_UpdateTexture(backdrop, nullptr, backdrop_px.rgba.data(), backdrop_px.width * 4))
                    SDL_DestroyTexture(backdrop), backdrop = nullptr;
            }
            std::vector<uint8_t>().swap(backdrop_px.rgba);
        }

        void verify()
        {
            if (verify_running)
                return;
            if (verify_worker.joinable())
                verify_worker.join();
            verify_cancel = false;
            verify_running = true;
            verify_seen = false;
            verify_worker = std::thread([this, c = cfg] {
                verify_result = probe::verify(c, verify_cancel, verify_progress);
                verify_running = false;
            });
        }

        // notifications for the jobs that ended since the last frame
        void notify()
        {
            if (task_was_running && !task.running)
            {
                std::lock_guard<std::mutex> g(task.lock);
                if (task.ok && !task.status.empty())
                    ui::toast(ui::Tone::Success, tr_status(task.status));
                else if (!task.ok && !task.error.empty())
                    ui::toast(ui::Tone::Error, tr_status(task.error));
                if (!verify_running && verify_seen)
                    verify_have = false; // the task may have rebuilt what was checked
            }
            task_was_running = task.running;
            if (!verify_running && !verify_seen && verify_worker.joinable())
            {
                verify_worker.join();
                verify_seen = true;
                const auto &r = verify_result;
                verify_have = r.error != "cancelled";
                char line[256];
                if (!verify_have)
                    return;
                if (!r.error.empty())
                    ui::toast(ui::Tone::Error, r.error);
                else if (r.broken)
                {
                    // the mod list is the same, but the files behind the links are gone: rebuild before the start
                    if (!task.running && !cfg.overlay_stamp.empty())
                    {
                        cfg.overlay_stamp.clear();
                        save_config(cfg);
                    }
                    snprintf(line, sizeof line, tr("verify_bad"), r.broken, r.links);
                    ui::toast(ui::Tone::Warn, line);
                }
                else if (!r.engine_ok)
                    ui::toast(ui::Tone::Warn, tr("engine_bin_bad"));
                else
                {
                    snprintf(line, sizeof line, tr("verify_ok"), r.files, r.links);
                    ui::toast(ui::Tone::Success, line);
                }
            }
        }

        void stop()
        {
            verify_cancel = true;
            gamma.cancel = true;
            gamma_found.cancel = true;
            for (std::thread *t : {&worker, &check_worker, &probe_worker, &verify_worker, &gamma_check_worker})
                if (t->joinable())
                    t->join();
            for (SDL_Texture *t : {home_banner, backdrop})
                if (t)
                    SDL_DestroyTexture(t);
        }
    };

    void SDLCALL on_store_folder(void *userdata, const char *const *files, int)
    {
        auto *app = static_cast<App *>(userdata);
        if (files && files[0])
        {
            std::lock_guard<std::mutex> g(app->pick_lock);
            app->picked_store = files[0];
        }
    }

    void SDLCALL on_gamma_folder(void *userdata, const char *const *files, int)
    {
        auto *app = static_cast<App *>(userdata);
        if (files && files[0])
        {
            std::lock_guard<std::mutex> g(app->pick_lock);
            app->picked_gamma = files[0];
        }
    }

    void SDLCALL on_folder(void *userdata, const char *const *files, int)
    {
        auto *app = static_cast<App *>(userdata);
        if (files && files[0])
        {
            std::lock_guard<std::mutex> g(app->pick_lock);
            app->picked_folder = files[0];
        }
    }

    float sc() { return ui::scale(); }

    // a job's progress, or its last error or status line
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
            ui::progress(task.progress, status.c_str());
        else if (!error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kError);
            ImGui::TextWrapped("%s", error.c_str());
            ImGui::PopStyleColor();
        }
        else if (!status.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kText2);
            ImGui::TextWrapped("%s", status.c_str());
            ImGui::PopStyleColor();
        }
    }

    void wrapped(const ImVec4 &color, const char *text)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    }

    // the two ways to a GAMMA, for a player without one
    void gamma_choice(App &a, SDL_Window *window, float height = 0.f)
    {
        ImGui::BeginDisabled(a.busy());
        if (ui::button(tr("gm_install"), ui::Kind::Primary, ImVec2(0, height), nullptr, ui::Icon::Updates))
            SDL_ShowOpenFolderDialog(on_gamma_folder, &a, window, nullptr, false);
        ui::beside(tr("gm_have"), ui::Icon::Folder);
        if (ui::button(tr("gm_have"), ui::Kind::Secondary, ImVec2(0, height), nullptr, ui::Icon::Folder))
            SDL_ShowOpenFolderDialog(on_folder, &a, window, nullptr, false);
        ImGui::EndDisabled();
    }

    // GAMMA's card: install, continue, check, update, and what ModDB asks for
    void card_gamma(App &a, SDL_Window *window, float w)
    {
        if (ui::card_begin("##gamma", w, 0, tr("gm_title")))
        {
            const bool have = !a.cfg.mo2_dir.empty() && !a.cfg.anomaly_dir.empty(), begun = !a.cfg.gamma_root.empty();
            // the configuration belongs to the worker while it runs
            const bool half = !a.gamma_job && !begun && have && gamma::update_unfinished(a.cfg);
            char line[1200];
            if (a.gamma_job)
            {
                progress_line(a.task);
                ImGui::BeginDisabled(a.gamma.cancel);
                if (ui::button(tr("cancel"), ui::Kind::Secondary))
                    a.gamma.cancel = true;
                ImGui::EndDisabled();
            }
            else if (begun || half)
            {
                snprintf(line, sizeof line, tr("gm_unfinished"), short_path(a.cfg.gamma_root).c_str());
                wrapped(ui::kWarn, begun ? line : tr("gm_up_unfinished"));
                if (a.gamma_task)
                    progress_line(a.task);
                if (!a.gamma.needs_browser)
                {
                    ImGui::BeginDisabled(a.busy());
                    if (ui::button(tr("gm_continue"), ui::Kind::Primary))
                        begun ? a.install_gamma(a.cfg.gamma_root) : a.update_gamma();
                    if (begun)
                    {
                        ui::beside(tr("gm_have"));
                        if (ui::button(tr("gm_have"), ui::Kind::Secondary))
                            SDL_ShowOpenFolderDialog(on_folder, &a, window, nullptr, false);
                    }
                    ImGui::EndDisabled();
                }
            }
            else if (!have)
            {
                wrapped(ui::kText2, tr("gm_none"));
                if (a.gamma_task)
                    progress_line(a.task);
                gamma_choice(a, window);
            }
            else
            {
                const bool found = !a.gamma_check.running && a.gamma_found.checked && !a.gamma_found.changes.empty();
                const bool unknown = found && a.gamma_found.changes.front().name == "G.A.M.M.A.";
                ImGui::BeginDisabled(a.busy() || a.gamma_check.running);
                if (found)
                {
                    snprintf(line, sizeof line, "%s%zu", tr("gm_changes"), a.gamma_found.changes.size());
                    wrapped(ui::kAccent, unknown ? tr("gm_unknown") : line);
                    if (!unknown && ImGui::BeginChild("##changes", ImVec2(0, std::min<size_t>(a.gamma_found.changes.size(), 8) * ImGui::GetTextLineHeightWithSpacing())))
                        for (const gamma::Change &c : a.gamma_found.changes)
                            ImGui::TextColored(ui::kText2, "%s  %s", c.status == "Added" ? "+" : c.status == "Removed" ? "-" : "~",
                                               (c.name.empty() ? c.to : c.name).c_str());
                    if (!unknown)
                        ImGui::EndChild();
                    wrapped(ui::kText3, tr("gm_note"));
                    if (ui::button(tr("gm_update"), ui::Kind::Primary, ImVec2(0, 0), nullptr, ui::Icon::Updates))
                        a.update_gamma();
                    ImGui::SameLine();
                }
                if (ui::button(tr("gm_check"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Refresh))
                    a.check_gamma(true);
                ImGui::EndDisabled();
                if (a.gamma_check.running)
                {
                    ImGui::SameLine(0, 14 * sc());
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10 * sc());
                    ui::spinner(8.f);
                }
                else if (a.gamma_found.checked && !found)
                {
                    ImGui::SameLine(0, 14 * sc());
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (40 * sc() - ImGui::GetTextLineHeight()) / 2);
                    ImGui::TextColored(ui::kText2, "%s", tr("gm_latest"));
                }
                if (a.gamma_task)
                    progress_line(a.task);
            }
            if (!a.gamma_job && a.gamma.needs_browser)
            {
                static char cookie[4096], agent[1024];
                wrapped(ui::kText2, tr("gm_browser"));
                if (ui::button(tr("gm_browser_open"), ui::Kind::Secondary))
                    SDL_OpenURL("https://www.moddb.com/downloads/start/277404/all");
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                ImGui::InputTextWithHint("##agent", "navigator.userAgent", agent, sizeof agent);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                ImGui::InputTextWithHint("##cookie", "cf_clearance", cookie, sizeof cookie, ImGuiInputTextFlags_Password);
                wrapped(ui::kText3, tr("gm_browser_note"));
                ImGui::BeginDisabled(a.busy() || !*cookie || !*agent);
                if (ui::button(tr("gm_continue"), ui::Kind::Primary))
                {
                    a.gamma_options.cookie = strncmp(cookie, "cf_clearance=", 13) ? std::string("cf_clearance=") + cookie : cookie;
                    a.gamma_options.user_agent = agent;
                    memset(cookie, 0, sizeof cookie);
                    begun ? a.install_gamma(a.cfg.gamma_root) : a.update_gamma();
                }
                ImGui::EndDisabled();
            }
            ImGui::TextColored(ui::kText3, "%s", tr("gm_by"));
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, 4 * sc()));
    }

    // asked before the first byte: the place and the room it takes
    void gamma_dialog(App &a)
    {
        if (a.gamma_target.empty())
            return;
        ImGui::OpenPopup("gamma");
        ImGui::SetNextWindowSize(ImVec2(std::min(620 * sc(), ImGui::GetIO().DisplaySize.x * 0.9f), 0));
        if (!ImGui::BeginPopupModal("gamma", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize))
            return;
        wrapped(ui::kText2, tr("gm_where"));
        wrapped(ui::kText, short_path(a.gamma_target).c_str());
        wrapped(ui::kText3, tr("gm_where2"));
        ImGui::Dummy(ImVec2(0, 4 * sc()));
        std::error_code ec;
        const fs::space_info space = fs::space(a.gamma_target, ec);
        const int need = a.cfg.gamma_save_space ? 100 : 150;
        const double free = ec ? 0. : double(space.available) / 1e9;
        ImGui::TextColored(free < need ? ui::kError : ui::kText, tr("gm_space"), need, free);
        if (ImGui::Checkbox(tr("gm_save"), &a.cfg.gamma_save_space))
            save_config(a.cfg);
        wrapped(ui::kText3, tr("gm_save_tip"));
        ImGui::Dummy(ImVec2(0, 4 * sc()));
        const bool go = ui::button(tr("gm_go"), ui::Kind::Primary);
        ImGui::SameLine();
        if (const bool no = ui::button(tr("cancel"), ui::Kind::Secondary); go || no)
        {
            if (go)
            {
                a.page = App::Updates;
                a.install_gamma(a.gamma_target);
            }
            a.gamma_target.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // the banner's backdrop when there is no loading screen: the save's 128 px thumbnail scaled up
    // (bilinear) and blurred on the CPU, so it is soft whatever filtering the renderer does
    SDL_Texture *banner_texture(SDL_Renderer *renderer, const fs::path &dds)
    {
        std::ifstream f(dds, std::ios::binary);
        std::ostringstream ss;
        ss << f.rdbuf();
        int w = 0, h = 0;
        std::vector<uint8_t> src;
        std::string err;
        if (!f || !saves::decode_dds(ss.str(), w, h, src, err))
            return nullptr;
        constexpr int N = 256;
        std::vector<float> img(size_t(N) * N * 3), tmp(img.size());
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                const float fx = (float(x) + 0.5f) * float(w) / N - 0.5f, fy = (float(y) + 0.5f) * float(h) / N - 0.5f;
                const int x0 = std::clamp(int(std::floor(fx)), 0, w - 1), y0 = std::clamp(int(std::floor(fy)), 0, h - 1);
                const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
                const float tx = std::clamp(fx - float(x0), 0.f, 1.f), ty = std::clamp(fy - float(y0), 0.f, 1.f);
                for (int c = 0; c < 3; ++c)
                {
                    auto at = [&](int xx, int yy) { return float(src[(size_t(yy) * size_t(w) + size_t(xx)) * 4 + size_t(c)]); };
                    img[(size_t(y) * N + size_t(x)) * 3 + size_t(c)] =
                        (at(x0, y0) * (1 - tx) + at(x1, y0) * tx) * (1 - ty) + (at(x0, y1) * (1 - tx) + at(x1, y1) * tx) * ty;
                }
            }
        constexpr int R = 3; // two passes of a separable box blur ~ a soft gaussian
        for (int pass = 0; pass < 2; ++pass)
            for (int dir = 0; dir < 2; ++dir)
            {
                for (int y = 0; y < N; ++y)
                    for (int x = 0; x < N; ++x)
                        for (int c = 0; c < 3; ++c)
                        {
                            float sum = 0;
                            for (int k = -R; k <= R; ++k)
                            {
                                const int xx = dir == 0 ? std::clamp(x + k, 0, N - 1) : x, yy = dir == 1 ? std::clamp(y + k, 0, N - 1) : y;
                                sum += img[(size_t(yy) * N + size_t(xx)) * 3 + size_t(c)];
                            }
                            tmp[(size_t(y) * N + size_t(x)) * 3 + size_t(c)] = sum / (2 * R + 1);
                        }
                img.swap(tmp);
            }
        std::vector<uint8_t> out(size_t(N) * N * 4, 255);
        for (size_t i = 0; i < size_t(N) * N; ++i)
            for (size_t c = 0; c < 3; ++c)
                out[i * 4 + c] = uint8_t(std::clamp(img[i * 3 + c], 0.f, 255.f));
        SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, N, N);
        if (tex && !SDL_UpdateTexture(tex, nullptr, out.data(), N * 4))
        {
            SDL_DestroyTexture(tex);
            return nullptr;
        }
        if (tex)
            SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
        return tex;
    }

    void read_home(App &a)
    {
        if (ImGui::GetTime() - a.home_read_at > 3.0)
        {
            a.home_read_at = ImGui::GetTime();
            a.game_info = probe::game(a.cfg);
            const auto list = saves::list(game_dir() / "appdata" / "savedgames");
            a.home_have_save = !list.empty();
            if (a.home_have_save)
                a.home_save = list.front();
            a.home_mods = a.home_on = 0;
            a.home_profile.clear();
            mo2::Instance inst;
            mo2::Profile prof;
            std::string err;
            if (!a.cfg.mo2_dir.empty() && prepare_mo2(a.cfg, nullptr, err) && inst.open(mo2_copy_dir(), err))
            {
                if (prof.load(inst, a.cfg.profile, err))
                {
                    a.home_profile = a.cfg.profile;
                    for (const auto &e : prof.list.entries)
                        if (!e.separator())
                            ++a.home_mods, a.home_on += e.enabled();
                }
            }
        }
        const std::string key = a.home_have_save ? a.home_save.name + "@" + std::to_string(a.home_save.time) : "";
        if (a.renderer && key != a.home_thumb_for)
        {
            for (SDL_Texture **t : {&a.home_banner})
                if (*t)
                    SDL_DestroyTexture(*t), *t = nullptr;
            a.home_thumb_for = key;
            if (a.home_have_save)
            {
                fs::path d = a.home_save.scop;
                d.replace_extension(".dds");
                a.home_banner = banner_texture(a.renderer, d);
            }
        }
    }

    bool newer_release(const App &a)
    {
        return a.releases_loaded && !a.releases.empty() && version_newer(a.releases.front().tag, a.cfg.version);
    }

    // the build channel of the version in use: the release's flag when GitHub listed it, else the tag
    std::string channel(const App &a)
    {
        for (const Release &r : a.releases)
            if (r.tag == a.cfg.version)
                return r.prerelease ? "pre-release" : "stable";
        for (const char *c : {"alpha", "beta", "rc"})
            if (a.cfg.version.find(c) != std::string::npos)
                return c;
        return a.cfg.version.empty() ? "—" : "local";
    }


    // the label column of a card: the widest of its labels and a gap
    float label_width(std::initializer_list<const char *> labels)
    {
        float w = 0;
        for (const char *l : labels)
            w = std::max(w, ImGui::CalcTextSize(l).x);
        return w + 22 * sc();
    }

    // the columns of a card grid for the available width
    int columns(float width, float min_card)
    {
        return std::max(1, std::min(3, int((width + ui::kGap * sc()) / ((min_card + ui::kGap) * sc()))));
    }

    // ---------------------------------------------------------------- navigation
    void draw_nav(App &a)
    {
        const float w = 236 * sc();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ui::kBg2);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::BeginChild("##nav", ImVec2(w, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleVar();
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();

        // the wordmark, brought to its size on the screen in halves so that it stays sharp
        const float lw = 176 * sc(), lh = lw / 4, lx = wp.x + 24 * sc(), ly = wp.y + 26 * sc();
        if (!a.logo_tried && a.renderer)
        {
            a.logo_tried = true;
            SDL_Surface *png = SDL_LoadPNG_IO(SDL_IOFromConstMem(kWordmarkPng, sizeof kWordmarkPng), true);
            const int want = std::max(1, int(lw * ImGui::GetIO().DisplayFramebufferScale.x));
            while (png && png->w > want)
            {
                const int w2 = std::max(want, png->w / 2);
                SDL_Surface *less = SDL_ScaleSurface(png, w2, w2 / 4, SDL_SCALEMODE_LINEAR);
                SDL_DestroySurface(png);
                png = less;
            }
            if (png)
            {
                a.logo = SDL_CreateTextureFromSurface(a.renderer, png);
                SDL_DestroySurface(png);
            }
            if (!a.logo)
                fprintf(stderr, "launcher wordmark: %s\n", SDL_GetError());
        }
        if (a.logo)
            dl->AddImage(ImTextureID(intptr_t(a.logo)), ImVec2(lx, ly), ImVec2(lx + lw, ly + lh));

        ImGui::SetCursorScreenPos(ImVec2(wp.x, ly + lh + 30 * sc()));
        struct Item
        {
            App::Page page;
            ui::Icon icon;
            const char *key;
        };
        for (const Item &it : {Item{App::Home, ui::Icon::Dashboard, "nav_home"}, {App::Game, ui::Icon::Game, "nav_game"},
                               {App::Mods, ui::Icon::Mods, "mods"}, {App::Updates, ui::Icon::Updates, "updates"},
                               {App::About, ui::Icon::About, "nav_about"}})
        {
            const bool dot = (it.page == App::Updates && newer_release(a)) || (it.page == App::Home && a.game_running);
            if (ui::nav_item(it.key, it.icon, tr(it.key), a.page == it.page, dot, it.page == App::Home ? ui::kOk : ui::kAccent))
                a.page = it.page;
        }

        // the bottom: the version, and what the game will run on
        ImGui::PushFont(ui::font(ui::Font::Small));
        ImGui::SetCursorScreenPos(ImVec2(lx, wp.y + ws.y - 20 * sc() - 2 * ImGui::GetTextLineHeightWithSpacing()));
        ImGui::BeginGroup();
        ImGui::TextColored(ui::kText2, "%s", a.cfg.version.empty() ? tr("no_engine") : (channel(a) == "local" ? a.cfg.version : a.cfg.version + "  " + channel(a)).c_str());
        if (a.probe_done)
            ImGui::TextColored(a.sys.vulkan ? ui::kText3 : ui::kError, "%s",
                               !a.sys.vulkan ? tr("r_novk") : a.sys.gpus.empty() ? "Vulkan" : a.sys.gpus.front().name.c_str());
        ImGui::EndGroup();
        ImGui::PopFont();
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    // ---------------------------------------------------------------- dashboard
    // the logo's sight over the picture; it closes in while the pointer is on Play
    void sight(ImDrawList *dl, ImVec2 c, float r, float aim)
    {
        const ImU32 col = ui::u32(ui::mix(ui::kText, ui::kAccent, aim), 0.28f + 0.5f * aim);
        const float t = 1.5f * sc(), ring = r * (1.f - 0.16f * aim);
        for (int i = 0; i < 4; ++i)
        {
            const float mid = (float(i) + 0.5f) * 1.5707963f, dx = i == 0 ? 1.f : i == 2 ? -1.f : 0.f, dy = i == 1 ? 1.f : i == 3 ? -1.f : 0.f;
            dl->PathArcTo(c, ring, mid - 0.62f, mid + 0.62f, 32);
            dl->PathStroke(col, 0, t);
            const float in = ring * 0.62f, out = ring * 1.22f;
            dl->AddLine(ImVec2(c.x + dx * in, c.y + dy * in), ImVec2(c.x + dx * out, c.y + dy * out), col, t);
        }
        dl->AddCircleFilled(c, 2.f * sc(), col);
    }

    // the top of the home page, from edge to edge: a loading screen of the player's own game, what is
    // installed, and Play
    void hero(App &a, SDL_Window *window, float h)
    {
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 start = ImGui::GetCursorScreenPos();
        const ImVec2 p0(ImGui::GetWindowPos().x, start.y - 28 * sc()), p1(start.x + ImGui::GetContentRegionAvail().x + 32 * sc(), p0.y + h);
        const float w = p1.x - p0.x;
        dl->PushClipRect(p0, p1, false);
        if (SDL_Texture *bg = a.backdrop ? a.backdrop : a.home_banner)
        {
            // cover: the picture's aspect kept, cropped to the banner
            float tw = 0, th = 0;
            SDL_GetTextureSize(bg, &tw, &th);
            const float img = a.backdrop ? a.backdrop_px.aspect : tw / std::max(th, 1.f), box = w / h;
            ImVec2 uv0(0, 0), uv1(1, 1);
            if (img > box)
                uv0.x = 0.5f - box / img / 2, uv1.x = 0.5f + box / img / 2;
            else
                uv0.y = 0.5f - img / box / 2, uv1.y = 0.5f + img / box / 2;
            dl->AddImage(ImTextureID(intptr_t(bg)), p0, p1, uv0, uv1, ui::u32(ImVec4(1, 1, 1, 1)));
        }
        else
            dl->AddRectFilledMultiColor(p0, p1, ui::u32(ui::kBg), ui::u32(ui::kRaised), ui::u32(ui::kBg), ui::u32(ui::kBg));
        // it goes over into the page below; darker on the left, where the text is
        const ImU32 full = ui::u32(ui::kBg), most = ui::u32(ui::kBg, 0.74f), none = ui::u32(ui::kBg, 0.f);
        dl->AddRectFilledMultiColor(p0, ImVec2(p0.x + w * 0.75f, p1.y), most, none, none, most);
        dl->AddRectFilledMultiColor(ImVec2(p0.x, p0.y + h * 0.35f), p1, none, none, full, full);
        static float aim = 0.f;
        sight(dl, ImVec2(p0.x + w * 0.76f, p0.y + h * 0.42f), h * 0.23f, aim);
        dl->PopClipRect();

        // from the bottom up: Play, the lines above it, the title
        const float bh = 60 * sc(), line = ImGui::GetTextLineHeightWithSpacing(), title = ImGui::GetFontSize() * 60 / 18;
        const bool have = !a.cfg.mo2_dir.empty() && !a.cfg.anomaly_dir.empty(), ready = have && !a.cfg.version.empty();
        const float by = p1.y - 34 * sc() - bh;
        std::string about;
        if (!have)
            about = tr("gm_none");
        else if (a.home_have_save)
            about = std::string(tr("last_save")) + a.home_save.title + ", " + date_time(a.home_save.time);
        const float room = ImGui::GetContentRegionAvail().x;
        const float lines = std::max(line, ImGui::CalcTextSize(about.c_str(), nullptr, false, room).y + ImGui::GetStyle().ItemSpacing.y);
        ImGui::SetCursorScreenPos(ImVec2(start.x, by - 24 * sc() - lines - title));
        ImGui::BeginGroup();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 4 * sc()));
        ImGui::PushFont(ui::font(ui::Font::Hero));
        ImGui::TextUnformatted(have ? ("G.A.M.M.A. " + a.game_info.gamma).c_str() : "S.T.A.L.K.E.R.");
        ImGui::PopFont();
        ImGui::PopStyleVar();
        wrapped(ui::kText, about.c_str());
        ImGui::EndGroup();

        ImGui::SetCursorScreenPos(ImVec2(start.x, by));
        if (!have)
        {
            // nothing to play yet: the place of Play is for getting the game (an unfinished install has its card below)
            if (!a.gamma_job && a.cfg.gamma_root.empty())
                gamma_choice(a, window, bh);
            aim = ui::anim(ImGui::GetID("aim"), 0.f, 9.f);
            ImGui::SetCursorScreenPos(ImVec2(start.x, p1.y));
            return ImGui::Dummy(ImVec2(0, 0));
        }
        ImGui::BeginDisabled(a.busy() || !ready);
        if (ui::button((std::string(a.game_running ? tr("playing") : tr("play")) + "##play").c_str(), ui::Kind::Primary, ImVec2(220 * sc(), bh),
                       ready ? nullptr : tr("r_noengine"), a.game_running ? ui::Icon::None : ui::Icon::Play))
            a.play();
        aim = ui::anim(ImGui::GetItemID() + 1, (ImGui::IsItemHovered() && ready) || a.game_running ? 1.f : 0.f, 9.f);
        ImGui::EndDisabled();
        ImGui::SameLine(0, 12 * sc());
        if (ui::button(tr("configure"), ui::Kind::Secondary, ImVec2(0, bh), nullptr, ui::Icon::Gear))
            a.page = App::Game;
        ImGui::SameLine(0, 26 * sc());
        ImGui::BeginGroup();
        const float two = 2 * ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.y;
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, by + (bh - two) / 2));
        if (newer_release(a) && !a.game_running)
        {
            ImGui::Text("%s%s", tr("newer"), a.releases.front().tag.c_str());
            ImGui::BeginDisabled(a.busy());
            if (ui::button(tr("install"), ui::Kind::Ghost, ImVec2(0, ImGui::GetTextLineHeight()), nullptr, ui::Icon::Updates))
                a.install(a.releases.front());
            ImGui::EndDisabled();
        }
        else if (have && overlay_needed(a.cfg))
        {
            ImGui::TextUnformatted(tr("ov_need_title"));
            ImGui::TextColored(ui::kText2, "%s", tr("overlay_need_short"));
        }
        ImGui::EndGroup();
        ImGui::SetCursorScreenPos(ImVec2(start.x, p1.y));
        ImGui::Dummy(ImVec2(0, 0));
    }

    void renderer_state(const App &a, std::string &text, ImVec4 &dot)
    {
        if (!a.game_info.engine_installed)
            text = tr("r_noengine"), dot = ui::kWarn;
        else if (a.cfg.mo2_dir.empty() || a.cfg.anomaly_dir.empty())
            text = tr("r_nogamma"), dot = ui::kWarn;
        else if (a.probe_done && !a.sys.vulkan)
            text = tr("r_novk"), dot = ui::kError;
        else if (overlay_needed(a.cfg))
            text = tr("r_rebuild"), dot = ui::kWarn;
        else
            text = tr("r_ready"), dot = ui::kOk;
    }

    void card_system(App &a, float w, float h)
    {
        const float lw = label_width({tr("api"), tr("renderer"), tr("gpu"), tr("driver"), tr("cpu"), tr("ram"), tr("os")}) + 14 * sc();
        if (ui::card_begin("##sys", w, h, tr("sys")))
        {
            if (!a.probe_done)
            {
                ui::spinner(8.f);
                ImGui::SameLine();
                ImGui::TextColored(ui::kText2, "%s", tr("probing"));
            }
            else
            {
                const probe::System &s = a.sys;
                ui::status(tr("api"), s.vulkan ? "Vulkan " + s.instance_api : s.vulkan_error, s.vulkan ? ui::kOk : ui::kError, lw);
                std::string rs;
                ImVec4 rd;
                renderer_state(a, rs, rd);
                ui::status(tr("renderer"), rs, rd, lw);
                std::string all;
                for (const auto &g : s.gpus)
                    all += g.name + "  (" + g.type + ", " + g.driver + ", Vulkan " + g.api + ")\n";
                ui::field(tr("gpu"), s.gpus.empty() ? std::string("—") : s.gpus.front().name, lw, ui::kText, all.empty() ? nullptr : all.c_str());
                ui::field(tr("driver"), s.gpus.empty() ? std::string("—") : s.gpus.front().driver, lw, ui::kText);
                ui::field(tr("cpu"), s.cpu.empty() ? "—" : s.cpu + "  ·  " + std::to_string(s.threads) + " " + tr("threads"), lw, ui::kText);
                ui::field(tr("ram"), s.ram ? gb(s.ram) : "—", lw, ui::kText);
                const std::string kernel = "Linux " + s.kernel;
                ui::field(tr("os"), s.os.empty() ? kernel : s.os, lw, ui::kText, s.kernel.empty() ? nullptr : kernel.c_str());
            }
        }
        ui::card_end();
    }

    void card_game(App &a, float w, float h)
    {
        const float lw = label_width({tr("engine_build"), "Anomaly", "GAMMA", tr("modpack"), tr("mods")}) + 14 * sc();
        if (ui::card_begin("##gamecard", w, h, tr("game_card")))
        {
            const probe::Game &g = a.game_info;
            const std::string build = g.engine_installed ? g.engine + "  ·  " + g.engine_built : tr("none");
            ui::status(tr("engine_build"), build, g.engine_installed ? ui::kOk : ui::kWarn, lw);
            ui::field("Anomaly", g.anomaly.empty() ? "—" : g.anomaly, lw, ui::kText);
            ui::field("GAMMA", g.gamma.empty() ? "—" : g.gamma, lw, ui::kText, tr("gamma_ver_tip"));
            ui::status(tr("modpack"), a.home_profile.empty() ? tr("r_nogamma") : a.home_profile, a.home_profile.empty() ? ui::kWarn : ui::kOk, lw);
            if (a.home_mods)
            {
                char line[96];
                snprintf(line, sizeof line, tr("mods_on"), a.home_on, a.home_mods);
                ui::field(tr("mods"), line, lw, ui::kText);
                ImGui::Dummy(ImVec2(0, 2 * sc()));
                ui::progress(float(a.home_on) / float(a.home_mods), nullptr, 4 * sc());
            }
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            if (ui::button(tr("to_mods"), ui::Kind::Ghost, ImVec2(0, ImGui::GetTextLineHeight() + 4 * sc())))
                a.page = App::Mods;
        }
        ui::card_end();
    }

    void page_home(App &a, SDL_Window *window)
    {
        read_home(a);
        const float w = ImGui::GetContentRegionAvail().x;
        hero(a, window, std::clamp(ImGui::GetWindowHeight() * 0.57f, 340 * sc(), 620 * sc()));
        if ((a.cfg.mo2_dir.empty() || a.cfg.anomaly_dir.empty()) && (a.gamma_job || !a.cfg.gamma_root.empty() || a.gamma_task))
            card_gamma(a, window, w);
        if (!a.gamma_task || !(a.cfg.mo2_dir.empty() || a.cfg.anomaly_dir.empty()))
            progress_line(a.task);
        ImGui::Dummy(ImVec2(0, 4 * sc()));

        const float gap = ui::kGap * sc();
        const int cols = std::min(2, columns(w, 330));
        const float cw = (w - gap * float(cols - 1)) / float(cols);
        card_system(a, cw, 0);
        if (cols > 1)
            ImGui::SameLine(0, gap);
        else
            ImGui::Dummy(ImVec2(0, gap / 2));
        card_game(a, cw, 0);
    }

    // ---------------------------------------------------------------- game management
    std::string built_date(const std::string &tag)
    {
        std::error_code ec;
        const auto t = fs::last_write_time(versions_dir() / tag / "bin" / "xray_vk", ec);
        if (ec)
            return {};
        const auto sys = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
        return date_time(int64_t(std::chrono::system_clock::to_time_t(sys))).substr(0, 10);
    }

    void page_game(App &a, SDL_Window *window)
    {
        read_home(a);
        ui::page_header(tr("nav_game"), tr("game_sub"));
        const float w = ImGui::GetContentRegionAvail().x, gap = ui::kGap * sc();
        const float lw = label_width({"GAMMA (MO2)", tr("game_folder"), tr("st_engine"), tr("st_overlay"), tr("links"),
                                      tr("game_args"), tr("smap"), tr("upscaling"), tr("texstream")}) + 14 * sc();
        const bool two = w > 900 * sc();
        const float cw = two ? (w - gap) / 2 : w;

        ImGui::BeginGroup(); // left column
        if (ui::card_begin("##versions", cw, 0, tr("versions")))
        {
            const auto local = installed_versions();
            if (local.empty())
                ImGui::TextColored(ui::kText2, "%s", tr("none"));
            // the date column after the widest tag
            float tag_w = lw;
            ImGui::PushFont(ui::font(ui::Font::Strong));
            for (const std::string &v : local)
                tag_w = std::max(tag_w, ImGui::CalcTextSize(v.c_str()).x + 40 * sc());
            ImGui::PopFont();
            for (const std::string &v : local)
            {
                ImGui::PushID(v.c_str());
                const bool cur = v == a.cfg.version;
                const float row_y = ImGui::GetCursorPosY();
                ImGui::AlignTextToFramePadding();
                ImGui::PushFont(ui::font(ui::Font::Strong));
                ImGui::TextColored(cur ? ui::kText : ui::kText2, "%s", v.c_str());
                ImGui::PopFont();
                ImGui::SameLine(ImGui::GetCursorStartPos().x + tag_w);
                const std::string built = built_date(v);
                if (!built.empty())
                    ImGui::TextColored(ui::kText3, "%s %s", tr("built"), built.c_str());
                ImGui::SameLine(ImGui::GetCursorStartPos().x + tag_w + ImGui::CalcTextSize(tr("built")).x + 120 * sc());
                if (cur)
                {
                    ImGui::SetCursorPosY(row_y + (ImGui::GetFrameHeight() - ImGui::GetTextLineHeight()) / 2);
                    ui::badge(tr("current"), ui::kOk);
                }
                else
                {
                    ImGui::BeginDisabled(a.busy());
                    if (ui::button(tr("use"), ui::Kind::Secondary, ImVec2(0, ImGui::GetFrameHeight())))
                    {
                        a.cfg.version = v;
                        save_config(a.cfg);
                        a.home_read_at = -100;
                        ui::toast(ui::Tone::Success, std::string(tr("switched")) + v);
                    }
                    ImGui::EndDisabled();
                }
                ImGui::SetCursorPosY(row_y + ImGui::GetFrameHeightWithSpacing() + 2 * sc()); // every row as tall as one with a button
                ImGui::PopID();
            }
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            if (ui::button(tr("check"), ui::Kind::Ghost, ImVec2(0, ImGui::GetTextLineHeight() + 4 * sc())))
            {
                a.page = App::Updates;
                a.check_updates(true);
            }
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, gap / 2));
        if (ui::card_begin("##folders", cw, 0, tr("folders")))
        {
            ui::field("Anomaly", short_path(a.cfg.anomaly_dir), lw, ui::kSilver);
            ui::field("GAMMA (MO2)", short_path(a.cfg.mo2_dir), lw, ui::kSilver);
            ui::field(tr("game_folder"), short_path(game_dir().string()), lw, ui::kSilver, tr("game_folder_tip"));
            if (!a.gamma_error.empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kError);
                ImGui::TextWrapped("%s", a.gamma_error.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            ImGui::BeginDisabled(a.busy());
            if (ui::button(tr("choose"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Folder))
                SDL_ShowOpenFolderDialog(on_folder, &a, window, nullptr, false);
            ImGui::EndDisabled();
            ui::beside(tr("open_game"), ui::Icon::Link);
            if (ui::button(tr("open_game"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Link))
                open_folder(game_dir());
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            ui::field(tr("store_folder"), short_path(mo2_copy_dir().string()), lw, ui::kSilver, tr("store_tip"));
            ImGui::BeginDisabled(a.busy() || a.mods.job_busy);
            if (ui::button(tr("store_change"), ui::Kind::Secondary))
                SDL_ShowOpenFolderDialog(on_store_folder, &a, window, nullptr, false);
            if (!a.cfg.store_dir.empty())
            {
                ui::beside(tr("store_default"));
                if (ui::button(tr("store_default"), ui::Kind::Ghost))
                {
                    std::lock_guard<std::mutex> g(a.pick_lock);
                    a.picked_store = "\n";
                }
            }
            ImGui::EndDisabled();
            if (a.store_moving)
                progress_line(a.task);
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, gap / 2));
        if (ui::card_begin("##verify", cw, 0, tr("verify")))
        {
            if (a.verify_running)
            {
                char pct[32];
                snprintf(pct, sizeof pct, "%d %%", int(a.verify_progress * 100));
                ui::progress(a.verify_progress, pct);
                if (ui::button(tr("cancel"), ui::Kind::Ghost, ImVec2(0, ImGui::GetTextLineHeight() + 4 * sc())))
                    a.verify_cancel = true;
            }
            else
            {
                if (!a.verify_have)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, ui::kText2);
                    ImGui::TextWrapped("%s", tr("verify_never"));
                    ImGui::PopStyleColor();
                }
                else
                {
                    const probe::Check &r = a.verify_result;
                    char line[256];
                    if (!r.error.empty())
                        ui::status(tr("verify"), r.error, ui::kError, lw);
                    else
                    {
                        if (r.broken)
                            snprintf(line, sizeof line, tr("verify_bad"), r.broken, r.links);
                        else
                            snprintf(line, sizeof line, tr("verify_ok"), r.files, r.links);
                        ui::status(tr("links"), line, r.broken ? ui::kWarn : ui::kOk, lw);
                        for (const auto &e : r.examples)
                            ImGui::TextColored(ui::kText3, "    %s", e.c_str());
                    }
                    ui::status(tr("st_engine"), tr(r.engine_ok ? "bin_ok" : "engine_bin_bad"), r.engine_ok ? ui::kOk : ui::kWarn, lw);
                }
                ImGui::Dummy(ImVec2(0, 2 * sc()));
                ImGui::BeginDisabled(a.busy());
                if (ui::button(tr("verify_run"), ui::Kind::Secondary, ImVec2(0, 0), tr("verify_tip"), ui::Icon::Check))
                    a.verify();
                ImGui::EndDisabled();
            }
        }
        ui::card_end();
        ImGui::EndGroup();

        if (two)
            ImGui::SameLine(0, gap);
        else
            ImGui::Dummy(ImVec2(0, gap / 2));

        ImGui::BeginGroup(); // right column
        if (ui::card_begin("##state", cw, 0, tr("install_state")))
        {
            const probe::Game &g = a.game_info;
            ui::status(tr("st_engine"), g.engine_installed ? g.engine + "  ·  " + g.engine_built : tr("none"), g.engine_installed ? ui::kOk : ui::kWarn, lw);
            std::error_code ec;
            const bool built = fs::is_directory(game_dir() / "gamedata", ec) || !a.cfg.overlay_stamp.empty();
            const bool gamma = !a.cfg.mo2_dir.empty() && !a.cfg.anomaly_dir.empty();
            const bool stale = gamma && overlay_needed(a.cfg);
            ui::status(tr("st_overlay"), !gamma ? tr("r_nogamma") : !built ? tr("ov_none") : stale ? tr("ov_need") : tr("ov_ok"),
                       !gamma || !built || stale ? ui::kWarn : ui::kOk, lw);
            ui::field("Anomaly", g.anomaly.empty() ? "—" : g.anomaly, lw, ui::kText);
            ui::field("GAMMA", g.gamma.empty() ? "—" : g.gamma, lw, ui::kText, tr("gamma_ver_tip"));
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            progress_line(a.task);
            ImGui::BeginDisabled(a.busy() || !gamma);
            if (ui::button(tr("overlay"), ui::Kind::Secondary, ImVec2(0, 0), tr("overlay_tip"), ui::Icon::Refresh))
                a.overlay(false);
            ImGui::EndDisabled();
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, gap / 2));
        if (ui::card_begin("##launch", cw, 0, tr("launch")))
        {
            static char args_buf[1024];
            static bool args_loaded = false;
            if (!args_loaded)
            {
                snprintf(args_buf, sizeof args_buf, "%s", a.cfg.game_args.c_str());
                args_loaded = true;
            }
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ui::kText2, "%s", tr("game_args"));
            ImGui::SameLine(ImGui::GetCursorStartPos().x + lw);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGui::InputTextWithHint("##args", "-dbg", args_buf, sizeof args_buf);
            // saved when the field is left, not on every key press
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                a.cfg.game_args = args_buf;
                save_config(a.cfg);
                ui::toast(ui::Tone::Info, tr("args_saved"));
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
            ImGui::TextWrapped("%s", tr("game_args_hint"));
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ui::kText2, "%s", tr("smap"));
            ImGui::SameLine(ImGui::GetCursorStartPos().x + lw);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            const std::string smap_now = a.cfg.smap && a.cfg.smap != 2048 ? std::to_string(a.cfg.smap) : tr("smap_default");
            if (ImGui::BeginCombo("##smap", smap_now.c_str()))
            {
                for (const int size : kShadowMapSizes)
                {
                    const std::string label = size == 2048 ? tr("smap_default") : std::to_string(size);
                    const bool current = (a.cfg.smap ? a.cfg.smap : 2048) == size;
                    if (ImGui::Selectable(label.c_str(), current) && !current)
                    {
                        a.cfg.smap = size == 2048 ? 0 : size;
                        save_config(a.cfg);
                        ui::toast(ui::Tone::Info, tr("smap_saved"));
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
            ImGui::TextWrapped("%s", tr("smap_hint"));
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(0, 2 * sc()));
            // the game rewrites user.ltx when it quits: a change made while it runs would be lost
            ImGui::BeginDisabled(a.game_running);
            {
                // the player's user.ltx is the setting: what the game menu changed shows here too
                const fs::path user_ltx = game_dir() / "appdata" / "user.ltx";
                const Upscaling now = read_upscaling(user_ltx);
                // DLSS needs an NVIDIA RTX card, its frame generation an RTX 40 or newer (the engine checks again and
                // falls back); offered only when the probe saw one, or when user.ltx already chose it
                int rtx = 0; // series of the newest RTX card: 20, 30, 40, 50
                if (a.probe_done)
                    for (const probe::Gpu &g : a.sys.gpus)
                        if (const size_t at = g.name.find("RTX "); at != std::string::npos && g.name.find("NVIDIA") != std::string::npos)
                            rtx = std::max(rtx, atoi(g.name.c_str() + at + 4) / 100);
                std::vector<std::pair<Upscaling, const char *>> kModes = {
                    {Upscaling::Off, "up_off"}, {Upscaling::Fsr, "up_fsr"}, {Upscaling::FsrFrameGeneration, "up_fsr_fg"}};
                if (rtx >= 20 || now == Upscaling::Dlss || now == Upscaling::DlssFrameGeneration)
                    kModes.push_back({Upscaling::Dlss, "up_dlss"});
                if (rtx >= 40 || now == Upscaling::DlssFrameGeneration)
                    kModes.push_back({Upscaling::DlssFrameGeneration, "up_dlss_fg"});
                const char *now_label = "up_other";
                for (const auto &[mode, key] : kModes)
                    if (mode == now)
                        now_label = key;
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(ui::kText2, "%s", tr("upscaling"));
                ImGui::SameLine(ImGui::GetCursorStartPos().x + lw);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                if (ImGui::BeginCombo("##upscaling", tr(now_label)))
                {
                    for (const auto &[mode, key] : kModes)
                        if (ImGui::Selectable(tr(key), mode == now) && mode != now)
                        {
                            std::string error;
                            if (write_upscaling(user_ltx, mode, error))
                                ui::toast(ui::Tone::Info, tr("upscaling_saved"));
                            else
                                ui::toast(ui::Tone::Error, error);
                        }
                    ImGui::EndCombo();
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                ImGui::TextWrapped("%s", tr("upscaling_hint"));
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            {
                // r__tex_stream 0 off, 1 on, 2 (the engine's default) by the card's memory
                const fs::path user_ltx = game_dir() / "appdata" / "user.ltx";
                static const std::pair<const char *, const char *> modes[] = {
                    {"2", "texstream_2"}, {"1", "texstream_1"}, {"0", "texstream_0"}};
                const std::string now = read_ltx_string(user_ltx, "r__tex_stream");
                const char *now_label = "texstream_2";
                for (const auto &[value, key] : modes)
                    if (now == value)
                        now_label = key;
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(ui::kText2, "%s", tr("texstream"));
                ImGui::SameLine(ImGui::GetCursorStartPos().x + lw);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
                if (ImGui::BeginCombo("##texstream", tr(now_label)))
                {
                    for (const auto &[value, key] : modes)
                        if (ImGui::Selectable(tr(key), key == now_label) && key != now_label)
                        {
                            std::string error;
                            if (write_ltx_string(user_ltx, "r__tex_stream", value, error))
                                ui::toast(ui::Tone::Info, tr("texstream_saved"));
                            else
                                ui::toast(ui::Tone::Error, error);
                        }
                    ImGui::EndCombo();
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                ImGui::TextWrapped("%s", tr("texstream_hint"));
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            {
                const fs::path user_ltx = game_dir() / "appdata" / "user.ltx";
                bool vrs = read_vrs(user_ltx);
                if (ImGui::Checkbox(tr("vrs"), &vrs))
                {
                    std::string error;
                    if (write_vrs(user_ltx, vrs, error))
                        ui::toast(ui::Tone::Info, tr("vrs_saved"));
                    else
                        ui::toast(ui::Tone::Error, error);
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                ImGui::TextWrapped("%s", tr("vrs_hint"));
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            {
                // the engine's own shader set; its details are in the game's menu (extras/linux_gamma modxml_xrn_options.script)
                const fs::path user_ltx = game_dir() / "appdata" / "user.ltx";
                bool on = read_ltx_string(user_ltx, "r__shader_set") == "realistic";
                if (ImGui::Checkbox(tr("shader_set"), &on))
                {
                    std::string error;
                    if (write_ltx_string(user_ltx, "r__shader_set", on ? "realistic" : "mods", error))
                        ui::toast(ui::Tone::Info, tr("shader_set_saved"));
                    else
                        ui::toast(ui::Tone::Error, error);
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                ImGui::TextWrapped("%s", tr("shader_set_hint"));
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            if (std::error_code dec; fs::is_directory(developer_dir() / "gamedata", dec))
            {
                if (ImGui::Checkbox(tr("debug"), &a.cfg.debug))
                    save_config(a.cfg);
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                ImGui::TextWrapped("%s", tr("debug_hint"));
                ImGui::PopStyleColor();
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            {
                // one switch for the whole realistic scope: true PiP and every part of it together
                const fs::path user_ltx = game_dir() / "appdata" / "user.ltx";
                static const char *const scope_keys[] = {"r__true_pip", "r__scope_pip_3dss", "r__scope_true_mag",
                    "r__scope_axis", "g_scope_breath", "r__scope_eye", "r__scope_light", "r__scope_dof",
                    "r__scope_parallax", "r__scope_glare"};
                bool on = true;
                for (const char *key : scope_keys)
                    on = on && read_ltx_flag(user_ltx, key);
                if (ImGui::Checkbox(tr("scope_real"), &on))
                {
                    std::string error;
                    bool ok = true;
                    for (const char *key : scope_keys)
                        ok = ok && write_ltx_flag(user_ltx, key, on, error);
                    if (ok)
                        ui::toast(ui::Tone::Info, tr("scope_saved"));
                    else
                        ui::toast(ui::Tone::Error, error);
                }
                if (ImGui::TreeNode(tr("scope_fine")))
                {
                    for (const char *key : scope_keys)
                    {
                        bool part = read_ltx_flag(user_ltx, key);
                        if (ImGui::Checkbox(tr(key), &part))
                        {
                            std::string error;
                            if (write_ltx_flag(user_ltx, key, part, error))
                                ui::toast(ui::Tone::Info, tr("scope_saved"));
                            else
                                ui::toast(ui::Tone::Error, error);
                        }
                    }
                    ImGui::Dummy(ImVec2(0, 2 * sc()));
                    struct Strength
                    {
                        const char *key;
                        float def, most;
                        const char *format;
                    };
                    static const Strength strengths[] = {{"g_scope_sway_breath", 1.f, 3.f, "%.2f"},
                        {"g_scope_sway_tremor", 1.f, 3.f, "%.2f"}, {"g_scope_sway_pulse", 1.f, 3.f, "%.2f"},
                        {"g_scope_inertia", 1.f, 3.f, "%.2f"}, {"g_scope_hold_time", 1.f, 3.f, "%.2f"},
                        {"r__scope_eye_k", 1.f, 3.f, "%.2f"}, {"r__scope_dof_k", 1.f, 3.f, "%.2f"},
                        {"r__scope_glare_k", 1.f, 3.f, "%.2f"}, {"r__scope_objective", 0.f, 80.f, "%.0f"}};
                    // the value being dragged: user.ltx is written once, when the slider is let go
                    static std::map<std::string, float> dragging;
                    float sw = 0.f;
                    for (const Strength &s : strengths)
                        sw = std::max(sw, label_width({tr(s.key)}));
                    sw += 14 * sc();
                    const float slider_w = ImGui::GetContentRegionAvail().x - sw;
                    for (const Strength &s : strengths)
                    {
                        const auto d = dragging.find(s.key);
                        float v = d != dragging.end() ? d->second : read_ltx_float(user_ltx, s.key, s.def);
                        ImGui::AlignTextToFramePadding();
                        ImGui::TextColored(ui::kText2, "%s", tr(s.key));
                        ImGui::SameLine(ImGui::GetCursorStartPos().x + sw);
                        ImGui::SetNextItemWidth(std::max(slider_w, 80.f * sc()));
                        if (ImGui::SliderFloat((std::string("##") + s.key).c_str(), &v, 0.f, s.most, s.format, ImGuiSliderFlags_AlwaysClamp))
                            dragging[s.key] = v;
                        if (ImGui::IsItemDeactivatedAfterEdit())
                        {
                            std::string error;
                            if (write_ltx_float(user_ltx, s.key, v, error))
                                ui::toast(ui::Tone::Info, tr("scope_saved"));
                            else
                                ui::toast(ui::Tone::Error, error);
                            dragging.erase(s.key);
                        }
                    }
                    {
                        // the key that holds the breath while aimed (engine g_scope_breath_key, a bind key name)
                        static const std::pair<const char *, const char *> keys[] = {{"default", nullptr},
                            {"kLSHIFT", "Left Shift"}, {"kLMENU", "Left Alt"}, {"kLCONTROL", "Left Ctrl"},
                            {"kCAPITAL", "Caps Lock"}, {"kSPACE", "Space"}, {"kZ", "Z"}, {"kX", "X"}, {"kC", "C"},
                            {"kV", "V"}, {"mouse3", "Mouse 3 (wheel)"}, {"mouse4", "Mouse 4"}, {"mouse5", "Mouse 5"}};
                        std::string now = read_ltx_string(user_ltx, "g_scope_breath_key");
                        if (now.empty())
                            now = "default";
                        const char *now_label = now.c_str();
                        for (const auto &k : keys)
                            if (now == k.first)
                                now_label = k.second ? k.second : tr("scope_breath_walk");
                        ImGui::AlignTextToFramePadding();
                        ImGui::TextColored(ui::kText2, "%s", tr("scope_breath_key"));
                        ImGui::SameLine(ImGui::GetCursorStartPos().x + sw);
                        ImGui::SetNextItemWidth(std::max(slider_w, 80.f * sc()));
                        if (ImGui::BeginCombo("##breath_key", now_label))
                        {
                            for (const auto &k : keys)
                            {
                                const char *label = k.second ? k.second : tr("scope_breath_walk");
                                if (ImGui::Selectable(label, now == k.first))
                                {
                                    std::string error;
                                    if (write_ltx_string(user_ltx, "g_scope_breath_key", k.first, error))
                                        ui::toast(ui::Tone::Info, tr("scope_saved"));
                                    else
                                        ui::toast(ui::Tone::Error, error);
                                }
                            }
                            ImGui::EndCombo();
                        }
                    }
                    if (ui::button(tr("scope_reset"), ui::Kind::Secondary))
                    {
                        std::string error;
                        bool ok = true;
                        for (const Strength &s : strengths)
                            ok = ok && write_ltx_float(user_ltx, s.key, s.def, error);
                        if (ok)
                            ui::toast(ui::Tone::Info, tr("scope_saved"));
                        else
                            ui::toast(ui::Tone::Error, error);
                    }
                    ImGui::PushStyleColor(ImGuiCol_Text, ui::kText3);
                    ImGui::TextWrapped("%s", tr("scope_strength_hint"));
                    ImGui::PopStyleColor();
                    ImGui::TreePop();
                }
                ImGui::Dummy(ImVec2(0, 2 * sc()));
            }
            ImGui::EndDisabled();
            if (ui::button(tr("saves"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Folder))
                open_folder(game_dir() / "appdata" / "savedgames");
            ui::beside(tr("logs"), ui::Icon::Folder);
            if (ui::button(tr("logs"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Folder))
                open_folder(game_dir() / "appdata" / "logs");
            ui::beside(tr("shader_cache"), ui::Icon::Trash);
            // the running game reads the cache
            ImGui::BeginDisabled(a.busy());
            if (ui::button(tr("shader_cache"), ui::Kind::Secondary, ImVec2(0, 0), tr("shader_cache_tip"), ui::Icon::Trash))
            {
                std::string error;
                if (clear_shader_cache(error))
                    ui::toast(ui::Tone::Success, tr("shader_cache_done"));
                else
                    ui::toast(ui::Tone::Error, tr("shader_cache_failed") + error);
            }
            ImGui::EndDisabled();
        }
        ui::card_end();
        ImGui::EndGroup();
    }

    // ---------------------------------------------------------------- updates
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

    void draw_notes(const std::string &notes, const std::string &tag)
    {
        if (notes.empty())
            return ImGui::TextDisabled("—");
        // Markdown: a line that begins nothing of its own goes on with the one before it
        struct Block
        {
            char kind; // '#' heading, '-' bullet, ' ' paragraph
            size_t indent;
            std::string text;
        };
        std::vector<Block> blocks;
        bool open = false; // the last block can go on
        std::istringstream in(notes);
        for (std::string line; std::getline(in, line);)
        {
            line.erase(line.find_last_not_of(" \r\t") + 1);
            const size_t indent = line.find_first_not_of(' ');
            if (indent == std::string::npos)
            {
                open = false;
                continue;
            }
            line.erase(0, indent);
            if (line[0] == '#')
            {
                line.erase(0, line.find_first_not_of("# "));
                blocks.push_back({'#', 0, line});
                open = false;
            }
            else if (line.size() > 1 && (line[0] == '-' || line[0] == '*') && line[1] == ' ')
                blocks.push_back({'-', indent, line.substr(2)}), open = true;
            else if (open)
                blocks.back().text += " " + line;
            else
                blocks.push_back({' ', indent, line}), open = true;
        }
        // lines no longer than is comfortable to read
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::min(ImGui::GetContentRegionAvail().x, 780 * sc()));
        for (const Block &b : blocks)
        {
            const std::string text = md_inline(b.text);
            if (b.kind == '#')
            {
                if (text == tag) // the card has it already
                    continue;
                ImGui::Dummy(ImVec2(0, 4 * sc()));
                ImGui::PushFont(ui::font(ui::Font::Strong));
                ImGui::TextUnformatted(text.c_str());
                ImGui::PopFont();
                continue;
            }
            // Indent(0) would mean the default width: always a positive one, a level per two spaces
            const float iw = b.kind == '-' ? ImGui::GetStyle().IndentSpacing * float(1 + b.indent / 2) : 0.f;
            if (iw > 0)
            {
                ImGui::Indent(iw);
                const ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x - 11 * sc(), p.y + ImGui::GetTextLineHeight() / 2), 2 * sc(), ui::u32(ui::kAccent));
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kSilver);
            ImGui::TextUnformatted(text.c_str());
            ImGui::PopStyleColor();
            if (iw > 0)
                ImGui::Unindent(iw);
        }
        ImGui::PopTextWrapPos();
    }

    void page_updates(App &a, SDL_Window *window)
    {
        ui::page_header(tr("updates"), tr("updates_sub"));
        card_gamma(a, window, ImGui::GetContentRegionAvail().x);
        ImGui::Dummy(ImVec2(0, 10 * sc()));
        const float row = ImGui::GetCursorPosY();
        ImGui::SetCursorPosY(row + 8 * sc());
        ImGui::PushFont(ui::font(ui::Font::H2));
        ImGui::TextUnformatted(tr("engine_title"));
        ImGui::PopFont();
        ImGui::SameLine(0, 20 * sc());
        ImGui::SetCursorPosY(row);
        ImGui::BeginDisabled(a.check.running);
        if (ui::button(tr("check"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Refresh))
            a.check_updates(true);
        ImGui::EndDisabled();
        if (a.check.running)
        {
            ImGui::SameLine(0, 14 * sc());
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10 * sc());
            ui::spinner(8.f);
        }
        ImGui::Dummy(ImVec2(0, 4 * sc()));
        if (!a.check.running && !a.check.ok && a.releases_loaded)
            progress_line(a.check);
        if (!a.gamma_task)
            progress_line(a.task);
        if (a.releases_loaded && a.releases.empty() && a.check.ok)
            ImGui::TextColored(ui::kText2, "%s", tr("no_releases"));
        const auto local = installed_versions();
        const float w = ImGui::GetContentRegionAvail().x;
        for (size_t i = 0; i < a.releases.size(); ++i)
        {
            const Release &r = a.releases[i];
            ImGui::PushID(r.tag.c_str());
            const bool have = std::find(local.begin(), local.end(), r.tag) != local.end();
            const bool open = a.notes_open.count(r.tag) || (i == 0 && !a.notes_open.count("-" + r.tag));
            if (ui::card_begin("##rel", w))
            {
                ImGui::PushFont(ui::font(ui::Font::H2));
                ImGui::TextUnformatted(r.tag.c_str());
                ImGui::PopFont();
                ImGui::SameLine(0, 14 * sc());
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3 * sc());
                if (r.tag == a.cfg.version)
                    ui::badge(tr("current"), ui::kOk), ImGui::SameLine(0, 6 * sc());
                else if (have)
                    ui::badge(tr("installed"), ui::kSilver), ImGui::SameLine(0, 6 * sc());
                if (r.prerelease)
                    ui::badge(tr("pre"), ui::kText2), ImGui::SameLine(0, 6 * sc());
                ImGui::NewLine();
                char meta[200];
                snprintf(meta, sizeof meta, "%s  ·  %s  ·  %.0f MB", r.published.c_str(), r.asset_name.c_str(), double(r.size) / 1048576.0);
                ImGui::TextColored(ui::kText3, "%s", meta);
                ImGui::Dummy(ImVec2(0, 2 * sc()));
                bool any = false;
                ImGui::BeginDisabled(a.busy());
                if (!have)
                {
                    any = true;
                    if (ui::button(tr("install"), i == 0 ? ui::Kind::Primary : ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Updates))
                        a.install(r);
                }
                else if (r.tag != a.cfg.version)
                {
                    any = true;
                    if (ui::button(tr("use"), ui::Kind::Secondary))
                    {
                        a.cfg.version = r.tag;
                        save_config(a.cfg);
                        a.home_read_at = -100;
                        ui::toast(ui::Tone::Success, std::string(tr("switched")) + r.tag);
                    }
                }
                ImGui::EndDisabled();
                if (any)
                    ImGui::SameLine();
                if (ui::button(tr(open ? "notes_hide" : "notes_show"), ui::Kind::Ghost, ImVec2(0, 40 * sc())))
                {
                    if (open)
                        a.notes_open.erase(r.tag), a.notes_open.insert("-" + r.tag);
                    else
                        a.notes_open.insert(r.tag), a.notes_open.erase("-" + r.tag);
                }
                if (open)
                {
                    ui::separator();
                    draw_notes(r.notes, r.tag);
                }
            }
            ui::card_end();
            ImGui::Dummy(ImVec2(0, 4 * sc()));
            ImGui::PopID();
        }
    }

    // ---------------------------------------------------------------- about
    void page_about(App &a)
    {
        ui::page_header(tr("nav_about"), tr("about_sub"));
        const float w = ImGui::GetContentRegionAvail().x, gap = ui::kGap * sc();
        const float lw = label_width({"DirectXShaderCompiler", tr("lang"), tr("data_dir"), tr("repo"), tr("channel")});
        const bool two = w > 900 * sc();
        const float cw = two ? (w - gap) / 2 : w;
        ImGui::BeginGroup();
        if (ui::card_begin("##project", cw, 0, tr("project")))
        {
            ImGui::PushFont(ui::font(ui::Font::Strong));
            ImGui::TextUnformatted("X-Ray Native");
            ImGui::PopFont();
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kText2);
            ImGui::TextWrapped("%s", tr("about_text"));
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(0, 4 * sc()));
            ui::field(tr("version"), a.cfg.version.empty() ? tr("none") : a.cfg.version, lw, ui::kSilver);
            ui::field(tr("channel"), channel(a), lw, ui::kSilver);
            ui::field(tr("repo"), kRepo, lw, ui::kSilver);
            ImGui::Dummy(ImVec2(0, 4 * sc()));
            if (ui::button(tr("source"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Link))
                SDL_OpenURL((std::string("https://github.com/") + kRepo).c_str());
            ui::beside(tr("report_bug"), ui::Icon::Bug);
            if (ui::button(tr("report_bug"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Bug))
                SDL_OpenURL((std::string("https://github.com/") + kRepo + "/issues").c_str());
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, gap / 2));
        if (ui::card_begin("##licenses", cw, 0, tr("licenses")))
        {
            static const char *const parts[][2] = {{"X-Ray Monolith", "GSC Game World"}, {"Dear ImGui", "MIT"},     {"SDL 3", "zlib"},
                                                   {"libarchive", "BSD-2-Clause"},     {"pugixml", "MIT"},        {"FidelityFX FSR", "MIT"}, {"stalker-gamma-cli", "GPL-3.0"},
                                                   {"DirectXShaderCompiler", "LLVM / NCSA"}, {"Exo 2, Golos Text", "OFL-1.1"}, {"Lucide", "ISC"}};
            for (const auto &p : parts)
                ui::field(p[0], p[1], lw, ui::kSilver);
            const fs::path lic = versions_dir() / a.cfg.version / "share" / "licenses";
            std::error_code ec;
            if (!a.cfg.version.empty() && fs::is_directory(lic, ec))
            {
                ImGui::Dummy(ImVec2(0, 2 * sc()));
                if (ui::button(tr("open_licenses"), ui::Kind::Ghost, ImVec2(0, ImGui::GetTextLineHeight() + 4 * sc())))
                    open_folder(lic);
            }
        }
        ui::card_end();
        ImGui::EndGroup();
        if (two)
            ImGui::SameLine(0, gap);
        else
            ImGui::Dummy(ImVec2(0, gap / 2));
        ImGui::BeginGroup();
        if (ui::card_begin("##launcher", cw, 0, tr("launcher_settings")))
        {
            // the language names stay in their own language, so the switch is readable in either UI
            static const char *const codes[] = {"auto", "en", "ru"};
            const char *names[] = {tr("lang_auto"), "English", "Русский"};
            int cur = 0;
            for (int i = 0; i < 3; ++i)
                if (a.cfg.lang == codes[i])
                    cur = i;
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ui::kText2, "%s", tr("lang"));
            ImGui::SameLine(ImGui::GetCursorStartPos().x + lw);
            ImGui::SetNextItemWidth(std::min(280 * sc(), ImGui::GetContentRegionAvail().x));
            if (ImGui::Combo("##lang", &cur, names, 3))
            {
                a.cfg.lang = codes[cur];
                save_config(a.cfg);
                apply_lang(a.cfg.lang);
            }
            ui::field(tr("data_dir"), short_path(data_dir().string()), lw, ui::kSilver);
            ImGui::Dummy(ImVec2(0, 4 * sc()));
            if (ui::button(tr("desktop"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Add))
            {
                if (install_desktop_entry())
                    ui::toast(ui::Tone::Success, tr("desktop_done"));
                else
                    ui::toast(ui::Tone::Error, tr("desktop_fail"));
            }
            ui::beside(tr("open_data"), ui::Icon::Link);
            if (ui::button(tr("open_data"), ui::Kind::Secondary, ImVec2(0, 0), nullptr, ui::Icon::Link))
                open_folder(data_dir());
        }
        ui::card_end();
        ImGui::Dummy(ImVec2(0, gap / 2));
        if (ui::card_begin("##credits", cw, 0, tr("credits")))
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ui::kText2);
            ImGui::TextWrapped("%s", tr("credits_text"));
            ImGui::PopStyleColor();
        }
        ui::card_end();
        ImGui::EndGroup();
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
    "  --install-gamma <folder>  download and install Anomaly and GAMMA there (150 GB), or go on with an\n"
    "                      interrupted installation; Ctrl+C stops it, the same command continues\n"
    "  --check-gamma       list what changed in GAMMA since it was installed\n"
    "  --update-gamma      update GAMMA; your mod list, MCM and game settings are kept\n"
    "  --save-space        before the two above: delete the archives after unpacking (100 GB)\n"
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
    static gamma::State gamma_state;
    gamma::Options gamma_options;
    gamma_options.save_space = cfg.gamma_save_space;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--save-space")
        {
            gamma_options.save_space = true;
            continue;
        }
        if (a == "--check-gamma" || a == "--update-gamma" || (a == "--install-gamma" && i + 1 < argc))
        {
            if (a != "--install-gamma" && (cfg.anomaly_dir.empty() || cfg.mo2_dir.empty()))
                return fprintf(stderr, "GAMMA/Anomaly folders not set: --gamma <folder> first\n"), 1;
            // the browser's pass for ModDB, as stalker-gamma-cli names it
            if (const char *c = getenv("STALKER_GAMMA_CF_COOKIE"), *u = getenv("STALKER_GAMMA_USER_AGENT"); c && u)
                gamma_options.cookie = c, gamma_options.user_agent = u;
            signal(SIGINT, [](int) { gamma_state.cancel = true; });
            Task task;
            const std::string folder = a == "--install-gamma" ? argv[++i] : "";
            const bool ok = run_task(task, [&] {
                if (a == "--check-gamma")
                    gamma::check(task, cfg, gamma_state);
                else if (a == "--update-gamma")
                    gamma::update(task, cfg, gamma_options, gamma_state);
                else
                    gamma::install(task, cfg, folder, gamma_options, gamma_state);
            });
            signal(SIGINT, SIG_DFL);
            if (!ok)
                return 1;
            if (a == "--check-gamma")
            {
                for (const gamma::Change &c : gamma_state.changes)
                    printf("%-8s  %s  %s -> %s\n", c.status.c_str(), c.name.c_str(), c.from.c_str(), c.to.c_str());
                printf("%zu changes\n", gamma_state.changes.size());
            }
            continue;
        }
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
    // hand over to a newer launcher an engine update installed (the player keeps starting the old AppImage)
    if (const fs::path newer = launcher::newer_installed_launcher(); !newer.empty())
    {
        setenv("XR_LAUNCHER_NO_HANDOFF", "1", 1);
        argv[0] = const_cast<char *>(newer.c_str());
        execv(newer.c_str(), argv);
        fprintf(stderr, "launcher: cannot start %s: %s\n", newer.c_str(), strerror(errno));
        unsetenv("XR_LAUNCHER_NO_HANDOFF");
    }
    // the launcher writes only into its own data folder: never into the player's MO2 instance (it works on
    // a copy, mo2_copy_dir) nor through a link of that copy into the original
    launcher::mo2::set_write_root(launcher::data_dir());
    if (argc > 1)
        return command_line(argc, argv);
    // an entry made by an older launcher keeps its old icon (the desktop shows the entry's, not the window's)
    if (!launcher::refresh_desktop_entry())
        fprintf(stderr, "launcher: could not update ~/.local/share/applications/xray-native.desktop\n");
    // the app id names the menu entry (xray-native.desktop, or the Flatpak's) whose icon the desktop shows;
    // the game's window carries the same one
    const char *flatpak = getenv("FLATPAK_ID");
    SDL_SetHint(SDL_HINT_APP_ID, flatpak && *flatpak ? flatpak : "xray-native");
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window = SDL_CreateWindow("X-Ray Native", 1280, 800, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    // the window's own icon, for desktops without the menu entry (a portable archive, X11 task bars)
    if (SDL_Surface *icon = window ? SDL_LoadPNG_IO(SDL_IOFromConstMem(kIconPng, sizeof kIconPng), true) : nullptr)
    {
        if (!SDL_SetWindowIcon(window, icon))
            fprintf(stderr, "window icon: %s\n", SDL_GetError());
        SDL_DestroySurface(icon);
    }
    else if (window)
        fprintf(stderr, "window icon: %s\n", SDL_GetError());
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer)
    {
        fprintf(stderr, "SDL window/renderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetWindowMinimumSize(window, 960, 620);
    // XR_LAUNCHER_SIZE=<w>x<h>: the window's size (layout tests)
    if (const char *sz = getenv("XR_LAUNCHER_SIZE"))
    {
        int w = 0, h = 0;
        if (sscanf(sz, "%dx%d", &w, &h) == 2 && w > 0 && h > 0)
            SDL_SetWindowSize(window, w, h);
    }
    IMGUI_CHECKVERSION();
    // the engine's imconfig.h disables ImGui's default allocators and embedded font
    ImGui::SetAllocatorFunctions([](size_t n, void *) { return malloc(n); }, [](void *p, void *) { free(p); });
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    // SDL_GetWindowDisplayScale = pixel density (Wayland's output scale, a high-density window) times the
    // content scale (X11's Xft.dpi). The UI is laid out in window coordinates, so it scales itself only by
    // the content part; the renderer maps window coordinates to pixels (SDL_SetRenderScale below).
    auto ui_scales = [window](float &ui_scale, float &density) {
        const float d = SDL_GetWindowPixelDensity(window), s = SDL_GetWindowDisplayScale(window);
        density = d > 0 ? d : 1.f;
        ui_scale = s > 0 ? s / density : 1.f;
    };
    float scale = 1.f, density = 1.f;
    ui_scales(scale, density);
    if (!ui::load_fonts(scale, density))
        return fprintf(stderr, "cannot load the built-in fonts\n"), 1;
    ui::apply_style();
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
    app.start_probe();
    if (!app.cfg.mo2_dir.empty() && fs::exists(data_dir() / "gamma-tool" / "settings")) // GAMMA is kept up to date from here
        app.check_gamma(false);

    // XR_LAUNCHER_SCREENSHOT=<file.bmp>: render a few frames, save the window, exit (docs, tests);
    // XR_LAUNCHER_PAGE=mods|updates|settings picks the page.
    const char *shot = getenv("XR_LAUNCHER_SCREENSHOT");
    if (const char *pg = getenv("XR_LAUNCHER_PAGE"))
        app.page = strcmp(pg, "updates") == 0                                     ? App::Updates
                   : strcmp(pg, "game") == 0 || strcmp(pg, "settings") == 0 ? App::Game
                   : strcmp(pg, "about") == 0                               ? App::About
                   : strcmp(pg, "mods") == 0     ? App::Mods
                                                 : App::Home;
    // XR_LAUNCHER_INPUT=<file>: scripted input for UI tests, one event per line, "<frame> <event> ...":
    //   move x y | down x y | up x y (left button) | rdown x y | rup x y | wheel dy | key <SDL key name>
    //   | ctrl 0/1 | shift 0/1 | shot <file.bmp> | drop <archive> | gamma <folder> | quit      (x, y in window coordinates)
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
            else if (si.what == "text") // typed text (one word: the script's fields split on spaces)
            {
                ev.type = SDL_EVENT_TEXT_INPUT;
                ev.text.windowID = SDL_GetWindowID(window);
                ev.text.text = si.a.c_str(); // the script outlives the event
                SDL_PushEvent(&ev);
            }
            else if (si.what == "drop")
            {
                app.page = App::Mods;
                app.mods.offer_archive(si.a);
            }
            else if (si.what == "report") // shows a crash report from a file
            {
                std::lock_guard<std::mutex> g(app.pick_lock);
                std::ifstream report(si.a);
                app.crash.assign(std::istreambuf_iterator<char>(report), {});
            }
            else if (si.what == "gamma") // the folder dialog's answer
                on_gamma_folder(&app, std::array<const char *, 2>{si.a.c_str(), nullptr}.data(), 0);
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
            if (e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
            {
                // moved to an output with another scale, or the scale was changed: new glyphs and sizes
                float s = 1.f, d = 1.f;
                ui_scales(s, d);
                if (s != scale || d != density)
                {
                    scale = s, density = d;
                    ui::load_fonts(scale, density);
                    ui::apply_style();
                    ImGui_ImplSDLRenderer3_DestroyFontsTexture(); // rebuilt by the next NewFrame
                }
            }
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
        {
            std::string store;
            {
                std::lock_guard<std::mutex> g(app.pick_lock);
                store.swap(app.picked_store);
            }
            if (!store.empty() && !app.busy() && !app.mods.job_busy)
            {
                app.store_moving = true;
                const fs::path folder = store == "\n" ? fs::path() : fs::path(store);
                app.start([&app, folder] { move_store(app.task, app.cfg, folder); });
            }
        }
        if (app.store_moving && !app.task.running)
        {
            app.store_moving = false;
            if (app.task.ok)
                ui::toast(ui::Tone::Success, std::string(tr("store_moved")) + mo2_copy_dir().string());
            else
            {
                std::lock_guard<std::mutex> g(app.task.lock);
                ui::toast(ui::Tone::Error, tr_status(app.task.error));
            }
            app.mods.load(app.cfg, true); // the page held the old place open
        }
        {
            std::lock_guard<std::mutex> g(app.pick_lock);
            if (!app.picked_gamma.empty() && !app.busy())
                app.gamma_target.swap(app.picked_gamma);
            app.picked_gamma.clear();
        }
        app.poll_check();
        app.poll_gamma();
        app.poll_probe();
        app.notify();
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
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar(2);
        draw_nav(app);
        ImGui::SameLine(0, 0);
        // the page: padded, scrolled when it is taller than the window
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32 * scale, 28 * scale));
        ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar();
        ui::page_begin(int(app.page));
        if (app.page == App::Home)
            page_home(app, window);
        else if (app.page == App::Game)
            page_game(app, window);
        else if (app.page == App::Mods)
        {
            ui::page_header(tr("mods"));
            app.mods.draw(app.cfg, app.busy(), scale);
        }
        else if (app.page == App::Updates)
            page_updates(app, window);
        else
            page_about(app);
        ui::page_end();
        ImGui::Dummy(ImVec2(0, 8 * scale));
        ImGui::EndChild();
        ImGui::End();
        gamma_dialog(app);
        ui::draw_toasts();

        std::string crash_text;
        {
            std::lock_guard<std::mutex> g(app.pick_lock);
            crash_text = app.crash;
        }
        if (!crash_text.empty())
            ImGui::OpenPopup("crash");
        ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.8f, io.DisplaySize.y * 0.75f));
        if (ImGui::BeginPopupModal("crash", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar))
        {
            ImGui::TextWrapped("%s", tr("crash"));
            ImGui::BeginChild("##report", ImVec2(0, -56 * scale), ImGuiChildFlags_Borders);
            ImGui::TextUnformatted(crash_text.c_str());
            ImGui::EndChild();
            // the short form fits one Discord message; the full report goes as the crash_*.log file
            if (ui::button(tr("copy_discord")))
                SDL_SetClipboardText(crash_summary(crash_text).c_str());
            ImGui::SameLine();
            if (ui::button(tr("copy")))
                SDL_SetClipboardText(crash_text.c_str());
            ImGui::SameLine();
            if (ui::button(tr("open_logs")))
                open_folder(game_dir() / "appdata" / "logs");
            ImGui::SameLine();
            if (ui::button(tr("close")))
            {
                std::lock_guard<std::mutex> g(app.pick_lock);
                app.crash.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 17, 17, 18, 255);
        SDL_RenderClear(renderer);
        // ImGui draws in window coordinates; a high-density window has more pixels than that (the backend
        // scales only the clip rectangles, so without this the UI filled a corner and was cut off oddly)
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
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
    app.stop();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
