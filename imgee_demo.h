// ============================================================================
// ImGee: Opt-In Interactive Showcase Window (imgee_demo.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg) and the Rogers
// License: BSD 3-Clause (see LICENSE)
//
// Optional, 100% self-contained single-header interactive playground mirroring
// stock ImGui::ShowDemoWindow(bool* p_open). Not included by imgee.h unless
// explicitly requested (#include "imgee_demo.h" or #define IMGEE_INCLUDE_DEMO
// before #include "imgee.h") -- zero compile-time or binary cost otherwise.
//
// Entry Points:
//   ImGui::ShowImGeeDemoWindow(bool* p_open = nullptr);  // Own top-level window
//   ImGui::ShowImGeeDemoContent(const char* str_id = "##ImGeeDemo"); // Embedded
//
// Zero X-Plane / ImgWindow dependencies -- compiles standalone against pure
// upstream ImGui (v1.84+ through v1.92+) and honors all IMGEE_DISABLE_*
// feature toggles cleanly.
// ============================================================================

#pragma once

#ifndef IMGEE_DEMO_H
#define IMGEE_DEMO_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#ifndef IMGEE_H
#include "imgee.h"
#endif

#ifndef IMGUI_CONTRIB_INTERNAL_INCLUDED
  #if defined(__has_include)
    #if __has_include("imgui_internal.h")
      #include "imgui_internal.h"
      #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
    #endif
  #endif
#endif
#if !defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) && (defined(IMGUI_WINDOW_HARD_MIN_SIZE) || defined(IMGUI_INTERNAL_H))
  #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif
#if defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) || defined(IMGUI_INTERNAL_H) || defined(IMGUI_WINDOW_HARD_MIN_SIZE)
  #define IMGEE_DEMO_HAS_IMGUI_INTERNAL 1
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace ImGeeDemoDetail {

inline bool IsApplePlatform() {
#if defined(__APPLE__)
    return true;
#elif defined(__EMSCRIPTEN__)
    static const bool s_IsMacBrowser = (EM_ASM_INT({
        var nav = (typeof navigator !== "undefined") ? ((navigator.platform || "") + " " + (navigator.userAgent || "")) : "";
        return /Mac|iPhone|iPad/i.test(nav) ? 1 : 0;
    }) != 0);
    return s_IsMacBrowser;
#else
    return false;
#endif
}

inline const char* KeyFineName()   { return IsApplePlatform() ? "Opt" : "Shift"; }
inline const char* KeyCoarseName() { return IsApplePlatform() ? "Cmd" : "Ctrl"; }

struct DemoContextKey {
    ImGuiContext* ctx = nullptr;
    ImGuiID       id  = 0;
    bool operator<(const DemoContextKey& rhs) const {
        return (ctx != rhs.ctx) ? (ctx < rhs.ctx) : (id < rhs.id);
    }
};

inline bool BeginChildCompat(const char* str_id, const ImVec2& size, bool border, ImGuiWindowFlags flags = 0) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19100)
    return ImGui::BeginChild(str_id, size, border ? ImGuiChildFlags_Borders : ImGuiChildFlags_None, flags);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    return ImGui::BeginChild(str_id, size, border ? ImGuiChildFlags_Border : ImGuiChildFlags_None, flags);
#else
    return ImGui::BeginChild(str_id, size, border, flags);
#endif
}

inline void SetWindowFontScaleCompat(float scale) {
#if defined(IMGEE_INTERNAL_COMPAT_DEFINED)
    ImGui::ImGeeCompat::SetWindowFontScale(scale);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200) && defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS) && defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window) {
        window->FontWindowScale = scale;
        ImGui::UpdateCurrentFontSize(0.0f);
    }
#else
    ImGui::SetWindowFontScale(scale);
#endif
}

inline float ClampShowcaseZoom(float z) {
    if (z < 0.75f) z = 0.75f;
    if (z > 2.00f) z = 2.00f;
    return std::round(z * 20.0f) / 20.0f; // Exact 5% steps
}

inline int& GetForcedTabIndex() {
    static int s_ForcedTab = -1;
    return s_ForcedTab;
}

inline int& GetPendingTabIndex() {
    static int s_PendingTab = -1;
    return s_PendingTab;
}

inline int& GetPendingThemeIndex() {
    static int s_PendingTheme = -1;
    return s_PendingTheme;
}

inline float& GetPendingZoomValue() {
    static float s_PendingZoom = -1.0f;
    return s_PendingZoom;
}

inline bool& GetPendingZoomToggleReset() {
    static bool s_PendingToggleReset = false;
    return s_PendingToggleReset;
}

inline float& GetLastActiveDemoZoom() {
    static float s_LastZoom = 1.0f;
    return s_LastZoom;
}

inline const char* DefaultMarkdownPlaygroundText() {
    return
        "# ImGee Markdown & GFM Table Playground\n\n"
        "Edit this Markdown live to test **bold**, *italic*, `inline code`, "
        "<badge=success>LIVE</badge> <pill=info>v" IMGEE_VERSION "</pill> <key>Enter</key>, "
        "and procedural icons like :plane: and :gear:.\n\n"
        "> [!TIP]\n"
        "> Hover any table header or resize border below to see `v1.3.0` delayed "
        "table tooltip overrides (`tooltips=headers-only`, `grip-tooltip`, and `\\n` escapes).\n\n"
        "| Waypoint | Altitude | Speed | Status |\n"
        "| :--- | ---: | ---: | :---: |\n"
        "| **KLAX** | FL180 | 280 kt | <badge=success>ACTIVE</badge> |\n"
        "| **KSFO** | FL240 | 310 kt | <badge=info>NEXT</badge> |\n"
        "| **KSEA** | FL320 | 340 kt | <badge=warning>PLAN</badge> |\n"
        "<!-- table-preset: width=500 tip0=\"**Waypoint**\\nICAO fix identifier\" tip1=\"**Target Altitude**\\nFeet MSL or Flight Level\" tip3=off grip-tooltip=\"Drag to resize table width\\nDouble-click to toggle baseline\" -->\n\n"
        "```cpp\n"
        "// One-line interactive ImGee showcase:\n"
        "#include \"imgee_demo.h\"\n"
        "ImGui::ShowImGeeDemoWindow(&show_demo);\n"
        "```\n";
}

inline const char* DefaultDocViewerManualText() {
    return
        "# ImGee Quick Reference Manual\n\n"
        "Welcome to the embedded **DocumentViewer** showcase! Try **Zoom** (`50%..250%`), "
        "jump between sections via **Section:**, click the magnifying glass "
        "for live **Find in Doc**, or follow an internal link like [Jump to UX Tenets](#ux-tenets).\n\n"
        "> [!NOTE]\n"
        "> Both header rows, the collapsible Find bar, and the footer stay crisp at `1.0x` "
        "while prose, code blocks, callouts, and tables zoom smoothly inside `BeginZoomedViewport`.\n\n"
        "## Live Search & Navigation\n\n"
        "In-document live search (`v1.2.0`) highlights matches cleanly behind text glyphs across "
        "headings, prose, GFM tables, fenced code blocks, and inline `<color=cyan>StyledText</color>` runs.\n\n"
        "* Press **Enter** / **Shift+Enter** to step continuously through matches.\n"
        "* Roll the mouse wheel **down** over `[ 1 / N ]` or the up/down carets to advance forward.\n"
        "* Press **Esc** or click outside to release input focus cleanly back to your host app.\n\n"
        "## Hover-Latching Menu Strips\n\n"
        "`BeginMenuStrip` / `BeginStripMenu` (`v1.3.0`) provides classic `Begin`/`End` scope "
        "APIs with zero C++ callbacks, `(ImGuiContext*, ImGuiID)` isolation, and frame-exact "
        "hover-switching across sibling menu triggers.\n\n"
        "```cpp\n"
        "if (ImGui::BeginMenuStrip(\"##Bar\")) {\n"
        "    if (ImGui::BeginStripMenu(\"View\", \"Switch perspective\")) {\n"
        "        ImGui::MenuItemLink(\"Cockpit\");\n"
        "        ImGui::EndStripMenu();\n"
        "    }\n"
        "    ImGui::EndMenuStrip();\n"
        "}\n"
        "```\n\n"
        "## UX Tenets\n\n"
        "ImGee enforces six human-factors tenets across every widget and extension:\n\n"
        "1. **Active Cursors:** Never leave interactive controls on an inert OS `Arrow`.\n"
        "2. **Natural List Order:** Wheel **down** always advances forward (`+1`).\n"
        "3. **Lens UI Focus Latching:** Wheel stepping inside open pulldowns latches tooltips to `*current_item` with `> 6px` hysteresis.\n"
        "4. **Clamping vs. Wrapping:** Quantitative scalars clamp; categorical presets wrap.\n"
        "5. **Scroll Pass-Through:** Closed inline dropdowns never hijack parent scrolling.\n"
        "6. **Timed Tooltips:** Stationary, dwell-delayed tooltips with strictly silent fallback when `TimedTooltip` is omitted.\n";
}

inline bool ColorApproxEqual(const ImVec4& a, const ImVec4& b, float tol = 0.03f) {
    return std::fabs(a.x - b.x) <= tol &&
           std::fabs(a.y - b.y) <= tol &&
           std::fabs(a.z - b.z) <= tol;
}

inline int DetectHostThemeIndex(const ImGuiStyle& host) {
    auto matches = [&](const ImGuiStyle& ref) -> bool {
        return ColorApproxEqual(host.Colors[ImGuiCol_WindowBg], ref.Colors[ImGuiCol_WindowBg]) &&
               ColorApproxEqual(host.Colors[ImGuiCol_Header],   ref.Colors[ImGuiCol_Header]) &&
               ColorApproxEqual(host.Colors[ImGuiCol_Button],   ref.Colors[ImGuiCol_Button]);
    };

    ImGuiStyle probe;
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
    ImGui::StyleColorsCharcoal(&probe);
    if (matches(probe)) return 0;

    ImGui::StyleColorsRusty(&probe);
    if (matches(probe)) return 1;
#endif
    ImGui::StyleColorsDark(&probe);
    if (matches(probe)) return 2;

    ImGui::StyleColorsClassic(&probe);
    if (matches(probe)) return 3;

#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
    ImGui::StyleColorsPaperLight(&probe);
    if (matches(probe)) return 4;
#else
    ImGui::StyleColorsLight(&probe);
    if (matches(probe)) return 4;
#endif
    return -1; // Custom host style ("Host Style")
}

inline const char* GetThemeDisplayName(int theme_index) {
    switch (theme_index) {
        case 0: return "Charcoal";
        case 1: return "Rusty";
        case 2: return "ImGui Dark";
        case 3: return "ImGui Classic";
        case 4:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            return "Paper Light";
#else
            return "ImGui Light";
#endif
        default: return "Host Style";
    }
}

struct ImGeeDemoState {
    int        last_frame_seen         = -1;
    bool       initialized             = false;
    bool       has_host_style_snapshot = false;
    ImGuiStyle host_style_snapshot;
    int        host_detected_theme     = -1;
    float      base_window_alpha       = 1.0f;
    float      base_child_alpha        = 0.0f;

    // Shared theme, tab & UX settings
    int   theme_index                  = -1; // -1=Host Style, 0=Charcoal, 1=Rusty, 2=Dark, 3=Classic, 4=Paper Light
    int   active_tab                   = 0;
    int   wheel_select_tab             = -1;
    int   last_autodefeat_hint_frame   = -10000;
    int   tooltip_delay_frames         = 18;
    int   tooltip_max_display_frames   = 504;
    int   default_tooltip_delay_frames = 18;
    int   default_tooltip_max_frames   = 504;
    bool  dynamic_cursors              = true;
    std::string last_action_note       = "Ready -- hover controls or switch tabs to explore ImGee.";

    // Tab 2: Sliders & Knobs
    float slider_gamma      = 2.20f;
    float slider_opacity    = 0.72f;
    int   slider_steps      = 12;
    int   combo_preset      = 0;
    bool  toggle_live       = true;
    bool  toggle_hud        = false; // Live Glass / Transparent HUD backdrop toggle (synced with top bar)
    int   segmented_mode    = 1;
    float knob_gain         = 0.72f;
    float knob_trim         = 0.50f;
    float dimmer_panel      = 0.80f;

    // Tab 3: Menus & Links
    int   pulldown_cam       = 0;
    int   strip_anchor_below = 0; // 0 = AboveItem (status bar), 1 = BelowItem (menu bar)
    bool  chk_link_val       = true;
    int   radio_link_val     = 1;
    int   strip_action_cnt   = 0;
    int   link_click_cnt     = 0;
    char  copy_input_buf[128] = {};

    // Tab 4: Tooltips, Badges & Toasts
    bool  timer_running       = true;
    float timer_elapsed       = 2.5f;
    float timer_duration      = 10.0f;
#if defined(IMGUI_TOAST_H) && !defined(IMGEE_DISABLE_TOAST) && !defined(CONTRIB_DISABLE_TOAST)
    ImGui::ToastManager toast_mgr;
    bool                toast_stack_mode   = false;
    bool                toast_use_markdown = true;
    int                 toast_consumed_cnt = 0;
    int                 toast_dismissed_cnt = 0;
    int                 toast_dropped_cnt  = 0;
#endif
#if defined(IMGUI_TICKER_H) && !defined(IMGEE_DISABLE_TICKER) && !defined(CONTRIB_DISABLE_TICKER)
    ImGui::TickerFeed   ticker_feed;
    int                 ticker_mode_idx     = 0; // 0=ChipShift, 1=SmoothSweep, 2=CaptionRoll, 3=VerticalStack
    bool                ticker_show_history = false;
    bool                ticker_show_grip    = false;
    uint32_t            ticker_cat_filter   = 0xFFFFFFFFu;
    int                 ticker_atc_seq      = 0;
    double              ticker_hold_last_t  = -10.0;
#endif
#if defined(IMGUI_CONFIRM_DIALOG_H) && !defined(IMGEE_DISABLE_CONFIRM_DIALOG) && !defined(CONTRIB_DISABLE_CONFIRM_DIALOG) && !defined(IMGEE_DISABLE_WIDGETS)
    ImGui::ConfirmDialogState confirm_simple_state;
    ImGui::ConfirmDialogState confirm_multi_state;
    std::string               confirm_last_result = "None yet";
#endif
#if defined(IMGEE_INFOBOX_DEFINED) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
    int                       infobox_preset_idx  = 1; // 0=StickyNote, 1=InfoNote, 2=IdeInspector
    bool                      infobox_open        = false;
#endif
#if defined(IMGUI_WINDOW_CHROME_H) && !defined(IMGEE_DISABLE_WINDOW_CHROME) && !defined(CONTRIB_DISABLE_WINDOW_CHROME)
    ImGui::WindowChromeState  demo_strip_state;
    int                       demo_dock_edge      = 2; // 1=Left, 2=Right, 3=Top, 4=Bottom
    int                       demo_dock_vis       = 0; // 0=AlwaysShowTab, 1=AutoHideUntilHover
    int                       demo_dock_exp       = 2; // 0=Restore Float, 1=Click Drawer, 2=Hover Peek
    int                       demo_dock_clicks    = 0;
#endif

    // Tab 5: Icons
    char   icon_filter[64]  = {};
    float  icon_size        = 18.0f;
    ImVec4 icon_tint        = ImVec4(0.945f, 0.792f, 0.020f, 1.0f); // Vivid aviation gold (#F1CA05FF)
    bool   icon_use_tint    = false;
    std::string last_icon_copied;

    // Tab 8: Markdown
    char        md_editor_buf[16384]    = {};
    bool        md_show_source          = true;
    float       md_split_ratio          = 0.45f; // Clamped [0.15f .. 0.85f]
    bool        md_word_wrap            = true;
    bool        md_sync_scroll          = true;
    bool        md_last_both_scrollable = false;
    int         md_cached_cursor_pos    = -1;
    int         md_prev_cursor_pos      = -1;
    size_t      md_prev_text_len        = 0;
    ImU32       md_prev_text_hash       = 0;
    bool        md_text_tracking_init   = false;
    int         md_edit_sync_frames     = 0;
    ImGuiID     md_editor_id            = 0;
    ImVec2      md_wrap_rect_min         = ImVec2(0.0f, 0.0f);
    ImVec2      md_wrap_rect_max         = ImVec2(0.0f, 0.0f);
    ImVec2      md_sync_rect_min         = ImVec2(0.0f, 0.0f);
    ImVec2      md_sync_rect_max         = ImVec2(0.0f, 0.0f);
    ImGuiID     md_editor_child_win_id   = 0;
    ImGuiID     md_preview_scroll_win_id = 0;
    std::string md_last_table_state      = "(interact with the table header or borders to inspect live state)";

    // Tab 7: DocViewer
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER) && !defined(CONTRIB_DISABLE_DOC_VIEWER)
    ImGui::DocumentViewerState doc_state;
#endif

    // Tab 6: Files & Diag
    std::string picker_file;
    bool        open_dlg_visible = false;
    bool        save_dlg_visible = false;
    std::string chosen_open_path;
    std::string chosen_save_path;
    std::string file_preview_path;
    std::string file_preview_content;

    // Whole-Window Proportional Zoom (75%..200%, 5% steps)
    float       content_zoom             = 1.0f;
    float       committed_zoom           = 1.0f;
    float       prior_non_default_zoom   = 1.25f;
    bool        has_prior_zoom           = false;
    bool        zoom_slider_dragging     = false;
    bool        zoom_was_slider_dragging = false;
    bool        zoom_commit_immediate    = false;
    double      last_zoom_edit_time      = -10.0;
    double      last_zoom_repeat_time    = -1.0;
    int         measured_chrome_w        = 24;
    int         measured_chrome_h        = 112;
    ImVec2      zoom_suite_rect_min      = ImVec2(0.0f, 0.0f);
    ImVec2      zoom_suite_rect_max      = ImVec2(0.0f, 0.0f);
    ImVec2      zoom_slider_rect_min     = ImVec2(0.0f, 0.0f);
    ImVec2      zoom_slider_rect_max     = ImVec2(0.0f, 0.0f);
    ImVec2      top_right_group_rect_min = ImVec2(0.0f, 0.0f);
    ImVec2      top_right_group_rect_max = ImVec2(0.0f, 0.0f);

    void ApplyGlassOpacityToStyle() const {
        ImGuiStyle& style = ImGui::GetStyle();
        const float a = (std::max)(0.10f, (std::min)(1.0f, slider_opacity));
        style.Colors[ImGuiCol_WindowBg].w = a;
        if (base_child_alpha > 0.0f) {
            const float scaled_child = (base_window_alpha > 0.001f)
                ? (base_child_alpha * (a / base_window_alpha))
                : (base_child_alpha * a);
            style.Colors[ImGuiCol_ChildBg].w = (std::max)(0.0f, (std::min)(base_child_alpha, (std::min)(scaled_child, a)));
        } else {
            style.Colors[ImGuiCol_ChildBg].w = 0.0f;
        }
    }

    void OnGlassToggled(bool was_glass_on, bool host_supports_transparency) {
        if (!was_glass_on && toggle_hud) {
            // Clamp opacity into [85%, 95%] when entering Glass mode so the window stays immediately readable
            if (slider_opacity < 0.85f) slider_opacity = 0.85f;
            if (slider_opacity > 0.95f) slider_opacity = 0.95f;
        }
        ApplyGlassOpacityToStyle();
        const bool now_glass = host_supports_transparency && toggle_hud;
        if (!host_supports_transparency && toggle_hud) {
            last_action_note =
                "Glass preference enabled, but host chrome is opaque (e.g. popped-out OS window) -- using opaque neutral backdrop.";
        } else {
            last_action_note = now_glass
                ? "Glass mode ON (opacity clamped into 85%-95% on entry) -- adjust Opacity to tune translucency."
                : "Opaque mode ON -- adjust Saturation to tune theme tint over neutral backdrop.";
        }
    }

    void ResetDemoValues(bool preserve_host_snapshot) {
        ImGuiStyle saved_host = host_style_snapshot;
        bool had_host         = has_host_style_snapshot;
        int  saved_host_theme = host_detected_theme;
        float saved_win_a     = base_window_alpha;
        float saved_child_a   = base_child_alpha;
        int cur_frame         = last_frame_seen;
        int cur_tab           = active_tab;
        float saved_committed = committed_zoom;
        int saved_chrome_w    = measured_chrome_w;
        int saved_chrome_h    = measured_chrome_h;

        *this = ImGeeDemoState{};
        last_frame_seen       = cur_frame;
        active_tab            = cur_tab;
        committed_zoom        = saved_committed;
        zoom_commit_immediate = true;
        measured_chrome_w     = saved_chrome_w;
        measured_chrome_h     = saved_chrome_h;
        if (preserve_host_snapshot && had_host) {
            host_style_snapshot     = saved_host;
            has_host_style_snapshot = true;
            host_detected_theme     = saved_host_theme;
            base_window_alpha       = saved_win_a;
            base_child_alpha        = saved_child_a;
        } else {
            base_window_alpha = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w;
            base_child_alpha  = ImGui::GetStyle().Colors[ImGuiCol_ChildBg].w;
        }
        theme_index     = DetectHostThemeIndex(ImGui::GetStyle());
        dynamic_cursors = ImGui::GetDynamicCursorsEnabled();
        ApplyGlassOpacityToStyle();
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
        {
            const ImGui::TimedTooltip::TooltipConfig& defTip = ImGui::TimedTooltip::GetCurrentTooltipConfig();
            const int clamped_dwell = (defTip.hover_delay_cycles < 6) ? 25 : (std::min)(90, defTip.hover_delay_cycles);
            tooltip_delay_frames         = clamped_dwell;
            tooltip_max_display_frames   = defTip.max_display_cycles;
            default_tooltip_delay_frames = clamped_dwell;
            default_tooltip_max_frames   = defTip.max_display_cycles;
        }
#endif
        std::snprintf(copy_input_buf, sizeof(copy_input_buf), "%s", "KSFO DCT RBL J1 KSEA");
        std::snprintf(md_editor_buf, sizeof(md_editor_buf), "%s", DefaultMarkdownPlaygroundText());
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER) && !defined(CONTRIB_DISABLE_DOC_VIEWER)
        doc_state.theme_index = (theme_index >= 0) ? theme_index : 0;
#endif
        initialized = true;
    }
};

inline std::map<DemoContextKey, ImGeeDemoState>& GetDemoStateMap() {
    static std::map<DemoContextKey, ImGeeDemoState> s_States;
    return s_States;
}

inline ImGeeDemoState& GetOrCreateDemoState(ImGuiID demo_id) {
    DemoContextKey key{ ImGui::GetCurrentContext(), demo_id };
    ImGeeDemoState& st = GetDemoStateMap()[key];
    const int cur_frame = ImGui::GetFrameCount();
    if (st.last_frame_seen > cur_frame) {
        st.has_host_style_snapshot = false;
        st.initialized             = false;
    }
    if (!st.has_host_style_snapshot) {
        st.host_style_snapshot     = ImGui::GetStyle();
        st.has_host_style_snapshot = true;
        st.host_detected_theme     = DetectHostThemeIndex(st.host_style_snapshot);
        st.theme_index             = st.host_detected_theme;
        st.base_window_alpha       = st.host_style_snapshot.Colors[ImGuiCol_WindowBg].w;
        st.base_child_alpha        = st.host_style_snapshot.Colors[ImGuiCol_ChildBg].w;
    }
    if (!st.initialized) {
        st.ResetDemoValues(true);
    }
    st.last_frame_seen = cur_frame;
    st.dynamic_cursors = ImGui::GetDynamicCursorsEnabled();
    return st;
}

inline void ApplyDemoTheme(ImGeeDemoState& st, int idx) {
    if (idx < 0) idx = 0;
    if (idx > 4) idx = 4;
    st.theme_index = idx;
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER) && !defined(CONTRIB_DISABLE_DOC_VIEWER)
    st.doc_state.theme_index = idx;
#endif
    switch (idx) {
        case 0:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsCharcoal();
#else
            ImGui::StyleColorsDark();
#endif
            break;
        case 1:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsRusty();
#else
            ImGui::StyleColorsDark();
#endif
            break;
        case 2:
            ImGui::StyleColorsDark();
            break;
        case 3:
            ImGui::StyleColorsClassic();
            break;
        case 4:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsPaperLight();
#else
            ImGui::StyleColorsLight();
#endif
            break;
        default:
            break;
    }
    st.base_window_alpha = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w;
    st.base_child_alpha  = ImGui::GetStyle().Colors[ImGuiCol_ChildBg].w;
    st.ApplyGlassOpacityToStyle();
}

inline void RestoreHostStyle(ImGeeDemoState& st) {
    if (st.has_host_style_snapshot) {
        ImGui::GetStyle()    = st.host_style_snapshot;
        st.theme_index       = DetectHostThemeIndex(st.host_style_snapshot);
        st.base_window_alpha = st.host_style_snapshot.Colors[ImGuiCol_WindowBg].w;
        st.base_child_alpha  = st.host_style_snapshot.Colors[ImGuiCol_ChildBg].w;
        st.toggle_hud        = false;
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER) && !defined(CONTRIB_DISABLE_DOC_VIEWER)
        if (st.theme_index >= 0) {
            st.doc_state.theme_index = st.theme_index;
        }
#endif
        st.last_action_note = std::string("Restored original host style (") +
                              GetThemeDisplayName(st.theme_index) + ").";
    }
}

inline void RenderDisabledBanner(const char* feature_name, const char* macro_name) {
    ImGui::TextDisabled("%s is disabled in this build (%s).", feature_name, macro_name);
}

