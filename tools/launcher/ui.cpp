#include "ui.h"
#include "assets.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace launcher::ui
{
    namespace
    {
        ImFont *g_fonts[size_t(Font::Count)] = {};
        float g_scale = 1.f;

        float px(float v) { return v * g_scale; }

        const char *label_end(const char *label)
        {
            const char *e = strstr(label, "##");
            return e ? e : label + strlen(label);
        }

        // Lucide 1.96.0; tools/packaging/make_launcher_assets.py keeps the glyphs named here
        ImWchar glyph(Icon icon)
        {
            switch (icon)
            {
            case Icon::Dashboard: return 0xE0F5;
            case Icon::Game: return 0xE0AC;
            case Icon::Mods: return 0xE529;
            case Icon::Updates: return 0xE0B2;
            case Icon::About:
            case Icon::Info: return 0xE0F9;
            case Icon::Folder: return 0xE247;
            case Icon::Play: return 0xE13C;
            case Icon::Check: return 0xE06C;
            case Icon::Warn: return 0xE193;
            case Icon::Gear: return 0xE154;
            case Icon::Refresh: return 0xE145;
            case Icon::Add: return 0xE13D;
            case Icon::Trash: return 0xE18E;
            case Icon::Search: return 0xE151;
            case Icon::More: return 0xE0B6;
            case Icon::Up: return 0xE04A;
            case Icon::Down: return 0xE042;
            case Icon::Cross: return 0xE1B2;
            case Icon::Fold: return 0xE59B;
            case Icon::Unfold: return 0xE408;
            case Icon::Link: return 0xE5A4;
            case Icon::Bug: return 0xE20C;
            case Icon::None: break;
            }
            return 0;
        }

        // copper with the logo's cut corners
        void cut_rect(ImDrawList *dl, const ImVec2 &a, const ImVec2 &b, ImU32 color)
        {
            const float c = std::min((b.y - a.y) * 0.3f, px(14.f));
            for (const ImVec2 p : {a, ImVec2(b.x - c, a.y), ImVec2(b.x, a.y + c), b, ImVec2(a.x + c, b.y), ImVec2(a.x, b.y - c)})
                dl->PathLineTo(p);
            dl->PathFillConvex(color);
        }
    } // namespace

    ImU32 u32(const ImVec4 &c, float alpha_mul) { return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * alpha_mul)); }

    ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t)
    {
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    }

    bool load_fonts(float scale, float density)
    {
        g_scale = scale;
        if (density <= 0.f)
            density = 1.f;
        // as TEXT in tools/packaging/make_launcher_assets.py
        static const ImWchar text[] = {0x0020, 0x017F, 0x0400, 0x04FF, 0x2010, 0x205E, 0x20B4, 0x20B4, 0x2116, 0x2116, 0x2190, 0x2192, 0x2212, 0x2212, 0};
        static const ImWchar title[] = {0x0020, 0x007E, 0x00B7, 0x00B7, 0x0401, 0x0457, 0x0490, 0x0491, 0x2010, 0x2026, 0}; // the largest size: fewer
        static const ImWchar icons[] = {0xE000, 0xE7FF, 0};
        ImGuiIO &io = ImGui::GetIO();
        io.Fonts->Clear();
        struct Spec
        {
            Font f;
            float size; // the line: 1.2 em for both text faces, 1 em for the icons
            const unsigned char *data;
            size_t bytes;
            const ImWchar *ranges;
        };
        // Body first: ImGui's default font is the first one added
        for (const Spec &s : {Spec{Font::Body, 18.f, kFontText, sizeof kFontText, text}, {Font::Small, 15.6f, kFontText, sizeof kFontText, text},
                              {Font::Strong, 18.f, kFontTextBold, sizeof kFontTextBold, text}, {Font::H2, 23.f, kFontTitle, sizeof kFontTitle, text},
                              {Font::H1, 36.f, kFontTitle, sizeof kFontTitle, title}, {Font::Hero, 60.f, kFontTitle, sizeof kFontTitle, title},
                              {Font::Icons, 18.f, kFontIcons, sizeof kFontIcons, icons}, {Font::IconsLarge, 24.f, kFontIcons, sizeof kFontIcons, icons}})
        {
            ImFontConfig own;
            own.FontDataOwnedByAtlas = false;
            ImFont *f = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(s.data), int(s.bytes), s.size * scale * density, &own, s.ranges);
            if (!f)
                return false;
            f->Scale = 1.f / density; // laid out in window coordinates, drawn 1:1 in pixels
            g_fonts[size_t(s.f)] = f;
        }
        return true;
    }

    ImFont *font(Font f) { return g_fonts[size_t(f)]; }
    float scale() { return g_scale; }

    void apply_style()
    {
        ImGuiStyle &s = ImGui::GetStyle();
        ImGui::StyleColorsDark();
        s.WindowRounding = 8.f;
        s.ChildRounding = kRadius;
        s.FrameRounding = kRadius;
        s.PopupRounding = kRadius;
        s.GrabRounding = kRadius;
        s.TabRounding = kRadius;
        s.ScrollbarRounding = kRadius;
        s.ScrollbarSize = 10.f;
        s.GrabMinSize = 10.f;
        s.FramePadding = ImVec2(12, 7);
        s.ItemSpacing = ImVec2(10, 9);
        s.ItemInnerSpacing = ImVec2(8, 6);
        s.WindowPadding = ImVec2(14, 12);
        s.CellPadding = ImVec2(8, 5);
        s.IndentSpacing = 18.f;
        s.WindowBorderSize = 1.f;
        s.ChildBorderSize = 1.f;
        s.PopupBorderSize = 1.f;
        s.FrameBorderSize = 0.f;
        s.TabBorderSize = 0.f;
        s.SeparatorTextBorderSize = 1.f;
        s.DisabledAlpha = 0.45f;
        ImVec4 *c = s.Colors;
        const ImVec4 hover = kHover, active = rgb(0x414145);
        c[ImGuiCol_Text] = kText;
        c[ImGuiCol_TextDisabled] = kText3;
        c[ImGuiCol_WindowBg] = kBg;
        c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_PopupBg] = rgb(0x1F1F21, 0.99f);
        c[ImGuiCol_Border] = kBorder;
        c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_FrameBg] = kRaised;
        c[ImGuiCol_FrameBgHovered] = hover;
        c[ImGuiCol_FrameBgActive] = active;
        c[ImGuiCol_TitleBg] = kBg2;
        c[ImGuiCol_TitleBgActive] = kPanel;
        c[ImGuiCol_TitleBgCollapsed] = kBg2;
        c[ImGuiCol_MenuBarBg] = kBg2;
        c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_ScrollbarGrab] = kRaised;
        c[ImGuiCol_ScrollbarGrabHovered] = kHover;
        c[ImGuiCol_ScrollbarGrabActive] = rgb(0xDB8B45, 0.7f);
        c[ImGuiCol_CheckMark] = kAccent;
        c[ImGuiCol_SliderGrab] = rgb(0xDB8B45, 0.8f);
        c[ImGuiCol_SliderGrabActive] = kAccent;
        c[ImGuiCol_Button] = kRaised;
        c[ImGuiCol_ButtonHovered] = hover;
        c[ImGuiCol_ButtonActive] = active;
        c[ImGuiCol_Header] = rgb(0xDB8B45, 0.16f);
        c[ImGuiCol_HeaderHovered] = rgb(0xDB8B45, 0.24f);
        c[ImGuiCol_HeaderActive] = rgb(0xDB8B45, 0.34f);
        c[ImGuiCol_Separator] = kBorder;
        c[ImGuiCol_SeparatorHovered] = rgb(0xDB8B45, 0.6f);
        c[ImGuiCol_SeparatorActive] = kAccent;
        c[ImGuiCol_ResizeGrip] = rgb(0xDB8B45, 0.12f);
        c[ImGuiCol_ResizeGripHovered] = rgb(0xDB8B45, 0.45f);
        c[ImGuiCol_ResizeGripActive] = rgb(0xDB8B45, 0.8f);
        c[ImGuiCol_Tab] = kPanel;
        c[ImGuiCol_TabHovered] = kRaised;
        c[ImGuiCol_TabSelected] = kRaised;
        c[ImGuiCol_TabSelectedOverline] = kAccent;
        c[ImGuiCol_TabDimmed] = kPanel;
        c[ImGuiCol_TabDimmedSelected] = kRaised;
        c[ImGuiCol_TabDimmedSelectedOverline] = rgb(0xDB8B45, 0.5f);
        c[ImGuiCol_PlotLines] = kSilver;
        c[ImGuiCol_PlotLinesHovered] = kAccent;
        c[ImGuiCol_PlotHistogram] = kAccent;
        c[ImGuiCol_PlotHistogramHovered] = rgb(0xEBA465);
        c[ImGuiCol_TableHeaderBg] = kPanel;
        c[ImGuiCol_TableBorderStrong] = rgb(0x1D1D1F);
        c[ImGuiCol_TableBorderLight] = rgb(0x1D1D1F);
        c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.02f);
        c[ImGuiCol_TextLink] = kAccent;
        c[ImGuiCol_TextSelectedBg] = rgb(0xDB8B45, 0.30f);
        c[ImGuiCol_DragDropTarget] = kAccent;
        c[ImGuiCol_NavCursor] = rgb(0xDB8B45, 0.8f);
        c[ImGuiCol_NavWindowingHighlight] = rgb(0xDB8B45, 0.7f);
        c[ImGuiCol_NavWindowingDimBg] = ImVec4(0, 0, 0, 0.5f);
        c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.6f);
        s.ScaleAllSizes(g_scale);
    }

    float anim(ImGuiID id, float target, float speed)
    {
        static std::unordered_map<ImGuiID, float> values;
        auto [it, fresh] = values.try_emplace(id, target);
        if (!fresh)
            it->second += (target - it->second) * (1.f - std::exp(-speed * ImGui::GetIO().DeltaTime));
        return it->second;
    }

    namespace
    {
        int g_page = -1;
        double g_page_at = 0.0;
    } // namespace

    void page_begin(int page)
    {
        if (page != g_page)
            g_page = page, g_page_at = ImGui::GetTime();
        float t = std::clamp(float(ImGui::GetTime() - g_page_at) / 0.18f, 0.f, 1.f);
        t = 1.f - (1.f - t) * (1.f - t) * (1.f - t); // ease out
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(t, 0.02f));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.f - t) * px(10.f));
    }

    void page_end() { ImGui::PopStyleVar(); }

    void page_header(const char *title, const char *subtitle)
    {
        ImGui::PushFont(font(Font::H1));
        ImGui::TextUnformatted(title);
        ImGui::PopFont();
        if (subtitle)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, kText2);
            ImGui::TextWrapped("%s", subtitle);
            ImGui::PopStyleColor();
        }
        ImGui::Dummy(ImVec2(0, px(10.f)));
    }

    bool button(const char *label, Kind kind, ImVec2 size, const char *tip, Icon ic)
    {
        ImFont *f = font(Font::Strong);
        const char *end = label_end(label);
        const ImVec2 ts = f->CalcTextSizeA(f->FontSize * f->Scale, FLT_MAX, 0.f, label, end);
        const float is = ic == Icon::None ? 0.f : px(18.f), ig = is > 0 && end != label ? px(9.f) : 0.f;
        const float inside = is + ig + ts.x;
        if (size.y <= 0)
            size.y = kind == Kind::Ghost ? px(30.f) : px(40.f);
        if (size.x <= 0)
            size.x = end == label ? size.y : inside + (kind == Kind::Ghost ? 0.f : std::min(px(40.f), size.y));
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const bool pressed = ImGui::InvisibleButton(label, size);
        const bool held = ImGui::IsItemActive();
        const float h = anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 18.f);
        const ImVec2 a(p0.x, p0.y + (held ? px(1.f) : 0.f)), b(p0.x + size.x, a.y + size.y);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const float r = px(kRadius);
        ImVec4 text = kText;
        switch (kind)
        {
        case Kind::Primary:
            cut_rect(dl, a, b, u32(held ? rgb(0xBF7433) : mix(kAccent, rgb(0xEFA868), h)));
            text = rgb(0x17120D);
            break;
        case Kind::Secondary:
            dl->AddRectFilled(a, b, u32(held ? rgb(0x414145) : mix(kRaised, kHover, h)), r);
            break;
        case Kind::Ghost:
            text = mix(kText2, kAccent, h);
            break;
        case Kind::Danger:
            dl->AddRectFilled(a, b, u32(kError, 0.10f + 0.14f * h), r);
            text = mix(kError, rgb(0xF08A7E), h);
            break;
        }
        float x = std::floor(a.x + (size.x - inside) / 2);
        if (is > 0)
            icon(dl, ic, ImVec2(x + is / 2, a.y + size.y / 2), is, u32(text)), x += is + ig;
        dl->AddText(f, f->FontSize * f->Scale, ImVec2(x, std::floor(a.y + (size.y - ts.y) / 2)), u32(text), label, end);
        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
            dl->AddRect(ImVec2(a.x - px(2.f), a.y - px(2.f)), ImVec2(b.x + px(2.f), b.y + px(2.f)), u32(kText), r, 0, px(1.5f));
        if (tip)
            tooltip(tip);
        return pressed;
    }

    void beside(const char *label, Icon ic)
    {
        ImFont *f = font(Font::Strong);
        const float w = f->CalcTextSizeA(f->FontSize * f->Scale, FLT_MAX, 0.f, label, label_end(label)).x + px(40.f) + (ic == Icon::None ? 0.f : px(27.f));
        const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w <= right)
            ImGui::SameLine();
    }

    bool segmented(const char *id, int &value, std::initializer_list<const char *> labels, float height)
    {
        ImGui::PushID(id);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        float w = 0;
        for (const char *l : labels)
            w += ImGui::CalcTextSize(l).x + px(28.f);
        dl->AddRectFilled(at, ImVec2(at.x + w, at.y + height), u32(kBg2), px(kRadius));
        bool changed = false;
        float x = at.x;
        int i = 0;
        for (const char *l : labels)
        {
            const ImVec2 ts = ImGui::CalcTextSize(l), a(x, at.y), b(x + ts.x + px(28.f), at.y + height);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton(l, ImVec2(b.x - a.x, height)) && value != i)
                value = i, changed = true;
            const float h = anim(ImGui::GetItemID(), ImGui::IsItemHovered() || value == i ? 1.f : 0.f, 18.f);
            if (value == i)
                dl->AddRectFilled(ImVec2(a.x + px(3.f), a.y + px(3.f)), ImVec2(b.x - px(3.f), b.y - px(3.f)), u32(kHover), px(kRadius - 2.f));
            dl->AddText(ImVec2(a.x + px(14.f), std::floor(a.y + (height - ts.y) / 2)), u32(mix(kText2, kText, h)), l);
            x = b.x;
            ++i;
        }
        ImGui::SetCursorScreenPos(at);
        ImGui::Dummy(ImVec2(w, height));
        ImGui::PopID();
        return changed;
    }

    void tooltip(const char *text)
    {
        if (!text || !*text || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled))
            return;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(10.f), px(8.f)));
        if (ImGui::BeginTooltip())
        {
            ImGui::PushTextWrapPos(px(360.f));
            ImGui::TextUnformatted(text);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        ImGui::PopStyleVar();
    }

    bool card_begin(const char *id, float width, float height, const char *title)
    {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kPanel);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(kPad), px(kPad - 2.f)));
        const bool open = ImGui::BeginChild(id, ImVec2(width, height),
                                            ImGuiChildFlags_AlwaysUseWindowPadding | (height > 0 ? 0 : ImGuiChildFlags_AutoResizeY),
                                            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        if (title)
        {
            ImGui::PushFont(font(Font::H2));
            ImGui::TextUnformatted(title);
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, px(1.f)));
        }
        return open;
    }

    void card_end() { ImGui::EndChild(); }

    void field(const char *label, const std::string &value, float label_width, const ImVec4 &value_color, const char *tip)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, kText2);
        ImGui::TextUnformatted(label);
        ImGui::PopStyleColor();
        // label_width counts from the start of the content (SameLine's offset would count from the window's edge)
        ImGui::SameLine(0, 0);
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX() + px(8.f), ImGui::GetCursorStartPos().x + label_width));
        ImGui::PushStyleColor(ImGuiCol_Text, value_color);
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextUnformatted(value.empty() ? "—" : value.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (tip)
            tooltip(tip);
    }

    void status(const char *label, const std::string &value, const ImVec4 &dot, float label_width, const char *tip)
    {
        // in the gap before the value, so that values with and without a dot stand in one column
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(at.x + label_width - px(12.f), at.y + ImGui::GetTextLineHeight() / 2), px(3.5f), u32(dot));
        field(label, value, label_width, kText, tip);
    }

    void badge(const char *text, const ImVec4 &color)
    {
        ImFont *f = font(Font::Small);
        const float fs = f->FontSize * f->Scale;
        const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.f, text), at = ImGui::GetCursorScreenPos();
        const float lh = ImGui::GetTextLineHeight(), h = ts.y + px(6.f), y = std::floor(at.y + (lh - h) / 2);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(at.x, y), ImVec2(at.x + ts.x + px(18.f), y + h), u32(color, 0.16f), px(4.f));
        dl->AddText(f, fs, ImVec2(at.x + px(9.f), y + px(3.f)), u32(color), text);
        ImGui::Dummy(ImVec2(ts.x + px(18.f), lh));
    }

    void spinner(float radius, const ImVec4 &color)
    {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float r = px(radius), t = float(ImGui::GetTime()) * 5.f;
        const ImVec2 c(at.x + r, at.y + r);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        dl->AddCircle(c, r, u32(color, 0.18f), 24, px(2.f));
        dl->PathArcTo(c, r, t, t + 1.9f, 20);
        dl->PathStroke(u32(color), 0, px(2.f));
        ImGui::Dummy(ImVec2(r * 2, r * 2));
    }

    void progress(float fraction, const char *overlay, float height)
    {
        const float h = height > 0 ? height : (overlay ? px(30.f) : px(6.f));
        const float w = ImGui::GetContentRegionAvail().x;
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const float r = std::min(px(kRadius), h / 2);
        dl->AddRectFilled(a, b, u32(kRaised), r);
        if (fraction >= 0)
        {
            const float f = std::clamp(fraction, 0.f, 1.f);
            if (f > 0)
                dl->AddRectFilled(a, ImVec2(a.x + std::max(w * f, r * 2), b.y), u32(kAccent, overlay ? 0.45f : 1.f), r);
        }
        else // indeterminate: a segment sweeping across
        {
            const float t = float(std::fmod(ImGui::GetTime() * 0.7, 1.0));
            const float seg = w * 0.28f, x = a.x - seg + (w + seg) * t;
            dl->PushClipRect(a, b, true);
            dl->AddRectFilled(ImVec2(std::max(x, a.x), a.y), ImVec2(std::min(x + seg, b.x), b.y), u32(kAccent, overlay ? 0.45f : 1.f), r);
            dl->PopClipRect();
        }
        if (overlay)
        {
            const ImVec2 ts = ImGui::CalcTextSize(overlay);
            dl->AddText(ImVec2(a.x + px(10.f), a.y + (h - ts.y) / 2), u32(kText), overlay);
        }
        ImGui::Dummy(ImVec2(w, h));
    }

    void separator()
    {
        ImGui::Dummy(ImVec2(0, px(2.f)));
        const ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine(a, ImVec2(a.x + ImGui::GetContentRegionAvail().x, a.y), u32(rgb(0x2C2C2F)), 1.f);
        ImGui::Dummy(ImVec2(0, px(6.f)));
    }

    void icon(ImDrawList *dl, Icon icon, ImVec2 c, float s, ImU32 col)
    {
        char utf8[5] = {};
        const ImWchar g = glyph(icon);
        if (!g)
            return;
        utf8[0] = char(0xE0 | g >> 12), utf8[1] = char(0x80 | (g >> 6 & 63)), utf8[2] = char(0x80 | (g & 63));
        // the face's em is the icon's whole square
        dl->AddText(font(s > px(21.f) ? Font::IconsLarge : Font::Icons), s, ImVec2(std::floor(c.x - s / 2 + 0.5f), std::floor(c.y - s / 2 + 0.5f)), col, utf8);
    }

    bool nav_item(const char *id, Icon ic, const char *label, bool active, bool dot, const ImVec4 &dot_color)
    {
        const ImVec2 pos = ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x, px(46.f));
        const bool pressed = ImGui::InvisibleButton(id, size);
        const float h = anim(ImGui::GetItemID(), ImGui::IsItemHovered() || active ? 1.f : 0.f, 16.f);
        const float on = anim(ImGui::GetItemID() + 1, active ? 1.f : 0.f, 16.f);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 end(pos.x + size.x, pos.y + size.y);
        if (h > 0.01f)
            dl->AddRectFilled(ImVec2(pos.x + px(12.f), pos.y), ImVec2(end.x - px(12.f), end.y), u32(kText, 0.035f * h + 0.05f * on), px(kRadius));
        icon(dl, ic, ImVec2(pos.x + px(37.f), pos.y + size.y / 2), px(18.f), u32(mix(mix(kText2, kText, h), kAccent, on)));
        ImFont *f = font(active ? Font::Strong : Font::Body);
        const float fs = f->FontSize * f->Scale;
        dl->AddText(f, fs, ImVec2(pos.x + px(58.f), std::floor(pos.y + (size.y - fs) / 2)), u32(mix(kText2, kText, h)), label);
        if (dot)
            dl->AddCircleFilled(ImVec2(end.x - px(30.f), pos.y + size.y / 2), px(4.f), u32(dot_color));
        return pressed;
    }

    namespace
    {
        struct Toast
        {
            Tone tone;
            std::string text;
            double at;
            bool closing = false;
            double closed_at = 0;
        };
        std::vector<Toast> g_toasts;
        unsigned g_toast_serial = 0;
        std::vector<unsigned> g_toast_ids;
    } // namespace

    void toast(Tone tone, const std::string &text)
    {
        for (const auto &t : g_toasts) // the same message again: shown once
            if (t.text == text && !t.closing)
                return;
        g_toasts.push_back({tone, text, ImGui::GetTime()});
        g_toast_ids.push_back(++g_toast_serial);
        if (g_toasts.size() > 4)
        {
            g_toasts.erase(g_toasts.begin());
            g_toast_ids.erase(g_toast_ids.begin());
        }
    }

    void draw_toasts()
    {
        const double now = ImGui::GetTime();
        const ImGuiViewport *vp = ImGui::GetMainViewport();
        const float w = px(340.f);
        float y = vp->WorkPos.y + px(18.f);
        for (size_t i = 0; i < g_toasts.size();)
        {
            Toast &t = g_toasts[i];
            const double life = t.tone == Tone::Error ? 9.0 : 5.0;
            if (!t.closing && now - t.at > life)
                t.closing = true, t.closed_at = now;
            const float in = std::clamp(float(now - t.at) / 0.2f, 0.f, 1.f);
            const float out = t.closing ? 1.f - std::clamp(float(now - t.closed_at) / 0.3f, 0.f, 1.f) : 1.f;
            if (t.closing && out <= 0.f)
            {
                g_toasts.erase(g_toasts.begin() + long(i));
                g_toast_ids.erase(g_toast_ids.begin() + long(i));
                continue;
            }
            const float a = std::min(in, out);
            const ImVec4 tone = t.tone == Tone::Success ? kOk : t.tone == Tone::Warn ? kWarn : t.tone == Tone::Error ? kError : kSilver;
            const Icon ic = t.tone == Tone::Success ? Icon::Check : t.tone == Tone::Info ? Icon::Info : Icon::Warn;
            ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - w - px(18.f) + (1.f - a) * px(24.f), y));
            ImGui::SetNextWindowSize(ImVec2(w, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(44.f), px(12.f)));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(kRadius));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x262629));
            ImGui::PushStyleColor(ImGuiCol_Border, kBorder);
            char name[32];
            snprintf(name, sizeof name, "##toast%u", g_toast_ids[i]);
            ImGui::Begin(name, nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            ImDrawList *dl = ImGui::GetWindowDrawList();
            icon(dl, ic, ImVec2(wp.x + px(22.f), wp.y + px(12.f) + ImGui::GetTextLineHeight() / 2), px(18.f), u32(tone));
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(t.text.c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !t.closing)
                t.closing = true, t.closed_at = now;
            y += ws.y + px(10.f);
            ImGui::End();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(3);
            ++i;
        }
    }
} // namespace launcher::ui
