// FOMOD installers of the launcher's Mods page (tools/launcher/fomod.cpp, install.cpp install_fomod):
// ModuleConfig.xml in UTF-8 and UTF-16, display order, plugin types and group rules, flags that show
// steps and change types, conditional installs, priorities, and a mod made from an archive's choices.
//   L=build/launcher-dev/libarchive/libarchive; P=build/deps/pugixml-1.16/src; clang++ -std=c++20 -Itools/launcher \
//     -Ibuild/deps/libarchive-3.8.11/libarchive -I$P tests/launcher_fomod.cpp tools/launcher/fomod.cpp $P/pugixml.cpp \
//     tools/launcher/install.cpp tools/launcher/mod_archive.cpp tools/launcher/mo2.cpp $L/libarchive.a -lz -llzma -lzstd -o launcher_fomod
//   ./launcher_fomod <empty scratch dir> [real archives with a FOMOD installer, read only...]
#include "install.h"

#include <archive.h>
#include <archive_entry.h>

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace launcher;
namespace fs = std::filesystem;

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    if (!ok)
        ++fails, std::printf("FAIL %s\n", what.c_str());
}
static std::string get(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}
static void make_zip(const fs::path &file, const std::vector<std::pair<std::string, std::string>> &files)
{
    ::archive *a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_open_filename(a, file.c_str());
    for (const auto &[path, data] : files)
    {
        archive_entry *e = archive_entry_new();
        archive_entry_set_pathname(e, path.c_str());
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0644);
        archive_entry_set_size(e, la_int64_t(data.size()));
        archive_write_header(a, e);
        archive_write_data(a, data.data(), data.size());
        archive_entry_free(e);
    }
    archive_write_close(a);
    archive_write_free(a);
}

static const char *kXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<config xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">
  <moduleName>Test Mod</moduleName>
  <requiredInstallFiles>
    <folder source="Core\gamedata" destination="gamedata" />
  </requiredInstallFiles>
  <installSteps order="Explicit">
    <installStep name="Main">
      <optionalFileGroups order="Explicit">
        <group name="Quality" type="SelectExactlyOne">
          <plugins order="Explicit">
            <plugin name="Low">
              <description>small</description>
              <files><file source="Options\Low\tex.dds" destination="gamedata\textures\tex.dds" /></files>
              <conditionFlags><flag name="quality">low</flag></conditionFlags>
              <typeDescriptor><type name="Optional"/></typeDescriptor>
            </plugin>
            <plugin name="High">
              <files><file source="Options\High\tex.dds" destination="gamedata\textures\tex.dds" priority="1" /></files>
              <conditionFlags><flag name="quality">high</flag></conditionFlags>
              <typeDescriptor><type name="Recommended"/></typeDescriptor>
            </plugin>
          </plugins>
        </group>
        <group name="Extras" type="SelectAny">
          <plugins>
            <plugin name="Zeta">
              <files><file source="Options\zeta.ltx" destination="gamedata\configs\zeta.ltx" /></files>
              <typeDescriptor><type name="Optional"/></typeDescriptor>
            </plugin>
            <plugin name="Alpha">
              <files><file source="Options\alpha.ltx" destination="gamedata\configs\alpha.ltx" alwaysInstall="true" /></files>
              <typeDescriptor><type name="NotUsable"/></typeDescriptor>
            </plugin>
          </plugins>
        </group>
      </optionalFileGroups>
    </installStep>
    <installStep name="High only">
      <visible><dependencies operator="And"><flagDependency flag="quality" value="high"/></dependencies></visible>
      <optionalFileGroups>
        <group name="Patch" type="SelectAtMostOne">
          <plugins>
            <plugin name="Patch">
              <files><folder source="Patch" destination="" /></files>
              <typeDescriptor>
                <dependencyType>
                  <defaultType name="Optional"/>
                  <patterns><pattern>
                    <dependencies><fileDependency file="gamedata\scripts\needed.script" state="Active"/></dependencies>
                    <type name="Recommended"/>
                  </pattern></patterns>
                </dependencyType>
              </typeDescriptor>
            </plugin>
          </plugins>
        </group>
      </optionalFileGroups>
    </installStep>
  </installSteps>
  <conditionalFileInstalls><patterns>
    <pattern>
      <dependencies operator="Or"><flagDependency flag="quality" value="low"/></dependencies>
      <files><file source="Options\low_note.txt" destination="low_note.txt" /></files>
    </pattern>
  </patterns></conditionalFileInstalls>