// ----------------------------------------------------------------------------
// Shared Showcase Helpers (100% ImGee Dogfooding + Opt-Out Fallbacks)
// ----------------------------------------------------------------------------

inline void MaybeNotifyAutoDefeat(ImGeeDemoState& st) {
#if defined(IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED)
    if (!ImGui::IsItemHovered()) return;
    const ImGuiIO& io = ImGui::GetIO();
    if (io.MouseWheel == 0.0f && io.MouseWheelH == 0.0f) return;
    if (!ImGui::Contrib::IsCurrentWindowScrollableY()) return;
    const int cur_frame = ImGui::GetFrameCount();
    if (cur_frame - st.last_autodefeat_hint_frame > 180) {
        st.last_autodefeat_hint_frame = cur_frame;
        st.last_action_note =
            "Auto-Defeat active: viewport is scrollable, so wheel gestures scroll the panel instead of nudging controls (enlarge window or drag to adjust).";
    }
#else
    (void)st;
#endif
}

inline void DemoTooltip(const ImGeeDemoState& st, const char* fmt, ...) {
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
    if (!fmt || fmt[0] == '\0') return;
    char buf[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    ImGui::TimedTooltip::TooltipConfig cfg = ImGui::TimedTooltip::GetCurrentTooltipConfig();
    cfg.hover_delay_cycles = st.tooltip_delay_frames;
    cfg.max_display_cycles = st.tooltip_max_display_frames;
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
    ImGui::TimedTooltip::TextMD(&cfg, "%s", buf);
#else
    ImGui::TimedTooltip::Text(&cfg, "%s", buf);
#endif
#else
    (void)st;
    (void)fmt;
#endif
}

inline void DemoTooltipLink(const ImGeeDemoState& st, const char* fmt, ...) {
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
    if (!fmt || fmt[0] == '\0') return;
    char buf[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    ImGui::TimedTooltip::TooltipConfig cfg = ImGui::TimedTooltip::GetCurrentTooltipConfig();
    cfg.hover_delay_cycles = st.tooltip_delay_frames;
    cfg.max_display_cycles = st.tooltip_max_display_frames;
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
    ImGui::TimedTooltip::TextMDLink(&cfg, "%s", buf);
#else
    ImGui::TimedTooltip::TextLink(&cfg, "%s", buf);
#endif
#else
    (void)st;
    (void)fmt;
#endif
}

enum DemoTagKind { DemoTag_Badge = 0, DemoTag_Pill = 1, DemoTag_Kbd = 2 };

struct DemoHeaderTag {
    DemoTagKind kind;
    const char* text;
    int         variant; // Matches ImGuiBadgeVariant (0=Default,1=Primary,2=Success,3=Warning,4=Danger)
    const char* tooltip_md;
};

inline void DemoSectionHeader(const ImGeeDemoState& st, const char* title, const DemoHeaderTag* tags = nullptr, size_t tag_count = 0) {
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
    ImGui::StyledText("<b>%s</b>", title);
#else
    ImGui::TextUnformatted(title);
#endif
#if defined(IMGUI_BADGES_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_BADGES)
    if (tag_count > 0 && tags) {
        ImGui::PushID(title ? title : "##demo_hdr_tags");
        for (size_t i = 0; i < tag_count; ++i) {
            const DemoHeaderTag& t = tags[i];
            ImGui::SameLine(0.0f, (i == 0) ? 8.0f : 5.0f);
            if (t.kind == DemoTag_Badge) {
                ImGui::Badge(t.text, static_cast<ImGui::ImGuiBadgeVariant>(t.variant));
            } else if (t.kind == DemoTag_Pill) {
                ImGui::Pill(t.text, static_cast<ImGui::ImGuiBadgeVariant>(t.variant));
            } else {
                ImGui::Key(t.text);
            }
            if (t.tooltip_md && t.tooltip_md[0] != '\0') {
                DemoTooltip(st, "%s", t.tooltip_md);
            }
        }
        ImGui::PopID();
    }
#else
    (void)st;
    (void)tags;
    (void)tag_count;
#endif
    ImGui::Separator();
}

inline bool DemoButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    return static_cast<bool>(ImGui::ButtonLink(label, size));
#else
    const bool clicked = ImGui::Button(label, size);
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
    return clicked;
#endif
}

inline void DemoPassiveButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    ImGui::ButtonLink(label, size);
#else
    (void)ImGui::Button(label, size);
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
#endif
}

inline void DemoPassiveIconButton(const char* icon_name, const char* label, const char* id_suffix) {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
    const ImGuiStyle& style = ImGui::GetStyle();
    const float font_size = ImGui::GetFontSize();
    const float icon_sz   = std::round(font_size * 0.92f);
    const float gap       = 6.0f;
    const ImVec2 text_sz  = ImGui::CalcTextSize(label, nullptr, true);
    const float btn_w     = style.FramePadding.x * 2.0f + icon_sz + gap + text_sz.x;
    const float btn_h     = ImGui::GetFrameHeight();
    DemoPassiveButton(id_suffix, ImVec2(btn_w, btn_h));
    const ImVec2 r_min    = ImGui::GetItemRectMin();
    const ImVec2 r_max    = ImGui::GetItemRectMax();
    ImDrawList* dl        = ImGui::GetWindowDrawList();
    const ImU32 txt_col   = ImGui::GetColorU32(ImGuiCol_Text);
    const ImVec2 icon_pos(std::floor(r_min.x + style.FramePadding.x),
                          std::floor(r_min.y + (r_max.y - r_min.y - icon_sz) * 0.5f));
    ImGui::DrawVectorIcon(dl, icon_pos, icon_sz, txt_col, icon_name);
    const ImVec2 text_pos(r_min.x + style.FramePadding.x + icon_sz + gap,
                          r_min.y + (r_max.y - r_min.y - text_sz.y) * 0.5f);
    dl->AddText(ImGui::GetFont(), font_size, text_pos, txt_col, label);
#else
    (void)icon_name;
    (void)id_suffix;
    DemoPassiveButton(label);
#endif
}

inline bool DemoMenuItem(const char* label, const char* shortcut = nullptr, bool selected = false, bool enabled = true) {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    return static_cast<bool>(ImGui::MenuItemLink(label, shortcut, selected, enabled));
#else
    return ImGui::MenuItem(label, shortcut, selected, enabled);
#endif
}

inline bool DemoMenuItemToggle(const char* label, bool* p_selected, bool enabled = true) {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    return static_cast<bool>(ImGui::MenuItemLink(label, nullptr, p_selected, enabled));
#else
    return ImGui::MenuItem(label, nullptr, p_selected, enabled);
#endif
}

inline bool DemoRadioButton(const char* label, int* v, int v_button) {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    return ImGui::RadioButtonLink(label, v, v_button);
#else
    const bool clicked = ImGui::RadioButton(label, v, v_button);
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
    return clicked;
#endif
}

inline bool DemoToggle(const char* label, bool* v) {
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS)
    return ImGui::ToggleButton(label, v);
#elif defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    return ImGui::CheckboxLink(label, v);
#else
    const bool changed = ImGui::Checkbox(label, v);
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
    return changed;
#endif
}

inline float CalcDemoToggleWidth(const char* label_text) {
    const char* id_pos    = std::strstr(label_text, "##");
    const ImVec2 text_sz  = id_pos ? ImGui::CalcTextSize(label_text, id_pos) : ImGui::CalcTextSize(label_text);
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS)
    const float font_size = ImGui::GetFontSize();
    const float height    = std::floor(font_size * 0.78f + 0.5f);
    const float width     = std::floor(height * 1.90f + 0.5f);
    return width + ImGui::GetStyle().ItemInnerSpacing.x + text_sz.x;
#else
    return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + text_sz.x;
#endif
}

inline bool DemoRectContains(const ImVec2& r_min, const ImVec2& r_max, const ImVec2& pt) {
    return (r_max.x > r_min.x && r_max.y > r_min.y &&
            pt.x >= r_min.x && pt.x <= r_max.x &&
            pt.y >= r_min.y && pt.y <= r_max.y);
}

// 1-Click Active-ID Toolbar ToggleButton (works on the 1st click even when an InputTextMultiline
// currently holds g.ActiveId, eliminating the two-click penalty while preserving editor focus).
inline bool DemoToolbarToggle(const char* label, bool* v) {
#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
    ImGuiContext& g = *GImGui;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID id = window->GetID(label);

    const bool editor_was_active = (g.ActiveId != 0 && g.InputTextState.ID != 0 && g.ActiveId == g.InputTextState.ID);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    const bool editor_just_deactivated = (g.ActiveId == 0 && (g.InputTextDeactivatedState.ID != 0 || g.DeactivatedItemData.ID != 0));
#else
    const bool editor_just_deactivated = false;
#endif
    const bool active_id_blocked = (g.ActiveId != 0 && g.ActiveId != id);

    bool changed = DemoToggle(label, v);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

    if (!changed && (active_id_blocked || editor_just_deactivated) && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        *v = !(*v);
        changed = true;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19270)
        if (editor_was_active) {
            g.InputTextReactivateId = g.ActiveId;
        } else if (editor_just_deactivated) {
            const ImGuiID reactivate_id = (g.InputTextDeactivatedState.ID != 0) ? g.InputTextDeactivatedState.ID : g.DeactivatedItemData.ID;
            g.InputTextReactivateId = reactivate_id;
            if (g.ActiveId == id) {
                ImGui::ClearActiveID();
            }
        }
#else
        if (g.ActiveId == id) {
            ImGui::ClearActiveID();
        }
#endif
    } else if (editor_was_active && hovered) {
        ImGuiIO& io = ImGui::GetIO();
        const float wheel = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        if (wheel != 0.0f) {
            if (wheel > 0.0f && !(*v)) {
                *v = true;
                changed = true;
            } else if (wheel < 0.0f && *v) {
                *v = false;
                changed = true;
            }
            io.MouseWheel  = 0.0f;
            io.MouseWheelH = 0.0f;
        }
    }
    return changed;
#else
    return DemoToggle(label, v);
#endif
}

// 1-Click Active-ID Toolbar Button (fires on the 1st click even when an InputTextMultiline holds g.ActiveId).
inline bool DemoToolbarButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
    ImGuiContext& g = *GImGui;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID id = window->GetID(label);

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    const bool editor_just_deactivated = (g.ActiveId == 0 && (g.InputTextDeactivatedState.ID != 0 || g.DeactivatedItemData.ID != 0));
#else
    const bool editor_just_deactivated = false;
#endif
    const bool active_id_blocked = (g.ActiveId != 0 && g.ActiveId != id);

    bool clicked = DemoButton(label, size);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    if (!clicked && (active_id_blocked || editor_just_deactivated) && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        clicked = true;
        ImGui::ClearActiveID();
    }
    return clicked;
#else
    return DemoButton(label, size);
#endif
}

inline bool DemoSliderInt(const char* label, int* v, int v_default, int v_min, int v_max, const char* format = "%d") {
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS)
    return ImGui::SliderWithReset(label, v, v_default, v_min, v_max, format);
#else
    (void)v_default;
    return ImGui::SliderInt(label, v, v_min, v_max, format);
#endif
}

inline bool DemoSliderFloat(const char* label, float* v, float v_default, float v_min, float v_max, const char* format = "%.2f", float wheel_step = 0.01f) {
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS)
    return ImGui::SliderWithReset(label, v, v_default, v_min, v_max, format, 0, wheel_step);
#else
    (void)v_default;
    (void)wheel_step;
    return ImGui::SliderFloat(label, v, v_min, v_max, format);
#endif
}

inline bool DemoPercentSlider(const char* label, float* v, float v_default, float v_min, float v_max, const char* format = "%.0f%%", float wheel_step = 0.02f) {
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS)
    return ImGui::PercentSliderWithReset(label, v, v_default, v_min, v_max, format, 0, wheel_step);
#else
    (void)v_default;
    (void)wheel_step;
    return ImGui::SliderFloat(label, v, v_min, v_max, format);
#endif
}

// ----------------------------------------------------------------------------
// Tab 1: Overview
// ----------------------------------------------------------------------------

inline void RenderTabOverviewAndThemes(ImGeeDemoState& st) {
    // 0. Crisp Hero Header + Interactive Float-Right Emblem Card + Structured Intro Copy
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        const float z = st.content_zoom;
        const float avail_w = ImGui::GetContentRegionAvail().x;
        const bool show_card = (avail_w >= 620.0f * z);
        const float card_w   = show_card ? (214.0f * z) : 0.0f;
        const float left_w   = show_card ? (avail_w - card_w - 14.0f * z) : avail_w;

        const ImVec2 hero_start = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + left_w);
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        ImGui::StyledText("<h1>ImGee v%s</h1>", IMGEE_VERSION);
        ImGui::StyledTextWrappedUnformatted(
            "This is a survey of some of the top features provided by <b>ImGee</b> -- a header-only toolkit of "
            "ergonomic ImGui widgets and extensions. Each tab in this window demonstrates one or more key capabilities:");
        ImGui::Spacing();
        ImGui::StyledTextWrappedUnformatted(
            "  <b>- Extensions:</b> Stationary <mono>TimedTooltips</mono>, <b>CommonMark</b> Markdown + sortable GFM tables, "
            "pure-XML <mono>Typography</mono>, 28 procedural vector icons, 5 themes, and the turnkey <mono>DocumentViewer</mono> (Tabs 4-8).");
        ImGui::StyledTextWrappedUnformatted(
            "  <b>- Interactive Widgets:</b> Wheel sliders with 1-click undo reset, spring toggles, 270 deg knobs, "
            "<mono>SelectPulldown</mono>, hover-latching Menu Strips, <mono>*Link</mono> controls, Copy buttons, and in-viewport file dialogs (Tabs 2-6).");
#else
        ImGui::Text("ImGee v%s", IMGEE_VERSION);
        ImGui::TextWrapped(
            "This is a survey of some of the top features provided by ImGee -- a header-only toolkit of "
            "ergonomic ImGui widgets and extensions. Each tab in this window demonstrates one or more key capabilities:");
        ImGui::TextWrapped("  - Extensions: TimedTooltips, CommonMark + GFM tables, Typography, icons, themes, DocumentViewer (Tabs 4-8).");
        ImGui::TextWrapped("  - Interactive Widgets: Wheel sliders, toggles, knobs, SelectPulldown, Menu Strip, Links, Copy, File dialogs (Tabs 2-6).");
#endif
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();

        const float left_h = ImGui::GetItemRectSize().y;
        const ImVec2 after_left = ImGui::GetCursorScreenPos();
        if (show_card) {
            const float fs = ImGui::GetFontSize();
            const float min_card_h = (26.0f + 12.0f + 8.0f + 14.0f) * z + fs * 2.95f;
            const float card_h = (std::min)(left_h, (std::max)(min_card_h, 102.0f * z));
            const ImVec2 c_min(hero_start.x + left_w + 14.0f * z, hero_start.y);
            const ImVec2 c_max(c_min.x + card_w, c_min.y + card_h);

            // Interactive hit-box so hovering the card shows Hand cursor & rich summary TimedTooltip
            ImGui::SetCursorScreenPos(c_min);
            ImGui::InvisibleButton("##imgee_hero_card", ImVec2(card_w, card_h));
            const bool card_hov = ImGui::IsItemHovered();
            if (card_hov) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            DemoTooltip(st,
                "**ImGee v%s -- C++ Header-Only Suite** <pill=primary>0 Deps</pill>\n\n"
                "| Capability | Summary |\n"
                "| :--- | :--- |\n"
                "| **28 Vector Icons** | Crisp `ImDrawList` geometry -- zero icon fonts or textures |\n"
                "| **5 Curated Themes** | `Charcoal`, `Rusty`, `Dark`, `Classic`, `Paper Light` + host snapshot |\n"
                "| **0 External Deps** | Pure C++11 headers compatible with ImGui `v1.84` through `v1.93+` |\n"
                "| **Tab Bar Wheel** | Hover any tab above and spin the wheel to switch tabs (`ResizeEW`) |",
                IMGEE_VERSION);

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec4 win_bg = style.Colors[ImGuiCol_WindowBg];
            const bool is_light = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
            const ImU32 card_bg = is_light
                ? (card_hov ? IM_COL32(230, 238, 249, 235) : IM_COL32(238, 243, 250, 220))
                : (card_hov ? IM_COL32(34, 38, 48, 225)    : IM_COL32(28, 31, 38, 210));
            const ImU32 accent = is_light
                ? IM_COL32(37, 99, 215, 255)
                : IM_COL32(96, 165, 250, 255);
            const ImU32 card_bdr = card_hov ? accent : ImGui::GetColorU32(ImGuiCol_Border);
            const ImU32 muted_col = ImGui::GetColorU32(ImGuiCol_TextDisabled);
            const ImU32 txt_col   = ImGui::GetColorU32(ImGuiCol_Text);
            dl->AddRectFilled(c_min, c_max, card_bg, 6.0f);
            dl->AddRect(c_min, c_max, card_bdr, 6.0f);

            const float cx = (c_min.x + c_max.x) * 0.5f;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
            const float main_sz = 26.0f * z;
            const float side_sz = 16.0f * z;
            const float icon_y  = c_min.y + 12.0f * z;
            ImGui::DrawVectorIcon(dl, ImVec2(cx - main_sz * 0.5f, icon_y), main_sz, accent, "plane");
            ImGui::DrawVectorIcon(dl, ImVec2(cx - main_sz * 0.5f - side_sz - 12.0f * z, icon_y + 5.0f * z), side_sz, muted_col, "gear");
            ImGui::DrawVectorIcon(dl, ImVec2(cx + main_sz * 0.5f + 12.0f * z, icon_y + 5.0f * z), side_sz, muted_col, "search");
            const float cap_y = icon_y + main_sz + 8.0f * z;
#else
            const float cap_y = c_min.y + 16.0f * z;
#endif
            const char* line1 = "C++ Header-Only";
            const char* line2 = "28 Icons  |  5 Themes  |  0 Deps";
            const char* line3 = "Wheel on tabs to switch";
            const ImVec2 s1 = ImGui::CalcTextSize(line1);
            const ImVec2 s2 = ImGui::CalcTextSize(line2);
            const ImVec2 s3 = ImGui::CalcTextSize(line3);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(std::floor(cx - s1.x * 0.5f), cap_y), txt_col, line1);
            dl->AddText(ImGui::GetFont(), fs * 0.85f, ImVec2(std::floor(cx - s2.x * 0.425f), cap_y + fs + 2.0f), muted_col, line2);
            dl->AddText(ImGui::GetFont(), fs * 0.85f, ImVec2(std::floor(cx - s3.x * 0.425f), cap_y + fs * 1.95f + 3.0f), accent, line3);

            // Restore cursor cleanly below the taller of left prose or emblem card
            const float target_y = (std::max)(after_left.y, c_max.y + style.ItemSpacing.y);
            ImGui::SetCursorScreenPos(ImVec2(hero_start.x, target_y));
            ImGui::Dummy(ImVec2(0.0f, 0.0f));
        }
    }
    ImGui::Spacing();

    // 1. Live Curated Theme Palette Swatches
    static const DemoHeaderTag kPalTags[] = {
        { DemoTag_Pill, "5 Presets + Host Snapshot", 1,
          "**Non-Destructive Theme Testing**\nImGee captures your host `ImGuiStyle` on open so you can preview all 5 presets and revert cleanly with **Restore Host Style**." }
    };
    DemoSectionHeader(st, "Curated Style Palettes", kPalTags, 1);
    static const char* const kThemeLabels[5] = {
        "Charcoal", "Rusty", "ImGui Dark", "ImGui Classic",
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
        "Paper Light"
#else
        "ImGui Light"
#endif
    };
    static const char* const kThemeDescs[5] = {
        "Sleek modern graphite and slate cockpit theme with refined accent contrast.",
        "Warm aviation bronze and terracotta palette inspired by classic flight panels.",
        "Stock ImGui Dark blue-slate theme.",
        "Stock ImGui Classic purple-indigo retro theme.",
        "Crisp daylight paper palette engineered for high ambient brightness."
    };
    for (int i = 0; i < 5; ++i) {
        if (i > 0) ImGui::SameLine();
        const bool is_cur = (st.theme_index == i);
        if (is_cur) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (DemoButton(kThemeLabels[i])) {
            ApplyDemoTheme(st, i);
            st.last_action_note = std::string("Applied theme: ") + kThemeLabels[i];
        }
        DemoTooltip(st, "**%s Theme**\n%s\n\n<small>Synced 1:1 with the top-bar Theme picker and Tab 7 `DocumentViewer`.</small>",
                    kThemeLabels[i], kThemeDescs[i]);
        if (is_cur) {
            ImGui::PopStyleColor();
        }
    }
    ImGui::SameLine();
    {
        const bool is_host = (st.theme_index < 0);
        if (is_host) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (DemoButton("Restore Host Style")) {
            RestoreHostStyle(st);
        }
        DemoTooltip(st, "**Restore Host Style**\nReverts ImGui colors, backdrop opacity, and style metrics back to the exact snapshot captured when this showcase opened.");
        if (is_host) {
            ImGui::PopStyleColor();
        }
    }

    // Active palette color swatch strip
    {
        const ImGuiCol swatches[6] = {
            ImGuiCol_WindowBg, ImGuiCol_FrameBg, ImGuiCol_Button,
            ImGuiCol_ButtonActive, ImGuiCol_HeaderHovered, ImGuiCol_Text
        };
        const char* const swatchNames[6] = { "WindowBg", "FrameBg", "Button", "Active", "Header", "Text" };
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float sw_w = 22.0f;
        const float sw_h = 16.0f;
        for (int s = 0; s < 6; ++s) {
            if (s > 0) ImGui::SameLine(0.0f, 10.0f);
            const ImVec4 c = ImGui::GetStyleColorVec4(swatches[s]);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(sw_w, sw_h));
            dl->AddRectFilled(p, ImVec2(p.x + sw_w, p.y + sw_h), ImGui::GetColorU32(swatches[s]), 3.0f);
            dl->AddRect(p, ImVec2(p.x + sw_w, p.y + sw_h), ImGui::GetColorU32(ImGuiCol_Border), 3.0f);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            DemoTooltip(st, "**ImGuiCol_%s**\n`#%02X%02X%02X` (alpha `%.0f%%`)",
                        swatchNames[s],
                        static_cast<int>(c.x * 255.0f + 0.5f),
                        static_cast<int>(c.y * 255.0f + 0.5f),
                        static_cast<int>(c.z * 255.0f + 0.5f),
                        c.w * 100.0f);
            ImGui::SameLine(0.0f, 4.0f);
            ImGui::TextDisabled("%s", swatchNames[s]);
        }
    }

    ImGui::Spacing();
    static const DemoHeaderTag kTypoTags[] = {
        { DemoTag_Badge, "Pure XML Mode", 1,
          "**Pure XML-Tag Mode (`StyledText` / `StyledTextWrapped`)**\nParses explicit XML tags (`<b>`, `<i>`, `<mono>`, `<color>`, `<badge>`, `<pill>`, `<key>`, `<icon>`) without ever treating underscores or `#` as Markdown syntax." }
    };
    DemoSectionHeader(st, "Inline StyledText & Semantic Typography", kTypoTags, 1);
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
    ImGui::StyledTextWrappedUnformatted(
        "Pure XML inline runs: <b>bold</b>, <i>italic</i>, <mono>sim/cockpit2/gauges</mono>, "
        "<color=cyan>tinted prose</color>, <badge=success>OK</badge>, "
        "<pill=info>v" IMGEE_VERSION "</pill>, and <key>Esc</key>.");
#else
    RenderDisabledBanner("Typography / StyledText", "IMGEE_DISABLE_TYPOGRAPHY");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kUxTags[] = {
        { DemoTag_Pill, "Live Across All 8 Tabs", 0,
          "**Live Showcase Settings**\nControls below take effect immediately across every tab -- cursor affordances globally via `SetDynamicCursorsEnabled(...)`, and dwell timing locally inside the showcase without mutating your host app's tooltip config." }
    };
    DemoSectionHeader(st, "UX Tenets Runtime Controls", kUxTags, 1);
    if (DemoToggle("Dynamic OS Cursors", &st.dynamic_cursors)) {
        ImGui::SetDynamicCursorsEnabled(st.dynamic_cursors);
        st.last_action_note = st.dynamic_cursors
            ? "Dynamic OS cursor affordances enabled globally."
            : "Dynamic OS cursor affordances disabled globally (OS Arrow only).";
    }
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Dynamic OS Cursor Affordances (%s)**\n\n"
        "Calls `ImGui::SetDynamicCursorsEnabled(%s)` across all ImGee widgets and extensions:\n\n"
        "| Control Type | Active Cursor |\n"
        "| :--- | :--- |\n"
        "| Buttons, links, tabs | `Hand` |\n"
        "| Sliders & rotary knobs | `ResizeEW` |\n"
        "| Open pulldowns & wheel combos | `ResizeNS` |\n\n"
        "<small>Disable if software-cursor latency appears under heavy GPU load.</small>",
        st.dynamic_cursors ? "ON" : "OFF",
        st.dynamic_cursors ? "true" : "false");
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::TextDisabled("Hand / ResizeNS / ResizeEW -- off for native OS arrow");

