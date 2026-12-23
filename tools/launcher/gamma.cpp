#include "gamma.h"
#include "json.h"
#include "mo2.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <poll.h>
#include <sstream>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace launcher::gamma
{
    namespace
    {
        // The tool, pinned: the sum is of the file its author published.
        constexpr const char *kToolVersion = "1.52.0";
        constexpr const char *kToolUrl =
            "https://github.com/FaithBeam/stalker-gamma-cli/releases/download/1.52.0/stalker-gamma%2Blinux.x64.AppImage";
        constexpr const char *kToolSha = "39ae0e73b4f16d6883af1acbde1fd86a30b3e91daca4620ebf73afdd0ab519d4";
        constexpr const char *kModList =
            "https://raw.githubusercontent.com/Grokitach/Stalker_GAMMA/refs/heads/main/G.A.M.M.A/modpack_data/modlist.txt";
        constexpr const char *kProfile = "G.A.M.M.A";
        constexpr const char *kMarker = ".xray-native-gamma"; // in a folder this launcher installs into
        constexpr const char *kCancelled = "cancelled";

        std::string read_text(const fs::path &p)
        {
            std::ifstream f(p, std::ios::binary);
            std::stringstream s;
            s << f.rdbuf();
            return s.str();
        }

        // mo2::write_file_atomic refuses the player's instance, which only an update the player asked for may change
        bool write_text(const fs::path &file, const std::string &data, std::string &error)
        {
            const fs::path tmp = file.string() + ".launcher-tmp";
            std::error_code ec;
            {
                std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
                f.write(data.data(), std::streamsize(data.size()));
                f.flush();
                if (!f)
                    return error = "cannot write " + tmp.string(), false;
            }
            fs::rename(tmp, file, ec);
            if (ec)
                return error = "cannot write " + file.string() + ": " + ec.message(), false;
            return true;
        }

        // Runs a program without a shell; every line of its output goes to `on_line`. A cancel is Ctrl+C for it, so it
        // can note how far it came. Its exit status, or -1.
        int run(const std::vector<std::string> &args, const std::vector<std::string> &env, const std::atomic<bool> &cancel,
                const std::function<void(const std::string &)> &on_line, const fs::path &dir = {})
        {
            int fd[2];
            if (pipe2(fd, O_CLOEXEC) != 0)
                return -1;
            // all memory is taken before the fork: other threads run
            std::vector<char *> argv, envp;
            for (const std::string &a : args)
                argv.push_back(const_cast<char *>(a.c_str()));
            argv.push_back(nullptr);
            for (char **e = environ; *e; ++e)
            {
                const char *eq = strchr(*e, '=');
                const size_t n = eq ? size_t(eq - *e) + 1 : strlen(*e);
                if (std::none_of(env.begin(), env.end(), [&](const std::string &s) { return s.compare(0, n, *e, n) == 0; }))
                    envp.push_back(*e);
            }
            for (const std::string &e : env)
                envp.push_back(const_cast<char *>(e.c_str()));
            envp.push_back(nullptr);
            const std::string cwd = dir.string();
            const pid_t parent = getpid(), pid = fork();
            if (pid == 0)
            {
                setpgid(0, 0); // Ctrl+C in the launcher's terminal reaches it once, through the launcher
                prctl(PR_SET_PDEATHSIG, SIGINT);
                if (getppid() != parent || (!cwd.empty() && chdir(cwd.c_str()) != 0))
                    _exit(127);
                const int null = open("/dev/null", O_RDONLY);
                dup2(null, 0);
                dup2(fd[1], 1);
                dup2(fd[1], 2);
                environ = envp.data();
                execvp(argv[0], argv.data());
                _exit(127);
            }
            close(fd[1]);
            if (pid < 0)
                return close(fd[0]), -1;
            std::string line;
            char buf[65536];
            bool told = false;
            for (;;)
            {
                if (cancel && !told)
                    kill(pid, SIGINT), told = true;
                pollfd p{fd[0], POLLIN, 0};
                const int r = poll(&p, 1, 200);
                if (r == 0 || (r < 0 && errno == EINTR))
                    continue;
                const ssize_t n = read(fd[0], buf, sizeof buf);
                if (n < 0 && errno == EINTR)
                    continue;
                if (n <= 0)
                    break;
                line.append(buf, size_t(n));
                for (size_t at; (at = line.find('\n')) != std::string::npos; line.erase(0, at + 1))
                    on_line(line.substr(0, at));
            }
            if (!line.empty())
                on_line(line);
            close(fd[0]);
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
                ;
            return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
        }

        bool download(const std::string &url, const fs::path &to, const std::atomic<bool> &cancel, std::string &error)
        {
            std::string said;
            const int rc = run({"curl", "-sSfL", "--retry", "3", "--connect-timeout", "30", "-o", to.string(), url}, {}, cancel,
                               [&](const std::string &l) { said = l; });
            if (cancel)
                return error = kCancelled, false;
            return rc == 0 || (error = "download failed: " + (said.empty() ? url : said), false);
        }

        fs::path tool_home() { return data_dir() / "gamma-tool"; }

        // the tool's program, downloaded and unpacked on the first use
        bool tool(Task &task, const std::atomic<bool> &cancel, fs::path &exe, std::string &error)
        {
            if (const char *own = getenv("XR_GAMMA_TOOL"); own && *own)
                return exe = own, true;
            std::error_code ec;
            const fs::path home = tool_home() / kToolVersion;
            exe = home / "usr/bin/stalker-gamma";
            if (fs::exists(exe, ec))
                return true;
            task.set_status("downloading the GAMMA installer");
            const fs::path work = tool_home() / ".work";
            fs::remove_all(work, ec);
            fs::create_directories(work, ec);
            if (ec)
                return error = "cannot create " + work.string() + ": " + ec.message(), false;
            const fs::path image = work / "tool.AppImage";
            if (!download(kToolUrl, image, cancel, error))
                return false;
            std::string sum;
            run({"sha256sum", image.string()}, {}, cancel, [&](const std::string &l) { sum = l; });
            if (sum.compare(0, 64, kToolSha) != 0)
                return error = "checksum mismatch: the download is damaged", false;
            fs::permissions(image, fs::perms::owner_exec, fs::perm_options::add, ec);
            if (run({image.string(), "--appimage-extract"}, {}, cancel, [](const std::string &) {}, work) != 0 ||
                !fs::exists(work / "squashfs-root/usr/bin/stalker-gamma", ec))
                return error = "unpacking failed", false;
            fs::rename(work / "squashfs-root", home, ec);
            if (ec)
                return error = "cannot create " + home.string() + ": " + ec.message(), false;
            fs::remove_all(work, ec);
            return true;
        }

        const char *doing(const std::string &operation)
        {
            return operation == "Download"   ? "downloading "
                   : operation == "CheckMd5" ? "verifying "
                   : operation == "Skipped"  ? "in place: "
                                             : "unpacking ";
        }

        // Runs one command of the tool; `on_message` sees what is not progress or log. False with `error`; `crashed`: it
        // ended without its last message.
        bool command(Task &task, State &state, const fs::path &exe, std::vector<std::string> args, const Options &options,
                     std::string &error, const std::function<void(const json::Value &)> &on_message = {}, bool *crashed = nullptr)
        {
            args.insert(args.begin(), exe.string());
            args.push_back("--json");
            // its own settings and logs; the cookie not as an argument, which every program on the computer can read
            std::vector<std::string> env = {"STALKER_GAMMA_APPDATA=" + (tool_home() / "settings").string()};
            if (!options.cookie.empty() && !options.user_agent.empty())
                env.insert(env.end(), {"STALKER_GAMMA_CF_COOKIE=" + options.cookie, "STALKER_GAMMA_USER_AGENT=" + options.user_agent});
            struct Item
            {
                std::string operation;
                double part;
            };
            std::map<std::string, Item> active;
            bool success = false, answered = false;
            std::string plain; // before the tool's log is up its errors are plain text
            const int rc = run(args, env, state.cancel, [&](const std::string &line) {
                const json::Value m = json::Parser(line).parse();
                const std::string type = m["type"].str();
                if (type == "progress")
                {
                    const double part = m["progress"].n, total = m["total"].n;
                    const std::string name = m["name"].str();
                    if (part >= 1.0)
                        active.erase(name);
                    else
                        active[name] = {m["operation"].str(), part};
                    if (total <= 0)
                        return;
                    double sum = m["complete"].n;
                    std::string text = std::to_string(int(sum)) + "/" + std::to_string(int(total));
                    size_t shown = 0;
                    for (const auto &[n, item] : active)
                    {
                        // an add-on is downloaded, then unpacked: half of it each
                        sum += item.part / 2 + (item.operation == "Extract" || item.operation == "Expand" ? .5 : 0.);
                        if (++shown <= 2)
                            text += std::string("  ·  ") + doing(item.operation) + n +
                                    (item.part > 0 ? " " + std::to_string(int(item.part * 100)) + " %" : "");
                    }
                    if (shown > 2)
                        text += "  +" + std::to_string(shown - 2);
                    task.progress = float(std::min(sum / total, 1.0));
                    task.set_status(text);
                }
                else if (type == "result")
                    answered = true, success = m["success"].b, error = m["error"].str();
                else if (type.empty())
                    plain = line;
                else if (type != "log" && on_message)
                    on_message(m);
            });
            if (crashed)
                *crashed = !answered;
            if (state.cancel)
                return error = kCancelled, false;
            if (success && rc == 0)
                return error.clear(), true;
            if (error.empty())
                error = plain.empty() ? "the GAMMA installer stopped with status " + std::to_string(rc) : plain;
            if (error.find("Cloudflare") != std::string::npos)
                state.needs_browser = true;
            return false;
        }

        bool configure(Task &task, State &state, const fs::path &exe, const fs::path &anomaly, const fs::path &gamma, std::string &error)
        {
            // the archives stay where they are; the tool links downloads/ to the cache
            std::error_code ec;
            fs::path cache = fs::canonical(gamma / "downloads", ec);
            if (ec)
                cache = gamma.parent_path() / "cache";
            // an empty address of the mod list: the tool leaves modlist.txt alone, the launcher merges it
            return command(task, state, exe,
                           {"config", "create", "--name", "xray-native", "--anomaly", anomaly.string(), "--gamma", gamma.string(),
                            "--cache", cache.string(), "--mo2-profile", kProfile},
                           {}, error) &&
                   command(task, state, exe, {"config", "set", "ModListUrl", ""}, {}, error);
        }

        uint64_t fnv(const std::string &s)
        {
            uint64_t h = 1469598103934665603ull;
            for (unsigned char c : s)
                h = (h ^ c) * 1099511628211ull;
            return h;
        }

        // GAMMA's own list of the installed version is kept in the instance, marked with the add-on list it came with:
        // after an update made by another program it is no longer the right one.
        fs::path base_file(const fs::path &gamma) { return gamma / ".xray-native-modlist.txt"; }
        std::string base_mark(const fs::path &gamma)
        {
            return "# " + std::to_string(fnv(read_text(gamma / "profiles" / kProfile / "modpack_maker_list.json"))) + "\n";
        }
        std::string read_base(const fs::path &gamma)
        {
            const std::string kept = read_text(base_file(gamma)), mark = base_mark(gamma);
            if (kept.compare(0, mark.size(), mark) == 0)
                return kept.substr(mark.size());
            // from the repository the tool keeps with the archives, at the commit it installed
            const fs::path repo = gamma / "downloads" / "Stalker_GAMMA.git";
            std::error_code ec;
            if (!fs::exists(repo, ec))
                return {};
            std::string commit;
            std::istringstream(read_text(gamma / "downloads" / "Stalker_GAMMA.applied-commit")) >> commit;
            std::string text;
            const std::atomic<bool> never{false};
            const int rc = run({"git", "-C", repo.string(), "show", (commit.empty() ? "HEAD" : commit) + ":G.A.M.M.A/modpack_data/modlist.txt"},
                               {}, never, [&](const std::string &l) { text += l + "\n"; });
            return rc == 0 ? text : std::string();
        }

        bool is_modlist(const std::string &text) { return text.find("\n+") != std::string::npos || text.compare(0, 1, "+") == 0; }

        bool merge_file(const fs::path &file, const std::string &base, const std::string &theirs, size_t &kept, std::string &error)
        {
            const Merged m = merge_modlist(base, read_text(file), theirs);
            kept = std::max(kept, m.kept);
            return !m.follows || write_text(file, m.text, error);
        }

        // every profile of the instance and of the launcher's copy of it gets the new list
        bool write_lists(const Config &config, const fs::path &gamma, std::string base, std::string theirs, size_t &kept, std::string &error)
        {
            std::error_code ec;
            for (std::string *list : {&base, &theirs})
            {
                std::string spelt;
                std::istringstream in(*list);
                for (std::string l; std::getline(in, l);)
                {
                    l.erase(l.find_last_not_of("\r\t ") + 1);
                    spelt += (l.size() > 1 && l[0] != '#' ? l[0] + mo2::folder_name(gamma / "mods", l.substr(1)) : l) + "\n";
                }
                *list = spelt;
            }
            fs::create_directories(gamma / "profiles" / kProfile, ec);
            const fs::path copy = mo2_copy_dir();
            const bool has_copy = fs::exists(copy / ".launcher-origin", ec) &&
                                  read_text(copy / ".launcher-origin") == fs::weakly_canonical(gamma, ec).string();
            if (has_copy && !prepare_mo2(config, nullptr, error)) // links the new mods
                return false;
            for (const fs::path &instance : {gamma, has_copy ? copy : fs::path()})
            {
                if (instance.empty())
                    continue;
                for (const auto &e : fs::directory_iterator(instance / "profiles", ec))
                {
                    const fs::path list = e.path() / "modlist.txt";
                    if ((fs::exists(list, ec) || e.path().filename() == kProfile) && !merge_file(list, base, theirs, kept, error))
                        return false;
                }
            }
            if (has_copy && !mo2::keep_lists(gamma, copy, error))
                return false;
            return write_text(base_file(gamma), base_mark(gamma) + theirs, error);
        }

        // the mod lists, MO2's and the player's settings, as they were before the update
        bool backup(const Config &config, std::string &error)
        {
            char stamp[32];
            const time_t now = time(nullptr);
            tm t{};
            localtime_r(&now, &t);
            strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &t);
            const fs::path gamma = config.mo2_dir, to = data_dir() / "gamma-backups" / stamp;
            std::error_code ec;
            const auto copy = [&](const fs::path &from, const fs::path &name) {
                if (std::error_code none; ec || !fs::exists(from, none))
                    return;
                fs::create_directories((to / name).parent_path(), ec);
                if (!ec)
                    fs::copy(from, to / name, fs::copy_options::recursive, ec);
            };
            for (const fs::path &instance : {gamma, mo2_copy_dir()})
                for (std::error_code none; const auto &e : fs::directory_iterator(instance / "profiles", none))
                    for (const char *name : {"modlist.txt", "settings.ini", "settings.txt"})
                        copy(e.path() / name, fs::path(instance == gamma ? "mo2" : "launcher") / e.path().filename() / name);
            copy(gamma / "ModOrganizer.ini", "ModOrganizer.ini");
            copy(fs::path(config.anomaly_dir) / "appdata" / "user.ltx", "user.ltx");
            if (ec)
                return error = "cannot make a backup in " + to.string() + ": " + ec.message(), false;
            return true;
        }

        // the tool writes ModOrganizer.ini anew: the player's programs and window layout come back, the version stays
        bool restore_ini(const fs::path &gamma, const std::string &before, std::string &error)
        {
            mo2::QtIni now, old;
            const fs::path file = gamma / "ModOrganizer.ini";
            if (before.empty() || !now.load(file, error))
                return before.empty();
            const std::string version = now.get_raw("General", "version");
            if (!write_text(file, before, error) || !old.load(file, error))
                return false;
            if (!version.empty())
                old.set_raw("General", "version", version);
            return write_text(file, old.text(), error);
        }

        std::string resume_of(const fs::path &gamma)
        {
            std::error_code ec;
            const fs::path file = gamma / "resume.txt";
            if (!fs::exists(file, ec))
                return {};
            return read_text(file).find("update apply") != std::string::npos ? "update" : "install";
        }

        // full-install or update apply. The tool notes every finished step in resume.txt, so a crash of it (seen in
        // 1.52.0 while it reads ModDB's pages) costs nothing: it is started again as long as it gets further.
        bool long_command(Task &task, State &state, const fs::path &exe, const fs::path &gamma, std::vector<std::string> args,
                          const std::string &kind, const Options &options, std::string &error)
        {
            const size_t plain = args.size();
            size_t done = 0;
            for (int stuck = 0;;)
            {
                args.resize(plain);
                if (resume_of(gamma) == kind)
                    args.push_back("--resume");
                bool crashed = false;
                error.clear();
                if (command(task, state, exe, args, options, error, {}, &crashed))
                    return true;
                if (!crashed || state.cancel)
                    return false;
                const std::string steps = read_text(gamma / "resume.txt");
                const size_t now = size_t(std::count(steps.begin(), steps.end(), '\n'));
                stuck = now > done ? 0 : stuck + 1;
                done = std::max(done, now);
                if (stuck == 3)
                    return false;
            }
        }

        bool enough_memory() // the faster Anomaly archive takes 4.8 GB to unpack
        {
            return uint64_t(sysconf(_SC_PHYS_PAGES)) * uint64_t(sysconf(_SC_PAGESIZE)) >= 12ull << 30;
        }

        bool full_install(Task &task, State &state, const fs::path &exe, const fs::path &gamma, const Options &options, std::string &error)
        {
            std::vector<std::string> args = {"full-install", "--preserve-user-settings", "--preserve-mcm-settings"};
            if (options.save_space)
                args.push_back("--minimal");
            if (enough_memory())
                args.push_back("--use-anomaly-mirror"); // checked by its sum, ModDB when it fails
            return long_command(task, state, exe, gamma, args, "install", options, error);
        }

        struct Finish // the last thing a worker does
        {
            Task &task;
            std::string error;
            ~Finish()
            {
                if (error.empty())
                    task.ok = true;
                else
                    task.fail(error);
                task.progress = -1.f;
                task.running = false;
            }
        };
    } // namespace

    Merged merge_modlist(const std::string &base_text, const std::string &mine_text, const std::string &theirs_text)
    {
        using Lines = std::vector<std::pair<std::string, char>>; // name, state; the file's order
        const auto parse = [](const std::string &text) {
            Lines out;
            std::istringstream in(text);
            for (std::string l; std::getline(in, l);)
            {
                while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t'))
                    l.pop_back();
                if (l.size() > 1 && (l[0] == '+' || l[0] == '-' || l[0] == '*'))
                    out.emplace_back(l.substr(1), l[0]);
            }
            return out;
        };
        const Lines theirs = parse(theirs_text);
        Lines base = parse(base_text), mine = parse(mine_text);
        // GAMMA numbers its add-ons, and one new in the middle renumbers the rest: the same add-on under its new number
        const auto bare = [](const std::string &name) {
            const size_t digits = name.find_first_not_of("0123456789");
            return digits && digits != std::string::npos && name.compare(digits, 2, "- ") == 0 ? name.substr(digits + 2) : std::string();
        };
        std::map<std::string, std::vector<std::string>> numbered; // bare name -> GAMMA's names
        for (const auto &[name, state] : theirs)
            if (const std::string n = bare(name); !n.empty())
                numbered[n].push_back(name);
        for (Lines *list : {&base, &mine})
        {
            std::map<std::string, size_t> count;
            for (const auto &[name, state] : *list)
                ++count[bare(name)];
            for (auto &[name, state] : *list)
                if (const auto it = numbered.find(bare(name)); it != numbered.end() && it->second.size() == 1 && count[it->first] == 1)
                    name = it->second.front();
        }
        const std::map<std::string, char> b(base.begin(), base.end()), m(mine.begin(), mine.end()), t(theirs.begin(), theirs.end());
        const auto state_in = [](const std::map<std::string, char> &list, const std::string &name) {
            const auto it = list.find(name);
            return it == list.end() ? char(0) : it->second;
        };
        Merged out;
        // a profile of the player's own making, with most of GAMMA off, is not brought to GAMMA's list
        size_t on = 0, same = 0;
        for (const auto &[name, state] : base.empty() ? theirs : base)
            if (state == '+')
                ++on, same += state_in(m, name) == '+';
        if (!mine.empty() && same * 2 < on)
            return out.follows = false, out.text = mine_text, out;

        Lines result;
        for (const auto &[name, state] : theirs)
        {
            const char own = state_in(m, name), was = state_in(b, name);
            char now = state;
            if (own && own != was && own != state)
                now = own, ++out.kept; // switched by the player
            else if (!own && was && !mine.empty())
                now = '-'; // the player removed it
            result.emplace_back(name, now);
        }
        // the player's own mods, each after the mod it followed
        size_t after = 0; // position behind the last common mod
        for (const auto &[name, state] : mine)
        {
            if (t.count(name))
            {
                after = size_t(std::find_if(result.begin(), result.end(), [&, &n = name](const auto &r) { return r.first == n; }) - result.begin()) + 1;
                continue;
            }
            if (b.count(name))
                continue; // gone from GAMMA
            // without the old list a mod named as GAMMA names its own is taken for one it dropped
            const bool gammas = base.empty() && (name.rfind("G.A.M.M.A.", 0) == 0 || !bare(name).empty());
            result.insert(result.begin() + long(after++), {name, gammas ? '-' : state});
            out.kept += !gammas;
        }
        out.text = "# This file was automatically generated by Mod Organizer.\r\n";
        for (const auto &[name, state] : result)
            out.text += state + name + "\r\n";
        return out;
    }

    bool update_unfinished(const Config &config) { return !config.mo2_dir.empty() && !resume_of(config.mo2_dir).empty(); }

    void install(Task &task, Config &config, fs::path folder, const Options &options, State &state)
    {
        Finish end{task, {}};
        std::string &error = end.error;
        std::error_code ec;
        folder = fs::absolute(folder, ec).lexically_normal();
        if (!folder.has_filename())
            folder = folder.parent_path();
        const auto taken = [&](const fs::path &p) { return fs::exists(p, ec) && !fs::is_empty(p, ec) && !fs::exists(p / kMarker, ec); };
        if (taken(folder))
        {
            Config found = config;
            found.anomaly_dir.clear();
            found.mo2_dir.clear();
            std::string none;
            if (detect_gamma(folder, found, none))
            {
                config.anomaly_dir = found.anomaly_dir, config.mo2_dir = found.mo2_dir, config.profile = found.profile;
                config.overlay_stamp.clear();
                save_config(config);
                task.set_status("GAMMA is already there: " + folder.string());
                return;
            }
            folder /= "STALKER-GAMMA";
            if (taken(folder))
                return void(error = folder.string() + " is not empty: choose another folder");
        }
        const bool made = fs::create_directories(folder, ec);
        if (ec)
            return void(error = "cannot create " + folder.string() + ": " + ec.message());
        // GAMMA's folders link to each other: not on FAT or exFAT; a Flatpak sees the home folder read-only
        const fs::path probe = folder / ".link-probe";
        fs::remove(probe, ec);
        fs::create_directory_symlink(folder, probe, ec);
        const std::string why = ec ? ec.message() : "";
        fs::remove(probe, ec);
        if (!why.empty())
            return void(error = "cannot make links in " + folder.string() + " (" + why + "): choose a writable folder on a Linux file system");
        const fs::path anomaly = folder / "anomaly", gamma = folder / "gamma";
        const uint64_t need = options.save_space ? 100 : 150;
        const fs::space_info space = fs::space(folder, ec);
        if (!ec && !fs::exists(folder / "cache", ec) && space.available < need * 1000000000ull)
        {
            if (made)
                fs::remove(folder, ec);
            return void(error = "not enough free space: " + std::to_string(need) + " GB needed, " +
                                std::to_string(space.available / 1000000000ull) + " GB free");
        }
        if (!write_text(folder / kMarker, "installed by X-Ray Native\n", error))
            return;
        config.gamma_root = folder.string(); // the installation can be continued from now on
        save_config(config);

        fs::path exe;
        const fs::path list = tool_home() / "modlist.txt";
        fs::create_directories(tool_home(), ec);
        if (!tool(task, state.cancel, exe, error) || !download(kModList, list, state.cancel, error))
            return;
        const std::string theirs = read_text(list);
        if (!is_modlist(theirs))
            return void(error = "GAMMA's mod list could not be read");
        task.set_status("reading GAMMA's list of add-ons");
        if (!configure(task, state, exe, anomaly, gamma, error) || !full_install(task, state, exe, gamma, options, error))
            return;
        size_t kept = 0;
        Config done = config;
        if (!write_lists(done, gamma, {}, theirs, kept, error) || !detect_gamma(folder, done, error))
            return;
        config.anomaly_dir = done.anomaly_dir, config.mo2_dir = done.mo2_dir, config.profile = kProfile;
        config.overlay_stamp.clear();
        config.gamma_root.clear();
        save_config(config);
        task.set_status("GAMMA is installed: " + folder.string());
    }

    void check(Task &task, const Config &config, State &state)
    {
        Finish end{task, {}};
        std::string &error = end.error;
        state.checked = false;
        state.changes.clear();
        fs::path exe;
        if (!tool(task, state.cancel, exe, error))
            return;
        task.set_status("checking for updates");
        if (!configure(task, state, exe, config.anomaly_dir, config.mo2_dir, error))
            return;
        std::error_code ec;
        if (!fs::exists(fs::path(config.mo2_dir) / "profiles" / kProfile / "modpack_maker_list.json", ec))
        {
            // installed by another program: what is there is not known, so everything is gone through once
            state.changes = {{"Modified", "G.A.M.M.A.", "", ""}};
            state.checked = true;
            task.set_status("");
            return;
        }
        if (!command(task, state, exe, {"update", "check"}, {}, error, [&](const json::Value &m) {
                for (const json::Value &u : m["updates"].a)
                    state.changes.push_back({u["status"].str(), u["addonName"].str(), u["oldZipName"].str(), u["newZipName"].str()});
            }))
            return;
        state.checked = true;
        task.set_status("");
    }

    void update(Task &task, Config &config, const Options &options, State &state)
    {
        Finish end{task, {}};
        std::string &error = end.error;
        const fs::path gamma = config.mo2_dir;
        std::error_code ec;
        fs::path exe;
        const fs::path list = tool_home() / "modlist.txt";
        fs::create_directories(tool_home(), ec);
        if (!tool(task, state.cancel, exe, error) || !download(kModList, list, state.cancel, error))
            return;
        const std::string theirs = read_text(list);
        if (!is_modlist(theirs))
            return void(error = "GAMMA's mod list could not be read");
        task.set_status("making a backup of the mod lists");
        // GAMMA's old list is written down before the tool fetches the new one
        const std::string base = read_base(gamma);
        if (!base.empty() && !write_text(base_file(gamma), base_mark(gamma) + base, error))
            return;
        const std::string ini = read_text(gamma / "ModOrganizer.ini");
        if (!backup(config, error) || !configure(task, state, exe, config.anomaly_dir, gamma, error))
            return;
        // from here the game folder's links may lead to files that are gone
        config.overlay_stamp.clear();
        save_config(config);
        const std::string resume = resume_of(gamma);
        if (resume != "install" && fs::exists(gamma / "profiles" / kProfile / "modpack_maker_list.json", ec))
        {
            std::vector<std::string> args = {"update", "apply", "--preserve-user-settings", "--preserve-mcm-settings"};
            if (options.save_space)
                args.push_back("--minimal");
            if (!long_command(task, state, exe, gamma, args, "update", options, error))
                return;
        }
        else if (!full_install(task, state, exe, gamma, options, error))
            return;
        size_t kept = 0;
        if (!restore_ini(gamma, ini, error) || !write_lists(config, gamma, base, theirs, kept, error))
            return;
        state.changes.clear();
        state.checked = true;
        task.set_status("GAMMA is updated" + (kept ? ", your changes to the mod list kept: " + std::to_string(kept) : std::string()));
    }
} // namespace launcher::gamma
