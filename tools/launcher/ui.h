// The launcher's design system: colour tokens, fonts, ImGui style and the components every page is made
// of (buttons, cards, captions, status rows, icons, notifications, transitions). Dear ImGui only.
#pragma once
#include "imgui.h"

#include <initializer_list>
#include <string>

namespace launcher::ui
{
    // ---- tokens ----
    constexpr ImVec4 rgb(unsigned hex, float alpha = 1.f)
    {
        return ImVec4(float(hex >> 16 & 255) / 255.f, float(hex >> 8 & 255) / 255.f, float(hex & 255) / 255.f, alpha);
    }
    // from the logo: soot, steel and copper; green, yellow and red only say how something is
    inline constexpr ImVec4 kBg = rgb(0x111112);      // the window
    inline constexpr ImVec4 kBg2 = rgb(0x0B0B0C);     // the navigation column, wells
    inline constexpr ImVec4 kPanel = rgb(0x1B1B1D);   // cards
    inline constexpr ImVec4 kRaised = rgb(0x2A2A2D);  // buttons, fields, raised parts of cards
    inline constexpr ImVec4 kHover = rgb(0x363639);
    inline constexpr ImVec4 kAccent = rgb(0xDB8B45);  // copper: primary actions, the active page, selections
    inline constexpr ImVec4 kOk = rgb(0x86B36F);
    inline constexpr ImVec4 kWarn = rgb(0xE2B24C);
    inline constexpr ImVec4 kError = rgb(0xE0675A);
    inline constexpr ImVec4 kSilver = rgb(0xBDB8B1);  // neutral technical values
    inline constexpr ImVec4 kText = rgb(0xEEECE8);
    inline constexpr ImVec4 kText2 = rgb(0xAAA7A2);   // secondary text
    inline constexpr ImVec4 kText3 = rgb(0x85827D);   // hints
    inline constexpr ImVec4 kBorder = rgb(0x343437);
    ImU32 u32(const ImVec4 &c, float alpha_mul = 1.f);
    ImVec4 mix(const ImVec4 &a, const ImVec4 &b, float t);

    // spacing scale (logical pixels, multiplied by the display scale)
    inline constexpr float kGap = 16.f, kPad = 22.f, kRadius = 6.f;

    // ---- fonts and style ----
    enum class Font
    {
        Body,   // 15, regular (sizes of the letters' em; a line is 1.2 of it)
        Small,  // 13, regular
        Strong, // 15, semibold: buttons, values
        H2,     // 19, title face: card titles
        H1,     // 30, title face: page titles
        Hero,   // 50, title face: the home page's title
        Icons,
        IconsLarge,
        Count
    };
    // The fonts are built in (assets/). `scale`: the UI's size in window coordinates (1 = 100 %); `density`: pixels per
    // window coordinate (SDL_GetWindowPixelDensity: 2 on a 200 % Wayland output). Glyphs are rasterized at
    // scale * density so text stays sharp on a high-density window. Clears fonts loaded before (a scale change).
    bool load_fonts(float scale, float density = 1.f);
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
    // the page's title, an optional line under it, and the space after
    void page_header(const char *title, const char *subtitle = nullptr);

    enum class Icon
    {
        None,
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
        Gear,
        Refresh,
        Add,
        Trash,
        Search,
        More,
        Up,
        Down,
        Cross,
        Fold,
        Unfold,
        Link,
        Bug
    };
    enum class Kind
    {
        Primary,   // copper with two cut corners, one per screen
        Secondary, // raised panel colour
        Ghost,     // text only, for tertiary actions
        Danger     // red outline
    };
    // size 0 = fit the label; tip = a tooltip on hover; a label that begins with ## shows the icon alone
    bool button(const char *label, Kind kind = Kind::Secondary, ImVec2 size = ImVec2(0, 0), const char *tip = nullptr, Icon icon = Icon::None);
    // places the next button beside the last one, or below it when the row has no room for it
    void beside(const char *label, Icon icon = Icon::None);
    // one of a few choices side by side; true when `value` changed
    bool segmented(const char *id, int &value, std::initializer_list<const char *> labels, float height);
    void tooltip(const char *text); // for the last item, after a short delay

    // a card: a panel with an optional title; height 0 grows with the content
    bool card_begin(const char *id, float width, float height = 0.f, const char *title = nullptr);
    void card_end();
    // a label and its value on one line, the value starting `label_width` after the content's left edge
    void field(const char *label, const std::string &value, float label_width, const ImVec4 &value_color = kText, const char *tip = nullptr);
    // a field whose value is a state: a coloured dot before the value
    void status(const char *label, const std::string &value, const ImVec4 &dot, float label_width, const char *tip = nullptr);
    void badge(const char *text, const ImVec4 &color);
    void spinner(float radius, const ImVec4 &color = kAccent);
    // fraction < 0: indeterminate; overlay text may be null
    void progress(float fraction, const char *overlay = nullptr, float height = 0.f);
    void separator();

    void icon(ImDrawList *dl, Icon icon, ImVec2 center, float size, ImU32 color);
    // a navigation entry: the full width of the column
    bool nav_item(const char *id, Icon icon, const char *label, bool active, bool dot, const ImVec4 &dot_color = kAccent);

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
