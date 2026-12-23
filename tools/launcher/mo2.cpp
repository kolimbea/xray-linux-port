#include <map>
#include "mo2.h"
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <strings.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <functional>
#include <mutex>
#include <set>
#include <sstream>

namespace launcher::mo2
{
    namespace
    {
        bool read_text(const fs::path &file, std::string &out, std::string &error)
        {
            std::ifstream f(file, std::ios::binary);
            if (!f)
                return error = "cannot read " + file.string(), false;
            std::ostringstream s;
            s << f.rdbuf();
            out = s.str();
            return true;
        }

        // lines without their end; reports whether the file used CRLF and ended with a newline
        std::vector<std::string> split_lines(const std::string &text, bool &crlf, bool &final_newline)
        {
            std::vector<std::string> lines;
            crlf = text.find("\r\n") != std::string::npos || text.empty();
            final_newline = text.empty() || text.back() == '\n';
            size_t pos = 0;
            while (pos < text.size())
            {
                size_t end = text.find('\n', pos);
                if (end == std::string::npos)
                    end = text.size();
                std::string line = text.substr(pos, end - pos);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                lines.push_back(std::move(line));
                pos = end + 1;
            }
            return lines;
        }

        std::string trim(const std::string &s)
        {
            const size_t a = s.find_first_not_of(" \t");
            if (a == std::string::npos)
                return {};
            const size_t b = s.find_last_not_of(" \t");
            return s.substr(a, b - a + 1);
        }

        // Qt writes key characters outside [A-Za-z0-9_-.] percent-encoded (and '/' as '\\' for groups)
        std::string encode_key(const std::string &key)
        {
            std::string out;
            for (unsigned char c : key)
            {
                if (isalnum(c) || c == '_' || c == '-' || c == '.' || c == '\\' || c >= 0x80)
                    out += char(c);
                else
                {
                    char buf[4];
                    snprintf(buf, sizeof buf, "%%%02X", c);
                    out += buf;
                }
            }
            return out;
        }

        std::string timestamp()
        {
            const std::time_t t = std::time(nullptr);
            std::tm tm{};
            localtime_r(&t, &tm);
            char buf[32];
            std::strftime(buf, sizeof buf, "%Y_%m_%d_%H_%M_%S", &tm);
            return buf;
        }

        bool is_backup_name(const std::string &file, const std::string &base)
        {
            // <base>.yyyy_MM_dd_hh_mm_ss
            if (file.size() != base.size() + 20 || file.compare(0, base.size() + 1, base + ".") != 0)
                return false;
            for (size_t i = 0; i < 19; ++i)
            {
                const char c = file[base.size() + 1 + i];
                if ((i == 4 || i == 7 || i == 10 || i == 13 || i == 16) ? c != '_' : !isdigit((unsigned char)c))
                    return false;
            }
            return true;
        }
    } // namespace

    // ---- QtIni ----

    std::string qt_ini_encode(const std::string &v)
    {
        // as QSettings' iniEscapedString: quotes when the value has a separator or edge spaces
        bool quote = !v.empty() && (v.front() == ' ' || v.back() == ' ');
        std::string body;
        for (unsigned char c : v)
        {
            switch (c)
            {
            case '\\': body += "\\\\"; break;
            case '"': body += "\\\""; break;
            case '\n': body += "\\n"; break;
            case '\r': body += "\\r"; break;
            case '\t': body += "\\t"; break;
            case ';':
            case ',':
            case '=':
                quote = true;
                body += char(c);
                break;
            default:
                if (c < 0x20)
                {
                    char buf[8];
                    snprintf(buf, sizeof buf, "\\x%x", c);
                    body += buf;
                }
                else
                    body += char(c);
            }
        }
        if (!v.empty() && v.front() == '@')
            body.insert(0, "@"); // Qt marks a literal '@' start as "@@"
        return quote ? "\"" + body + "\"" : body;
    }

