#include "mod_archive.h"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <set>

namespace launcher::archive
{
    namespace
    {
        struct Reader
        {
            ::archive *a = archive_read_new();
            ~Reader() { archive_read_free(a); }
            bool open(const fs::path &file, std::string &error)
            {
                archive_read_support_filter_all(a);
                archive_read_support_format_all(a);
                if (archive_read_open_filename(a, file.c_str(), 1 << 16) != ARCHIVE_OK)
                    return error = file.filename().string() + ": " + why(), false;
                return true;
            }
            std::string why() const
            {
                const char *e = archive_error_string(a);
                return e ? e : "not an archive libarchive reads";
            }
        };

        // the entry's path as UTF-8 (zip names in the old DOS code page are converted by libarchive)
        std::string entry_path(archive_entry *e)
        {
            const char *p = archive_entry_pathname_utf8(e);
            if (!p)
                p = archive_entry_pathname(e);
            return p ? p : "";
        }

        std::string lower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(tolower(c)); });
            return s;
        }
    } // namespace

    bool clean_path(std::string &path)
    {
        std::replace(path.begin(), path.end(), '\\', '/');
        if (!path.empty() && path[0] == '/')
            return false;
        if (path.size() > 1 && path[1] == ':') // C:...
            return false;
        std::string out;
        size_t b = 0;
        while (b <= path.size())
        {
            const size_t e = std::min(path.find('/', b), path.size());
            const std::string part = path.substr(b, e - b);
            b = e + 1;
            if (part.empty() || part == ".")
                continue;
            if (part == "..")
                return false;
            out += (out.empty() ? "" : "/") + part;
        }
        path = out;
        return true;
    }

    bool list(const fs::path &file, std::vector<Item> &out, std::string &error)
    {
        out.clear();
        Reader r;
        if (!r.open(file, error))
            return false;
        std::set<std::string> dirs, files;
        archive_entry *e = nullptr;
        for (;;)
        {
            const int rc = archive_read_next_header(r.a, &e);
            if (rc == ARCHIVE_EOF)
                break;
            if (rc < ARCHIVE_WARN)
                return error = file.filename().string() + ": " + r.why(), false;
            if (archive_entry_is_encrypted(e))
                return error = file.filename().string() + ": password-protected archives are not supported", false;
            std::string p = entry_path(e);
            if (!clean_path(p))
                return error = file.filename().string() + ": unsafe path in the archive: " + entry_path(e), false;
            if (p.empty())
                continue;
            const auto type = archive_entry_filetype(e);
            if (type == AE_IFDIR)
                dirs.insert(p);
            else if (type == AE_IFREG)
            {
                if (files.insert(p).second)
                    out.push_back({p, false, archive_entry_size_is_set(e) ? uint64_t(archive_entry_size(e)) : 0});
            }
            // links and devices are left out: a mod is plain files
            for (size_t s = p.rfind('/'); s != std::string::npos && s > 0; s = p.rfind('/', s - 1))
                dirs.insert(p.substr(0, s));
            archive_read_data_skip(r.a);
        }
        for (const auto &d : dirs)
            if (!files.count(d))
                out.push_back({d, true, 0});
        std::sort(out.begin(), out.end(), [](const Item &x, const Item &y) { return x.path < y.path; });
        return true;
    }

    bool extract(const fs::path &file, const std::string &prefix, const fs::path &dest, std::string &error,
                 const std::function<bool(uint64_t, uint64_t)> &progress)
    {
        std::vector<Item> items;
        if (!list(file, items, error))
            return false;
        const std::string pre = prefix.empty() ? "" : prefix + "/";
        uint64_t total = 0, done = 0;
        for (const auto &i : items)
            if (!i.dir && i.path.compare(0, pre.size(), pre) == 0)
                total += i.size;

        std::error_code ec;
        fs::create_directories(dest, ec);
        if (ec)
            return error = "cannot create " + dest.string() + ": " + ec.message(), false;
        // the names already made in each folder, by their lower case, to merge "Gamedata" into "gamedata"
        std::map<fs::path, std::map<std::string, std::string>> names;
        auto resolve = [&](const std::string &rel, bool last_is_dir) -> fs::path {
            fs::path at = dest;
            size_t b = 0;
            while (b < rel.size())
            {
                const size_t e = std::min(rel.find('/', b), rel.size());
                const std::string part = rel.substr(b, e - b);
                const bool is_last = e == rel.size();
                auto &known = names[at];
                if (known.empty())
                    for (const auto &d : fs::directory_iterator(at, ec))
                        known.emplace(lower(d.path().filename().string()), d.path().filename().string());
                const auto [it, added] = known.emplace(lower(part), part);
                at /= it->second;
                if (!is_last || last_is_dir)
                    fs::create_directory(at, ec);
                b = e + 1;
            }
            return at;
        };

        Reader r;
        if (!r.open(file, error))
            return false;
        archive_entry *e = nullptr;
        std::unique_ptr<char[]> buf(new char[1 << 16]);
        for (;;)
        {
            const int rc = archive_read_next_header(r.a, &e);
            if (rc == ARCHIVE_EOF)
                break;
            if (rc < ARCHIVE_WARN)
                return error = file.filename().string() + ": " + r.why(), false;
            std::string p = entry_path(e);
            if (!clean_path(p)) // list() refused these already; the archive changed meanwhile
                return error = file.filename().string() + ": unsafe path in the archive", false;
            const auto type = archive_entry_filetype(e);
            if ((type != AE_IFREG && type != AE_IFDIR) || p.size() <= pre.size() || p.compare(0, pre.size(), pre) != 0)
            {
                archive_read_data_skip(r.a);
                continue;
            }
            const std::string rel = p.substr(pre.size());
            const fs::path target = resolve(rel, type == AE_IFDIR);
            if (ec)
                return error = "cannot create a folder in " + dest.string() + ": " + ec.message(), false;
            if (type == AE_IFDIR)
                continue;
            std::ofstream out(target, std::ios::binary | std::ios::trunc);
            if (!out)
                return error = "cannot write " + target.string(), false;
            for (;;)
            {
                const la_ssize_t n = archive_read_data(r.a, buf.get(), 1 << 16);
                if (n == 0)
                    break;
                if (n < 0)
                    return error = file.filename().string() + ": " + rel + ": " + r.why(), false;
                out.write(buf.get(), n);
                done += uint64_t(n);
                if (progress && !progress(done, total))
                    return error = "cancelled", false;
            }
            if (!out.flush())
                return error = "cannot write " + target.string() + " (disk full?)", false;
        }
        return true;
    }
} // namespace launcher::archive