#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
    ImGui::SetNextItemWidth(175.0f);
    if (DemoSliderInt("Tooltip Dwell (frames)##tab1_dwell", &st.tooltip_delay_frames, st.default_tooltip_delay_frames, 6, 90)) {
        st.last_action_note = "Updated Demo TimedTooltip dwell delay across all 8 tabs.";
    }
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Demo TimedTooltip Dwell Delay** <pill=primary>SliderWithReset</pill>\n\n"
        "Frames stationary tooltips wait before opening across all 8 tabs (`6..90` floor; host defaults stay untouched).\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Wheel</key> / <key>Drag</key> | Adjust dwell (`6..90` frames) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Fine step (`0.25x`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Coarse jump (`4.0x`) |\n"
        "| <key>↺</key> Reset button | Revert to default (`%d`) / Undo |\n\n"
        "<small>In C++/Lua, passing `< 0` (e.g. `-1`) selects click-only mode; `0..5` defensively clamps to `6`.</small>",
        KeyFineName(), KeyCoarseName(), st.default_tooltip_delay_frames);
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::TextDisabled("6-frame floor (C++/Lua < 0 = click-only)");
#endif
}

// ----------------------------------------------------------------------------
// Tab 2: Sliders & Knobs
// ----------------------------------------------------------------------------

inline void RenderTabSlidersTogglesKnobs(ImGeeDemoState& st, bool host_supports_transparency = true) {
    (void)st;
    const bool effective_glass = host_supports_transparency && st.toggle_hud;
    (void)effective_glass;
    const bool is_apple = IsApplePlatform();
    const DemoHeaderTag kSliderTags[] = {
        { DemoTag_Kbd, "Wheel", 0,
          "**Mouse-Wheel Stepping**\nHover any slider track or combo and roll the wheel to step smoothly without clicking or stealing keyboard focus." },
        { DemoTag_Kbd, is_apple ? "Opt=Fine" : "Shift=Fine", 0,
          is_apple
              ? "**Fine Precision Modifier (`Opt`+Wheel)**\nHold `Opt` while scrolling (`0.25x` step) for delicate sub-unit tuning."
              : "**Fine Precision Modifier (`Shift`+Wheel)**\nHold `Shift` while scrolling (`0.25x` step) for delicate sub-unit tuning." },
        { DemoTag_Kbd, is_apple ? "Cmd=Coarse" : "Ctrl=Coarse", 0,
          is_apple
              ? "**Coarse Jump Modifier (`Cmd`+Wheel)**\nHold `Cmd` while scrolling (`4.0x` step) to traverse wide ranges rapidly."
              : "**Coarse Jump Modifier (`Ctrl`+Wheel)**\nHold `Ctrl` while scrolling (`4.0x` step) to traverse wide ranges rapidly." }
    };
    DemoSectionHeader(st, "Mouse-Wheel Sliders & 1-Click Reset-with-Undo", kSliderTags, 3);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS)
    const float tab2_slider_w = 220.0f * st.content_zoom;
    ImGui::SetNextItemWidth(tab2_slider_w);
    ImGui::SliderWithReset("Display Gamma", &st.slider_gamma, 2.20f, 1.00f, 3.00f, "%.2f");
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Display Gamma** <pill=primary>SliderWithReset</pill>\n\n"
        "Continuous float slider (`1.00..3.00`) with abutting 1-click default/undo reset.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Wheel</key> / <key>Drag</key> | Adjust gamma (`0.01` step) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Coarse jump (`4.0x`) |\n"
        "| <key>↺</key> Reset button | Revert to `2.20` (click again to undo) |\n\n"
        "<small>*Auto-Defeat:* automatically yields wheel input to panel scrolling if the window becomes scrollable.</small>",
        KeyFineName(), KeyCoarseName());

    ImGui::SetNextItemWidth(tab2_slider_w);
    const char* tab2_opacity_label = effective_glass
        ? "HUD Opacity###demo_hud_opacity"
        : "Saturation###demo_hud_opacity";
    if (ImGui::PercentSliderWithReset(tab2_opacity_label, &st.slider_opacity, 0.72f, 0.10f, 1.00f, "%.0f%%", 0, 0.02f)) {
        st.ApplyGlassOpacityToStyle();
        st.last_action_note = effective_glass
            ? "Adjusted live Glass HUD backdrop opacity."
            : "Adjusted opaque theme saturation over neutral backdrop.";
    }
    MaybeNotifyAutoDefeat(st);
    if (effective_glass) {
        DemoTooltip(st,
            "**HUD Opacity (`%.0f%%`)** <pill=primary>PercentSliderWithReset</pill>\n\n"
            "Percentage slider (`10%%..100%%`) controlling live **Glass / Transparent HUD** backdrop translucency (`ImGuiCol_WindowBg` alpha, synced 1:1 with the header slider).\n\n"
            "| Gesture | Action |\n"
            "| :--- | :--- |\n"
            "| <key>Wheel</key> / <key>Drag</key> | Adjust opacity (`2%%` step) |\n"
            "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
            "| <key>%s</key>+<key>Wheel</key> | Coarse jump (`4.0x`) |\n"
            "| <key>↺</key> Reset button | Revert to `72%%` / Undo |",
            st.slider_opacity * 100.0f, KeyFineName(), KeyCoarseName());
    } else {
        DemoTooltip(st,
            "**Theme Saturation (`%.0f%%`)** <pill=primary>PercentSliderWithReset</pill>\n\n"
            "Percentage slider (`10%%..100%%`) controlling theme tint intensity blended over a 100%% opaque neutral backdrop with **0%% see-through** (synced 1:1 with the header slider).\n\n"
            "| Gesture | Action |\n"
            "| :--- | :--- |\n"
            "| <key>Wheel</key> / <key>Drag</key> | Adjust saturation (`2%%` step) |\n"
            "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
            "| <key>%s</key>+<key>Wheel</key> | Coarse jump (`4.0x`) |\n"
            "| <key>↺</key> Reset button | Revert to `72%%` / Undo |",
            st.slider_opacity * 100.0f, KeyFineName(), KeyCoarseName());
    }

    ImGui::SetNextItemWidth(tab2_slider_w);
    ImGui::SliderWithReset("Grid Divisions", &st.slider_steps, 12, 2, 32);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Grid Divisions** <pill=primary>Integer SliderWithReset</pill>\n\n"
        "Quantitative integer slider clamped cleanly at `2..32` (never wraps past endpoints).\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Wheel</key> / <key>Drag</key> | Step `±1` division |\n"
        "| <key>%s</key>+<key>Wheel</key> | Jump `±4` divisions |\n"
        "| <key>↺</key> Reset button | Revert to `12` / Undo |",
        KeyCoarseName());

    static const char* const kPresets[] = { "Balanced", "High Contrast", "Night Vision", "Studio Warm" };
    ImGui::SetNextItemWidth(220.0f);
    ImGui::MouseWheelCombo("Preset (Wrap)", &st.combo_preset, kPresets, 4, -1, true);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Preset Selector** <pill=primary>MouseWheelCombo</pill>\n\n"
        "Categorical preset combo with `wrap = true` and Natural List Order.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Wheel</key> Down | Next item (`+1`, wraps at end) |\n"
        "| <key>Wheel</key> Up | Previous item (`-1`, wraps at top) |\n"
        "| Click | Open full popup list |");
#else
    RenderDisabledBanner("Mouse-Wheel Controls", "IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kToggleTags[] = {
        { DemoTag_Badge, "Spring Physics", 1,
          "**Animated Toggle Switches (`ToggleButton`)**\nSmooth frame-rate-independent thumb interpolation with built-in per-state `TimedTooltip`s, `Hand` hover cursor, and optional wheel stepping." }
    };
    DemoSectionHeader(st, "Animated Toggle Switches & Segmented Selectors", kToggleTags, 1);
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS)
    ImGui::ToggleButton("Live Preview", &st.toggle_live,
                        "**Live Preview: OFF**\nClick or roll wheel up to enable live preview updates.",
                        "**Live Preview: ON**\nClick or roll wheel down to pause live preview updates.");
    MaybeNotifyAutoDefeat(st);
    ImGui::SameLine(0.0f, 18.0f);
    const char* hud_off_tip = host_supports_transparency
        ? "**Transparent HUD: OFF (Opaque Neutral Backdrop)**\nTheme blends over a 100% opaque neutral backdrop with 0% see-through; use **Saturation** above to tune tint intensity. Toggling ON clamps opacity into `85%-95%` for instant glass legibility."
        : "**Transparent HUD: Unavailable (Opaque Host Chrome)**\nTrue translucent glass is unavailable while popped out or hosted on opaque OS chrome. Theme stays 100% opaque over a neutral backdrop; use **Saturation** above to tune tint intensity.";
    const char* hud_on_tip = host_supports_transparency
        ? "**Transparent HUD: ON (True Glass)**\nLive translucent Glass backdrop active! Adjust **HUD Opacity** above to tune alpha, or toggle OFF to switch to an opaque neutral backdrop (leaving your slider value untouched)."
        : "**Transparent HUD: ON (Unavailable on Opaque Host Chrome)**\nTrue translucent glass is unavailable while popped out or hosted on opaque OS chrome -- currently using the 100% opaque neutral backdrop (**Saturation** slider). Your Glass preference is preserved if you pop back into a transparent host.";
    const bool was_hud_tab2 = st.toggle_hud;
    if (ImGui::ToggleButton("Transparent HUD", &st.toggle_hud, hud_off_tip, hud_on_tip)) {
        st.OnGlassToggled(was_hud_tab2, host_supports_transparency);
    }
    MaybeNotifyAutoDefeat(st);
    ImGui::Spacing();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Layout Density:");
    ImGui::SameLine(0.0f, 8.0f);
    static const char* const kDensityTips[2] = {
        "**Compact Density**\nTighter padding for dense cockpit instrumentation.",
        "**Expanded Density**\nGenerous spacing for relaxed desktop inspection."
    };
    ImGui::ToggleButtons("##layout_density", &st.segmented_mode, "Compact", "Expanded",
                         ImVec2(0.0f, 0.0f), kDensityTips);
    MaybeNotifyAutoDefeat(st);
#else
    RenderDisabledBanner("Toggle Buttons", "IMGEE_DISABLE_TOGGLE_BUTTONS");
#endif

    ImGui::Spacing();
    const DemoHeaderTag kKnobTags[] = {
        { DemoTag_Kbd, "Drag", 0,
          is_apple
              ? "**Vertical or Horizontal Scrub**\nClick and drag on any knob dial to sweep smoothly (`Opt` = `0.1x` fine, `Cmd` = `2.0x` coarse)."
              : "**Vertical or Horizontal Scrub**\nClick and drag on any knob dial to sweep smoothly (`Shift` = `0.1x` fine, `Ctrl` = `2.0x` coarse)." },
        { DemoTag_Kbd, "Wheel", 0,
          is_apple
              ? "**Mouse-Wheel Dial Control**\nHover the knob dial and roll the wheel (`Opt` = `0.25x` fine, `Cmd` = `4.0x` coarse)."
              : "**Mouse-Wheel Dial Control**\nHover the knob dial and roll the wheel (`Shift` = `0.25x` fine, `Ctrl` = `4.0x` coarse)." },
        { DemoTag_Kbd, "Dbl-Click", 0,
          "**Double-Click Calibrated Reset**\nDouble-clicking the dial snaps directly to its calibrated default (or toggles between OFF and default on `DimmerKnob`)." }
    };
    DemoSectionHeader(st, "270-Degree Rotary Knobs & Two-Step OFF Dimmer", kKnobTags, 3);
#if defined(IMGUI_KNOBS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_KNOBS)
    ImGui::KnobWithReset("Monitor Gain", &st.knob_gain, 0.72f, 0.0f, 1.0f, "%.0f%%");
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Monitor Gain** <pill=primary>KnobWithReset</pill>\n\n"
        "270-degree avionics potentiometer paired with a 1-click Undo reset button.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Drag</key> / <key>Wheel</key> on dial | Adjust gain (`ResizeEW`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Coarse sweep (`4.0x`) |\n"
        "| <key>Dbl-Click</key> dial or <key>↺</key> | Reset to `72%%` / Undo |\n"
        "| Click **Monitor Gain** label | Toggle this tooltip ON/OFF |",
        KeyFineName(), KeyCoarseName());

    ImGui::SameLine(0.0f, 24.0f);
    ImGui::Knob("Input Trim", &st.knob_trim, 0.0f, 1.0f, "%.2f", 22.0f, 0.01f,
                ImGuiKnobFlags_ShowTicks | ImGuiKnobFlags_ValueBelow);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Input Trim** <pill=primary>Knob (Stacked + Ticks)</pill>\n\n"
        "Compact standalone potentiometer with perimeter graduation ticks and bottom readout.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Drag</key> / <key>Wheel</key> on dial | Adjust trim (`0.00..1.00`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
        "| <key>%s</key>+<key>Wheel</key> | Coarse sweep (`4.0x`) |\n"
        "| Click **Input Trim** label | Toggle this tooltip ON/OFF |",
        KeyFineName(), KeyCoarseName());

    ImGui::SameLine(0.0f, 24.0f);
    ImGui::DimmerKnob("Panel Dimmer", &st.dimmer_panel, 0.05f, 1.0f, 0.80f, "%.0f%%");
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Panel Dimmer** <pill=warning>Two-Step OFF Detente</pill>\n\n"
        "Protects flight instrumentation from accidental power-off during rapid dimming.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Wheel</key> Down | Stops firmly at `5%%` minimum active |\n"
        "| Extra <key>Wheel</key> Down | Snaps across detente into amber **OFF** |\n"
        "| <key>Wheel</key> Up from **OFF** | Snaps back to `5%%` active power |\n"
        "| <key>Dbl-Click</key> dial | Toggle between `80%%` default and **OFF** |\n"
        "| Click **Panel Dimmer** label | Toggle this tooltip ON/OFF |");
#else
    RenderDisabledBanner("Rotary Knobs", "IMGEE_DISABLE_KNOBS");
#endif
}

// ----------------------------------------------------------------------------
// Tab 3: Menus & Links
// ----------------------------------------------------------------------------

inline void RenderTabMenusPulldownsLinks(ImGeeDemoState& st) {
    (void)st;
    static const DemoHeaderTag kPullTags[] = {
        { DemoTag_Badge, "Scroll Pass-Through Closed", 1,
          "**UX Manifesto Tenet V: Container Respect**\nWhen closed, hovering this pulldown and rolling the mouse wheel passes cleanly through to the parent scroll container -- never hijacking page scrolling." },
        { DemoTag_Badge, "Lens UI Open", 1,
          "**UX Manifesto Tenet III: Lens UI Focus Latching**\nWhen open, rolling the wheel steps in Natural List Order (`down = +1`) and latches tooltips to the active item with `> 6px` deliberate-motion hysteresis." }
    };
    DemoSectionHeader(st, "SelectPulldown", kPullTags, 2);
#if defined(IMGUI_POPUP_MENUS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_POPUP_MENUS)
    static const char* const kCamModes[4] = { "Cockpit Pilot", "External Circle", "Control Tower", "Wing Spot" };
    static const char* const kCamTips[4]  = {
        "**Cockpit Pilot**\n3-D flight deck camera.",
        "**External Circle**\nExterior orbit tracking view.",
        "**Control Tower**\nNearest airport tower camera.",
        "**Wing Spot**\nFuselage-mounted wing camera."
    };
    ImGui::SelectPulldownMD("##demo_pulldown", &st.pulldown_cam, kCamModes, 4, kCamTips, 200.0f,
                            ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left, true);
    DemoTooltip(st,
        "**Camera Mode** <pill=primary>SelectPulldownMD</pill>\n\n"
        "| State | Wheel / Pointer Behavior |\n"
        "| :--- | :--- |\n"
        "| **Closed** | Wheel passes safely through to parent scroll container |\n"
        "| **Open** | Wheel steps in Natural List Order (`down = +1`, wraps) |\n"
        "| **Lens UI** | Tooltips latch to active item until mouse moves `> 6px` |");
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::TextDisabled("Active: %s", kCamModes[st.pulldown_cam]);

    ImGui::Spacing();
    static const DemoHeaderTag kStripTags[] = {
        { DemoTag_Pill, "Click Once, Glide + Wheel", 1,
          "**Hover-Latching Menu Strip (`BeginMenuStrip` / `BeginStripMenu`)**\nClick any menu trigger once to open, glide horizontally across sibling triggers to switch popups instantaneously, or spin the mouse wheel inside an open popup to step rows and press <key>Enter</key> to activate." }
    };
    DemoSectionHeader(st, "Hover-Latching Menu Strip", kStripTags, 1);
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        const float strip_box_h = ImGui::GetFrameHeight() * 2.0f + style.ItemSpacing.y + style.WindowPadding.y * 2.0f + 4.0f;
        const bool strip_open_prev = ImGui::IsMenuStripOpen("##demo_bottom_strip");
        const ImVec2 pop_sz_prev   = ImGui::GetMenuStripLastPopupSize("##demo_bottom_strip");

        if (BeginChildCompat("##demo_strip_container", ImVec2(0.0f, strip_box_h), true,
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            SetWindowFontScaleCompat(st.content_zoom);
            // Compact inset header: Anchor segmented ToggleButtons on the left, live status on the right
            // (placed ABOVE the strip triggers so BelowItem popups never cover the status readout)
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Anchor:");
            ImGui::SameLine(0.0f, 6.0f);
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS)
            static const char* const kAnchorTips[2] = {
                "**AboveItem Anchor**\nOpens strip menus upward -- ideal for bottom status bars and HUD control strips.",
                "**BelowItem Anchor**\nOpens strip menus downward -- ideal for top window menu bars."
            };
            ImGui::ToggleButtons("##strip_anchor_mode", &st.strip_anchor_below, "AboveItem", "BelowItem",
                                 ImVec2(0.0f, 0.0f), kAnchorTips);
#else
            DemoRadioButton("AboveItem##strip_dir", &st.strip_anchor_below, 0);
            DemoTooltip(st, "**AboveItem Anchor**\nOpens strip menus upward -- ideal for bottom status bars and HUD control strips.");
            ImGui::SameLine(0.0f, 10.0f);
            DemoRadioButton("BelowItem##strip_dir", &st.strip_anchor_below, 1);
            DemoTooltip(st, "**BelowItem Anchor**\nOpens strip menus downward -- ideal for top window menu bars.");
#endif
            MaybeNotifyAutoDefeat(st);

            char status_buf[128];
            std::snprintf(status_buf, sizeof(status_buf), "Latched: %s  |  Popup: %.0fx%.0f  |  Actions: %d",
                          strip_open_prev ? "YES" : "no", pop_sz_prev.x, pop_sz_prev.y, st.strip_action_cnt);
            const float status_w = ImGui::CalcTextSize(status_buf).x;
            ImGui::SameLine(0.0f, 12.0f);
            const float rem_x = ImGui::GetContentRegionAvail().x;
            if (rem_x > status_w) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (rem_x - status_w));
            }
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", status_buf);

            // Unified horizontal menu strip row
            ImGui::MenuStripConfig stripCfg;
            stripCfg.anchor         = st.strip_anchor_below ? ImGuiPopupAnchor_BelowItem : ImGuiPopupAnchor_AboveItem;
            stripCfg.align          = ImGuiPopupAlign_Left;
            stripCfg.dynamicCursors = ImGui::GetDynamicCursorsEnabled();

            if (ImGui::BeginMenuStrip("##demo_bottom_strip", &stripCfg)) {
                if (ImGui::BeginStripMenu("View", "**View Modes**\nClick to open, glide across siblings, or wheel-step rows + <key>Enter</key>.")) {
                    if (DemoMenuItem("Cockpit")) { st.strip_action_cnt++; st.last_action_note = "Strip -> View / Cockpit"; }
                    DemoTooltip(st, "**Cockpit View**\nSwitch to interior 3-D flight deck.");
                    if (DemoMenuItem("Chase"))   { st.strip_action_cnt++; st.last_action_note = "Strip -> View / Chase"; }
                    DemoTooltip(st, "**Chase View**\nTrail directly behind the aircraft tail.");
                    if (DemoMenuItem("Tower"))   { st.strip_action_cnt++; st.last_action_note = "Strip -> View / Tower"; }
                    DemoTooltip(st, "**Tower View**\nObserve from the nearest airfield control tower.");
                    ImGui::EndStripMenu();
                }
                if (ImGui::BeginStripMenu("Tracking", "**Tracking Targets**\nSwitch active camera target.")) {
                    if (DemoMenuItem("User Aircraft")) { st.strip_action_cnt++; st.last_action_note = "Strip -> Tracking / User"; }
                    DemoTooltip(st, "**User Aircraft**\nLock tracking onto your own aircraft.");
                    if (DemoMenuItem("Nearest AI"))    { st.strip_action_cnt++; st.last_action_note = "Strip -> Tracking / AI"; }
                    DemoTooltip(st, "**Nearest AI**\nTrack the closest AI or multiplayer traffic target.");
                    ImGui::EndStripMenu();
                }
                if (ImGui::BeginStripMenu("Quick Actions", "**Quick Commands**\nOne-click camera utilities.")) {
                    if (DemoMenuItem("Reset Camera")) { st.strip_action_cnt++; st.last_action_note = "Strip -> Reset Camera"; }
                    DemoTooltip(st, "**Reset Camera**\nReturn camera orientation to calibrated default.");
                    if (DemoMenuItem("Center View"))  { st.strip_action_cnt++; st.last_action_note = "Strip -> Center View"; }
                    DemoTooltip(st, "**Center View**\nRe-center horizon and heading on target.");
                    ImGui::EndStripMenu();
                }
                if (ImGui::BeginStripMenu("Locked", "**Disabled Trigger**\nDemonstrates an inactive strip menu slot.", false)) {
                    (void)DemoMenuItem("Unreachable");
                    ImGui::EndStripMenu();
                }
                ImGui::EndMenuStrip();
            }
        }
        ImGui::EndChild();
    }
#else
    RenderDisabledBanner("Popup Menus & Menu Strip", "IMGEE_DISABLE_POPUP_MENUS");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kLinkTags[] = {
        { DemoTag_Badge, "Hand Cursor + Click-Toggle", 2,
          "**Zero-Inert-Arrow `*Link` Wrappers**\nDrop-in replacements for ImGui buttons, text, checkboxes, radios, and menu items. Testing the return value in `if (...)` runs your action and dismisses tooltips; calling standalone lets clicking toggle a trailing `TimedTooltip` ON/OFF." }
    };
    DemoSectionHeader(st, "Clickable Links & Clipboard Copy Chasers", kLinkTags, 1);
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS)
    if (ImGui::ButtonLink("Execute Action")) {
        st.link_click_cnt++;
        char note[96];
        std::snprintf(note, sizeof(note), "ButtonLink clicked #%d (action ran & dismissed any active tooltip).", st.link_click_cnt);
        st.last_action_note = note;
    }
    DemoTooltip(st, "**Action Button (`ButtonLink`)**\nShows `Hand` cursor on hover; testing its return value runs your handler (incrementing the counter) and dismisses any open tooltip.");
    ImGui::SameLine(0.0f, 8.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Clicks: %d", st.link_click_cnt);
    ImGui::SameLine(0.0f, 16.0f);
    {
        ImGui::AlignTextToFramePadding();
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
        const float font_size = ImGui::GetFontSize();
        const float icon_sz   = std::round(font_size * 0.94f);
        const float space_w   = (std::max)(1.0f, ImGui::CalcTextSize(" ").x);
        const int   pad_sp    = (std::max)(3, static_cast<int>(std::ceil((icon_sz + 5.0f) / space_w)));
        std::string padded(static_cast<size_t>(pad_sp), ' ');
        padded += "Click or hover for info";
        ImGui::TextLinkUnformatted(padded.c_str());
        const ImVec2 r_min = ImGui::GetItemRectMin();
        const ImVec2 r_max = ImGui::GetItemRectMax();
        const ImU32 icon_col = ImGui::GetColorU32(ImGuiCol_Text);
        ImGui::DrawVectorIcon(ImGui::GetWindowDrawList(),
                              ImVec2(std::floor(r_min.x), std::floor(r_min.y + (r_max.y - r_min.y - icon_sz) * 0.5f)),
                              icon_sz, icon_col, "info");
#else
        ImGui::TextLinkUnformatted("Click or hover for info");
#endif
        DemoTooltip(st, "**Standalone Info Link (`TextLink`)**\nCalling `TextLink` without testing its return value turns clicking into an instant `TimedTooltip` ON/OFF toggle -- compare with `Execute Action` on the left!");
    }

    ImGui::CheckboxLink("Enable Autothrottle", &st.chk_link_val);
    DemoTooltip(st, "**Autothrottle (`CheckboxLink`)**\nDrop-in checkbox with active `Hand` cursor affordance.");
    ImGui::SameLine(0.0f, 16.0f);
    ImGui::RadioButtonLink("NAV 1", &st.radio_link_val, 0);
    DemoTooltip(st, "**NAV 1 (`RadioButtonLink`)**\nSelects primary navigation receiver with active `Hand` cursor.");
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::RadioButtonLink("NAV 2", &st.radio_link_val, 1);
    DemoTooltip(st, "**NAV 2 (`RadioButtonLink`)**\nSelects secondary navigation receiver with active `Hand` cursor.");
#else
    RenderDisabledBanner("Clickable Links", "IMGEE_DISABLE_CLICKABLE_LINKS");
#endif

#if defined(IMGUI_COPY_BUTTON_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_COPY_BUTTON)
    ImGui::Spacing();
    ImGui::SetNextItemWidth(240.0f);
    ImGui::InputText("Route", st.copy_input_buf, sizeof(st.copy_input_buf));
    DemoTooltip(st, "**Flight Plan Route (`InputText`)**\nEdit the route string, then click the adjacent `CopyBufferButton` to copy it straight to your clipboard -- works unconditionally even before focusing the field.");
    ImGui::SameLine();
    ImGui::CopyBufferButton("##demo_copy_route", st.copy_input_buf, 1.5f, ImVec2(0.0f, 0.0f),
                            "**Copy Route (`CopyBufferButton`)**\nUnconditionally copies the **Route** buffer to your clipboard (even when the text field has not been focused yet).");

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Version:");
    ImGui::SameLine(0.0f, 8.0f);
#if defined(IMGUI_BADGES_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_BADGES)
    ImGui::Pill("ImGee v" IMGEE_VERSION, ImGui::ImGuiBadgeVariant_Primary);
    DemoTooltip(st, "**Explicit Copy Target**\nPaired with standalone `CopyButton` on the right to copy any static or computed string without needing an `InputText`.");
#else
    ImGui::TextDisabled("ImGee v" IMGEE_VERSION);
#endif
    ImGui::SameLine(0.0f, 8.0f);
    ImGui::CopyButton("##demo_copy_ver", "ImGee v" IMGEE_VERSION, 1.5f, ImVec2(0.0f, 0.0f),
                      "**Copy Version (`CopyButton`)**\nCopies `ImGee v" IMGEE_VERSION "` directly to your clipboard with 1.5s visual confirmation.");
#else
    RenderDisabledBanner("Copy Buttons", "IMGEE_DISABLE_COPY_BUTTON");
#endif
}

