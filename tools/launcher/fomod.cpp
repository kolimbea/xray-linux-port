#include "fomod.h"

#include "pugixml.hpp"

#include <algorithm>

namespace launcher::fomod
{
    namespace
    {
        std::string slashes(std::string p)
        {
            std::replace(p.begin(), p.end(), '\\', '/');
            while (!p.empty() && p.back() == '/')
                p.pop_back();
            while (!p.empty() && p.front() == '/')
                p.erase(p.begin());
            return p;
        }

        std::vector<FileOp> read_files(const pugi::xml_node &n)
        {
            std::vector<FileOp> out;
            for (const auto &f : n.children())
            {
                const std::string tag = f.name();
                if (tag != "file" && tag != "folder")
                    continue;
                FileOp op;
                op.folder = tag == "folder";
                op.source = slashes(f.attribute("source").as_string());
                // no destination: the source's own path; destination="" : the mod's top
                op.destination = f.attribute("destination") ? slashes(f.attribute("destination").as_string()) : op.source;
                op.priority = f.attribute("priority").as_int(0);
                op.always = f.attribute("alwaysInstall").as_bool(false);
                op.if_usable = f.attribute("installIfUsable").as_bool(false);
                out.push_back(op);
            }
            return out;
        }

        Condition read_condition(const pugi::xml_node &n)
        {
            Condition c;
            c.kind = std::string(n.attribute("operator").as_string("And")) == "Or" ? Condition::Any : Condition::All;
            for (const auto &d : n.children())
            {
                const std::string tag = d.name();
                Condition x;
                if (tag == "flagDependency")
                    x.kind = Condition::Flag, x.name = d.attribute("flag").as_string(), x.value = d.attribute("value").as_string();
                else if (tag == "fileDependency")
                    x.kind = Condition::File, x.name = slashes(d.attribute("file").as_string()), x.value = d.attribute("state").as_string("Active");
                else if (tag == "dependencies")
                    x = read_condition(d);
                else if (tag == "gameDependency" || tag == "fommDependency" || tag == "foseDependency" || tag == "fomDependency")
                    x.kind = Condition::True;
                else
                    continue;
                c.children.push_back(std::move(x));
            }
            return c;
        }

        Type read_type(const char *name)
        {
            const std::string n = name;
            return n == "Required"        ? Type::Required
                   : n == "Recommended"   ? Type::Recommended
                   : n == "NotUsable"     ? Type::NotUsable
                   : n == "CouldBeUsable" ? Type::CouldBeUsable
                                          : Type::Optional;
        }

        // order="Explicit" keeps the file's order; Ascending (the default) and Descending sort by name
        template <typename T> void order(std::vector<T> &v, const pugi::xml_node &n)
        {
            const std::string o = n.attribute("order").as_string("Ascending");
            if (o == "Explicit")
                return;
            std::stable_sort(v.begin(), v.end(), [&](const T &a, const T &b) { return o == "Descending" ? a.name > b.name : a.name < b.name; });
        }
    } // namespace

