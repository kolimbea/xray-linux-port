// Mod installs of the launcher's Mods page (tools/launcher/install.cpp, mod_archive.cpp): data folder
// detection, unsafe paths refused, Windows-made names merged by case, new / replace / merge into an MO2
// instance with meta.ini, remove into the trash, the archive found again for a reinstall.
//   L=build/launcher-dev/libarchive/libarchive; clang++ -std=c++20 -Itools/launcher -Ibuild/deps/libarchive-3.8.11/libarchive \
//     tests/launcher_install.cpp tools/launcher/install.cpp tools/launcher/mod_archive.cpp tools/launcher/mo2.cpp \
//     $L/libarchive.a -lz -llzma -lzstd -o launcher_install
//   ./launcher_install <empty scratch dir> [real archives to list and extract, read only...]
#include "install.h"

#include <archive.h>
#include <archive_entry.h>

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace launcher;
using namespace launcher::mo2;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static void put(const fs::path &p, const std::string &text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static std::string get(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

// an archive with these files ("dir/" = a folder entry), in `format`: "zip", "7z", "tar.gz"
static void make(const fs::path &file, const std::string &format, const std::vector<std::pair<std::string, std::string>> &files)
{
    ::archive *a = archive_write_new();
    if (format == "zip")
        archive_write_set_format_zip(a);
    else if (format == "7z")
        archive_write_set_format_7zip(a);
    else
        archive_write_set_format_pax_restricted(a), archive_write_add_filter_gzip(a);
    archive_write_open_filename(a, file.c_str());
    for (const auto &[path, data] : files)
    {
        archive_entry *e = archive_entry_new();
        archive_entry_set_pathname(e, path.c_str());
        const bool dir = !path.empty() && path.back() == '/';
        archive_entry_set_filetype(e, dir ? AE_IFDIR : AE_IFREG);
        archive_entry_set_perm(e, dir ? 0755 : 0644);
        archive_entry_set_size(e, dir ? 0 : la_int64_t(data.size()));
        archive_write_header(a, e);
        if (!dir)
            archive_write_data(a, data.data(), data.size());
        archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: launcher_install <empty scratch dir> [real archives...]\n"), 2;
    const fs::path dir = fs::absolute(argv[1]);
    // The checks build archives and an MO2 instance at fixed names; leftovers of an earlier run would make
    // them fail on "file exists" instead of on what they test.
    std::error_code ec;
    if (fs::exists(dir, ec) && !fs::is_empty(dir, ec))
        return std::printf("launcher_install: %s is not empty, give an empty directory\n", dir.c_str()), 2;
    if (!fs::create_directories(dir, ec) && ec)
        return std::printf("launcher_install: cannot create %s: %s\n", dir.c_str(), ec.message().c_str()), 2;
    std::string err;

    // paths
    for (const auto &[in, out] : std::vector<std::pair<std::string, std::string>>{
             {"a\\b/./c/", "a/b/c"}, {"./x", "x"}, {"a//b", "a/b"}})
    {
        std::string p = in;
        check(launcher::archive::clean_path(p) && p == out, "clean_path " + in + " -> " + p);
    }
    for (const std::string bad : {"/etc/passwd", "../x", "a/../../x", "C:\\x", "a\\..\\x"})
    {
        std::string p = bad;
        check(!launcher::archive::clean_path(p), "unsafe path refused: " + bad);
    }

    // names
    check(guess_mod_name("Better Sound-1234-1-2-1600000000.7z") == "Better Sound", "Nexus name: " + guess_mod_name("Better Sound-1234-1-2-1600000000.7z"));
    check(guess_mod_name("ShadowCompanyVoicesForMercs2.0.rar") == "ShadowCompanyVoicesForMercs2.0", "plain name");
    check(guess_mod_name("my_mod_v3.tar.gz") == "my mod v3", "underscores, double extension: " + guess_mod_name("my_mod_v3.tar.gz"));

    // data folder detection
    const fs::path a1 = dir / "wrapped.zip", a2 = dir / "options.7z", a3 = dir / "flat.tar.gz", a4 = dir / "evil.tar.gz",
                   a5 = dir / "fomod.zip", a6 = dir / "nothing.zip";
    make(a1, "zip", {{"My Mod\\Gamedata\\scripts\\a.script", "A1\n"}, {"My Mod\\gamedata\\configs\\b.ltx", "B1\n"}, {"My Mod\\readme.txt", "r"}});
    make(a2, "7z", {{"1 - Main/gamedata/a.ltx", "main"}, {"2 - Option/gamedata/a.ltx", "opt"}, {"2 - Option/gamedata/sub/x.ltx", "x"}});
    make(a3, "tar.gz", {{"gamedata/", ""}, {"gamedata/textures/t.dds", "tex"}, {"db/", ""}, {"db/mods/z.db0", "db"}});
    make(a4, "tar.gz", {{"gamedata/ok.ltx", "ok"}, {"../evil.txt", "evil"}});
    make(a5, "zip", {{"Fomod/ModuleConfig.xml", "<config/>"}, {"Core/gamedata/a.ltx", "core"}, {"Extra/gamedata/a.ltx", "extra"}});
    make(a6, "zip", {{"stuff/readme.txt", "r"}});
    {
        ArchiveInfo i;
        check(inspect_archive(a1, i, err) && i.root == "My Mod" && i.root_found && !i.has_fomod, "a wrapping folder is the root: " + err);
        check(inspect_archive(a2, i, err) && !i.root_found && i.roots.size() == 2 && i.root == "1 - Main", "options: the player picks");
        check(inspect_archive(a3, i, err) && i.root.empty() && i.root_found, "data at the top");
        check(!inspect_archive(a4, i, err) && err.find("unsafe") != std::string::npos, "an archive with ../ refused: " + err);
        check(inspect_archive(a5, i, err) && i.has_fomod && i.fomod.empty() && !i.root_found, "FOMOD found (any case)");
        check(inspect_archive(a6, i, err) && i.roots.empty() && !i.root_found, "no data folder");
    }

    // an instance
    const fs::path inst = dir / "mo2";
    put(inst / "ModOrganizer.ini", "[General]\r\ngameName=STALKER Anomaly\r\nselected_profile=@ByteArray(P)\r\n");
    put(inst / "profiles" / "P" / "modlist.txt", "# This file was automatically generated by Mod Organizer.\r\n");
    fs::create_directories(inst / "mods");
    fs::create_directories(inst / "downloads");
    Instance in;
    check(in.open(inst, err), "instance: " + err);

    // new: the wrapping folder dropped, Gamedata and gamedata merged into one folder
    check(install_mod(in, a1, "My Mod", "Wrapped", IfExists::Replace, err), "install new: " + err);
    const fs::path w = inst / "mods" / "Wrapped";
    size_t top = 0;
    for (const auto &e : fs::directory_iterator(w))
        top += e.is_directory();
    check(top == 1 && get(w / "Gamedata" / "scripts" / "a.script") == "A1\n" && get(w / "Gamedata" / "configs" / "b.ltx") == "B1\n",
          "Windows names merged by case");
    QtIni meta;
    check(meta.load(w / "meta.ini", err) && meta.get("General", "installationFile") == "wrapped.zip" &&
              meta.get("General", "gameName") == "stalkeranomaly" && meta.get("General", "category") == "-1,",
          "meta.ini of a new mod");
    check(!fs::exists(inst / "mods" / ".launcher-install"), "no work folder left");
    check(in.mod_folders() == std::vector<std::string>{"Wrapped"}, "the mod listed");

    // replace keeps meta.ini's notes, the old files go to the trash
    meta.set("General", "notes", "mine");
    meta.save(w / "meta.ini", err);
    put(w / "old.txt", "old");
    make(a1, "zip", {{"My Mod/gamedata/scripts/a.script", "A2\n"}});
    check(install_mod(in, a1, "My Mod", "Wrapped", IfExists::Replace, err), "replace: " + err);
    check(get(w / "gamedata" / "scripts" / "a.script") == "A2\n" && !fs::exists(w / "old.txt"), "replaced files");
    check(meta.load(w / "meta.ini", err) && meta.get("General", "notes") == "mine", "notes kept on replace");
    size_t trashed = 0;
    for (const auto &e : fs::directory_iterator(trash_dir(in)))
        trashed += e.path().filename().string().rfind("Wrapped.", 0) == 0;
    check(trashed == 1, "the old folder in the trash");

    // merge writes over, keeps the rest
    put(w / "mine.txt", "mine");
    check(install_mod(in, a3, "", "Wrapped", IfExists::Merge, err), "merge: " + err);
    check(get(w / "mine.txt") == "mine" && get(w / "gamedata" / "textures" / "t.dds") == "tex" && get(w / "db" / "mods" / "z.db0") == "db",
          "merged");
    check(meta.load(w / "meta.ini", err) && meta.get("General", "installationFile") == "flat.tar.gz", "merge names the new archive");

    // the launcher's copy of an instance: a mod still linked to the player's original is copied before a
    // merge writes into it, and a replace moves only the link away; the original stays as it was
    {
        const fs::path orig = dir / "orig-mod";
        put(orig / "mine.txt", "original");
        put(orig / "meta.ini", "[General]\r\nversion=7\r\n");
        fs::create_directory_symlink(orig, inst / "mods" / "Linked");
        set_write_root(dir / "mo2");
        check(install_mod(in, a3, "", "Linked", IfExists::Merge, err) && !fs::is_symlink(inst / "mods" / "Linked") &&
                  get(inst / "mods" / "Linked" / "mine.txt") == "original" && get(inst / "mods" / "Linked" / "db" / "mods" / "z.db0") == "db",
              "merge into a linked mod copies it first: " + err);
        fs::remove_all(inst / "mods" / "Linked");
        fs::create_directory_symlink(orig, inst / "mods" / "Linked");
        check(install_mod(in, a3, "", "Linked", IfExists::Replace, err) && !fs::is_symlink(inst / "mods" / "Linked"),
              "replace of a linked mod: " + err);
        check(get(orig / "mine.txt") == "original" && get(orig / "meta.ini") == "[General]\r\nversion=7\r\n" && !fs::exists(orig / "db"),
              "the original mod unchanged");
        set_write_root({});
        fs::remove_all(inst / "mods" / "Linked");
    }

    // an option of a 7z
    check(install_mod(in, a2, "2 - Option", "Opt", IfExists::Replace, err) && get(inst / "mods" / "Opt" / "gamedata" / "sub" / "x.ltx") == "x",
          "7z option installed: " + err);
    // a failed install changes nothing
    check(!install_mod(in, dir / "missing.7z", "", "Opt", IfExists::Replace, err) && fs::exists(inst / "mods" / "Opt" / "gamedata"),
          "a failed replace keeps the mod");
    check(!install_mod(in, a2, "", "bad/name", IfExists::Replace, err), "bad name refused");
    // a cancel too
    check(!install_mod(in, a3, "", "Cancelled", IfExists::Replace, err, [](uint64_t, uint64_t) { return false; }) &&
              !fs::exists(inst / "mods" / "Cancelled"),
          "a cancelled install leaves nothing");

    // reinstall finds the archive in the downloads (by name, also when meta.ini has a Windows path)
    fs::copy_file(a2, inst / "downloads" / "options.7z");
    check(installation_archive(in, "Opt") == inst / "downloads" / "options.7z", "archive of a mod");
    meta.load(inst / "mods" / "Opt" / "meta.ini", err);
    meta.set("General", "installationFile", "C:\\Users\\x\\Downloads\\options.7z");
    meta.save(inst / "mods" / "Opt" / "meta.ini", err);
    check(installation_archive(in, "Opt") == inst / "downloads" / "options.7z", "archive of a Windows path");
    check(installation_archive(in, "Wrapped").empty(), "an archive no longer there");

    // remove
    check(remove_mod(in, "Opt", err) && !fs::exists(inst / "mods" / "Opt"), "removed: " + err);
    check(!remove_mod(in, "Opt", err), "removing a missing mod fails");

    // new mods: empty, and from overwrite/
    check(create_mod(in, "Empty", false, err) && fs::exists(inst / "mods" / "Empty" / "meta.ini"), "empty mod: " + err);
    check(!create_mod(in, "Empty", false, err), "an existing name refused");
    put(inst / "overwrite" / "gamedata" / "configs" / "o.ltx", "o");
    put(inst / "overwrite" / "top.txt", "t");
    check(create_mod(in, "From Overwrite", true, err) && get(inst / "mods" / "From Overwrite" / "gamedata" / "configs" / "o.ltx") == "o" &&
              get(inst / "mods" / "From Overwrite" / "top.txt") == "t" && fs::is_empty(inst / "overwrite"),
          "overwrite moved into a mod: " + err);

    // real archives, read only: listed and extracted into the scratch dir
    for (int i = 2; i < argc; ++i)
    {
        ArchiveInfo info;
        const bool ok = inspect_archive(argv[i], info, err);
        check(ok, std::string("real archive lists: ") + argv[i] + ": " + err);
        if (!ok)
            continue;
        const fs::path out = dir / ("real" + std::to_string(i));
        uint64_t bytes = 0;
        check(launcher::archive::extract(argv[i], info.root, out, err, [&](uint64_t d, uint64_t) { return bytes = d, true; }),
              std::string("real archive extracts: ") + argv[i] + ": " + err);
        size_t files = 0;
        for (const auto &e : fs::recursive_directory_iterator(out))
            files += e.is_regular_file();
        std::printf("%s: %zu entries, root \"%s\"%s%s, %zu files, %llu bytes\n", fs::path(argv[i]).filename().c_str(), info.items.size(),
                    info.root.c_str(), info.root_found ? "" : " (not sure)", info.has_fomod ? ", FOMOD" : "", files,
                    (unsigned long long)bytes);
    }

    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