// ----------------------------------------------------------------------------
// Tab 4: Tooltips & Badges
// ----------------------------------------------------------------------------

inline void RenderTabTooltipsBadgesSpinners(ImGeeDemoState& st) {
    static const DemoHeaderTag kTipTags[] = {
        { DemoTag_Pill, "Anti-Distraction Dwell & Timing", 1,
          "**UX Manifesto Tenet VI: Stationary TimedTooltips**\nDeliberate hover dwell prevents flashing while sweeping the mouse across dense panels; auto-dismiss keeps forgotten tooltips from obstructing instruments." }
    };
    DemoSectionHeader(st, "Stationary TimedTooltips", kTipTags, 1);
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
    ImGui::SetNextItemWidth(160.0f);
    DemoSliderInt("Dwell (frames)##tt_dwell", &st.tooltip_delay_frames, st.default_tooltip_delay_frames, 6, 90);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st, "**Tooltip Dwell Delay**\nFrames to hover before a `TimedTooltip` opens (`6..90` floor; `< 0` e.g. `-1` in C++/Lua selects click-only mode). Applies live across all 8 Demo tabs.");
    ImGui::SameLine(0.0f, 14.0f);
    ImGui::SetNextItemWidth(170.0f);
    DemoSliderInt("Max Display (frames)##tt_max", &st.tooltip_max_display_frames, st.default_tooltip_max_frames, 60, 1800);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st, "**Tooltip Max Display Duration**\nBaseline auto-dismiss timer in frames; automatically scales down for short 1-2 line tips and up for tall multi-paragraph manuals.");
    ImGui::SameLine(0.0f, 12.0f);
    if (DemoButton("Reset Defaults##tt_reset")) {
        const ImGui::TimedTooltip::TooltipConfig& defTip = ImGui::TimedTooltip::GetCurrentTooltipConfig();
        const int clamped_dwell = (defTip.hover_delay_cycles < 6) ? 25 : (std::min)(90, defTip.hover_delay_cycles);
        st.tooltip_delay_frames         = clamped_dwell;
        st.tooltip_max_display_frames   = defTip.max_display_cycles;
        st.default_tooltip_delay_frames = clamped_dwell;
        st.default_tooltip_max_frames   = defTip.max_display_cycles;
        ImGui::TimedTooltip::ClearActiveTooltip();
        st.last_action_note = "Reset TimedTooltip dwell and max display to active host defaults.";
    }
    DemoTooltip(st, "**Reset Tooltip Timing**\nRestores dwell delay and max display duration to your host app's active defaults.");
#endif

    DemoPassiveButton("Hover for Rich Markdown TimedTooltip");
    DemoTooltip(st,
        "**Stationary TimedTooltip** <badge=info>Markdown</badge>\n\n"
        "Waits for a brief dwell (`%d` frames) before appearing, auto-dismisses after `%d` frames, "
        "anchors cleanly without cursor-chasing jitter, and clamps inside viewport bounds.\n\n"
        "| Behavior | Active Setting |\n"
        "| :--- | :--- |\n"
        "| Dwell delay | `%d` frames |\n"
        "| Auto-dismiss | `%d` frames |\n"
        "| Markdown engine | Tables, `<badge>`, `<pill>`, `<key>`, `:icon:` |",
        st.tooltip_delay_frames, st.tooltip_max_display_frames,
        st.tooltip_delay_frames, st.tooltip_max_display_frames);

#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
    ImGui::SameLine(0.0f, 14.0f);
    DemoPassiveIconButton("info", "Click-to-Toggle Tooltip Chaser", "##demo_tt_chaser_btn");
    DemoTooltipLink(st,
        "**Click-to-Toggle (`TextMDLink`)**\n\n"
        "Hovering shows after dwell (`%d` frames); clicking shows immediately or dismisses cleanly.",
        st.tooltip_delay_frames);

    // --- InfoCard 3-Preset Palettes, Filleted Folder-Tab Header & Interactive InfoBox (v1.8.0) ---
    ImGui::Spacing();
    static const DemoHeaderTag kInfoCardTags[] = {
        { DemoTag_Pill, "v1.8.0 InfoCard + InfoBox", 1,
          "**`InfoCard` + `InfoBox` (`v1.8.0`)**\n3 curated card palettes (`StickyNote`, `InfoNote`, `IdeInspector`), optional filleted folder-tab header (`InfoCardHeader`), and explicit-lifecycle interactive `InfoBox` cards with `[X]` close, `Esc`, and outside-click dismissal." }
    };
    DemoSectionHeader(st, "InfoCard Palettes, Folder-Tab Header & Interactive InfoBox", kInfoCardTags, 1);
    {
        auto makeDemoPresetTip = [&](ImGui::InfoCardPreset preset) {
            ImGui::TimedTooltip::TooltipConfig tc = ImGui::TimedTooltip::TooltipConfig::FromPreset(preset);
            tc.hover_delay_cycles = st.tooltip_delay_frames;
            tc.max_display_cycles = st.tooltip_max_display_frames;
            return tc;
        };

        // 1. Sticky Note preset trigger
        DemoPassiveButton("Sticky Note Preset##ic_sticky");
        {
            ImGui::TimedTooltip::TooltipConfig tc = makeDemoPresetTip(ImGui::InfoCardPreset::StickyNote);
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
            ImGui::TimedTooltip::TextMDLink(&tc,
                "**Sticky Note (`InfoCardPreset::StickyNote`)**\n\n"
                "Classic warm yellow (`#FFF299`) with crisp black ink -- the default `TimedTooltip` palette.");
#else
            ImGui::TimedTooltip::TextLink(&tc, "Sticky Note (InfoCardPreset::StickyNote): Classic warm yellow card.");
#endif
        }

        // 2. Info Note preset + live Filleted Folder-Tab Header
        ImGui::SameLine();
        DemoPassiveButton("Info Note + Folder Tab##ic_infonote");
        {
            ImGui::TimedTooltip::TooltipConfig tc = makeDemoPresetTip(ImGui::InfoCardPreset::InfoNote);
            tc.header.badge_text         = "S";
            tc.header.icon_name          = "plane";
            tc.header.title              = "rudder_trim_helper.lua";
            tc.header.right_status_badge = "ACTIVE";
            tc.header.right_status_bg    = ImVec4(0.13f, 0.55f, 0.30f, 1.0f);
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
            ImGui::TimedTooltip::TextMDLink(&tc,
                "**Info Note (`InfoCardPreset::InfoNote`)**\n\n"
                "Cool ice-slate light card with a filleted folder-tab title, origin badge, icon, and top-right status pill.");
#else
            ImGui::TimedTooltip::TextLink(&tc, "Info Note (InfoCardPreset::InfoNote): Cool ice-slate light card with folder-tab header.");
#endif
        }

        // 3. IDE Inspector preset + live Filleted Folder-Tab Header + Status Subtext
        ImGui::SameLine();
        DemoPassiveButton("IDE Inspector + Folder Tab##ic_inspector");
        {
            ImGui::TimedTooltip::TooltipConfig tc = makeDemoPresetTip(ImGui::InfoCardPreset::IdeInspector);
            tc.header.badge_text           = "A";
            tc.header.badge_bg             = ImVec4(0.427f, 0.157f, 0.851f, 1.0f);
            tc.header.icon_name            = "gear";
            tc.header.title                = "cockpit_hud_overlay.lua";
            tc.header.right_status_badge   = "WINDOW HIDDEN";
            tc.header.right_status_subtext = "Hidden by script";
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
            ImGui::TimedTooltip::TextMDLink(&tc,
                "**IDE Inspector (`InfoCardPreset::IdeInspector`)**\n\n"
                "Deep navy-slate dark card with steel-blue border, crisp off-white ink, and tucked status subtext.");
#else
            ImGui::TimedTooltip::TextLink(&tc, "IDE Inspector (InfoCardPreset::IdeInspector): Deep navy-slate dark card.");
#endif
        }

        // 4. Interactive InfoBox switcher + trigger button
        static const char* const kInfoBoxPresetNames[] = { "Sticky Note", "Info Note", "IDE Inspector" };
        ImGui::SetNextItemWidth(145.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO)
        ImGui::MouseWheelCombo("InfoBox Palette##ib_preset", &st.infobox_preset_idx, kInfoBoxPresetNames, 3, -1, true);
#else
        ImGui::Combo("InfoBox Palette##ib_preset", &st.infobox_preset_idx, kInfoBoxPresetNames, 3);
#endif
        DemoTooltip(st, "**InfoBox Palette Preset**\nChoose which `InfoCardPreset` the interactive `InfoBox` uses when opened.");
        ImGui::SameLine(0.0f, 10.0f);
        if (DemoButton(st.infobox_open ? "Close Interactive InfoBox##ib_btn" : "Open Interactive InfoBox##ib_btn")) {
            st.infobox_open = !st.infobox_open;
            st.last_action_note = st.infobox_open ? "Opened interactive InfoBox card." : "Closed interactive InfoBox card.";
        }
        DemoTooltip(st, "**Interactive `ImGui::ShowInfoBoxMD()`**\nOpens a persistent, clickable/copyable Markdown card anchored to this button. Dismiss with `[X]`, `Esc`, or clicking outside.");

        if (st.infobox_open) {
            const ImGui::InfoCardPreset chosen_preset =
                (st.infobox_preset_idx == 0) ? ImGui::InfoCardPreset::StickyNote
                : (st.infobox_preset_idx == 1) ? ImGui::InfoCardPreset::InfoNote
                                               : ImGui::InfoCardPreset::IdeInspector;
            ImGui::InfoBoxConfig ib_cfg = ImGui::InfoBoxConfig::FromPreset(chosen_preset);
            ib_cfg.header.badge_text         = "DOC";
            ib_cfg.header.icon_name          = "info";
            ib_cfg.header.title              = "Interactive InfoBox";
            ib_cfg.header.right_status_badge = "PINNED";
            ib_cfg.header.right_status_bg    = ImVec4(0.15f, 0.50f, 0.34f, 1.0f);
            ib_cfg.show_close_button         = true;
            ib_cfg.dismiss_on_outside_click  = true;
            ib_cfg.dismiss_on_escape         = true;
            ib_cfg.interactive               = true;
            ImGui::ShowInfoBoxMD(
                "##demo_infobox_card",
                &st.infobox_open,
                "Unlike hover-driven `TimedTooltip`, an **`InfoBox`** stays open for reading, clicking links, or copying snippets:\n\n"
                "```cpp\n"
                "auto cfg = ImGui::InfoBoxConfig::FromPreset(ImGui::InfoCardPreset::InfoNote);\n"
                "ImGui::ShowInfoBoxMD(\"##tip\", &open, \"**Hello** `InfoBox`!\", cfg);\n"
                "```\n\n"
                "Dismiss via top-right **[X]**, <key>Esc</key>, or clicking outside.",
                ib_cfg);
        }
    }
#else
    ImGui::SameLine();
    RenderDisabledBanner("TimedTooltip", "IMGEE_DISABLE_TIMED_TOOLTIP");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kBadgeTags[] = {
        { DemoTag_Badge, "Theme-Adaptive", 1,
          "**ITU-R BT.601 Auto-Contrast**\nBadges, pills, and 3D keycaps compute perceived background luminance automatically so foreground labels remain legible across Charcoal, Rusty, and Paper Light." }
    };
    DemoSectionHeader(st, "Status Badges, Pills & Keycaps", kBadgeTags, 1);
#if defined(IMGUI_BADGES_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_BADGES)
    ImGui::Badge("DEFAULT", ImGui::ImGuiBadgeVariant_Default);
    DemoTooltip(st, "**Default Badge**\nNeutral status tag adapting automatically to dark or light themes.");
    ImGui::SameLine();
    ImGui::Badge("PRIMARY", ImGui::ImGuiBadgeVariant_Primary);
    DemoTooltip(st, "**Primary Badge**\nAccent callout for active modes or highlighted metadata.");
    ImGui::SameLine();
    ImGui::Badge("SUCCESS", ImGui::ImGuiBadgeVariant_Success);
    DemoTooltip(st, "**Success Badge**\nNominal / healthy status indicator (`ok` alias in Markdown).");
    ImGui::SameLine();
    ImGui::Badge("WARNING", ImGui::ImGuiBadgeVariant_Warning);
    DemoTooltip(st, "**Warning Badge**\nAdvisory caution indicator (`warn` alias in Markdown).");
    ImGui::SameLine();
    ImGui::Badge("DANGER",  ImGui::ImGuiBadgeVariant_Danger);
    DemoTooltip(st, "**Danger Badge**\nAlert / fault indicator (`error` / `critical` alias in Markdown).");

    ImGui::Pill("v" IMGEE_VERSION, ImGui::ImGuiBadgeVariant_Primary);
    DemoTooltip(st, "**Version Pill (`ImGui::Pill`)**\nRounded capsule tag for version numbers and build identifiers.");
    ImGui::SameLine();
    ImGui::PillNamed("check", "SYNCED", ImVec4(0.15f, 0.68f, 0.35f, 1.0f));
    DemoTooltip(st, "**Icon Pill (`PillNamed`)**\nCombines a procedural vector icon (`check`) with a rounded semantic pill.");
    ImGui::SameLine();
    ImGui::PillNamed("plane", "AIRBORNE", ImVec4(0.20f, 0.52f, 0.90f, 1.0f));
    DemoTooltip(st, "**Icon Pill (`PillNamed`)**\nPairs the procedural `plane` icon with a live flight-state capsule.");

    ImGui::TextUnformatted("Shortcuts:");
    ImGui::SameLine();
    ImGui::Key("Enter");
    DemoTooltip(st, "**Keycap (`ImGui::Key`)**\nStyled keyboard shortcut badge (`<key>`, alias `<kbd>`) -- confirms selection or advances to the next search match.");
    ImGui::SameLine();
    ImGui::Key("Shift+Enter");
    DemoTooltip(st, "**Keycap (`ImGui::Key`)**\nSteps backward to the previous search match.");
    ImGui::SameLine();
    ImGui::Key("Esc");
    DemoTooltip(st, "**Keycap (`ImGui::Key`)**\nDismisses popups or releases search input focus.");
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::Key("Alt");
    DemoTooltip(st, "**Keycap (`ImGui::Key`)**\nModifier key paired with a procedural vector arrow keycap.");
    ImGui::SameLine(0.0f, 3.0f);
    ImGui::TextUnformatted("+");
    ImGui::SameLine(0.0f, 3.0f);
    ImGui::Key("\xE2\x86\x91");
    DemoTooltip(st, "**Vector Arrow Keycap (`ImGui::Key(\"↑\")`)**\n`ImGui::Key` (alias `Kbd`) automatically rescues `↑`, `↓`, `←`, `→` into crisp straight vector arrows (`arrow-up`/`down`/`left`/`right`).");
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::Key("Shift+:up-arrow:");
    DemoTooltip(st, "**Mixed Text + Inline Vector Icon (`ImGui::Key(\"Shift+:up-arrow:\")`)**\nCombines text and inline procedural icons with tight optical horizontal advance so arrows sit cleanly next to `+`.");
    ImGui::SameLine(0.0f, 10.0f);
    {
        const ImVec4 whiteBg(0.96f, 0.97f, 0.99f, 1.0f);
        const ImVec4 blackFg(0.10f, 0.12f, 0.15f, 1.0f);
        ImGui::Key("Space", whiteBg, &blackFg);
        DemoTooltip(st, "**Custom-Colored Keycap (`<key bg=white fg=black>Space</key>`)**\n`ImGui::Key` supports custom background/foreground colors and semantic variants with automatic 3D bevel derivation.");
    }
    ImGui::SameLine(0.0f, 6.0f);
    ImGui::Key("Abort", ImGui::ImGuiBadgeVariant_Danger);
    DemoTooltip(st, "**Semantic Variant Keycap (`<key=danger>Abort</key>`)**\nShares the same semantic palette (`primary`, `success`, `warning`, `danger`, `info`) as `Badge` and `Pill`.");
#else
    RenderDisabledBanner("Badges, Pills & Keycaps", "IMGEE_DISABLE_BADGES");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kSpinTags[] = {
        { DemoTag_Badge, "Vector Geometry", 1,
          "**Zero-Texture Procedural Dials**\nRendered directly via `ImDrawList` paths -- crisp at any zoom or DPI with zero sprite sheets or font glyphs." }
    };
    DemoSectionHeader(st, "Procedural Spinners & Radial Countdown Dials", kSpinTags, 1);
#if defined(IMGUI_SPINNERS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_SPINNERS)
    if (st.timer_running) {
        st.timer_elapsed += ImGui::GetIO().DeltaTime;
        if (st.timer_elapsed > st.timer_duration) {
            st.timer_elapsed = 0.0f;
        }
    }
    const float remaining_sec  = (std::max)(0.0f, st.timer_duration - st.timer_elapsed);
    const float remaining_frac = (st.timer_duration > 0.0f) ? (remaining_sec / st.timer_duration) : 0.0f;

    ImGui::Spinner("Syncing navdata...");
    DemoTooltip(st, "**Activity Spinner (`ImGui::Spinner`)**\nProcedural arc spinner requiring zero textures or sprite sheets.");
    ImGui::SameLine(0.0f, 20.0f);
    ImGui::RadialTimer("Approach Leg", remaining_frac);
    DemoTooltip(st, "**Radial Progress Dial (`ImGui::RadialTimer`)**\nDisplays remaining fraction (`%.0f%%`) around a crisp vector ring.", remaining_frac * 100.0f);
    ImGui::SameLine(0.0f, 20.0f);
    ImGui::CountdownTimer("Auto-Dismiss", remaining_sec, st.timer_duration);
    DemoTooltip(st, "**Countdown Dial (`ImGui::CountdownTimer`)**\nShows remaining seconds (`%.1fs / %.0fs`) with automatic urgency tinting.", remaining_sec, st.timer_duration);

    if (DemoButton(st.timer_running ? "Pause Timer" : "Resume Timer")) {
        st.timer_running = !st.timer_running;
        st.last_action_note = st.timer_running ? "Resumed countdown dials." : "Paused countdown dials.";
    }
    DemoTooltip(st, "**Pause / Resume Timer**\nFreezes or resumes the live radial and countdown dials above.");
    ImGui::SameLine();
    if (DemoButton("Reset Timer")) {
        st.timer_elapsed = 0.0f;
        st.last_action_note = "Reset countdown timer to 0.0s.";
    }
    DemoTooltip(st, "**Reset Timer**\nResets elapsed countdown time back to `0.0s`.");
#else
    RenderDisabledBanner("Spinners & Dials", "IMGEE_DISABLE_SPINNERS");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kToastTags[] = {
        { DemoTag_Pill, "Priority-Gated Growl Alerts", 1,
          "**Interactive `ImGui::ToastManager` (`v1.8.0`)**\nWall-clock TTL with hover-to-pause, priority preemption, explicit left-side `[X]` **Dismiss** (never runs `on_click`) vs. body **Consume** (fires `on_click` safely after popping all ImGui scopes), and opaque Glass readability." }
    };
    DemoSectionHeader(st, "Interactive Toast Alerts (ToastManager)", kToastTags, 1);
#if defined(IMGUI_TOAST_H) && !defined(IMGEE_DISABLE_TOAST) && !defined(CONTRIB_DISABLE_TOAST)
    {
        auto postDemoToast = [&](const char* title, const char* body, ImGui::ToastSeverity sev,
                                 int prio, float dur, const char* hint, const char* dedupe) {
            ImGui::ToastRequest req;
            req.title          = title;
            req.body           = body;
            req.severity       = sev;
            req.priority       = prio;
            req.duration_sec   = dur;
            req.pause_on_hover = true;
            req.use_markdown   = st.toast_use_markdown;
            req.action_hint    = hint ? hint : "";
            req.dedupe_key     = dedupe ? dedupe : "";
            std::string title_copy(title);
            req.on_click       = [&st, title_copy]() {
                ++st.toast_consumed_cnt;
                st.last_action_note = "Consumed toast (on_click fired): " + title_copy;
            };
            const uint64_t tid = st.toast_mgr.Post(std::move(req));
            if (tid == 0) {
                ++st.toast_dropped_cnt;
                st.last_action_note = "Priority-gated: dropped lower-priority toast while higher-priority alert is active.";
            } else {
                st.last_action_note = "Posted toast: " + title_copy;
            }
        };

        if (DemoButton("Info (P0)##toast_info")) {
            postDemoToast("Navdata Synced",
                          st.toast_use_markdown
                              ? "Updated **248** waypoints for <badge=info>AIRAC</badge> cycle."
                              : "Updated 248 waypoints for AIRAC cycle.",
                          ImGui::ToastSeverity::Info, 0, 5.0f,
                          "Click card body to Consume, or [X] to Dismiss", "demo_info");
        }
        DemoTooltip(st, "**Post Info Toast (`priority = 0`)**\nDropped automatically if a higher-priority Warning or Error alert is active.");
        ImGui::SameLine();
        if (DemoButton("Success (P0)##toast_ok")) {
            postDemoToast("Flight Plan Saved",
                          st.toast_use_markdown
                              ? "Exported `KLAX-KSFO.fms` cleanly (<badge=success>OK</badge>)."
                              : "Exported KLAX-KSFO.fms cleanly.",
                          ImGui::ToastSeverity::Success, 0, 5.0f,
                          "Click body to open summary (Consume)", "demo_success");
        }
        DemoTooltip(st, "**Post Success Toast (`priority = 0`)**\nShows green accent stripe and pauses countdown while hovered.");
        ImGui::SameLine();
        if (DemoButton("Warning (P10)##toast_warn")) {
            postDemoToast("Crosswind Advisory",
                          st.toast_use_markdown
                              ? "Runway **25L** reporting `24G31KT` -- verify landing limits."
                              : "Runway 25L reporting 24G31KT -- verify landing limits.",
                          ImGui::ToastSeverity::Warning, 10, 6.0f,
                          "Click body to acknowledge (Consume) or [X] to Dismiss", "demo_warn");
        }
        DemoTooltip(st, "**Post Warning Toast (`priority = 10`)**\nPreempts lower-priority Info/Success toasts and blocks P0 alerts until cleared.");
        ImGui::SameLine();
        if (DemoButton("Error (P20)##toast_err")) {
            postDemoToast("Runway Approaching",
                          st.toast_use_markdown
                              ? "**APPROACHING RWY 24R** -- *1,200 ft remaining*."
                              : "APPROACHING RWY 24R -- 1,200 ft remaining.",
                          ImGui::ToastSeverity::Error, 20, 7.0f,
                          "Click body to inspect checklist (Consume)", "demo_err");
        }
        DemoTooltip(st, "**Post Error Toast (`priority = 20`)**\nHighest-priority Growl alert; blocks lower-priority posts until dismissed or expired.");
        ImGui::SameLine();
        if (DemoButton("Sticky (P5)##toast_sticky")) {
            postDemoToast("Sticky Alert (No TTL)",
                          "Remains visible indefinitely (`duration_sec = 0.0f`) until you click **[X]** (Dismiss) or the body (Consume).",
                          ImGui::ToastSeverity::Info, 5, 0.0f,
                          "Sticky -- [X] Dismiss vs. Body Consume", "demo_sticky");
        }
        DemoTooltip(st, "**Post Sticky Toast (`duration_sec = 0.0f`)**\nNever expires on a timer; test explicit `[X]` Dismiss vs. Body Consume.");

        if (DemoButton("Test Priority Gate (P0)##toast_gate")) {
            postDemoToast("Routine Status Ping",
                          "Priority 0 ping -- dropped whenever a P5/P10/P20 alert is active!",
                          ImGui::ToastSeverity::Info, 0, 4.0f,
                          "Click to Consume", "");
        }
        DemoTooltip(st, "**Test Priority Preemption**\nPosts a `priority = 0` toast; if a Warning (P10), Error (P20), or Sticky (P5) toast is active, `Post()` returns `0` and increments the Dropped counter.");
        ImGui::SameLine();
        if (DemoButton("Dismiss Active##toast_dis1")) {
            if (st.toast_mgr.DismissActive()) {
                ++st.toast_dismissed_cnt;
                st.last_action_note = "Dismissed front toast via DismissActive() (on_click NOT invoked).";
            }
        }
        DemoTooltip(st, "**`DismissActive()`**\nClears the front active toast without firing `on_click`.");
        ImGui::SameLine();
        if (DemoButton("Dismiss All##toast_disall")) {
            const int prev = st.toast_mgr.ActiveCount();
            st.toast_mgr.DismissAll();
            if (prev > 0) {
                st.toast_dismissed_cnt += prev;
                st.last_action_note = "Cleared all active toasts via DismissAll().";
            }
        }
        DemoTooltip(st, "**`DismissAll()`**\nClears all active and queued toasts immediately.");

        DemoToggle("Stack Mode (max 3)##toast_stack", &st.toast_stack_mode);
        DemoTooltip(st, "**Stack Mode (`max_visible = 3`)**\nSwitch between classic single-slot Growl (`1`) and multi-alert stack (`3`).");
        ImGui::SameLine(0.0f, 14.0f);
        DemoToggle("Markdown Body##toast_md", &st.toast_use_markdown);
        DemoTooltip(st, "**Rich Markdown Bodies (`use_markdown`)**\nRenders toast body via `MarkdownExt` / `StyledText` when enabled.");

        ImGui::TextDisabled("Active: %d  |  Consumed (on_click): %d  |  Dismissed: %d  |  Priority-Dropped: %d",
                            st.toast_mgr.ActiveCount(), st.toast_consumed_cnt, st.toast_dismissed_cnt, st.toast_dropped_cnt);

        if (st.toast_mgr.HasActive()) {
            ImGui::Spacing();
            ImGui::ToastConfig tcfg;
            tcfg.max_visible           = st.toast_stack_mode ? 3 : 1;
            tcfg.min_width             = 280.0f;
            tcfg.max_width             = 460.0f;
            tcfg.force_opaque_backdrop = true;
            tcfg.show_progress_bar     = true;
            tcfg.show_dismiss_button   = true;
            tcfg.allow_body_consume    = true;
            tcfg.zoom_scale            = 1.0f;
            const int before_cnt       = st.toast_mgr.ActiveCount();
            const int before_consumed  = st.toast_consumed_cnt;
            st.toast_mgr.Render(tcfg);
            const int after_cnt        = st.toast_mgr.ActiveCount();
            if (after_cnt < before_cnt && st.toast_consumed_cnt == before_consumed) {
                st.toast_dismissed_cnt += (before_cnt - after_cnt);
            }
        }
    }
