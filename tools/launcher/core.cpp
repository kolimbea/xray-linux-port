#include "core.h"
#include "mo2.h"
#include "xray_icon.h"

#include <functional>

#include "json.h"

#include <algorithm>
#include <cctype>
#include <cxxabi.h>
#include <elf.h>
#include <memory>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace launcher
{
    namespace
    {
        std::string lower(std::string s)
        {
            for (char &c : s)
                c = char(std::tolower((unsigned char)c));
            return s;
        }

        // Single-quoted for /bin/sh.
        std::string sh(const std::string &s)
        {
            std::string r = "'";
            for (char c : s)
                r += c == '\'' ? std::string("'\\''") : std::string(1, c);
            return r + "'";
        }

        bool run(const std::string &cmd, std::string *out = nullptr)
        {
            FILE *p = popen(cmd.c_str(), "r");
            if (!p)
                return false;
            char buf[65536];
            for (size_t n; (n = fread(buf, 1, sizeof(buf), p)) > 0;)
                if (out)
                    out->append(buf, n);
            return pclose(p) == 0;
        }

        std::string read_text(const fs::path &p)
        {
            std::ifstream f(p, std::ios::binary);
            std::stringstream s;
            s << f.rdbuf();
            return s.str();
        }

        std::string modlist_stamp(const Config &c)
        {
            std::error_code ec;
            const fs::path m = mo2_copy_dir() / "profiles" / c.profile / "modlist.txt";
            const auto size = fs::file_size(m, ec);
            if (ec)
                return {};
            const auto t = fs::last_write_time(m, ec).time_since_epoch().count();
            // the engine version too: its gamedata layers (build_overlay) change with it; and mods.txt
            std::string local;
            const fs::path l = data_dir() / "mods.txt";
            if (fs::exists(l, ec))
                local = ":" + std::to_string(fs::file_size(l, ec)) + ":" +
                        std::to_string(fs::last_write_time(l, ec).time_since_epoch().count());
            return c.profile + ":" + std::to_string(size) + ":" + std::to_string(t) + ":" + c.version + local + (debug_on(c) ? ":debug" : "");
        }

        fs::path exe_dir()
        {
            std::error_code ec;
            return fs::read_symlink("/proc/self/exe", ec).parent_path();
        }
    } // namespace

    fs::path data_dir()
    {
        const char *x = getenv("XDG_DATA_HOME");
        const fs::path base = x && *x ? fs::path(x) : fs::path(getenv("HOME") ? getenv("HOME") : ".") / ".local" / "share";
        return base / "xray-native";
    }
    fs::path game_dir() { return data_dir() / "game"; }
    fs::path versions_dir() { return data_dir() / "versions"; }
    namespace
    {
        fs::path g_store; // Config::store_dir of the loaded configuration; empty: the default place

        void use_store(const std::string &dir)
        {
            g_store = dir;
            mo2::add_write_root(g_store); // ignores an empty path
        }
    } // namespace

    fs::path mo2_copy_dir() { return g_store.empty() ? data_dir() / "mo2" : g_store; }

    bool prepare_mo2(const Config &c, bool *lists_changed, std::string &error)
    {
        if (c.mo2_dir.empty())
            return error = "no MO2 instance chosen", false;
        mo2::CopyState state;
        if (!mo2::sync_copy(c.mo2_dir, mo2_copy_dir(), state, error))
            return false;
        if (lists_changed)
            *lists_changed = state.lists_changed;
        return true;
    }

    Config load_config()
    {
        Config c;
        std::ifstream f(data_dir() / "launcher.ini");
        std::string line;
        while (std::getline(f, line))
        {
            const size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            if (k == "anomaly")
                c.anomaly_dir = v;
            else if (k == "mo2")
                c.mo2_dir = v;
            else if (k == "profile")
                c.profile = v;
            else if (k == "version")
                c.version = v;
            else if (k == "overlay")
                c.overlay_stamp = v;
            else if (k == "lang")
                c.lang = v;
            else if (k == "args")
                c.game_args = v;
            else if (k == "store")
                c.store_dir = v;
            else if (k == "debug")
                c.debug = v == "1";
            else if (k == "gamma_root")
                c.gamma_root = v;
            else if (k == "gamma_save_space")
                c.gamma_save_space = v == "1";
            else if (k == "smap")
            {
                const int n = atoi(v.c_str());
                for (const int size : kShadowMapSizes)
                    if (n == size)
                        c.smap = n;
            }
        }
        use_store(c.store_dir);
        return c;
    }

    void save_config(const Config &c)
    {
        fs::create_directories(data_dir());
        std::ofstream f(data_dir() / "launcher.ini");
        f << "anomaly=" << c.anomaly_dir << "\nmo2=" << c.mo2_dir << "\nprofile=" << c.profile << "\nversion=" << c.version
          << "\noverlay=" << c.overlay_stamp << "\nlang=" << c.lang << "\nargs=" << c.game_args << "\nsmap=" << c.smap << "\nstore=" << c.store_dir
          << "\ngamma_root=" << c.gamma_root << "\ngamma_save_space=" << c.gamma_save_space << "\ndebug=" << c.debug << "\n";
    }

    fs::path developer_dir() { return data_dir() / "developer"; }
    bool debug_on(const Config &c)
    {
        std::error_code ec;
        return c.debug && fs::is_directory(developer_dir() / "gamedata", ec);
    }

    namespace
    {
        // A Windows path from MO2's ModOrganizer.ini ("@ByteArray(Z:\\home\\me\\anomaly)") as a Linux
        // path: Z: is the root under Wine; other drive letters through the dosdevices links of the
        // Wine prefix the MO2 instance lives in. Empty if it cannot be mapped.
        fs::path wine_path(std::string v, const fs::path &mo2)
        {
            const std::string pre = "@ByteArray(";
            if (v.compare(0, pre.size(), pre) == 0 && !v.empty() && v.back() == ')')
                v = v.substr(pre.size(), v.size() - pre.size() - 1);
            std::string out;
            for (size_t i = 0; i < v.size(); ++i)
            {
                if (v[i] == '\\')
                {
                    if (i + 1 < v.size() && v[i + 1] == '\\')
                        ++i;
                    out += '/';
                }
                else
                    out += v[i];
            }
            if (out.size() < 2 || out[1] != ':')
                return out.empty() || out[0] != '/' ? fs::path() : fs::path(out);
            const char drive = char(tolower(out[0]));
            const std::string rest = out.substr(2);
            if (drive == 'z')
                return fs::path(rest.empty() ? "/" : rest);
            std::error_code ec;
            for (fs::path p = mo2; !p.empty() && p != p.parent_path(); p = p.parent_path())
                if (fs::is_directory(p / "dosdevices", ec))
                {
                    const fs::path dev = p / "dosdevices" / (std::string(1, drive) + ":");
                    if (fs::exists(dev, ec))
                        return fs::canonical(dev, ec) / fs::path(rest).relative_path();
                    break;
                }
            return {};
        }

        // gamePath of the MO2 instance (the Anomaly it was set up for), mapped to Linux
        fs::path mo2_game_path(const fs::path &mo2)
        {
            std::ifstream f(mo2 / "ModOrganizer.ini");
            std::string line;
            while (std::getline(f, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line.compare(0, 9, "gamePath=") == 0)
                    return wine_path(line.substr(9), mo2);
            }
            return {};
        }
    } // namespace

    bool detect_gamma(const fs::path &root, Config &c, std::string &error)
    {
        std::error_code ec;
        auto is_anomaly = [&](const fs::path &p) { return !p.empty() && fs::exists(p / "fsgame.ltx", ec) && fs::is_directory(p / "db", ec); };
        auto is_mo2 = [&](const fs::path &p) { return !p.empty() && fs::is_directory(p / "mods", ec) && fs::is_directory(p / "profiles", ec); };
        auto first = [](const std::vector<fs::path> &list, auto &&pred) {
            for (const fs::path &p : list)
                if (pred(p))
                    return p;
            return fs::path();
        };
        const fs::path up = root.parent_path();
        // the chosen folder: a root holding both (stalker-gamma-cli: anomaly/ + gamma/), or one of them
        fs::path anomaly = first({root / "anomaly", root / "Anomaly", root}, is_anomaly);
        fs::path mo2 = first({root / "gamma", root / "GAMMA", root}, is_mo2);
        // the other one: where MO2 says its game is, next to the chosen folder, or chosen earlier
        if (!mo2.empty() && anomaly.empty())
            anomaly = first({mo2_game_path(mo2), up / "anomaly", up / "Anomaly", fs::path(c.anomaly_dir)}, is_anomaly);
        if (!anomaly.empty() && mo2.empty())
            mo2 = first({up / "gamma", up / "GAMMA", up / "G.A.M.M.A", fs::path(c.mo2_dir)}, is_mo2);
        // remembered even when the pair is incomplete, so the two folders can be chosen one after the other
        if (!anomaly.empty())
            c.anomaly_dir = anomaly.string();
        if (!mo2.empty())
            c.mo2_dir = mo2.string();
        if (anomaly.empty() && mo2.empty())
            return error = "Neither Anomaly (a folder with fsgame.ltx and db/) nor GAMMA's Mod Organizer 2 folder "
                           "(with mods/ and profiles/) is in " + root.string(),
                   false;
        if (anomaly.empty())
            return error = "GAMMA found in " + mo2.string() + ". Now choose the Anomaly folder (with fsgame.ltx and db/).", false;
        if (mo2.empty())
            return error = "Anomaly found in " + anomaly.string() + ". Now choose the GAMMA folder (with mods/ and profiles/).", false;
        std::string profile = c.profile;
        if (!fs::exists(mo2 / "profiles" / profile / "modlist.txt", ec))
        {
            profile.clear();
            for (const auto &e : fs::directory_iterator(mo2 / "profiles", ec))
                if (fs::exists(e.path() / "modlist.txt", ec))
                {
                    profile = e.path().filename().string();
                    break;
                }
            if (profile.empty())
                return error = "no MO2 profile with a modlist.txt in " + (mo2 / "profiles").string(), false;
        }
        c.profile = profile;
        return true;
    }

    bool overlay_needed(const Config &c)
    {
        std::error_code ec;
        return !fs::exists(game_dir() / "fsgame.ltx", ec) || c.overlay_stamp != modlist_stamp(c);
    }

    bool version_newer(const std::string &a, const std::string &b)
    {
        auto nums = [](const std::string &v)
        {
            std::vector<long> r;
            long cur = -1;
            for (char ch : v)
            {
                if (std::isdigit((unsigned char)ch))
                    cur = (cur < 0 ? 0 : cur) * 10 + (ch - '0');
                else if (cur >= 0)
                    r.push_back(cur), cur = -1;
            }
            if (cur >= 0)
                r.push_back(cur);
            return r;
        };
        return nums(a) > nums(b);
    }

    std::vector<std::string> installed_versions()
    {
        std::vector<std::string> v;
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(versions_dir(), ec))
            if (fs::exists(e.path() / "bin" / "xray_vk", ec))
                v.push_back(e.path().filename().string());
        std::sort(v.begin(), v.end(), [](const std::string &a, const std::string &b) { return version_newer(a, b); });
        return v;
    }

    fs::path newer_installed_launcher()
    {
        if (const char *no = getenv("XR_LAUNCHER_NO_HANDOFF"); no && *no)
            return {};
        std::error_code ec;
        const fs::path pkg = exe_dir().parent_path();
        std::string own = read_text(pkg / "VERSION");
        own.erase(std::remove_if(own.begin(), own.end(), [](char c) { return std::isspace((unsigned char)c); }), own.end());
        if (own.empty())
            return {};
        for (const std::string &tag : installed_versions()) // newest first
        {
            const fs::path exe = versions_dir() / tag / "bin" / "xray-launcher";
            if (!fs::exists(exe, ec))
                continue;
            if (!version_newer(tag, own) || fs::equivalent(versions_dir() / tag, pkg, ec))
                return {};
            return exe;
        }
        return {};
    }

    std::string adopt_running_package()
    {
        std::error_code ec;
        const fs::path pkg = exe_dir().parent_path();
        if (!fs::exists(pkg / "VERSION", ec) || !fs::exists(pkg / "bin" / "xray_vk", ec))
            return {};
        std::string tag = read_text(pkg / "VERSION");
        tag.erase(std::remove_if(tag.begin(), tag.end(), [](char c) { return std::isspace((unsigned char)c); }), tag.end());
        if (tag.empty())
            return {};
        const fs::path dst = versions_dir() / tag;
        if (fs::equivalent(pkg, dst, ec) || fs::exists(dst / "bin" / "xray_vk", ec))
            return tag;
        fs::create_directories(versions_dir());
        fs::copy(pkg, dst, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
        return ec ? std::string() : tag;
    }

    void fetch_releases(Task &task, std::vector<Release> &out)
    {
        task.set_status("checking for updates");
        std::string body;
        const std::string url = std::string("https://api.github.com/repos/") + kRepo + "/releases?per_page=20";
        // stderr apart from the answer: a curl started with another program's libraries (Steam's runtime) can
        // print loader warnings and still succeed, and mixed into the body they made the list unreadable
        const fs::path err = data_dir() / "curl-releases.err";
        std::error_code ec;
        fs::create_directories(data_dir(), ec);
        const bool ok = run("curl -sSfL --max-time 30 -H 'Accept: application/vnd.github+json' " + sh(url) + " 2>" + sh(err.string()), &body);
        const std::string err_text = read_text(err);
        fs::remove(err, ec);
        if (!ok)
        {
            task.fail("cannot reach GitHub" + (err_text.empty() ? "" : ": " + err_text.substr(0, 200)));
            task.running = false;
            return;
        }
        const json::Value list = json::parse(body);
        if (list.kind != json::Value::Array)
        {
            task.fail("unexpected answer from GitHub: " + body.substr(0, 200) + (err_text.empty() ? "" : " | " + err_text.substr(0, 200)));
            task.running = false;
            return;
        }
        std::vector<Release> found;
        for (const json::Value &r : list.a)
        {
            if (r["draft"].b)
                continue;
            Release rel;
            rel.tag = r["tag_name"].str();
            // the tag names a folder of versions_dir() that an update removes and replaces
            if (rel.tag.empty() || rel.tag[0] == '.' || rel.tag.find_first_of("/\\") != std::string::npos)
                continue;
            rel.name = r["name"].str();
            rel.notes = r["body"].str();
            rel.published = r["published_at"].str().substr(0, 10);
            rel.prerelease = r["prerelease"].b;
            for (const json::Value &a : r["assets"].a)
            {
                const std::string n = a["name"].str();
                if (n.size() > strlen(kAssetSuffix) && n.compare(n.size() - strlen(kAssetSuffix), std::string::npos, kAssetSuffix) == 0)
                {
                    rel.asset_name = n;
                    rel.asset_url = a["browser_download_url"].str();
                    rel.size = uint64_t(a["size"].n);
                }
            }
            for (const json::Value &a : r["assets"].a)
                if (a["name"].str() == rel.asset_name + ".sha256")
                    rel.sha_url = a["browser_download_url"].str();
            if (!rel.asset_url.empty())
                found.push_back(rel);
        }
        std::sort(found.begin(), found.end(), [](const Release &a, const Release &b) { return version_newer(a.tag, b.tag); });
        out = found;
        task.ok = true;
        task.running = false;
    }

    void install_release(Task &task, Release rel, Config &config)
    {
        const fs::path dl = data_dir() / "downloads";
        fs::create_directories(dl);
        const fs::path file = dl / rel.asset_name;
        {
            std::lock_guard<std::mutex> g(task.lock);
            task.download_path = file.string();
            task.download_size = rel.size;
            task.status = "downloading " + rel.tag;
        }
        std::string err;
        if (!run("curl -sSfL --retry 3 -o " + sh(file.string()) + " " + sh(rel.asset_url) + " 2>&1", &err))
            return task.fail("download failed: " + err.substr(0, 200)), task.running = false, void();
        {
            std::lock_guard<std::mutex> g(task.lock);
            task.download_path.clear();
        }
        task.progress = -1.f;
        if (!rel.sha_url.empty())
        {
            task.set_status("verifying");
            std::string want, got;
            if (!run("curl -sSfL " + sh(rel.sha_url), &want) || !run("sha256sum " + sh(file.string()), &got) ||
                want.substr(0, 64) != got.substr(0, 64))
                return task.fail("checksum mismatch: the download is damaged"), task.running = false, void();
        }
        task.set_status("unpacking");
        const fs::path tmp = versions_dir() / (".unpack-" + rel.tag);
        std::error_code ec;
        fs::remove_all(tmp, ec);
        fs::create_directories(tmp);
        if (!run("tar -xzf " + sh(file.string()) + " -C " + sh(tmp.string()) + " 2>&1", &err))
            return task.fail("unpacking failed: " + err.substr(0, 200)), task.running = false, void();
        const fs::path root = fs::exists(tmp / "xray-native") ? tmp / "xray-native" : tmp;
        const fs::path dst = versions_dir() / rel.tag;
        fs::remove_all(dst, ec);
        fs::rename(root, dst, ec);
        const std::error_code moved = ec;
        fs::remove_all(tmp, ec);
        fs::remove(file, ec);
        if (moved)
            return task.fail("cannot move the new version to " + dst.string() + ": " + moved.message()), task.running = false, void();
        if (!fs::exists(dst / "bin" / "xray_vk"))
            return task.fail("the package has no bin/xray_vk"), task.running = false, void();
        // the launcher updates itself: the installed copy is the one the desktop entry starts
        fs::copy_file(dst / "bin" / "xray-launcher", data_dir() / "xray-launcher.new", fs::copy_options::overwrite_existing, ec);
        if (!ec)
            fs::rename(data_dir() / "xray-launcher.new", data_dir() / "xray-launcher", ec);
        // keep the newest two versions (rollback), drop older ones
        const auto all = installed_versions();
        for (size_t i = 2; i < all.size(); ++i)
            if (all[i] != rel.tag)
                fs::remove_all(versions_dir() / all[i], ec);
        config.version = rel.tag;
        save_config(config);
        task.set_status("installed " + rel.tag);
        task.ok = true;
        task.running = false;
    }

    bool read_local_mods(LocalMods &out, std::string &error)
    {
        out = {};
        std::error_code ec;
        const fs::path file = data_dir() / "mods.txt", dir = data_dir() / "mods";
        if (!fs::exists(file, ec))
            return true;
        std::ifstream f(file);
        if (!f)
            return error = "cannot read " + file.string(), false;
        auto trim = [](std::string s) {
            const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        auto folder = [&](const std::string &name, fs::path &p) {
            p = fs::path(name).is_absolute() ? fs::path(name) : dir / name;
            return fs::is_directory(p, ec);
        };
        int n = 0;
        for (std::string line; std::getline(f, line);)
        {
            ++n;
            line = trim(line);
            if (line.empty() || line[0] == '#')
                continue;
            const std::string where = file.filename().string() + ":" + std::to_string(n) + ": ";
            const size_t sp = line.find(' ');
            const std::string verb = line.substr(0, sp), arg = sp == std::string::npos ? std::string() : trim(line.substr(sp));
            fs::path p;
            if (verb == "replace")
            {
                const size_t eq = arg.find('=');
                if (eq == std::string::npos)
                    return error = where + "replace needs <MO2 mod> = <folder>", false;
                const std::string mod = trim(arg.substr(0, eq)), to = trim(arg.substr(eq + 1));
                if (mod.empty() || !folder(to, p))
                    return error = where + "no folder " + p.string(), false;
                out.replace[mod] = p;
            }
            else if (verb == "disable" && !arg.empty())
                out.disable.insert(arg);
            else if (verb == "top" && !arg.empty())
            {
                if (!folder(arg, p))
                    return error = where + "no folder " + p.string(), false;
                out.top.push_back(p);
            }
            else if (verb == "drop-anomaly-gamedata" && arg.empty())
                out.drop_anomaly_gamedata = true;
            else
                return error = where + "unknown line: " + line, false;
        }
        return true;
    }

    bool overlay_layers(const Config &config, const LocalMods &local, std::vector<Layer> &layers, std::string &error)
    {
        const fs::path mo2 = mo2_copy_dir(), profile = mo2 / "profiles" / config.profile;
        layers = {{"anomaly", config.anomaly_dir}};
        // the gamedata of the engine's own repository (its scripts, option menus, configs and shaders) right
        // above Anomaly and below every mod: on Windows an engine update unpacks it into Anomaly's folder, and
        // mods written for the engine's newer callbacks and exports need it
        std::error_code bec;
        const fs::path base = versions_dir() / config.version / "share" / "xray-native" / "base";
        if (fs::is_directory(base / "gamedata", bec))
            layers.push_back({"engine:base", base});
        std::ifstream f(profile / "modlist.txt");
        if (!f)
            return error = "cannot read " + (profile / "modlist.txt").string(), false;
        std::vector<std::string> mods;
        std::set<std::string> listed; // every mod of the profile, ticked or not
        std::string line;
        while (std::getline(f, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.size() < 2 || (line.size() >= 10 && line.compare(line.size() - 10, 10, "_separator") == 0))
                continue;
            const std::string name = line.substr(1);
            listed.insert(name);
            // mods.txt: a replaced mod is used at its priority even when unticked in MO2
            if (!local.disable.count(name) && (line[0] == '+' || (line[0] == '-' && local.replace.count(name))))
                mods.push_back(name);
        }
        // a misspelt name in mods.txt would silently change nothing
        for (const auto &[m, p] : local.replace)
            if (!listed.count(m))
                return error = "mods.txt: no mod \"" + m + "\" in profile " + config.profile, false;
        for (const auto &m : local.disable)
            if (!listed.count(m))
                return error = "mods.txt: no mod \"" + m + "\" in profile " + config.profile, false;
        std::reverse(mods.begin(), mods.end()); // modlist.txt: highest priority first
        for (const auto &m : mods)
        {
            const auto r = local.replace.find(m);
            layers.push_back({r == local.replace.end() ? m : "mods.txt:" + m, r == local.replace.end() ? mo2 / "mods" / mo2::folder_name(mo2 / "mods", m) : r->second});
        }
        layers.push_back({"overwrite", mo2 / "overwrite"});
        for (const auto &t : local.top)
            layers.push_back({"mods.txt:top " + t.filename().string(), t});
        // gamedata the engine version ships (menus and shaders for its features), above every mod:
        // share/xray-native/gamedata/<layer>/gamedata/..., layers in name order
        std::vector<fs::path> engine_layers;
        std::error_code lec;
        for (const auto &e : fs::directory_iterator(versions_dir() / config.version / "share" / "xray-native" / "gamedata", lec))
            if (e.is_directory(lec))
                engine_layers.push_back(e.path());
        std::sort(engine_layers.begin(), engine_layers.end());
        // An engine layer may replace mod files (dlss_gamma: the upscaler's motion vectors and jitter in
        // SSS 23 shaders). Its overrides.sha256 names the file each replacement was made from; see build_overlay.
        for (const auto &l : engine_layers)
            layers.push_back({"engine:" + l.filename().string(), l});
        if (debug_on(config))
            layers.push_back({"developer", developer_dir()});
        return true;
    }

    bool hidden_path(const std::string &rel)
    {
        // MO2 hides a file or a folder by appending ".mohidden" to its name
        static const std::string suffix = ".mohidden";
        size_t b = 0;
        while (b <= rel.size())
        {
            const size_t e = std::min(rel.find('/', b), rel.size());
            if (e - b > suffix.size() && rel.compare(e - suffix.size(), suffix.size(), suffix) == 0)
                return true;
            b = e + 1;
        }
        return false;
    }

    void scan_layer(const fs::path &base, bool drop_loose_gamedata,
                    const std::function<void(const std::string &rel, const fs::path &file, bool appdata)> &visit,
                    std::vector<std::string> *errors)
    {
        // A folder walk of its own: recursive_directory_iterator ends at the first folder it cannot open (no read
        // permission, I/O error), and the rest of the mod silently went missing from the game (half of SSS: its
        // scripts without its shaders). Now such a folder is left out and named, the walk goes on.
        auto fail = [&](const fs::path &what, const std::error_code &e) {
            if (errors)
                errors->push_back(what.string() + ": " + e.message());
        };
        std::error_code ec;
        fs::directory_iterator top_it(base, ec);
        if (ec)
            return fail(base, ec);
        for (; top_it != fs::directory_iterator(); top_it.increment(ec))
        {
            const fs::directory_entry &top = *top_it;
            const std::string t = lower(top.path().filename().string());
            const bool is_appdata = t == "appdata";
            if (t != "db" && t != "gamedata" && !is_appdata)
                continue;
            // (folder, depth below `top`); links to folders are followed, as before, a loop ends at the depth limit
            std::vector<std::pair<fs::path, int>> stack{{top.path(), 0}};
            while (!stack.empty())
            {
                const auto [dir, depth] = stack.back();
                stack.pop_back();
                std::error_code dec;
                fs::directory_iterator it(dir, dec);
                if (dec)
                {
                    fail(dir, dec);
                    continue;
                }
                for (; it != fs::directory_iterator(); it.increment(dec))
                {
                    const fs::path &path = it->path();
                    std::error_code sec;
                    const bool is_dir = it->is_directory(sec); // follows links
                    // lexical: fs::relative resolves symlinks, so a file that is a link into another folder got a "../" path
                    const std::string rel = lower(path.lexically_relative(base).string());
                    // SSS 24's GAMMA instructions have players delete Anomaly's loose gamedata except configs/
                    if (drop_loose_gamedata && t == "gamedata" && rel.rfind("gamedata/configs/", 0) != 0 && !(is_dir && rel == "gamedata/configs"))
                        continue;
                    if (is_appdata && depth == 0 && is_dir)
                    {
                        const std::string sub = lower(path.filename().string());
                        if (sub == "savedgames" || sub == "logs" || sub == "shaders_cache" || sub == "screenshots" || sub == "reshade-shaders")
                            continue;
                    }
                    if (hidden_path(rel))
                        continue;
                    if (is_dir)
                    {
                        if (depth < 64)
                            stack.push_back({path, depth + 1});
                        else
                            fail(path, std::make_error_code(std::errc::too_many_symbolic_link_levels));
                        continue;
                    }
                    if (!it->is_regular_file(sec))
                        continue; // a link to nothing: MO2 shows no file there either
                    visit(rel, path, is_appdata);
                }
                if (dec)
                    fail(dir, dec);
            }
        }
        if (ec)
            fail(base, ec);
    }

    bool plan_overlay(const Config &config, OverlayPlan &plan, std::string &error, ScanCache *cache,
                      const std::function<void(float)> &progress)
    {
        plan = {};
        if (!prepare_mo2(config, nullptr, error) || !read_local_mods(plan.local, error) ||
            !overlay_layers(config, plan.local, plan.layers, error))
            return false;
        plan.files.resize(plan.layers.size());
        for (size_t li = 0; li < plan.layers.size(); ++li)
        {
            if (progress)
                progress(float(li) / float(plan.layers.size()));
            const fs::path &base = plan.layers[li].dir;
            const bool drop = plan.local.drop_anomaly_gamedata && li == 0;
            const std::string key = (drop ? "drop:" : "") + base.string();
            if (cache)
                if (const auto c = cache->find(key); c != cache->end())
                {
                    plan.files[li] = c->second;
                    continue;
                }
            auto files = std::make_shared<LayerFiles>();
            std::vector<std::string> errors;
            scan_layer(base, drop, [&](const std::string &rel, const fs::path &file, bool) { files->push_back({rel, file}); }, &errors);
            plan.files[li] = files;
            for (const auto &e : errors)
                plan.unreadable.push_back(plan.layers[li].name + ": " + e);
            if (cache && errors.empty()) // scanned again next time, so the problem stays visible
                (*cache)[key] = files;
        }
        for (size_t li = 0; li < plan.layers.size(); ++li)
        {
            // "<sha256>  <path>": the replacement applies only over that exact file, so a different version of
            // the mod (SSS 24 instead of 23) or another mod's copy keeps its own file instead of losing its
            // changes; "-" = over the base game's packed file, i.e. only while no mod has a loose copy.
            // "<sha256>  <path>  <source>": over that version use <source> (a file of the layer, e.g. under
            // variants/) instead; a path may have one line per version it supports.
            struct MadeFrom
            {
                std::string sum;
                std::string source; // empty: the layer's own file at <path>
            };
            std::map<std::string, std::vector<MadeFrom>> made_from;
            if (plan.layers[li].name.rfind("engine:", 0) == 0)
            {
                std::ifstream mf(plan.layers[li].dir / "overrides.sha256");
                for (std::string line; std::getline(mf, line);)
                {
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    if (line.empty() || line[0] == '#')
                        continue;
                    const size_t sp = line.find("  ");
                    if (sp == std::string::npos)
                        continue;
                    const size_t sp2 = line.find("  ", sp + 2);
                    made_from[lower(line.substr(sp + 2, sp2 == std::string::npos ? std::string::npos : sp2 - sp - 2))]
                        .push_back({line.substr(0, sp), sp2 == std::string::npos ? std::string() : line.substr(sp2 + 2)});
                }
            }
            for (const auto &[rel, layer_file] : *plan.files[li])
            {
                fs::path file = layer_file;
                if (const auto m = made_from.find(rel); m != made_from.end())
                {
                    const auto below = plan.winners.find(rel);
                    std::string why, sum;
                    const MadeFrom *use = nullptr;
                    if (below != plan.winners.end() &&
                        !(run("sha256sum " + sh(below->second.file.string()), &sum) && sum.size() >= 64))
                        sum.clear();
                    for (const auto &v : m->second)
                        if (v.sum == "-" ? below == plan.winners.end() : below != plan.winners.end() && sum.compare(0, 64, v.sum) == 0)
                            use = &v;
                    if (!use)
                        why = below == plan.winners.end()            ? "the mod it changes is not installed"
                              : m->second.size() == 1 && m->second[0].sum == "-" ? "a mod replaces it"
                                                                                  : "the installed version differs";
                    else if (!use->source.empty())
                    {
                        file = plan.layers[li].dir / use->source;
                        std::error_code fec;
                        if (!fs::is_regular_file(file, fec))
                            why = "its variant " + use->source + " is missing";
                    }
                    if (!why.empty())
                    {
                        plan.skipped.push_back(plan.layers[li].name + ": " + rel + " (" + why + ")");
                        continue;
                    }
                }
                (rel.rfind("appdata/", 0) == 0 ? plan.appdata : plan.winners)[rel] = {file, uint32_t(li)};
            }
        }
        return true;
    }

    namespace
    {
        // `inner` is `outer` or a folder inside it (links resolved as far as the paths exist)
        bool within(const fs::path &inner, const fs::path &outer)
        {
            std::error_code ec;
            const fs::path i = fs::weakly_canonical(fs::absolute(inner, ec), ec), o = fs::weakly_canonical(fs::absolute(outer, ec), ec);
            auto a = o.begin();
            auto b = i.begin();
            for (; a != o.end() && b != i.end() && *a == *b; ++a, ++b)
                ;
            return a == o.end();
        }

        struct TreeSize
        {
            size_t entries = 0;
            uintmax_t bytes = 0;
            bool operator==(const TreeSize &) const = default;
        };
        // entries and regular-file bytes of a tree, links counted, not followed
        bool tree_size(const fs::path &dir, TreeSize &out, std::string &error)
        {
            std::error_code ec;
            for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                ++out.entries;
                if (it->is_regular_file(ec) && !it->is_symlink(ec))
                    out.bytes += it->file_size(ec);
            }
            return ec ? (error = "cannot read " + dir.string() + ": " + ec.message(), false) : true;
        }

        // copies `from` into the new folder `to`: folders, files, and links as links
        bool copy_tree(const fs::path &from, const fs::path &to, Task &task, size_t total, std::string &error)
        {
            std::error_code ec;
            fs::create_directory(to, ec);
            size_t done = 0;
            for (auto it = fs::recursive_directory_iterator(from, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                // lexically: fs::relative would resolve a linked mod to the player's folder
                const fs::path target = to / it->path().lexically_relative(from);
                if (it->is_symlink(ec))
                    fs::copy_symlink(it->path(), target, ec);
                else if (it->is_directory(ec))
                    fs::create_directory(target, ec);
                else
                    fs::copy_file(it->path(), target, ec);
                if (ec)
                    return error = "cannot copy " + it->path().string() + ": " + ec.message(), false;
                task.progress = total ? float(double(++done) / double(total)) : -1.f;
            }
            return ec ? (error = "cannot copy " + from.string() + ": " + ec.message(), false) : true;
        }
    } // namespace

    void move_store(Task &task, Config &config, const fs::path &folder)
    {
        const auto finish = [&](const std::string &err) {
            if (err.empty())
                task.ok = true;
            else
                task.fail(err);
            task.running = false;
        };
        std::error_code ec;
        const fs::path from = mo2_copy_dir();
        const fs::path to = folder.empty() ? data_dir() / "mo2" : fs::absolute(folder, ec) / "xray-native-mods";
        if (within(to, from) && within(from, to))
            return finish("");
        if (within(to, from) || within(from, to))
            return finish("the new place is inside the mods folder or holds it: " + to.string());
        if (fs::exists(to, ec) || fs::is_symlink(to, ec))
            return finish(to.string() + " already exists: choose another folder");
        fs::create_directories(to.parent_path(), ec);
        if (ec)
            return finish("cannot create " + to.parent_path().string() + ": " + ec.message());
        // the copy links the player's mods: the place must hold symbolic links (not FAT or exFAT) and be
        // writable (a Flatpak sees the home folder read-only)
        {
            const fs::path probe = to.parent_path() / ".xray-native-link-probe";
            fs::remove(probe, ec);
            fs::create_directory_symlink(from, probe, ec);
            const std::string why = ec ? ec.message() : "";
            fs::remove(probe, ec);
            if (!why.empty())
                return finish("cannot make links in " + to.parent_path().string() + " (" + why +
                              "): choose a writable folder on a Linux file system");
        }
        bool copied = false;
        if (fs::exists(from, ec))
        {
            task.set_status("moving the mods folder");
            fs::rename(from, to, ec);
            if (ec == std::errc::cross_device_link)
            {
                // another file system: a copy beside the target, checked, then put in place
                std::string err;
                TreeSize want, got;
                if (!tree_size(from, want, err))
                    return finish(err);
                const fs::path part = to.string() + ".partial";
                fs::remove_all(part, ec); // the launcher's own leftover of an interrupted move
                task.set_status("copying " + std::to_string(want.entries) + " files");
                if (!copy_tree(from, part, task, want.entries, err) || !tree_size(part, got, err) || !(got == want))
                {
                    fs::remove_all(part, ec);
                    return finish(err.empty() ? "the copy in " + part.string() + " differs from " + from.string() : err);
                }
                fs::rename(part, to, ec);
                copied = true;
            }
            if (ec)
                return finish("cannot move " + from.string() + " to " + to.string() + ": " + ec.message());
        }
        config.store_dir = folder.empty() ? std::string() : to.string();
        config.overlay_stamp.clear(); // the game folder links into the old place
        save_config(config);
        use_store(config.store_dir);
        if (copied)
        {
            task.set_status("removing the old mods folder");
            fs::remove_all(from, ec);
            if (ec)
                return finish("moved; the old folder " + from.string() + " could not be removed: " + ec.message());
        }
        finish("");
    }

    // Copies what the game wrote inside gamedata (regular files, not links to mod files) to keep. False with err
    // when any of it could not be copied or listed: the caller must not delete gamedata then, or it is lost.
    bool keep_game_writes(const fs::path &game, const fs::path &keep, std::string &err)
    {
        std::error_code ec;
        const fs::path root = game / "gamedata";
        if (!fs::exists(root, ec))
            return !ec || (err = root.string() + ": " + ec.message(), false);
        fs::recursive_directory_iterator it(root, ec), end;
        for (; !ec && it != end; it.increment(ec))
        {
            std::error_code fec;
            if (it->is_symlink(fec) || !it->is_regular_file(fec))
            {
                if (!fec)
                    continue;
            }
            else
            {
                const fs::path rel = fs::relative(it->path(), game, fec);
                if (!fec)
                {
                    const fs::path dst = keep / rel;
                    fs::create_directories(dst.parent_path(), fec);
                    if (!fec)
                        fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, fec);
                }
            }
            if (fec)
                return err = "could not keep " + it->path().string() + ": " + fec.message(), false;
        }
        if (ec)
            return err = "could not list " + root.string() + ": " + ec.message(), false;
        return true;
    }

    void build_overlay(Task &task, Config &config)
    {
        task.set_status("reading the mod list");
        task.progress = -1.f;
        OverlayPlan plan;
        if (std::string err; !plan_overlay(config, plan, err, nullptr, [&](float f) {
                if (f == 0.f)
                    task.set_status("scanning " + std::to_string(plan.layers.size()) + " layers");
                task.progress = 0.5f * f;
            }))
            return task.fail(err), task.running = false, void();
        const auto &layers = plan.layers;
        const auto &skipped = plan.skipped;
        std::error_code ec;
        const fs::path game = game_dir();
        fs::create_directories(game);
        task.set_status("linking " + std::to_string(plan.winners.size()) + " files");
        // files the game writes inside gamedata (MO2 sends those writes to overwrite/): copies, kept
        static const char *const writable[] = {"gamedata/configs/axr_options.ltx"};
        const fs::path keep = data_dir() / "kept";
        // also what an earlier run wrote, if the launcher did not see the game exit
        if (std::string err; !keep_game_writes(game, keep, err))
            return task.fail(err + " (nothing removed)"), task.running = false, void();
        for (const char *d : {"db", "gamedata"})
            fs::remove_all(game / d, ec);
        size_t done = 0, failed = 0;
        std::string first_error;
        auto note = [&](const std::error_code &e, const fs::path &what) {
            if (e && !failed++)
                first_error = what.string() + ": " + e.message();
        };
        for (const auto &[rel, from] : plan.winners)
        {
            const fs::path &src = from.file;
            if (++done % 2000 == 0)
                task.progress = 0.5f + 0.45f * float(done) / float(plan.winners.size());
            const fs::path dst = game / rel;
            fs::create_directories(dst.parent_path(), ec);
            if (std::find(std::begin(writable), std::end(writable), rel) != std::end(writable))
            {
                // the player's copy survives rebuilds (MCM settings live in axr_options.ltx)
                if (fs::exists(keep / rel, ec))
                    fs::copy_file(keep / rel, dst, fs::copy_options::overwrite_existing, ec);
                else
                    fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
            }
            else
                fs::create_symlink(src, dst, ec);
            note(ec, dst);
        }
        // what the game and mods wrote (mod settings files such as laser_settings_user.ltx) wins over the mods
        for (auto it = fs::exists(keep / "gamedata", ec) ? fs::recursive_directory_iterator(keep / "gamedata", ec)
                                                         : fs::recursive_directory_iterator();
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        {
            if (!it->is_regular_file(ec))
                continue;
            std::error_code fec;
            const fs::path dst = game / fs::relative(it->path(), keep, fec);
            fs::create_directories(dst.parent_path(), fec);
            fs::remove(dst, fec); // a link to a mod's file: replaced, never written through
            fs::copy_file(it->path(), dst, fec);
            note(fec, dst);
        }
        note(ec, keep / "gamedata");
        ec.clear();
        // a game folder on a file system without symlinks (FAT/exFAT) would start with no mod files at all
        if (failed)
            return task.fail(std::to_string(failed) + " files could not be linked or copied into " + game.string() +
                             ", first: " + first_error),
                   task.running = false, void();
        // appdata files of mods are copied once and the player's settings are never overwritten. A file the
        // player deleted stays deleted (as MO2's overwrite does) until the mod ships another version of it:
        // appdata_copied.txt holds "<rel>\t<mod file size>\t<mod file time>" of each copy made
        {
            const fs::path record = data_dir() / "appdata_copied.txt";
            std::map<std::string, std::string> copied;
            {
                std::ifstream in(record);
                for (std::string line; std::getline(in, line);)
                    if (const size_t tab = line.find('\t'); tab != std::string::npos)
                        copied[line.substr(0, tab)] = line.substr(tab + 1);
            }
            bool changed = false;
            for (const auto &[rel, from] : plan.appdata)
            {
                const fs::path dst = game / rel;
                std::error_code sec;
                const std::string sig = std::to_string(fs::file_size(from.file, sec)) + "\t" +
                                        std::to_string(fs::last_write_time(from.file, sec).time_since_epoch().count());
                if (fs::exists(dst, ec))
                {
                    // there already (made by an older launcher, or the player's own): recorded, so that deleting
                    // it later sticks too. A reinstall of the mod (new file time) copies a deleted file once more.
                    if (!sec && !copied.count(rel))
                        copied[rel] = sig, changed = true;
                    continue;
                }
                if (!sec && copied.count(rel) && copied[rel] == sig)
                    continue;
                fs::create_directories(dst.parent_path(), ec);
                fs::copy_file(from.file, dst, ec);
                if (ec)
                    std::cerr << "cannot copy " << from.file << " to " << dst << ": " << ec.message() << "\n";
                else if (!sec)
                    copied[rel] = sig, changed = true;
                ec.clear();
            }
            if (changed)
            {
                std::string text;
                for (const auto &[rel, sig] : copied)
                    text += rel + "\t" + sig + "\n";
                std::string werr;
                if (!mo2::write_file_atomic(record, text, werr))
                    std::cerr << werr << "\n";
            }
        }
        for (const char *d : {"appdata/logs", "appdata/savedgames", "appdata/screenshots"})
            fs::create_directories(game / d, ec);
        if (!fs::exists(game / "fsgame.ltx", ec))
            fs::copy_file(fs::path(config.anomaly_dir) / "fsgame.ltx", game / "fsgame.ltx", ec);
        config.overlay_stamp = modlist_stamp(config);
        save_config(config);
        task.progress = 1.f;
        {
            // which engine overrides were left out and why (overlay.log next to the launcher's config)
            std::ofstream lf(data_dir() / "overlay.log");
            for (const auto &l : skipped)
                lf << "skipped " << l << "\n";
            for (const auto &l : plan.unreadable)
                lf << "unreadable " << l << "\n";
        }
        task.set_status("ready: " + std::to_string(plan.winners.size()) + " files from " + std::to_string(layers.size()) + " layers" +
                        (skipped.empty() ? std::string() : ", " + std::to_string(skipped.size()) + " engine overrides skipped (overlay.log)") +
                        (plan.unreadable.empty() ? std::string()
                                                 : ", WARNING: " + std::to_string(plan.unreadable.size()) +
                                                       " mod folders could not be read, their files are missing (overlay.log)"));
        task.ok = true;
        task.running = false;
    }

    std::vector<std::string> split_args(const std::string &text)
    {
        std::vector<std::string> out;
        std::string cur;
        bool quoted = false, any = false;
        for (const char ch : text)
        {
            if (ch == '"')
                quoted = !quoted, any = true;
            else if ((ch == ' ' || ch == '\t') && !quoted)
            {
                if (any)
                    out.push_back(cur);
                cur.clear(), any = false;
            }
            else
                cur += ch, any = true;
        }
        if (any)
            out.push_back(cur);
        return out;
    }

    namespace
    {
        // "key value" of a console line, or empty when the line sets another key
        std::string ltx_value(const std::string &line, const std::string &key)
        {
            if (line.size() <= key.size() || line.compare(0, key.size(), key) != 0 || line[key.size()] != ' ')
                return {};
            std::string v = line.substr(key.size() + 1);
            while (!v.empty() && (v.back() == '\r' || v.back() == ' '))
                v.pop_back();
            return v;
        }
    }

    Upscaling read_upscaling(const fs::path &user_ltx)
    {
        std::ifstream f(user_ltx);
        std::string upscaler, generation = "off";
        for (std::string line; std::getline(f, line);)
        {
            if (auto v = ltx_value(line, "r_upscaler"); !v.empty())
                upscaler = v;
            if (auto v = ltx_value(line, "r_frame_generation"); !v.empty())
                generation = v;
        }
        if (upscaler == "off")
            return Upscaling::Off;
        if (upscaler == "fsr3")
            return generation == "fsr" ? Upscaling::FsrFrameGeneration : generation == "off" ? Upscaling::Fsr : Upscaling::Other;
        if (upscaler == "dlss")
            return generation == "dlss" ? Upscaling::DlssFrameGeneration : generation == "off" ? Upscaling::Dlss : Upscaling::Other;
        return Upscaling::Other;
    }

    namespace
    {
        // Sets "key value" console lines of user.ltx: replaced in place, appended when missing, line endings
        // kept, written through a temporary file so a failed write leaves the old file.
        bool write_ltx_values(const fs::path &user_ltx, const std::vector<std::pair<std::string, std::string>> &want,
                              std::string &error)
        {
            std::vector<std::string> lines;
            bool crlf = false;
            {
                std::ifstream f(user_ltx);
                for (std::string line; std::getline(f, line);)
                {
                    if (!line.empty() && line.back() == '\r')
                        crlf = true, line.pop_back();
                    lines.push_back(line);
                }
            }
            std::set<std::string> done;
            for (auto &line : lines)
                for (const auto &[key, value] : want)
                    if (!ltx_value(line, key).empty())
                        line = key + " " + value, done.insert(key);
            for (const auto &[key, value] : want)
                if (!done.count(key))
                    lines.push_back(key + " " + value);
            std::error_code ec;
            fs::create_directories(user_ltx.parent_path(), ec);
            const fs::path tmp = user_ltx.string() + ".tmp";
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                for (const auto &line : lines)
                    out << line << (crlf ? "\r\n" : "\n");
                if (!out.flush())
                {
                    error = "cannot write " + tmp.string();
                    return false;
                }
            }
            fs::rename(tmp, user_ltx, ec);
            if (ec)
            {
                error = ec.message();
                fs::remove(tmp, ec);
                return false;
            }
            return true;
        }
    }

    bool write_upscaling(const fs::path &user_ltx, Upscaling mode, std::string &error)
    {
        if (mode == Upscaling::Other)
        {
            error = "nothing to write";
            return false;
        }
        const bool dlss = mode == Upscaling::Dlss || mode == Upscaling::DlssFrameGeneration;
        std::vector<std::pair<std::string, std::string>> want{
            {"r_upscaler", mode == Upscaling::Off ? "off" : dlss ? "dlss" : "fsr3"},
            {"r_frame_generation", mode == Upscaling::FsrFrameGeneration ? "fsr" : mode == Upscaling::DlssFrameGeneration ? "dlss" : "off"}};
        if (dlss)
        {
            // r_dlss_quality off keeps DLSS from starting (DlssIntegration.cpp): pick the menu's Quality then
            std::ifstream f(user_ltx);
            std::string quality;
            for (std::string line; std::getline(f, line);)
                if (auto v = ltx_value(line, "r_dlss_quality"); !v.empty())
                    quality = v;
            if (quality.empty() || quality == "off")
                want.push_back({"r_dlss_quality", "quality"});
        }
        return write_ltx_values(user_ltx, want, error);
    }

    bool read_vrs(const fs::path &user_ltx)
    {
        std::ifstream f(user_ltx);
        std::string vrs = "0";
        for (std::string line; std::getline(f, line);)
            if (auto v = ltx_value(line, "r__vrs"); !v.empty())
                vrs = v;
        return vrs != "0";
    }

    bool write_vrs(const fs::path &user_ltx, bool on, std::string &error)
    {
        return write_ltx_values(user_ltx, {{"r__vrs", on ? std::to_string(kVrsMask) : "0"}}, error);
    }

    bool read_true_pip(const fs::path &user_ltx)
    {
        return read_ltx_flag(user_ltx, "r__true_pip");
    }

    bool write_true_pip(const fs::path &user_ltx, bool on, std::string &error)
    {
        return write_ltx_flag(user_ltx, "r__true_pip", on, error);
    }

    bool read_ltx_flag(const fs::path &user_ltx, const std::string &key)
    {
        std::ifstream f(user_ltx);
        std::string v = "0";
        for (std::string line; std::getline(f, line);)
            if (auto x = ltx_value(line, key); !x.empty())
                v = x;
        return v != "0";
    }

    bool write_ltx_flag(const fs::path &user_ltx, const std::string &key, bool on, std::string &error)
    {
        return write_ltx_values(user_ltx, {{key, on ? "1" : "0"}}, error);
    }

    float read_ltx_float(const fs::path &user_ltx, const std::string &key, float def)
    {
        std::ifstream f(user_ltx);
        float v = def;
        for (std::string line; std::getline(f, line);)
            if (auto x = ltx_value(line, key); !x.empty())
            {
                char *end = nullptr;
                const float n = strtof(x.c_str(), &end);
                v = end != x.c_str() && std::isfinite(n) ? n : def;
            }
        return v;
    }

    std::string read_ltx_string(const fs::path &user_ltx, const std::string &key)
    {
        std::ifstream f(user_ltx);
        std::string v;
        for (std::string line; std::getline(f, line);)
            if (auto x = ltx_value(line, key); !x.empty())
                v = x;
        return v;
    }

    bool write_ltx_string(const fs::path &user_ltx, const std::string &key, const std::string &value, std::string &error)
    {
        return write_ltx_values(user_ltx, {{key, value}}, error);
    }

    bool write_ltx_float(const fs::path &user_ltx, const std::string &key, float value, std::string &error)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.2f", value); // the engine's console reads it with atof (C locale)
        return write_ltx_values(user_ltx, {{key, text}}, error);
    }

    bool clear_shader_cache(std::string &error)
    {
        std::error_code ec;
        fs::remove_all(game_dir() / "appdata" / "shaders_cache", ec);
        if (ec)
            error = ec.message();
        return !ec;
    }

    int run_game(const Config &config)
    {
        std::vector<std::string> extra;
        // the engine takes the largest -smap it is given, so the setting is left out when the player's own
        // arguments carry one
        bool own_smap = false;
        for (const std::string &arg : split_args(config.game_args))
            own_smap |= arg.rfind("-smap", 0) == 0;
        if (config.smap && !own_smap)
            extra.push_back("-smap" + std::to_string(config.smap));
        for (std::string &arg : split_args(config.game_args))
            extra.push_back(std::move(arg));
        if (debug_on(config) && std::find(extra.begin(), extra.end(), "-dbg") == extra.end())
            extra.push_back("-dbg");
        const fs::path ver = versions_dir() / config.version;
        // the player's copy of the writable gamedata files is saved after each session
        const pid_t pid = fork();
        if (pid == 0)
        {
            if (chdir(game_dir().c_str()) != 0)
                _exit(127);
            const std::string lib = (ver / "lib").string();
            const char *old = getenv("LD_LIBRARY_PATH");
            setenv("LD_LIBRARY_PATH", (old && *old ? lib + ":" + old : lib).c_str(), 1);
            const std::string exe = (ver / "bin" / "xray_vk").string();
            std::vector<char *> argv{const_cast<char *>(exe.c_str()), const_cast<char *>("-nointro")};
            for (const std::string &arg : extra)
                argv.push_back(const_cast<char *>(arg.c_str()));
            argv.push_back(nullptr);
            execv(exe.c_str(), argv.data());
            _exit(127);
        }
        if (pid < 0)
            return -1;
        int status = 0;
        waitpid(pid, &status, 0);
        // a failure here only matters at the next overlay rebuild, which then refuses to delete gamedata
        if (std::string err; !keep_game_writes(game_dir(), data_dir() / "kept", err))
            std::fprintf(stderr, "xray-launcher: %s\n", err.c_str());
        return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    }

    namespace
    {
        // functions of one ELF file, sorted by address: .symtab (local functions too), else .dynsym
        struct ElfFunctions
        {
            struct Fn
            {
                uint64_t addr, size;
                uint32_t name;
            };
            std::vector<Fn> fns;
            std::string names;

            explicit ElfFunctions(const fs::path &file)
            {
                std::ifstream f(file, std::ios::binary);
                Elf64_Ehdr eh{};
                if (!f.read(reinterpret_cast<char *>(&eh), sizeof eh) || memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0 ||
                    eh.e_ident[EI_CLASS] != ELFCLASS64 || eh.e_shentsize != sizeof(Elf64_Shdr))
                    return;
                std::vector<Elf64_Shdr> sh(eh.e_shnum);
                f.seekg(std::streamoff(eh.e_shoff));
                if (!f.read(reinterpret_cast<char *>(sh.data()), std::streamsize(sh.size() * sizeof(Elf64_Shdr))))
                    return;
                const Elf64_Shdr *tab = nullptr;
                for (const auto &h : sh)
                    if (h.sh_type == SHT_SYMTAB)
                        tab = &h;
                if (!tab)
                    for (const auto &h : sh)
                        if (h.sh_type == SHT_DYNSYM)
                            tab = &h;
                if (!tab || tab->sh_link >= sh.size() || tab->sh_entsize != sizeof(Elf64_Sym))
                    return;
                const Elf64_Shdr &str = sh[tab->sh_link];
                names.resize(str.sh_size);
                f.seekg(std::streamoff(str.sh_offset));
                if (!f.read(names.data(), std::streamsize(names.size())))
                {
                    names.clear();
                    return;
                }
                std::vector<Elf64_Sym> syms(tab->sh_size / sizeof(Elf64_Sym));
                f.seekg(std::streamoff(tab->sh_offset));
                if (!f.read(reinterpret_cast<char *>(syms.data()), std::streamsize(syms.size() * sizeof(Elf64_Sym))))
                    return;
                for (const auto &y : syms)
                    if (ELF64_ST_TYPE(y.st_info) == STT_FUNC && y.st_value && y.st_size && y.st_name < names.size())
                        fns.push_back({y.st_value, y.st_size, y.st_name});
                std::sort(fns.begin(), fns.end(), [](const Fn &a, const Fn &b) { return a.addr < b.addr; });
            }

            // "name+0x12", or empty
            std::string at(uint64_t addr) const
            {
                // a return address: the call before it is what ran, and after a call to a noreturn function
                // (abort) the address is already past the caller's end
                const uint64_t call = addr - 1;
                auto it = std::upper_bound(fns.begin(), fns.end(), call, [](uint64_t a, const Fn &f) { return a < f.addr; });
                if (it == fns.begin())
                    return {};
                --it;
                if (call >= it->addr + it->size)
                    return {};
                const char *raw = names.c_str() + it->name;
                int status = 0;
                char *dem = abi::__cxa_demangle(raw, nullptr, nullptr, &status);
                std::string name = status == 0 && dem ? dem : raw;
                free(dem);
                if (const size_t clone = name.find(" [clone "); clone != std::string::npos)
                    name.erase(clone);
                char off[32];
                snprintf(off, sizeof off, "+0x%llx", (unsigned long long)(addr - it->addr));
                return name + off;
            }
        };
    } // namespace

    std::string symbolize_crash_report(const std::string &report)
    {
        std::map<std::string, std::unique_ptr<ElfFunctions>> files;
        std::string out;
        std::istringstream in(report);
        for (std::string line; std::getline(in, line);)
        {
            // /path/lib/libxrCore.so(+0xc41dd) [0x7f...]
            const size_t open = line.find("(+0x");
            const size_t close = open == std::string::npos ? open : line.find(')', open);
            std::error_code ec;
            if (close != std::string::npos && line[0] == '/')
            {
                const std::string file = line.substr(0, open);
                auto &elf = files[file];
                if (!elf && fs::is_regular_file(file, ec))
                    elf = std::make_unique<ElfFunctions>(file);
                const uint64_t addr = strtoull(line.c_str() + open + 2, nullptr, 16);
                if (const std::string name = elf ? elf->at(addr) : std::string(); !name.empty())
                    line = line.substr(0, open + 1) + name + line.substr(close);
            }
            else if (const size_t mangled = line.find("(_Z"); mangled != std::string::npos && line[0] == '/')
            {
                // "(_ZN13CRenderDevice3RunEv+0x1d2)": exported names come mangled from backtrace_symbols
                const size_t plus = line.find('+', mangled);
                if (plus != std::string::npos)
                {
                    int status = 0;
                    char *dem = abi::__cxa_demangle(line.substr(mangled + 1, plus - mangled - 1).c_str(), nullptr, nullptr, &status);
                    if (status == 0 && dem)
                        line = line.substr(0, mangled + 1) + dem + line.substr(plus);
                    free(dem);
                }
            }
            out += line + "\n";
        }
        return out;
    }

    std::string crash_summary(const std::string &report)
    {
        std::vector<std::string> lines;
        {
            std::istringstream in(report);
            for (std::string l; std::getline(in, l);)
                lines.push_back(l);
        }
        auto base = [](const std::string &frame) {
            // "/a/b/bin/xray_vk(name+0x1) [0x..]" -> "xray_vk(name+0x1)"
            std::string f = frame.substr(0, frame.find(" [0x"));
            const size_t paren = f.find('(');
            const size_t slash = f.rfind('/', paren == std::string::npos ? f.size() : paren);
            return slash == std::string::npos ? f : f.substr(slash + 1);
        };
        std::string version, fatal, head;
        std::vector<std::string> warnings, frames, script;
        size_t fatal_at = lines.size();
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const std::string &l = lines[i];
            if (version.empty())
                if (const size_t v = l.find("/versions/"); v != std::string::npos)
                    version = l.substr(v + 10, l.find('/', v + 10) - v - 10);
            if (head.empty() && l.rfind("X-Ray crash report", 0) == 0)
                head = l;
            if (l.rfind("! FATAL", 0) == 0 || l.find("FATAL:") != std::string::npos)
            {
                if (fatal_at == lines.size() || l.rfind("! FATAL", 0) == 0)
                    fatal_at = std::min(fatal_at, i);
                fatal += (fatal.empty() ? "" : "\n") + l;
            }
        }
        // the report's first block: the native stack of the crash
        for (size_t i = 0; i < lines.size() && lines[i].rfind("--- engine log", 0) != 0; ++i)
        {
            const std::string &l = lines[i];
            if (l.empty() || l[0] != '/')
                continue;
            if (l.find("/libc.so") != std::string::npos || l.find("crash_report") != std::string::npos ||
                l.find("fatal_signal") != std::string::npos)
                continue;
            if (l.find("(WinMain_impl") != std::string::npos || l.find("(main+") != std::string::npos)
                break; // the start-up frames below say nothing
            if (frames.size() < 14)
                frames.push_back(base(l));
        }
        for (size_t i = fatal_at; i-- > 0 && warnings.size() < 6;)
        {
            const std::string &l = lines[i];
            if (l.rfind("--- engine log", 0) == 0)
                break;
            if (!l.empty() && l[0] == '!' && l.find("FATAL") == std::string::npos)
                warnings.insert(warnings.begin(), l.substr(0, 200));
        }
        for (size_t i = 0; i < lines.size(); ++i)
            if (lines[i].rfind("script stack", 0) == 0)
                for (size_t j = i + 1; j < lines.size() && j <= i + 8 && !lines[j].empty(); ++j)
                    script.push_back(lines[j].substr(0, 200));
        std::string s = "X-Ray Native " + (version.empty() ? std::string("?") : version) + " crash\n";
        if (!head.empty())
            s += head + "\n";
        if (!fatal.empty())
            s += fatal + "\n";
        if (!warnings.empty())
        {
            s += "last warnings:\n";
            for (const auto &w : warnings)
                s += w + "\n";
        }
        s += "stack:\n";
        std::string body;
        for (const auto &f : frames)
            body += "  " + f + "\n";
        s += body;
        if (!script.empty())
        {
            s += "script:\n";
            for (const auto &l : script)
                s += l + "\n";
        }
        // the player's home folder is nobody's business in a public channel
        if (const char *home = getenv("HOME"); home && strlen(home) > 1)
            for (size_t at; (at = s.find(home)) != std::string::npos;)
                s.replace(at, strlen(home), "~");
        // a Discord message holds 2000 characters, the code fence included
        if (s.size() > 1980 - 8)
            s = s.substr(0, 1980 - 12) + "\n...\n";
        return "```\n" + s + "```";
    }

    std::string crash_report_since(int64_t since)
    {
        std::error_code ec;
        fs::path newest;
        int64_t best = since;
        for (const auto &e : fs::directory_iterator(game_dir() / "appdata" / "logs", ec))
        {
            const std::string n = e.path().filename().string();
            if (n.rfind("crash_", 0) != 0)
                continue;
            const int64_t t = atoll(n.c_str() + 6);
            if (t >= best)
                best = t, newest = e.path();
        }
        if (newest.empty())
            return {};
        std::string text = symbolize_crash_report(read_text(newest));
        // the stack is at the top and the cause at the end (the engine log in between starts with the CPU)
        if (text.size() > 12000)
        {
            const size_t log = text.find("--- engine log");
            const size_t head = log == std::string::npos ? 4000 : std::min<size_t>(log, 6000);
            text = text.substr(0, head) + "\n...\n" + text.substr(text.size() - 6000);
        }
        return newest.string() + "\n\n" + text;
    }

    bool install_desktop_entry()
    {
        std::error_code ec;
        const fs::path self = data_dir() / "xray-launcher";
        if (!fs::exists(self, ec))
            fs::copy_file(fs::read_symlink("/proc/self/exe", ec), self, fs::copy_options::overwrite_existing, ec);
        const char *home = getenv("HOME");
        if (!home)
            return false;
        const fs::path apps = fs::path(home) / ".local" / "share" / "applications";
        fs::create_directories(apps, ec);
        // the icon under the name the windows carry as their app id (main.cpp, the engine's Device_Initialize.cpp),
        // so the desktop shows it for the launcher and the game
        const fs::path icons = fs::path(home) / ".local" / "share" / "icons" / "hicolor" / "256x256" / "apps";
        fs::create_directories(icons, ec);
        std::ofstream icon(icons / "xray-native.png", std::ios::binary);
        icon.write(reinterpret_cast<const char *>(kIconPng), sizeof kIconPng);
        if (!icon.good())
            return false;
        std::ofstream f(apps / "xray-native.desktop");
        f << "[Desktop Entry]\nType=Application\nName=S.T.A.L.K.E.R. GAMMA (native Linux)\nComment=X-Ray engine on Vulkan: "
             "launcher and updates\nExec=" << self.string() << "\nIcon=xray-native\nTerminal=false\nCategories=Game;\n"
             "StartupWMClass=xray-native\n";
        return f.good();
    }

    bool refresh_desktop_entry()
    {
        const char *home = getenv("HOME");
        const char *flatpak = getenv("FLATPAK_ID");
        std::error_code ec;
        if (!home || (flatpak && *flatpak) ||
            !fs::exists(fs::path(home) / ".local" / "share" / "applications" / "xray-native.desktop", ec))
            return true;
        return install_desktop_entry();
    }
} // namespace launcher