    bool parse(const std::string &xml, Installer &out, std::string &error)
    {
        out = {};
        pugi::xml_document doc;
        const auto r = doc.load_buffer(xml.data(), xml.size(), pugi::parse_default, pugi::encoding_auto);
        if (!r)
            return error = std::string("ModuleConfig.xml: ") + r.description() + " at byte " + std::to_string(r.offset), false;
        const auto cfg = doc.child("config");
        if (!cfg)
            return error = "ModuleConfig.xml: no <config>", false;
        out.module_name = cfg.child("moduleName").text().as_string();
        out.module_image = slashes(cfg.child("moduleImage").attribute("path").as_string());
        out.required = read_files(cfg.child("requiredInstallFiles"));
        const auto steps = cfg.child("installSteps");
        for (const auto &s : steps.children("installStep"))
        {
            Step step;
            step.name = s.attribute("name").as_string();
            if (const auto v = s.child("visible"))
                step.visible = read_condition(v.child("dependencies") ? v.child("dependencies") : v);
            const auto groups = s.child("optionalFileGroups");
            for (const auto &g : groups.children("group"))
            {
                Group group;
                group.name = g.attribute("name").as_string();
                const std::string t = g.attribute("type").as_string("SelectAny");
                group.kind = t == "SelectExactlyOne"   ? Group::ExactlyOne
                             : t == "SelectAtMostOne"  ? Group::AtMostOne
                             : t == "SelectAtLeastOne" ? Group::AtLeastOne
                             : t == "SelectAll"        ? Group::All
                                                       : Group::Any;
                const auto plugins = g.child("plugins");
                for (const auto &p : plugins.children("plugin"))
                {
                    Plugin plugin;
                    plugin.name = p.attribute("name").as_string();
                    plugin.description = p.child("description").text().as_string();
                    plugin.image = slashes(p.child("image").attribute("path").as_string());
                    plugin.files = read_files(p.child("files"));
                    for (const auto &f : p.child("conditionFlags").children("flag"))
                        plugin.flags.push_back({f.attribute("name").as_string(), f.text().as_string()});
                    const auto td = p.child("typeDescriptor");
                    if (const auto t1 = td.child("type"))
                        plugin.default_type = read_type(t1.attribute("name").as_string());
                    else if (const auto dt = td.child("dependencyType"))
                    {
                        plugin.default_type = read_type(dt.child("defaultType").attribute("name").as_string());
                        for (const auto &pat : dt.child("patterns").children("pattern"))
                            plugin.type_patterns.push_back({read_condition(pat.child("dependencies")), read_type(pat.child("type").attribute("name").as_string())});
                    }
                    group.plugins.push_back(std::move(plugin));
                }
                order(group.plugins, plugins);
                step.groups.push_back(std::move(group));
            }
            order(step.groups, groups);
            out.steps.push_back(std::move(step));
        }
        order(out.steps, steps);
        for (const auto &pat : cfg.child("conditionalFileInstalls").child("patterns").children("pattern"))
            out.conditional.push_back({read_condition(pat.child("dependencies")), read_files(pat.child("files"))});
        return true;
    }

    bool holds(const Condition &c, const std::map<std::string, std::string> &flags, const FileExists &exists)
    {
        switch (c.kind)
        {
        case Condition::True:
            return true;
        case Condition::Flag:
        {
            const auto f = flags.find(c.name);
            return (f == flags.end() ? std::string() : f->second) == c.value;
        }
        case Condition::File:
        {
            const bool there = exists && exists(c.name);
            return c.value == "Missing" ? !there : there;
        }
        case Condition::Any:
            for (const auto &x : c.children)
                if (holds(x, flags, exists))
                    return true;
            return c.children.empty();
        case Condition::All:
            for (const auto &x : c.children)
                if (!holds(x, flags, exists))
                    return false;
            return true;
        }
        return true;
    }

    Type Session::type_of(const Plugin &p, const std::map<std::string, std::string> &flags) const
    {
        for (const auto &[c, t] : p.type_patterns)
            if (holds(c, flags, file_exists))
                return t;
        return p.default_type;
    }

    std::map<std::string, std::string> Session::flags_before(size_t step) const
    {
        std::map<std::string, std::string> flags;
        for (size_t s = 0; s < step && s < installer->steps.size(); ++s)
        {
            if (!holds(installer->steps[s].visible, flags, file_exists))
                continue;
            const auto &groups = installer->steps[s].groups;
            for (size_t g = 0; g < groups.size(); ++g)
                for (size_t p = 0; p < groups[g].plugins.size(); ++p)
                    if (chosen[s][g][p])
                        for (const auto &[n, v] : groups[g].plugins[p].flags)
                            flags[n] = v;
        }
        return flags;
    }

    bool Session::visible(size_t step) const { return holds(installer->steps[step].visible, flags_before(step), file_exists); }