#else
    RenderDisabledBanner("ToastManager", "IMGEE_DISABLE_TOAST");
#endif

    // --- Ephemeral Ticker & ATC Captions (ImGui::TickerFeed, v1.8.0 Slice 4B-2) ---
    ImGui::Spacing();
    static const DemoHeaderTag kTickerTags[] = {
        { DemoTag_Pill, "v1.8.0 ChipShift / SmoothSweep / CaptionRoll", 1,
          "**Ephemeral Ticker & Closed Captions (`ImGui::TickerFeed`, `v1.8.0`)**\nUnified ring buffer supporting 4 modes (`ChipShift`, `SmoothSweep`, `CaptionRoll`, `VerticalStack`), tail-only chronological coalescing (`Count` `x 2` vs. `HoldDuration` `1.4s`), 0-vertex empty idle, VR laser-wand `1.75x` TTL stretch, and a scrollable `RenderHistoryLog()` catch-up drawer." }
    };
    DemoSectionHeader(st, "Ephemeral Ticker & ATC Captions (TickerFeed)", kTickerTags, 1);
#if defined(IMGUI_TICKER_H) && !defined(IMGEE_DISABLE_TICKER) && !defined(CONTRIB_DISABLE_TICKER)
    {
        static const char* const kTickerModes[4] = {
            "ChipShift (Screencast)",
            "SmoothSweep (ATIS Marquee)",
            "CaptionRoll (ATC Captions)",
            "VerticalStack"
        };
        static const char* const kTickerCatNames[3] = { "ABC", "ATIS", "ATC" };

        ImGui::SetNextItemWidth(205.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO)
        ImGui::MouseWheelCombo("Mode##tk_mode", &st.ticker_mode_idx, kTickerModes, 4, -1, true);
#else
        ImGui::Combo("Mode##tk_mode", &st.ticker_mode_idx, kTickerModes, 4);
#endif
        DemoTooltip(st, "**Ticker Display Mode**\nSwitch live between `ChipShift` (discrete screencast chips), `SmoothSweep` (continuous marquee), `CaptionRoll` (static wrapped ATC captions), and `VerticalStack`.");
        ImGui::SameLine(0.0f, 12.0f);
        DemoToggle("History Log##tk_hist_tog", &st.ticker_show_history);
        DemoTooltip(st, "**Toggle Catch-Up History Log (`RenderHistoryLog`)**\nOpens the scrollable timestamped log with category filter pills and Copy-All (clicking the live strip body also toggles this).");
        ImGui::SameLine(0.0f, 12.0f);
        DemoToggle("Drag Grip##tk_grip_tog", &st.ticker_show_grip);
        DemoTooltip(st, "**Show Drag Handle (`show_drag_handle`)**\nRenders the subtle grab pill excluded from strip-body clicks for live left-drag repositioning in `ImgTickerWindow`.");

        const double tk_now = ImGui::GetTime();
        if (DemoButton("ABC Zoom In (xN)##tk_cnt")) {
            ImGui::TickerItem it;
            it.label         = "<kbd>+</kbd> Zoom In";
            it.detail        = "A-Better-Camera discrete zoom step (click repeatedly within 1.5s to coalesce x 2, x 3)";
            it.coalesce_key  = "abc_zoom_in";
            it.repeat_style  = ImGui::TickerRepeatStyle::Count;
            it.category_mask = 0x01u;
            it.ttl_sec       = 5.0f;
            it.accent_color  = ImVec4(0.24f, 0.64f, 0.96f, 1.0f);
            st.ticker_feed.Push(std::move(it), tk_now);
            st.last_action_note = "Pushed ABC discrete command (Count coalescing).";
        }
        DemoTooltip(st, "**ABC Discrete Command (`TickerRepeatStyle::Count`)**\nClick multiple times within `1.5s` to coalesce cleanly into `x 2`, `x 3`; firing another command breaks coalescing to preserve chronological order.");

        ImGui::SameLine();
        const bool hold_clicked = DemoButton("ABC Pan (Hold)##tk_hold");
        const bool hold_active  = ImGui::IsItemActive();
        DemoTooltip(st, "**ABC Continuous Command (`TickerRepeatStyle::HoldDuration`)**\nClick or hold down to push continuous updates -- displays live hold duration (`0.4s`, `1.2s`) instead of noisy tick counts.");
        if (hold_clicked || (hold_active && (tk_now - st.ticker_hold_last_t) >= 0.12)) {
            st.ticker_hold_last_t = tk_now;
            ImGui::TickerItem it;
            it.label         = "<kbd>→</kbd> Pan Right";
            it.detail        = "Continuous camera pan nudge (HoldDuration coalescing)";
            it.coalesce_key  = "abc_pan_right";
            it.repeat_style  = ImGui::TickerRepeatStyle::HoldDuration;
            it.category_mask = 0x01u;
            it.ttl_sec       = 5.0f;
            it.accent_color  = ImVec4(0.18f, 0.78f, 0.45f, 1.0f);
            st.ticker_feed.Push(std::move(it), tk_now);
            if (hold_clicked) {
                st.last_action_note = "Pushed ABC held command (HoldDuration coalescing).";
            }
        }

        ImGui::SameLine();
        if (DemoButton("ATIS Sweep##tk_atis")) {
            st.ticker_mode_idx = 1; // SmoothSweep
            ImGui::TickerItem it;
            it.label         = "<badge bg=#0F5C4E fg=#FFFFFF>ATIS</badge> KLAX INFO BRAVO 1853Z WIND 250 AT 12 VIS 10 FEW025 TEMP 21 DEWPOINT 14 ALTIMETER 2998 ARRIVING RWY 24R 25L";
            it.detail        = "Automated Terminal Information Service broadcast";
            it.category_mask = 0x02u;
            it.ttl_sec       = 8.0f;
            it.accent_color  = ImVec4(0.10f, 0.68f, 0.56f, 1.0f);
            st.ticker_feed.Push(std::move(it), tk_now);
            st.last_action_note = "Pushed ATIS broadcast in SmoothSweep marquee mode.";
        }
        DemoTooltip(st, "**Fire ATIS Marquee (`SmoothSweep`)**\nSwitches to `SmoothSweep` and streams a continuous right-to-left ATIS bulletin clipped with zero scrollbar.");

        ImGui::SameLine();
        if (DemoButton("ATC Caption##tk_atc")) {
            static const char* const kAtcLines[4] = {
                "<badge bg=#1F4E79 fg=#FFFFFF>TWR</badge> N172SP, cleared for takeoff runway 28R, fly runway heading.",
                "<badge bg=#2B6CB0 fg=#FFFFFF>PILOT</badge> Cleared for takeoff runway 28R, runway heading, N172SP.",
                "<badge bg=#6B46C1 fg=#FFFFFF>DEP</badge> N172SP, radar contact, climb and maintain 5,000.",
                "<badge bg=#2B6CB0 fg=#FFFFFF>PILOT</badge> Climbing to 5,000, N172SP."
            };
            st.ticker_mode_idx = 2; // CaptionRoll
            ImGui::TickerItem it;
            it.label         = kAtcLines[st.ticker_atc_seq % 4];
            it.detail        = "ATC closed-caption radio transcript";
            it.category_mask = 0x04u;
            it.ttl_sec       = 7.0f;
            it.accent_color  = (st.ticker_atc_seq % 2 == 0)
                ? ImVec4(0.30f, 0.62f, 0.98f, 1.0f)
                : ImVec4(0.62f, 0.45f, 0.96f, 1.0f);
            ++st.ticker_atc_seq;
            st.ticker_feed.Push(std::move(it), tk_now);
            st.last_action_note = "Pushed ATC closed caption in CaptionRoll mode.";
        }
        DemoTooltip(st, "**Fire ATC Closed Caption (`CaptionRoll`)**\nSwitches to `CaptionRoll` and rolls static wrapped speaker-tagged captions upward (`1..3` lines, zero horizontal motion).");

        ImGui::SameLine();
        if (DemoButton("Clear Live##tk_clrlive")) {
            st.ticker_feed.ClearLive(tk_now);
            st.last_action_note = "Cleared live ticker items while preserving full history.";
        }
        DemoTooltip(st, "**`ClearLive()`**\nHides active live chips/captions (0-vertex idle) while keeping every item intact in `RenderHistoryLog()`.");

        ImGui::SameLine();
        if (DemoButton("Clear History##tk_clrhist")) {
            st.ticker_feed.ClearHistory();
            st.last_action_note = "Purged live ticker and history buffer.";
        }
        DemoTooltip(st, "**`ClearHistory()`**\nClears both live overlay items and stored history.");

        ImGui::TickerConfig tk_cfg;
        tk_cfg.layout                = (st.ticker_mode_idx == 3)
            ? ImGui::TickerLayout::VerticalStack
            : ImGui::TickerLayout::HorizontalQueue;
        tk_cfg.motion_mode           = (st.ticker_mode_idx == 1)
            ? ImGui::TickerMotionMode::SmoothSweep
            : ((st.ticker_mode_idx == 2) ? ImGui::TickerMotionMode::CaptionRoll : ImGui::TickerMotionMode::ChipShift);
        tk_cfg.max_width             = (std::min)(620.0f, (std::max)(260.0f, ImGui::GetContentRegionAvail().x - 8.0f));
        tk_cfg.max_height            = 160.0f;
        tk_cfg.caption_max_lines     = 3;
        tk_cfg.scroll_px_per_sec     = 72.0f;
        tk_cfg.force_opaque_backdrop = true;
        tk_cfg.show_repeat_badge     = true;
        tk_cfg.show_drag_handle      = st.ticker_show_grip;
        tk_cfg.zoom_scale            = 1.0f;

        char tk_ser[160];
        ImGui::SerializeTickerConfig(tk_cfg, tk_ser, sizeof(tk_ser));
        ImGui::TextDisabled("Live: %zu  |  History: %zu  |  Codec: %s",
                            st.ticker_feed.LiveCount(tk_cfg.visible_categories, tk_now),
                            st.ticker_feed.HistoryCount(),
                            tk_ser);

        if (st.ticker_feed.HasLiveItems(tk_cfg.visible_categories, tk_now)) {
            ImGui::Spacing();
            st.ticker_feed.RenderOverlay(tk_cfg, tk_now);
            if (st.ticker_feed.WasStripClicked()) {
                st.ticker_show_history = !st.ticker_show_history;
                st.last_action_note = st.ticker_show_history
                    ? "Clicked ticker strip -> opened History Log."
                    : "Clicked ticker strip -> closed History Log.";
            }
        }

        if (st.ticker_show_history) {
            ImGui::Spacing();
            st.ticker_feed.RenderHistoryLog(tk_cfg, &st.ticker_cat_filter, kTickerCatNames, 3);
        }
    }
#else
    RenderDisabledBanner("TickerFeed", "IMGEE_DISABLE_TICKER");
#endif

    // --- Confirmation Modals (ImGui::DrawConfirmDialog) ---
    ImGui::Spacing();
    static const DemoHeaderTag kConfirmTags[] = {
        { DemoTag_Pill, "v1.8.0", 1,
          "**Confirmation Modal (`ImGui::DrawConfirmDialog`, `v1.8.0`)**\nCentered, scale-aware, 100% opaque Glass-safe modals with semantic button roles, multi-row equal-width layouts, Markdown bodies, unified icons, delayed `TimedTooltip`s, optional `Don't ask again`, and `TrackDirtyPopoverClose()`." }
    };
    DemoSectionHeader(st, "Confirmation Modals (ConfirmDialog)", kConfirmTags, 1);
#if defined(IMGUI_CONFIRM_DIALOG_H) && !defined(IMGEE_DISABLE_CONFIRM_DIALOG) && !defined(CONTRIB_DISABLE_CONFIRM_DIALOG) && !defined(IMGEE_DISABLE_WIDGETS)
    {
        if (DemoButton("Simple Discard Modal##demo_cd_simple")) {
            st.confirm_simple_state.Open();
        }
        DemoTooltip(st, "**`MakeConfirmDialog(...)`**\nOpens a zero-boilerplate 2-button warning modal (`[Discard]` + `[Cancel]` with `Esc` support).");
        ImGui::SameLine();
        if (DemoButton("Unsaved Changes (Multi-Row)##demo_cd_multi")) {
            st.confirm_multi_state.Open();
        }
        DemoTooltip(st, "**Multi-Row Semantic Modal (`ConfirmDialogConfig`)**\n3-row 5-button unsaved-changes modal with `<badge>` Markdown body, unified icons, delayed tooltips, and `Don't ask again`.");

        ImGui::TextDisabled("Last modal action: %s  |  Don't ask again: %s",
                            st.confirm_last_result.c_str(),
                            st.confirm_multi_state.dont_ask_again ? "ON" : "OFF");

        // 1. Zero-boilerplate 2-button Discard modal
        const ImGui::ConfirmDialogConfig simple_cfg = ImGui::MakeConfirmDialog(
            "Discard Unsaved Edits?",
            "You have pending changes in <badge amber>cockpit_layout.ini</badge>. Discard them now?",
            "Discard",
            "Cancel",
            ImGui::ConfirmDialogTone::Danger,
            ImGui::ConfirmButtonRole::Danger);
        const int simple_res = ImGui::DrawConfirmDialog("##demo_confirm_simple", simple_cfg, st.confirm_simple_state);
        if (simple_res == 0) {
            st.confirm_last_result = "Simple Modal -> Discard (0)";
            st.last_action_note    = "Confirmed Discard in Simple ConfirmDialog.";
        } else if (simple_res == 1) {
            st.confirm_last_result = "Simple Modal -> Cancel (1)";
            st.last_action_note    = "Cancelled Simple ConfirmDialog.";
        } else if (simple_res == -2) {
            st.confirm_last_result = "Simple Modal -> Esc (-2)";
        }

        // 2. Multi-row BLU-fx-style Save / Save As / Keep / Revert / Cancel modal
        ImGui::ConfirmDialogConfig multi_cfg;
        multi_cfg.title                = "Unsaved Changes";
        multi_cfg.heading              = "Save Adjustments?";
        multi_cfg.body                 = "You have unsaved adjustments to profile <badge emerald>profile_sunset.ini</badge>.\nWhat would you like to do before closing?";
        multi_cfg.tone                 = ImGui::ConfirmDialogTone::Warning;
        multi_cfg.use_markdown         = true;
        multi_cfg.allow_escape_cancel  = true;
        multi_cfg.dont_ask_again_label = "Don't ask again this session";
        multi_cfg.buttons = {
            { "Save & Close",        "check", "Save adjustments into <badge emerald>profile_sunset.ini</badge> and close.", ImGui::ConfirmButtonRole::Primary,   0, true,  false },
            { "Save As...",          "plus",  "Save adjustments to a new named profile without changing your default.",       ImGui::ConfirmButtonRole::Secondary, 0, false, false },
            { "Keep Tweaks & Close", "info",  "Keep live adjustments active in memory without writing to disk.",              ImGui::ConfirmButtonRole::Secondary, 1, false, false },
            { "Revert & Close",      "cross", "Revert adjustments back to the saved disk baseline and close.",                ImGui::ConfirmButtonRole::Danger,    1, false, false },
            { "Cancel",              "undo",  "Stay in the settings panel without closing.",                                  ImGui::ConfirmButtonRole::Cancel,    2, false, true  }
        };
        const int multi_res = ImGui::DrawConfirmDialog("##demo_confirm_multi", multi_cfg, st.confirm_multi_state);
        if (multi_res >= 0 && static_cast<size_t>(multi_res) < multi_cfg.buttons.size()) {
            st.confirm_last_result = "Multi-Row -> " + multi_cfg.buttons[static_cast<size_t>(multi_res)].label +
                                     " (" + std::to_string(multi_res) + ")";
            st.last_action_note    = "Selected '" + multi_cfg.buttons[static_cast<size_t>(multi_res)].label +
                                     "' in Multi-Row ConfirmDialog.";
        } else if (multi_res == -2) {
            st.confirm_last_result = "Multi-Row -> Esc (-2)";
        }
    }
#else
    RenderDisabledBanner("ConfirmDialog", "IMGEE_DISABLE_CONFIRM_DIALOG");
#endif

    // --- Level-3 Micro Strip Flipside & Edge-Docking Tab Preview (v1.8.0 Slice 3) ---
    ImGui::Spacing();
    static const DemoHeaderTag kStripDockTags[] = {
        { DemoTag_Pill, "v1.8.0 Strip + Edge-Dock", 1,
          "**Level-3 `WindowChromeTier::Strip` Flipside & `DrawWindowDockTab` (`v1.8.0`)**\nUltra-compact 1-row strip chrome with an in-place inline **Flipside** configurator (`[Gear]` / `[Done]` / `Esc`) and a pure-ImGui collapsed monitor-edge docking tab pill with inward-only rounded corners, zero-vertex `AutoHideUntilHover`, and zero-alloc state serialization." }
    };
    DemoSectionHeader(st, "Level-3 Strip Flipside & Edge-Docking Tab", kStripDockTags, 1);
