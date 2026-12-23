#include "probe.h"
#include "saves.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <fstream>
#include <random>
#include <sstream>
#include <sys/utsname.h>
#include <thread>
#include <unistd.h>

namespace launcher::probe
{
    namespace
    {
        std::string vk_version(uint32_t v)
        {
            return std::to_string(VK_API_VERSION_MAJOR(v)) + "." + std::to_string(VK_API_VERSION_MINOR(v)) + "." + std::to_string(VK_API_VERSION_PATCH(v));
        }

        std::string trim(std::string s)
        {
            s.erase(0, s.find_first_not_of(" \t\r\n\""));
            const size_t e = s.find_last_not_of(" \t\r\n\"");
            s.erase(e == std::string::npos ? 0 : e + 1);
            return s;
        }

        // the value of "key<sep>value" lines of a text file
        std::string read_key(const fs::path &file, const std::string &key, char sep)
        {
            std::ifstream f(file);
            std::string line;
            while (std::getline(f, line))
                if (line.compare(0, key.size(), key) == 0)
                {
                    const size_t at = line.find(sep, key.size());
                    if (at != std::string::npos && trim(line.substr(key.size(), at - key.size())).empty())
                        return trim(line.substr(at + 1));
                }
            return {};
        }

        std::string read_file(const fs::path &p)
        {
            std::ifstream f(p, std::ios::binary);
            std::ostringstream s;
            s << f.rdbuf();
            return s.str();
        }

        std::string date_of(const fs::path &p)
        {
            std::error_code ec;
            const auto t = fs::last_write_time(p, ec);
            if (ec)
                return {};
            const auto sys = std::chrono::system_clock::now() +
                             std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
            const std::time_t tt = std::chrono::system_clock::to_time_t(sys);
            std::tm tm{};
            localtime_r(&tt, &tm);
            char buf[16];
            std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
            return buf;
        }

        // the driver's version: VkPhysicalDeviceDriverProperties (Vulkan 1.2) names it as the vendor does;
        // older drivers only have the packed number, NVIDIA's packed its own way
        std::string driver_of(PFN_vkGetInstanceProcAddr gipa, VkInstance inst, VkPhysicalDevice dev, const VkPhysicalDeviceProperties &p)
        {
            if (p.apiVersion >= VK_API_VERSION_1_2)
                if (auto props2 = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(gipa(inst, "vkGetPhysicalDeviceProperties2")))
                {
                    VkPhysicalDeviceDriverProperties drv{};
                    drv.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
                    VkPhysicalDeviceProperties2 p2{};
                    p2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
                    p2.pNext = &drv;
                    props2(dev, &p2);
                    const std::string name = drv.driverName, info = drv.driverInfo;
                    if (!name.empty())
                        return info.empty() ? name : name + " " + info;
                }
            const uint32_t v = p.driverVersion;
            if (p.vendorID == 0x10DE)
                return std::to_string(v >> 22 & 0x3ff) + "." + std::to_string(v >> 14 & 0xff);
            return vk_version(v);
        }
    } // namespace

