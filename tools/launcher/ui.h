// The launcher's design system: colour tokens, fonts, ImGui style and the components every page is made
// of (buttons, cards, captions, status rows, icons, notifications, transitions). Dear ImGui only.
#pragma once
#include "imgui.h"

#include <string>

namespace launcher::ui
{
    // ---- tokens ----
    constexpr ImVec4 rgb(unsigned hex, float alpha = 1.f)
    {
        return ImVec4(float(hex >> 16 & 255) / 255.f, float(hex >> 8 & 255) / 255.f, float(hex & 255) / 255.f, alpha);
    }
    inline constexpr ImVec4 kBg = rgb(0x101214);      // the window
    inline constexpr ImVec4 kBg2 = rgb(0x171A1D);     // the navigation column, wells
    inline constexpr ImVec4 kPanel = rgb(0x1D2125);   // cards
    inline constexpr ImVec4 kRaised = rgb(0x292F32);  // buttons, fields, raised parts of cards
    inline constexpr ImVec4 kAmber = rgb(0xC49A62);   // the accent: primary actions, the active page, selections
    inline constexpr ImVec4 kCopper = rgb(0xB8734E);  // warnings, secondary accents (sparingly)
    inline constexpr ImVec4 kSilver = rgb(0xA9A29A);  // neutral technical values
    inline constexpr ImVec4 kText = rgb(0xE5E7E4);
    inline constexpr ImVec4 kText2 = rgb(0x92999A);   // secondary text
    inline constexpr ImVec4 kText3 = rgb(0x68716A);   // inactive text, captions
    inline constexpr ImVec4 kBorder = rgb(0x383E40);
    inline constexpr ImVec4 kError = rgb(0xC8614F);   // failures (a redder copper)
    ImU32 u32(const ImVec4 &c, float alpha_mul = 1.f);
    ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t);

    // spacing scale (logical pixels, multiplied by the display scale)
    inline constexpr float kGap = 16.f, kPad = 20.f, kRadius = 4.f;

    // ---- fonts and style ----
    enum class Font
    {
        Body,   // 16, regular
        Small,  // 13, regular
        Caps,   // 12, bold: captions in capitals
        Strong, // 16, bold: buttons, values
        H2,     // 20, bold: card titles
        H1,     // 30, bold: page titles
        Hero,   // 46, bold: the dashboard's name
        Count
    };
    // `bold` may equal `regular` when the system has no bold face
    // `scale`: the UI's size in window coordinates (1 = 100 %); `density`: pixels per window coordinate
    // (SDL_GetWindowPixelDensity: 2 on a 200 % Wayland output). Glyphs are rasterized at scale * density
    // so text stays sharp on a high-density window. Clears fonts loaded before (a scale change).
    bool load_fonts(const std::string &regular, const std::string &bold, float scale, float density = 1.f);
    ImFont *font(Font f);
    float scale();
    void apply_style();

    // ---- animation ----
    // eases a value stored per id towards `target` (exponential, frame-rate independent)
    float anim(ImGuiID id, float target, float speed = 14.f);
    // page transitions: call begin when a page is drawn, with its index; end after it
    void page_begin(int page);
    void page_end();

    // ---- components ----
    std::string upper(const std::string &utf8); // Latin and Cyrillic letters
    // a caption in small bold capitals with letter spacing
    void caps(const char *text, const ImVec4 &color = kText3);
    ImVec2 caps_size(const char *text);
    // the page's title, an optional line under it, and the space after
    void page_header(const char *title, const char *subtitle = nullptr);

    enum class Kind
    {
        Primary,   // amber, one per screen
        Secondary, // raised panel colour
        Ghost,     // text only, for tertiary actions
        Danger     // copper outline
    };
    // size 0 = fit the label; tip = a tooltip on hover
    bool button(const char *label, Kind kind = Kind::Secondary, ImVec2 size = ImVec2(0, 0), const char *tip = nullptr);
    void tooltip(const char *text); // for the last item, after a short delay

    // a card: a panel with an optional caption; height 0 grows with the content
    bool card_begin(const char *id, float width, float height = 0.f, const char *title = nullptr);
    void card_end();
    // a label and its value on one line, the value starting `label_width` after the content's left edge
    void field(const char *label, const std::string &value, float label_width, const ImVec4 &value_color = kText, const char *tip = nullptr);
    // a status line: a coloured dot, the label and the value
    void status(const char *label, const std::string &value, const ImVec4 &dot, float label_width, const char *tip = nullptr);
    void badge(const char *text, const ImVec4 &color);
    void spinner(float radius, const ImVec4 &color = kAmber);
    // fraction < 0: indeterminate; overlay text may be null
    void progress(float fraction, const char *overlay = nullptr, float height = 0.f);
    void separator();

    enum class Icon
    {
        Dashboard,
        Game,
        Mods,
        Updates,
        About,
        Folder,
        Play,
        Check,
        Warn,
        Info,
        Gear
    };
    void icon(ImDrawList *dl, Icon icon, ImVec2 center, float size, ImU32 color);
    // a navigation entry: the full width of the column
    bool nav_item(const char *id, Icon icon, const char *label, bool active, bool dot, const ImVec4 &dot_color = kAmber);

    // ---- notifications ----
    enum class Tone
    {
        Info,
        Success,
        Warn,
        Error
    };
    void toast(Tone tone, const std::string &text);
    void draw_toasts(); // once per frame, after the pages
} // namespace launcher::ui