#if defined(IMGUI_WINDOW_CHROME_H) && !defined(IMGEE_DISABLE_WINDOW_CHROME) && !defined(CONTRIB_DISABLE_WINDOW_CHROME)
    {
        // 1. Live Level-3 Micro Strip + Inline Flipside card
        ImGui::WindowChromeConfig strip_cfg;
        strip_cfg.tier               = ImGui::WindowChromeTier::Strip;
        strip_cfg.title              = "Cockpit Status Strip";
        strip_cfg.id_prefix          = "##demo_strip_wc";
        strip_cfg.enable_close_button  = false;
        strip_cfg.enable_popout_button = true;
        strip_cfg.enable_dock_button   = true;
        strip_cfg.show_separator       = false;

        ImGui::WindowChromeHost strip_host;
        strip_host.is_self_decorated = true;
        strip_host.is_dockable       = true;
        strip_host.dock_edge         = st.demo_dock_edge;
        strip_host.dock_visibility   = st.demo_dock_vis;
        strip_host.dock_expand_mode  = st.demo_dock_exp;

        const float strip_h = st.demo_strip_state.flipside_open
            ? (ImGui::GetFrameHeight() * 2.55f + ImGui::GetStyle().WindowPadding.y * 2.0f)
            : (ImGui::GetFrameHeight() * 2.15f + ImGui::GetStyle().WindowPadding.y * 2.0f);
        if (BeginChildCompat("##demo_strip_preview", ImVec2(0.0f, strip_h), true,
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            const ImGui::WindowChromeActions s_act =
                ImGui::DrawWindowChromeBar(strip_cfg, strip_host, st.demo_strip_state);
            if (s_act.dock_prefs_changed) {
                st.demo_dock_vis = s_act.new_dock_visibility;
                st.demo_dock_exp = s_act.new_dock_expand_mode;
                st.last_action_note = "Updated Strip Flipside dock preferences.";
            }
            if (s_act.dock_toggled) {
                ++st.demo_dock_clicks;
                st.last_action_note = s_act.want_dock
                    ? "Strip [Dock] clicked (want_dock = true)."
                    : "Strip [Unpin] clicked (want_dock = false).";
            }
            if (s_act.theme_changed) {
                st.last_action_note = std::string("Strip Flipside theme selected: ") +
                                      ImGui::WindowChromeThemeName(st.demo_strip_state.theme_index);
            }
            if (s_act.zoom_committed) {
                char zb[64];
                std::snprintf(zb, sizeof(zb), "Strip Flipside zoom committed: %.0f%%",
                              static_cast<double>(s_act.to_zoom * 100.0f));
                st.last_action_note = zb;
            }
            if (!st.demo_strip_state.flipside_open) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("HDG 270  |  ALT 4,500 ft  |  GS 128 kt  |  Click [Gear] above to flip inline settings");
            }
        }
        ImGui::EndChild();

        char ser_buf[192];
        ImGui::SerializeWindowChromeState(st.demo_strip_state, ser_buf, sizeof(ser_buf));
        ImGui::TextDisabled("Serialized: %s", ser_buf);

        // 2. Interactive Edge-Docking Tab preview (All 4 monitor edges + AlwaysShowTab / AutoHide)
        ImGui::Spacing();
        static const char* const kEdgeNames[4] = { "Left", "Right", "Top", "Bottom" };
        static const char* const kVisNames[2]  = { "Always Show Tab", "Auto-Hide Strip" };
        static const char* const kExpNames[3]  = { "Restore Float", "Click Drawer", "Hover Peek" };
        int edge_idx = (st.demo_dock_edge >= 1 && st.demo_dock_edge <= 4) ? (st.demo_dock_edge - 1) : 1;

        ImGui::SetNextItemWidth(92.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO)
        if (ImGui::MouseWheelCombo("Edge##demo_dock_edge", &edge_idx, kEdgeNames, 4, -1, true)) {
            st.demo_dock_edge = edge_idx + 1;
        }
#else
        if (ImGui::Combo("Edge##demo_dock_edge", &edge_idx, kEdgeNames, 4)) {
            st.demo_dock_edge = edge_idx + 1;
        }
#endif
        DemoTooltip(st, "**Docked Monitor Edge**\nSwitches inward-only rounded corners and directional inward chevron across Left, Right, Top, and Bottom bezels.");
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::SetNextItemWidth(148.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO)
        ImGui::MouseWheelCombo("Visibility##demo_dock_vis", &st.demo_dock_vis, kVisNames, 2, -1, true);
#else
        ImGui::Combo("Visibility##demo_dock_vis", &st.demo_dock_vis, kVisNames, 2);
#endif
        DemoTooltip(st, "**Docked Visibility**\n`Always Show Tab` renders an edge-hugged pill; `Auto-Hide Strip` emits strictly 0 draw vertices until hovered or clicked.");
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::SetNextItemWidth(135.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO)
        ImGui::MouseWheelCombo("Expand##demo_dock_exp", &st.demo_dock_exp, kExpNames, 3, -1, true);
#else
        ImGui::Combo("Expand##demo_dock_exp", &st.demo_dock_exp, kExpNames, 3);
#endif
        DemoTooltip(st, "**Docked Expand Mode**\nConfigures tooltip cue and Layer-3 action (`ClickToRestoreFloating`, `EdgeDrawerClickToggle`, `EdgeDrawerHoverPeek`).");

        ImGui::WindowChromeConfig dock_cfg;
        dock_cfg.title          = "Nav Strip";
        dock_cfg.id_prefix      = "##demo_dock_tab_wc";
        dock_cfg.dock_tab_icon  = "plane";
        dock_cfg.dock_tab_label = "Nav";

        ImGui::WindowChromeHost dock_host;
        dock_host.is_dockable      = true;
        dock_host.is_docked        = true;
        dock_host.dock_edge        = st.demo_dock_edge;
        dock_host.dock_visibility  = st.demo_dock_vis;
        dock_host.dock_expand_mode = st.demo_dock_exp;

        const bool is_vert_edge = (st.demo_dock_edge == 1 || st.demo_dock_edge == 2);
        const ImVec2 tab_sz = is_vert_edge ? ImVec2(32.0f, 84.0f) : ImVec2(140.0f, 30.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (BeginChildCompat("##demo_dock_tab_box", tab_sz, st.demo_dock_vis == 1,
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            ImGui::WindowChromeActions tab_act;
            ImGui::DrawWindowDockTab(dock_cfg, dock_host, st.demo_strip_state, tab_act);
            if (tab_act.dock_toggled) {
                ++st.demo_dock_clicks;
                st.last_action_note = "Clicked collapsed edge tab (want_dock = false -> expand/undock).";
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::SameLine(0.0f, 12.0f);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Edge: %s  |  Tab clicks: %d%s",
                            kEdgeNames[(st.demo_dock_edge >= 1 && st.demo_dock_edge <= 4) ? (st.demo_dock_edge - 1) : 1],
                            st.demo_dock_clicks,
                            (st.demo_dock_vis == 1) ? "  (0-vertex invisible sensor strip)" : "");
    }
#else
    RenderDisabledBanner("WindowChrome", "IMGEE_DISABLE_WINDOW_CHROME");
#endif

    // --- Turnkey Attribution ("Made with ImGee" Stamp & Badge, v1.8.0) ---
    ImGui::Spacing();
    static const DemoHeaderTag kAttribTags[] = {
        { DemoTag_Pill, "v1.8.0", 1,
          "**Turnkey Attribution (`ImGui::ImGeeStamp` & `ImGui::ImGeeBadge`, `v1.8.0`)**\nZero-asset footer link stamp and clickable pill badge with a built-in, zero-file-I/O **About ImGee** `InfoBox` and host version bridge (`SetImGeeHostAttribution`)." }
    };
    DemoSectionHeader(st, "Attribution (ImGeeStamp & ImGeeBadge)", kAttribTags, 1);
#if defined(IMGUI_IMGEE_BADGE_H) && !defined(IMGEE_DISABLE_IMGEE_BADGE) && !defined(CONTRIB_DISABLE_IMGEE_BADGE) && !defined(IMGEE_DISABLE_WIDGETS)
    {
        if (ImGui::ImGeeStamp("##demo_imgee_stamp")) {
            st.last_action_note = "Clicked ImGeeStamp attribution link.";
        }
        ImGui::SameLine(0.0f, 14.0f);
        if (ImGui::ImGeeBadge("##demo_imgee_badge")) {
            st.last_action_note = "Toggled ImGeeBadge About ImGee InfoBox.";
        }
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::ImGeeAttributionConfig accent_cfg;
        accent_cfg.muted = false;
        accent_cfg.label = "About ImGee";
        if (ImGui::ImGeeBadge("##demo_imgee_badge_accent", accent_cfg)) {
            st.last_action_note = "Toggled accented ImGeeBadge About ImGee InfoBox.";
        }
    }
#else
    RenderDisabledBanner("ImGeeStamp / ImGeeBadge", "IMGEE_DISABLE_IMGEE_BADGE");
#endif
}

// ----------------------------------------------------------------------------
// Tab 5: Icons
// ----------------------------------------------------------------------------

inline void RenderTabVectorIcons(ImGeeDemoState& st) {
    static const DemoHeaderTag kIconTags[] = {
        { DemoTag_Pill, "33 Built-In Icons -- Click Any Tile to Copy", 1,
          "**Procedural Vector Icons (`imgui_icons.h`)**\n33 crisp antialiased icons rendered straight to `ImDrawList` -- click any tile to copy its `:shortcode:` for Markdown, `StyledText`, or `ImGui::Icon(...)`." }
    };
    DemoSectionHeader(st, "Procedural Vector Icon Browser", kIconTags, 1);
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
    static const char* const kAllIcons[] = {
        "undo", "redo", "external-link",
        "caret-up", "caret-down", "caret-left", "caret-right",
        "arrow-up", "arrow-down", "arrow-left", "arrow-right",
        "check", "cross", "plus", "minus",
        "gear", "info", "lightbulb", "important",
        "warning", "caution", "star",
        "search", "plane", "compass", "circle", "square",
        "ouroboros", "ouroboros-alt", "imgee", "magnet",
        "pause", "play"
    };
    const size_t kIconCount = sizeof(kAllIcons) / sizeof(kAllIcons[0]);

#if defined(IMGUI_SEARCH_FILTER_H) && !defined(IMGEE_DISABLE_SEARCH_FILTER) && !defined(CONTRIB_DISABLE_SEARCH_FILTER)
    int matched_icon_count = 0;
    for (size_t i = 0; i < kIconCount; ++i) {
        if (ImGui::PassesSearchFilter(kAllIcons[i], st.icon_filter)) {
            ++matched_icon_count;
        }
    }
    if (ImGui::SearchFilterBar("##icon_filter", st.icon_filter, sizeof(st.icon_filter),
                               "Filter icons...", matched_icon_count, static_cast<int>(kIconCount), 220.0f)) {
        if (st.icon_filter[0] == '\0') {
            st.last_action_note = "Cleared icon filter.";
        }
    }
    DemoTooltip(st, "**`ImGui::SearchFilterBar(...)` (`v1.8.0`)**\nCompact search input with unified `search` icon, inline `[X]` clear button, live match-count badge, and multi-token `PassesSearchFilter()` matching (try `arrow`, `compass`, `ouro`).");
#else
    ImGui::SetNextItemWidth(165.0f);
    ImGui::InputTextWithHint("##icon_filter", "Filter icons...", st.icon_filter, sizeof(st.icon_filter));
    DemoTooltip(st, "**Filter Vector Icons**\nType any substring (e.g. `arrow`, `caret`, `compass`, `magnet`, `pause`, `play`, `ouro`) to filter all 33 procedural icons live.");
    ImGui::SameLine(0.0f, 2.0f);
    if (ImGui::IconButton("##icon_filter_clear", "cross", ImVec2(0.0f, 0.0f),
                          "**Clear Filter**\nResets the icon search filter.")) {
        st.icon_filter[0] = '\0';
        st.last_action_note = "Cleared icon filter.";
    }
#endif
    ImGui::SameLine(0.0f, 18.0f);
    ImGui::SetNextItemWidth(135.0f);
    DemoSliderFloat("Size", &st.icon_size, 18.0f, 12.0f, 36.0f, "%.0f px", 1.0f);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st, "**Preview Icon Size**\nScales all procedural vector icons (`12..36 px`) with crisp vector anti-aliasing at any DPI.");
    ImGui::SameLine(0.0f, 12.0f);
    DemoToggle("Custom Tint", &st.icon_use_tint);
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st, "**Custom Icon Tint (%s)**\nOverride the active theme's `ImGuiCol_Text` color with a custom RGBA swatch.",
                st.icon_use_tint ? "ON" : "OFF");
    if (st.icon_use_tint) {
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::ColorEdit4("##icon_tint", &st.icon_tint.x, ImGuiColorEditFlags_NoInputs);
        if (ImGui::IsItemHovered()) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }
        DemoTooltip(st, "**Tint Color Swatch**\nClick to pick a custom RGBA color for the vector icon gallery.");
    }

    ImGui::Spacing();
    ImGui::IconButton("##demo_icon_btn_plus", "plus", ImVec2(0.0f, 0.0f), "**IconButton (`plus`)**\nSquare vector icon button with zero font-glyph dependency.");
    ImGui::SameLine();
    ImGui::ButtonIcon("Settings##demo_btn_icon", "gear", ImVec2(0.0f, 0.0f), false, "**ButtonIcon (`gear`)**\nLeading procedural vector icon paired with standard button text.");
    ImGui::SameLine();
    ImGui::ButtonIcon("Flight Plan##demo_btn_plane", "plane", ImVec2(0.0f, 0.0f), false, "**ButtonIcon (`plane`)**\nAviation-ready vector icon button with automatic baseline centering.");
    ImGui::SameLine();
    ImGui::ButtonIcon("Heading##demo_btn_compass", "compass", ImVec2(0.0f, 0.0f), false, "**ButtonIcon (`compass`, `v1.8.0`)**\nCrisp procedural navigation compass with bezel, 4 cardinal ticks, and diamond needle.");
    if (!st.last_icon_copied.empty()) {
        ImGui::SameLine(0.0f, 12.0f);
        ImGui::TextDisabled("Copied: %s", st.last_icon_copied.c_str());
    }

    ImGui::Separator();

    const float z = st.content_zoom;
    const float draw_icon_sz = st.icon_size * z;
    const float cell_w = 128.0f * z;
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const int cols = (std::max)(1, static_cast<int>(avail_w / cell_w));
    int shown = 0;
    for (size_t i = 0; i < kIconCount; ++i) {
        const char* nm = kAllIcons[i];
#if defined(IMGUI_SEARCH_FILTER_H) && !defined(IMGEE_DISABLE_SEARCH_FILTER) && !defined(CONTRIB_DISABLE_SEARCH_FILTER)
        if (!ImGui::PassesSearchFilter(nm, st.icon_filter)) {
            continue;
        }
#else
        std::string filt(st.icon_filter);
        for (size_t fi = 0; fi < filt.size(); ++fi) {
            filt[fi] = static_cast<char>(std::tolower(static_cast<unsigned char>(filt[fi])));
        }
        if (!filt.empty() && std::strstr(nm, filt.c_str()) == nullptr) {
            continue;
        }
#endif
        if (shown > 0 && (shown % cols) != 0) {
            ImGui::SameLine(0.0f, 8.0f * z);
        }
        ImGui::PushID(static_cast<int>(i));
        const ImVec2 btn_sz(cell_w - 8.0f * z, (std::max)(34.0f * z, draw_icon_sz + 14.0f * z));
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        if (DemoButton("##tile", btn_sz)) {
            std::string snippet = std::string(":") + nm + ":";
            ImGui::SetClipboardText(snippet.c_str());
            st.last_icon_copied = snippet;
            st.last_action_note = std::string("Copied icon shortcode ") + snippet;
        }
        DemoTooltip(st, "**`:%s:`**\nClick to copy `:%s:` to your clipboard for Markdown or `StyledText`.", nm, nm);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 icon_col = st.icon_use_tint ? ImGui::GetColorU32(st.icon_tint) : ImGui::GetColorU32(ImGuiCol_Text);
        const ImVec2 icon_pos(p0.x + 8.0f * z, p0.y + (btn_sz.y - draw_icon_sz) * 0.5f);
        ImGui::DrawVectorIcon(dl, icon_pos, draw_icon_sz, icon_col, nm);
        const float text_x = p0.x + 14.0f * z + draw_icon_sz;
        const float text_y = p0.y + (btn_sz.y - ImGui::GetTextLineHeight()) * 0.5f;
        const ImVec4 clip(text_x, p0.y, p0.x + btn_sz.x - 4.0f, p0.y + btn_sz.y);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(text_x, text_y),
                    ImGui::GetColorU32(ImGuiCol_Text), nm, nullptr, 0.0f, &clip);
        ImGui::PopID();
        ++shown;
    }
#else
    (void)st;
    RenderDisabledBanner("Procedural Vector Icons", "IMGEE_DISABLE_ICONS");
#endif
}

// ----------------------------------------------------------------------------
// Tab 8: Markdown
// ----------------------------------------------------------------------------

inline void RenderTabMarkdownAndTables(ImGeeDemoState& st) {
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
    if (DemoToolbarToggle("Show Editable Source", &st.md_show_source)) {
        st.last_action_note = st.md_show_source
            ? "Markdown side-by-side source pane visible."
            : "Markdown source pane hidden (full-width preview).";
    }
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st, "**Show Editable Source (%s)**\nToggles the live side-by-side Markdown source editor pane.",
                st.md_show_source ? "ON" : "OFF");
    ImGui::SameLine(0.0f, 12.0f);
    if (DemoToolbarButton("Reset Sample Markdown")) {
        std::snprintf(st.md_editor_buf, sizeof(st.md_editor_buf), "%s", DefaultMarkdownPlaygroundText());
        st.md_cached_cursor_pos  = -1;
        st.md_prev_cursor_pos    = -1;
        st.md_text_tracking_init = false;
        st.md_edit_sync_frames   = 0;
        st.last_action_note = "Restored default Markdown + GFM table playground document.";
    }
    DemoTooltip(st, "**Reset Sample Markdown**\nRestores the built-in CommonMark + sortable GFM table example.");
    ImGui::SameLine(0.0f, 12.0f);
    ImGui::TextDisabled("Table State: %s", st.md_last_table_state.c_str());

    const ImGuiStyle& style = ImGui::GetStyle();
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float pane_h  = (std::max)(180.0f, ImGui::GetContentRegionAvail().y - 4.0f);

#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL) && defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19270)
    // Seamless 1-click active retention for pane header toggles while editing in ##md_src:
    {
        ImGuiContext& g_pre = *GImGui;
        const ImGuiIO& io_pre = ImGui::GetIO();
        if (io_pre.MouseClicked[0] &&
            (DemoRectContains(st.md_wrap_rect_min, st.md_wrap_rect_max, io_pre.MousePos) ||
             DemoRectContains(st.md_sync_rect_min, st.md_sync_rect_max, io_pre.MousePos))) {
            if (g_pre.InputTextState.ID != 0 && g_pre.ActiveId == g_pre.InputTextState.ID) {
                g_pre.InputTextReactivateId = g_pre.ActiveId;
            }
        }
    }
#endif

    const float splitter_w   = style.ItemSpacing.x;
    const float total_pane_w = (std::max)(200.0f, avail_w - splitter_w);
    float pane_left_w  = 0.0f;
    float pane_right_w = avail_w;

    if (st.md_show_source) {
        const float left_title_w = ImGui::CalcTextSize("Markdown Source:").x;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19250)
        // ImGuiInputTextFlags_WordWrap is an enum constant introduced in ImGui 1.92.5+
        const float left_wrap_w  = CalcDemoToggleWidth("Word Wrap");
        const float min_left_w   = left_title_w + style.ItemSpacing.x + left_wrap_w + style.WindowPadding.x * 2.0f + 6.0f;
#else
        const float min_left_w   = left_title_w + style.WindowPadding.x * 2.0f + 12.0f;
#endif
        const float right_title_w = ImGui::CalcTextSize("Live Rendered Output:").x;
        const float right_sync_w  = CalcDemoToggleWidth("Sync Scroll");
        const float min_right_w   = right_title_w + style.ItemSpacing.x + right_sync_w + style.WindowPadding.x * 2.0f + 6.0f;

        st.md_split_ratio = (std::max)(0.15f, (std::min)(0.85f, st.md_split_ratio));
        pane_left_w = total_pane_w * st.md_split_ratio;
        if (total_pane_w >= (min_left_w + min_right_w)) {
            pane_left_w = (std::max)(min_left_w, (std::min)(pane_left_w, total_pane_w - min_right_w));
        } else {
            pane_left_w = total_pane_w * 0.50f;
        }
        pane_right_w = (std::max)(80.0f, total_pane_w - pane_left_w);
    }

#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
    ImGuiWindow* editor_win      = nullptr;
    ImGuiWindow* preview_win     = nullptr;
    bool         editor_modified = false;
#endif

    // 1. Left Pane: Markdown Source Editor (bordered child with Word Wrap toggle)
    if (st.md_show_source) {
        if (BeginChildCompat("##md_src_pane", ImVec2(pane_left_w, pane_h), true,
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            SetWindowFontScaleCompat(st.content_zoom);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Markdown Source:");
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19250)
            const float wrap_w        = CalcDemoToggleWidth("Word Wrap");
            const float min_wrap_x    = ImGui::GetCursorPosX() + style.ItemSpacing.x;
            const float target_wrap_x = ImGui::GetWindowWidth() - wrap_w - style.WindowPadding.x;
            ImGui::SameLine((std::max)(min_wrap_x, target_wrap_x));
            if (DemoToolbarToggle("Word Wrap##md_word_wrap", &st.md_word_wrap)) {
                st.last_action_note = st.md_word_wrap
                    ? "Markdown editor soft word wrap ON."
                    : "Markdown editor soft word wrap OFF (horizontal scroll enabled).";
            }
            MaybeNotifyAutoDefeat(st);
            st.md_wrap_rect_min = ImGui::GetItemRectMin();
            st.md_wrap_rect_max = ImGui::GetItemRectMax();
            DemoTooltip(st, "**Word Wrap (%s)**\nToggle soft word-wrapping in the raw Markdown editor. When OFF, long lines and tables scroll horizontally.",
                        st.md_word_wrap ? "ON" : "OFF");
#else
            st.md_wrap_rect_min = ImVec2(0.0f, 0.0f);
            st.md_wrap_rect_max = ImVec2(0.0f, 0.0f);
#endif
            ImGui::Separator();

            ImGuiInputTextFlags editor_flags = ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackAlways;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19250)
            if (st.md_word_wrap) {
                editor_flags |= ImGuiInputTextFlags_WordWrap;
            }
#endif
            auto cursorCallback = [](ImGuiInputTextCallbackData* data) -> int {
                if (data && data->UserData) {
                    static_cast<ImGeeDemoState*>(data->UserData)->md_cached_cursor_pos = data->CursorPos;
                }
                return 0;
            };
            st.md_editor_id = ImGui::GetID("##md_src");
            const bool input_changed = ImGui::InputTextMultiline("##md_src", st.md_editor_buf, sizeof(st.md_editor_buf),
                                                                 ImVec2(-FLT_MIN, -FLT_MIN), editor_flags, cursorCallback, &st);
#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
            editor_modified = input_changed;
            ImGuiWindow* input_child_win = ImGui::GetCurrentWindow();
            if (input_child_win && !input_child_win->DC.ChildWindows.empty()) {
                editor_win = input_child_win->DC.ChildWindows.back();
                st.md_editor_child_win_id = editor_win->ID;
            }
#else
            (void)input_changed;
#endif
        }
        ImGui::EndChild();

        // 2. Draggable Vertical Splitter flush between Left & Right panes
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::InvisibleButton("##md_splitter", ImVec2(splitter_w, pane_h));
        const bool splitter_hovered = ImGui::IsItemHovered();
        const bool splitter_active  = ImGui::IsItemActive();
        if (splitter_hovered || splitter_active) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (splitter_active) {
            const float delta_x = ImGui::GetIO().MouseDelta.x;
            if (delta_x != 0.0f && total_pane_w > 0.0f) {
                st.md_split_ratio = (std::max)(0.15f, (std::min)(0.85f, st.md_split_ratio + delta_x / total_pane_w));
            }
        }
        if (splitter_hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            st.md_split_ratio = 0.50f;
            st.last_action_note = "Restored balanced 50/50 Markdown split.";
        }
        DemoTooltip(st, "**Resize Split Panes**\nDrag left or right to resize the Markdown source and preview panes.\nDouble-click to restore a balanced 50/50 split.");

        const ImVec2 split_p0 = ImGui::GetItemRectMin();
        const ImVec2 split_p1 = ImGui::GetItemRectMax();
        const float split_mid_x = (split_p0.x + split_p1.x) * 0.5f;
        const ImU32 split_col = splitter_active
            ? ImGui::GetColorU32(ImGuiCol_SeparatorActive)
            : (splitter_hovered ? ImGui::GetColorU32(ImGuiCol_SeparatorHovered)
                                : ImGui::GetColorU32(ImGuiCol_Separator, 0.40f));
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(split_mid_x, split_p0.y + 4.0f),
            ImVec2(split_mid_x, split_p1.y - 4.0f),
            split_col, 1.0f);

        ImGui::SameLine(0.0f, 0.0f);
    } else {
        st.md_wrap_rect_min = ImVec2(0.0f, 0.0f);
        st.md_wrap_rect_max = ImVec2(0.0f, 0.0f);
    }

    // 3. Right Pane: Live Rendered Output (bordered child with parallel Sync Scroll toggle)
    if (BeginChildCompat("##md_preview_pane", ImVec2(pane_right_w, pane_h), true,
                         ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        SetWindowFontScaleCompat(st.content_zoom);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Live Rendered Output:");
        if (st.md_show_source) {
            const float sync_w        = CalcDemoToggleWidth("Sync Scroll");
            const float min_sync_x    = ImGui::GetCursorPosX() + style.ItemSpacing.x;
            const float target_sync_x = ImGui::GetWindowWidth() - sync_w - style.WindowPadding.x;
            ImGui::SameLine((std::max)(min_sync_x, target_sync_x));
            if (DemoToolbarToggle("Sync Scroll##md_sync_scroll", &st.md_sync_scroll)) {
                st.last_action_note = st.md_sync_scroll
                    ? "Synchronized Markdown editor/preview scrolling ON."
                    : "Synchronized Markdown editor/preview scrolling OFF.";
            }
            MaybeNotifyAutoDefeat(st);
            st.md_sync_rect_min = ImGui::GetItemRectMin();
            st.md_sync_rect_max = ImGui::GetItemRectMax();
            DemoTooltip(st, "**Synchronized Scrolling (%s)**\nProportionally syncs vertical scroll positions between the raw editor and live rendered Markdown preview (with bottom-pinning while typing at the end).",
                        st.md_sync_scroll ? "ON" : "OFF");
        } else {
            st.md_sync_rect_min = ImVec2(0.0f, 0.0f);
            st.md_sync_rect_max = ImVec2(0.0f, 0.0f);
        }
        ImGui::Separator();

        if (BeginChildCompat("##md_preview_scroll", ImVec2(-FLT_MIN, -FLT_MIN), false, ImGuiWindowFlags_HorizontalScrollbar)) {
            SetWindowFontScaleCompat(st.content_zoom);
#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
            preview_win = ImGui::GetCurrentWindow();
            st.md_preview_scroll_win_id = preview_win ? preview_win->ID : 0;
#endif
            const ImGui::MarkdownConfig* base_md = ImGui::GetDefaultMarkdownConfig();
            ImGui::MarkdownConfig md_cfg = base_md ? *base_md : ImGui::MarkdownConfig();
            md_cfg.userData = &st;
            md_cfg.tableStateCallback = [](const ImGui::MarkdownTableState& tblState, void* ud) {
                ImGeeDemoState* dst = static_cast<ImGeeDemoState*>(ud);
                if (dst && tblState.isCommitted) {
                    char buf[160];
                    std::snprintf(buf, sizeof(buf), "width=%.0f sort=%s dir=%d",
                                  tblState.totalWidth,
                                  tblState.sortColumnName.empty() ? "none" : tblState.sortColumnName.c_str(),
                                  tblState.sortDirection);
                    dst->md_last_table_state = buf;
                }
            };
            ImGui::MarkdownExt(st.md_editor_buf, std::strlen(st.md_editor_buf), &md_cfg, true);
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();

#if defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
    // 4. Event-Driven Single-Driver Two-Way Sync Scroll Arbitration (active only when BOTH panes are scrollable)
    const size_t cur_text_len  = std::strlen(st.md_editor_buf);
    const ImU32  cur_text_hash = ImHashStr(st.md_editor_buf, cur_text_len);
    const bool   text_changed  = editor_modified ||
                                 (st.md_text_tracking_init &&
                                  (cur_text_len != st.md_prev_text_len || cur_text_hash != st.md_prev_text_hash));
    if (text_changed) {
        // Run sync on BOTH the edit frame and the next frame once preview_win->ScrollMax.y reflects the new height.
        st.md_edit_sync_frames = 2;
    }
    st.md_prev_text_len      = cur_text_len;
    st.md_prev_text_hash     = cur_text_hash;
    st.md_text_tracking_init = true;

    const bool both_scrollable = (st.md_show_source && st.md_sync_scroll &&
                                  editor_win != nullptr && preview_win != nullptr &&
                                  editor_win->ScrollMax.y > 0.0f && preview_win->ScrollMax.y > 0.0f);
    const bool sync_resumed = (both_scrollable && !st.md_last_both_scrollable);
    st.md_last_both_scrollable = both_scrollable;

    if (both_scrollable) {
        auto applySyncedScroll = [](ImGuiWindow* dst_win, float raw_target_y) {
            const float max_y = dst_win->ScrollMax.y;
            float clamped_y = (raw_target_y >= max_y)
                ? max_y
                : ((raw_target_y <= 0.0f) ? 0.0f : std::floor(raw_target_y));
            clamped_y = (std::max)(0.0f, (std::min)(max_y, clamped_y));
            ImGui::SetScrollY(dst_win, clamped_y);
            dst_win->Scroll.y = clamped_y;
        };

        auto cursorOnLastLine = [&]() -> bool {
            if (st.md_cached_cursor_pos < 0 || st.md_editor_buf[0] == '\0') {
                return false;
            }
            const char* last_nl = std::strrchr(st.md_editor_buf, '\n');
            return (!last_nl || st.md_cached_cursor_pos >= static_cast<int>(last_nl - st.md_editor_buf));
        };

        if (sync_resumed) {
            if (st.md_edit_sync_frames > 0 && cursorOnLastLine()) {
                applySyncedScroll(preview_win, preview_win->ScrollMax.y);
            } else {
                const float r = (std::max)(0.0f, (std::min)(1.0f, editor_win->Scroll.y / editor_win->ScrollMax.y));
                applySyncedScroll(preview_win, r * preview_win->ScrollMax.y);
            }
            if (st.md_edit_sync_frames > 0) {
                --st.md_edit_sync_frames;
            }
        } else {
            ImGuiContext& g = *GImGui;
            const float wheel = ImGui::GetIO().MouseWheel;
            const bool editor_hovered  = ImGui::IsMouseHoveringRect(editor_win->Rect().Min, editor_win->Rect().Max);
            const bool preview_hovered = ImGui::IsMouseHoveringRect(preview_win->Rect().Min, preview_win->Rect().Max);
            const ImGuiID sb_editor    = ImGui::GetWindowScrollbarID(editor_win, ImGuiAxis_Y);
            const ImGuiID sb_preview   = ImGui::GetWindowScrollbarID(preview_win, ImGuiAxis_Y);

            const bool editor_focused   = (g.InputTextState.ID != 0 &&
                                           (g.ActiveId == st.md_editor_id || g.InputTextState.ID == st.md_editor_id));
            const bool cursor_moved     = editor_focused &&
                                          (st.md_prev_cursor_pos >= 0) &&
                                          (st.md_cached_cursor_pos >= 0) &&
                                          (st.md_cached_cursor_pos != st.md_prev_cursor_pos);
            const bool preview_driving  = (g.ActiveId == sb_preview) || (preview_hovered && wheel != 0.0f);
            const bool editor_scrolling = (g.ActiveId == sb_editor)  || (editor_hovered && wheel != 0.0f);
            const bool editor_editing   = (text_changed || st.md_edit_sync_frames > 0 || cursor_moved) && !preview_driving;
            const bool editor_driving   = editor_scrolling || editor_editing;

            if (editor_driving && !preview_driving) {
                float target_y = 0.0f;
                bool at_bottom = (editor_win->Scroll.y >= editor_win->ScrollMax.y - 12.0f);
                if (!at_bottom && editor_editing && !editor_scrolling && cursorOnLastLine()) {
                    at_bottom = true;
                }
                if (at_bottom) {
                    target_y = preview_win->ScrollMax.y;
                } else if (editor_win->Scroll.y <= 4.0f) {
                    target_y = 0.0f;
                } else {
                    const float r = (std::max)(0.0f, (std::min)(1.0f, editor_win->Scroll.y / editor_win->ScrollMax.y));
                    target_y = r * preview_win->ScrollMax.y;
                }
                applySyncedScroll(preview_win, target_y);
            } else if (preview_driving) {
                float target_y = 0.0f;
                if (preview_win->Scroll.y >= preview_win->ScrollMax.y - 4.0f) {
                    target_y = editor_win->ScrollMax.y;
                } else if (preview_win->Scroll.y <= 4.0f) {
                    target_y = 0.0f;
                } else {
                    const float r = (std::max)(0.0f, (std::min)(1.0f, preview_win->Scroll.y / preview_win->ScrollMax.y));
                    target_y = r * editor_win->ScrollMax.y;
                }
                applySyncedScroll(editor_win, target_y);
            }

            if (preview_driving || editor_scrolling) {
                st.md_edit_sync_frames = 0;
            } else if (st.md_edit_sync_frames > 0) {
                --st.md_edit_sync_frames;
            }
        }
    } else if (st.md_edit_sync_frames > 0) {
        --st.md_edit_sync_frames;
    }
    st.md_prev_cursor_pos = st.md_cached_cursor_pos;
#endif
#else
    (void)st;
    RenderDisabledBanner("Markdown & GFM Tables", "IMGEE_DISABLE_MARKDOWN");
#endif
}

// ----------------------------------------------------------------------------
// Tab 7: DocViewer
// ----------------------------------------------------------------------------

inline void RenderTabDocumentViewer(ImGeeDemoState& st) {
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER) && !defined(CONTRIB_DISABLE_DOC_VIEWER)
    if (st.theme_index >= 0) {
        st.doc_state.theme_index = st.theme_index;
    }
    st.doc_state.dynamic_cursors_enabled = ImGui::GetDynamicCursorsEnabled();

    ImGui::DocumentViewerConfig doc_cfg;
    doc_cfg.title                = "ImGee Quick Reference";
    doc_cfg.parentZoom           = st.content_zoom;
    doc_cfg.showOpacityControls  = false;
    doc_cfg.showSearchButton     = true;
    doc_cfg.userData             = &st;
    doc_cfg.onThemeChanged       = [](int newThemeIdx, void* ud) {
        ImGeeDemoState* dst = static_cast<ImGeeDemoState*>(ud);
        if (dst) {
            dst->theme_index       = newThemeIdx;
            dst->base_window_alpha = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w;
            dst->base_child_alpha  = ImGui::GetStyle().Colors[ImGuiCol_ChildBg].w;
            dst->ApplyGlassOpacityToStyle();
            dst->last_action_note  = std::string("Synchronized Demo theme from DocumentViewer (") +
                                     GetThemeDisplayName(newThemeIdx) + ").";
        }
    };

    const char* manual = DefaultDocViewerManualText();
    const float min_h  = (std::min)(220.0f, std::floor(220.0f * st.content_zoom + 0.5f));
    const float h      = (std::max)(min_h, ImGui::GetContentRegionAvail().y - 2.0f);
    (void)ImGui::DocumentViewer("##demo_doc_viewer", manual, std::strlen(manual), st.doc_state, &doc_cfg, ImVec2(0.0f, h));
#else
    (void)st;
    RenderDisabledBanner("DocumentViewer", "IMGEE_DISABLE_DOC_VIEWER");
#endif
}

// ----------------------------------------------------------------------------
// Tab 6: Files & Diag
// ----------------------------------------------------------------------------

inline bool LoadDemoFilePreview(const std::string& path, std::string& out_content) {
    out_content.clear();
    if (path.empty()) return false;
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    char buf[4096];
    const size_t kMaxBytes = 8192u;
    size_t total = 0;
    while (total < kMaxBytes && ifs) {
        const size_t want = (std::min)(sizeof(buf), kMaxBytes - total);
        ifs.read(buf, static_cast<std::streamsize>(want));
        const std::streamsize got_signed = ifs.gcount();
        if (got_signed <= 0) break;
        const size_t got = static_cast<size_t>(got_signed);
        out_content.append(buf, got);
        total += got;
    }
    if (total >= kMaxBytes) {
        out_content.append("\n... (truncated at 8 KB)");
    }
    return true;
}

inline bool WriteDemoSampleFile(const std::string& path) {
    if (path.empty()) return false;
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    const char* body =
        "# ImGee Sample Saved Note\n\n"
        "Created live by ImGee Interactive Showcase (v" IMGEE_VERSION ").\n"
        "Re-open this file from FilePickerCombo or OpenFileDialog to verify round-trip I/O.\n";
    const size_t len = std::strlen(body);
    ofs.write(body, static_cast<std::streamsize>(len));
    return ofs.good();
}

inline void RenderTabFileDialogAndDiagnostics(ImGeeDemoState& st) {
    (void)st;
    static const DemoHeaderTag kFileTags[] = {
        { DemoTag_Badge, "Zero OS Modal Freeze", 1,
          "**VR-Safe Non-Blocking File Dialogs (`imgui_file_dialog.h`)**\nRenders completely inside ImGui using POSIX/Win32 directory APIs so the host simulation loop never stalls on a native OS modal." }
    };
    DemoSectionHeader(st, "Non-Blocking File Picker & In-Viewport Dialogs", kFileTags, 1);
#if defined(IMGUI_FILE_DIALOG_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_FILE_DIALOG)
    ImGui::TextDisabled("Browse local files (or the virtual /assets/samples sandbox in the browser playground). Picking or saving updates the live preview below.");
    ImGui::SetNextItemWidth(240.0f);
    if (ImGui::FilePickerCombo("File Picker (.)", &st.picker_file, ".", ".h;.md;.txt")) {
        st.chosen_open_path = st.picker_file;
        st.file_preview_path = st.picker_file;
        if (!LoadDemoFilePreview(st.picker_file, st.file_preview_content)) {
            st.file_preview_content = "(Unable to read selected file.)";
        }
        st.last_action_note = std::string("FilePickerCombo loaded: ") + st.picker_file;
    }
    DemoTooltip(st, "**Inline File Picker (`FilePickerCombo`)**\nCompact dropdown listing `.h`, `.md`, and `.txt` files in the current folder without blocking the host render loop.");
    ImGui::SameLine(0.0f, 10.0f);
    if (DemoButton("Open File Dialog...")) {
        st.open_dlg_visible = true;
    }
    DemoTooltip(st, "**Open File Dialog (`OpenFileDialog`)**\nOpens a non-blocking in-viewport file browser modal and loads the selected file into the preview below.");
    ImGui::SameLine(0.0f, 8.0f);
    if (DemoButton("Save File Dialog...")) {
        st.save_dlg_visible = true;
    }
    DemoTooltip(st, "**Save File Dialog (`SaveFileDialog`)**\nOpens a non-blocking save modal that writes a sample Markdown note (`sample_note.md`) and previews it below.");

    if (ImGui::OpenFileDialog("ImGee Open File Demo", &st.open_dlg_visible, &st.chosen_open_path, ".", ".h;.md;.txt")) {
        st.file_preview_path = st.chosen_open_path;
        if (!LoadDemoFilePreview(st.chosen_open_path, st.file_preview_content)) {
            st.file_preview_content = "(Unable to read opened file.)";
        }
        st.last_action_note = std::string("Opened: ") + st.chosen_open_path;
    }
    if (ImGui::SaveFileDialog("ImGee Save File Demo", &st.save_dlg_visible, &st.chosen_save_path, ".", "sample_note.md", ".md;.txt")) {
        if (WriteDemoSampleFile(st.chosen_save_path)) {
            st.file_preview_path = st.chosen_save_path;
            (void)LoadDemoFilePreview(st.chosen_save_path, st.file_preview_content);
            st.last_action_note = std::string("Saved sample file: ") + st.chosen_save_path;
        } else {
            st.last_action_note = std::string("Save failed (read-only path?): ") + st.chosen_save_path;
        }
    }

    // Live scrollable preview of picked/saved file
    if (st.file_preview_path.empty()) {
        ImGui::TextDisabled("Live File Preview: (choose a file above or click Save File Dialog... to create one)");
    } else {
        ImGui::TextDisabled("Live File Preview: %s", st.file_preview_path.c_str());
    }
    if (BeginChildCompat("##demo_file_preview", ImVec2(0.0f, 96.0f * st.content_zoom), true)) {
        SetWindowFontScaleCompat(st.content_zoom);
        if (st.file_preview_content.empty()) {
            ImGui::TextDisabled("No file loaded yet.");
        } else {
            ImGui::TextUnformatted(st.file_preview_content.c_str());
        }
    }
    ImGui::EndChild();
#else
    RenderDisabledBanner("File Dialog", "IMGEE_DISABLE_FILE_DIALOG");
#endif

    ImGui::Spacing();
    static const DemoHeaderTag kDiagTags[] = {
        { DemoTag_Pill, "v" IMGEE_VERSION, 1,
          "**ImGee Build Version**\nCompiled against header version `IMGEE_VERSION = \"" IMGEE_VERSION "\"`." }
    };
    DemoSectionHeader(st, "Build & Subsystem Diagnostics", kDiagTags, 1);
    ImGui::BulletText("ImGee Version: %s (%d)", IMGEE_VERSION, IMGEE_VERSION_NUM);
    ImGui::BulletText("ImGui Version: %s (%d)", IMGUI_VERSION, IMGUI_VERSION_NUM);
    const ImGee::HostBackend& hb = ImGee::GetHostBackend();
    ImGui::BulletText("HostBackend: CreateTexture=%s, DeleteTexture=%s, ResolveNamed=%s",
                      hb.CreateTextureRGBA8 ? "wired" : "null",
                      hb.DeleteTexture      ? "wired" : "null",
                      hb.ResolveNamedTexture ? "wired" : "null");
    ImGui::BulletText("Subsystems: TimedTooltip=%s, Markdown=%s, Typography=%s, DocViewer=%s, Icons=%s, Themes=%s",
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
                      "ON",
#else
                      "OFF",
#endif
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN)
                      "ON",
#else
                      "OFF",
#endif
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY)
                      "ON",
#else
                      "OFF",
#endif
#if defined(IMGUI_DOC_VIEWER_H) && !defined(IMGEE_DISABLE_DOC_VIEWER)
                      "ON",
#else
                      "OFF",
#endif
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS)
                      "ON",