    System system()
    {
        System s;
        // CPU, memory, OS
        s.cpu = read_key("/proc/cpuinfo", "model name", ':');
        s.threads = std::thread::hardware_concurrency();
        const std::string mem = read_key("/proc/meminfo", "MemTotal", ':'); // "16123456 kB"
        s.ram = uint64_t(std::strtoull(mem.c_str(), nullptr, 10)) * 1024;
        s.os = read_key("/etc/os-release", "PRETTY_NAME", '=');
        utsname u{};
        if (uname(&u) == 0)
            s.kernel = u.release;

        // Vulkan through the loader, as the game finds it
        void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!lib)
            return s.vulkan_error = "libvulkan.so.1 not found", s;
        auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(lib, "vkGetInstanceProcAddr"));
        if (!gipa)
            return s.vulkan_error = "vkGetInstanceProcAddr missing", s;
        uint32_t api = VK_API_VERSION_1_0;
        if (auto ev = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(gipa(nullptr, "vkEnumerateInstanceVersion")))
            ev(&api);
        s.instance_api = vk_version(api);
        auto create = reinterpret_cast<PFN_vkCreateInstance>(gipa(nullptr, "vkCreateInstance"));
        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "xray-launcher";
        app.apiVersion = api;
        VkInstanceCreateInfo ci{};
        ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ci.pApplicationInfo = &app;
        VkInstance inst = VK_NULL_HANDLE;
        if (!create || create(&ci, nullptr, &inst) != VK_SUCCESS)
            return s.vulkan_error = "vkCreateInstance failed", s;
        auto destroy = reinterpret_cast<PFN_vkDestroyInstance>(gipa(inst, "vkDestroyInstance"));
        auto enumerate = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(gipa(inst, "vkEnumeratePhysicalDevices"));
        auto props = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(gipa(inst, "vkGetPhysicalDeviceProperties"));
        uint32_t n = 0;
        if (enumerate && props && enumerate(inst, &n, nullptr) == VK_SUCCESS && n > 0)
        {
            std::vector<VkPhysicalDevice> devs(n);
            enumerate(inst, &n, devs.data());
            for (VkPhysicalDevice d : devs)
            {
                VkPhysicalDeviceProperties p{};
                props(d, &p);
                Gpu g;
                g.name = p.deviceName;
                g.type = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU     ? "discrete"
                         : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? "integrated"
                         : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU    ? "virtual"
                         : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU            ? "cpu"
                                                                                  : "other";
                g.api = vk_version(p.apiVersion);
                g.driver = driver_of(gipa, inst, d, p);
                s.gpus.push_back(g);
            }
            std::stable_partition(s.gpus.begin(), s.gpus.end(), [](const Gpu &g) { return g.type == "discrete"; });
            s.vulkan = true;
        }
        else
            s.vulkan_error = "no Vulkan device";
        if (destroy)
            destroy(inst, nullptr);
        // the loader stays loaded: unloading drivers from a process with threads is not always safe
        return s;
    }

    Game game(const Config &cfg)
    {
        Game g;
        std::error_code ec;
        if (!cfg.anomaly_dir.empty())
        {
            // changes152to153.txt: the newest "to" is the installed version
            int best = 0;
            for (const auto &e : fs::directory_iterator(cfg.anomaly_dir, ec))
            {
                const std::string n = e.path().filename().string();
                const size_t to = n.find("to");
                if (n.rfind("changes", 0) == 0 && to != std::string::npos && n.size() >= to + 5)
                {
                    const std::string v = n.substr(to + 2, 3);
                    if (std::all_of(v.begin(), v.end(), [](char ch) { return ch >= '0' && ch <= '9'; }))
                        best = std::max(best, std::stoi(v));
                }
            }
            if (best > 0)
                g.anomaly = std::to_string(best / 100) + "." + std::to_string(best / 10 % 10) + "." + std::to_string(best % 10);
        }
        if (!cfg.mo2_dir.empty())
        {
            std::string v = trim(read_file(fs::path(cfg.mo2_dir) / "version.txt"));
            if (v.size() <= 32 && std::all_of(v.begin(), v.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-'; }))
                g.gamma = v;
        }
        g.engine = cfg.version;
        const fs::path bin = versions_dir() / cfg.version / "bin" / "xray_vk";
        g.engine_installed = !cfg.version.empty() && fs::is_regular_file(bin, ec);
        if (g.engine_installed)
            g.engine_built = date_of(bin);
        return g;
    }

    namespace
    {
        // One of the pictures without its frame. Passed over: plain ones (Project INVERNO replaces every loading screen
        // with white), nearly black ones, and formats the decoder has not.
        bool picture_of(std::vector<fs::path> files, Picture &out)
        {
            std::shuffle(files.begin(), files.end(), std::mt19937(std::random_device{}()));
            for (size_t i = 0; i < files.size() && i < 12; ++i)
            {
                std::vector<uint8_t> px;
                int w = 0, h = 0;
                std::string err;
                if (!saves::decode_dds(read_file(files[i]), w, h, px, err) || w < 256 || h < 128)
                    continue;
                // GAMMA's screens leave the lower part black for the game's hints and have dark, rounded edges
                std::vector<double> rows(size_t(h), 0.), columns(size_t(w), 0.);
                for (int y = 0; y < h; y += 2)
                    for (int x = 0; x < w; x += 2)
                    {
                        const uint8_t *p = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
                        const double v = (p[0] + 2 * p[1] + p[2]) / 4.;
                        rows[size_t(y)] += v * 2 / w, columns[size_t(x)] += v * 2 / h;
                    }
                const auto span = [](const std::vector<double> &v, int &from, int &to) {
                    from = 0, to = int(v.size());
                    while (from + 2 < to && v[size_t(from)] < 3.)
                        from += 2;
                    while (to - 2 > from && v[size_t((to - 1) / 2 * 2)] < 3.)
                        to -= 2;
                    const int edge = to - from < int(v.size()) - 4 ? (to - from) / 20 : 0;
                    from += edge, to -= edge;
                };
                int x0, x1, y0, y1;
                span(columns, x0, x1), span(rows, y0, y1);
                const int cw = x1 - x0, ch = y1 - y0;
                if (cw < w / 3 || ch < h / 3)
                    continue;
                double sum = 0, squares = 0, n = 0;
                for (int y = y0; y < y1; y += 5)
                    for (int x = x0; x < x1; x += 5, ++n)
                    {
                        const uint8_t *p = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
                        const double v = (p[0] + 2 * p[1] + p[2]) / 4.;
                        sum += v, squares += v * v;
                    }
                const double mean = sum / n;
                if (mean < 28. || squares / n - mean * mean < 100.)
                    continue;
                out.width = cw, out.height = ch;
                // the game stretches the whole texture over a wide screen
                out.aspect = float(16. / 9. * (double(cw) / w) / (double(ch) / h));
                out.rgba.resize(size_t(cw) * size_t(ch) * 4);
                for (int y = 0; y < ch; ++y)
                    memcpy(&out.rgba[size_t(y) * size_t(cw) * 4], &px[(size_t(y0 + y) * size_t(w) + size_t(x0)) * 4], size_t(cw) * 4);
                for (size_t a = 3; a < out.rgba.size(); a += 4)
                    out.rgba[a] = 255;
                return true;
            }
            return false;
        }
    } // namespace

    bool backdrop(const fs::path &game, const fs::path &mods, Picture &out)
    {
        const auto screens = [](const fs::path &root, std::vector<fs::path> &out) {
            std::error_code ec;
            for (const auto &e : fs::directory_iterator(root / "gamedata" / "textures" / "intro", ec))
                if (e.path().extension() == ".dds" && e.is_regular_file(ec)) // follows the overlay's links
                    out.push_back(e.path());
        };
        std::vector<fs::path> files;
        screens(game, files);
        if (picture_of(files, out))
            return true;
        files.clear();
        std::error_code ec;
        for (const auto &mod : fs::directory_iterator(mods, ec)) // the ones another mod hides from the game
            screens(mod.path(), files);
        return picture_of(files, out);
    }

    Check verify(const Config &cfg, const std::atomic<bool> &cancel, std::atomic<float> &progress)
    {
        Check c;
        std::error_code ec;
        const fs::path bin = versions_dir() / cfg.version / "bin" / "xray_vk";
        c.engine_ok = !cfg.version.empty() && fs::is_regular_file(bin, ec) && access(bin.c_str(), X_OK) == 0;
        const fs::path root = game_dir();
        if (!fs::is_directory(root, ec))
            return c.error = "no game folder: " + root.string(), c;
        // the expected count for the progress: the files of the last walk, or a GAMMA-sized guess
        static size_t last_count = 60000;
        progress = 0.f;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        {
            if (cancel)
                return c.error = "cancelled", c;
            const auto st = it->symlink_status(ec);
            if (fs::is_symlink(st))
            {
                ++c.links;
                if (!fs::exists(it->path(), ec)) // the target is gone
                {
                    ++c.broken;
                    if (c.examples.size() < 5)
                        c.examples.push_back(fs::relative(it->path(), root, ec).string());
                }
            }
            if (!fs::is_directory(st))
                ++c.files;
            if ((c.files & 1023) == 0)
                progress = std::min(0.99f, float(c.files) / float(last_count));
        }
        if (ec)
            c.error = ec.message();
        last_count = std::max<size_t>(c.files, 1);
        progress = 1.f;
        return c;
    }
} // namespace launcher::probe