    void Session::start(const Installer &in, FileExists exists)
    {
        installer = &in;
        file_exists = std::move(exists);
        chosen.assign(in.steps.size(), {});
        for (size_t s = 0; s < in.steps.size(); ++s)
        {
            chosen[s].resize(in.steps[s].groups.size());
            for (size_t g = 0; g < in.steps[s].groups.size(); ++g)
                chosen[s][g].assign(in.steps[s].groups[g].plugins.size(), 0);
        }
        // the defaults of each step follow the flags of the defaults before it
        for (size_t s = 0; s < in.steps.size(); ++s)
        {
            const auto flags = flags_before(s);
            for (size_t g = 0; g < in.steps[s].groups.size(); ++g)
            {
                const Group &group = in.steps[s].groups[g];
                auto &c = chosen[s][g];
                long first_usable = -1, first_required = -1, first_recommended = -1;
                for (size_t p = 0; p < group.plugins.size(); ++p)
                {
                    const Type t = type_of(group.plugins[p], flags);
                    if (t != Type::NotUsable && first_usable < 0)
                        first_usable = long(p);
                    if (t == Type::Required && first_required < 0)
                        first_required = long(p);
                    if (t == Type::Recommended && first_recommended < 0)
                        first_recommended = long(p);
                    if (group.kind == Group::All || ((group.kind == Group::Any || group.kind == Group::AtLeastOne) &&
                                                     (t == Type::Required || t == Type::Recommended)))
                        c[p] = 1;
                }
                if (group.kind == Group::ExactlyOne || group.kind == Group::AtMostOne)
                {
                    const long pick = first_required >= 0      ? first_required
                                      : first_recommended >= 0 ? first_recommended
                                      : group.kind == Group::ExactlyOne ? first_usable
                                                                         : -1;
                    if (pick >= 0)
                        c[size_t(pick)] = 1;
                }
                if (group.kind == Group::AtLeastOne && std::find(c.begin(), c.end(), 1) == c.end() && first_usable >= 0)
                    c[size_t(first_usable)] = 1;
            }
        }
    }

    bool Session::can_choose(size_t step, size_t group, size_t plugin) const
    {
        const Group &g = installer->steps[step].groups[group];
        if (g.kind == Group::All)
            return false;
        const Type t = type_of(g.plugins[plugin], flags_before(step));
        return t != Type::Required && t != Type::NotUsable;
    }

    void Session::toggle(size_t step, size_t group, size_t plugin)
    {
        if (!can_choose(step, group, plugin))
            return;
        const Group &g = installer->steps[step].groups[group];
        auto &c = chosen[step][group];
        switch (g.kind)
        {
        case Group::ExactlyOne:
            std::fill(c.begin(), c.end(), 0);
            c[plugin] = 1;
            break;
        case Group::AtMostOne:
        {
            const bool was = c[plugin];
            std::fill(c.begin(), c.end(), 0);
            c[plugin] = !was;
            break;
        }
        case Group::AtLeastOne:
            if (c[plugin] && std::count(c.begin(), c.end(), 1) == 1)
                break; // the last one stays
            c[plugin] = !c[plugin];
            break;
        case Group::Any:
            c[plugin] = !c[plugin];
            break;
        case Group::All:
            break;
        }
    }

    std::vector<FileOp> Session::files() const
    {
        std::vector<FileOp> out = installer->required;
        for (size_t s = 0; s < installer->steps.size(); ++s)
        {
            if (!visible(s))
                continue;
            const auto flags = flags_before(s);
            const auto &groups = installer->steps[s].groups;
            for (size_t g = 0; g < groups.size(); ++g)
                for (size_t p = 0; p < groups[g].plugins.size(); ++p)
                {
                    const Plugin &pl = groups[g].plugins[p];
                    const bool usable = type_of(pl, flags) != Type::NotUsable;
                    for (const auto &f : pl.files)
                        if (chosen[s][g][p] || f.always || (f.if_usable && usable))
                            out.push_back(f);
                }
        }
        const auto flags = flags_before(installer->steps.size());
        for (const auto &[c, files] : installer->conditional)
            if (holds(c, flags, file_exists))
                out.insert(out.end(), files.begin(), files.end());
        std::stable_sort(out.begin(), out.end(), [](const FileOp &a, const FileOp &b) { return a.priority < b.priority; });
        return out;
    }
} // namespace launcher::fomod
