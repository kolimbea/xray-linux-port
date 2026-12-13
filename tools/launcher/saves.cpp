#include "saves.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>

namespace launcher::saves
{
    namespace
    {
        const char *const kParts[] = {".scop", ".scoc", ".dds"};

        int64_t seconds(fs::file_time_type t)
        {
            // file_clock to system_clock through "now" on both (clock_cast is missing in some standard libraries)
            const auto sys = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
            return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
        }

        uint32_t u32(const std::string &d, size_t at)
        {
            uint32_t v;
            std::memcpy(&v, d.data() + at, 4);
            return v; // little endian, as the files and x86
        }

        // a DXT colour block (8 bytes) into 4x4 RGBA; `three` = DXT1's 3-colour mode when c0 <= c1
        void colour_block(const uint8_t *b, bool dxt1, uint8_t out[16][4])
        {
            const uint16_t c0 = uint16_t(b[0] | b[1] << 8), c1 = uint16_t(b[2] | b[3] << 8);
            uint8_t p[4][4];
            auto expand = [](uint16_t c, uint8_t *o) {
                o[0] = uint8_t((c >> 11 & 31) * 255 / 31);
                o[1] = uint8_t((c >> 5 & 63) * 255 / 63);
                o[2] = uint8_t((c & 31) * 255 / 31);
                o[3] = 255;
            };
            expand(c0, p[0]);
            expand(c1, p[1]);
            const bool four = !dxt1 || c0 > c1;
            for (int k = 0; k < 3; ++k)
            {
                p[2][k] = uint8_t(four ? (2 * p[0][k] + p[1][k]) / 3 : (p[0][k] + p[1][k]) / 2);
                p[3][k] = uint8_t(four ? (p[0][k] + 2 * p[1][k]) / 3 : 0);
            }
            p[2][3] = 255;
            p[3][3] = four ? 255 : 0;
            const uint32_t idx = uint32_t(b[4] | b[5] << 8 | b[6] << 16 | uint32_t(b[7]) << 24);
            for (int i = 0; i < 16; ++i)
                std::memcpy(out[i], p[idx >> (2 * i) & 3], 4);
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
    } // namespace

    std::vector<Save> list(const fs::path &folder)
    {
        std::vector<Save> out;
        std::error_code ec;
        for (const auto &e : fs::directory_iterator(folder, ec))
        {
            if (!e.is_regular_file(ec) || e.path().extension() != ".scop")
                continue;
            Save s;
            s.scop = e.path();
            s.name = e.path().stem().string();
            const size_t dash = s.name.find(" - ");
            s.character = dash == std::string::npos ? "" : s.name.substr(0, dash);
            s.title = dash == std::string::npos ? s.name : s.name.substr(dash + 3);
            s.time = seconds(e.last_write_time(ec));
            for (const auto &f : files_of(s))
                s.size += uint64_t(fs::file_size(f, ec));
            out.push_back(std::move(s));
        }
        std::sort(out.begin(), out.end(), [](const Save &a, const Save &b) { return a.time != b.time ? a.time > b.time : a.name < b.name; });
        return out;
    }

    std::vector<fs::path> files_of(const Save &save)
    {
        std::vector<fs::path> out;
        std::error_code ec;
        for (const char *p : kParts)
        {
            fs::path f = save.scop;
            f.replace_extension(p);
            if (fs::is_regular_file(f, ec))
                out.push_back(f);
        }
        return out;
    }

    bool decode_dds(const std::string &d, int &width, int &height, std::vector<uint8_t> &rgba, std::string &error)
    {
        if (d.size() < 128 || d.compare(0, 4, "DDS ") != 0)
            return error = "not a DDS file", false;
        height = int(u32(d, 12));
        width = int(u32(d, 16));
        const std::string four = d.substr(84, 4);
        const bool dxt1 = four == "DXT1";
        if (!dxt1 && four != "DXT3" && four != "DXT5")
            return error = "DDS format " + four + " is not a thumbnail's", false;
        if (width <= 0 || height <= 0 || width > 4096 || height > 4096)
            return error = "DDS size out of range", false;
        const size_t bw = size_t(width + 3) / 4, bh = size_t(height + 3) / 4, block = dxt1 ? 8 : 16;
        if (d.size() < 128 + bw * bh * block)
            return error = "DDS file cut short", false;
        rgba.assign(size_t(width) * size_t(height) * 4, 0);
        const uint8_t *p = reinterpret_cast<const uint8_t *>(d.data()) + 128;
        uint8_t px[16][4];
        for (size_t by = 0; by < bh; ++by)
            for (size_t bx = 0; bx < bw; ++bx, p += block)
            {
                colour_block(dxt1 ? p : p + 8, dxt1, px);
                for (size_t i = 0; i < 16; ++i)
                {
                    const size_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
                    if (x < size_t(width) && y < size_t(height))
                        std::memcpy(&rgba[(y * size_t(width) + x) * 4], px[i], 4);
                }
            }
        return true;
    }

    bool import(const fs::path &from, const fs::path &to, std::vector<std::string> &copied, std::string &error)
    {
        copied.clear();
        std::error_code ec;
        fs::create_directories(to, ec);
        if (ec)
            return error = "cannot create " + to.string() + ": " + ec.message(), false;
        for (const auto &s : list(from))
        {
            if (fs::exists(to / s.scop.filename(), ec))
                continue; // a save of the same name: the player's native one is kept
            // copied under temporary names and renamed with the .scop last: a failure part way (disk full)
            // leaves no half save, which the next import would skip for good as "already there"
            std::vector<fs::path> files = files_of(s), done;
            std::stable_partition(files.begin(), files.end(), [&](const fs::path &f) { return f != s.scop; });
            auto undo = [&](const std::string &why) {
                std::error_code e;
                for (const auto &d : done)
                    fs::remove(d, e);
                return error = why, false;
            };
            for (const auto &f : files)
            {
                const fs::path tmp = to / (f.filename().string() + ".importing");
                fs::copy_file(f, tmp, fs::copy_options::overwrite_existing, ec);
                if (ec)
                    return undo("cannot copy " + f.string() + ": " + ec.message());
                done.push_back(tmp);
                std::error_code tec; // the list shows when the save was made, not when it was copied
                if (const auto t = fs::last_write_time(f, tec); !tec)
                    fs::last_write_time(tmp, t, tec);
            }
            for (size_t i = 0; i < files.size(); ++i)
            {
                fs::rename(done[i], to / files[i].filename(), ec);
                if (ec)
                    return undo("cannot rename " + done[i].string() + ": " + ec.message());
                done[i] = to / files[i].filename();
            }
            copied.push_back(s.name);
        }
        return true;
    }

    bool remove(const Save &save, const fs::path &trash, std::string &error)
    {
        std::error_code ec;
        const fs::path dir = trash / stamp();
        fs::create_directories(dir, ec);
        if (ec)
            return error = "cannot create " + dir.string() + ": " + ec.message(), false;
        for (const auto &f : files_of(save))
        {
            fs::rename(f, dir / f.filename(), ec);
            if (ec) // another file system
            {
                ec.clear();
                fs::copy_file(f, dir / f.filename(), fs::copy_options::overwrite_existing, ec);
                if (!ec)
                    fs::remove(f, ec);
            }
            if (ec)
                return error = "cannot move " + f.string() + " to the trash: " + ec.message(), false;
        }
        return true;
    }
} // namespace launcher::saves