#else
                      "OFF",
#endif
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES)
                      "ON"
#else
                      "OFF"
#endif
    );
}

inline float CalcDemoZoomSuiteWidth() {
    const float btn_h    = ImGui::GetFrameHeight();
    const float label_w  = ImGui::CalcTextSize("Zoom:").x;
    const float slider_w = 72.0f;
    return label_w + 4.0f + btn_h + 2.0f + slider_w + 2.0f + btn_h + 2.0f + btn_h;
}

inline void RenderDemoZoomSuite(ImGeeDemoState& st) {
    ImGui::PushID("##demo_zoom_suite");
    const float btn_h    = ImGui::GetFrameHeight();
    const ImVec2 step_sz(btn_h, btn_h);
    const float slider_w = 72.0f;
    st.zoom_suite_rect_min = ImGui::GetCursorScreenPos();

    const bool at_min = (st.content_zoom <= 0.751f);
    const bool at_max = (st.content_zoom >= 1.999f);
    const bool at_100 = (std::fabs(st.content_zoom - 1.0f) <= 0.005f);

    auto applyZoomStep = [&](float delta) {
        const double now = ImGui::GetTime();
        const bool initial_click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (!initial_click && st.last_zoom_repeat_time >= 0.0 && (now - st.last_zoom_repeat_time) < 0.095) {
            return;
        }
        st.last_zoom_repeat_time = now;
        const float next_z = ClampShowcaseZoom(st.content_zoom + delta);
        if (std::fabs(next_z - st.content_zoom) > 0.001f) {
            if (std::fabs(next_z - 1.0f) > 0.005f) {
                st.prior_non_default_zoom = next_z;
                st.has_prior_zoom         = true;
            }
            st.content_zoom        = next_z;
            st.last_zoom_edit_time = now;
            st.zoom_commit_immediate = false;
            char note[64];
            std::snprintf(note, sizeof(note), "Showcase zoom: %d%%", static_cast<int>(std::round(next_z * 100.0f)));
            st.last_action_note = note;
        }
    };

    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Zoom:");
    ImGui::SameLine(0.0f, 4.0f);

    // 1. [-] Repeat-throttled zoom-out stepper (~10 Hz, 5% step)
    if (at_min) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
#else
    ImGui::PushButtonRepeat(true);
#endif
    bool minus_clicked = false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
    minus_clicked = ImGui::IconButton("##zoom_minus", "minus", step_sz, nullptr);
#else
    minus_clicked = DemoButton("-##zoom_minus", step_sz);
#endif
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PopItemFlag();
#else
    ImGui::PopButtonRepeat();
#endif
    if (minus_clicked && !at_min) {
        applyZoomStep(-0.05f);
    }
    if (at_min) ImGui::PopStyleVar();
    DemoTooltip(st, "**Zoom Out (`-5%%`)**\nDecreases Showcase content zoom in `5%%` steps (`75%%..200%%`). Hold to repeat.");

    ImGui::SameLine(0.0f, 2.0f);

    // 2. MouseWheelSlider (75%..200%, 5% steps, deferred host-resize commit while dragging)
    int zoom_pct = static_cast<int>(std::round(st.content_zoom * 100.0f));
    ImGui::SetNextItemWidth(slider_w);
    bool slider_changed = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS)
    slider_changed = ImGui::MouseWheelSlider("##demo_zoom_slider", &zoom_pct, 75, 200, "%d%%", 0, 5.0f);
#else
    slider_changed = ImGui::SliderInt("##demo_zoom_slider", &zoom_pct, 75, 200, "%d%%");
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
#endif
    const bool slider_active = ImGui::IsItemActive();
    st.zoom_slider_rect_min  = ImGui::GetItemRectMin();
    st.zoom_slider_rect_max  = ImGui::GetItemRectMax();
    if (slider_changed) {
        const int snapped = (std::max)(75, (std::min)(200, static_cast<int>(std::round(static_cast<float>(zoom_pct) / 5.0f)) * 5));
        const float next_z = static_cast<float>(snapped) / 100.0f;
        if (std::fabs(next_z - 1.0f) > 0.005f) {
            st.prior_non_default_zoom = next_z;
            st.has_prior_zoom         = true;
        }
        st.content_zoom = next_z;
        if (!slider_active) {
            // Mouse-wheel tick over slider: debounce outer window resize
            st.last_zoom_edit_time   = ImGui::GetTime();
            st.zoom_commit_immediate = false;
        }
        char note[64];
        std::snprintf(note, sizeof(note), "Showcase zoom: %d%%", snapped);
        st.last_action_note = note;
    }
    if (st.zoom_was_slider_dragging && !slider_active) {
        // Slider drag released -> commit resize immediately on mouse-up (no extra debounce wait)
        st.zoom_commit_immediate = true;
    }
    st.zoom_slider_dragging     = slider_active;
    st.zoom_was_slider_dragging = slider_active;
    MaybeNotifyAutoDefeat(st);
    DemoTooltip(st,
        "**Showcase Zoom (`%d%%`)** <pill=primary>MouseWheelSlider</pill>\n\n"
        "Scales tab content proportionally (`75%%..200%%` in `5%%` steps) while keeping the chrome crisp at `1.0x`.\n\n"
        "| Gesture | Action |\n"
        "| :--- | :--- |\n"
        "| <key>Drag</key> | Live content preview (window resizes on release) |\n"
        "| <key>Wheel</key> | Immediate `±5%%` step |",
        static_cast<int>(std::round(st.content_zoom * 100.0f)));

    ImGui::SameLine(0.0f, 2.0f);

    // 3. [+] Repeat-throttled zoom-in stepper (~10 Hz, 5% step)
    if (at_max) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
#else
    ImGui::PushButtonRepeat(true);
#endif
    bool plus_clicked = false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
    plus_clicked = ImGui::IconButton("##zoom_plus", "plus", step_sz, nullptr);
#else
    plus_clicked = DemoButton("+##zoom_plus", step_sz);
#endif
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PopItemFlag();
#else
    ImGui::PopButtonRepeat();
#endif
    if (plus_clicked && !at_max) {
        applyZoomStep(+0.05f);
    }
    if (at_max) ImGui::PopStyleVar();
    DemoTooltip(st, "**Zoom In (`+5%%`)**\nIncreases Showcase content zoom in `5%%` steps (`75%%..200%%`). Hold to repeat.");

    ImGui::SameLine(0.0f, 2.0f);

    // 4. 1-Click Reset / A-B Restore Button (100% <-> prior custom zoom)
    const bool can_restore = (at_100 && st.has_prior_zoom && std::fabs(st.prior_non_default_zoom - 1.0f) > 0.005f);
    const bool reset_inert = (at_100 && !can_restore);
    if (reset_inert) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f);
    bool reset_clicked = false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_ICONS)
    reset_clicked = ImGui::IconButton("##zoom_reset", "undo", step_sz, nullptr);
#else
    reset_clicked = DemoButton("1:1##zoom_reset", step_sz);
#endif
    if (reset_clicked && !reset_inert) {
        if (!at_100) {
            st.prior_non_default_zoom = st.content_zoom;
            st.has_prior_zoom         = true;
            st.content_zoom           = 1.0f;
            st.last_zoom_edit_time    = ImGui::GetTime();
            st.zoom_commit_immediate  = false;
            st.last_action_note       = "Reset Showcase zoom to 100% (click again to restore).";
        } else if (can_restore) {
            st.content_zoom           = ClampShowcaseZoom(st.prior_non_default_zoom);
            st.last_zoom_edit_time    = ImGui::GetTime();
            st.zoom_commit_immediate  = false;
            char note[64];
            std::snprintf(note, sizeof(note), "Restored Showcase zoom to %d%%.", static_cast<int>(std::round(st.content_zoom * 100.0f)));
            st.last_action_note = note;
        }
    }
    if (reset_inert) ImGui::PopStyleVar();
    if (!at_100) {
        DemoTooltip(st, "**Reset Zoom to `100%%`**\nClick to return to `100%%` (click again to restore `%d%%`).",
                    static_cast<int>(std::round(st.content_zoom * 100.0f)));
    } else if (can_restore) {
        DemoTooltip(st, "**Restore Prior Zoom (`%d%%`)**\n1-click A/B undo back to your previous custom zoom level.",
                    static_cast<int>(std::round(st.prior_non_default_zoom * 100.0f)));
    } else {
        DemoTooltip(st, "**Reset Zoom (`100%%`)**\nShowcase zoom is currently at its default `100%%`.");
    }
    st.zoom_suite_rect_max = ImGui::GetItemRectMax();

    ImGui::PopID();
}

} // namespace ImGeeDemoDetail

