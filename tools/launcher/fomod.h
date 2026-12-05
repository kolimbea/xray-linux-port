// FOMOD installers (fomod/ModuleConfig.xml, the format MO2 and Vortex run): the steps, the options and what
// the player's choices install. No UI here; the Mods page draws the steps.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace launcher::fomod
{
    // one <file> or <folder>: `source` relative to the folder holding fomod/, `destination` to the mod
    struct FileOp
    {
        std::string source, destination;
        bool folder = false;
        int priority = 0;
        bool always = false, if_usable = false; // alwaysInstall, installIfUsable
    };

    // <dependencies>: a tree of flag / file conditions
    struct Condition
    {
        enum Kind
        {
            All,  // operator="And" over `children`
            Any,  // operator="Or"
            Flag, // flagDependency: flags[name] == value
            File, // fileDependency: the game has the file (Active, Inactive) or does not (Missing)
            True, // game / fomm / version dependencies: always met here
        } kind = All;
        std::string name, value;
        std::vector<Condition> children;
    };

    enum class Type
    {
        Optional,
        Required,
        Recommended,
        NotUsable,
        CouldBeUsable,
    };

    struct Plugin
    {
        std::string name, description, image;
        std::vector<FileOp> files;
        std::vector<std::pair<std::string, std::string>> flags; // conditionFlags
        Type default_type = Type::Optional;
        std::vector<std::pair<Condition, Type>> type_patterns; // dependencyType: the first that holds
    };

    struct Group
    {
        enum Kind
        {
            ExactlyOne,
            AtMostOne,
            AtLeastOne,
            All,
            Any,
        } kind = Any;
        std::string name;
        std::vector<Plugin> plugins; // in display order
    };

    struct Step
    {
        std::string name;
        Condition visible; // All with no children = always
        std::vector<Group> groups;
    };

    struct Installer
    {
        std::string module_name, module_image;
        std::vector<FileOp> required;
        std::vector<Step> steps;
        std::vector<std::pair<Condition, std::vector<FileOp>>> conditional;
    };

    // ModuleConfig.xml (UTF-8 or UTF-16, as installers come); the display order is applied (Ascending is the
    // format's default, Explicit keeps the file's order)
    bool parse(const std::string &xml, Installer &out, std::string &error);

    // whether a game file is there, for fileDependency (the launcher looks in the overlay's files)
    using FileExists = std::function<bool(const std::string &path)>;

    // The player's choices: per step, per group, per plugin.
    using Choices = std::vector<std::vector<std::vector<char>>>;

    struct Session
    {
        const Installer *installer = nullptr;
        FileExists file_exists;
        Choices chosen;

        void start(const Installer &in, FileExists exists); // the defaults: required and recommended plugins
        Type type_of(const Plugin &p, const std::map<std::string, std::string> &flags) const;
        // the flags set by the choices of the visible steps before `step` (all steps: steps.size())
        std::map<std::string, std::string> flags_before(size_t step) const;
        bool visible(size_t step) const;
        // a click on a plugin, keeping the group's rule (one of, at least one...)
        void toggle(size_t step, size_t group, size_t plugin);
        bool can_choose(size_t step, size_t group, size_t plugin) const; // not Required / NotUsable / SelectAll
        // what to install, in order: later entries win over earlier ones (priority, then document order)
        std::vector<FileOp> files() const;
    };

    bool holds(const Condition &c, const std::map<std::string, std::string> &flags, const FileExists &exists);
} // namespace launcher::fomod