</config>
)";

int main(int argc, char **argv)
{
    if (argc < 2)
        return std::printf("usage: launcher_fomod <empty scratch dir> [real archives...]\n"), 2;
    const fs::path dir = fs::absolute(argv[1]);
    std::string err;

    fomod::Installer in;
    check(fomod::parse(kXml, in, err), "parses: " + err);
    check(in.module_name == "Test Mod" && in.steps.size() == 2 && in.required.size() == 1 && in.required[0].folder &&
              in.required[0].source == "Core/gamedata",
          "module, steps, required folder with / separators");
    check(in.steps[0].groups[1].plugins[0].name == "Alpha", "plugins sorted (Ascending is the default order)");
    check(in.steps[0].groups[0].plugins[0].name == "Low", "Explicit order kept");

    // UTF-16 with a BOM, as many installers are saved
    {
        std::string u16 = "\xFF\xFE";
        for (const char *c = kXml; *c; ++c)
            u16 += *c, u16 += '\0';
        size_t at;
        while ((at = u16.find(std::string("U\0T\0F\0-\0" "8\0", 10))) != std::string::npos)
            u16.replace(at, 10, std::string("U\0T\0F\0-\0" "1\0" "6\0", 12));
        fomod::Installer in16;
        check(fomod::parse(u16, in16, err) && in16.steps.size() == 2 && in16.module_name == "Test Mod", "UTF-16: " + err);
    }

    bool needed_there = false;
    fomod::Session s;
    s.start(in, [&](const std::string &p) { return needed_there && p == "gamedata/scripts/needed.script"; });
    check(s.chosen[0][0] == std::vector<char>{0, 1}, "exactly one: the recommended one chosen");
    check(s.chosen[0][1] == std::vector<char>{0, 0} && !s.can_choose(0, 1, 0), "a not usable plugin cannot be chosen");
    check(s.visible(1), "a step shown by the flag of a choice");
    check(s.chosen[1][0] == std::vector<char>{0}, "optional by default (the file is missing)");
    auto files = s.files();
    auto has = [&](const std::string &dest) {
        for (const auto &f : files)
            if (f.destination == dest)
                return true;
        return false;
    };
    check(has("gamedata/configs/alpha.ltx"), "alwaysInstall of a plugin not chosen");
    check(!has("gamedata/configs/zeta.ltx") && !has("low_note.txt"), "nothing not chosen");
    check(files.back().source == "Options/High/tex.dds", "a higher priority comes last (wins)");

    s.toggle(0, 1, 1); // Zeta
    s.toggle(0, 0, 0); // Low
    check(s.chosen[0][0] == std::vector<char>{1, 0}, "exactly one: the other one unticked");
    check(!s.visible(1), "the step hidden again");
    files = s.files();
    check(has("gamedata/configs/zeta.ltx") && has("low_note.txt"), "a chosen plugin and a conditional install");

    // a type from a file in the game
    needed_there = true;
    fomod::Session s2;
    s2.start(in, s.file_exists);
    check(s2.chosen[1][0] == std::vector<char>{1}, "recommended when the game has the file");
    s2.toggle(1, 0, 0);
    check(s2.chosen[1][0] == std::vector<char>{0}, "at most one: can be emptied");

    // installed from an archive: the fomod folder inside a wrapper, names in another case
    const fs::path zip = dir / "fomod_test.zip";
    make_zip(zip, {{"Wrap/fomod/ModuleConfig.xml", kXml},
                   {"Wrap/core/Gamedata/scripts/a.script", "core"},
                   {"Wrap/options/low/tex.dds", "low"},
                   {"Wrap/options/high/tex.dds", "high"},
                   {"Wrap/options/alpha.ltx", "alpha"},
                   {"Wrap/options/zeta.ltx", "zeta"},
                   {"Wrap/options/low_note.txt", "note"},
                   {"Wrap/patch/gamedata/scripts/p.script", "patch"}});
    mo2::ArchiveInfo info;
    check(mo2::inspect_archive(zip, info, err) && info.has_fomod && info.fomod == "Wrap", "FOMOD found in the wrapper");
    std::string xml;
    check(launcher::archive::read_file(zip, info.fomod + "/fomod/ModuleConfig.xml", xml, err) && xml == kXml, "ModuleConfig.xml read");

    const fs::path inst = dir / "mo2";
    fs::create_directories(inst / "mods");
    fs::create_directories(inst / "profiles");
    std::ofstream(inst / "ModOrganizer.ini") << "[General]\r\ngameName=STALKER Anomaly\r\n";
    mo2::Instance mi;
    check(mi.open(inst, err), "instance: " + err);
    fomod::Session s3;
    s3.start(in, s2.file_exists); // High, Patch recommended
    check(mo2::install_fomod(mi, zip, info.fomod, s3.files(), "FOMOD Mod", mo2::IfExists::Replace, err), "installs: " + err);
    const fs::path m = inst / "mods" / "FOMOD Mod";
    check(get(m / "gamedata" / "scripts" / "a.script") == "core", "required folder");
    check(get(m / "gamedata" / "textures" / "tex.dds") == "high", "the chosen option");
    check(get(m / "gamedata" / "scripts" / "p.script") == "patch", "a folder to the mod's top, merged with gamedata by case");
    check(get(m / "gamedata" / "configs" / "alpha.ltx") == "alpha" && !fs::exists(m / "gamedata" / "configs" / "zeta.ltx"), "always installed, not chosen left out");
    check(!fs::exists(inst / "mods" / ".launcher-install"), "no work folders left");
    // a missing source fails and leaves nothing
    std::vector<fomod::FileOp> bad = s3.files();
    bad.push_back({"Options/none.dds", "x.dds"});
    check(!mo2::install_fomod(mi, zip, info.fomod, bad, "Broken", mo2::IfExists::Replace, err) && !fs::exists(inst / "mods" / "Broken") &&
              err.find("lacks") != std::string::npos,
          "a missing source refused: " + err);
    bad.back() = {"../../etc/passwd", "x"};
    check(!mo2::install_fomod(mi, zip, info.fomod, bad, "Broken", mo2::IfExists::Replace, err) && err.find("unsafe") != std::string::npos,
          "an unsafe source refused");

    // real installers, read only: parsed, the defaults installed into the scratch instance
    for (int i = 2; i < argc; ++i)
    {
        mo2::ArchiveInfo ri;
        fomod::Installer rin;
        const bool ok = mo2::inspect_archive(argv[i], ri, err) && ri.has_fomod &&
                        launcher::archive::read_file(argv[i], (ri.fomod.empty() ? "" : ri.fomod + "/") + "fomod/ModuleConfig.xml", xml, err) &&
                        fomod::parse(xml, rin, err);
        check(ok, std::string("real installer parses: ") + argv[i] + ": " + err);
        if (!ok)
            continue;
        fomod::Session rs;
        rs.start(rin, {});
        const auto ops = rs.files();
        const std::string name = "real" + std::to_string(i);
        check(mo2::install_fomod(mi, argv[i], ri.fomod, ops, name, mo2::IfExists::Replace, err), std::string("real installer installs: ") + argv[i] + ": " + err);
        size_t groups = 0, n = 0;
        for (const auto &st : rin.steps)
            groups += st.groups.size();
        for (const auto &e : fs::recursive_directory_iterator(inst / "mods" / name))
            n += e.is_regular_file();
        std::printf("%s: \"%s\", %zu steps, %zu groups, %zu operations by default, %zu files\n", fs::path(argv[i]).filename().c_str(),
                    rin.module_name.c_str(), rin.steps.size(), groups, ops.size(), n);
    }

    std::printf(fails == 0 ? "all checks passed\n" : "FAILED %d\n", fails);
    return fails ? 1 : 0;
}
