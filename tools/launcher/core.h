// Launcher logic without UI: installed versions, GitHub releases, download/verify/unpack, the Mod
// Organizer 2 overlay of a GAMMA install (as tools/make_fixture_gamma.py), starting the game.
// Everything lives in $XDG_DATA_HOME/xray-native (default ~/.local/share/xray-native).
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace launcher
{
    namespace fs = std::filesystem;

    constexpr const char *kRepo = "kolimbea/xray-linux-port";
    constexpr const char *kAssetSuffix = "-linux-x86_64.tar.gz";

    struct Release
    {
        std::string tag, name, notes, asset_name, asset_url, sha_url, published;
        uint64_t size = 0;
        bool prerelease = false;
    };

    struct Config
    {
        std::string anomaly_dir; // Anomaly root (fsgame.ltx, db/, gamedata/)
        std::string mo2_dir;     // Mod Organizer 2 instance (mods/, overwrite/, profiles/)
        std::string profile = "G.A.M.M.A";
        std::string version;     // installed tag to run
        std::string overlay_stamp; // modlist.txt size+mtime when the overlay was built
        std::string lang = "auto"; // launcher UI language: auto (from LANG), en, ru
        std::string game_args;     // extra game arguments after -nointro, e.g. "-dbg"
        int smap = 0;              // sun shadow map size, passed as -smap<N>; 0 = the engine's default (2048)
        std::string gamma_root;    // GAMMA is being installed there (gamma.h) and is not finished yet
        bool gamma_save_space = false; // GAMMA's archives are deleted after unpacking
        bool debug = false;        // -dbg and the mod of developer_dir(); only where that folder exists
        std::string store_dir;     // where the launcher's copy of the MO2 instance lives; empty: data_dir()/mo2
    };

    // data_dir()/developer, made by hand: a mod (gamedata/) for testing, above all others while Config::debug is on.
    // The launcher shows the switch only where the folder exists.
    fs::path developer_dir();
    bool debug_on(const Config &c);

    // Shadow map sizes the engine accepts as -smap<N> (xrCore/xrParams.h), as the Windows Anomaly launcher offers.
    inline constexpr int kShadowMapSizes[] = {1536, 2048, 2560, 3072, 4096};

    // A background job: the worker writes, the UI reads (status/error under the mutex).
    struct Task
    {
        std::atomic<bool> running{false};
        std::atomic<bool> ok{false};
        std::atomic<float> progress{0.f}; // 0..1, <0 = unknown
        std::mutex lock;
        std::string status, error;
        // download in progress: the UI polls the file size
        std::string download_path;
        uint64_t download_size = 0;

        void set_status(const std::string &s)
        {
            std::lock_guard<std::mutex> g(lock);
            status = s;
        }
        void fail(const std::string &e)
        {
            std::lock_guard<std::mutex> g(lock);
            error = e;
            ok = false;
        }
    };

    fs::path data_dir();
    fs::path game_dir();
    // Files the game or a mod wrote inside <game>/gamedata (regular files; everything the overlay puts there is a link)
    // are copied to <keep>/gamedata, so an overlay rebuild puts them back, as MO2 keeps such writes in overwrite/.
    bool keep_game_writes(const fs::path &game, const fs::path &keep, std::string &err);
    fs::path versions_dir();
    // The launcher's copy of the player's MO2 instance (mo2.h sync_copy): every reader and writer of the
    // launcher works on it, the player's instance (Config::mo2_dir) is only read. prepare_mo2 makes it or
    // brings it up to date with the original's mod folders; `lists_changed` = MO2's lists changed since.
    // It is Config::store_dir once a configuration was loaded (load_config) or the copy was moved.
    fs::path mo2_copy_dir();
    bool prepare_mo2(const Config &c, bool *lists_changed, std::string &error);
    Config load_config();
    void save_config(const Config &c);
    // Moves the launcher's copy of the MO2 instance (the mods it installed or changed; the player's mods are
    // links in it) to <folder>/xray-native-mods, or back to data_dir()/mo2 when `folder` is empty, and records
    // the place in `config` (saved). Within one file system a rename; across file systems a copy, checked
    // file by file count and size, and the old folder removed only after the new place is recorded.
    // Refuses a folder that holds links badly (FAT, exFAT), an existing target, and the old folder or one
    // inside it. The game folder's links point into the copy, so the overlay is marked for a rebuild.
    void move_store(Task &task, Config &config, const fs::path &folder);

    // Finds Anomaly and the MO2 instance from a chosen folder: a root with anomaly/ + gamma/
    // (stalker-gamma-cli), or either folder itself; the other one is taken from MO2's gamePath, the
    // neighbouring folders or the configuration. Fills what it found into `c` even when it returns
    // false (with a reason), so the two folders can be chosen one after the other.
    bool detect_gamma(const fs::path &root, Config &c, std::string &error);
    bool overlay_needed(const Config &c);

    std::vector<std::string> installed_versions(); // newest first
    // Registers the package the launcher runs from (bin/../VERSION) if it is not installed yet.
    std::string adopt_running_package();

    // Workers (run them on a std::thread; they set task.ok/running at the end).
    void fetch_releases(Task &task, std::vector<Release> &out);
    void install_release(Task &task, Release release, Config &config);
    void build_overlay(Task &task, Config &config);

    // $XDG_DATA_HOME/xray-native/mods.txt: changes to the MO2 mod list for the native game only (the MO2
    // profile is not touched), as tools/make_fixture_gamma.py's options. One per line, '#' comments:
    //   replace <MO2 mod name> = <folder>  the folder (laid out like a mod) instead, at that mod's priority
    //   disable <MO2 mod name>             leave an enabled mod out
    //   top <folder>                       above every mod and overwrite/, below the engine's own layers
    //   drop-anomaly-gamedata              leave out Anomaly's loose gamedata except configs/
    // Relative folders are under xray-native/mods/. No file = no changes.
    struct LocalMods
    {
        std::map<std::string, fs::path> replace;
        std::set<std::string> disable;
        std::vector<fs::path> top;
        bool drop_anomaly_gamedata = false;
    };
    bool read_local_mods(LocalMods &out, std::string &error);

    // The layers of the native game, lowest first: Anomaly, the enabled mods of the MO2 profile (with the
    // changes of mods.txt), overwrite/, mods.txt's top folders, the engine version's own gamedata.
    struct Layer
    {
        std::string name; // the mod's name; "anomaly", "overwrite", "mods.txt:<mod>", "engine:<layer>"
        fs::path dir;
    };
    bool overlay_layers(const Config &config, const LocalMods &local, std::vector<Layer> &layers, std::string &error);
    // Every file a layer gives the game: db/, gamedata/ and appdata/ (without the player's own folders),
    // lower-case relative paths; files and folders MO2 hid (".mohidden") left out; `drop_loose_gamedata`
    // keeps only gamedata/configs/ (mods.txt drop-anomaly-gamedata, for the Anomaly layer).
    void scan_layer(const fs::path &base, bool drop_loose_gamedata,
                    const std::function<void(const std::string &rel, const fs::path &file, bool appdata)> &visit,
                    std::vector<std::string> *errors = nullptr); // "<folder>: <reason>" of each folder that could not be read
    bool hidden_path(const std::string &rel); // a component of the path ends in ".mohidden"

    // What the overlay is made of: every file of every layer and which layer gives the game each path
    // (the engine layers' overrides.sha256 rule applied). build_overlay links it; the Mods page shows it.
    using LayerFiles = std::vector<std::pair<std::string, fs::path>>; // lower-case relative path, file
    struct OverlayFile
    {
        fs::path file;
        uint32_t layer; // index into OverlayPlan::layers
    };
    struct OverlayPlan
    {
        LocalMods local;
        std::vector<Layer> layers;
        std::vector<std::shared_ptr<const LayerFiles>> files; // per layer, everything scan_layer gives
        std::map<std::string, OverlayFile> winners, appdata;   // appdata/ files apart: copied once, not linked
        std::vector<std::string> skipped;                      // engine overrides left out: "layer: path (reason)"
        std::vector<std::string> unreadable;                   // "layer: folder: reason", its files are missing
    };
    // scans of layer folders kept between plans: the order of the mods changes far more often than their files
    using ScanCache = std::map<std::string, std::shared_ptr<const LayerFiles>>;
    bool plan_overlay(const Config &config, OverlayPlan &plan, std::string &error, ScanCache *cache = nullptr,
                      const std::function<void(float)> &progress = {});

    // Splits game arguments at spaces; "double quotes" keep spaces inside one argument (no escapes).
    std::vector<std::string> split_args(const std::string &text);

    // Starts the game of config.version in game_dir() with -nointro, -smap<N> (config.smap) and config.game_args, and waits for
    // it; returns the exit status.
    int run_game(const Config &config);
    // Upscaling as the player's user.ltx sets it (r_upscaler, r_frame_generation); Other = a choice the launcher
    // does not offer (DLSS 3x/4x generation, or no user.ltx yet). The launcher edits only these lines (and
    // r_dlss_quality when it is off, which would keep DLSS from starting); the menu reads the same.
    enum class Upscaling { Other, Off, Fsr, FsrFrameGeneration, Dlss, DlssFrameGeneration };
    Upscaling read_upscaling(const fs::path &user_ltx);
    // Sets both lines (replaced in place, appended when missing; line endings kept). False with `error` set.
    bool write_upscaling(const fs::path &user_ltx, Upscaling mode, std::string &error);
    // Variable rate shading (r__vrs): the engine draws the soft full-screen passes of the mask with 2x2 fragments
    // on GPUs with VK_KHR_fragment_shading_rate (others ignore it). On = r__vrs kVrsMask, off = 0; read: any non-zero.
    inline constexpr int kVrsMask = 255;
    bool read_vrs(const fs::path &user_ltx);
    bool write_vrs(const fs::path &user_ltx, bool on, std::string &error);
    // True PiP (r__true_pip): the scope view renders inside every frame, before the main view, instead of every
    // other frame being a hidden scope frame. On = 1, off = 0; read: any non-zero.
    bool read_true_pip(const fs::path &user_ltx);
    bool write_true_pip(const fs::path &user_ltx, bool on, std::string &error);
    // An engine switch in user.ltx (0/1; read: any non-zero, absent = off), e.g. the realistic scope cvars.
    bool read_ltx_flag(const fs::path &user_ltx, const std::string &key);
    bool write_ltx_flag(const fs::path &user_ltx, const std::string &key, bool on, std::string &error);
    // a number setting of user.ltx: `def` when the line is missing or not a number
    float read_ltx_float(const fs::path &user_ltx, const std::string &key, float def);
    std::string read_ltx_string(const fs::path &user_ltx, const std::string &key); // "" when absent
    bool write_ltx_string(const fs::path &user_ltx, const std::string &key, const std::string &value, std::string &error);
    bool write_ltx_float(const fs::path &user_ltx, const std::string &key, float value, std::string &error);
    // Deletes appdata/shaders_cache (the engine compiles the shaders again at the next start). False with
    // `error` set if it could not; a missing folder is not an error.
    bool clear_shader_cache(std::string &error);
    // Text of the newest logs/crash_*.log written after `since` (empty if none).
    std::string crash_report_since(int64_t since);
    // "lib.so(+0x1234)" frames of a crash report resolved with the symbol table of that file (the packages keep
    // it), "name+0x12" in place of "+0x1234"; other lines unchanged.
    std::string symbolize_crash_report(const std::string &report);
    // A crash report cut to what a Discord message holds (under 2000 characters, in a code block): the version,
    // the FATAL line, the last warnings before it, the game's own stack frames and the script stack.
    std::string crash_summary(const std::string &report);
    // ~/.local/share/applications entry that starts the installed launcher.
    bool install_desktop_entry();
    // Rewrites that entry if the player made one with an earlier version (its icon, Exec and window class
    // change between versions); does nothing in a Flatpak or when there is none. False if rewriting failed.
    bool refresh_desktop_entry();
    bool version_newer(const std::string &a, const std::string &b); // a > b, "v0.2.1" style tags
    // The launcher of the newest installed version (versions/<tag>/bin/xray-launcher) when it is newer than the
    // package this launcher runs from (its VERSION file): an AppImage or a Steam shortcut keeps starting the file the
    // player downloaded, and an engine update installed from it would otherwise never update the launcher they see.
    // Empty when this one is the newest, has no VERSION (a development build, the desktop entry's copy) or
    // XR_LAUNCHER_NO_HANDOFF is set.
    fs::path newer_installed_launcher();
} // namespace launcher
