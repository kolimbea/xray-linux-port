#include "install.h"

#include <algorithm>
#include <ctime>
#include <map>
#include <regex>

namespace launcher::mo2
{
    namespace
    {
        std::string lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(tolower(c)); });
            return s;
        }

        std::string stamp()
        {
            const std::time_t t = std::time(nullptr);
            std::tm tm{};
            localtime_r(&t, &tm);
            char buf[32];
            std::strftime(buf, sizeof buf, "%Y_%m_%d_%H_%M_%S", &tm);
            return buf;
        }

        size_t depth(const std::string &folder) { return folder.empty() ? 0 : size_t(std::count(folder.begin(), folder.end(), '/')) + 1; }

        // MO2's game short name for meta.ini (Anomaly's plugin: "stalkeranomaly")
        std::string game_short_name(const Instance &instance)
        {
            QtIni ini;
            std::string err;
            ini.load(instance.dir / "ModOrganizer.ini", err);
            std::string name = lower(ini.get("General", "gameName", "STALKER Anomaly"));
            name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
            return name;
        }

        // to the trash under a name that is not taken
        bool to_trash(const Instance &instance, const fs::path &folder, std::string &error)
        {
            std::error_code ec;
            const fs::path trash = trash_dir(instance);
            fs::create_directories(trash, ec);
            fs::path dst = trash / (folder.filename().string() + "." + stamp());
            for (int n = 2; fs::exists(dst, ec); ++n)
                dst = trash / (folder.filename().string() + "." + stamp() + "-" + std::to_string(n));
            fs::rename(folder, dst, ec);
            if (ec)
                return error = "cannot move " + folder.string() + " to " + trash.string() + ": " + ec.message(), false;
            return true;
        }
    } // namespace

    fs::path trash_dir(const Instance &instance) { return instance.dir / ".launcher-trash"; }

    bool inspect_archive(const fs::path &file, ArchiveInfo &out, std::string &error)
    {
        out = {};
        if (!archive::list(file, out.items, error))
            return false;
        // folders by what they hold right in them
        std::map<std::string, bool> data; // folder -> has gamedata/db/appdata
        data[""] = false;
        for (const auto &i : out.items)
        {
            const size_t s = i.path.rfind('/');
            const std::string parent = s == std::string::npos ? "" : i.path.substr(0, s);
            const std::string name = lower(s == std::string::npos ? i.path : i.path.substr(s + 1));
            if (i.dir)
            {
                data.emplace(i.path, false);
                if (name == "gamedata" || name == "db" || name == "appdata")
                    data[parent] = true;
            }
            else if (name == "moduleconfig.xml" && lower(parent.substr(parent.rfind('/') == std::string::npos ? 0 : parent.rfind('/') + 1)) == "fomod" &&
                     !out.has_fomod)
            {
                const size_t f = parent.rfind('/');
                out.fomod = f == std::string::npos ? "" : parent.substr(0, f);
                out.has_fomod = true;
            }
        }
        for (const auto &[folder, has] : data)
            if (has)
                out.roots.push_back(folder);
        if (out.roots.empty())
            return true;
        std::sort(out.roots.begin(), out.roots.end(), [](const std::string &a, const std::string &b) {
            return depth(a) != depth(b) ? depth(a) < depth(b) : a < b;
        });
        // one shallowest data folder is the mod; several at the same depth are options the player picks
        // from (archives with "1 - Option A/gamedata", "2 - Option B/gamedata")
        out.root = out.roots[0];
        out.root_found = out.roots.size() == 1 || depth(out.roots[1]) > depth(out.roots[0]);
        return true;
    }

    std::string guess_mod_name(const fs::path &archive)
    {
        std::string n = archive.filename().string();
        for (const char *ext : {".tar.gz", ".tar.xz", ".tar.zst", ".tar.bz2", ".zip", ".7z", ".rar", ".tar", ".tgz"})
        {
            const std::string e = ext;
            if (n.size() > e.size() && lower(n.substr(n.size() - e.size())) == e)
            {
                n.resize(n.size() - e.size());
                break;
            }
        }
        // Nexus: <name>-<mod id>-<version parts>-<unix time>
        static const std::regex nexus(R"(^(.+?)-\d+(-[0-9A-Za-z]+)*-\d{9,11}$)");
        std::smatch m;
        if (std::regex_match(n, m, nexus))
            n = m[1].str();
        std::replace(n.begin(), n.end(), '_', ' ');
        while (!n.empty() && (n.back() == ' ' || n.back() == '.'))
            n.pop_back();
        while (!n.empty() && n.front() == ' ')
            n.erase(n.begin());
        return n;
    }

    namespace
    {
        // the common part of the installs: meta.ini, then the files made by `fill` into the mod's folder
        // (Merge) or beside it and put in place by a rename
        bool install_with(const Instance &instance, const fs::path &archive, const std::string &name, IfExists if_exists,
                          const std::function<bool(const fs::path &into, std::string &error)> &fill, std::string &error)
        {
            error.clear();
            if (!valid_name(name))
                return error = "not a valid mod name: \"" + name + "\"", false;
            std::error_code ec;
            const fs::path dst = instance.mods_dir() / name;
            const bool exists = fs::exists(dst, ec);
            // the old meta.ini (notes, colour, category, url) carries over to the new files
            QtIni meta;
            if (exists && !meta.load(dst / "meta.ini", error))
                return false;
            if (!exists)
            {
                meta.set("General", "gameName", game_short_name(instance));
                meta.set("General", "modid", "0");
                meta.set("General", "version", "");
                meta.set("General", "newestVersion", "");
                meta.set("General", "category", "-1,");
            }
            meta.set("General", "installationFile", archive.filename().string());

            if (exists && if_exists == IfExists::Merge)
                return own_mod(dst, error) && fill(dst, error) && meta.save(dst / "meta.ini", error);
            const fs::path work = instance.mods_dir() / ".launcher-install", tmp = work / name;
            fs::remove_all(tmp, ec); // a leftover of an install that crashed
            const bool ok = fill(tmp, error) && meta.save(tmp / "meta.ini", error) && (!exists || to_trash(instance, dst, error));
            if (ok)
            {
                fs::rename(tmp, dst, ec);
                if (ec)
                    error = "cannot move the installed files to " + dst.string() + ": " + ec.message();
            }
            fs::remove_all(tmp, ec);
            fs::remove(work, ec); // only when empty: MO2 on Windows would list the folder as a mod
            return ok && error.empty();
        }
    } // namespace

    bool install_mod(const Instance &instance, const fs::path &archive, const std::string &root, const std::string &name,
                     IfExists if_exists, std::string &error, const std::function<bool(uint64_t, uint64_t)> &progress)
    {
        return install_with(
            instance, archive, name, if_exists,
            [&](const fs::path &into, std::string &err) { return archive::extract(archive, root, into, err, progress); }, error);
    }

    bool install_fomod(const Instance &instance, const fs::path &archive, const std::string &base,
                       const std::vector<fomod::FileOp> &ops, const std::string &name, IfExists if_exists, std::string &error,
                       const std::function<bool(uint64_t, uint64_t)> &progress)
    {
        return install_with(
            instance, archive, name, if_exists,
            [&](const fs::path &into, std::string &err) {
                std::error_code ec;
                const fs::path src = instance.mods_dir() / ".launcher-install" / (name + ".fomod-source");
                fs::remove_all(src, ec);
                bool ok = archive::extract(archive, base, src, err, progress);
                archive::CaseTree from(src), to(into);
                fs::create_directories(into, ec);
                // a file to its destination, merged by case like the archive's own names
                auto copy_one = [&](const fs::path &file, const std::string &dest) {
                    const fs::path target = to.place(dest, false, ec);
                    if (!ec)
                        fs::copy_file(file, target, fs::copy_options::overwrite_existing, ec);
                    if (ec)
                        err = "cannot write " + target.string() + ": " + ec.message(), ok = false;
                };
                for (const auto &op : ops)
                {
                    if (!ok)
                        break;
                    std::string s = op.source, d = op.destination;
                    if (!archive::clean_path(s) || !archive::clean_path(d))
                    {
                        err = "unsafe path in ModuleConfig.xml: " + op.source + " -> " + op.destination, ok = false;
                        break;
                    }
                    const fs::path found = from.find(s);
                    if (found.empty())
                    {
                        err = "ModuleConfig.xml names a file the archive lacks: " + op.source, ok = false;
                        break;
                    }
                    if (!op.folder || !fs::is_directory(found, ec))
                    {
                        copy_one(found, d);
                        continue;
                    }
                    if (!d.empty())
                        to.place(d, true, ec);
                    for (auto it = fs::recursive_directory_iterator(found, ec); ok && it != fs::recursive_directory_iterator(); it.increment(ec))
                        if (it->is_regular_file(ec))
                        {
                            const std::string rel = it->path().lexically_relative(found).generic_string();
                            copy_one(it->path(), d.empty() ? rel : d + "/" + rel);
                        }
                }
                fs::remove_all(src, ec);
                return ok;
            },
            error);
    }

    bool create_mod(const Instance &instance, const std::string &name, bool from_overwrite, std::string &error)
    {
        error.clear();
        if (!valid_name(name))
            return error = "not a valid mod name: \"" + name + "\"", false;
        std::error_code ec;
        const fs::path dst = instance.mods_dir() / name;
        if (fs::exists(dst, ec))
            return error = "a mod \"" + name + "\" exists already", false;
        QtIni meta;
        meta.set("General", "gameName", game_short_name(instance));
        meta.set("General", "modid", "0");
        meta.set("General", "version", "");
        meta.set("General", "newestVersion", "");
        meta.set("General", "category", "-1,");
        const fs::path work = instance.mods_dir() / ".launcher-install", tmp = work / name;
        fs::remove_all(tmp, ec);
        fs::create_directories(tmp, ec);
        bool ok = !ec && meta.save(tmp / "meta.ini", error);
        if (ec)
            error = "cannot create " + tmp.string() + ": " + ec.message();
        // overwrite/ is on the same disk: its files move, they are not copied
        if (ok && from_overwrite)
            for (const auto &e : fs::directory_iterator(instance.overwrite_dir(), ec))
            {
                fs::rename(e.path(), tmp / e.path().filename(), ec);
                if (ec)
                {
                    error = "cannot move " + e.path().string() + ": " + ec.message(), ok = false;
                    break;
                }
            }
        if (ok)
        {
            fs::rename(tmp, dst, ec);
            if (ec)
                error = "cannot create " + dst.string() + ": " + ec.message(), ok = false;
        }
        if (!ok && from_overwrite) // what was moved goes back
            for (const auto &e : fs::directory_iterator(tmp, ec))
                if (e.path().filename() != "meta.ini")
                    fs::rename(e.path(), instance.overwrite_dir() / e.path().filename(), ec);
        fs::remove_all(tmp, ec);
        fs::remove(work, ec);
        return ok;
    }

    bool remove_mod(const Instance &instance, const std::string &name, std::string &error)
    {
        std::error_code ec;
        if (!valid_name(name) || !fs::is_directory(instance.mods_dir() / name, ec))
            return error = "no mod folder \"" + name + "\"", false;
        return to_trash(instance, instance.mods_dir() / name, error);
    }

    fs::path installation_archive(const Instance &instance, const std::string &mod)
    {
        QtIni meta;
        std::string err;
        if (!meta.load(instance.mods_dir() / mod / "meta.ini", err))
            return {};
        const std::string f = meta.get("General", "installationFile");
        if (f.empty())
            return {};
        std::error_code ec;
        if (fs::path(f).is_absolute() && fs::is_regular_file(f, ec))
            return f;
        // a bare name, or a path of another system ("C:\\Downloads\\x.7z"): looked for in the downloads
        const fs::path p = instance.downloads_dir() / f.substr(f.find_last_of("/\\") == std::string::npos ? 0 : f.find_last_of("/\\") + 1);
        return fs::is_regular_file(p, ec) ? p : fs::path();
    }
} // namespace launcher::mo2
