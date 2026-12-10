#include "ui.h"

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

        // UTF-8 code points
        bool next_cp(const char *&s, const char *end, unsigned &cp)
        {
            if (s >= end)
                return false;
            const unsigned char c = static_cast<unsigned char>(*s);
            int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : 0;
            cp = n == 0 ? c : n == 1 ? (c & 31u) : n == 2 ? (c & 15u) : (c & 7u);
            ++s;
            for (; n > 0 && s < end; --n, ++s)
                cp = cp << 6 | (static_cast<unsigned char>(*s) & 63u);
            return true;
        }
        void put_cp(std::string &out, unsigned cp)
        {
            if (cp < 0x80)
                out += char(cp);
            else if (cp < 0x800)
                out += char(0xC0 | cp >> 6), out += char(0x80 | (cp & 63));
            else if (cp < 0x10000)
                out += char(0xE0 | cp >> 12), out += char(0x80 | (cp >> 6 & 63)), out += char(0x80 | (cp & 63));
            else
                out += char(0xF0 | cp >> 18), out += char(0x80 | (cp >> 12 & 63)), out += char(0x80 | (cp >> 6 & 63)), out += char(0x80 | (cp & 63));
        }

        float tracking() { return px(1.4f); }
    } // namespace

    ImU32 u32(const ImVec4 &c, float alpha_mul) { return ImGui::GetColorU32(ImVec4(c.x, c.y, c.z, c.w * alpha_mul)); }

    ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t)
    {
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    }

    bool load_fonts(const std::string &regular, const std::string &bold, float scale, float density)
    {
        g_scale = scale;
        if (density <= 0.f)
            density = 1.f;
        // Latin-1, Cyrillic (Russian, Ukrainian), general punctuation (dashes, quotes, the ellipsis)
        static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x04FF, 0x2010, 0x205E, 0};
        ImGuiIO &io = ImGui::GetIO();
        io.Fonts->Clear();
        struct Spec
        {
            Font f;
            float size;
            bool heavy;
        };
        // Body first: ImGui's default font is the first one added
        for (const Spec s : {Spec{Font::Body, 16.f, false}, {Font::Small, 13.f, false}, {Font::Caps, 12.f, true}, {Font::Strong, 16.f, true},
                             {Font::H2, 20.f, true}, {Font::H1, 30.f, true}, {Font::Hero, 46.f, true}})
        {
            ImFont *f = io.Fonts->AddFontFromFileTTF((s.heavy && !bold.empty() ? bold : regular).c_str(), s.size * scale * density, nullptr, ranges);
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
        // restrained geometry: small radii, no frame borders, thin separators
        s.WindowRounding = 6.f;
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
        const ImVec4 hover = rgb(0x343B3E), active = rgb(0x3E4549);
        c[ImGuiCol_Text] = kText;
        c[ImGuiCol_TextDisabled] = kText3;
        c[ImGuiCol_WindowBg] = kBg;
        c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_PopupBg] = rgb(0x1D2125, 0.98f);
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
        c[ImGuiCol_ScrollbarGrabHovered] = rgb(0x3A4144);
        c[ImGuiCol_ScrollbarGrabActive] = rgb(0xC49A62, 0.7f);
        c[ImGuiCol_CheckMark] = kAmber;
        c[ImGuiCol_SliderGrab] = rgb(0xC49A62, 0.8f);
        c[ImGuiCol_SliderGrabActive] = kAmber;
        c[ImGuiCol_Button] = kRaised;
        c[ImGuiCol_ButtonHovered] = hover;
        c[ImGuiCol_ButtonActive] = active;
        c[ImGuiCol_Header] = rgb(0xC49A62, 0.16f);
        c[ImGuiCol_HeaderHovered] = rgb(0xC49A62, 0.24f);
        c[ImGuiCol_HeaderActive] = rgb(0xC49A62, 0.34f);
        c[ImGuiCol_Separator] = kBorder;
        c[ImGuiCol_SeparatorHovered] = rgb(0xC49A62, 0.6f);
        c[ImGuiCol_SeparatorActive] = kAmber;
        c[ImGuiCol_ResizeGrip] = rgb(0xC49A62, 0.12f);
        c[ImGuiCol_ResizeGripHovered] = rgb(0xC49A62, 0.45f);
        c[ImGuiCol_ResizeGripActive] = rgb(0xC49A62, 0.8f);
        c[ImGuiCol_Tab] = kPanel;
        c[ImGuiCol_TabHovered] = kRaised;
        c[ImGuiCol_TabSelected] = kRaised;
        c[ImGuiCol_TabSelectedOverline] = kAmber;
        c[ImGuiCol_TabDimmed] = kPanel;
        c[ImGuiCol_TabDimmedSelected] = kRaised;
        c[ImGuiCol_TabDimmedSelectedOverline] = rgb(0xC49A62, 0.5f);
        c[ImGuiCol_PlotLines] = kSilver;
        c[ImGuiCol_PlotLinesHovered] = kAmber;
        c[ImGuiCol_PlotHistogram] = kAmber;
        c[ImGuiCol_PlotHistogramHovered] = rgb(0xD4AE7A);
        c[ImGuiCol_TableHeaderBg] = kPanel;
        c[ImGuiCol_TableBorderStrong] = kBorder;
        c[ImGuiCol_TableBorderLight] = rgb(0x2A2F32);
        c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.02f);
        c[ImGuiCol_TextLink] = kAmber;
        c[ImGuiCol_TextSelectedBg] = rgb(0xC49A62, 0.30f);
        c[ImGuiCol_DragDropTarget] = kAmber;
        c[ImGuiCol_NavCursor] = rgb(0xC49A62, 0.8f);
        c[ImGuiCol_NavWindowingHighlight] = rgb(0xC49A62, 0.7f);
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

    std::string upper(const std::string &utf8)
    {
        std::string out;
        out.reserve(utf8.size());
        const char *s = utf8.data(), *end = s + utf8.size();
        unsigned cp;
        while (next_cp(s, end, cp))
        {
            if (cp >= 'a' && cp <= 'z')
                cp -= 32;
            else if (cp >= 0x430 && cp <= 0x44F) // а..я
                cp -= 0x20;
            else if (cp >= 0x450 && cp <= 0x45F) // ѐ..џ: ё, є, і, ї, ў...
                cp -= 0x50;
            else if (cp == 0x491) // ґ
                cp = 0x490;
            put_cp(out, cp);
        }
        return out;
    }

    ImVec2 caps_size(const char *text)
    {
        ImFont *f = font(Font::Caps);
        const std::string u = upper(text);
        const char *s = u.data(), *end = s + u.size();
        float w = 0;
        int n = 0;
        while (s < end)
        {
            const char *c = s;
            unsigned cp;
            next_cp(s, end, cp);
            w += f->CalcTextSizeA(f->FontSize * f->Scale, FLT_MAX, 0.f, c, s).x;
            ++n;
        }
        return ImVec2(w + tracking() * float(std::max(0, n - 1)), f->FontSize * f->Scale);
    }

    void caps(const char *text, const ImVec4 &color)
    {
        ImFont *f = font(Font::Caps);
        const std::string u = upper(text);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImU32 col = u32(color);
        const char *s = u.data(), *end = s + u.size();
        float x = at.x;
        while (s < end)
        {
            const char *c = s;
            unsigned cp;
            next_cp(s, end, cp);
            dl->AddText(f, f->FontSize * f->Scale, ImVec2(x, at.y), col, c, s);
            x += f->CalcTextSizeA(f->FontSize * f->Scale, FLT_MAX, 0.f, c, s).x + tracking();
        }
        ImGui::Dummy(ImVec2(std::max(0.f, x - at.x - tracking()), f->FontSize * f->Scale));
    }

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

    bool button(const char *label, Kind kind, ImVec2 size, const char *tip)
    {
        ImFont *f = font(kind == Kind::Ghost ? Font::Body : Font::Strong);
        const char *end = label_end(label);
        const ImVec2 ts = f->CalcTextSizeA(f->FontSize * f->Scale, FLT_MAX, 0.f, label, end);
        if (size.x <= 0)
            size.x = ts.x + px(kind == Kind::Ghost ? 8.f : 36.f);
        if (size.y <= 0)
            size.y = std::max(ts.y + px(16.f), px(36.f));
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const bool pressed = ImGui::InvisibleButton(label, size);
        const bool held = ImGui::IsItemActive();
        const float h = anim(ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f, 18.f);
        const ImVec2 off(0, held ? px(1.f) : 0.f);
        const ImVec2 a(p0.x + off.x, p0.y + off.y), b(p0.x + size.x + off.x, p0.y + size.y + off.y);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const float r = px(kRadius);
        ImVec4 text = kText;
        switch (kind)
        {
        case Kind::Primary:
            dl->AddRectFilled(a, b, u32(held ? rgb(0xA9824F) : mix(kAmber, rgb(0xD6B07C), h)), r);
            text = rgb(0x15171A);
            break;
        case Kind::Secondary:
            dl->AddRectFilled(a, b, u32(held ? rgb(0x3E4549) : mix(kRaised, rgb(0x343B3E), h)), r);
            dl->AddRect(a, b, u32(mix(kBorder, rgb(0x4A5154), h)), r);
            break;
        case Kind::Ghost:
            text = mix(kText2, kAmber, h);
            break;
        case Kind::Danger:
            dl->AddRectFilled(a, b, u32(kCopper, 0.08f + 0.14f * h), r);
            dl->AddRect(a, b, u32(kCopper, 0.55f + 0.45f * h), r);
            text = mix(kCopper, rgb(0xD08A63), h);
            break;
        }
        dl->AddText(f, f->FontSize * f->Scale, ImVec2(a.x + (size.x - ts.x) / 2, a.y + (size.y - ts.y) / 2), u32(text), label, end);
        if (tip)
            tooltip(tip);
        return pressed;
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
        ImGui::PushStyleColor(ImGuiCol_Border, rgb(0x2C3235));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(kPad), px(kPad - 2.f)));
        const bool open = ImGui::BeginChild(id, ImVec2(width, height),
                                            ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding | (height > 0 ? 0 : ImGuiChildFlags_AutoResizeY),
                                            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
        if (title)
        {
            caps(title);
            ImGui::Dummy(ImVec2(0, px(2.f)));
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
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float r = px(3.5f), lh = ImGui::GetTextLineHeight();
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(at.x + r, at.y + lh / 2), r, u32(dot));
        ImGui::SetCursorScreenPos(ImVec2(at.x + r * 2 + px(10.f), at.y));
        field(label, value, label_width, kText, tip);
    }

    void badge(const char *text, const ImVec4 &color)
    {
        const ImVec2 ts = caps_size(text), pad(px(7.f), px(3.f));
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float y = at.y + (ImGui::GetTextLineHeight() - ts.y - pad.y * 2) / 2;
        const ImVec2 a(at.x, y), b(at.x + ts.x + pad.x * 2, y + ts.y + pad.y * 2);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(a, b, u32(color, 0.12f), px(3.f));
        dl->AddRect(a, b, u32(color, 0.45f), px(3.f));
        ImGui::SetCursorScreenPos(ImVec2(a.x + pad.x, a.y + pad.y));
        caps(text, color);
        ImGui::SetCursorScreenPos(at);
        ImGui::Dummy(ImVec2(b.x - a.x, ImGui::GetTextLineHeight()));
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
        const float h = height > 0 ? height : (overlay ? px(24.f) : px(6.f));
        const float w = ImGui::GetContentRegionAvail().x;
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const float r = std::min(px(kRadius), h / 2);
        dl->AddRectFilled(a, b, u32(kRaised), r);
        if (fraction >= 0)
        {
            const float f = std::clamp(fraction, 0.f, 1.f);
            if (f > 0)
                dl->AddRectFilled(a, ImVec2(a.x + std::max(w * f, r * 2), b.y), u32(kAmber, overlay ? 0.55f : 1.f), r);
        }
        else // indeterminate: a segment sweeping across
        {
            const float t = float(std::fmod(ImGui::GetTime() * 0.7, 1.0));
            const float seg = w * 0.28f, x = a.x - seg + (w + seg) * t;
            dl->PushClipRect(a, b, true);
            dl->AddRectFilled(ImVec2(std::max(x, a.x), a.y), ImVec2(std::min(x + seg, b.x), b.y), u32(kAmber, overlay ? 0.55f : 1.f), r);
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
        ImGui::GetWindowDrawList()->AddLine(a, ImVec2(a.x + ImGui::GetContentRegionAvail().x, a.y), u32(rgb(0x2C3235)), 1.f);
        ImGui::Dummy(ImVec2(0, px(6.f)));
    }

    void icon(ImDrawList *dl, Icon icon, ImVec2 c, float s, ImU32 col)
    {
        const float t = std::max(1.2f, s * 0.085f), h = s / 2;
        auto P = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };
        switch (icon)
        {
        case Icon::Dashboard: // four tiles
            for (float y : {-0.82f, 0.12f})
                for (float x : {-0.82f, 0.12f})
                    dl->AddRect(P(x, y), P(x + 0.7f, y + 0.7f), col, s * 0.06f, 0, t);
            break;
        case Icon::Game: // a sight: ring, ticks, a centre dot
        {
            // symmetric only on the pixel grid: the centre on a pixel's centre, whole-pixel strokes, and the
            // ticks as paths (AddLine shifts its ends by half a pixel, AddCircle does not)
            const ImVec2 m(std::floor(c.x) + 0.5f, std::floor(c.y) + 0.5f);
            const float w = std::max(1.f, std::round(t)), r = std::round(h * 0.58f), in = std::round(h * 0.32f) + 0.5f;
            const float out = std::round(h) + 0.5f;
            dl->AddCircle(m, r, col, 32, w);
            for (const ImVec2 d : {ImVec2(0, -1), ImVec2(0, 1), ImVec2(-1, 0), ImVec2(1, 0)})
            {
                dl->PathLineTo(ImVec2(m.x + d.x * in, m.y + d.y * in));
                dl->PathLineTo(ImVec2(m.x + d.x * out, m.y + d.y * out));
                dl->PathStroke(col, 0, w);
            }
            const float dot = w * 1.5f; // an odd number of pixels around the centre pixel
            dl->AddRectFilled(ImVec2(m.x - dot, m.y - dot), ImVec2(m.x + dot, m.y + dot), col);
            break;
        }
        case Icon::Mods: // stacked layers: a diamond and two edges under it
        {
            const ImVec2 top[4] = {P(-0.9f, -0.35f), P(0, -0.8f), P(0.9f, -0.35f), P(0, 0.1f)};
            dl->AddPolyline(top, 4, col, ImDrawFlags_Closed, t);
            for (float y : {0.1f, 0.45f})
            {
                const ImVec2 edge[3] = {P(-0.9f, y), P(0, y + 0.45f), P(0.9f, y)};
                dl->AddPolyline(edge, 3, col, 0, t);
            }
            break;
        }
        case Icon::Updates: // an arrow into a tray
        {
            dl->AddLine(P(0, -0.95f), P(0, 0.35f), col, t);
            const ImVec2 head[3] = {P(-0.45f, -0.05f), P(0, 0.4f), P(0.45f, -0.05f)};
            dl->AddPolyline(head, 3, col, 0, t);
            const ImVec2 tray[4] = {P(-0.9f, 0.3f), P(-0.9f, 0.9f), P(0.9f, 0.9f), P(0.9f, 0.3f)};
            dl->AddPolyline(tray, 4, col, 0, t);
            break;
        }
        case Icon::About:
        case Icon::Info:
            dl->AddCircle(c, h * 0.92f, col, 28, t);
            dl->AddCircleFilled(P(0, -0.42f), t * 0.95f, col);
            dl->AddLine(P(0, -0.12f), P(0, 0.5f), col, t * 1.1f);
            break;
        case Icon::Folder:
        {
            const ImVec2 q[6] = {P(-0.95f, -0.6f), P(-0.3f, -0.6f), P(-0.1f, -0.35f), P(0.95f, -0.35f), P(0.95f, 0.75f), P(-0.95f, 0.75f)};
            dl->AddPolyline(q, 6, col, ImDrawFlags_Closed, t);
            break;
        }
        case Icon::Play:
            dl->AddTriangleFilled(P(-0.55f, -0.8f), P(0.85f, 0), P(-0.55f, 0.8f), col);
            break;
        case Icon::Check:
        {
            const ImVec2 q[3] = {P(-0.75f, 0.05f), P(-0.2f, 0.6f), P(0.8f, -0.55f)};
            dl->AddPolyline(q, 3, col, 0, t * 1.2f);
            break;
        }
        case Icon::Warn:
        {
            const ImVec2 q[3] = {P(0, -0.95f), P(0.95f, 0.8f), P(-0.95f, 0.8f)};
            dl->AddPolyline(q, 3, col, ImDrawFlags_Closed, t);
            dl->AddLine(P(0, -0.35f), P(0, 0.25f), col, t);
            dl->AddCircleFilled(P(0, 0.52f), t * 0.9f, col);
            break;
        }
        case Icon::Gear:
            dl->AddCircle(c, h * 0.42f, col, 20, t);
            for (int i = 0; i < 8; ++i)
            {
                const float a = float(i) * 3.14159265f / 4.f;
                dl->AddLine(P(std::cos(a) * 0.62f, std::sin(a) * 0.62f), P(std::cos(a) * 0.95f, std::sin(a) * 0.95f), col, t * 1.3f);
            }
            break;
        }
    }

    bool nav_item(const char *id, Icon ic, const char *label, bool active, bool dot, const ImVec4 &dot_color)
    {
        const ImVec2 pos = ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x, px(42.f));
        const bool pressed = ImGui::InvisibleButton(id, size);
        const float h = anim(ImGui::GetItemID(), ImGui::IsItemHovered() || active ? 1.f : 0.f, 16.f);
        const float on = anim(ImGui::GetItemID() + 1, active ? 1.f : 0.f, 16.f);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImVec2 end(pos.x + size.x, pos.y + size.y);
        if (h > 0.01f)
            dl->AddRectFilled(ImVec2(pos.x + px(10.f), pos.y), ImVec2(end.x - px(10.f), end.y), u32(active ? kAmber : kText, active ? 0.09f : 0.04f * h), px(kRadius));
        if (on > 0.01f) // the active page's bar, growing from the middle
        {
            const float bh = size.y * 0.5f * on;
            dl->AddRectFilled(ImVec2(pos.x, pos.y + size.y / 2 - bh / 2), ImVec2(pos.x + px(3.f), pos.y + size.y / 2 + bh / 2), u32(kAmber), px(1.5f));
        }
        const ImVec4 fg = active ? kAmber : mix(kText2, kText, h);
        icon(dl, ic, ImVec2(pos.x + px(36.f), pos.y + size.y / 2), px(17.f), u32(fg));
        const ImVec2 ts = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + px(58.f), pos.y + (size.y - ts.y) / 2), u32(active ? kText : mix(kText2, kText, h)), label);
        if (dot)
            dl->AddCircleFilled(ImVec2(end.x - px(28.f), pos.y + size.y / 2), px(3.5f), u32(dot_color));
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
            const ImVec4 tone = t.tone == Tone::Success ? kAmber : t.tone == Tone::Warn ? kCopper : t.tone == Tone::Error ? kError : kSilver;
            const Icon ic = t.tone == Tone::Success ? Icon::Check : t.tone == Tone::Info ? Icon::Info : Icon::Warn;
            ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - w - px(18.f) + (1.f - a) * px(24.f), y));
            ImGui::SetNextWindowSize(ImVec2(w, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, a);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(44.f), px(12.f)));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(kRadius));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x22272B));
            ImGui::PushStyleColor(ImGuiCol_Border, rgb(0x383E40));
            char name[32];
            snprintf(name, sizeof name, "##toast%u", g_toast_ids[i]);
            ImGui::Begin(name, nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
            const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
            ImDrawList *dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(wp, ImVec2(wp.x + px(3.f), wp.y + ws.y), u32(tone), px(kRadius), ImDrawFlags_RoundCornersLeft);
            icon(dl, ic, ImVec2(wp.x + px(22.f), wp.y + px(12.f) + ImGui::GetTextLineHeight() / 2), px(15.f), u32(tone));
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