namespace ImGui {

/// Optional host-integration hooks for ShowImGeeDemoContent (zero coupling to ImgWindow / X-Plane).
struct ImGeeDemoHostHooks {
    bool  supports_transparency = true;
    // Optional trailing horizontal pixels reserved on the right end of the top strip (default 0.0f)
    // so hosts with an overlaid top-right control (e.g. a popped-out window's [Pop-In / Dock] button)
    // never collide with the right-aligned Theme / Glass / Opacity group.
    float top_right_inset = 0.0f;
    // Debounce delay (seconds) before wheel / stepper / reset zoom edits fire on_zoom_changed
    // (default 0.50s; <= 0.0f commits immediately). Slider drags always commit immediately on release.
    float zoom_commit_delay_sec = 0.50f;
    // Fired whenever Showcase zoom commits (slider release, or debounced wheel / +/- / Reset).
    // unscaled_chrome_w / unscaled_chrome_h report the Showcase's own fixed 1.0x chrome overhead
    // (top strip + tab bar + footer + internal margins) so hosts (like ImgWindow / FlyWithLua)
    // can combine it with outer chrome before calling ScaleWindowGeometry(old_zoom, new_zoom).
    void (*on_zoom_changed)(float old_zoom, float new_zoom,
                            int unscaled_chrome_w, int unscaled_chrome_h,
                            void* user_data) = nullptr;
    void* user_data = nullptr;
};

/// Programmatically selects a 0-based tab (0..7) on the next ShowImGeeDemoWindow/Content frame
/// without locking out subsequent manual tab clicks. Ideal for deep-links (e.g. ?tab=1..8).
inline void SetImGeeDemoTab(int tab_index_0_based) {
    if (tab_index_0_based >= 0 && tab_index_0_based < 8) {
        ImGeeDemoDetail::GetPendingTabIndex() = tab_index_0_based;
    }
}

/// Programmatically applies a Demo theme preset (0=Charcoal, 1=Rusty, 2=Dark, 3=Classic, 4=Paper Light)
/// on the next ShowImGeeDemoWindow/Content frame (synchronized with embedded DocumentViewer).
inline void SetImGeeDemoTheme(int theme_index) {
    if (theme_index >= 0 && theme_index <= 4) {
        ImGeeDemoDetail::GetPendingThemeIndex() = theme_index;
    }
}

/// Programmatically sets and commits Showcase content zoom [0.75f..2.00f] (5% steps) on the next frame
/// (ideal for WASM HTML zoom controls or host toolbar sync).
inline void SetImGeeDemoZoom(float zoom) {
    ImGeeDemoDetail::GetPendingZoomValue()       = ImGeeDemoDetail::ClampShowcaseZoom(zoom);
    ImGeeDemoDetail::GetPendingZoomToggleReset() = false;
}

/// Programmatically toggles Showcase zoom between 1.0x (100%) and the previous custom zoom on the next frame.
inline void ToggleResetImGeeDemoZoom() {
    ImGeeDemoDetail::GetPendingZoomToggleReset() = true;
    ImGeeDemoDetail::GetPendingZoomValue()       = -1.0f;
}

/// Returns the latest active Showcase content zoom factor (default 1.0f).
inline float GetImGeeDemoZoom() {
    return ImGeeDemoDetail::GetLastActiveDemoZoom();
}

/// Renders the interactive ImGee showcase body directly inside the caller's active window
/// with optional host hooks (transparency capability + whole-window zoom commit callback).
inline void ShowImGeeDemoContent(const char* str_id, const ImGeeDemoHostHooks& hooks) {
    const bool host_supports_transparency = hooks.supports_transparency;
    const char* safe_id = (str_id && str_id[0] != '\0') ? str_id : "##ImGeeDemo";
    const ImGuiID demo_id = ImGui::GetID(safe_id);
    ImGui::PushID(static_cast<int>(demo_id));

    ImGeeDemoDetail::ImGeeDemoState& st = ImGeeDemoDetail::GetOrCreateDemoState(demo_id);
    if (ImGeeDemoDetail::GetPendingThemeIndex() >= 0) {
        const int target_theme = ImGeeDemoDetail::GetPendingThemeIndex();
        ImGeeDemoDetail::GetPendingThemeIndex() = -1;
        ImGeeDemoDetail::ApplyDemoTheme(st, target_theme);
    }
    if (ImGeeDemoDetail::GetPendingZoomValue() > 0.0f) {
        const float target_zoom = ImGeeDemoDetail::ClampShowcaseZoom(ImGeeDemoDetail::GetPendingZoomValue());
        ImGeeDemoDetail::GetPendingZoomValue() = -1.0f;
        if (std::fabs(target_zoom - 1.0f) > 0.005f) {
            st.prior_non_default_zoom = target_zoom;
            st.has_prior_zoom         = true;
        }
        st.content_zoom             = target_zoom;
        st.zoom_slider_dragging     = false;
        st.zoom_was_slider_dragging = false;
        st.zoom_commit_immediate    = true;
    } else if (ImGeeDemoDetail::GetPendingZoomToggleReset()) {
        ImGeeDemoDetail::GetPendingZoomToggleReset() = false;
        const bool at_100 = (std::fabs(st.content_zoom - 1.0f) <= 0.005f);
        if (!at_100) {
            st.prior_non_default_zoom = st.content_zoom;
            st.has_prior_zoom         = true;
            st.content_zoom           = 1.0f;
        } else if (st.has_prior_zoom && std::fabs(st.prior_non_default_zoom - 1.0f) > 0.005f) {
            st.content_zoom = ImGeeDemoDetail::ClampShowcaseZoom(st.prior_non_default_zoom);
        }
        st.zoom_slider_dragging     = false;
        st.zoom_was_slider_dragging = false;
        st.zoom_commit_immediate    = true;
    }

    const ImVec2 outer_win_size = ImGui::GetWindowSize();

    // ABC-style Opaque Neutral Backdrop vs. True Glass Mode:
    // When Glass is OFF or the host window does not support transparency (e.g. popped-out OS window),
    // draw a 100% opaque neutral backdrop behind the host window so WindowBg alpha-blends cleanly
    // over solid neutral gray with 0% see-through ("Saturation" mode).
    const bool effective_glass = host_supports_transparency && st.toggle_hud;
    if (!effective_glass) {
        const ImVec2 win_min  = ImGui::GetWindowPos();
        const ImVec2 win_size = ImGui::GetWindowSize();
        if (win_size.x > 0.0f && win_size.y > 0.0f) {
            const ImVec2  win_max(win_min.x + win_size.x, win_min.y + win_size.y);
            const ImVec4& win_bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
            const float   bg_luma = 0.299f * win_bg.x + 0.587f * win_bg.y + 0.114f * win_bg.z;
            const ImU32   neutral_u32 = (bg_luma >= 0.5f)
                ? IM_COL32(236, 238, 242, 255)   // Neutral light paper (Paper Light / ImGui Light)
                : IM_COL32(36, 38, 42, 255);     // Neutral X-Plane dark slate (dark themes)
            ImGui::GetBackgroundDrawList()->AddRectFilled(
                win_min, win_max, neutral_u32, ImGui::GetStyle().WindowRounding);
        }
    }

    // 1. Top Strip: Hover-Latching Menu Strip (Demo / UX) + Theme Combo + Live Glass + Top-Right Zoom Suite
#if defined(IMGUI_POPUP_MENUS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_POPUP_MENUS)
    {
        ImGui::MenuStripConfig topStripCfg;
        topStripCfg.anchor         = ImGuiPopupAnchor_BelowItem;
        topStripCfg.align          = ImGuiPopupAlign_Left;
        topStripCfg.dynamicCursors = ImGui::GetDynamicCursorsEnabled();

        if (ImGui::BeginMenuStrip("##imgee_demo_top_strip", &topStripCfg)) {
            if (ImGui::BeginStripMenu("Demo", "**Demo Controls**\nReset sample values or restore your original host style.")) {
                if (ImGeeDemoDetail::DemoMenuItem("Reset Demo State")) {
                    st.ResetDemoValues(true);
                    st.last_action_note = "Reset all interactive demo values.";
                }
                ImGeeDemoDetail::DemoTooltip(st, "**Reset Demo State**\nRestores all interactive showcase values to defaults while preserving your host style snapshot.");
                if (ImGeeDemoDetail::DemoMenuItem("Restore Host Style", nullptr, st.theme_index < 0, st.has_host_style_snapshot)) {
                    ImGeeDemoDetail::RestoreHostStyle(st);
                }
                ImGeeDemoDetail::DemoTooltip(st, "**Restore Host Style**\nReverts ImGui colors, backdrop opacity, and style metrics back to your original host style.");
                ImGui::EndStripMenu();
            }
            if (ImGui::BeginStripMenu("UX", "**Human-Factors Controls**\nToggle ImGee's global dynamic OS cursor affordances.")) {
                if (ImGeeDemoDetail::DemoMenuItemToggle("Dynamic Cursors", &st.dynamic_cursors)) {
                    ImGui::SetDynamicCursorsEnabled(st.dynamic_cursors);
                    st.last_action_note = st.dynamic_cursors
                        ? "Dynamic OS cursors ON (Hand / ResizeNS / ResizeEW)."
                        : "Dynamic OS cursors OFF (OS Arrow only).";
                }
                ImGeeDemoDetail::DemoTooltip(st, "**Dynamic Cursors (%s)**\nGlobally enables or disables ImGee's `Hand`, `ResizeNS`, and `ResizeEW` hover cursors.",
                                             st.dynamic_cursors ? "ON" : "OFF");
                ImGui::EndStripMenu();
            }
            ImGui::EndMenuStrip();
        }
        ImGui::SameLine(0.0f, 10.0f);
    }
#endif

    // Top-Left Zoom Suite (pinned immediately beside [Demo | UX] for 0.0px drift near Top-Left anchor)
    ImGeeDemoDetail::RenderDemoZoomSuite(st);

    // Right-Aligned [Theme] [Glass] [Opacity / Saturation] group
    // (honors optional hooks.top_right_inset and clamps against Zoom suite so narrow windows never overlap)
    {
        const ImGuiStyle& top_style = ImGui::GetStyle();
        const bool live_glass_pre   = host_supports_transparency && st.toggle_hud;
        const float theme_lbl_w     = ImGui::CalcTextSize("Theme:").x;
        const float theme_combo_w   = 106.0f;
        const float glass_w         = ImGeeDemoDetail::CalcDemoToggleWidth("Glass");
        const float slider_lbl_w    = ImGui::CalcTextSize(live_glass_pre ? "Opacity" : "Saturation").x;
        const float slider_tot_w    = 76.0f + top_style.ItemInnerSpacing.x + slider_lbl_w;
        const float right_group_w   = theme_lbl_w + 4.0f + theme_combo_w + 10.0f + glass_w + 6.0f + slider_tot_w;
        const float inset_r         = (hooks.top_right_inset > 0.0f) ? hooks.top_right_inset : 0.0f;
        const float prev_right_x    = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
        const float min_right_x     = prev_right_x + 10.0f;
        const float target_right_x  = ImGui::GetWindowWidth() - right_group_w - top_style.WindowPadding.x - inset_r;
        ImGui::SameLine((std::max)(min_right_x, target_right_x));
        st.top_right_group_rect_min = ImGui::GetCursorScreenPos();

        // Single inline Hover-and-Wheel Theme Chooser (1:1 synced with Tab 1 swatches & Tab 7 DocumentViewer)
        {
            static const char* const kComboThemes[6] = {
                "Charcoal", "Rusty", "ImGui Dark", "ImGui Classic",
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
                "Paper Light",
#else
                "ImGui Light",
#endif
                "Host Style"
            };
            const bool show_host_entry = (st.has_host_style_snapshot && st.host_detected_theme < 0);
            const int  combo_count     = show_host_entry ? 6 : 5;
            int        combo_idx       = (st.theme_index >= 0) ? st.theme_index : (show_host_entry ? 5 : 0);

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Theme:");
            ImGui::SameLine(0.0f, 4.0f);
            ImGui::SetNextItemWidth(theme_combo_w);
            bool theme_changed = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_COMBO)
            theme_changed = ImGui::MouseWheelCombo("##demo_theme_combo", &combo_idx, kComboThemes, combo_count, -1, true);
#else
            theme_changed = ImGui::Combo("##demo_theme_combo", &combo_idx, kComboThemes, combo_count);
#endif
            if (theme_changed) {
                if (combo_idx >= 5) {
                    ImGeeDemoDetail::RestoreHostStyle(st);
                } else {
                    ImGeeDemoDetail::ApplyDemoTheme(st, combo_idx);
                    st.last_action_note = std::string("Applied theme: ") + kComboThemes[combo_idx];
                }
            }
            ImGeeDemoDetail::MaybeNotifyAutoDefeat(st);
            ImGeeDemoDetail::DemoTooltip(st,
                "**Theme Picker** <pill=primary>MouseWheelCombo</pill>\n\n"
                "Hover and spin the mouse wheel to preview palettes without opening a menu (`wrap = true`).\n\n"
                "| Gesture | Action |\n"
                "| :--- | :--- |\n"
                "| <key>Wheel</key> Down / Up | Cycle palettes in Natural List Order |\n"
                "| Click | Open full preset list |\n\n"
                "<small>Synced 1:1 with Tab 1 swatches and Tab 7 `DocumentViewer`.</small>");
        }

        // Live Glass Toggle + Always-Visible Opacity / Saturation Slider (1:1 synced with Tab 2)
        ImGui::SameLine(0.0f, 10.0f);
        const bool was_hud_top = st.toggle_hud;
        if (ImGeeDemoDetail::DemoToggle("Glass", &st.toggle_hud)) {
            st.OnGlassToggled(was_hud_top, host_supports_transparency);
        }
        ImGeeDemoDetail::MaybeNotifyAutoDefeat(st);
        const bool live_glass = host_supports_transparency && st.toggle_hud;
        if (!host_supports_transparency) {
            ImGeeDemoDetail::DemoTooltip(st,
                "**Glass Backdrop (Unavailable -- Opaque Host Chrome)**\n\n"
                "True translucent glass is unavailable while this window is popped out or hosted on opaque OS chrome.\n\n"
                "ImGee draws a 100%% opaque neutral backdrop behind the theme so **Saturation** (`%.0f%%`) stays active with 0%% see-through. Your `Glass` preference (`%s`) is preserved if you return to a transparent host.",
                st.slider_opacity * 100.0f,
                st.toggle_hud ? "ON" : "OFF");
        } else {
            ImGeeDemoDetail::DemoTooltip(st,
                "**Glass Backdrop (%s -- %.0f%%)**\n\n"
                "- **ON (Glass):** Blends `ImGuiCol_WindowBg` directly at **Opacity** (`%.0f%%`) for true live translucency; entering Glass clamps opacity into `85%%-95%%` for immediate readability.\n"
                "- **OFF (Opaque):** Draws a 100%% opaque neutral backdrop behind the window so **Saturation** (`%.0f%%`) tunes theme tint intensity with 0%% see-through (leaving your slider untouched when exiting Glass).\n\n"
                "<small>Synced 1:1 with Tab 2's **Transparent HUD** toggle.</small>",
                live_glass ? "ON" : "OFF",
                st.slider_opacity * 100.0f,
                st.slider_opacity * 100.0f,
                st.slider_opacity * 100.0f);
        }

        ImGui::SameLine(0.0f, 6.0f);
        ImGui::SetNextItemWidth(76.0f);
        const char* top_slider_label = live_glass
            ? "Opacity###top_glass_opacity"
            : "Saturation###top_glass_opacity";
        if (ImGeeDemoDetail::DemoPercentSlider(top_slider_label, &st.slider_opacity, 0.72f, 0.10f, 1.00f, "%.0f%%")) {
            st.ApplyGlassOpacityToStyle();
            st.last_action_note = live_glass
                ? "Adjusted live Glass backdrop opacity."
                : "Adjusted opaque theme saturation over neutral backdrop.";
        }
        st.top_right_group_rect_max = ImGui::GetItemRectMax();
        ImGeeDemoDetail::MaybeNotifyAutoDefeat(st);
        if (live_glass) {
            ImGeeDemoDetail::DemoTooltip(st,
                "**Glass Opacity (`%.0f%%`)** <pill=primary>PercentSliderWithReset</pill>\n\n"
                "Controls live background translucency (`ImGuiCol_WindowBg` alpha) while **Glass** is ON (synced 1:1 with Tab 2).\n\n"
                "| Gesture | Action |\n"
                "| :--- | :--- |\n"
                "| <key>Wheel</key> / <key>Drag</key> | Tune opacity (`10%%..100%%`) |\n"
                "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
                "| <key>↺</key> Reset button | Revert to `72%%` / Undo |",
                st.slider_opacity * 100.0f, ImGeeDemoDetail::KeyFineName());
        } else {
            ImGeeDemoDetail::DemoTooltip(st,
                "**Theme Saturation (`%.0f%%`)** <pill=primary>PercentSliderWithReset</pill>\n\n"
                "Controls theme tint intensity blended over a 100%% opaque neutral backdrop with **0%% see-through** (synced 1:1 with Tab 2).\n\n"
                "| Gesture | Action |\n"
                "| :--- | :--- |\n"
                "| <key>Wheel</key> / <key>Drag</key> | Tune saturation (`10%%..100%%`) |\n"
                "| <key>%s</key>+<key>Wheel</key> | Fine precision (`0.25x`) |\n"
                "| <key>↺</key> Reset button | Revert to `72%%` / Undo |",
                st.slider_opacity * 100.0f, ImGeeDemoDetail::KeyFineName());
        }
    }

    ImGui::Separator();

    // 2. Main 8-Tab Showcase Area (fixed 1.0x TabBar + proportionally zoomed tab body)
    const float footer_h = ImGui::GetTextLineHeightWithSpacing() + 6.0f;
    const float tabs_h   = (std::max)(200.0f, ImGui::GetContentRegionAvail().y - footer_h);
    const int forced_tab = ImGeeDemoDetail::GetForcedTabIndex();
    const int pending_tab = ImGeeDemoDetail::GetPendingTabIndex();
    const int select_tab  = (forced_tab >= 0)
        ? forced_tab
        : (pending_tab >= 0 ? pending_tab : st.wheel_select_tab);
    if (pending_tab >= 0) {
        ImGeeDemoDetail::GetPendingTabIndex() = -1;
    }
    st.wheel_select_tab = -1;

    if (ImGeeDemoDetail::BeginChildCompat("##imgee_demo_tabs_region", ImVec2(0.0f, tabs_h), false,
                                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        const ImGuiTabBarFlags tabBarFlags =
            ImGuiTabBarFlags_TabListPopupButton | ImGuiTabBarFlags_FittingPolicyScroll;

        // Keep hovered inactive tabs visually subordinate to the active/selected tab
        // so wheel-switching across tabs always leaves the active tab unmistakable.
        const ImGuiStyle& tabStyle = ImGui::GetStyle();
        const ImVec4 tabBase = tabStyle.Colors[ImGuiCol_Tab];
        const ImVec4 tabHov  = tabStyle.Colors[ImGuiCol_TabHovered];
        const ImVec4 mutedTabHov(
            tabBase.x + (tabHov.x - tabBase.x) * 0.55f,
            tabBase.y + (tabHov.y - tabBase.y) * 0.55f,
            tabBase.z + (tabHov.z - tabBase.z) * 0.55f,
            tabBase.w + (tabHov.w - tabBase.w) * 0.55f);
        ImGui::PushStyleColor(ImGuiCol_TabHovered, mutedTabHov);

        auto measureChrome = [&]() {
            const ImVec2 body_avail = ImGui::GetContentRegionAvail();
            if (outer_win_size.x > 0.0f && outer_win_size.y > 0.0f) {
                st.measured_chrome_w = (std::max)(8, static_cast<int>(std::round(outer_win_size.x - body_avail.x)));
                st.measured_chrome_h = (std::max)(48, static_cast<int>(std::round(outer_win_size.y - body_avail.y)));
            }
        };

        auto renderZoomedTabBody = [&](bool disable_scroll, auto&& render_fn) {
            measureChrome();
            const ImGuiWindowFlags body_flags = disable_scroll
                ? (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)
                : ImGuiWindowFlags_None;
            if (ImGeeDemoDetail::BeginChildCompat("##imgee_demo_tab_body", ImVec2(0.0f, 0.0f), false, body_flags)) {
                ImGeeDemoDetail::SetWindowFontScaleCompat(st.content_zoom);
                render_fn();
                ImGeeDemoDetail::SetWindowFontScaleCompat(1.0f);
            }
            ImGui::EndChild();
        };

        if (ImGui::BeginTabBar("##imgee_demo_tabbar", tabBarFlags)) {
            bool any_tab_hovered = false;
            const ImVec4 tabWinBg = tabStyle.Colors[ImGuiCol_WindowBg];
            const bool tabIsLight = (tabWinBg.x * 0.299f + tabWinBg.y * 0.587f + tabWinBg.z * 0.114f) > 0.55f;
            const bool tabIsRusty = (!tabIsLight && st.theme_index == 1);
            const ImU32 activeTabAccent = tabIsLight
                ? IM_COL32(37, 99, 235, 255)
                : (tabIsRusty ? IM_COL32(250, 184, 107, 255) : IM_COL32(96, 165, 250, 255));

            auto tabFlags = [&](int idx) -> ImGuiTabItemFlags {
                return (select_tab == idx) ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
            };
            auto beginDemoTab = [&](const char* label, int idx, const char* tooltip_md) -> bool {
                const bool open = ImGui::BeginTabItem(label, nullptr, tabFlags(idx));
                const ImVec2 t_min = ImGui::GetItemRectMin();
                const ImVec2 t_max = ImGui::GetItemRectMax();
                if (ImGui::IsItemHovered()) {
                    any_tab_hovered = true;
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
                    ImGeeDemoDetail::MaybeNotifyAutoDefeat(st);
                }
                ImGeeDemoDetail::DemoTooltip(st, "%s", tooltip_md);
                if (open) {
                    st.active_tab = idx;
                    if (t_max.x > t_min.x + 4.0f && t_max.y > t_min.y + 4.0f) {
                        ImDrawList* tdl = ImGui::GetWindowDrawList();
                        tdl->AddRectFilled(
                            ImVec2(std::floor(t_min.x + 2.0f), std::floor(t_min.y)),
                            ImVec2(std::floor(t_max.x - 2.0f), std::floor(t_min.y + 2.5f)),
                            activeTabAccent, 1.0f);
                    }
                }
                return open;
            };

            if (beginDemoTab("Overview", 0,
                             "**Overview & Themes**\nSwitch curated palettes, inspect live color swatches, preview inline `StyledText`, and toggle global UX controls.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabOverviewAndThemes(st); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Sliders & Knobs", 1,
                             "**Sliders, Toggles & Knobs**\nMouse-wheel sliders with 1-click undo reset, wrapping combos, spring toggles, live Glass Opacity / Opaque Saturation, and 270-degree avionics knobs.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabSlidersTogglesKnobs(st, host_supports_transparency); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Menus & Links", 2,
                             "**Menus, Pulldowns & Links**\nLens UI `SelectPulldown`, hover-latching Menu Strip, Clickable Links, and Clipboard Copy buttons.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabMenusPulldownsLinks(st); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Tooltips & Badges", 3,
                             "**Tooltips, Badges & Spinners**\nLive `TimedTooltip` dwell/duration controls, semantic badges, pills, keycaps (including vector arrows), spinners, and countdown dials.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabTooltipsBadgesSpinners(st); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Icons", 4,
                             "**Procedural Vector Icons**\nSearch, scale, tint, and copy shortcodes for all 28 built-in vector icons.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabVectorIcons(st); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Files & Diag", 5,
                             "**File Dialogs & Diagnostics**\nNon-blocking `FilePickerCombo`, in-viewport Open/Save dialogs with live preview, and subsystem build status.")) {
                renderZoomedTabBody(false, [&]() { ImGeeDemoDetail::RenderTabFileDialogAndDiagnostics(st); });
                ImGui::EndTabItem();
            }
            if (beginDemoTab("DocViewer", 6,
                             "**DocumentViewer & Find**\nEmbedded zoomed Markdown manual with TOC jump menu, live **Find in Doc** search, and theme synchronization.")) {
                // Compose DocumentViewer chrome & body multiplicatively with st.content_zoom via doc_cfg.parentZoom
                measureChrome();
                ImGeeDemoDetail::RenderTabDocumentViewer(st);
                ImGui::EndTabItem();
            }
            if (beginDemoTab("Markdown", 7,
                             "**Markdown & GFM Tables**\nLive side-by-side CommonMark editor with callouts, sortable/resizable GFM tables, and custom header tooltips.")) {
                renderZoomedTabBody(true, [&]() { ImGeeDemoDetail::RenderTabMarkdownAndTables(st); });
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();

            // Natural List Order mouse-wheel cycling across tab headers (wheel down -> next tab, clamped 0..7)
            if (any_tab_hovered && forced_tab < 0) {
                bool scroll_defeated = false;
#if defined(IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED)
                scroll_defeated = ImGui::Contrib::IsCurrentWindowScrollableY();
#endif
                if (!scroll_defeated) {
                    const ImGuiIO& io = ImGui::GetIO();
                    const float wheel = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
                    if (wheel != 0.0f) {
                        int next_tab = st.active_tab + ((wheel < 0.0f) ? 1 : -1);
                        if (next_tab < 0) next_tab = 0;
                        if (next_tab > 7) next_tab = 7;
                        if (next_tab != st.active_tab) {
                            st.wheel_select_tab = next_tab;
                        }
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP)
                        ImGui::TimedTooltip::ClearActiveTooltip();
#endif
                    }
                }
            }
        }
        ImGui::PopStyleColor(); // ImGuiCol_TabHovered
    }
    ImGui::EndChild();

    // 3. Fixed 1.0x Status Footer (clipped status readout on left + right-aligned Version Pill & ImGui version)
    ImGui::Separator();
    {
        const ImGuiStyle& fstyle = ImGui::GetStyle();
        char imgui_ver_buf[48];
        std::snprintf(imgui_ver_buf, sizeof(imgui_ver_buf), "ImGui %s", IMGUI_VERSION);
        const float imgui_ver_w = ImGui::CalcTextSize(imgui_ver_buf).x;
#if defined(IMGUI_BADGES_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_BADGES)
        const float pill_w      = ImGui::Detail::CalcCapsuleWidth("v" IMGEE_VERSION, true);
        const float right_meta_w = pill_w + 8.0f + imgui_ver_w;
#else
        const float right_meta_w = imgui_ver_w;
#endif
        const float avail_w      = ImGui::GetContentRegionAvail().x;
        const float status_w     = (std::max)(40.0f, avail_w - right_meta_w - 12.0f);
        const ImVec2 status_p0   = ImGui::GetCursorScreenPos();
        const float row_h        = ImGui::GetTextLineHeight();
        const ImVec4 clip_rect(status_p0.x, status_p0.y, status_p0.x + status_w, status_p0.y + row_h + 4.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImGui::GetFont(), ImGui::GetFontSize(),
            ImVec2(status_p0.x, status_p0.y),
            ImGui::GetColorU32(ImGuiCol_TextDisabled),
            st.last_action_note.c_str(), nullptr, 0.0f, &clip_rect);
        ImGui::Dummy(ImVec2(status_w, row_h));

        const float target_meta_x = ImGui::GetWindowWidth() - right_meta_w - fstyle.WindowPadding.x;
        const float min_meta_x    = ImGui::GetCursorPosX() + status_w + 8.0f;
        ImGui::SameLine((std::max)(min_meta_x, target_meta_x));
#if defined(IMGUI_BADGES_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_BADGES)
        ImGui::Pill("v" IMGEE_VERSION, ImGui::ImGuiBadgeVariant_Primary);
        ImGeeDemoDetail::DemoTooltip(st, "**ImGee v%s** (`IMGEE_VERSION_NUM = %d`)\nHeader-only ergonomic widget & documentation toolkit for ImGui.", IMGEE_VERSION, IMGEE_VERSION_NUM);
        ImGui::SameLine(0.0f, 8.0f);
#endif
        ImGui::TextDisabled("%s", imgui_ver_buf);
    }

    // 4. Reconcile committed Showcase zoom -> fire optional host window-resize callback
    //    (slider drag release & programmatic setters commit immediately; wheel / +/- / Reset debounce by zoom_commit_delay_sec)
    ImGeeDemoDetail::GetLastActiveDemoZoom() = st.content_zoom;
    if (!st.zoom_slider_dragging && std::fabs(st.content_zoom - st.committed_zoom) > 0.001f) {
        const double now = ImGui::GetTime();
        const bool delay_elapsed = (hooks.zoom_commit_delay_sec <= 0.0f) ||
                                   (st.last_zoom_edit_time < 0.0) ||
                                   (now < st.last_zoom_edit_time) ||
                                   ((now - st.last_zoom_edit_time) >= static_cast<double>(hooks.zoom_commit_delay_sec));
        if (st.zoom_commit_immediate || delay_elapsed) {
            const float old_z = st.committed_zoom;
            const float new_z = st.content_zoom;
            st.committed_zoom        = new_z;
            st.zoom_commit_immediate = false;
            if (hooks.on_zoom_changed) {
                hooks.on_zoom_changed(old_z, new_z, st.measured_chrome_w, st.measured_chrome_h, hooks.user_data);
            }
        }
    } else if (std::fabs(st.content_zoom - st.committed_zoom) <= 0.001f) {
        st.zoom_commit_immediate = false;
    }

    ImGui::PopID();
}

/// Renders the interactive ImGee showcase body directly inside the caller's active window.
/// Ideal for hosts that already own ImGui::Begin()/End() (e.g. X-Plane ImgWindow / FlyWithLua).
/// Set host_supports_transparency = false when hosted inside an opaque OS window (e.g. popped out).
inline void ShowImGeeDemoContent(const char* str_id = "##ImGeeDemo", bool host_supports_transparency = true) {
    ImGeeDemoHostHooks hooks;
    hooks.supports_transparency = host_supports_transparency;
    ShowImGeeDemoContent(str_id, hooks);
}

/// Opens a standalone top-level interactive ImGee showcase window (1:1 mirror of ImGui::ShowDemoWindow).
inline void ShowImGeeDemoWindow(bool* p_open = nullptr) {
    if (p_open && !*p_open) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(900.0f, 660.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("ImGee Interactive Showcase (v" IMGEE_VERSION ")", p_open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGeeDemoHostHooks hooks;
        hooks.supports_transparency = true;
        hooks.on_zoom_changed = [](float old_zoom, float new_zoom, int chrome_w, int chrome_h, void*) {
            if (old_zoom <= 0.05f || new_zoom <= 0.05f) {
                return;
            }
            const ImVec2 cur_sz = ImGui::GetWindowSize();
            const float ratio   = new_zoom / old_zoom;
            const float cw      = static_cast<float>((std::max)(0, chrome_w));
            const float ch      = static_cast<float>((std::max)(0, chrome_h));
            const float body_w  = (std::max)(240.0f, cur_sz.x - cw);
            const float body_h  = (std::max)(180.0f, cur_sz.y - ch);
            float next_w        = std::round(cw + body_w * ratio);
            float next_h        = std::round(ch + body_h * ratio);

            const ImVec2 disp = ImGui::GetIO().DisplaySize;
            const float max_w = (disp.x > 680.0f) ? (disp.x - 24.0f) : 1600.0f;
            const float max_h = (disp.y > 480.0f) ? (disp.y - 24.0f) : 1080.0f;
            next_w = (std::max)(640.0f, (std::min)(max_w, next_w));
            next_h = (std::max)(440.0f, (std::min)(max_h, next_h));
            ImGui::SetWindowSize(ImVec2(next_w, next_h), ImGuiCond_Always);
        };
        ShowImGeeDemoContent("##ImGeeDemoWindowBody", hooks);
    }
    ImGui::End();
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGEE_DEMO_H