    std::string qt_ini_decode(const std::string &raw)
    {
        std::string s = raw;
        if (s.rfind("@ByteArray(", 0) == 0 && !s.empty() && s.back() == ')')
            s = s.substr(11, s.size() - 12);
        else if (s.rfind("@@", 0) == 0)
            s = s.substr(1);
        std::string out;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const char c = s[i];
            if (c == '"') // quotes only group; they are not part of the value
                continue;
            if (c == '\\' && i + 1 < s.size())
            {
                const char n = s[++i];
                switch (n)
                {
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'a': out += '\a'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'v': out += '\v'; break;
                case 'x':
                {
                    // \xHHHH: a UTF-16 code unit (Qt 5) or a byte; written back as UTF-8
                    size_t j = i + 1;
                    unsigned v = 0;
                    while (j < s.size() && j < i + 5 && isxdigit((unsigned char)s[j]))
                        v = v * 16 + unsigned(isdigit((unsigned char)s[j]) ? s[j] - '0' : (tolower(s[j]) - 'a' + 10)), ++j;
                    i = j - 1;
                    if (v < 0x80)
                        out += char(v);
                    else if (v < 0x800)
                        out += char(0xC0 | (v >> 6)), out += char(0x80 | (v & 0x3F));
                    else
                        out += char(0xE0 | (v >> 12)), out += char(0x80 | ((v >> 6) & 0x3F)), out += char(0x80 | (v & 0x3F));
                    break;
                }
                default: out += n; // \\ \" and anything else literal
                }
                continue;
            }
            out += c;
        }
        return out;
    }

    bool QtIni::load(const fs::path &file, std::string &error)
    {
        lines_.clear();
        bom_ = false;
        crlf_ = true;
        final_newline_ = true;
        std::error_code ec;
        if (!fs::exists(file, ec))
            return true;
        std::string text;
        if (!read_text(file, text, error))
            return false;
        if (text.rfind("\xEF\xBB\xBF", 0) == 0)
            bom_ = true, text.erase(0, 3);
        lines_ = split_lines(text, crlf_, final_newline_);
        return true;
    }

    std::string QtIni::text() const
    {
        std::string out = bom_ ? "\xEF\xBB\xBF" : "";
        const char *nl = crlf_ ? "\r\n" : "\n";
        for (size_t i = 0; i < lines_.size(); ++i)
        {
            out += lines_[i];
            if (i + 1 < lines_.size() || final_newline_)
                out += nl;
        }
        return out;
    }

    bool QtIni::save(const fs::path &file, std::string &error) const { return write_file_atomic(file, text(), error); }

    long QtIni::find(const std::string &section, const std::string &key) const
    {
        const std::string want = encode_key(key);
        std::string cur = "General"; // keys before any section belong to [General]
        for (size_t i = 0; i < lines_.size(); ++i)
        {
            const std::string t = trim(lines_[i]);
            if (t.size() >= 2 && t.front() == '[' && t.back() == ']')
            {
                cur = t.substr(1, t.size() - 2);
                continue;
            }
            if (cur != section)
                continue;
            const size_t eq = t.find('=');
            if (eq != std::string::npos && trim(t.substr(0, eq)) == want)
                return long(i);
        }
        return -1;
    }

    bool QtIni::has(const std::string &section, const std::string &key) const { return find(section, key) >= 0; }

    std::string QtIni::get(const std::string &section, const std::string &key, const std::string &def) const
    {
        const long i = find(section, key);
        if (i < 0)
            return def;
        const std::string &l = lines_[size_t(i)];
        return qt_ini_decode(trim(l.substr(l.find('=') + 1)));
    }

    std::string QtIni::get_raw(const std::string &section, const std::string &key) const
    {
        const long i = find(section, key);
        if (i < 0)
            return {};
        const std::string &l = lines_[size_t(i)];
        return trim(l.substr(l.find('=') + 1));
    }

    bool read_color(const std::string &raw, uint8_t rgb[3])
    {
        // @Variant(<QDataStream of a QVariant>): quint32 type 67 (QColor), then the QColor: qint8 spec
        // (0 invalid, 1 rgb), quint16 alpha, red, green, blue, pad; Qt's ini escapes: \0, \xHH..., octal
        static const std::string pre = "@Variant(";
        if (raw.compare(0, pre.size(), pre) != 0 || raw.back() != ')')
            return false;
        std::vector<uint8_t> b;
        for (size_t i = pre.size(); i + 1 < raw.size();)
        {
            if (raw[i] != '\\')
            {
                b.push_back(uint8_t(raw[i++]));
                continue;
            }
            ++i;
            int base = 8;
            if (raw[i] == 'x')
                base = 16, ++i;
            size_t n = 0;
            unsigned v = 0;
            while (i < raw.size() - 1 && isxdigit((unsigned char)raw[i]) && (base == 16 || (raw[i] >= '0' && raw[i] <= '7')) &&
                   (base == 16 || n < 3))
                v = v * unsigned(base) + unsigned(isdigit((unsigned char)raw[i]) ? raw[i] - '0' : (tolower(raw[i]) - 'a' + 10)), ++i, ++n;
            if (n == 0) // \\, \" and the like
                b.push_back(uint8_t(raw[i++]));
            else
                b.push_back(uint8_t(v));
        }
        if (b.size() < 15 || b[0] || b[1] || b[2] || b[3] != 0x43 || b[4] != 1)
            return false;
        for (int c = 0; c < 3; ++c)
            rgb[c] = b[size_t(7 + 2 * c)]; // the high byte of red, green, blue
        return true;
    }

    std::string color_raw(const uint8_t *rgb)
    {
        std::vector<uint8_t> b = {0, 0, 0, 0x43, uint8_t(rgb ? 1 : 0), 0xff, 0xff};
        for (int c = 0; c < 3; ++c)
            b.push_back(rgb ? rgb[c] : 0), b.push_back(rgb ? rgb[c] : 0); // 16 bit: c * 257
        b.push_back(0), b.push_back(0);
        std::string out = "@Variant(";
        char buf[8];
        for (uint8_t v : b) // every byte escaped: no ambiguity with a following hex digit
            snprintf(buf, sizeof buf, v ? "\\x%x" : "\\0", v), out += buf;
        return out + ")";
    }

    void QtIni::set(const std::string &section, const std::string &key, const std::string &value)
    {
        set_raw(section, key, qt_ini_encode(value));
    }

    void QtIni::set_raw(const std::string &section, const std::string &key, const std::string &raw)
    {
        const std::string line = encode_key(key) + "=" + raw;
        if (const long i = find(section, key); i >= 0)
        {
            lines_[size_t(i)] = line;
            return;
        }
        // append to the section (after its last non-empty line), or a new section at the end
        std::string cur = "General";
        long insert_at = -1;
        bool found = false;
        for (size_t i = 0; i < lines_.size(); ++i)
        {
            const std::string t = trim(lines_[i]);
            if (t.size() >= 2 && t.front() == '[' && t.back() == ']')
            {
                cur = t.substr(1, t.size() - 2);
                if (cur == section)
                    found = true, insert_at = long(i) + 1;
                continue;
            }
            if (cur == section && !t.empty())
                insert_at = long(i) + 1;
        }
        if (found || (section == "General" && insert_at >= 0))
        {
            lines_.insert(lines_.begin() + insert_at, line);
            return;
        }
        if (!lines_.empty() && !trim(lines_.back()).empty())
            lines_.push_back("");
        lines_.push_back("[" + section + "]");
        lines_.push_back(line);
    }

    // ---- modlist.txt ----

    bool Entry::separator() const
    {
        static const std::string suffix = "_separator";
        return name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    std::string Entry::display() const { return separator() ? name.substr(0, name.size() - 10) : name; }

    bool read_modlist(const fs::path &file, ModList &out, std::string &error)
    {
        out = {};
        std::string text;
        if (!read_text(file, text, error))
            return false;
        if (text.rfind("\xEF\xBB\xBF", 0) == 0)
            text.erase(0, 3);
        bool final_newline;
        const auto lines = split_lines(text, out.crlf, final_newline);
        std::set<std::string> seen;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const std::string &l = lines[i];
            if (l.empty())
                continue;
            if (l[0] == '#')
            {
                if (out.entries.empty())
                    out.header.push_back(l);
                continue;
            }
            if ((l[0] != '+' && l[0] != '-' && l[0] != '*') || l.size() < 2)
                return error = file.string() + ":" + std::to_string(i + 1) + ": not a mod line: " + l, false;
            const std::string name = l.substr(1);
            if (!seen.insert(name).second)
                continue; // MO2 keeps the first (highest priority) line of a mod listed twice
            out.entries.push_back({name, l[0]});
        }
        std::reverse(out.entries.begin(), out.entries.end());
        return true;
    }

    std::string folder_name(const fs::path &mods, const std::string &name)
    {
        std::error_code ec;
        if (fs::exists(mods / name, ec))
            return name;
        for (const auto &e : fs::directory_iterator(mods, ec))
            if (const std::string on_disk = e.path().filename().string(); strcasecmp(on_disk.c_str(), name.c_str()) == 0)
                return on_disk;
        return name;
    }

    std::string format_modlist(const ModList &list)
    {
        const char *nl = list.crlf ? "\r\n" : "\n";
        std::string out;
        for (const auto &h : list.header)
            out += h + nl;
        for (auto it = list.entries.rbegin(); it != list.entries.rend(); ++it)
            out += std::string(1, it->state) + it->name + nl;
        return out;
    }

    bool write_file_atomic(const fs::path &file, const std::string &data, std::string &error)
    {
        if (!writable(file, error))
            return false;
        // not "<name>.XXXXXX": MO2 offers six-letter suffixes as crash leftovers in its restore dialog
        const fs::path tmp = file.string() + ".launcher-tmp";
        {
            std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
            if (!f)
                return error = "cannot write " + tmp.string(), false;
            f.write(data.data(), std::streamsize(data.size()));
            f.flush();
            if (!f)
                return error = "cannot write " + tmp.string(), false;
        }
        std::error_code ec;
        fs::rename(tmp, file, ec);
        if (ec)
        {
            fs::remove(tmp, ec);
            return error = "cannot replace " + file.string(), false;
        }
        return true;
    }

    // ---- instance ----

    bool valid_name(const std::string &name)
    {
        if (name.empty() || name == "." || name == ".." || name.back() == ' ' || name.back() == '.' || name.front() == ' ')
            return false;
        for (unsigned char c : name)
            if (c < 0x20 || std::string_view("<>:\"/\\|?*").find(char(c)) != std::string_view::npos)
                return false;
        return true;
    }

    bool Instance::open(const fs::path &instance_dir, std::string &error)
    {
        dir = instance_dir;
        std::error_code ec;
        if (!fs::is_directory(mods_dir(), ec) || !fs::is_directory(profiles_dir(), ec))
            return error = "not a Mod Organizer 2 instance (no mods/ and profiles/): " + dir.string(), false;
        return true;
    }

    fs::path Instance::downloads_dir() const
    {
        QtIni ini;
        std::string err;
        if (ini.load(dir / "ModOrganizer.ini", err))
        {
            std::string d = ini.get("Settings", "download_directory");
            if (!d.empty())
            {
                // MO2 under Wine stores Z:/home/... ; Z: is the Linux root
                if (d.size() > 2 && (d[0] == 'Z' || d[0] == 'z') && d[1] == ':')
                    d = d.substr(2);
                std::replace(d.begin(), d.end(), '\\', '/');
                return d;
            }
        }
        return dir / "downloads";
    }

    std::vector<std::string> Instance::profiles() const
    {
        std::vector<std::string> out;
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(profiles_dir(), ec))
            if (e.is_directory(ec) && fs::exists(e.path() / "modlist.txt", ec))
                out.push_back(e.path().filename().string());
        std::sort(out.begin(), out.end());
        return out;
    }

    std::string Instance::selected_profile() const
    {
        QtIni ini;
        std::string err;
        ini.load(dir / "ModOrganizer.ini", err);
        return ini.get("General", "selected_profile");
    }

    bool Instance::select_profile(const std::string &name, std::string &error)
    {
        QtIni ini;
        if (!ini.load(dir / "ModOrganizer.ini", error))
            return false;
        ini.set_raw("General", "selected_profile", "@ByteArray(" + name + ")");
        return ini.save(dir / "ModOrganizer.ini", error);
    }

    std::vector<std::string> Instance::mod_folders() const
    {
        std::vector<std::string> out;
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(mods_dir(), ec))
            if (e.is_directory(ec) && e.path().filename().string()[0] != '.') // .launcher-install: work folders
                out.push_back(e.path().filename().string());
        std::sort(out.begin(), out.end());
        return out;
    }

    bool Instance::create_profile(const std::string &name, const std::string &copy_from, std::string &error)
    {
        if (!valid_name(name))
            return error = "not a valid profile name: \"" + name + "\"", false;
        const fs::path dst = profiles_dir() / name;
        std::error_code ec;
        if (fs::exists(dst, ec))
            return error = "a profile \"" + name + "\" exists already", false;
        if (!copy_from.empty())
        {
            const fs::path src = profiles_dir() / copy_from;
            if (!fs::exists(src / "modlist.txt", ec))
                return error = "no profile \"" + copy_from + "\"", false;
            fs::create_directories(dst, ec);
            for (const auto &e : fs::directory_iterator(src, ec))
            {
                if (e.path().filename() == "saves")
                    continue; // a profile's local saves stay its own
                fs::copy(e.path(), dst / e.path().filename(), fs::copy_options::recursive, ec);
                if (ec)
                    return error = "cannot copy " + e.path().string() + ": " + ec.message(), false;
            }
            return true;
        }
        // new: every mod disabled, in the order of the selected profile, then the rest
        ModList list;
        list.header.push_back("# This file was automatically generated by Mod Organizer.");
        Profile base;
        std::string ignored;
        if (base.load(*this, selected_profile(), ignored))
            for (const auto &e : base.list.entries)
                if (fs::is_directory(mods_dir() / e.name, ec) || e.state == '*')
                    list.entries.push_back({e.name, e.state == '*' ? '*' : '-'});
        std::set<std::string> have;
        for (const auto &e : list.entries)
            have.insert(e.name);
        for (const auto &m : mod_folders())
            if (!have.count(m))
                list.entries.push_back({m, '-'});
        fs::create_directories(dst, ec);
        if (ec)
            return error = "cannot create " + dst.string() + ": " + ec.message(), false;
        return write_file_atomic(dst / "modlist.txt", format_modlist(list), error) &&
               write_file_atomic(dst / "settings.ini",
                                 "[General]\r\nLocalSaves=false\r\nLocalSettings=false\r\nAutomaticArchiveInvalidation=false\r\n",
                                 error);
    }

    bool Instance::rename_profile(const std::string &from, const std::string &to, std::string &error)
    {
        if (!valid_name(to))
            return error = "not a valid profile name: \"" + to + "\"", false;
        std::error_code ec;
        if (fs::exists(profiles_dir() / to, ec))
            return error = "a profile \"" + to + "\" exists already", false;
        fs::rename(profiles_dir() / from, profiles_dir() / to, ec);
        if (ec)
            return error = "cannot rename profile \"" + from + "\": " + ec.message(), false;
        if (selected_profile() == from)
            return select_profile(to, error);
        return true;
    }

    bool Instance::remove_profile(const std::string &name, const fs::path &trash, std::string &error)
    {
        if (profiles().size() <= 1)
            return error = "the last profile cannot be removed", false;
        std::error_code ec;
        const fs::path src = profiles_dir() / name;
        if (!fs::exists(src / "modlist.txt", ec))
            return error = "no profile \"" + name + "\"", false;
        fs::create_directories(trash, ec);
        const fs::path dst = trash / (name + "." + timestamp());
        fs::rename(src, dst, ec);
        if (ec) // another file system: copy, then remove the original
        {
            ec.clear();
            fs::copy(src, dst, fs::copy_options::recursive, ec);
            // the original goes only when the copy holds every file with its size
            auto files = [](const fs::path &dir, std::error_code &e) {
                std::map<std::string, uintmax_t> out;
                for (auto it = fs::recursive_directory_iterator(dir, e); !e && it != fs::recursive_directory_iterator(); it.increment(e))
                    if (it->is_regular_file(e))
                        out[it->path().lexically_relative(dir).string()] = it->file_size(e);
                return out;
            };
            std::error_code e1, e2;
            if (!ec && (files(src, e1) != files(dst, e2) || e1 || e2))
                ec = e1 ? e1 : e2 ? e2 : std::make_error_code(std::errc::io_error);
            if (ec)
                return error = "cannot move profile \"" + name + "\" to " + trash.string() + ": " + ec.message(), false;
            fs::remove_all(src, ec);
        }
        if (selected_profile() == name)
            return select_profile(profiles().front(), error);
        return true;
    }

    bool Instance::rename_mod(const std::string &from, const std::string &to, std::string &error)
    {
        if (from == to)
            return true;
        if (!valid_name(to))
            return error = "not a valid mod name: \"" + to + "\"", false;
        Entry old_entry{from, '+'}, new_entry{to, '+'};
        if (old_entry.separator() != new_entry.separator())
            return error = "a separator's name must end in _separator, a mod's must not", false;
        std::error_code ec;
        const fs::path src = mods_dir() / from, dst = mods_dir() / to;
        if (!fs::is_directory(src, ec))
            return error = "no mod folder " + src.string(), false;
        // a name that differs only in case is the same folder on a case-insensitive file system
        if (fs::exists(dst, ec) && !fs::equivalent(src, dst, ec))
            return error = "a mod \"" + to + "\" exists already", false;

        // read every list first: a list that cannot be read stops the rename before anything changes
        struct List
        {
            fs::path file;
            std::string before, after;
        };
        std::vector<List> lists;
        for (const std::string &prof : profiles())
        {
            const fs::path file = profiles_dir() / prof / "modlist.txt";
            ModList l;
            if (!read_modlist(file, l, error))
                return false;
            bool changed = false;
            for (Entry &e : l.entries)
                if (e.name == from)
                    e.name = to, changed = true;
            if (!changed)
                continue;
            std::ifstream f(file, std::ios::binary);
            std::ostringstream ss;
            ss << f.rdbuf();
            lists.push_back({file, ss.str(), format_modlist(l)});
        }

        fs::rename(src, dst, ec);
        if (ec)
            return error = "cannot rename " + src.string() + ": " + ec.message(), false;
        // puts back the folder and the lists written before list `i`
        auto undo = [&](size_t i) {
            std::string undo_error;
            for (size_t k = 0; k < i; ++k)
                write_file_atomic(lists[k].file, lists[k].before, undo_error);
            std::error_code undo_ec;
            fs::rename(dst, src, undo_ec);
            return false;
        };
        for (size_t i = 0; i < lists.size(); ++i)
        {
            // MO2's dated backup of the list (its Restore Backup menu lists it), then the new list
            const fs::path backup = lists[i].file.string() + "." + timestamp();
            if (!fs::exists(backup, ec) && !write_file_atomic(backup, lists[i].before, error))
                return undo(i);
            if (!write_file_atomic(lists[i].file, lists[i].after, error))
                return undo(i);
        }
        return true;
    }

    namespace
    {
        const std::string kHidden = ".mohidden";
        bool ends_hidden(const std::string &name)
        {
            return name.size() > kHidden.size() && name.compare(name.size() - kHidden.size(), kHidden.size(), kHidden) == 0;
        }
        std::string lower_ascii(std::string s)
        {
            for (char &c : s)
                if (c >= 'A' && c <= 'Z')
                    c = char(c - 'A' + 'a');
            return s;
        }
    } // namespace

    bool hide_file(const fs::path &mod_dir, const std::string &rel, std::string &error)
    {
        // the real spelling: a mod can hold one folder in several spellings (Windows saw them as one), so
        // every component equal ignoring case is tried, the exact one first
        std::vector<std::string> parts;
        for (const fs::path &part : fs::path(rel).relative_path())
        {
            const std::string p = part.string();
            if (p.empty() || p == "." || p == "..")
                return error = "not a path inside the mod: " + rel, false;
            parts.push_back(p);
        }
        std::error_code ec;
        std::function<fs::path(const fs::path &, size_t)> find = [&](const fs::path &dir, size_t i) -> fs::path {
            if (i == parts.size())
                return fs::is_regular_file(dir, ec) ? dir : fs::path();
            std::vector<fs::path> cands;
            if (fs::exists(dir / parts[i], ec))
                cands.push_back(dir / parts[i]);
            for (const auto &e : fs::directory_iterator(dir, ec))
                if (e.path().filename() != parts[i] && lower_ascii(e.path().filename().string()) == lower_ascii(parts[i]))
                    cands.push_back(e.path());
            for (const fs::path &c : cands)
                if (fs::path r = find(c, i + 1); !r.empty())
                    return r;
            return {};
        };
        if (!own_mod(mod_dir, error))
            return false;
        const fs::path at = parts.empty() ? fs::path() : find(mod_dir, 0);
        if (!at.empty() && !writable(at, error))
            return false;
        if (at.empty())
            return error = "no file " + rel + " in " + mod_dir.string(), false;
        if (!fs::is_regular_file(at, ec))
            return error = "not a file: " + at.string(), false;
        const fs::path to = at.string() + kHidden;
        if (fs::exists(to, ec))
            return error = "already hidden once: " + to.string(), false;
        fs::rename(at, to, ec);
        if (ec)
            return error = "cannot hide " + at.string() + ": " + ec.message(), false;
        return true;
    }

    std::vector<std::string> hidden_files(const fs::path &mod_dir)
    {
        std::vector<std::string> out;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(mod_dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            if (ends_hidden(it->path().filename().string()))
            {
                out.push_back(fs::relative(it->path(), mod_dir, ec).generic_string());
                if (it->is_directory(ec))
                    it.disable_recursion_pending(); // a hidden folder counts once
            }
        std::sort(out.begin(), out.end());
        return out;
    }

    bool unhide_all(const fs::path &mod_dir, size_t &restored, size_t &kept, std::string &error)
    {
        restored = kept = 0;
        // deepest first: a hidden file inside a hidden folder is renamed before its folder
        auto list = hidden_files(mod_dir);
        if (!list.empty() && (!own_mod(mod_dir, error) || !writable(mod_dir / list.front(), error)))
            return false;
        std::sort(list.begin(), list.end(), [](const std::string &a, const std::string &b) { return a.size() > b.size(); });
        std::error_code ec;
        for (const std::string &rel : list)
        {
            const fs::path from = mod_dir / rel;
            const std::string name = from.filename().string();
            const fs::path to = from.parent_path() / name.substr(0, name.size() - kHidden.size());
            if (fs::exists(to, ec))
            {
                ++kept;
                continue;
            }
            fs::rename(from, to, ec);
            if (ec)
                return error = "cannot unhide " + from.string() + ": " + ec.message(), false;
            ++restored;
        }
        return true;
    }

    // ---- profile ----

    bool Profile::load(const Instance &instance, const std::string &profile, std::string &error)
    {
        name = profile;
        dir = instance.profiles_dir() / profile;
        dirty = false;
        if (!read_modlist(dir / "modlist.txt", list, error))
            return false;
        missing.assign(list.entries.size(), false);
        std::error_code ec;
        // without mods/ every mod would look missing and the next save would drop them all from the list
        mods_dir_gone = fs::is_directory(instance.mods_dir(), ec) ? fs::path() : instance.mods_dir();
        std::set<std::string> listed;
        for (const Entry &e : list.entries)
            listed.insert(e.name);
        for (size_t i = 0; i < list.entries.size(); ++i)
        {
            Entry &e = list.entries[i];
            if (e.state == '*')
                continue;
            if (const std::string on_disk = folder_name(instance.mods_dir(), e.name); listed.insert(on_disk).second)
                e.name = on_disk;
            missing[i] = !fs::is_directory(instance.mods_dir() / e.name, ec);
        }
        return true;
    }

    size_t Profile::add_new_mods(const Instance &instance)
    {
        std::set<std::string> have;
        for (const auto &e : list.entries)
            have.insert(e.name);
        size_t added = 0;
        for (const auto &m : instance.mod_folders())
            if (!have.count(m))
            {
                list.entries.push_back({m, '-'});
                missing.push_back(false);
                ++added;
            }
        if (added)
            dirty = true;
        return added;
    }

    std::vector<fs::path> Profile::backups() const
    {
        std::vector<fs::path> out;
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(dir, ec))
            if (is_backup_name(e.path().filename().string(), "modlist.txt"))
                out.push_back(e.path());
        std::sort(out.rbegin(), out.rend()); // the date sorts as text
        return out;
    }

    bool Profile::save(std::string &error)
    {
        if (!mods_dir_gone.empty())
            return error = "the mods folder " + mods_dir_gone.string() + " is not there (a disk not mounted?): the mod list is left as it is", false;
        std::error_code ec;
        const fs::path file = dir / "modlist.txt";
        if (!backed_up_ && fs::exists(file, ec))
        {
            fs::copy_file(file, dir / ("modlist.txt." + timestamp()), fs::copy_options::overwrite_existing, ec);
            if (ec)
                return error = "cannot back up " + file.string() + ": " + ec.message(), false;
            backed_up_ = true;
            // MO2 keeps a limited number of backups too
            const auto all = backups();
            for (size_t i = 10; i < all.size(); ++i)
                fs::remove(all[i], ec);
        }
        // MO2 drops mods whose folder is gone when it writes the list
        ModList out = list;
        out.entries.clear();
        for (size_t i = 0; i < list.entries.size(); ++i)
            if (!missing[i])
                out.entries.push_back(list.entries[i]);
        if (out.header.empty())
            out.header.push_back("# This file was automatically generated by Mod Organizer.");
        if (!write_file_atomic(file, format_modlist(out), error))
            return false;
        dirty = false;
        return true;
    }

    bool Profile::restore(const fs::path &backup, std::string &error)
    {
        ModList l;
        if (!read_modlist(backup, l, error))
            return false;
        std::error_code ec;
        fs::copy_file(backup, dir / "modlist.txt", fs::copy_options::overwrite_existing, ec);
        if (ec)
            return error = "cannot restore " + backup.string() + ": " + ec.message(), false;
        const fs::path instance_mods = dir.parent_path().parent_path() / "mods";
        list = std::move(l);
        missing.assign(list.entries.size(), false);
        for (size_t i = 0; i < list.entries.size(); ++i)
            missing[i] = list.entries[i].state != '*' && !fs::is_directory(instance_mods / list.entries[i].name, ec);
        dirty = false;
        return true;
    }

    void Profile::set_enabled(size_t index, bool on)
    {
        if (index >= list.entries.size())
            return;
        Entry &e = list.entries[index];
        if (e.state == '*' || e.separator() || e.enabled() == on)
            return;
        e.state = on ? '+' : '-';
        dirty = true;
    }

    long Profile::find(const std::string &mod) const
    {
        for (size_t i = 0; i < list.entries.size(); ++i)
            if (list.entries[i].name == mod)
                return long(i);
        return -1;
    }

    std::vector<size_t> Profile::move(std::vector<size_t> rows, size_t before)
    {
        std::sort(rows.begin(), rows.end());
        rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
        rows.erase(std::remove_if(rows.begin(), rows.end(),
                                  [&](size_t r) { return r >= list.entries.size() || list.entries[r].state == '*'; }),
                   rows.end());
        if (rows.empty())
            return {};
        before = std::min(before, list.entries.size());
        std::vector<Entry> moved;
        std::vector<bool> moved_missing;
        std::vector<Entry> rest;
        std::vector<bool> rest_missing;
        size_t insert_at = 0;
        for (size_t i = 0, r = 0; i < list.entries.size(); ++i)
        {
            if (i == before)
                insert_at = rest.size();
            if (r < rows.size() && rows[r] == i)
            {
                moved.push_back(list.entries[i]);
                moved_missing.push_back(missing[i]);
                ++r;
            }
            else
            {
                rest.push_back(list.entries[i]);
                rest_missing.push_back(missing[i]);
            }
        }
        if (before >= list.entries.size())
            insert_at = rest.size();
        // MO2 keeps unmanaged (foreign) rows at the lowest priority, below every managed one
        size_t foreign = 0;
        while (foreign < rest.size() && rest[foreign].state == '*')
            ++foreign;
        insert_at = std::max(insert_at, foreign);
        rest.insert(rest.begin() + long(insert_at), moved.begin(), moved.end());
        rest_missing.insert(rest_missing.begin() + long(insert_at), moved_missing.begin(), moved_missing.end());
        const bool changed = !std::equal(rest.begin(), rest.end(), list.entries.begin(),
                                         [](const Entry &a, const Entry &b) { return a.name == b.name; });
        list.entries = std::move(rest);
        missing = std::move(rest_missing);
        if (changed)
            dirty = true;
        std::vector<size_t> now;
        for (size_t i = 0; i < moved.size(); ++i)
            now.push_back(insert_at + i);
        return now;
    }

    // ---- the launcher's copy of the player's instance ----

    namespace
    {
        std::vector<fs::path> g_write_roots;

        // a file's contents as a reflink (btrfs, XFS: no space, no time), else copied
        bool clone_file(const fs::path &from, const fs::path &to, std::string &error)
        {
            const int in = ::open(from.c_str(), O_RDONLY | O_CLOEXEC);
            if (in < 0)
                return error = "cannot read " + from.string(), false;
            struct stat st{};
            ::fstat(in, &st);
            const int out = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, st.st_mode & 0777);
            if (out < 0)
            {
                ::close(in);
                return error = "cannot create " + to.string(), false;
            }
            const bool cloned = ::ioctl(out, FICLONE, in) == 0;
            ::close(in);
            bool ok = ::close(out) == 0;
            if (ok && !cloned)
            {
                // another file system, or one without reflinks: a plain copy
                std::error_code ec;
                ok = fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
            }
            if (!ok)
                error = "cannot copy " + from.string() + " to " + to.string();
            return ok;
        }

        // a folder's tree; links inside it are copied as links
        bool clone_tree(const fs::path &from, const fs::path &to, std::string &error)
        {
            std::error_code ec;
            fs::create_directories(to, ec);
            if (ec)
                return error = "cannot create " + to.string() + ": " + ec.message(), false;
            for (auto it = fs::recursive_directory_iterator(from, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                const fs::path dst = to / it->path().lexically_relative(from);
                if (it->is_symlink(ec))
                    fs::copy_symlink(it->path(), dst, ec);
                else if (it->is_directory(ec))
                    fs::create_directory(dst, ec);
                else if (it->is_regular_file(ec))
                {
                    if (!clone_file(it->path(), dst, error))
                        return false;
                }
                if (ec)
                    return error = "cannot copy " + it->path().string() + ": " + ec.message(), false;
            }
            if (ec)
                return error = "cannot read " + from.string() + ": " + ec.message(), false;
            return true;
        }

        std::string read_all(const fs::path &file)
        {
            std::ifstream f(file, std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            return ss.str();
        }

        // "<profile>\t<size>\t<mtime>" for every modlist.txt of an instance: what take_lists took
        std::string list_stamps(const fs::path &instance)
        {
            std::vector<std::string> lines;
            std::error_code ec;
            for (const auto &e : fs::directory_iterator(instance / "profiles", ec))
            {
                const fs::path m = e.path() / "modlist.txt";
                const auto size = fs::file_size(m, ec);
                if (ec)
                {
                    ec.clear();
                    continue;
                }
                const auto t = fs::last_write_time(m, ec).time_since_epoch().count();
                lines.push_back(e.path().filename().string() + "\t" + std::to_string(size) + "\t" + std::to_string(t));
            }
            std::sort(lines.begin(), lines.end());
            std::string out;
            for (const auto &l : lines)
                out += l + "\n";
            return out;
        }

        // to <copy>/.launcher-trash under a name that is not taken
        bool copy_trash(const fs::path &copy, const fs::path &what, std::string &error)
        {
            std::error_code ec;
            const fs::path trash = copy / ".launcher-trash";
            fs::create_directories(trash, ec);
            fs::path dst = trash / (what.filename().string() + "." + timestamp());
            for (int n = 2; fs::exists(fs::symlink_status(dst, ec)); ++n)
                dst = trash / (what.filename().string() + "." + timestamp() + "-" + std::to_string(n));
            fs::rename(what, dst, ec);
            if (ec)
                return error = "cannot move " + what.string() + " to " + trash.string() + ": " + ec.message(), false;
            return true;
        }

        bool copy_profiles(const fs::path &origin, const fs::path &copy, std::string &error)
        {
            std::error_code ec;
            fs::copy(origin / "profiles", copy / "profiles", fs::copy_options::recursive, ec);
            if (ec)
                return error = "cannot copy " + (origin / "profiles").string() + ": " + ec.message(), false;
            return write_file_atomic(copy / ".launcher-lists", list_stamps(origin), error);
        }
    } // namespace

    void set_write_root(const fs::path &root)
    {
        g_write_roots.clear();
        add_write_root(root);
    }

    void add_write_root(const fs::path &root)
    {
        std::error_code ec;
        if (!root.empty())
            g_write_roots.push_back(fs::weakly_canonical(root, ec));
    }

    bool writable(const fs::path &target, std::string &error)
    {
        if (g_write_roots.empty())
            return true;
        // the folder the file is written or renamed in, links resolved: a mod still linked to the original
        // resolves outside the copy
        std::error_code ec;
        const fs::path dir = fs::weakly_canonical(fs::absolute(target, ec).parent_path(), ec);
        for (const fs::path &root : g_write_roots)
        {
            auto r = root.begin();
            auto d = dir.begin();
            for (; r != root.end() && d != dir.end() && *r == *d; ++r, ++d)
                ;
            if (r == root.end())
                return true;
        }
        return error = "refused to write " + target.string() + ": outside the launcher's copy of the MO2 instance", false;
    }

    bool own_mod(const fs::path &mod_dir, std::string &error)
    {
        std::error_code ec;
        if (!fs::is_symlink(mod_dir, ec))
            return true;
        const fs::path original = fs::canonical(mod_dir, ec);
        if (ec)
            return error = "the original of " + mod_dir.string() + " is gone: " + ec.message(), false;
        // built beside the mods (same file system, so the rename below is atomic) but outside mods/:
        // MO2 would list a leftover as a mod
        const fs::path work = mod_dir.parent_path().parent_path() / ".launcher-work";
        const fs::path tmp = work / mod_dir.filename(), link = work / (mod_dir.filename().string() + ".link");
        if (!writable(tmp / "x", error))
            return false;
        fs::remove_all(tmp, ec);
        fs::remove(link, ec);
        if (!clone_tree(original, tmp, error))
        {
            fs::remove_all(tmp, ec);
            return false;
        }
        fs::rename(mod_dir, link, ec);
        if (ec)
        {
            fs::remove_all(tmp, ec);
            return error = "cannot replace the link " + mod_dir.string() + ": " + ec.message(), false;
        }
        fs::rename(tmp, mod_dir, ec);
        if (ec)
        {
            std::error_code undo;
            fs::rename(link, mod_dir, undo);
            fs::remove_all(tmp, undo);
            return error = "cannot put the copy of " + mod_dir.string() + " in place: " + ec.message(), false;
        }
        fs::remove(link, ec); // the link only, never what it points to
        return true;
    }

    bool sync_copy(const fs::path &origin_in, const fs::path &copy, CopyState &state, std::string &error)
    {
        // the Mods page (UI thread) and the overlay and index workers all bring it up to date
        static std::mutex one_at_a_time;
        std::lock_guard<std::mutex> lock(one_at_a_time);
        state = {};
        std::error_code ec;
        const fs::path origin = fs::weakly_canonical(origin_in, ec);
        if (!fs::is_directory(origin / "mods", ec) || !fs::is_directory(origin / "profiles", ec))
            return error = "not a Mod Organizer 2 instance (no mods/ and profiles/): " + origin.string(), false;
        if (fs::exists(copy, ec) && read_all(copy / ".launcher-origin") != origin.string())
        {
            // a copy of another instance (or a half-made one): set aside, never deleted
            fs::path aside = copy.string() + "-old." + timestamp();
            fs::rename(copy, aside, ec);
            if (ec)
                return error = "cannot move the old copy " + copy.string() + " aside: " + ec.message(), false;
        }
        std::set<std::string> known; // the original's mods the copy has seen
        if (!fs::exists(copy, ec))
        {
            // made in a work folder and renamed: an interrupted copy is never taken for a finished one
            const fs::path tmp = copy.string() + ".making";
            fs::remove_all(tmp, ec);
            fs::create_directories(tmp / "mods", ec);
            if (ec)
                return error = "cannot create " + tmp.string() + ": " + ec.message(), false;
            if (fs::exists(origin / "ModOrganizer.ini", ec))
                fs::copy_file(origin / "ModOrganizer.ini", tmp / "ModOrganizer.ini", ec);
            if (ec)
                return error = "cannot copy ModOrganizer.ini: " + ec.message(), false;
            if (!copy_profiles(origin, tmp, error))
                return false;
            if (fs::is_directory(origin / "overwrite", ec))
            {
                if (!clone_tree(origin / "overwrite", tmp / "overwrite", error))
                    return false;
            }
            else
                fs::create_directory(tmp / "overwrite", ec);
            // the downloads stay the original's (only read: installs from archives)
            Instance o;
            o.dir = origin;
            const fs::path dl = o.downloads_dir();
            if (dl == origin / "downloads" && fs::is_directory(dl, ec))
                fs::create_directory_symlink(dl, tmp / "downloads", ec);
            if (!write_file_atomic(tmp / ".launcher-origin", origin.string(), error))
                return false;
            fs::rename(tmp, copy, ec);
            if (ec)
                return error = "cannot put the copy in place at " + copy.string() + ": " + ec.message(), false;
            state.imported = true;
        }
        else
        {
            std::istringstream in(read_all(copy / ".launcher-mods"));
            for (std::string line; std::getline(in, line);)
                if (!line.empty())
                    known.insert(line);
        }
        // the original's mod folders: a new one is linked (a GAMMA update, an install in MO2); one the
        // launcher renamed or removed in the copy stays as the copy has it
        bool changed = false;
        for (const auto &e : fs::directory_iterator(origin / "mods", ec))
        {
            const std::string name = e.path().filename().string();
            if (name.rfind(".launcher", 0) == 0 || !e.is_directory(ec) || known.count(name))
                continue;
            known.insert(name);
            changed = true;
            const fs::path at = copy / "mods" / name;
            if (fs::exists(fs::symlink_status(at, ec)))
                continue;
            fs::create_directory_symlink(e.path(), at, ec);
            if (ec)
                return error = "cannot link " + at.string() + ": " + ec.message(), false;
            state.added += !state.imported;
        }
        // links whose original is gone (removed in MO2): nothing left to point at
        for (const auto &e : fs::directory_iterator(copy / "mods", ec))
            if (e.is_symlink(ec) && !fs::exists(e.path(), ec))
            {
                if (!copy_trash(copy, e.path(), error))
                    return false;
                ++state.dropped;
            }
        if (changed)
        {
            std::string text;
            for (const auto &k : known)
                text += k + "\n";
            if (!write_file_atomic(copy / ".launcher-mods", text, error))
                return false;
        }
        state.lists_changed = !state.imported && list_stamps(origin) != read_all(copy / ".launcher-lists");
        return true;
    }

    bool take_lists(const fs::path &origin, const fs::path &copy, std::string &error)
    {
        std::error_code ec;
        if (fs::exists(copy / "profiles", ec) && !copy_trash(copy, copy / "profiles", error))
            return false;
        return copy_profiles(fs::weakly_canonical(origin, ec), copy, error);
    }

    bool keep_lists(const fs::path &origin, const fs::path &copy, std::string &error)
    {
        std::error_code ec;
        return write_file_atomic(copy / ".launcher-lists", list_stamps(fs::weakly_canonical(origin, ec)), error);
    }
} // namespace launcher::mo2
