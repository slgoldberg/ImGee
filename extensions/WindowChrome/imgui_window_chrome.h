// ============================================================================
// ImGee Extension: Unified Pure-ImGui Window Chrome (imgui_window_chrome.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone, domain-neutral Layer-2 window chrome extension providing a plain
// POD Data-In / Actions-Out API (Config, Host, State -> Actions), composable
// sub-widgets, and a 1-call DrawWindowChromeBar() wrapper:
//
//   - Level 1 (Panel):  Row-1 drag bar ([X], monospace title, [Pop-Out/Pop-In]
//                       hidden in VR) + fixed-1.0x Row-2 control bar with
//                       Top-Left Zoom ([-][100%][+][Undo][Fit]), Theme picker,
//                       Glass toggle + split Opacity/Saturation slider, and
//                       Dynamic Cursor toggle ([↗]).
//   - Level 2 (Widget): Compact Row-1 with [⚙] Configurator popover (100%
//                       opaque PopupBg, inner-rect clamped with auto-scroll,
//                       auto-close on drag/focus-loss/Esc/Close/Gear, VR focus
//                       gate, zero mid-scope theme mutations).
//   - Binary AdaptiveCollapse: Smooth Full Row-2 <-> [⚙] Configurator collapse
//                       using live CalcChromeMinWidth() + ~16px deadband
//                       hysteresis.
//   - Neutral Opaque Backdrop: DrawWindowChromeBackdrop() honors active theme
//                       luminance polarity (dark neutral for dark themes,
//                       light neutral for Paper Light / ImGui Light).
//
// Zero XPLM / ImgWindow / imgui_internal.h hard dependencies -- compiles
// standalone against pure upstream Dear ImGui (v1.84.2 through v1.92+).
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_WINDOW_CHROME
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_WINDOW_CHROME) && \
    !defined(CONTRIB_DISABLE_WINDOW_CHROME) && \
    !defined(IMGUI_DISABLE_WINDOW_CHROME)

#ifndef IMGUI_WINDOW_CHROME_H
#define IMGUI_WINDOW_CHROME_H
#define IMGEE_WINDOW_CHROME_DOCK_DEFINED               1
#define IMGEE_WINDOW_CHROME_SERIALIZE_DEFINED          1
#define IMGEE_WINDOW_CHROME_DRAG_TOOLTIP_DEFINED       1
#define IMGEE_WINDOW_CHROME_VR_FOLLOW_DEFINED          1
#define IMGEE_WINDOW_CHROME_ROW2_MODE_DEFINED          1
#define IMGEE_WINDOW_CHROME_NESTED_POPUP_STATE_DEFINED 1
#define IMGEE_WINDOW_CHROME_HUD_READOUT_DEFINED        1

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#if defined(__has_include)
    #if __has_include("imgui.h")
        #include "imgui.h"
    #else
        #include <imgui.h>
    #endif
#else
    #include "imgui.h"
#endif

// Pull in sibling ImGee extensions & widgets when available (respecting all IMGEE_DISABLE_* flags)
#if defined(__has_include)
    #if __has_include("../TimedTooltip/imgui_tooltip_ext.h")
        #include "../TimedTooltip/imgui_tooltip_ext.h"
    #endif
    #if __has_include("../Typography/imgui_font_roles.h")
        #include "../Typography/imgui_font_roles.h"
    #endif
    #if __has_include("../Viewport/imgui_zoomable_viewport.h")
        #include "../Viewport/imgui_zoomable_viewport.h"
    #endif
    #if __has_include("../../widgets/imgui_icons.h")
        #include "../../widgets/imgui_icons.h"
    #endif
    #if __has_include("../../widgets/imgui_mouse_wheel_controls.h")
        #include "../../widgets/imgui_mouse_wheel_controls.h"
    #endif
    #if __has_include("../../widgets/imgui_toggle_buttons.h")
        #include "../../widgets/imgui_toggle_buttons.h"
    #endif
    #if __has_include("../../themes/imgui_styles.h")
        #include "../../themes/imgui_styles.h"
    #endif
#else
    #include "../TimedTooltip/imgui_tooltip_ext.h"
    #include "../Typography/imgui_font_roles.h"
    #include "../Viewport/imgui_zoomable_viewport.h"
    #include "../../widgets/imgui_icons.h"
    #include "../../widgets/imgui_mouse_wheel_controls.h"
    #include "../../widgets/imgui_toggle_buttons.h"
    #include "../../themes/imgui_styles.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef IMGEE_DYNAMIC_CURSORS_DEFINED
#define IMGEE_DYNAMIC_CURSORS_DEFINED
namespace ImGui {
    namespace Detail {
        inline bool& GetDynamicCursorsEnabledStorage() {
            static bool s_Enabled = true;
            return s_Enabled;
        }
        inline void SetActiveMouseCursor(ImGuiMouseCursor cursor) {
            if (GetDynamicCursorsEnabledStorage()) {
                ImGui::SetMouseCursor(cursor);
            }
        }
    } // namespace Detail

    inline void SetDynamicCursorsEnabled(bool enabled = true) {
        Detail::GetDynamicCursorsEnabledStorage() = enabled;
    }

    inline bool GetDynamicCursorsEnabled() {
        return Detail::GetDynamicCursorsEnabledStorage();
    }
} // namespace ImGui
#endif // IMGEE_DYNAMIC_CURSORS_DEFINED

namespace ImGui {

// ============================================================================
// 1. Public POD Types: Tiers, Width Policies, Config, Host, State & Actions
// ============================================================================

enum class WindowChromeTier {
    Panel  = 0, // Level 1: Full Row-1 drag bar + fixed-1.0x Row-2 inline controls (Top-Left Zoom)
    Widget = 1, // Level 2: Compact Row-1 with [Gear] Configurator popover
    Strip  = 2  // Level 3: Ultra-compact single-row micro strip with inline Flipside back-face
};

enum class WindowChromeWidthPolicy {
    MinWidthLock     = 0, // Default for Panels: CalcChromeMinWidth() sets minimum width floor
    AdaptiveCollapse = 1  // Opt-in binary collapse: Full Row 2 <-> [Gear] Configurator (~16px hysteresis)
};

enum class WindowChromeRow2Mode : int {
    OverlayDrawer = 0, // Default for Panel: sleek 1-row Row 1 with [Gear]; clicking [Gear] opens a full-width 1-line -> 2-line -> compact overlay drawer directly beneath Row 1
    InlineAlways  = 1  // Always-visible inline Row 2 (preserves legacy MinWidthLock / AdaptiveCollapse inline bar for hosts that explicitly opt in)
};

enum WindowChromeTheme_ {
    WindowChromeTheme_Charcoal = 0, // Sleek slate/graphite studio default
    WindowChromeTheme_Rusty    = 1, // Warm aviation bronze / terracotta
    WindowChromeTheme_Dark     = 2, // Stock ImGui Dark
    WindowChromeTheme_Classic  = 3, // Stock ImGui Classic
    WindowChromeTheme_Light    = 4, // High-contrast Paper Light / ImGui Light
    WindowChromeTheme_COUNT    = 5
};
typedef int WindowChromeTheme;

enum WindowChromeGlyph {
    WindowChromeGlyph_None = 0,
    WindowChromeGlyph_Gear,
    WindowChromeGlyph_CursorOn,
    WindowChromeGlyph_CursorOff,
    WindowChromeGlyph_PopOut,
    WindowChromeGlyph_PopIn,
    WindowChromeGlyph_Close,
    WindowChromeGlyph_Reset,
    WindowChromeGlyph_Dock,
    WindowChromeGlyph_Undock,
    WindowChromeGlyph_Back,
    WindowChromeGlyph_VrFollow
};

struct WindowChromeConfig {
    // --- Tier & Layout Policy ---
    WindowChromeTier        tier                   = WindowChromeTier::Panel;
    WindowChromeWidthPolicy width_policy           = WindowChromeWidthPolicy::MinWidthLock;
    const char*             title                  = nullptr;      // Row-1 title text (nullptr/empty omits title)
    const char*             id_prefix              = "##imgee_wc"; // Unique ID scope for chrome widgets

    // --- Zoom Bounds & Commit Policy ---
    float                   min_zoom               = 0.75f;
    float                   max_zoom               = 2.00f;
    float                   default_zoom           = 1.00f;
    float                   zoom_wheel_step        = 0.05f;
    float                   zoom_button_step       = 0.05f;
    float                   zoom_commit_delay_sec  = 0.0f;  // <= 0 commits immediately (or 0.325s if host.debounce_zoom_resize); > 0 debounces wheel/stepper commits

    // --- Split Glass Opacity & Opaque Saturation Bounds ---
    float                   glass_opacity_min      = 0.20f;
    float                   glass_opacity_max      = 1.00f;
    float                   glass_opacity_default  = 0.95f;
    float                   opaque_sat_min         = 0.00f;
    float                   opaque_sat_max         = 1.00f;
    float                   opaque_sat_default     = 1.00f;
    float                   opacity_wheel_step     = 0.02f;

    // --- Feature Toggles ---
    bool                    enable_row1            = true;
    bool                    center_title           = true;  // Center Row-1 title across window (clamped safely to drag strip)
    bool                    show_drag_bar          = true;  // Draw subtle drag-track visual affordance behind Row-1 title in-sim
    bool                    enable_close_button    = true;
    bool                    enable_popout_button   = true;
    bool                    enable_zoom            = true;
    bool                    enable_fit             = true;
    bool                    enable_theme           = true;
    bool                    enable_glass           = true;
    bool                    enable_opacity         = true;
    bool                    enable_cursor_toggle   = true;
    bool                    show_separator         = true;

    // --- AdaptiveCollapse Deadband Hysteresis (~16px per RFC Section 4.2) ---
    float                   collapse_hysteresis_px = 16.0f;

    // --- Optional Custom Theme List (nullptr = built-in 5 ImGee presets) ---
    const char* const*      theme_names            = nullptr;
    int                     theme_count            = 0;

    // --- Monitor-Edge Docking Chrome (2D in-sim only; pure POD, zero XPLM coupling) ---
    bool                    enable_dock_button     = false;   // Adds [Dock]/[Unpin] button in Row 1, [Gear], & Strip Flipside
    const char*             dock_tab_icon          = nullptr; // Optional icon name for collapsed edge tab (defaults to inward chevron)
    const char*             dock_tab_label         = nullptr; // Optional short label for collapsed edge tab (falls back to title)

    // --- Optional Row-1 Drag-Bar Tooltip Override (nullptr = built-in default) ---
    const char*             drag_bar_tooltip       = nullptr; // Custom Markdown (or plain text) tooltip for Row-1 drag track

    // --- VR-Only Row-1 "Follow on Teleport" Toggle (zero pixels in 2D / Pop-Out) ---
    bool                    enable_vr_follow_button = true;   // Renders strictly when host.is_in_vr == true

    // --- Panel Row-2 Presentation Policy (Flavor C Overlay Drawer vs. Legacy Inline Bar) ---
    WindowChromeRow2Mode    row2_mode               = WindowChromeRow2Mode::OverlayDrawer;
};

struct WindowChromeHost {
    bool  supports_transparency    = true;  // False when popped-out OS window or host lacks alpha blending
    bool  is_self_decorated        = true;  // True for in-sim SelfDecorated / SelfDecoratedResizable windows
    bool  is_popped_out            = false; // True when hosted in a native OS window
    bool  is_in_vr                 = false; // True when displayed inside VR headset
    bool  is_in_front              = true;  // False when another window/desktop took focus
    bool  is_moving                = false; // True while host window is actively being dragged
    bool  is_resizable             = true;  // False for fixed-aspect widgets (hides [Fit])
    bool  scale_on_zoom            = true;  // False for reflowing prose manuals (hides [Fit])
    bool  can_fit                  = true;  // True when [Fit] is actionable (dimmed when false && !has_fit_undo)
    bool  has_fit_undo             = false; // True when clicking [Fit] restores the pre-Fit snapshot
    float top_right_inset          = 0.0f;  // Extra right-side inset to avoid host-drawn corner controls
    bool  debounce_zoom_resize     = false; // True when host wants debounced zoom commits (e.g. VR / anchor mismatch)
    bool  is_dockable              = false; // True when host window supports monitor-edge docking
    bool  is_docked                = false; // True when collapsed to edge tab / auto-hide sensor strip
    bool  is_peek_expanded         = false; // True when temporarily bloomed out from a docked edge
    int   dock_edge                = 0;     // 0=None, 1=Left, 2=Right, 3=Top, 4=Bottom
    int   dock_visibility          = 0;     // 0=AlwaysShowTab, 1=AutoHideUntilHover
    int   dock_expand_mode         = 2;     // 0=ClickToRestoreFloating, 1=EdgeDrawerClickToggle, 2=EdgeDrawerHoverPeek
    bool  supports_right_drag_move = false; // True when host supports right-dragging anywhere inside the window to move it
    bool  vr_follow_on_teleport    = false; // True when VR window follows the user on VR seat-hops & external walkarounds
};

struct WindowChromeState {
    int   theme_index       = WindowChromeTheme_Charcoal;
    bool  glass_on          = true;
    float glass_opacity     = 0.95f;
    float opaque_saturation = 1.00f;
    bool  dynamic_cursors   = true;
    bool  configurator_open = false;
    bool  flipside_open     = false;

#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
    ZoomableViewportState viewport;
#else
    struct FallbackZoomState {
        float zoom         = 1.00f;
        float default_zoom = 1.00f;
        float last_zoom    = 1.00f;
        float min_zoom     = 0.75f;
        float max_zoom     = 2.00f;
        float wheel_step   = 0.05f;
        float button_step  = 0.05f;

        float Clamp(float v) const {
            const float lo = (min_zoom > 0.05f) ? min_zoom : 0.05f;
            const float hi = (max_zoom >= lo) ? max_zoom : lo;
            return (v < lo) ? lo : ((v > hi) ? hi : v);
        }
        bool SetZoom(float z) {
            const float c = std::round(Clamp(z) * 1000.0f) / 1000.0f;
            const bool ch = std::fabs(c - zoom) > 0.0005f;
            zoom = c;
            return ch;
        }
        bool StepZoom(float d) { return SetZoom(zoom + d); }
        bool ToggleResetZoom() {
            const float base = Clamp(default_zoom);
            if (std::fabs(zoom - base) > 0.0005f) {
                last_zoom = zoom;
                zoom = base;
                return true;
            }
            const float prev = Clamp(last_zoom);
            if (std::fabs(prev - base) > 0.0005f) {
                zoom = prev;
                return true;
            }
            return false;
        }
        int GetZoomPercent() const { return static_cast<int>(std::round(zoom * 100.0f)); }
    } viewport;
#endif

    // Internal drag, debounce, popup & collapse hysteresis latches
    bool   zoom_slider_dragging     = false;
    float  _committed_zoom          = 1.00f;
    bool   _committed_zoom_init     = false;
    bool   _zoom_dirty              = false;
    bool   _zoom_commit_immediate   = false;
    double _last_zoom_edit_time     = -10.0;
    bool   _collapsed_to_popover    = false;
    bool   _was_collapsed_init      = false;
    bool   _popup_is_open_imgui     = false;
    bool   _popup_was_open          = false;
    bool   _gear_pressed_while_open = false;
    bool   _nested_popup_open       = false;
    char   _hud_text[32]            = {};
    double _hud_expire_time         = 0.0;
    float  _hud_fade_sec            = 0.35f;
    ImVec2 _gear_btn_min            = ImVec2(0.0f, 0.0f);
    ImVec2 _gear_btn_max            = ImVec2(0.0f, 0.0f);
    float  _last_min_width          = 0.0f;
    int    _dec_repeat_count        = 0;
    int    _inc_repeat_count        = 0;

    WindowChromeState() {
        viewport.min_zoom     = 0.75f;
        viewport.max_zoom     = 2.00f;
        viewport.default_zoom = 1.00f;
        viewport.zoom         = 1.00f;
        viewport.last_zoom    = 1.00f;
        viewport.wheel_step   = 0.05f;
        viewport.button_step  = 0.05f;
    }

    float GetZoom() const { return viewport.zoom; }

    void SetZoom(float target_zoom) {
        viewport.SetZoom(target_zoom);
        _committed_zoom      = viewport.zoom;
        _committed_zoom_init = true;
        _zoom_dirty          = false;
        _zoom_commit_immediate = false;
    }

    bool IsEffectiveGlass(const WindowChromeHost& host) const {
        return host.supports_transparency && glass_on;
    }
};

/** Displays a brief ephemeral status pill inside Row 1 (e.g. "Zoom 115%", "Opacity 85%", "Tint 70%")
 *  that holds at full opacity for `hold_sec` and fades smoothly over the final `fade_sec`.
 *  Zero extra windows, zero layout shift; works in 2D, Pop-Out, and VR. */
inline void ShowWindowChromeHud(WindowChromeState& state,
                                const char* text,
                                float hold_sec = 1.35f,
                                float fade_sec = 0.35f) {
    if (!text || text[0] == '\0') {
        state._hud_text[0]     = '\0';
        state._hud_expire_time = 0.0;
        return;
    }
    std::snprintf(state._hud_text, sizeof(state._hud_text), "%s", text);
    const float safe_hold = (hold_sec > 0.0f) ? hold_sec : 0.0f;
    const float safe_fade = (fade_sec > 0.05f) ? fade_sec : 0.05f;
    const double now      = (ImGui::GetCurrentContext() != nullptr) ? ImGui::GetTime() : 0.0;
    state._hud_fade_sec    = safe_fade;
    state._hud_expire_time = now + static_cast<double>(safe_hold + safe_fade);
}

struct WindowChromeActions {
    bool   close_requested   = false;
    bool   popout_toggled    = false;
    bool   want_popout       = false;
    bool   zoom_changed      = false; // Any live preview zoom edit this frame
    bool   zoom_committed    = false; // Host should apply window resize now (from_zoom -> to_zoom)
    float  from_zoom         = 1.00f;
    float  to_zoom           = 1.00f;
    bool   fit_requested     = false;
    bool   theme_changed     = false; // Host applies theme swap OUTSIDE any PushStyleColor scope
    bool   glass_changed     = false;
    bool   opacity_changed   = false; // Either glass_opacity or opaque_saturation changed
    bool   cursors_changed   = false;
    bool   is_collapsed      = false; // True when currently in Level-2 [Gear] Configurator mode
    ImVec2 drag_rect_min         = ImVec2(0.0f, 0.0f); // Window-local drag rect min for Layer-3 SetWindowDragArea
    ImVec2 drag_rect_max         = ImVec2(0.0f, 0.0f); // Window-local drag rect max for Layer-3 SetWindowDragArea
    float  measured_chrome_h     = 0.0f;  // Live 1.0x rendered chrome height (window-top to body start)
    bool   dock_toggled          = false; // User clicked [Dock]/[Unpin] or docked edge tab
    bool   want_dock             = false; // true = dock/collapse, false = expand/undock
    bool   dock_prefs_changed    = false; // User edited dock visibility or expand mode
    int    new_dock_visibility   = 0;     // 0=AlwaysShowTab, 1=AutoHideUntilHover
    int    new_dock_expand_mode  = 2;     // 0=ClickToRestoreFloating, 1=EdgeDrawerClickToggle, 2=EdgeDrawerHoverPeek
    bool   want_transient_canvas = false; // True when an open chrome popup overflows host available height
    bool   vr_follow_toggled     = false; // User clicked VR-only Row-1 [Magnet] Follow on Teleport toggle
    bool   want_vr_follow        = false; // Requested next vr_follow_on_teleport state (host applies cleanly)
};

// ============================================================================
// 2. Internal Pure-ImGui Helpers (Zero imgui_internal.h Hard Dependency)
// ============================================================================

namespace WindowChromeDetail {

    inline float ClampFloat(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    // Cross-version BeginDisabledCompat / EndDisabledCompat (ImGui v1.84.2 .. v1.92+)
    inline void BeginDisabledCompat(bool disabled) {
        if (!disabled) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
        ImGui::BeginDisabled(true);
#else
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.50f);
#endif
    }

    inline void EndDisabledCompat(bool disabled) {
        if (!disabled) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
        ImGui::EndDisabled();
#else
        ImGui::PopStyleVar();
#endif
    }

    // Cross-version PushButtonRepeatCompat / PopButtonRepeatCompat (public imgui.h only)
    inline void PushButtonRepeatCompat(bool repeat) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
        ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, repeat);
#else
        ImGui::PushButtonRepeat(repeat);
#endif
    }

    inline void PopButtonRepeatCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
        ImGui::PopItemFlag();
#else
        ImGui::PopButtonRepeat();
#endif
    }

    // Cross-version Escape key check (public imgui.h only)
    inline bool IsEscapePressedCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
        return ImGui::IsKeyPressed(ImGuiKey_Escape);
#else
        return ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_Escape));
#endif
    }

    // Cross-version ImDrawList AddPolyline / AddRect / PathStroke helpers (ImGui v1.80 .. v1.92.8+)
    inline void StrokePoints(ImDrawList* dl, const ImVec2* pts, int count, ImU32 col, float thickness, bool closed = false) {
        if (!dl || !pts || count < 2) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddPolyline(pts, count, col, thickness, closed ? ImDrawFlags_Closed : ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddPolyline(pts, count, col, closed ? ImDrawFlags_Closed : ImDrawFlags_None, thickness);
#else
        dl->AddPolyline(pts, count, col, closed, thickness);
#endif
    }

    inline void StrokeRect(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, float thickness) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddRect(p_min, p_max, col, rounding, thickness, ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddRect(p_min, p_max, col, rounding, ImDrawFlags_None, thickness);
#else
        dl->AddRect(p_min, p_max, col, rounding, 0, thickness);
#endif
    }

    inline void PathStrokeCompat(ImDrawList* dl, ImU32 col, float thickness, bool closed = false) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, thickness, closed ? ImDrawFlags_Closed : ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->PathStroke(col, closed ? ImDrawFlags_Closed : ImDrawFlags_None, thickness);
#else
        dl->PathStroke(col, closed, thickness);
#endif
    }

    enum ChromeRoundCorners {
        ChromeRound_All    = 0,
        ChromeRound_Left   = 1,
        ChromeRound_Right  = 2,
        ChromeRound_Top    = 3,
        ChromeRound_Bottom = 4
    };

    inline void FillRectCornersCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                      ImU32 col, float rounding, ChromeRoundCorners corners) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        ImDrawFlags fl = ImDrawFlags_RoundCornersAll;
        if (corners == ChromeRound_Left)        fl = ImDrawFlags_RoundCornersLeft;
        else if (corners == ChromeRound_Right)  fl = ImDrawFlags_RoundCornersRight;
        else if (corners == ChromeRound_Top)    fl = ImDrawFlags_RoundCornersTop;
        else if (corners == ChromeRound_Bottom) fl = ImDrawFlags_RoundCornersBottom;
        dl->AddRectFilled(p_min, p_max, col, rounding, fl);
#else
        ImDrawCornerFlags fl = ImDrawCornerFlags_All;
        if (corners == ChromeRound_Left)        fl = ImDrawCornerFlags_Left;
        else if (corners == ChromeRound_Right)  fl = ImDrawCornerFlags_Right;
        else if (corners == ChromeRound_Top)    fl = ImDrawCornerFlags_Top;
        else if (corners == ChromeRound_Bottom) fl = ImDrawCornerFlags_Bot;
        dl->AddRectFilled(p_min, p_max, col, rounding, fl);
#endif
    }

    inline void StrokeRectCornersCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                        ImU32 col, float rounding, float thickness, ChromeRoundCorners corners) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        ImDrawFlags fl = ImDrawFlags_RoundCornersAll;
        if (corners == ChromeRound_Left)        fl = ImDrawFlags_RoundCornersLeft;
        else if (corners == ChromeRound_Right)  fl = ImDrawFlags_RoundCornersRight;
        else if (corners == ChromeRound_Top)    fl = ImDrawFlags_RoundCornersTop;
        else if (corners == ChromeRound_Bottom) fl = ImDrawFlags_RoundCornersBottom;
        dl->AddRect(p_min, p_max, col, rounding, thickness, fl);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        ImDrawFlags fl = ImDrawFlags_RoundCornersAll;
        if (corners == ChromeRound_Left)        fl = ImDrawFlags_RoundCornersLeft;
        else if (corners == ChromeRound_Right)  fl = ImDrawFlags_RoundCornersRight;
        else if (corners == ChromeRound_Top)    fl = ImDrawFlags_RoundCornersTop;
        else if (corners == ChromeRound_Bottom) fl = ImDrawFlags_RoundCornersBottom;
        dl->AddRect(p_min, p_max, col, rounding, fl, thickness);
#else
        ImDrawCornerFlags fl = ImDrawCornerFlags_All;
        if (corners == ChromeRound_Left)        fl = ImDrawCornerFlags_Left;
        else if (corners == ChromeRound_Right)  fl = ImDrawCornerFlags_Right;
        else if (corners == ChromeRound_Top)    fl = ImDrawCornerFlags_Top;
        else if (corners == ChromeRound_Bottom) fl = ImDrawCornerFlags_Bot;
        dl->AddRect(p_min, p_max, col, rounding, fl, thickness);
#endif
    }

    inline bool ShouldShowDockControls(const WindowChromeHost& host) {
        return host.is_dockable && !host.is_in_vr && !host.is_popped_out;
    }

    inline bool ShouldShowDockRow1Button(const WindowChromeConfig& cfg, const WindowChromeHost& host) {
        return cfg.enable_dock_button && ShouldShowDockControls(host);
    }

    inline bool IsPanelOverlayDrawerMode(const WindowChromeConfig& cfg) {
        return (cfg.tier == WindowChromeTier::Panel) &&
               (cfg.row2_mode == WindowChromeRow2Mode::OverlayDrawer);
    }

    inline bool HasChromeSettingsControls(const WindowChromeConfig& cfg, const WindowChromeHost* host) {
        return cfg.enable_zoom || cfg.enable_theme || cfg.enable_glass || cfg.enable_opacity ||
               cfg.enable_cursor_toggle || (host != nullptr && ShouldShowDockControls(*host));
    }

    inline float CalcRow2GroupGap(float sp) {
        return std::round(sp * 1.25f);
    }

    inline bool ParseIntStrict(const char* s, int& out_val) {
        if (!s || !s[0]) return false;
        char* endp = nullptr;
        const long v = std::strtol(s, &endp, 10);
        if (!endp || endp == s || *endp != '\0') return false;
        out_val = static_cast<int>(v);
        return true;
    }

    inline bool ParseFloatStrict(const char* s, float& out_val) {
        if (!s || !s[0]) return false;
        char* endp = nullptr;
        const float v = std::strtof(s, &endp);
        if (!endp || endp == s || *endp != '\0' || !std::isfinite(v)) return false;
        out_val = v;
        return true;
    }

    inline bool IsLightThemeSurface(const ImGuiStyle* style_override = nullptr) {
        const ImGuiStyle& st = style_override ? *style_override : ImGui::GetStyle();
        const ImVec4& bg = st.Colors[ImGuiCol_WindowBg];
        return (0.2126f * bg.x + 0.7152f * bg.y + 0.0722f * bg.z) >= 0.50f;
    }

    // Resolve semantic Regular / Monospace font roles cleanly when Typography is present,
    // falling back to ImGui::GetFont() when Typography is omitted or disabled.
    // On light themes (Paper Light / ImGui Light), auto-selects explicitly registered
    // ImFontRole::Medium for crisp dark-on-light stems (zero visual change when unset).
    inline ImFont* ResolveRegularFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
#if defined(IMGEE_FONT_ROLE_MEDIUM_DEFINED)
        if (IsLightThemeSurface()) {
            if (ImFont* med = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Medium)) {
                return med;
            }
        }
#endif
        ImFont* f = ImGui::GetFont(ImGui::ImFontRole::Regular);
        if (f) return f;
#endif
        return ImGui::GetFont();
    }

    inline ImFont* ResolveMonoFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        ImFont* f = ImGui::GetFont(ImGui::ImFontRole::Monospace);
        if (f) return f;
#endif
        return ImGui::GetFont();
    }

    // Active scale-down override for tight Level-2 [Gear] popovers (strictly <= 1.0f).
    // Honored by ScopedChrome1xFont so nested sub-widgets never stomp back to 1.0x.
    inline float& GetChromeFontScaleOverride() {
        static float s_ScaleOverride = 1.0f;
        return s_ScaleOverride;
    }

    struct ScopedChromeFontScaleOverride {
        float prev = 1.0f;

        explicit ScopedChromeFontScaleOverride(float scale)
            : prev(GetChromeFontScaleOverride()) {
            GetChromeFontScaleOverride() = ClampFloat(scale, 0.50f, 1.0f);
        }

        ~ScopedChromeFontScaleOverride() {
            GetChromeFontScaleOverride() = prev;
        }
    };

    // Pure-public-imgui.h RAII scope pinning chrome text/widgets cleanly to 1.0x (or the active
    // <= 1.0x configurator popover scale-down override) without leaking font or scale changes
    // into body content (works on v1.84.2 .. v1.92+ with IMGUI_DISABLE_OBSOLETE_FUNCTIONS and
    // zero imgui_internal.h).
    struct ScopedChrome1xFont {
        bool  pushed_font     = false;
        bool  changed_scale   = false;
        float prev_win_scale  = 1.0f;

        explicit ScopedChrome1xFont(ImFont* desired_font = nullptr) {
            ImFont* target = desired_font ? desired_font : ResolveRegularFont();
            const float target_scale = ClampFloat(GetChromeFontScaleOverride(), 0.50f, 1.0f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            const ImGuiStyle& st = ImGui::GetStyle();
            const float base_sz = (target && target->LegacySize > 0.0f)
                ? target->LegacySize
                : ((st.FontSizeBase > 0.0f) ? st.FontSizeBase : 14.0f);
            const float global_mult = ((st.FontScaleMain > 0.05f) ? st.FontScaleMain : 1.0f) *
                                      ((st.FontScaleDpi  > 0.05f) ? st.FontScaleDpi  : 1.0f);
            float win_scale_ratio = 1.0f;
            if (st.FontSizeBase > 0.0f && ImGui::GetFontSize() > 0.0f) {
                const float observed_mult = ImGui::GetFontSize() / st.FontSizeBase;
                win_scale_ratio = observed_mult / global_mult;
                if (win_scale_ratio < 0.10f || win_scale_ratio > 10.0f) {
                    win_scale_ratio = 1.0f;
                }
            }
            const float scaled_base = base_sz * target_scale;
            const float req_unscaled = (std::fabs(win_scale_ratio - 1.0f) > 0.01f)
                ? (scaled_base / win_scale_ratio)
                : scaled_base;
            ImGui::PushFont(target, req_unscaled);
            pushed_font = true;
#else
            ImFont* cur_font = ImGui::GetFont();
            const float global_scale = (ImGui::GetIO().FontGlobalScale > 0.05f) ? ImGui::GetIO().FontGlobalScale : 1.0f;
            if (cur_font && cur_font->FontSize > 0.0f && ImGui::GetFontSize() > 0.0f) {
                const float observed = ImGui::GetFontSize() / (cur_font->FontSize * global_scale);
                if (observed > 0.05f && std::fabs(observed - target_scale) > 0.005f) {
                    prev_win_scale = observed;
                    ImGui::SetWindowFontScale(target_scale);
                    changed_scale = true;
                }
            }
            if (target && target != cur_font) {
                ImGui::PushFont(target);
                pushed_font = true;
            }
#endif
        }

        ~ScopedChrome1xFont() {
            if (pushed_font) {
                ImGui::PopFont();
            }
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 19200)
            if (changed_scale) {
                ImGui::SetWindowFontScale(prev_win_scale);
            }
#endif
        }
    };

    inline void SetChromeCursor(const WindowChromeState& state, ImGuiMouseCursor cursor) {
        if (state.dynamic_cursors) {
            ImGui::Detail::SetActiveMouseCursor(cursor);
        }
    }

    // Delayed tooltip bridge (never calls stock SetTooltip/BeginTooltip -- UX Manifesto Tenet VI)
    inline void ShowChromeTooltip(ImGuiID item_id, bool hovered, const char* text) {
        if (!text || text[0] == '\0') return;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::TextProxy(item_id, hovered, "%s", text);
#else
        (void)item_id;
        (void)hovered;
#endif
    }

    inline void ShowChromeTooltipMD(ImGuiID item_id, bool hovered, const char* md_text, const char* plain_text = nullptr) {
        if (!md_text || md_text[0] == '\0') return;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        ImGui::TimedTooltip::TextMDProxy(item_id, hovered, "%s", md_text);
        (void)plain_text;
#else
        ImGui::TimedTooltip::TextProxy(item_id, hovered, "%s", (plain_text && plain_text[0] != '\0') ? plain_text : md_text);
#endif
#else
        (void)item_id;
        (void)hovered;
        (void)plain_text;
#endif
    }

    inline const char* ResolveDragBarTooltipText(const WindowChromeConfig& cfg,
                                                 const WindowChromeHost& host,
                                                 bool markdown) {
        if (cfg.drag_bar_tooltip && cfg.drag_bar_tooltip[0] != '\0') {
            return cfg.drag_bar_tooltip;
        }
        if (markdown) {
            return host.supports_right_drag_move
                ? "### Window Drag Bar\nLeft-drag anywhere along this top bar (or right-drag anywhere inside the window) to move it."
                : "### Window Drag Bar\nLeft-drag anywhere along this top bar to move the window.";
        }
        return host.supports_right_drag_move
            ? "Window Drag Bar\n\nLeft-drag anywhere along this top bar (or right-drag anywhere inside the window) to move it."
            : "Window Drag Bar\n\nLeft-drag anywhere along this top bar to move the window.";
    }

    inline const char* ResolveGearTooltipText(const WindowChromeHost& host,
                                              bool is_open,
                                              bool markdown) {
        if (is_open) {
            return "Close window settings";
        }
        if (host.is_in_vr) {
            return markdown
                ? "**Window Settings**\n\nClick to open Zoom, Theme, Glass & Cursor controls."
                : "Window Settings\n\nClick to open Zoom, Theme, Glass & Cursor controls.";
        }
        const bool is_macos = (ImGui::GetCurrentContext() != nullptr) && ImGui::GetIO().ConfigMacOSXBehaviors;
        const bool show_right_drag = !host.is_popped_out && host.supports_right_drag_move;
        if (is_macos) {
            if (show_right_drag) {
                return markdown
                    ? "**Window Settings**\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\n*Shortcuts (anywhere over window):*\n- <kbd>Cmd + Wheel</kbd> -- Zoom window\n- <kbd>Option + Wheel</kbd> -- Glass Opacity / Backdrop Tint\n- **Right-drag** anywhere -- Move window"
                    : "Window Settings\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\nShortcuts (anywhere over window):\n- Cmd + Wheel -- Zoom window\n- Option + Wheel -- Glass Opacity / Backdrop Tint\n- Right-drag anywhere -- Move window";
            }
            return markdown
                ? "**Window Settings**\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\n*Shortcuts (anywhere over window):*\n- <kbd>Cmd + Wheel</kbd> -- Zoom window\n- <kbd>Option + Wheel</kbd> -- Glass Opacity / Backdrop Tint"
                : "Window Settings\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\nShortcuts (anywhere over window):\n- Cmd + Wheel -- Zoom window\n- Option + Wheel -- Glass Opacity / Backdrop Tint";
        }
        if (show_right_drag) {
            return markdown
                ? "**Window Settings**\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\n*Shortcuts (anywhere over window):*\n- <kbd>Ctrl + Wheel</kbd> -- Zoom window\n- <kbd>Alt + Wheel</kbd> -- Glass Opacity / Backdrop Tint\n- **Right-drag** anywhere -- Move window"
                : "Window Settings\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\nShortcuts (anywhere over window):\n- Ctrl + Wheel -- Zoom window\n- Alt + Wheel -- Glass Opacity / Backdrop Tint\n- Right-drag anywhere -- Move window";
        }
        return markdown
            ? "**Window Settings**\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\n*Shortcuts (anywhere over window):*\n- <kbd>Ctrl + Wheel</kbd> -- Zoom window\n- <kbd>Alt + Wheel</kbd> -- Glass Opacity / Backdrop Tint"
            : "Window Settings\n\nClick to open Zoom, Theme, Glass & Cursor controls.\n\nShortcuts (anywhere over window):\n- Ctrl + Wheel -- Zoom window\n- Alt + Wheel -- Glass Opacity / Backdrop Tint";
    }

    inline const char* const* GetDefaultThemeNames(int& out_count) {
        static const char* const kNames[WindowChromeTheme_COUNT] = {
            "Charcoal",
            "Rusty",
            "ImGui Dark",
            "ImGui Classic",
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            "Paper Light"
#else
            "ImGui Light"
#endif
        };
        out_count = WindowChromeTheme_COUNT;
        return kNames;
    }

    inline const char* const* ResolveThemeNames(const WindowChromeConfig& cfg, int& out_count) {
        if (cfg.theme_names && cfg.theme_count > 0) {
            out_count = cfg.theme_count;
            return cfg.theme_names;
        }
        return GetDefaultThemeNames(out_count);
    }

    inline void SyncViewportBounds(const WindowChromeConfig& cfg, WindowChromeState& state) {
        state.viewport.min_zoom     = (cfg.min_zoom > 0.05f) ? cfg.min_zoom : 0.05f;
        state.viewport.max_zoom     = (cfg.max_zoom >= state.viewport.min_zoom) ? cfg.max_zoom : state.viewport.min_zoom;
        state.viewport.default_zoom = state.viewport.Clamp(cfg.default_zoom);
        state.viewport.wheel_step   = (cfg.zoom_wheel_step > 0.0f) ? cfg.zoom_wheel_step : 0.05f;
        state.viewport.button_step  = (cfg.zoom_button_step > 0.0f) ? cfg.zoom_button_step : 0.05f;
        state.viewport.zoom         = state.viewport.Clamp(state.viewport.zoom);
        if (!state._committed_zoom_init) {
            state._committed_zoom      = state.viewport.zoom;
            state._committed_zoom_init = true;
        }
    }

    inline bool ShouldShowFitButton(const WindowChromeConfig& cfg, const WindowChromeHost& host) {
        return cfg.enable_fit && host.is_resizable && host.scale_on_zoom;
    }

    inline float ResolveEffectiveCommitDelay(const WindowChromeConfig& cfg, const WindowChromeHost& host) {
        if (cfg.zoom_commit_delay_sec > 0.0f) {
            return cfg.zoom_commit_delay_sec;
        }
        return host.debounce_zoom_resize ? 0.325f : 0.0f;
    }

    inline void RecordZoomEdit(WindowChromeState& state, bool immediate) {
        state._zoom_dirty = true;
        if (immediate) {
            state._zoom_commit_immediate = true;
        } else {
            state._last_zoom_edit_time = ImGui::GetTime();
        }
    }

    inline void FlushZoomCommit(const WindowChromeConfig& cfg, const WindowChromeHost& host,
                                WindowChromeState& state, WindowChromeActions& actions) {
        if (!state._zoom_dirty || state.zoom_slider_dragging) {
            return;
        }
        const float delay_sec = ResolveEffectiveCommitDelay(cfg, host);
        const bool elapsed = (delay_sec <= 0.0f) ||
                             ((ImGui::GetTime() - state._last_zoom_edit_time) >= static_cast<double>(delay_sec));
        if (state._zoom_commit_immediate || elapsed) {
            const float old_z = state._committed_zoom;
            const float new_z = state.viewport.zoom;
            state._committed_zoom        = new_z;
            state._zoom_dirty            = false;
            state._zoom_commit_immediate = false;
            if (std::fabs(new_z - old_z) > 0.0005f) {
                actions.zoom_committed = true;
                actions.from_zoom      = old_z;
                actions.to_zoom        = new_z;
            }
        }
    }

} // namespace WindowChromeDetail

// ============================================================================
// 3. Shared Theme & Neutral Opaque Backdrop Helpers (Light / Dark Polarity)
// ============================================================================

inline void ApplyWindowChromeTheme(int theme_index, ImGuiStyle* dst = nullptr) {
    ImGuiStyle* style = dst ? dst : &ImGui::GetStyle();
    switch (theme_index) {
        case WindowChromeTheme_Charcoal:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsCharcoal(style);
#else
            ImGui::StyleColorsDark(style);
#endif
            break;
        case WindowChromeTheme_Rusty:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsRusty(style);
#else
            ImGui::StyleColorsDark(style);
#endif
            break;
        case WindowChromeTheme_Dark:
            ImGui::StyleColorsDark(style);
            break;
        case WindowChromeTheme_Classic:
            ImGui::StyleColorsClassic(style);
            break;
        case WindowChromeTheme_Light:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsPaperLight(style);
#else
            ImGui::StyleColorsLight(style);
#endif
            break;
        default:
            break;
    }
}

// Computes the 100% opaque neutral backdrop color honoring active theme luminance polarity:
// dark neutral for dark themes, clean light neutral for Paper Light / ImGui Light.
inline ImVec4 GetWindowChromeBackdropColor(const ImGuiStyle* style_override = nullptr) {
    const ImGuiStyle& st = style_override ? *style_override : ImGui::GetStyle();
    const ImVec4& bg = st.Colors[ImGuiCol_WindowBg];
    const float lum = 0.2126f * bg.x + 0.7152f * bg.y + 0.0722f * bg.z;
    if (lum >= 0.50f) {
        return ImVec4(0.95f, 0.95f, 0.96f, 1.00f);
    }
    return ImVec4(0.11f, 0.12f, 0.14f, 1.00f);
}

// Paints a 100% opaque neutral backdrop and composites ImGuiCol_WindowBg over it at
// alpha = opaque_saturation when effective_glass is false (opaque mode or popped-out OS
// window), keeping light themes crisp at low Saturation and making the slider responsive.
inline void DrawWindowChromeBackdrop(const WindowChromeHost& host,
                                     const WindowChromeState& state,
                                     float rounding = -1.0f) {
    if (state.IsEffectiveGlass(host)) {
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (!dl) return;
    const ImVec2 win_pos  = ImGui::GetWindowPos();
    const ImVec2 win_size = ImGui::GetWindowSize();
    const ImVec2 win_max(win_pos.x + win_size.x, win_pos.y + win_size.y);
    const float eff_rounding = (rounding >= 0.0f) ? rounding : ImGui::GetStyle().WindowRounding;
    const ImVec4 neutral = GetWindowChromeBackdropColor();
    dl->AddRectFilled(win_pos, win_max, ImGui::ColorConvertFloat4ToU32(neutral), eff_rounding);

    const float sat = WindowChromeDetail::ClampFloat(state.opaque_saturation, 0.0f, 1.0f);
    if (sat > 0.001f) {
        ImVec4 tinted = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        tinted.w = sat;
        dl->AddRectFilled(win_pos, win_max, ImGui::ColorConvertFloat4ToU32(tinted), eff_rounding);
    }
}

// ============================================================================
// 4. Shared Vector Glyphs & Icon Button Primitive
// ============================================================================

inline void DrawWindowChromeGlyph(ImDrawList* dl,
                                  const ImVec2& center,
                                  float glyph_sz,
                                  ImU32 col,
                                  WindowChromeGlyph glyph) {
    if (!dl || glyph == WindowChromeGlyph_None) return;
    const float r  = glyph_sz * 0.5f;
    const float sw = (std::max)(1.25f, glyph_sz * 0.115f);

    switch (glyph) {
        case WindowChromeGlyph_Gear: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - r, center.y - r), glyph_sz, col, "gear")) {
                break;
            }
#endif
            // 8-tooth procedural fallback matching ImGee's upgraded 8-tooth gear
            static constexpr float kPi = 3.14159265f;
            const int teeth = 8;
            const float r_out = glyph_sz * 0.43f;
            const float r_in  = glyph_sz * 0.31f;
            const float r_hl  = glyph_sz * 0.16f;
            const float half_tip  = kPi / (static_cast<float>(teeth) * 2.8f);
            const float half_base = half_tip + 0.10f;
            dl->AddCircle(center, (r_in + r_hl) * 0.5f, col, 20, r_in - r_hl);
            for (int ti = 0; ti < teeth; ++ti) {
                const float a = static_cast<float>(ti) * (2.0f * kPi / static_cast<float>(teeth));
                const ImVec2 q[4] = {
                    ImVec2(center.x + std::cos(a - half_base) * (r_in - 0.5f), center.y + std::sin(a - half_base) * (r_in - 0.5f)),
                    ImVec2(center.x + std::cos(a - half_tip)  * r_out,         center.y + std::sin(a - half_tip)  * r_out),
                    ImVec2(center.x + std::cos(a + half_tip)  * r_out,         center.y + std::sin(a + half_tip)  * r_out),
                    ImVec2(center.x + std::cos(a + half_base) * (r_in - 0.5f), center.y + std::sin(a + half_base) * (r_in - 0.5f))
                };
                dl->AddConvexPolyFilled(q, 4, col);
            }
            break;
        }
        case WindowChromeGlyph_CursorOn:
        case WindowChromeGlyph_CursorOff: {
            const ImVec2 poly[7] = {
                ImVec2(center.x - r * 0.52f, center.y - r * 0.78f),
                ImVec2(center.x - r * 0.52f, center.y + r * 0.54f),
                ImVec2(center.x - r * 0.16f, center.y + r * 0.22f),
                ImVec2(center.x + r * 0.08f, center.y + r * 0.78f),
                ImVec2(center.x + r * 0.30f, center.y + r * 0.68f),
                ImVec2(center.x + r * 0.06f, center.y + r * 0.14f),
                ImVec2(center.x + r * 0.48f, center.y + r * 0.14f)
            };
            if (glyph == WindowChromeGlyph_CursorOn) {
                dl->AddTriangleFilled(poly[0], poly[1], poly[6], col);
                const ImVec2 stem[4] = { poly[2], poly[3], poly[4], poly[5] };
                dl->AddConvexPolyFilled(stem, 4, col);
            } else {
                WindowChromeDetail::StrokePoints(dl, poly, 7, col, sw, true);
            }
            break;
        }
        case WindowChromeGlyph_PopOut: {
            WindowChromeDetail::StrokeRect(
                dl,
                ImVec2(center.x - r * 0.72f, center.y - r * 0.40f),
                ImVec2(center.x + r * 0.40f, center.y + r * 0.72f),
                col, 1.2f, sw);
            const ImVec2 diag[2] = {
                ImVec2(center.x - r * 0.05f, center.y + r * 0.05f),
                ImVec2(center.x + r * 0.72f, center.y - r * 0.72f)
            };
            const ImVec2 head[3] = {
                ImVec2(center.x + r * 0.22f, center.y - r * 0.72f),
                ImVec2(center.x + r * 0.72f, center.y - r * 0.72f),
                ImVec2(center.x + r * 0.72f, center.y - r * 0.22f)
            };
            WindowChromeDetail::StrokePoints(dl, diag, 2, col, sw);
            WindowChromeDetail::StrokePoints(dl, head, 3, col, sw);
            break;
        }
        case WindowChromeGlyph_PopIn: {
            WindowChromeDetail::StrokeRect(
                dl,
                ImVec2(center.x - r * 0.72f, center.y - r * 0.40f),
                ImVec2(center.x + r * 0.40f, center.y + r * 0.72f),
                col, 1.2f, sw);
            const ImVec2 diag[2] = {
                ImVec2(center.x + r * 0.72f, center.y - r * 0.72f),
                ImVec2(center.x - r * 0.08f, center.y + r * 0.08f)
            };
            const ImVec2 head[3] = {
                ImVec2(center.x - r * 0.08f, center.y - r * 0.36f),
                ImVec2(center.x - r * 0.08f, center.y + r * 0.08f),
                ImVec2(center.x + r * 0.36f, center.y + r * 0.08f)
            };
            WindowChromeDetail::StrokePoints(dl, diag, 2, col, sw);
            WindowChromeDetail::StrokePoints(dl, head, 3, col, sw);
            break;
        }
        case WindowChromeGlyph_Close: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - r, center.y - r), glyph_sz, col, "cross")) {
                break;
            }
#endif
            const float d = r * 0.60f;
            dl->AddLine(ImVec2(center.x - d, center.y - d), ImVec2(center.x + d, center.y + d), col, sw * 1.15f);
            dl->AddLine(ImVec2(center.x + d, center.y - d), ImVec2(center.x - d, center.y + d), col, sw * 1.15f);
            break;
        }
        case WindowChromeGlyph_Reset: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - r, center.y - r), glyph_sz, col, "undo")) {
                break;
            }
#endif
            static constexpr float kPi = 3.14159265f;
            dl->PathClear();
            dl->PathArcTo(center, r * 0.68f, -kPi * 0.70f, kPi * 0.85f, 12);
            WindowChromeDetail::PathStrokeCompat(dl, col, sw, false);
            const ImVec2 tip(center.x - r * 0.42f, center.y - r * 0.56f);
            const ImVec2 ah[3] = {
                ImVec2(tip.x - r * 0.24f, tip.y + r * 0.32f),
                tip,
                ImVec2(tip.x + r * 0.34f, tip.y + r * 0.14f)
            };
            WindowChromeDetail::StrokePoints(dl, ah, 3, col, sw);
            break;
        }
        case WindowChromeGlyph_Dock: {
            // Dock-to-edge glyph: vertical bezel bar on right + inward arrow pointing toward bezel
            dl->AddLine(ImVec2(center.x + r * 0.64f, center.y - r * 0.68f),
                        ImVec2(center.x + r * 0.64f, center.y + r * 0.68f), col, sw * 1.25f);
            const ImVec2 shaft[2] = {
                ImVec2(center.x - r * 0.68f, center.y),
                ImVec2(center.x + r * 0.28f, center.y)
            };
            const ImVec2 head[3] = {
                ImVec2(center.x - r * 0.08f, center.y - r * 0.40f),
                ImVec2(center.x + r * 0.30f, center.y),
                ImVec2(center.x - r * 0.08f, center.y + r * 0.40f)
            };
            WindowChromeDetail::StrokePoints(dl, shaft, 2, col, sw);
            WindowChromeDetail::StrokePoints(dl, head, 3, col, sw);
            break;
        }
        case WindowChromeGlyph_Undock: {
            // Undock / unpin-to-float glyph: bezel bar on right + outward arrow pointing away from edge
            dl->AddLine(ImVec2(center.x + r * 0.64f, center.y - r * 0.68f),
                        ImVec2(center.x + r * 0.64f, center.y + r * 0.68f), col, sw * 1.15f);
            const ImVec2 shaft[2] = {
                ImVec2(center.x + r * 0.30f, center.y),
                ImVec2(center.x - r * 0.62f, center.y)
            };
            const ImVec2 head[3] = {
                ImVec2(center.x - r * 0.22f, center.y - r * 0.40f),
                ImVec2(center.x - r * 0.64f, center.y),
                ImVec2(center.x - r * 0.22f, center.y + r * 0.40f)
            };
            WindowChromeDetail::StrokePoints(dl, shaft, 2, col, sw);
            WindowChromeDetail::StrokePoints(dl, head, 3, col, sw);
            break;
        }
        case WindowChromeGlyph_Back: {
            const ImVec2 chev[3] = {
                ImVec2(center.x + r * 0.26f, center.y - r * 0.56f),
                ImVec2(center.x - r * 0.32f, center.y),
                ImVec2(center.x + r * 0.26f, center.y + r * 0.56f)
            };
            WindowChromeDetail::StrokePoints(dl, chev, 3, col, sw * 1.1f);
            break;
        }
        case WindowChromeGlyph_VrFollow: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::DrawIconUnified(dl, ImVec2(center.x - r, center.y - r), glyph_sz, col, "magnet", nullptr, true, nullptr)) {
                break;
            }
#endif
            // Crisp zero-bias procedural U-magnet fallback when icons are disabled
            static constexpr float kPi = 3.14159265f;
            const float mr        = r * 0.56f;
            const float u_sw      = (std::max)(1.4f, glyph_sz * 0.155f);
            const float cap_hw    = u_sw * 0.58f;
            const float top_y     = center.y - r * 0.74f;
            const float tip_bot_y = center.y - r * 0.52f;
            const float body_y    = center.y - r * 0.34f;
            const float arch_cy   = center.y + r * 0.12f;
            dl->AddRectFilled(ImVec2(center.x - mr - cap_hw, top_y),
                              ImVec2(center.x - mr + cap_hw, tip_bot_y), col);
            dl->AddRectFilled(ImVec2(center.x + mr - cap_hw, top_y),
                              ImVec2(center.x + mr + cap_hw, tip_bot_y), col);
            dl->PathClear();
            dl->PathLineTo(ImVec2(center.x - mr, body_y));
            dl->PathLineTo(ImVec2(center.x - mr, arch_cy));
            dl->PathArcTo(ImVec2(center.x, arch_cy), mr, kPi, 0.0f, 16);
            dl->PathLineTo(ImVec2(center.x + mr, body_y));
            WindowChromeDetail::PathStrokeCompat(dl, col, u_sw, false);
            break;
        }
        default:
            break;
    }
}

namespace WindowChromeDetail {

    inline bool ChromeGlyphButton(const char* id,
                                  WindowChromeGlyph glyph,
                                  const WindowChromeState& state,
                                  const char* tooltip_text,
                                  const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                  bool muted = false) {
        const float fh = ImGui::GetFrameHeight();
        const ImVec2 sz(size_arg.x > 0.0f ? size_arg.x : fh,
                        size_arg.y > 0.0f ? size_arg.y : fh);
        const bool was_muted = muted;
        if (was_muted) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.55f);
        }
        const bool clicked = ImGui::Button(id, sz);
        const ImVec2 rmin = ImGui::GetItemRectMin();
        const ImVec2 rmax = ImGui::GetItemRectMax();
        const bool hovered = ImGui::IsItemHovered();
        const ImGuiID item_id = ImGui::GetID(id);
        if (was_muted) {
            ImGui::PopStyleVar();
        }
        if (hovered) {
            SetChromeCursor(state, ImGuiMouseCursor_Hand);
        }
        const ImVec2 center(std::floor((rmin.x + rmax.x) * 0.5f + 0.5f),
                            std::floor((rmin.y + rmax.y) * 0.5f + 0.5f));
        const float glyph_sz = (std::max)(10.0f, (std::min)(sz.x, sz.y) * 0.62f);
        const ImU32 col = ImGui::GetColorU32(was_muted ? ImGuiCol_TextDisabled : ImGuiCol_Text);
        DrawWindowChromeGlyph(ImGui::GetWindowDrawList(), center, glyph_sz, col, glyph);
        ShowChromeTooltip(item_id, hovered, tooltip_text);
        return clicked;
    }

    inline bool ShouldShowVrFollowRow1Button(const WindowChromeConfig& cfg,
                                             const WindowChromeHost& host) {
        return cfg.enable_vr_follow_button && host.is_in_vr;
    }

    // VR-only Row-1 "Follow on Teleport" [Magnet] toggle button:
    // Active state renders with accent-tinted fill, subtle accent border, and crisp full-contrast glyph;
    // inactive state renders with a subtle muted glyph. Emits stateful delayed TimedTooltip & Hand cursor.
    inline bool ChromeVrFollowButton(const char* id,
                                     bool active,
                                     const WindowChromeState& state,
                                     const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const ImVec2 sz(size_arg.x > 0.0f ? size_arg.x : fh,
                        size_arg.y > 0.0f ? size_arg.y : fh);

        ImVec4 accent = st.Colors[ImGuiCol_CheckMark];
        if (accent.w < 0.35f) {
            accent = st.Colors[ImGuiCol_ButtonActive];
        }
        if (active) {
            ImVec4 bg_n(accent.x, accent.y, accent.z, 0.28f);
            ImVec4 bg_h(accent.x, accent.y, accent.z, 0.38f);
            ImVec4 bg_a(accent.x, accent.y, accent.z, 0.48f);
            ImGui::PushStyleColor(ImGuiCol_Button,        bg_n);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, bg_h);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  bg_a);
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * 0.72f);
        }

        const bool clicked    = ImGui::Button(id, sz);
        const ImVec2 rmin     = ImGui::GetItemRectMin();
        const ImVec2 rmax     = ImGui::GetItemRectMax();
        const bool hovered    = ImGui::IsItemHovered();
        const ImGuiID item_id = ImGui::GetID(id);

        if (active) {
            ImGui::PopStyleColor(3);
        } else {
            ImGui::PopStyleVar();
        }

        if (clicked) {
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
        if (hovered) {
            SetChromeCursor(state, ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            if (active) {
                ImVec4 bd = accent;
                bd.w = (hovered ? 0.95f : 0.78f) * st.Alpha;
                StrokeRect(dl, rmin, rmax, ImGui::GetColorU32(bd), st.FrameRounding, 1.0f);
            }
            const ImVec2 center(std::floor((rmin.x + rmax.x) * 0.5f + 0.5f),
                                std::floor((rmin.y + rmax.y) * 0.5f + 0.5f));
            const float glyph_sz = (std::max)(10.0f, (std::min)(sz.x, sz.y) * 0.62f);
            ImVec4 glyph_f = active ? st.Colors[ImGuiCol_Text] : st.Colors[ImGuiCol_TextDisabled];
            if (!active && glyph_f.w < 0.40f) {
                glyph_f = st.Colors[ImGuiCol_Text];
                glyph_f.w *= 0.62f;
            }
            glyph_f.w *= st.Alpha;
            DrawWindowChromeGlyph(dl, center, glyph_sz, ImGui::GetColorU32(glyph_f), WindowChromeGlyph_VrFollow);
        }

        const char* tip = active
            ? "VR Follow on Teleport: ON\nThis window follows you after VR seat-hops and external walkarounds.\nClick to leave it parked in place."
            : "VR Follow on Teleport: OFF\nThis window stays parked in 3D space.\nClick to follow you on VR seat-hops and external walkarounds.";
        ShowChromeTooltip(item_id, hovered, tip);
        return clicked;
    }

    inline float CalcFitButtonWidth(float pad_x) {
        return (std::max)(ImGui::CalcTextSize("Fit").x, ImGui::CalcTextSize("Undo").x) + pad_x * 2.0f;
    }

    inline float SrgbChannelToLinearChrome(float c) {
        const float cl = ClampFloat(c, 0.0f, 1.0f);
        return (cl <= 0.04045f) ? (cl / 12.92f) : std::pow((cl + 0.055f) / 1.055f, 2.4f);
    }

    inline float CalcChromeRelativeLuminance(const ImVec4& c) {
        return 0.2126f * SrgbChannelToLinearChrome(c.x)
             + 0.7152f * SrgbChannelToLinearChrome(c.y)
             + 0.0722f * SrgbChannelToLinearChrome(c.z);
    }

    // Theme-aware chromatic accent for active chrome controls (matches ToggleButtons / active toggles):
    // preserves Rusty amber, Paper Light royal blue, Classic indigo, and ImGui Dark/Light blue,
    // with a crisp cobalt fallback on monochrome themes like Charcoal.
    inline ImVec4 ResolveChromeAccentFill(const ImGuiStyle& st) {
        const ImVec4& win_bg = st.Colors[ImGuiCol_WindowBg];
        const bool is_light = (0.299f * win_bg.x + 0.587f * win_bg.y + 0.114f * win_bg.z) > 0.55f;
        const ImVec4 candidates[2] = {
            st.Colors[ImGuiCol_CheckMark],
            st.Colors[ImGuiCol_SliderGrabActive]
        };
        for (int i = 0; i < 2; ++i) {
            const ImVec4& c    = candidates[i];
            const float mx     = (std::max)(c.x, (std::max)(c.y, c.z));
            const float mn     = (std::min)(c.x, (std::min)(c.y, c.z));
            const float chroma = mx - mn;
            const float sat    = (mx > 1e-4f) ? (chroma / mx) : 0.0f;
            if (c.w >= 0.40f && chroma >= 0.20f && sat >= 0.25f) {
                return ImVec4(ClampFloat(c.x, 0.0f, 1.0f),
                              ClampFloat(c.y, 0.0f, 1.0f),
                              ClampFloat(c.z, 0.0f, 1.0f),
                              1.0f);
            }
        }
        return is_light
            ? ImVec4(0.14f, 0.45f, 0.86f, 1.0f)
            : ImVec4(0.17f, 0.45f, 0.84f, 1.0f);
    }

    inline ImVec4 ResolveChromeContrastInk(const ImVec4& bg) {
        return (CalcChromeRelativeLuminance(bg) > 0.34f)
            ? ImVec4(0.10f, 0.09f, 0.08f, 1.0f)
            : ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
    }

    // Elevated 100% opaque backdrop for Flavor C overlay drawer: lifted subtly above WindowBg
    // on dark themes (clear slate separation on Charcoal) and crisp bright surface on light themes.
    inline ImVec4 ResolveOverlayDrawerBackdrop(const ImGuiStyle& st) {
        const bool is_light = IsLightThemeSurface(&st);
        const ImVec4& win_bg = st.Colors[ImGuiCol_WindowBg];
        const ImVec4& pop_bg = st.Colors[ImGuiCol_PopupBg];
        if (is_light) {
            return ImVec4(
                ClampFloat((std::max)(pop_bg.x, 0.985f), 0.0f, 1.0f),
                ClampFloat((std::max)(pop_bg.y, 0.990f), 0.0f, 1.0f),
                ClampFloat((std::max)(pop_bg.z, 1.000f), 0.0f, 1.0f),
                1.0f);
        }
        const float base_r = (std::max)(pop_bg.x, win_bg.x);
        const float base_g = (std::max)(pop_bg.y, win_bg.y);
        const float base_b = (std::max)(pop_bg.z, win_bg.z);
        return ImVec4(
            ClampFloat(base_r + 0.065f, 0.0f, 1.0f),
            ClampFloat(base_g + 0.068f, 0.0f, 1.0f),
            ClampFloat(base_b + 0.075f, 0.0f, 1.0f),
            1.0f);
    }

    // 100% opaque (alpha = 1.0f) theme-accent border calibrated for clear floating separation
    // on both dark themes (Charcoal, Rusty, Dark, Classic) and light themes (Paper Light).
    inline ImVec4 ResolveOverlayDrawerBorder(const ImGuiStyle& st) {
        const bool is_light = IsLightThemeSurface(&st);
        const ImVec4 accent = ResolveChromeAccentFill(st);
        if (is_light) {
            return ImVec4(
                ClampFloat(accent.x * 0.92f, 0.0f, 1.0f),
                ClampFloat(accent.y * 0.92f, 0.0f, 1.0f),
                ClampFloat(accent.z * 0.92f, 0.0f, 1.0f),
                1.0f);
        }
        const float lum = CalcChromeRelativeLuminance(accent);
        const float boost = (lum < 0.25f) ? 0.14f : 0.06f;
        return ImVec4(
            ClampFloat(accent.x + boost, 0.0f, 1.0f),
            ClampFloat(accent.y + boost, 0.0f, 1.0f),
            ClampFloat(accent.z + boost, 0.0f, 1.0f),
            1.0f);
    }

    // Ephemeral Row-1 HUD readout pill (e.g. "Zoom 115%", "Opacity 85%", "Tint 70%").
    // Pure ImDrawList rendering tucked on the right side of the Row-1 track (or centered over Row 1
    // if narrow), strictly clipped to Row 1 with zero layout shift.
    inline void DrawRow1HudPill(WindowChromeState& state,
                                const ImVec2& win_pos,
                                float row_top_y,
                                float fh,
                                float track_min_x,
                                float track_max_x) {
        if (state._hud_text[0] == '\0') return;
        const double now = (ImGui::GetCurrentContext() != nullptr) ? ImGui::GetTime() : 0.0;
        if (now >= state._hud_expire_time) {
            state._hud_text[0] = '\0';
            return;
        }
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (!dl) return;

        const double rem_d = state._hud_expire_time - now;
        float alpha_t = 1.0f;
        if (state._hud_fade_sec > 0.001f && rem_d < static_cast<double>(state._hud_fade_sec)) {
            alpha_t = ClampFloat(static_cast<float>(rem_d) / state._hud_fade_sec, 0.0f, 1.0f);
            alpha_t = alpha_t * alpha_t * (3.0f - 2.0f * alpha_t); // smoothstep fade
        }
        if (alpha_t <= 0.005f) return;

        const ImGuiStyle& st = ImGui::GetStyle();
        const ImVec2 win_sz  = ImGui::GetWindowSize();
        const float pad_x    = st.WindowPadding.x;
        const float row_clip_x0 = win_pos.x + pad_x;
        const float row_clip_x1 = (std::max)(row_clip_x0 + 1.0f, win_pos.x + win_sz.x - pad_x);
        const float row_y0      = win_pos.y + row_top_y;
        const float row_y1      = row_y0 + fh;

        const ImVec2 tsz    = ImGui::CalcTextSize(state._hud_text);
        const float pill_px = 7.0f;
        const float pill_w  = std::ceil(tsz.x + pill_px * 2.0f);
        const float pill_h  = (std::min)(fh, std::ceil(tsz.y + 4.0f));
        const float pill_y0 = std::floor(row_y0 + (fh - pill_h) * 0.5f);
        const float pill_y1 = pill_y0 + pill_h;

        const float track_w = track_max_x - track_min_x;
        float pill_x0 = 0.0f;
        if (track_w >= pill_w + 6.0f) {
            // Tuck cleanly on the right side of the Row-1 drag track
            pill_x0 = std::floor(win_pos.x + track_max_x - 2.0f - pill_w);
        } else {
            // Narrow track: center pill cleanly over Row 1
            const float cx = (track_w >= 16.0f)
                ? (win_pos.x + (track_min_x + track_max_x) * 0.5f)
                : ((row_clip_x0 + row_clip_x1) * 0.5f);
            pill_x0 = std::floor(ClampFloat(cx - pill_w * 0.5f, row_clip_x0, (std::max)(row_clip_x0, row_clip_x1 - pill_w)));
        }
        const float pill_x1 = pill_x0 + pill_w;

        const ImVec4 accent = ResolveChromeAccentFill(st);
        const ImVec4 ink    = ResolveChromeContrastInk(accent);
        const float  eff_a  = alpha_t * st.Alpha;

        ImVec4 bg_col = accent;
        bg_col.w = 0.94f * eff_a;
        ImVec4 bd_col = ResolveOverlayDrawerBorder(st);
        bd_col.w = 1.00f * eff_a;
        ImVec4 tx_col = ink;
        tx_col.w = 1.00f * eff_a;

        const float rounding = pill_h * 0.5f;
        dl->PushClipRect(ImVec2(row_clip_x0, row_y0), ImVec2(row_clip_x1, row_y1), true);
        dl->AddRectFilled(ImVec2(pill_x0, pill_y0), ImVec2(pill_x1, pill_y1), ImGui::ColorConvertFloat4ToU32(bg_col), rounding);
        StrokeRect(dl, ImVec2(pill_x0, pill_y0), ImVec2(pill_x1, pill_y1), ImGui::ColorConvertFloat4ToU32(bd_col), rounding, 1.0f);
        const ImVec2 tpos(std::floor(pill_x0 + (pill_w - tsz.x) * 0.5f),
                          std::floor(pill_y0 + (pill_h - tsz.y) * 0.5f));
        dl->AddText(tpos, ImGui::ColorConvertFloat4ToU32(tx_col), state._hud_text);
        dl->PopClipRect();
    }

    // Active-aware [Gear] Window Settings toggle button:
    // Paints a crisp luminance-matched theme-accent pill when state.configurator_open is true,
    // latches _gear_pressed_while_open on MouseDown so clicking [Gear] while open toggles cleanly
    // closed without reopening on MouseUp, and emits an OS-native Markdown discoverability tooltip.
    inline bool ChromeGearButton(const char* id,
                                 const WindowChromeHost& host,
                                 WindowChromeState& state,
                                 const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const ImVec2 sz(size_arg.x > 0.0f ? size_arg.x : fh,
                        size_arg.y > 0.0f ? size_arg.y : fh);
        const bool active    = state.configurator_open;

        ImVec4 accent_fill(0.0f, 0.0f, 0.0f, 0.0f);
        ImVec4 active_ink(1.0f, 1.0f, 1.0f, 1.0f);
        if (active) {
            accent_fill = ResolveChromeAccentFill(st);
            const float lum  = CalcChromeRelativeLuminance(accent_fill);
            const float lift = (lum > 0.34f) ? 0.05f : 0.07f;
            const ImVec4 hov(ClampFloat(accent_fill.x + lift, 0.0f, 1.0f),
                             ClampFloat(accent_fill.y + lift, 0.0f, 1.0f),
                             ClampFloat(accent_fill.z + lift, 0.0f, 1.0f), 1.0f);
            const ImVec4 act(ClampFloat(accent_fill.x - 0.05f, 0.0f, 1.0f),
                             ClampFloat(accent_fill.y - 0.05f, 0.0f, 1.0f),
                             ClampFloat(accent_fill.z - 0.05f, 0.0f, 1.0f), 1.0f);
            active_ink = ResolveChromeContrastInk(accent_fill);
            ImGui::PushStyleColor(ImGuiCol_Button,        accent_fill);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  act);
        }

        const bool clicked    = ImGui::Button(id, sz);
        const ImVec2 rmin     = ImGui::GetItemRectMin();
        const ImVec2 rmax     = ImGui::GetItemRectMax();
        const bool hovered    = ImGui::IsItemHovered();
        const bool activated  = ImGui::IsItemActivated();
        const bool is_active  = ImGui::IsItemActive();
        const ImGuiID item_id = ImGui::GetID(id);

        if (active) {
            ImGui::PopStyleColor(3);
        }

        state._gear_btn_min = rmin;
        state._gear_btn_max = rmax;

        if (activated) {
            state._gear_pressed_while_open = state._popup_was_open || state._popup_is_open_imgui;
        }
        if (clicked && !host.is_moving) {
            const bool was_open = state._popup_was_open || state._gear_pressed_while_open;
            state.configurator_open        = !was_open;
            state._gear_pressed_while_open = false;
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted(item_id);
#elif defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        } else if (!is_active) {
            state._gear_pressed_while_open = false;
        }

        if (hovered) {
            SetChromeCursor(state, ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            if (active) {
                ImVec4 bd = accent_fill;
                bd.w = (hovered ? 0.95f : 0.80f) * st.Alpha;
                StrokeRect(dl, rmin, rmax, ImGui::GetColorU32(bd), st.FrameRounding, 1.0f);
            }
            const ImVec2 center(std::floor((rmin.x + rmax.x) * 0.5f + 0.5f),
                                std::floor((rmin.y + rmax.y) * 0.5f + 0.5f));
            const float glyph_sz = (std::max)(10.0f, (std::min)(sz.x, sz.y) * 0.62f);
            const ImU32 glyph_col = active
                ? ImGui::GetColorU32(active_ink)
                : ImGui::GetColorU32(ImGuiCol_Text);
            DrawWindowChromeGlyph(dl, center, glyph_sz, glyph_col, WindowChromeGlyph_Gear);
        }

        ShowChromeTooltipMD(item_id, hovered,
                            ResolveGearTooltipText(host, active, true),
                            ResolveGearTooltipText(host, active, false));
        return clicked;
    }

    // Distinct 3-state [Fit] / [Undo] chrome button with constant width and stable ### ID:
    //   1. At Default Size (!can_fit && !has_fit_undo): dimmed 0.38x alpha, flat hover/active, no Hand, click ignored.
    //   2. Custom-Resized (can_fit && !has_fit_undo): normal clickable "Fit" button with Hand cursor.
    //   3. Fitted with Undo Armed (has_fit_undo): active accent-tinted "Undo" button with luminance-matched ink & Hand cursor.
    inline bool DrawChromeFitButton(const char* stable_id_suffix,
                                    const WindowChromeHost& host,
                                    const WindowChromeState& state,
                                    float pad_x,
                                    float fh) {
        const ImGuiStyle& st  = ImGui::GetStyle();
        const bool fit_undo   = host.has_fit_undo;
        const bool fit_dim    = !host.can_fit && !fit_undo;
        const float fit_w     = CalcFitButtonWidth(pad_x);

        char fit_lbl[64];
        std::snprintf(fit_lbl, sizeof(fit_lbl), "%s###%s",
                      fit_undo ? "Undo" : "Fit",
                      (stable_id_suffix && stable_id_suffix[0]) ? stable_id_suffix : "wc_fit");

        ImVec4 accent_fill(0.0f, 0.0f, 0.0f, 0.0f);
        if (fit_dim) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * 0.38f);
            const ImVec4 flat_btn = st.Colors[ImGuiCol_Button];
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, flat_btn);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  flat_btn);
        } else if (fit_undo) {
            accent_fill = ResolveChromeAccentFill(st);
            const float lum  = CalcChromeRelativeLuminance(accent_fill);
            const float lift = (lum > 0.34f) ? 0.05f : 0.07f;
            const ImVec4 hov(ClampFloat(accent_fill.x + lift, 0.0f, 1.0f),
                             ClampFloat(accent_fill.y + lift, 0.0f, 1.0f),
                             ClampFloat(accent_fill.z + lift, 0.0f, 1.0f), 1.0f);
            const ImVec4 act(ClampFloat(accent_fill.x - 0.05f, 0.0f, 1.0f),
                             ClampFloat(accent_fill.y - 0.05f, 0.0f, 1.0f),
                             ClampFloat(accent_fill.z - 0.05f, 0.0f, 1.0f), 1.0f);
            const ImVec4 ink = ResolveChromeContrastInk(accent_fill);
            ImGui::PushStyleColor(ImGuiCol_Button,        accent_fill);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  act);
            ImGui::PushStyleColor(ImGuiCol_Text,          ink);
        }

        const bool fit_clicked = ImGui::Button(fit_lbl, ImVec2(fit_w, fh));
        const ImVec2 fit_rmin  = ImGui::GetItemRectMin();
        const ImVec2 fit_rmax  = ImGui::GetItemRectMax();
        const bool fit_hovered = ImGui::IsItemHovered();
        const ImGuiID fit_id   = ImGui::GetID(fit_lbl);

        if (fit_dim) {
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar();
        } else if (fit_undo) {
            ImGui::PopStyleColor(4);
            if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
                ImVec4 bd = accent_fill;
                bd.w = fit_hovered ? 0.95f : 0.80f;
                StrokeRect(dl, fit_rmin, fit_rmax, ImGui::GetColorU32(bd), st.FrameRounding, 1.0f);
            }
        }

        if (fit_hovered && !fit_dim) {
            SetChromeCursor(state, ImGuiMouseCursor_Hand);
        }

        const bool fired = (fit_clicked && !fit_dim);
        if (fired) {
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted(fit_id);
#elif defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }

        const char* fit_tip_md    = nullptr;
        const char* fit_tip_plain = nullptr;
        if (fit_dim) {
            fit_tip_md    = "**Fit Window Size**\n\nAlready at default size & aspect ratio.";
            fit_tip_plain = "Fit Window Size\n\nAlready at default size & aspect ratio.";
        } else if (fit_undo) {
            fit_tip_md    = "**Fitted to Default Size**\n\nClick **Undo** to restore your previous custom window size.";
            fit_tip_plain = "Fitted to Default Size\n\nClick Undo to restore your previous custom window size.";
        } else {
            fit_tip_md    = "**Fit to Default Size**\n\nWindow has been resized -- click to restore default size *(click again to undo)*.";
            fit_tip_plain = "Fit to Default Size\n\nWindow has been resized -- click to restore default size (click again to undo).";
        }
        const ImGuiMouseCursor pre_tip_cursor = ImGui::GetMouseCursor();
        ShowChromeTooltipMD(fit_id, fit_hovered, fit_tip_md, fit_tip_plain);
        if (fit_dim && fit_hovered) {
            // Keep disabled State-1 [Fit] off Hand cursor (TimedTooltip auto-promotes Arrow -> Hand)
            ImGui::SetMouseCursor(pre_tip_cursor);
        }
        return fired;
    }

    inline float CalcRow2LeftGroupWidth(const WindowChromeConfig& cfg,
                                        const WindowChromeHost* host) {
        if (!cfg.enable_zoom) return 0.0f;
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const float isp      = st.ItemInnerSpacing.x;
        const float pad_x    = st.FramePadding.x;

        const float lbl_w    = ImGui::CalcTextSize("Zoom:").x;
        const float step_w   = fh;
        const float slider_w = (std::max)(fh * 2.5f, ImGui::CalcTextSize("200%").x + pad_x * 4.0f + fh * 0.75f);
        const float reset_w  = fh;
        float zw = lbl_w + isp + step_w + isp + slider_w + isp + step_w + isp + reset_w;
        const bool show_fit = host ? ShouldShowFitButton(cfg, *host) : cfg.enable_fit;
        if (show_fit) {
            zw += isp + CalcFitButtonWidth(pad_x);
        }
        return zw;
    }

    inline float CalcRow2ThemeWidth(const WindowChromeConfig& cfg) {
        if (!cfg.enable_theme) return 0.0f;
        int theme_count = 0;
        const char* const* names = ResolveThemeNames(cfg, theme_count);
        if (theme_count <= 0) return 0.0f;
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const float isp      = st.ItemInnerSpacing.x;
        const float pad_x    = st.FramePadding.x;
        float max_name_w = ImGui::CalcTextSize("Paper Light").x;
        for (int i = 0; i < theme_count; ++i) {
            if (names[i]) {
                max_name_w = (std::max)(max_name_w, ImGui::CalcTextSize(names[i]).x);
            }
        }
        const float lbl_w   = ImGui::CalcTextSize("Theme:").x;
        const float combo_w = max_name_w + pad_x * 2.0f + fh;
        return lbl_w + isp + combo_w;
    }

    inline float CalcRow2AppearanceWidth(const WindowChromeConfig& cfg,
                                         int live_effective_glass = -1) {
        if (!cfg.enable_glass && !cfg.enable_opacity) return 0.0f;
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const float sp       = st.ItemSpacing.x;
        const float isp      = st.ItemInnerSpacing.x;
        const float pad_x    = st.FramePadding.x;

        float aw = 0.0f;
        if (cfg.enable_glass) {
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            float scale_mult = ImGui::ToggleButtonDetail::GetToggleConfig().scale;
            if (scale_mult <= 0.0f) scale_mult = 0.78f;
            const float pill_h = std::floor(ImGui::GetFontSize() * scale_mult + 0.5f);
            const float pill_w = std::floor(pill_h * 1.90f + 0.5f);
            aw += pill_w + isp + ImGui::CalcTextSize("Glass").x;
#else
            aw += fh + isp + ImGui::CalcTextSize("Glass").x;
#endif
        }
        if (cfg.enable_opacity) {
            float op_lbl = 0.0f;
            if (live_effective_glass == 1) {
                op_lbl = ImGui::CalcTextSize("Opacity").x;
            } else if (live_effective_glass == 0) {
                op_lbl = ImGui::CalcTextSize("Tint").x;
            } else {
                op_lbl = (std::max)(ImGui::CalcTextSize("Opacity").x,
                                    ImGui::CalcTextSize("Tint").x);
            }
            const float slider_req = ImGui::CalcTextSize("100%").x + pad_x * 4.0f + fh * 0.75f;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            const float rst_w = ImGui::WheelSliderDetail::CalcResetButtonWidth(fh, true);
            const float ctrl_w = (std::max)(50.0f, slider_req - rst_w) + rst_w;
#else
            const float ctrl_w = slider_req + isp + fh;
#endif
            if (aw > 0.0f) aw += sp;
            aw += op_lbl + isp + ctrl_w;
        }
        return aw;
    }

    // Computes exact 1.0x rendered width of the Row-2 right group:
    // Theme | Glass + Opacity/Tint | Cursor | optional Dock | popped-out [Pop-In].
    // When live_effective_glass >= 0, uses the active label ("Opacity" vs "Tint")
    // so live right-justification lands flush to the exact pixel; when < 0 (min-width
    // queries), uses max("Opacity", "Tint") so min-width never shifts on Glass toggle.
    inline float CalcRow2RightGroupWidth(const WindowChromeConfig& cfg,
                                         const WindowChromeHost* host,
                                         int live_effective_glass = -1,
                                         bool include_dock_button = false,
                                         bool include_popin_button = true) {
        const ImGuiStyle& st  = ImGui::GetStyle();
        const float fh        = ImGui::GetFrameHeight();
        const float sp        = st.ItemSpacing.x;
        const float group_gap = CalcRow2GroupGap(sp);

        float rw = 0.0f;
        auto addSub = [&](float w, float gap) {
            if (w <= 0.0f) return;
            if (rw > 0.0f) rw += gap;
            rw += w;
        };

        // 1. Theme picker: "Theme:" + combo sized to longest theme label + arrow box
        addSub(CalcRow2ThemeWidth(cfg), group_gap);

        // 2. Appearance suite: [Glass] toggle + Opacity/Tint slider + reset
        addSub(CalcRow2AppearanceWidth(cfg, live_effective_glass), group_gap);

        // 3. Utility cluster: Dynamic cursor toggle [↗], optional [Dock], optional popped-out [Pop-In]
        const bool show_cursor = cfg.enable_cursor_toggle;
        const bool show_dock   = include_dock_button && (host != nullptr) && ShouldShowDockControls(*host);
        const bool show_popin  = include_popin_button && (host != nullptr) && host->is_popped_out && cfg.enable_popout_button && !host->is_in_vr;
        const int  n_util      = (show_cursor ? 1 : 0) + (show_dock ? 1 : 0) + (show_popin ? 1 : 0);
        if (n_util > 0) {
            const float util_w = static_cast<float>(n_util) * fh +
                                 static_cast<float>(n_util - 1) * sp;
            addSub(util_w, group_gap);
        }

        return rw;
    }

    inline float CalcRow1MinWidth(const WindowChromeConfig& cfg,
                                  const WindowChromeHost* host,
                                  bool include_gear) {
        if (!cfg.enable_row1) return 0.0f;
        if (host && (!host->is_self_decorated || host->is_popped_out)) return 0.0f;

        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const float sp       = st.ItemSpacing.x;
        const float isp      = st.ItemInnerSpacing.x;

        float w = 0.0f;
        if (cfg.enable_close_button) {
            w += fh;
        }
        if (include_gear) {
            if (w > 0.0f) w += isp;
            w += fh;
        }
        const bool show_dock      = host && ShouldShowDockRow1Button(cfg, *host);
        const bool show_popout    = cfg.enable_popout_button && (!host || !host->is_in_vr);
        const bool show_vr_follow = host && ShouldShowVrFollowRow1Button(cfg, *host);
        if (show_dock) {
            if (w > 0.0f) w += sp;
            w += fh;
        }
        if (show_popout) {
            if (w > 0.0f) w += (show_dock ? isp : sp);
            w += fh;
        }
        if (show_vr_follow) {
            if (w > 0.0f) w += ((show_dock || show_popout) ? isp : sp);
            w += fh;
        }
        if (host && host->top_right_inset > 0.0f) {
            w += host->top_right_inset + sp;
        }
        return w;
    }

    // Computes exact 1.0x Level-2 [Gear] Configurator popover bounds (compact Tier-1 and full Tier-0)
    // plus the minimum inner width required to pack [Glass] + [Opacity/Tint] onto a single row.
    struct ConfiguratorMetrics {
        ImVec2 compact_size       = ImVec2(240.0f, 120.0f);
        ImVec2 full_size          = ImVec2(240.0f, 160.0f);
        float  compact_stacked_h  = 144.0f;
        float  inline_app_inner_w = 210.0f;
        float  base_outer_w       = 240.0f;
    };

    inline ConfiguratorMetrics CalcConfiguratorMetrics(const WindowChromeConfig& cfg,
                                                       const WindowChromeHost* host = nullptr) {
        ScopedChromeFontScaleOverride force_1x(1.0f);
        ScopedChrome1xFont font_scope;

        const ImGuiStyle& st  = ImGui::GetStyle();
        const float fh        = ImGui::GetFrameHeight();
        const float pad_x     = st.WindowPadding.x;
        const float pad_y     = st.WindowPadding.y;
        const float sp_x      = st.ItemSpacing.x;
        const float sp_y      = st.ItemSpacing.y;
        const float isp       = st.ItemInnerSpacing.x;
        const float fp_x      = st.FramePadding.x;
        const float border    = st.PopupBorderSize * 2.0f;

        ConfiguratorMetrics m;
        m.base_outer_w = (std::max)(240.0f, fh * 11.5f);

        // Compute minimum inner width for packing [Glass] + [Opacity/Tint slider + Reset] on 1 row
        float glass_w = 0.0f;
        if (cfg.enable_glass) {
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            float scale_mult = ImGui::ToggleButtonDetail::GetToggleConfig().scale;
            if (scale_mult <= 0.0f) scale_mult = 0.78f;
            const float pill_h = std::floor(ImGui::GetFontSize() * scale_mult + 0.5f);
            const float pill_w = std::floor(pill_h * 1.90f + 0.5f);
            glass_w = pill_w + isp + ImGui::CalcTextSize("Glass").x;
#else
            glass_w = fh + isp + ImGui::CalcTextSize("Glass").x;
#endif
        }
        float op_w = 0.0f;
        if (cfg.enable_opacity) {
            const float op_lbl = (std::max)(ImGui::CalcTextSize("Opacity").x, ImGui::CalcTextSize("Tint").x);
            const float slider_min_w = (std::max)(fh * 3.0f, ImGui::CalcTextSize("100%").x + fp_x * 4.0f + fh * 0.5f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            const float rst_w = ImGui::WheelSliderDetail::CalcResetButtonWidth(fh, true);
            op_w = op_lbl + isp + slider_min_w + rst_w;
#else
            op_w = op_lbl + isp + slider_min_w + isp + fh;
#endif
        }
        m.inline_app_inner_w = (cfg.enable_glass && cfg.enable_opacity)
            ? (glass_w + sp_x + op_w)
            : (glass_w + op_w);

        const bool has_zoom    = cfg.enable_zoom;
        const bool has_theme   = cfg.enable_theme;
        const bool has_glass   = cfg.enable_glass;
        const bool has_opacity = cfg.enable_opacity;
        const bool has_app     = has_glass || has_opacity;
        const bool has_dock    = (host != nullptr) && ShouldShowDockControls(*host);

        const int n_sec = (has_zoom ? 1 : 0) + (has_theme ? 1 : 0) + (has_app ? 1 : 0) + (has_dock ? 1 : 0);
        const int full_rows = (has_zoom ? 1 : 0) + (has_theme ? 1 : 0) +
                              (has_glass ? 1 : 0) + (has_opacity ? 1 : 0) +
                              (has_dock ? 2 : 0) + 1;
        const int compact_rows = (has_zoom ? 1 : 0) + (has_theme ? 1 : 0) +
                                 (has_app ? 1 : 0) + (has_dock ? 1 : 0) + 1;

        const float sep_h = 1.0f + sp_y;
        const float chrome_v = pad_y * 2.0f + border + sep_h + 2.0f;

        const float full_h = std::ceil(
            chrome_v +
            static_cast<float>(full_rows) * fh +
            static_cast<float>((std::max)(0, full_rows - 1)) * sp_y +
            static_cast<float>(n_sec) * sp_y);

        const float compact_h = std::ceil(
            chrome_v +
            static_cast<float>(compact_rows) * fh +
            static_cast<float>((std::max)(0, compact_rows - 1)) * sp_y);

        const float compact_stacked_h = std::ceil(
            chrome_v +
            static_cast<float>(full_rows) * fh +
            static_cast<float>((std::max)(0, full_rows - 1)) * sp_y);

        const float compact_outer_w = std::ceil(
            (has_glass && has_opacity)
                ? (std::max)(m.base_outer_w, m.inline_app_inner_w + pad_x * 2.0f + border)
                : m.base_outer_w);

        m.compact_size      = ImVec2(compact_outer_w, compact_h);
        m.full_size         = ImVec2(std::ceil(m.base_outer_w), full_h);
        m.compact_stacked_h = compact_stacked_h;
        return m;
    }

} // namespace WindowChromeDetail

// ============================================================================
// 5. Dynamic Live Minimum-Width Computation (Zero Hardcoded Pixel Constants)
// ============================================================================

// Returns exact 1.0x INNER content minimum width (excluding WindowPadding.x * 2.0f)
// so AdaptiveCollapse (avail_w < min_w) and host SetWindowSizeLimits (+ WindowPadding.x * 2)
// never double-count WindowPadding.
inline float CalcChromeMinWidth(const WindowChromeConfig& cfg,
                                const WindowChromeHost* host = nullptr,
                                float extra_left_w = 0.0f) {
    WindowChromeDetail::ScopedChrome1xFont font_scope;
    const ImGuiStyle& st  = ImGui::GetStyle();
    const float sp        = st.ItemSpacing.x;
    const float group_gap = WindowChromeDetail::CalcRow2GroupGap(sp);

    if (cfg.tier == WindowChromeTier::Strip) {
        const bool has_flip = cfg.enable_zoom || cfg.enable_theme || cfg.enable_glass ||
                              cfg.enable_opacity || cfg.enable_cursor_toggle ||
                              (host && WindowChromeDetail::ShouldShowDockControls(*host));
        const float strip_w = WindowChromeDetail::CalcRow1MinWidth(cfg, host, has_flip);
        const float min_grip = (cfg.show_drag_bar && (!host || !host->is_in_vr)) ? (ImGui::GetFrameHeight() * 1.5f) : 0.0f;
        return std::ceil(strip_w + min_grip);
    }

    const bool use_row1_only = (cfg.tier == WindowChromeTier::Widget) ||
                               WindowChromeDetail::IsPanelOverlayDrawerMode(cfg);
    const bool include_gear  = use_row1_only && WindowChromeDetail::HasChromeSettingsControls(cfg, host);
    const float row1_w       = WindowChromeDetail::CalcRow1MinWidth(cfg, host, include_gear);

    if (use_row1_only) {
        return std::ceil(row1_w);
    }

    const float pre_left_w    = (extra_left_w > 0.0f) ? extra_left_w : 0.0f;
    const float left_group_w  = WindowChromeDetail::CalcRow2LeftGroupWidth(cfg, host);
    const float right_group_w = WindowChromeDetail::CalcRow2RightGroupWidth(cfg, host, -1, false);

    float row2_w = pre_left_w;
    if (left_group_w > 0.0f) {
        row2_w += left_group_w;
    }
    if (right_group_w > 0.0f) {
        if (row2_w > 0.0f) row2_w += group_gap;
        row2_w += right_group_w;
    }
    if (host && host->top_right_inset > 0.0f && row2_w > 0.0f) {
        row2_w += host->top_right_inset + sp;
    }

    const float min_w = (std::max)(row1_w, row2_w);
    return std::ceil(min_w);
}

// Convenience helper returning the 1.0x OUTER window minimum width (including WindowPadding.x * 2.0f).
inline float CalcChromeOuterMinWidth(const WindowChromeConfig& cfg,
                                     const WindowChromeHost* host = nullptr,
                                     float extra_left_w = 0.0f) {
    return std::ceil(CalcChromeMinWidth(cfg, host, extra_left_w) + ImGui::GetStyle().WindowPadding.x * 2.0f);
}

// Returns the 1.0x Level-2 [Gear] Configurator popover compact minimum bounds (Tier 1, zero
// scrollbar) and optionally populates *out_full_size with full Tier-0 spacious bounds so hosts
// never need hardcoded pixel floors.
inline ImVec2 CalcChromeConfiguratorMinSize(const WindowChromeConfig& cfg,
                                            ImVec2* out_full_size = nullptr,
                                            const WindowChromeHost* host = nullptr) {
    const WindowChromeDetail::ConfiguratorMetrics m = WindowChromeDetail::CalcConfiguratorMetrics(cfg, host);
    if (out_full_size) {
        *out_full_size = m.full_size;
    }
    return m.compact_size;
}

// ============================================================================
// 6. Composable Sub-Widgets (Usable Directly or via DrawWindowChromeBar)
// ============================================================================

inline void DrawWindowChromeCursorToggle(WindowChromeState& state,
                                         WindowChromeActions& actions) {
    WindowChromeDetail::ScopedChrome1xFont font_scope;
    const bool was_disabled = !state.dynamic_cursors;
    const char* tip = state.dynamic_cursors
        ? "Dynamic cursors active. Click to use standard OS arrow."
        : "Dynamic cursors disabled. Click to enable contextual hand and resize cursors.";
    if (WindowChromeDetail::ChromeGlyphButton(
            "##wc_cursor_toggle",
            state.dynamic_cursors ? WindowChromeGlyph_CursorOn : WindowChromeGlyph_CursorOff,
            state, tip, ImVec2(0.0f, 0.0f), was_disabled))
    {
        state.dynamic_cursors = !state.dynamic_cursors;
        actions.cursors_changed = true;
    }
}

inline void DrawWindowChromeZoomSuite(const WindowChromeConfig& cfg,
                                      const WindowChromeHost& host,
                                      WindowChromeState& state,
                                      WindowChromeActions& actions,
                                      bool compact_layout = false) {
    if (!cfg.enable_zoom) return;
    WindowChromeDetail::ScopedChrome1xFont font_scope;
    WindowChromeDetail::SyncViewportBounds(cfg, state);

    const ImGuiStyle& st = ImGui::GetStyle();
    const float fh       = ImGui::GetFrameHeight();
    const float isp      = st.ItemInnerSpacing.x;
    const float pad_x    = st.FramePadding.x;

    // Label (full contrast, never TextDisabled)
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Zoom:");
    ImGui::SameLine(0.0f, isp);

    const float prev_zoom = state.viewport.zoom;

    // [-] Stepper button (with repeat)
    WindowChromeDetail::PushButtonRepeatCompat(true);
    if (ImGui::Button("-##wc_zoom_dec", ImVec2(fh, fh))) {
        ++state._dec_repeat_count;
        if (state.viewport.StepZoom(-state.viewport.button_step)) {
            actions.zoom_changed = true;
            WindowChromeDetail::RecordZoomEdit(state, false);
        }
    } else if (!ImGui::IsItemActive()) {
        state._dec_repeat_count = 0;
    }
    if (ImGui::IsItemHovered()) {
        WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_Hand);
    }
    WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("-##wc_zoom_dec"), ImGui::IsItemHovered(),
                                          "Zoom out (hold to repeat)");
    WindowChromeDetail::PopButtonRepeatCompat();

    ImGui::SameLine(0.0f, isp);

    // Zoom percentage slider (uses MouseWheelSlider when available for universal wheel-gesture ownership lock)
    const bool show_fit_early = cfg.enable_fit && host.is_resizable && host.scale_on_zoom;
    const float fit_reserve = show_fit_early
        ? (WindowChromeDetail::CalcFitButtonWidth(pad_x) + isp)
        : 0.0f;
    const float slider_w = compact_layout
        ? (std::max)(ImGui::CalcTextSize("200%").x + pad_x * 4.0f + fh * 0.5f,
                     ImGui::GetContentRegionAvail().x - (fh * 2.0f + isp * 2.0f + fit_reserve))
        : (ImGui::CalcTextSize("200%").x + pad_x * 4.0f + fh * 0.75f);

    float zoom_pct = state.viewport.zoom * 100.0f;
    const float min_pct = state.viewport.min_zoom * 100.0f;
    const float max_pct = state.viewport.max_zoom * 100.0f;

    ImGui::SetNextItemWidth((std::max)(fh * 2.5f, slider_w));
    bool slider_edited = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
    const float step_pct = state.viewport.wheel_step * 100.0f;
    slider_edited = ImGui::MouseWheelSlider("##wc_zoom_slider", &zoom_pct, min_pct, max_pct, "%.0f%%", ImGuiSliderFlags_AlwaysClamp, step_pct);
#else
    slider_edited = ImGui::SliderFloat("##wc_zoom_slider", &zoom_pct, min_pct, max_pct, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemHovered()) {
        WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_ResizeEW);
    }
#endif
    const bool slider_active = ImGui::IsItemActive();
    if (slider_active) {
        state.zoom_slider_dragging = true;
    }
    if (slider_edited) {
        const float snapped = std::round((zoom_pct / 100.0f) * 200.0f) / 200.0f;
        if (state.viewport.SetZoom(snapped)) {
            actions.zoom_changed = true;
            WindowChromeDetail::RecordZoomEdit(state, false);
        }
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        state.zoom_slider_dragging = false;
        if (std::fabs(state.viewport.zoom - state._committed_zoom) > 0.0005f) {
            WindowChromeDetail::RecordZoomEdit(state, true);
        }
    }
    WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("##wc_zoom_slider"), ImGui::IsItemHovered(),
                                          "Drag or scroll mouse wheel to adjust zoom");

    ImGui::SameLine(0.0f, isp);

    // [+] Stepper button (with repeat)
    WindowChromeDetail::PushButtonRepeatCompat(true);
    if (ImGui::Button("+##wc_zoom_inc", ImVec2(fh, fh))) {
        ++state._inc_repeat_count;
        if (state.viewport.StepZoom(state.viewport.button_step)) {
            actions.zoom_changed = true;
            WindowChromeDetail::RecordZoomEdit(state, false);
        }
    } else if (!ImGui::IsItemActive()) {
        state._inc_repeat_count = 0;
    }
    if (ImGui::IsItemHovered()) {
        WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_Hand);
    }
    WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("+##wc_zoom_inc"), ImGui::IsItemHovered(),
                                          "Zoom in (hold to repeat)");
    WindowChromeDetail::PopButtonRepeatCompat();

    ImGui::SameLine(0.0f, isp);

    // [↺] Zoom Reset / A/B Undo button (distinct tooltip from [Fit])
    const bool at_default = std::fabs(state.viewport.zoom - state.viewport.default_zoom) <= 0.0005f;
    const bool can_restore = at_default && (std::fabs(state.viewport.last_zoom - state.viewport.default_zoom) > 0.0005f);
    char reset_tip[96];
    if (can_restore) {
        std::snprintf(reset_tip, sizeof(reset_tip), "Restore previous zoom (%d%%)",
                      static_cast<int>(std::round(state.viewport.last_zoom * 100.0f)));
    } else {
        std::snprintf(reset_tip, sizeof(reset_tip), "Reset zoom to %d%%",
                      static_cast<int>(std::round(state.viewport.default_zoom * 100.0f)));
    }
    if (WindowChromeDetail::ChromeGlyphButton(
            "##wc_zoom_reset", WindowChromeGlyph_Reset, state, reset_tip, ImVec2(fh, fh), at_default && !can_restore))
    {
        if (state.viewport.ToggleResetZoom()) {
            actions.zoom_changed = true;
            WindowChromeDetail::RecordZoomEdit(state, true);
        }
    }

    // Optional [Fit] / [Undo] button -- ONLY shown when host.is_resizable && host.scale_on_zoom
    if (WindowChromeDetail::ShouldShowFitButton(cfg, host)) {
        ImGui::SameLine(0.0f, isp);
        if (WindowChromeDetail::DrawChromeFitButton("wc_fit", host, state, pad_x, fh)) {
            actions.fit_requested = true;
        }
    }

    (void)prev_zoom;
}

inline void DrawWindowChromeThemePicker(const WindowChromeConfig& cfg,
                                        WindowChromeState& state,
                                        WindowChromeActions& actions,
                                        float width_override = 0.0f) {
    if (!cfg.enable_theme) return;
    WindowChromeDetail::ScopedChrome1xFont font_scope;

    const ImGuiStyle& st = ImGui::GetStyle();
    const float fh       = ImGui::GetFrameHeight();
    const float isp      = st.ItemInnerSpacing.x;
    const float pad_x    = st.FramePadding.x;

    int theme_count = 0;
    const char* const* names = WindowChromeDetail::ResolveThemeNames(cfg, theme_count);
    if (theme_count <= 0) return;
    if (state.theme_index < 0 || state.theme_index >= theme_count) {
        state.theme_index = 0;
    }

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Theme:");
    ImGui::SameLine(0.0f, isp);

    float combo_w = width_override;
    if (combo_w <= 0.0f) {
        float max_name_w = ImGui::CalcTextSize("Paper Light").x;
        for (int i = 0; i < theme_count; ++i) {
            if (names[i]) {
                max_name_w = (std::max)(max_name_w, ImGui::CalcTextSize(names[i]).x);
            }
        }
        combo_w = max_name_w + pad_x * 2.0f + fh;
    }

    ImGui::SetNextItemWidth(combo_w);
    const int prev_theme = state.theme_index;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
    if (ImGui::MouseWheelCombo("##wc_theme_combo", &state.theme_index, names, theme_count)) {
        if (state.theme_index != prev_theme) {
            actions.theme_changed = true;
        }
    }
#else
    if (ImGui::Combo("##wc_theme_combo", &state.theme_index, names, theme_count)) {
        if (state.theme_index != prev_theme) {
            actions.theme_changed = true;
        }
    }
    if (ImGui::IsItemHovered()) {
        WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
    }
#endif
    WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("##wc_theme_combo"), ImGui::IsItemHovered(),
                                          "Select color theme (scroll wheel or click)");
}

inline void DrawWindowChromeAppearanceSuite(const WindowChromeConfig& cfg,
                                            const WindowChromeHost& host,
                                            WindowChromeState& state,
                                            WindowChromeActions& actions,
                                            bool stacked_in_popup = false,
                                            bool force_inline_in_popup = false) {
    if (!cfg.enable_glass && !cfg.enable_opacity) return;
    WindowChromeDetail::ScopedChrome1xFont font_scope;

    const ImGuiStyle& st = ImGui::GetStyle();
    const float fh       = ImGui::GetFrameHeight();
    const float sp       = st.ItemSpacing.x;
    const float isp      = st.ItemInnerSpacing.x;
    const float pad_x    = st.FramePadding.x;

    // 1. Glass toggle (disabled & forced OFF visually when !host.supports_transparency without mutating state.glass_on)
    if (cfg.enable_glass) {
        const bool glass_disabled = !host.supports_transparency;
        bool display_glass = glass_disabled ? false : state.glass_on;

        WindowChromeDetail::BeginDisabledCompat(glass_disabled);
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
        const bool toggled = ImGui::ToggleButton("Glass##wc_glass_toggle", &display_glass);
#else
        const bool toggled = ImGui::Checkbox("Glass##wc_glass_toggle", &display_glass);
        if (!glass_disabled && ImGui::IsItemHovered()) {
            WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_Hand);
        }
#endif
        WindowChromeDetail::EndDisabledCompat(glass_disabled);

        if (!glass_disabled && toggled) {
            state.glass_on        = display_glass;
            actions.glass_changed = true;
        }

        const bool glass_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        const char* glass_tip = glass_disabled
            ? "Glass transparency is unavailable in this window mode. Your Glass preference is preserved."
            : "Toggle translucent glass backdrop";
        WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("Glass##wc_glass_toggle"), glass_hovered, glass_tip);

        if (cfg.enable_opacity && (!stacked_in_popup || force_inline_in_popup)) {
            ImGui::SameLine(0.0f, sp);
        }
    }

    // 2. Split Opacity / Tint slider (same slot, two independent settings & distinct ImGui IDs!)
    if (cfg.enable_opacity) {
        const bool effective_glass = state.IsEffectiveGlass(host);
        const char* slot_label     = effective_glass ? "Opacity" : "Tint";
        const char* slider_id      = effective_glass ? "##wc_glass_opacity" : "##wc_opaque_sat";
        float*      val_ptr        = effective_glass ? &state.glass_opacity : &state.opaque_saturation;
        const float v_min          = effective_glass ? cfg.glass_opacity_min : cfg.opaque_sat_min;
        const float v_max          = effective_glass ? cfg.glass_opacity_max : cfg.opaque_sat_max;
        const float v_def          = effective_glass ? cfg.glass_opacity_default : cfg.opaque_sat_default;
        const char* tip            = effective_glass
            ? "Adjust glass backdrop opacity (drag, scroll mouse-wheel, or reset)"
            : "Adjust opaque backdrop color tint (drag, scroll mouse-wheel, or reset)";

        *val_ptr = WindowChromeDetail::ClampFloat(*val_ptr, v_min, v_max);

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(slot_label);
        ImGui::SameLine(0.0f, isp);

        const float slider_w = stacked_in_popup
            ? (std::max)(fh * 3.0f, ImGui::GetContentRegionAvail().x - (fh + isp))
            : (ImGui::CalcTextSize("100%").x + pad_x * 4.0f + fh * 0.75f);

        bool edited = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
        ImGui::SetNextItemWidth(slider_w);
        edited = ImGui::PercentSliderWithReset(slider_id, val_ptr, v_def, v_min, v_max, "%.0f%%", ImGuiSliderFlags_AlwaysClamp, cfg.opacity_wheel_step);
#else
        ImGui::SetNextItemWidth(slider_w);
        float pct = (*val_ptr) * 100.0f;
        if (ImGui::SliderFloat(slider_id, &pct, v_min * 100.0f, v_max * 100.0f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
            *val_ptr = WindowChromeDetail::ClampFloat(pct / 100.0f, v_min, v_max);
            edited = true;
        }
        if (ImGui::IsItemHovered()) {
            WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_ResizeEW);
        }
        ImGui::SameLine(0.0f, isp);
        const char* rst_id = effective_glass ? "##wc_glass_op_rst" : "##wc_opaque_sat_rst";
        if (WindowChromeDetail::ChromeGlyphButton(rst_id, WindowChromeGlyph_Reset, state, "Reset to default", ImVec2(fh, fh),
                                                  std::fabs(*val_ptr - v_def) <= 0.001f)) {
            *val_ptr = v_def;
            edited = true;
        }
#endif
        if (edited) {
            actions.opacity_changed = true;
        }
        WindowChromeDetail::ShowChromeTooltip(ImGui::GetID(slider_id), ImGui::IsItemHovered(), tip);
    }
}

// Row-1 drag bar: [X], optional [Gear] (when collapsed/Widget), monospace title, and right-aligned [Pop-Out/Pop-In] (hidden in VR)
inline void DrawWindowChromeRow1(const WindowChromeConfig& cfg,
                                 const WindowChromeHost& host,
                                 WindowChromeState& state,
                                 WindowChromeActions& actions,
                                 bool show_gear_button) {
    if (!cfg.enable_row1) return;
    // RFC Section 4.4 VR Chrome Invariant: render Row 1 whenever is_self_decorated && !is_popped_out (both 2D and VR)
    if (!host.is_self_decorated || host.is_popped_out) {
        return;
    }

    WindowChromeDetail::ScopedChrome1xFont font_scope;
    const ImGuiStyle& st  = ImGui::GetStyle();
    const float fh        = ImGui::GetFrameHeight();
    const float isp       = st.ItemInnerSpacing.x;
    const float sp        = st.ItemSpacing.x;
    const ImVec2 win_pos  = ImGui::GetWindowPos();
    const float row_top_y = ImGui::GetCursorScreenPos().y - win_pos.y;
    const float content_left_x  = ImGui::GetCursorScreenPos().x - win_pos.x;
    const float content_right_x = content_left_x + ImGui::GetContentRegionAvail().x;

    float drag_min_x = content_left_x;
    bool placed_left = false;

    // 1. [X] Close button (far left)
    if (cfg.enable_close_button) {
        if (WindowChromeDetail::ChromeGlyphButton(
                "##wc_row1_close", WindowChromeGlyph_Close, state, "Close window", ImVec2(fh, fh)))
        {
            actions.close_requested = true;
        }
        drag_min_x = (ImGui::GetItemRectMax().x - win_pos.x) + sp;
        placed_left = true;
    }

    // 2. [Gear] Configurator / Overlay Drawer toggle
    if (show_gear_button) {
        if (placed_left) {
            ImGui::SameLine(0.0f, isp);
        }
        (void)WindowChromeDetail::ChromeGearButton("##wc_row1_gear", host, state, ImVec2(fh, fh));
        drag_min_x = (state._gear_btn_max.x - win_pos.x) + sp;
        placed_left = true;
    }

    // Reserve right-side button width (Dock & Pop-Out / Pop-In are strictly hidden in VR;
    // VR Follow on Teleport occupies that right-side slot strictly when host.is_in_vr == true)
    const bool show_dock      = WindowChromeDetail::ShouldShowDockRow1Button(cfg, host);
    const bool show_popout    = cfg.enable_popout_button && !host.is_in_vr;
    const bool show_vr_follow = WindowChromeDetail::ShouldShowVrFollowRow1Button(cfg, host);
    float right_reserved_w = (host.top_right_inset > 0.0f) ? host.top_right_inset : 0.0f;
    if (show_vr_follow) {
        right_reserved_w += fh + (right_reserved_w > 0.0f ? sp : 0.0f);
    }
    if (show_popout) {
        right_reserved_w += fh + (show_vr_follow ? isp : (right_reserved_w > 0.0f ? sp : 0.0f));
    }
    if (show_dock) {
        right_reserved_w += fh + ((show_popout || show_vr_follow) ? isp : (right_reserved_w > 0.0f ? sp : 0.0f));
    }
    const float drag_max_x = (std::max)(drag_min_x, content_right_x - right_reserved_w - (right_reserved_w > 0.0f ? sp : 0.0f));

    // 2b. Subtle Row-1 Drag-Track Visual Affordance (paints behind title in-sim; omitted in VR & popped-out OS windows)
    if (cfg.show_drag_bar && !host.is_in_vr && !host.is_popped_out && (drag_max_x - drag_min_x) > 8.0f) {
        const ImVec2 strip_min(win_pos.x + drag_min_x, win_pos.y + row_top_y);
        const ImVec2 strip_max(win_pos.x + drag_max_x, win_pos.y + row_top_y + fh);
        const bool any_popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        const bool drag_hovered = !any_popup_open && !host.is_moving &&
                                  ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
                                  ImGui::IsMouseHoveringRect(strip_min, strip_max);
        const bool drag_active = host.is_moving;

        const ImVec4 win_bg = st.Colors[ImGuiCol_WindowBg];
        const bool is_light = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
        const ImU32 track_col = is_light
            ? ((drag_hovered || drag_active) ? IM_COL32(0, 0, 0, 26) : IM_COL32(0, 0, 0, 12))
            : ((drag_hovered || drag_active) ? IM_COL32(255, 255, 255, 18) : IM_COL32(255, 255, 255, 7));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(strip_min, strip_max, track_col, 3.0f);

        if (!cfg.title || cfg.title[0] == '\0') {
            const float strip_w = strip_max.x - strip_min.x;
            const float pill_half_w = (std::min)(36.0f, 0.35f * strip_w);
            const float pill_h = 3.5f;
            const float cx = (strip_min.x + strip_max.x) * 0.5f;
            const float cy = (strip_min.y + strip_max.y) * 0.5f;
            const ImU32 pill_col = is_light
                ? (drag_active ? IM_COL32(0, 0, 0, 140) : (drag_hovered ? IM_COL32(0, 0, 0, 100) : IM_COL32(0, 0, 0, 50)))
                : (drag_active ? IM_COL32(255, 255, 255, 130) : (drag_hovered ? IM_COL32(255, 255, 255, 95) : IM_COL32(255, 255, 255, 45)));
            dl->AddRectFilled(ImVec2(cx - pill_half_w, cy - pill_h * 0.5f),
                              ImVec2(cx + pill_half_w, cy + pill_h * 0.5f),
                              pill_col, 2.0f);
        }

        if (drag_hovered || drag_active) {
            WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_ResizeAll);
        }

#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        ImGui::TimedTooltip::TextMDProxy(
            ImGui::GetID("##wc_row1_drag_bar"),
            drag_hovered,
            "%s",
            WindowChromeDetail::ResolveDragBarTooltipText(cfg, host, true));
#else
        ImGui::TimedTooltip::TextProxy(
            ImGui::GetID("##wc_row1_drag_bar"),
            drag_hovered,
            "%s",
            WindowChromeDetail::ResolveDragBarTooltipText(cfg, host, false));
#endif
#endif
    }

    // 3. Monospace title (clipped gracefully into remaining drag strip)
    if (cfg.title && cfg.title[0] != '\0' && (drag_max_x - drag_min_x) > fh) {
        if (placed_left) {
            ImGui::SameLine(0.0f, sp);
        }
        WindowChromeDetail::ScopedChrome1xFont mono_scope(WindowChromeDetail::ResolveMonoFont());
        ImGui::AlignTextToFramePadding();
        const ImVec2 tpos = ImGui::GetCursorScreenPos();
        const float max_title_w = (std::max)(0.0f, (win_pos.x + drag_max_x) - tpos.x);
        const ImVec2 tsz = ImGui::CalcTextSize(cfg.title);
        if (tsz.x <= max_title_w) {
            if (cfg.center_title) {
                const float ideal_x     = (content_left_x + content_right_x - tsz.x) * 0.5f;
                const float clamped_x   = WindowChromeDetail::ClampFloat(ideal_x, drag_min_x, drag_max_x - tsz.x);
                const float cur_local_x = tpos.x - win_pos.x;
                if (clamped_x > cur_local_x) {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (clamped_x - cur_local_x));
                }
            }
            ImGui::TextUnformatted(cfg.title);
        } else {
            // Clip cleanly to the drag strip so long titles never collide with [Pop-Out]
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 clip_max(tpos.x + max_title_w, tpos.y + fh);
            dl->PushClipRect(tpos, clip_max, true);
            dl->AddText(tpos, ImGui::GetColorU32(ImGuiCol_Text), cfg.title);
            dl->PopClipRect();
            ImGui::Dummy(ImVec2(max_title_w, fh));
        }
        placed_left = true;
    }

    // 4. Right-aligned [Dock / Unpin] + [Pop-Out / Pop-In] (2D only) OR [VR Follow] (VR only)
    if (show_dock || show_popout || show_vr_follow) {
        float right_x = content_right_x - ((host.top_right_inset > 0.0f) ? (host.top_right_inset + sp) : 0.0f);
        if (show_vr_follow) right_x -= fh;
        if (show_popout)    right_x -= (fh + (show_vr_follow ? isp : 0.0f));
        if (show_dock)      right_x -= (fh + ((show_popout || show_vr_follow) ? isp : 0.0f));

        if (placed_left) {
            ImGui::SameLine(0.0f, 0.0f);
        }
        const float cur_local_x = ImGui::GetCursorScreenPos().x - win_pos.x;
        if (right_x > cur_local_x) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (right_x - cur_local_x));
        }

        if (show_dock) {
            const bool is_edge_attached = host.is_docked || host.is_peek_expanded;
            const WindowChromeGlyph dock_glyph = is_edge_attached ? WindowChromeGlyph_Undock : WindowChromeGlyph_Dock;
            const char* dock_tip = is_edge_attached
                ? "Undock window back to floating"
                : "Dock window to nearest monitor edge";
            if (WindowChromeDetail::ChromeGlyphButton("##wc_row1_dock", dock_glyph, state, dock_tip, ImVec2(fh, fh))) {
                actions.dock_toggled = true;
                actions.want_dock    = !is_edge_attached;
            }
            if (show_popout || show_vr_follow) {
                ImGui::SameLine(0.0f, isp);
            }
        }
        if (show_popout) {
            const WindowChromeGlyph pop_glyph = host.is_popped_out ? WindowChromeGlyph_PopIn : WindowChromeGlyph_PopOut;
            const char* pop_tip = host.is_popped_out ? "Pop window back into simulator" : "Pop out to native OS window";
            if (WindowChromeDetail::ChromeGlyphButton("##wc_row1_popout", pop_glyph, state, pop_tip, ImVec2(fh, fh))) {
                actions.popout_toggled = true;
                actions.want_popout    = !host.is_popped_out;
            }
            if (show_vr_follow) {
                ImGui::SameLine(0.0f, isp);
            }
        }
        if (show_vr_follow) {
            if (WindowChromeDetail::ChromeVrFollowButton(
                    "##wc_row1_vr_follow", host.vr_follow_on_teleport, state, ImVec2(fh, fh))) {
                actions.vr_follow_toggled = true;
                actions.want_vr_follow    = !host.vr_follow_on_teleport;
            }
        }
        placed_left = true;
    }

    if (!placed_left) {
        ImGui::Dummy(ImVec2(0.0f, fh));
    }

    // 5. Ephemeral Row-1 HUD Readout Pill (Zoom / Opacity / Tint feedback when drawer is closed)
    WindowChromeDetail::DrawRow1HudPill(state, win_pos, row_top_y, fh, drag_min_x, drag_max_x);

    const float row_bot_y = ImGui::GetCursorScreenPos().y - win_pos.y;
    if (!host.is_in_vr && drag_max_x > drag_min_x) {
        actions.drag_rect_min = ImVec2(drag_min_x, row_top_y);
        actions.drag_rect_max = ImVec2(drag_max_x, (std::max)(row_top_y + fh, row_bot_y));
    }
}

namespace WindowChromeDetail {

    // Shared Monitor-Edge Docking preference controls for [Gear] Configurator & Strip Flipside.
    inline void DrawDockPrefsControls(const WindowChromeConfig& cfg,
                                      const WindowChromeHost& host,
                                      const WindowChromeState& state,
                                      WindowChromeActions& actions,
                                      bool inline_single_row) {
        if (!ShouldShowDockControls(host)) return;
        const ImGuiStyle& st = ImGui::GetStyle();
        const float fh       = ImGui::GetFrameHeight();
        const float isp      = st.ItemInnerSpacing.x;
        const float pad_x    = st.FramePadding.x;

        int vis = (host.dock_visibility == 1) ? 1 : 0;
        int exp = (host.dock_expand_mode >= 0 && host.dock_expand_mode <= 2) ? host.dock_expand_mode : 2;
        bool prefs_edited = false;

        static const char* const kVisLabels[2] = { "Tab", "Auto-Hide" };
        static const char* const kExpLabels[3] = { "Restore Float", "Click Drawer", "Hover Peek" };
        static const char* const kExpShort[3]  = { "Float", "Click", "Peek" };

        const bool is_edge_attached = host.is_docked || host.is_peek_expanded;
        const char* dock_btn_lbl = is_edge_attached ? "Unpin##wc_dock_btn" : "Dock##wc_dock_btn";
        const float dock_btn_w   = ImGui::CalcTextSize(is_edge_attached ? "Unpin" : "Dock").x + pad_x * 2.0f;

        if (inline_single_row) {
            if (cfg.enable_dock_button || is_edge_attached) {
                if (ImGui::Button(dock_btn_lbl, ImVec2(dock_btn_w, fh))) {
                    actions.dock_toggled = true;
                    actions.want_dock    = !is_edge_attached;
                }
                if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_Hand);
                ShowChromeTooltip(ImGui::GetID(dock_btn_lbl), ImGui::IsItemHovered(),
                                  is_edge_attached ? "Undock back to floating window" : "Dock to nearest monitor edge");
                ImGui::SameLine(0.0f, isp);
            }

            const float vis_w = ImGui::CalcTextSize("Auto-Hide").x + pad_x * 2.0f + fh;
            const float exp_w = ImGui::CalcTextSize("Float").x + pad_x * 2.0f + fh + 6.0f;
            ImGui::SetNextItemWidth(vis_w);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::MouseWheelCombo("##wc_dock_vis", &vis, kVisLabels, 2)) prefs_edited = true;
#else
            if (ImGui::Combo("##wc_dock_vis", &vis, kVisLabels, 2)) prefs_edited = true;
            if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
#endif
            ShowChromeTooltip(ImGui::GetID("##wc_dock_vis"), ImGui::IsItemHovered(),
                              "Docked visibility: Always Show Tab or Auto-Hide edge strip");

            ImGui::SameLine(0.0f, isp);
            ImGui::SetNextItemWidth(exp_w);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::MouseWheelCombo("##wc_dock_exp", &exp, kExpShort, 3)) prefs_edited = true;
#else
            if (ImGui::Combo("##wc_dock_exp", &exp, kExpShort, 3)) prefs_edited = true;
            if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
#endif
            ShowChromeTooltip(ImGui::GetID("##wc_dock_exp"), ImGui::IsItemHovered(),
                              "Docked expand behavior: Restore Float, Click Drawer, or Hover Peek");
        } else {
            // Spacious 2-row configurator layout: Row A = [Dock/Unpin] + Visibility; Row B = Expand mode
            if (ImGui::Button(dock_btn_lbl, ImVec2(dock_btn_w, fh))) {
                actions.dock_toggled = true;
                actions.want_dock    = !is_edge_attached;
            }
            if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_Hand);
            ShowChromeTooltip(ImGui::GetID(dock_btn_lbl), ImGui::IsItemHovered(),
                              is_edge_attached ? "Undock back to floating window" : "Dock to nearest monitor edge");

            ImGui::SameLine(0.0f, isp);
            const float vis_w = (std::max)(fh * 4.0f, ImGui::GetContentRegionAvail().x);
            ImGui::SetNextItemWidth(vis_w);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::MouseWheelCombo("##wc_dock_vis", &vis, kVisLabels, 2)) prefs_edited = true;
#else
            if (ImGui::Combo("##wc_dock_vis", &vis, kVisLabels, 2)) prefs_edited = true;
            if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
#endif
            ShowChromeTooltip(ImGui::GetID("##wc_dock_vis"), ImGui::IsItemHovered(),
                              "Docked visibility: Always Show Tab or Auto-Hide edge strip");

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Dock:");
            ImGui::SameLine(0.0f, isp);
            const float exp_w = (std::max)(fh * 5.0f, ImGui::GetContentRegionAvail().x);
            ImGui::SetNextItemWidth(exp_w);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            if (ImGui::MouseWheelCombo("##wc_dock_exp", &exp, kExpLabels, 3)) prefs_edited = true;
#else
            if (ImGui::Combo("##wc_dock_exp", &exp, kExpLabels, 3)) prefs_edited = true;
            if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
#endif
            ShowChromeTooltip(ImGui::GetID("##wc_dock_exp"), ImGui::IsItemHovered(),
                              "Docked expand behavior: Restore Float, Click Drawer, or Hover Peek");
        }

        if (prefs_edited) {
            actions.dock_prefs_changed   = true;
            actions.new_dock_visibility  = vis;
            actions.new_dock_expand_mode = exp;
        }
    }

} // namespace WindowChromeDetail

// Level-2 [Gear] Configurator Popover (100% opaque PopupBg, adaptive 3-tier layout eliminating
// scrollbars & Mouse-Wheel Auto-Defeat on compact windows, inner-rect clamped, auto-close hygiene)
inline void DrawWindowChromeConfiguratorPopup(const WindowChromeConfig& cfg,
                                              const WindowChromeHost& host,
                                              WindowChromeState& state,
                                              WindowChromeActions& actions) {
    WindowChromeDetail::ScopedChrome1xFont font_scope;

    static const char* const kPopupId = "##wc_configurator_popup";

    // Mandatory auto-close invariants (RFC Sections 4.2 & 4.4):
    // - Never open while moving
    // - Auto-close on host.is_moving, (!host.is_in_front && !host.is_in_vr), or Escape
    const bool force_close = host.is_moving ||
                             (!host.is_in_front && !host.is_in_vr) ||
                             (state.configurator_open && WindowChromeDetail::IsEscapePressedCompat());

    if (force_close) {
        state.configurator_open = false;
    }

    if (state.configurator_open && !state._popup_is_open_imgui && !host.is_moving) {
        ImGui::OpenPopup(kPopupId);
    }

    // Clamp popover position & max size to remaining host window inner rect
    const ImVec2 host_pos  = ImGui::GetWindowPos();
    const ImVec2 host_size = ImGui::GetWindowSize();
    const ImGuiStyle& st   = ImGui::GetStyle();
    const float fh_1x      = ImGui::GetFrameHeight();
    const float pad_x      = st.WindowPadding.x;
    const float pad_y      = st.WindowPadding.y;

    const WindowChromeDetail::ConfiguratorMetrics metrics = WindowChromeDetail::CalcConfiguratorMetrics(cfg, &host);

    const float anchor_y    = (state._gear_btn_max.y > 0.0f) ? (state._gear_btn_max.y + 2.0f) : (host_pos.y + fh_1x + pad_y);
    const float avail_h_raw = (host_pos.y + host_size.y - pad_y) - anchor_y;
    const float rem_h       = (std::max)(80.0f, avail_h_raw);

    // Adaptive 3-tier vertical budget:
    //   Tier 0 (Full @ 1.0x):    rem_h >= full_h -> spacious Spacing() + stacked Glass/Opacity
    //   Tier 1 (Compact @ 1.0x): rem_h <  full_h -> drop Spacing() + pack Glass & Opacity/Tint on 1 row
    //   Tier 2 (Scale-down <= 1.0x): rem_h < compact_h -> tighten vertical padding & scale down [0.75..1.0]
    const bool use_compact = (rem_h < metrics.full_size.y);
    const float max_host_inner_w = (std::max)(120.0f, host_size.x - pad_x * 2.0f);
    const bool can_pack_inline = use_compact && cfg.enable_glass && cfg.enable_opacity &&
                                 (max_host_inner_w >= metrics.compact_size.x);

    const float desired_w = can_pack_inline
        ? (std::max)(metrics.base_outer_w, metrics.compact_size.x)
        : metrics.base_outer_w;

    const float raw_anchor_x = (state._gear_btn_min.x > 0.0f) ? state._gear_btn_min.x : (host_pos.x + pad_x);
    const float anchor_x     = (std::max)(host_pos.x + pad_x,
                                          (std::min)(raw_anchor_x, host_pos.x + host_size.x - pad_x - desired_w));

    const float rem_w    = (std::max)(120.0f, (host_pos.x + host_size.x - pad_x) - anchor_x);
    const float target_w = (std::min)(rem_w, desired_w);
    const bool pack_appearance_inline = can_pack_inline && (rem_w >= metrics.compact_size.x - 1.0f);

    const float eff_compact_h = pack_appearance_inline ? metrics.compact_size.y : metrics.compact_stacked_h;
    const bool  use_tier2     = use_compact && (rem_h < eff_compact_h);
    const float tier2_scale   = use_tier2
        ? WindowChromeDetail::ClampFloat(rem_h / (std::max)(1.0f, eff_compact_h), 0.75f, 1.0f)
        : 1.0f;

    // Signal Layer-3 ImgWindow when an open configurator overflows the host window's available height
    if (state.configurator_open && !host.is_in_vr && !host.is_popped_out && avail_h_raw < eff_compact_h) {
        actions.want_transient_canvas = true;
    }

    ImGui::SetNextWindowPos(ImVec2(anchor_x, anchor_y), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2((std::min)(target_w, rem_w), 0.0f), ImVec2(rem_w, rem_h));

    // Force ImGuiCol_PopupBg alpha to 1.0f (100% opaque even over 30% Glass host windows)
    ImVec4 opaque_popup_bg = st.Colors[ImGuiCol_PopupBg];
    opaque_popup_bg.w = 1.0f;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, opaque_popup_bg);

    int pushed_tier2_vars = 0;
    if (use_tier2) {
        const float tight_pad_y   = (std::max)(3.0f, std::floor(st.WindowPadding.y * tier2_scale * 0.75f));
        const float tight_sp_y    = (std::max)(2.0f, std::floor(st.ItemSpacing.y   * tier2_scale * 0.75f));
        const float tight_fpad_y  = (std::max)(1.0f, std::floor(st.FramePadding.y  * tier2_scale * 0.75f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(st.WindowPadding.x, tight_pad_y));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,   ImVec2(st.ItemSpacing.x,   tight_sp_y));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,  ImVec2(st.FramePadding.x,  tight_fpad_y));
        pushed_tier2_vars = 3;
    }

    const ImGuiWindowFlags popup_flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings;

    const bool popup_visible = ImGui::BeginPopup(kPopupId, popup_flags);
    if (popup_visible) {
        if (!state.configurator_open || force_close) {
            ImGui::CloseCurrentPopup();
            state.configurator_open = false;
        } else {
            state.configurator_open = true;

            // Tier 2 applies scale-down override strictly <= 1.0f so all nested ScopedChrome1xFont
            // instances inside Zoom/Theme/Appearance/Cursor honor the compact popup scale cleanly.
            WindowChromeDetail::ScopedChromeFontScaleOverride scale_guard(tier2_scale);
            WindowChromeDetail::ScopedChrome1xFont popup_font_scope;

            const ImGuiStyle& cur_st = ImGui::GetStyle();
            const float cur_fh       = ImGui::GetFrameHeight();

            if (cfg.enable_zoom) {
                DrawWindowChromeZoomSuite(cfg, host, state, actions, true);
                if (!use_compact) {
                    ImGui::Spacing();
                }
            }

            if (cfg.enable_theme) {
                const float theme_w = (std::max)(cur_fh * 4.5f,
                    ImGui::GetContentRegionAvail().x - (ImGui::CalcTextSize("Theme:").x + cur_st.ItemInnerSpacing.x));
                DrawWindowChromeThemePicker(cfg, state, actions, theme_w);
                if (!use_compact) {
                    ImGui::Spacing();
                }
            }

            if (cfg.enable_glass || cfg.enable_opacity) {
                DrawWindowChromeAppearanceSuite(cfg, host, state, actions, true, pack_appearance_inline);
                if (!use_compact) {
                    ImGui::Spacing();
                }
            }

            if (WindowChromeDetail::ShouldShowDockControls(host)) {
                WindowChromeDetail::DrawDockPrefsControls(cfg, host, state, actions, use_compact);
                if (!use_compact) {
                    ImGui::Spacing();
                }
            }

            ImGui::Separator();

            if (cfg.enable_cursor_toggle) {
                DrawWindowChromeCursorToggle(state, actions);
                ImGui::SameLine(0.0f, cur_st.ItemInnerSpacing.x);
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted("Dynamic Cursors");
                ImGui::SameLine(0.0f, cur_st.ItemSpacing.x * 2.0f);
            }

            // Right-aligned explicit [Close] button
            const float close_w = ImGui::CalcTextSize("Close").x + cur_st.FramePadding.x * 2.0f;
            const float avail_x = ImGui::GetContentRegionAvail().x;
            if (avail_x > close_w) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail_x - close_w));
            }
            if (ImGui::Button("Close##wc_cfg_close", ImVec2(close_w, cur_fh))) {
                state.configurator_open = false;
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::IsItemHovered()) {
                WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_Hand);
            }

            if (!host.is_in_vr && !host.is_popped_out && ImGui::GetScrollMaxY() > 0.5f) {
                actions.want_transient_canvas = true;
            }
            // Track whether a nested sub-popup (e.g. Theme combo) is open inside the configurator
            state._nested_popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        }
        state._popup_is_open_imgui = state.configurator_open;
        if (!state.configurator_open) {
            state._nested_popup_open = false;
        }
        ImGui::EndPopup();
    } else {
        // Popup closed via outside click, Escape, or ImGui dismissal
        state.configurator_open    = false;
        state._popup_is_open_imgui = false;
        state._nested_popup_open   = false;
    }

    if (pushed_tier2_vars > 0) {
        ImGui::PopStyleVar(pushed_tier2_vars);
    }

    // Pop PopupBg color cleanly (never mutated by a theme swap inside the popup!)
    ImGui::PopStyleColor();
}

namespace WindowChromeDetail {

    // Computed geometry & width-cascade tier for Flavor C Full-Width Overlay Drawer:
    //   tier == 0: Wide    (1-line full-width ribbon, drawer_inner_w >= one_line_w)
    //   tier == 1: Medium  (2-line full-width ribbon, compact_threshold <= drawer_inner_w < one_line_w)
    //   tier == 2: Compact (delegates to stacked DrawWindowChromeConfiguratorPopup, drawer_inner_w < compact_threshold)
    struct OverlayDrawerMetrics {
        int   layout_tier       = 0;
        float drawer_w          = 0.0f;
        float drawer_inner_w    = 0.0f;
        float drawer_pad_x      = 8.0f;
        float drawer_pad_y      = 6.0f;
        float one_line_w        = 0.0f;
        float compact_threshold = 340.0f;
        float line1_min_w       = 0.0f;
        float line2_hard_min_w  = 0.0f;
    };

    inline OverlayDrawerMetrics CalcOverlayDrawerMetrics(const WindowChromeConfig& cfg,
                                                         const WindowChromeHost& host,
                                                         float host_size_x) {
        ScopedChromeFontScaleOverride force_1x(1.0f);
        ScopedChrome1xFont font_scope;

        const ImGuiStyle& st  = ImGui::GetStyle();
        const float fh        = ImGui::GetFrameHeight();
        const float sp        = st.ItemSpacing.x;
        const float isp       = st.ItemInnerSpacing.x;
        const float pad_x     = st.WindowPadding.x;
        const float pad_y     = st.WindowPadding.y;
        const float group_gap = CalcRow2GroupGap(sp);

        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        float drawer_w = (std::max)(120.0f, host_size_x - pad_x * 2.0f);
        if (disp.x > 0.0f) {
            drawer_w = (std::min)(drawer_w, (std::max)(120.0f, disp.x - 4.0f));
        }

        const float drawer_pad_x = pad_x;
        const float drawer_pad_y = (std::max)(5.0f, std::floor(pad_y * 0.85f));
        const float drawer_inner_w = (std::max)(0.0f, drawer_w - drawer_pad_x * 2.0f);

        const float left_w       = CalcRow2LeftGroupWidth(cfg, &host);
        // Standalone popped-out Row 1 already renders [Pop-In] flush on the far right, so omit duplicate in drawer
        const float right_max_w  = CalcRow2RightGroupWidth(cfg, &host, -1, true, false);
        float one_line_w = left_w;
        if (right_max_w > 0.0f) {
            if (one_line_w > 0.0f) one_line_w += group_gap;
            one_line_w += right_max_w;
        }

        const bool show_cursor = cfg.enable_cursor_toggle;
        const bool show_dock   = ShouldShowDockControls(host);
        const int  n_util      = (show_cursor ? 1 : 0) + (show_dock ? 1 : 0);
        const float util_w     = (n_util > 0)
            ? (static_cast<float>(n_util) * fh + static_cast<float>(n_util - 1) * sp)
            : 0.0f;

        float line1_min_w = left_w;
        if (util_w > 0.0f) {
            if (line1_min_w > 0.0f) line1_min_w += group_gap;
            line1_min_w += util_w;
        }

        float theme_min_w = 0.0f;
        if (cfg.enable_theme) {
            int theme_count = 0;
            (void)ResolveThemeNames(cfg, theme_count);
            if (theme_count > 0) {
                theme_min_w = ImGui::CalcTextSize("Theme:").x + isp + fh * 3.5f;
            }
        }
        const float app_max_w = CalcRow2AppearanceWidth(cfg, -1);
        float line2_hard_min_w = theme_min_w;
        if (app_max_w > 0.0f) {
            if (line2_hard_min_w > 0.0f) line2_hard_min_w += group_gap;
            line2_hard_min_w += app_max_w;
        }

        const float compact_threshold = (std::max)(340.0f, (std::max)(line1_min_w, line2_hard_min_w));

        OverlayDrawerMetrics m;
        m.drawer_w          = drawer_w;
        m.drawer_inner_w    = drawer_inner_w;
        m.drawer_pad_x      = drawer_pad_x;
        m.drawer_pad_y      = drawer_pad_y;
        m.one_line_w        = one_line_w;
        m.compact_threshold = compact_threshold;
        m.line1_min_w       = line1_min_w;
        m.line2_hard_min_w  = line2_hard_min_w;

        if (drawer_inner_w >= one_line_w - 0.5f) {
            m.layout_tier = 0; // Wide 1-line full-width ribbon
        } else if (drawer_inner_w >= compact_threshold - 0.5f) {
            m.layout_tier = 1; // Medium 2-line full-width ribbon
        } else {
            m.layout_tier = 2; // Compact stacked [Gear] popover fallback
        }
        return m;
    }

    // Flavor C Full-Width Overlay Drawer for WindowChromeTier::Panel:
    // Opens a 100% opaque non-modal overlay popup flush beneath Row 1 spanning the parent window's
    // inner width with a crisp 1.5px theme-tinted border and graceful 1-line -> 2-line -> compact cascade.
    inline void DrawWindowChromeOverlayDrawer(const WindowChromeConfig& cfg,
                                              const WindowChromeHost& host,
                                              WindowChromeState& state,
                                              WindowChromeActions& actions) {
        ScopedChrome1xFont font_scope;

        const ImVec2 host_pos  = ImGui::GetWindowPos();
        const ImVec2 host_size = ImGui::GetWindowSize();
        const OverlayDrawerMetrics m = CalcOverlayDrawerMetrics(cfg, host, host_size.x);

        // Tier 3 (Compact): reuse existing stacked [Gear] Configurator popover verbatim
        if (m.layout_tier >= 2) {
            DrawWindowChromeConfiguratorPopup(cfg, host, state, actions);
            return;
        }

        static const char* const kPopupId = "##wc_configurator_popup";

        const bool force_close = host.is_moving ||
                                 (!host.is_in_front && !host.is_in_vr) ||
                                 (state.configurator_open && IsEscapePressedCompat());
        if (force_close) {
            state.configurator_open = false;
        }

        if (state.configurator_open && !state._popup_is_open_imgui && !host.is_moving) {
            ImGui::OpenPopup(kPopupId);
        }

        const ImGuiStyle& st  = ImGui::GetStyle();
        const float fh_1x     = ImGui::GetFrameHeight();
        const float pad_x     = st.WindowPadding.x;
        const float pad_y     = st.WindowPadding.y;
        const float sp        = st.ItemSpacing.x;
        const float sp_y      = st.ItemSpacing.y;
        const float isp       = st.ItemInnerSpacing.x;
        const float group_gap = CalcRow2GroupGap(sp);
        const ImVec2 disp     = ImGui::GetIO().DisplaySize;

        const float raw_x    = host_pos.x + pad_x;
        const float anchor_y = (state._gear_btn_max.y > 0.0f)
            ? (state._gear_btn_max.y + 2.0f)
            : (host_pos.y + fh_1x + pad_y);

        float drawer_x = raw_x;
        float drawer_y = anchor_y;
        if (disp.x > 0.0f) {
            drawer_x = ClampFloat(drawer_x, 2.0f, (std::max)(2.0f, disp.x - m.drawer_w - 2.0f));
        }
        if (disp.y > 0.0f) {
            drawer_y = ClampFloat(drawer_y, 2.0f, (std::max)(2.0f, disp.y - 40.0f));
        }

        const float drawer_border = 1.5f;
        const int   drawer_rows   = (m.layout_tier == 0) ? 1 : 2;
        const float expected_h    = std::ceil(
            static_cast<float>(drawer_rows) * fh_1x +
            static_cast<float>(drawer_rows - 1) * sp_y +
            m.drawer_pad_y * 2.0f + drawer_border * 2.0f);

        const float avail_h_raw = (host_pos.y + host_size.y - pad_y) - drawer_y;
        float rem_h = (std::max)(expected_h, avail_h_raw);
        if (disp.y > 0.0f) {
            const float vp_rem_h = (disp.y - 2.0f) - drawer_y;
            if (vp_rem_h > 40.0f) {
                rem_h = (std::min)(rem_h, vp_rem_h);
            }
        }

        if (state.configurator_open && !host.is_in_vr && !host.is_popped_out && avail_h_raw < expected_h) {
            actions.want_transient_canvas = true;
        }

        ImGui::SetNextWindowPos(ImVec2(drawer_x, drawer_y), ImGuiCond_Always);
        ImGui::SetNextWindowSizeConstraints(ImVec2(m.drawer_w, 0.0f), ImVec2(m.drawer_w, rem_h));

        // Elevated 100% opaque backdrop + 100% opaque 1.5px theme-accent border for clear floating contrast
        const bool   is_light_theme    = IsLightThemeSurface(&st);
        const ImVec4 opaque_popup_bg   = ResolveOverlayDrawerBackdrop(st);
        const ImVec4 drawer_border_col = ResolveOverlayDrawerBorder(st);

        ImGui::PushStyleColor(ImGuiCol_PopupBg, opaque_popup_bg);
        ImGui::PushStyleColor(ImGuiCol_Border,  drawer_border_col);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, drawer_border);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,   ImVec2(m.drawer_pad_x, m.drawer_pad_y));

        const ImGuiWindowFlags drawer_flags =
            ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoNav;

        const bool popup_visible = ImGui::BeginPopup(kPopupId, drawer_flags);
        if (popup_visible) {
            if (!state.configurator_open || force_close) {
                ImGui::CloseCurrentPopup();
                state.configurator_open  = false;
                state._nested_popup_open = false;
            } else {
                state.configurator_open = true;
                ScopedChromeFontScaleOverride force_1x(1.0f);
                ScopedChrome1xFont popup_font_scope;

                const ImVec2 pop_pos   = ImGui::GetWindowPos();
                const ImVec2 pop_size  = ImGui::GetWindowSize();
                // Subtle 3px soft bottom drop shadow in the drawer's display layer (above body, below nested popups)
                if (pop_size.x > 4.0f && pop_size.y > 4.0f) {
                    if (ImDrawList* pdl = ImGui::GetWindowDrawList()) {
                        const float sh_x0 = pop_pos.x + 1.0f;
                        const float sh_x1 = pop_pos.x + pop_size.x - 1.0f;
                        const float sh_y0 = pop_pos.y + pop_size.y;
                        const ImU32 sh_c0 = IM_COL32(0, 0, 0, is_light_theme ? 48 : 96);
                        const ImU32 sh_c1 = IM_COL32(0, 0, 0, is_light_theme ? 26 : 54);
                        const ImU32 sh_c2 = IM_COL32(0, 0, 0, is_light_theme ? 10 : 22);
                        pdl->PushClipRectFullScreen();
                        pdl->AddRectFilled(ImVec2(sh_x0, sh_y0),        ImVec2(sh_x1, sh_y0 + 1.0f), sh_c0);
                        pdl->AddRectFilled(ImVec2(sh_x0, sh_y0 + 1.0f), ImVec2(sh_x1, sh_y0 + 2.0f), sh_c1);
                        pdl->AddRectFilled(ImVec2(sh_x0, sh_y0 + 2.0f), ImVec2(sh_x1, sh_y0 + 3.0f), sh_c2);
                        pdl->PopClipRect();
                    }
                }

                const float  fh        = ImGui::GetFrameHeight();
                const float  content_r = (ImGui::GetCursorScreenPos().x - pop_pos.x) + ImGui::GetContentRegionAvail().x;
                const bool show_cursor = cfg.enable_cursor_toggle;
                const bool show_dock   = ShouldShowDockControls(host);
                const int  n_util      = (show_cursor ? 1 : 0) + (show_dock ? 1 : 0);
                const float util_w     = (n_util > 0)
                    ? (static_cast<float>(n_util) * fh + static_cast<float>(n_util - 1) * sp)
                    : 0.0f;

                auto drawUtilityCluster = [&]() {
                    bool placed = false;
                    if (show_cursor) {
                        DrawWindowChromeCursorToggle(state, actions);
                        placed = true;
                    }
                    if (show_dock) {
                        if (placed) ImGui::SameLine(0.0f, sp);
                        const bool is_edge_attached = host.is_docked || host.is_peek_expanded;
                        const WindowChromeGlyph dock_glyph = is_edge_attached
                            ? WindowChromeGlyph_Undock
                            : WindowChromeGlyph_Dock;
                        const char* dock_tip = is_edge_attached
                            ? "Undock window back to floating"
                            : "Dock window to nearest monitor edge";
                        if (ChromeGlyphButton("##wc_drawer_dock", dock_glyph, state, dock_tip, ImVec2(fh, fh))) {
                            actions.dock_toggled = true;
                            actions.want_dock    = !is_edge_attached;
                        }
                    }
                };

                const int eff_glass_flag = state.IsEffectiveGlass(host) ? 1 : 0;

                if (m.layout_tier == 0) {
                    // Wide (1-Line): Zoom + Fit/Undo left | Theme + Glass + Opacity/Tint + Cursor/Dock right-aligned
                    bool has_left = false;
                    if (cfg.enable_zoom) {
                        DrawWindowChromeZoomSuite(cfg, host, state, actions, false);
                        has_left = true;
                    }
                    const bool has_right = cfg.enable_theme || cfg.enable_glass || cfg.enable_opacity || (n_util > 0);
                    if (has_right) {
                        const float right_live_w = CalcRow2RightGroupWidth(cfg, &host, eff_glass_flag, true, false);
                        if (has_left) {
                            ImGui::SameLine(0.0f, group_gap);
                        }
                        const float min_right_x    = ImGui::GetCursorScreenPos().x - pop_pos.x;
                        const float target_right_x = content_r - right_live_w;
                        if (target_right_x > min_right_x) {
                            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (target_right_x - min_right_x));
                        }
                        bool placed_right = false;
                        if (cfg.enable_theme) {
                            DrawWindowChromeThemePicker(cfg, state, actions, 0.0f);
                            placed_right = true;
                        }
                        if (cfg.enable_glass || cfg.enable_opacity) {
                            if (placed_right) ImGui::SameLine(0.0f, group_gap);
                            DrawWindowChromeAppearanceSuite(cfg, host, state, actions, false);
                            placed_right = true;
                        }
                        if (n_util > 0) {
                            if (placed_right) ImGui::SameLine(0.0f, group_gap);
                            drawUtilityCluster();
                        }
                    }
                } else {
                    // Medium (2-Line):
                    //   Line 1: Zoom suite + Fit/Undo left | right-aligned Cursor / Dock / Pop-In
                    //   Line 2: Theme left | right-aligned Glass + Opacity/Tint
                    bool has_line1 = false;
                    if (cfg.enable_zoom) {
                        DrawWindowChromeZoomSuite(cfg, host, state, actions, false);
                        has_line1 = true;
                    }
                    if (n_util > 0) {
                        if (has_line1) {
                            ImGui::SameLine(0.0f, group_gap);
                        }
                        const float min_util_x    = ImGui::GetCursorScreenPos().x - pop_pos.x;
                        const float target_util_x = content_r - util_w;
                        if (target_util_x > min_util_x) {
                            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (target_util_x - min_util_x));
                        }
                        drawUtilityCluster();
                    }

                    const bool has_theme = cfg.enable_theme;
                    const bool has_app   = cfg.enable_glass || cfg.enable_opacity;
                    if (has_theme || has_app) {
                        const float avail_line2_w = ImGui::GetContentRegionAvail().x;
                        const float app_live_w    = has_app ? CalcRow2AppearanceWidth(cfg, eff_glass_flag) : 0.0f;
                        bool placed_l2 = false;
                        if (has_theme) {
                            float theme_combo_override = 0.0f;
                            const float full_theme_w = CalcRow2ThemeWidth(cfg);
                            if (has_app && (full_theme_w + group_gap + app_live_w > avail_line2_w)) {
                                const float lbl_w = ImGui::CalcTextSize("Theme:").x;
                                const float max_combo = avail_line2_w - app_live_w - group_gap - lbl_w - isp;
                                theme_combo_override = (std::max)(fh * 3.5f, max_combo);
                            }
                            DrawWindowChromeThemePicker(cfg, state, actions, theme_combo_override);
                            placed_l2 = true;
                        }
                        if (has_app) {
                            if (placed_l2) {
                                ImGui::SameLine(0.0f, group_gap);
                            }
                            const float min_app_x    = ImGui::GetCursorScreenPos().x - pop_pos.x;
                            const float target_app_x = content_r - app_live_w;
                            if (target_app_x > min_app_x) {
                                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (target_app_x - min_app_x));
                            }
                            DrawWindowChromeAppearanceSuite(cfg, host, state, actions, false);
                        }
                    }
                }

                if (!host.is_in_vr && !host.is_popped_out && ImGui::GetScrollMaxY() > 0.5f) {
                    actions.want_transient_canvas = true;
                }
                // Track whether a nested sub-popup (e.g. Theme combo) is open inside the drawer
                state._nested_popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
            }
            state._popup_is_open_imgui = state.configurator_open;
            if (!state.configurator_open) {
                state._nested_popup_open = false;
            }
            ImGui::EndPopup();
        } else {
            // Popup closed via outside click, Escape, or ImGui dismissal
            state.configurator_open    = false;
            state._popup_is_open_imgui = false;
            state._nested_popup_open   = false;
        }

        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

} // namespace WindowChromeDetail

// ============================================================================
// 6b. Level-3 Micro Strip Chrome + Inline Back-Face "Flipside"
// ============================================================================

namespace WindowChromeDetail {

    inline void DrawWindowChromeStripInternal(const WindowChromeConfig& cfg,
                                              const WindowChromeHost& host,
                                              WindowChromeState& state,
                                              WindowChromeActions& actions) {
        // Strip tier uses inline Flipside rather than a tall [Gear] popover
        state.configurator_open    = false;
        state._popup_is_open_imgui = false;

        if (state.flipside_open && IsEscapePressedCompat()) {
            state.flipside_open = false;
        }

        const ImGuiStyle& st  = ImGui::GetStyle();
        const float fh        = ImGui::GetFrameHeight();
        const float isp       = st.ItemInnerSpacing.x;
        const float sp        = st.ItemSpacing.x;
        const float pad_x     = st.FramePadding.x;
        const ImVec2 win_pos  = ImGui::GetWindowPos();

        // --- Back Face: Inline Single-Row Flipside Configurator ---
        if (state.flipside_open) {
            const ImVec2 row_start_screen = ImGui::GetCursorScreenPos();
            const float  avail_total_w    = (std::max)(1.0f, ImGui::GetContentRegionAvail().x);
            const ImVec4 win_bg           = st.Colors[ImGuiCol_WindowBg];
            const bool   is_light         = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
            const ImU32  flip_bg          = is_light ? IM_COL32(20, 45, 85, 22) : IM_COL32(140, 190, 255, 22);
            const ImU32  flip_bd          = is_light ? IM_COL32(20, 45, 85, 65) : IM_COL32(140, 190, 255, 65);

            // Subtle rounded backdrop framing the back-face inline strip
            if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
                const ImVec2 bmin(row_start_screen.x - 2.0f, row_start_screen.y - 1.0f);
                const ImVec2 bmax(row_start_screen.x + avail_total_w + 2.0f, row_start_screen.y + fh + 1.0f);
                dl->AddRectFilled(bmin, bmax, flip_bg, 3.0f);
                StrokeRect(dl, bmin, bmax, flip_bd, 3.0f, 1.0f);
            }

            auto placeInlineOrWrap = [&](float needed_w, float gap) {
                ImGui::SameLine(0.0f, gap);
                if (ImGui::GetContentRegionAvail().x < needed_w) {
                    ImGui::NewLine();
                }
            };

            // 1. [Done] back button (far left)
            const float done_w = ImGui::CalcTextSize("Done").x + pad_x * 2.0f + fh * 0.55f;
            if (ImGui::Button("  Done##wc_strip_done", ImVec2(done_w, fh))) {
                state.flipside_open = false;
            }
            const ImVec2 dmin = ImGui::GetItemRectMin();
            const ImVec2 dmax = ImGui::GetItemRectMax();
            if (ImGui::IsItemHovered()) {
                SetChromeCursor(state, ImGuiMouseCursor_Hand);
            }
            DrawWindowChromeGlyph(ImGui::GetWindowDrawList(),
                                  ImVec2(dmin.x + fh * 0.42f, (dmin.y + dmax.y) * 0.5f),
                                  (std::max)(8.0f, fh * 0.50f),
                                  ImGui::GetColorU32(ImGuiCol_Text),
                                  WindowChromeGlyph_Back);
            ShowChromeTooltip(ImGui::GetID("  Done##wc_strip_done"), ImGui::IsItemHovered(),
                              "Return to strip front face (Esc)");

            // 2. Compact Zoom: [-][100%][+][Reset][Fit]
            if (cfg.enable_zoom) {
                const float z_slider_w = (std::max)(fh * 2.2f, ImGui::CalcTextSize("200%").x + pad_x * 3.0f);
                const bool show_fit    = ShouldShowFitButton(cfg, host);
                const float fit_w      = show_fit ? (CalcFitButtonWidth(pad_x) + isp) : 0.0f;
                const float need_zoom  = fh * 3.0f + z_slider_w + isp * 3.0f + fit_w;
                placeInlineOrWrap(need_zoom, sp);

                PushButtonRepeatCompat(true);
                if (ImGui::Button("-##wc_strip_zdec", ImVec2(fh, fh))) {
                    if (state.viewport.StepZoom(-state.viewport.button_step)) {
                        actions.zoom_changed = true;
                        RecordZoomEdit(state, false);
                    }
                }
                if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_Hand);
                ShowChromeTooltip(ImGui::GetID("-##wc_strip_zdec"), ImGui::IsItemHovered(), "Zoom out");
                PopButtonRepeatCompat();

                ImGui::SameLine(0.0f, isp);
                float zoom_pct = state.viewport.zoom * 100.0f;
                const float min_pct = state.viewport.min_zoom * 100.0f;
                const float max_pct = state.viewport.max_zoom * 100.0f;
                ImGui::SetNextItemWidth(z_slider_w);
                bool z_edited = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                z_edited = ImGui::MouseWheelSlider("##wc_strip_zslider", &zoom_pct, min_pct, max_pct, "%.0f%%",
                                                   ImGuiSliderFlags_AlwaysClamp, state.viewport.wheel_step * 100.0f);
#else
                z_edited = ImGui::SliderFloat("##wc_strip_zslider", &zoom_pct, min_pct, max_pct, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
                if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeEW);
#endif
                if (ImGui::IsItemActive()) state.zoom_slider_dragging = true;
                if (z_edited) {
                    const float snapped = std::round((zoom_pct / 100.0f) * 200.0f) / 200.0f;
                    if (state.viewport.SetZoom(snapped)) {
                        actions.zoom_changed = true;
                        RecordZoomEdit(state, false);
                    }
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    state.zoom_slider_dragging = false;
                    if (std::fabs(state.viewport.zoom - state._committed_zoom) > 0.0005f) {
                        RecordZoomEdit(state, true);
                    }
                }
                ShowChromeTooltip(ImGui::GetID("##wc_strip_zslider"), ImGui::IsItemHovered(),
                                  "Drag or scroll mouse wheel to adjust zoom");

                ImGui::SameLine(0.0f, isp);
                PushButtonRepeatCompat(true);
                if (ImGui::Button("+##wc_strip_zinc", ImVec2(fh, fh))) {
                    if (state.viewport.StepZoom(state.viewport.button_step)) {
                        actions.zoom_changed = true;
                        RecordZoomEdit(state, false);
                    }
                }
                if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_Hand);
                ShowChromeTooltip(ImGui::GetID("+##wc_strip_zinc"), ImGui::IsItemHovered(), "Zoom in");
                PopButtonRepeatCompat();

                ImGui::SameLine(0.0f, isp);
                const bool at_def  = std::fabs(state.viewport.zoom - state.viewport.default_zoom) <= 0.0005f;
                const bool can_rst = at_def && (std::fabs(state.viewport.last_zoom - state.viewport.default_zoom) > 0.0005f);
                if (ChromeGlyphButton("##wc_strip_zrst", WindowChromeGlyph_Reset, state,
                                      can_rst ? "Restore previous zoom" : "Reset zoom to default",
                                      ImVec2(fh, fh), at_def && !can_rst))
                {
                    if (state.viewport.ToggleResetZoom()) {
                        actions.zoom_changed = true;
                        RecordZoomEdit(state, true);
                    }
                }

                if (show_fit) {
                    ImGui::SameLine(0.0f, isp);
                    if (DrawChromeFitButton("wc_strip_fit", host, state, pad_x, fh)) {
                        actions.fit_requested = true;
                    }
                }
            }

            // 3. Compact Theme combo
            if (cfg.enable_theme) {
                int theme_count = 0;
                const char* const* names = ResolveThemeNames(cfg, theme_count);
                if (theme_count > 0) {
                    if (state.theme_index < 0 || state.theme_index >= theme_count) state.theme_index = 0;
                    const float combo_w = ImGui::CalcTextSize("Paper Light").x + pad_x * 2.0f + fh;
                    placeInlineOrWrap(combo_w, sp);
                    ImGui::SetNextItemWidth(combo_w);
                    const int prev_t = state.theme_index;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                    if (ImGui::MouseWheelCombo("##wc_strip_theme", &state.theme_index, names, theme_count)) {
                        if (state.theme_index != prev_t) actions.theme_changed = true;
                    }
#else
                    if (ImGui::Combo("##wc_strip_theme", &state.theme_index, names, theme_count)) {
                        if (state.theme_index != prev_t) actions.theme_changed = true;
                    }
                    if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeNS);
#endif
                    ShowChromeTooltip(ImGui::GetID("##wc_strip_theme"), ImGui::IsItemHovered(),
                                      "Select color theme (scroll wheel or click)");
                }
            }

            // 4. Compact Glass + Opacity / Tint
            if (cfg.enable_glass || cfg.enable_opacity) {
                const float g_need = (cfg.enable_glass ? (fh * 2.0f + ImGui::CalcTextSize("Glass").x) : 0.0f) +
                                     (cfg.enable_opacity ? (fh * 3.8f) : 0.0f);
                placeInlineOrWrap(g_need, sp);

                if (cfg.enable_glass) {
                    const bool g_dis = !host.supports_transparency;
                    bool disp_g = g_dis ? false : state.glass_on;
                    BeginDisabledCompat(g_dis);
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                    const bool g_tog = ImGui::ToggleButton("Glass##wc_strip_glass", &disp_g);
#else
                    const bool g_tog = ImGui::Checkbox("Glass##wc_strip_glass", &disp_g);
                    if (!g_dis && ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_Hand);
#endif
                    EndDisabledCompat(g_dis);
                    if (!g_dis && g_tog) {
                        state.glass_on        = disp_g;
                        actions.glass_changed = true;
                    }
                    ShowChromeTooltip(ImGui::GetID("Glass##wc_strip_glass"),
                                      ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled),
                                      g_dis ? "Glass transparency unavailable in this window mode" : "Toggle translucent glass backdrop");
                    if (cfg.enable_opacity) ImGui::SameLine(0.0f, isp);
                }

                if (cfg.enable_opacity) {
                    const bool eff_g  = state.IsEffectiveGlass(host);
                    const char* s_id  = eff_g ? "##wc_strip_op" : "##wc_strip_sat";
                    float* vptr       = eff_g ? &state.glass_opacity : &state.opaque_saturation;
                    const float vmin  = eff_g ? cfg.glass_opacity_min : cfg.opaque_sat_min;
                    const float vmax  = eff_g ? cfg.glass_opacity_max : cfg.opaque_sat_max;
                    *vptr = ClampFloat(*vptr, vmin, vmax);

                    const float sw = (std::max)(fh * 2.5f, ImGui::CalcTextSize("100%").x + pad_x * 4.0f + fh * 0.5f);
                    ImGui::SetNextItemWidth(sw);
                    bool op_ed = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                    const float vdef  = eff_g ? cfg.glass_opacity_default : cfg.opaque_sat_default;
                    op_ed = ImGui::PercentSliderWithReset(s_id, vptr, vdef, vmin, vmax, "%.0f%%",
                                                          ImGuiSliderFlags_AlwaysClamp, cfg.opacity_wheel_step);
#else
                    float pct = (*vptr) * 100.0f;
                    if (ImGui::SliderFloat(s_id, &pct, vmin * 100.0f, vmax * 100.0f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
                        *vptr = ClampFloat(pct / 100.0f, vmin, vmax);
                        op_ed = true;
                    }
                    if (ImGui::IsItemHovered()) SetChromeCursor(state, ImGuiMouseCursor_ResizeEW);
#endif
                    if (op_ed) actions.opacity_changed = true;
                    ShowChromeTooltip(ImGui::GetID(s_id), ImGui::IsItemHovered(),
                                      eff_g ? "Adjust glass backdrop opacity" : "Adjust opaque backdrop color tint");
                }
            }

            // 5. Compact Dock toggle + prefs (2D in-sim dockable windows)
            if (ShouldShowDockControls(host)) {
                placeInlineOrWrap(fh * 8.5f, sp);
                DrawDockPrefsControls(cfg, host, state, actions, true);
            }

            // 6. Dynamic Cursor toggle
            if (cfg.enable_cursor_toggle) {
                placeInlineOrWrap(fh, sp);
                DrawWindowChromeCursorToggle(state, actions);
            }
            return;
        }

        // --- Front Face: Ultra-Compact Single-Row Micro Strip ---
        const float row_top_y       = ImGui::GetCursorScreenPos().y - win_pos.y;
        const float content_left_x  = ImGui::GetCursorScreenPos().x - win_pos.x;
        const float content_right_x = content_left_x + ImGui::GetContentRegionAvail().x;
        float drag_min_x            = content_left_x;
        bool  placed_left           = false;

        if (cfg.enable_close_button && host.is_self_decorated && !host.is_popped_out) {
            if (ChromeGlyphButton("##wc_strip_close", WindowChromeGlyph_Close, state, "Close window", ImVec2(fh, fh))) {
                actions.close_requested = true;
            }
            drag_min_x  = (ImGui::GetItemRectMax().x - win_pos.x) + isp;
            placed_left = true;
        }

        const bool has_flip_controls = cfg.enable_zoom || cfg.enable_theme || cfg.enable_glass ||
                                       cfg.enable_opacity || cfg.enable_cursor_toggle ||
                                       ShouldShowDockControls(host);
        if (has_flip_controls) {
            if (placed_left) ImGui::SameLine(0.0f, isp);
            if (ChromeGlyphButton("##wc_strip_flip", WindowChromeGlyph_Gear, state,
                                  "Flip strip to inline settings (Zoom, Theme, Glass)", ImVec2(fh, fh)))
            {
                if (!host.is_moving) {
                    state.flipside_open = true;
                }
            }
            drag_min_x  = (ImGui::GetItemRectMax().x - win_pos.x) + sp;
            placed_left = true;
        }

        const bool show_dock      = ShouldShowDockRow1Button(cfg, host);
        const bool show_popout    = cfg.enable_popout_button && !host.is_in_vr;
        const bool show_vr_follow = ShouldShowVrFollowRow1Button(cfg, host);
        float right_reserved_w = (host.top_right_inset > 0.0f) ? host.top_right_inset : 0.0f;
        if (show_vr_follow) {
            right_reserved_w += fh + (right_reserved_w > 0.0f ? sp : 0.0f);
        }
        if (show_popout) {
            right_reserved_w += fh + (show_vr_follow ? isp : (right_reserved_w > 0.0f ? sp : 0.0f));
        }
        if (show_dock) {
            right_reserved_w += fh + ((show_popout || show_vr_follow) ? isp : (right_reserved_w > 0.0f ? sp : 0.0f));
        }
        const float drag_max_x = (std::max)(drag_min_x, content_right_x - right_reserved_w - (right_reserved_w > 0.0f ? sp : 0.0f));

        // Compact drag grip track + optional short title
        if (cfg.show_drag_bar && host.is_self_decorated && !host.is_in_vr && !host.is_popped_out && (drag_max_x - drag_min_x) > 8.0f) {
            const ImVec2 strip_min(win_pos.x + drag_min_x, win_pos.y + row_top_y);
            const ImVec2 strip_max(win_pos.x + drag_max_x, win_pos.y + row_top_y + fh);
            const bool any_popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
            const bool drag_hovered   = !any_popup_open && !host.is_moving &&
                                        ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) &&
                                        ImGui::IsMouseHoveringRect(strip_min, strip_max);
            const ImVec4 win_bg = st.Colors[ImGuiCol_WindowBg];
            const bool is_light = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
            const ImU32 track_col = is_light
                ? ((drag_hovered || host.is_moving) ? IM_COL32(0, 0, 0, 26) : IM_COL32(0, 0, 0, 12))
                : ((drag_hovered || host.is_moving) ? IM_COL32(255, 255, 255, 18) : IM_COL32(255, 255, 255, 7));

            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(strip_min, strip_max, track_col, 3.0f);

            if (!cfg.title || cfg.title[0] == '\0') {
                const float strip_w = strip_max.x - strip_min.x;
                const float pill_half_w = (std::min)(28.0f, 0.35f * strip_w);
                const float cx = (strip_min.x + strip_max.x) * 0.5f;
                const float cy = (strip_min.y + strip_max.y) * 0.5f;
                const ImU32 pill_col = is_light
                    ? ((drag_hovered || host.is_moving) ? IM_COL32(0, 0, 0, 120) : IM_COL32(0, 0, 0, 55))
                    : ((drag_hovered || host.is_moving) ? IM_COL32(255, 255, 255, 120) : IM_COL32(255, 255, 255, 50));
                dl->AddRectFilled(ImVec2(cx - pill_half_w, cy - 1.75f),
                                  ImVec2(cx + pill_half_w, cy + 1.75f), pill_col, 2.0f);
            }
            if (drag_hovered || host.is_moving) {
                SetChromeCursor(state, ImGuiMouseCursor_ResizeAll);
            }
            ShowChromeTooltip(ImGui::GetID("##wc_strip_drag"), drag_hovered,
                              "Drag strip to reposition window");
        }

        if (cfg.title && cfg.title[0] != '\0' && (drag_max_x - drag_min_x) > fh) {
            if (placed_left) ImGui::SameLine(0.0f, sp);
            ScopedChrome1xFont mono_scope(ResolveMonoFont());
            ImGui::AlignTextToFramePadding();
            const ImVec2 tpos = ImGui::GetCursorScreenPos();
            const float max_title_w = (std::max)(0.0f, (win_pos.x + drag_max_x) - tpos.x);
            const ImVec2 tsz = ImGui::CalcTextSize(cfg.title);
            if (tsz.x <= max_title_w) {
                if (cfg.center_title) {
                    const float ideal_x     = (content_left_x + content_right_x - tsz.x) * 0.5f;
                    const float clamped_x   = ClampFloat(ideal_x, drag_min_x, drag_max_x - tsz.x);
                    const float cur_local_x = tpos.x - win_pos.x;
                    if (clamped_x > cur_local_x) {
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (clamped_x - cur_local_x));
                    }
                }
                ImGui::TextUnformatted(cfg.title);
            } else {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->PushClipRect(tpos, ImVec2(tpos.x + max_title_w, tpos.y + fh), true);
                dl->AddText(tpos, ImGui::GetColorU32(ImGuiCol_Text), cfg.title);
                dl->PopClipRect();
                ImGui::Dummy(ImVec2(max_title_w, fh));
            }
            placed_left = true;
        }

        if (show_dock || show_popout || show_vr_follow) {
            float right_x = content_right_x - ((host.top_right_inset > 0.0f) ? (host.top_right_inset + sp) : 0.0f);
            if (show_vr_follow) right_x -= fh;
            if (show_popout)    right_x -= (fh + (show_vr_follow ? isp : 0.0f));
            if (show_dock)      right_x -= (fh + ((show_popout || show_vr_follow) ? isp : 0.0f));
            if (placed_left) ImGui::SameLine(0.0f, 0.0f);
            const float cur_local_x = ImGui::GetCursorScreenPos().x - win_pos.x;
            if (right_x > cur_local_x) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (right_x - cur_local_x));
            }
            if (show_dock) {
                const bool is_edge_attached = host.is_docked || host.is_peek_expanded;
                if (ChromeGlyphButton("##wc_strip_dock",
                                      is_edge_attached ? WindowChromeGlyph_Undock : WindowChromeGlyph_Dock,
                                      state,
                                      is_edge_attached ? "Undock window back to floating" : "Dock window to nearest monitor edge",
                                      ImVec2(fh, fh)))
                {
                    actions.dock_toggled = true;
                    actions.want_dock    = !is_edge_attached;
                }
                if (show_popout || show_vr_follow) ImGui::SameLine(0.0f, isp);
            }
            if (show_popout) {
                const WindowChromeGlyph pop_glyph = host.is_popped_out ? WindowChromeGlyph_PopIn : WindowChromeGlyph_PopOut;
                const char* pop_tip = host.is_popped_out ? "Pop window back into simulator" : "Pop out to native OS window";
                if (ChromeGlyphButton("##wc_strip_popout", pop_glyph, state, pop_tip, ImVec2(fh, fh))) {
                    actions.popout_toggled = true;
                    actions.want_popout    = !host.is_popped_out;
                }
                if (show_vr_follow) ImGui::SameLine(0.0f, isp);
            }
            if (show_vr_follow) {
                if (ChromeVrFollowButton("##wc_strip_vr_follow", host.vr_follow_on_teleport, state, ImVec2(fh, fh))) {
                    actions.vr_follow_toggled = true;
                    actions.want_vr_follow    = !host.vr_follow_on_teleport;
                }
            }
            placed_left = true;
        }

        if (!placed_left) {
            ImGui::Dummy(ImVec2(0.0f, fh));
        }

        const float row_bot_y = ImGui::GetCursorScreenPos().y - win_pos.y;
        if (host.is_self_decorated && !host.is_in_vr && !host.is_popped_out && drag_max_x > drag_min_x) {
            actions.drag_rect_min = ImVec2(drag_min_x, row_top_y);
            actions.drag_rect_max = ImVec2(drag_max_x, (std::max)(row_top_y + fh, row_bot_y));
        }
    }

} // namespace WindowChromeDetail

// ============================================================================
// 6c. Pure-ImGui Edge-Docking Tab Widget (DrawWindowDockTab)
// ============================================================================

/** Renders a collapsed monitor-edge docking tab pill (AlwaysShowTab) or a
 *  zero-vertex transparent sensor strip (AutoHideUntilHover).
 *  Emits out_actions.dock_toggled = true, out_actions.want_dock = false on click. */
inline void DrawWindowDockTab(const WindowChromeConfig& cfg,
                              const WindowChromeHost& host,
                              const WindowChromeState& state,
                              WindowChromeActions& out_actions) {
    WindowChromeDetail::ScopedChrome1xFont font_scope;

    out_actions.new_dock_visibility  = host.dock_visibility;
    out_actions.new_dock_expand_mode = host.dock_expand_mode;

    const ImVec2 win_pos  = ImGui::GetWindowPos();
    const ImVec2 win_size = ImGui::GetWindowSize();
    const ImVec2 win_max(win_pos.x + win_size.x, win_pos.y + win_size.y);

    const char* scope_id = (cfg.id_prefix && cfg.id_prefix[0] != '\0') ? cfg.id_prefix : "##imgee_wc";
    ImGui::PushID(scope_id);

    ImGui::SetCursorScreenPos(win_pos);
    const bool clicked = ImGui::InvisibleButton("##wc_dock_tab_hit",
                                                ImVec2((std::max)(1.0f, win_size.x), (std::max)(1.0f, win_size.y)));
    const bool hovered = ImGui::IsItemHovered();
    const bool active  = ImGui::IsItemActive();

    if (clicked) {
        out_actions.dock_toggled = true;
        out_actions.want_dock    = false;
    }

    // AutoHideUntilHover (dock_visibility == 1): emit strictly 0 visible geometry (transparent sensor strip)
    if (host.dock_visibility == 1) {
        out_actions.measured_chrome_h = win_size.y;
        ImGui::PopID();
        return;
    }

    if (hovered) {
        WindowChromeDetail::SetChromeCursor(state, ImGuiMouseCursor_Hand);
    }

    // AlwaysShowTab (dock_visibility == 0): sleek edge-hugged pill with inward-only rounded corners
    WindowChromeDetail::ChromeRoundCorners round_corners = WindowChromeDetail::ChromeRound_All;
    if (host.dock_edge == 1)      round_corners = WindowChromeDetail::ChromeRound_Right;  // Left edge -> round right
    else if (host.dock_edge == 2) round_corners = WindowChromeDetail::ChromeRound_Left;   // Right edge -> round left
    else if (host.dock_edge == 3) round_corners = WindowChromeDetail::ChromeRound_Bottom; // Top edge -> round bottom
    else if (host.dock_edge == 4) round_corners = WindowChromeDetail::ChromeRound_Top;    // Bottom edge -> round top

    const ImGuiStyle& st = ImGui::GetStyle();
    const float rounding = (std::min)(8.0f, (std::min)(win_size.x, win_size.y) * 0.35f);
    ImDrawList* dl       = ImGui::GetWindowDrawList();

    if (dl && win_size.x >= 2.0f && win_size.y >= 2.0f) {
        const ImVec4& base_bg  = st.Colors[ImGuiCol_WindowBg];
        const float   lum      = 0.2126f * base_bg.x + 0.7152f * base_bg.y + 0.0722f * base_bg.z;
        const bool    is_light = (lum >= 0.50f);

        // Luminance-aware Glass/Opaque pill backdrop
        if (!state.IsEffectiveGlass(host)) {
            const ImVec4 neutral = GetWindowChromeBackdropColor();
            WindowChromeDetail::FillRectCornersCompat(dl, win_pos, win_max,
                                                      ImGui::ColorConvertFloat4ToU32(neutral), rounding, round_corners);
            const float sat = WindowChromeDetail::ClampFloat(state.opaque_saturation, 0.0f, 1.0f);
            if (sat > 0.001f) {
                ImVec4 tinted = base_bg;
                tinted.w = sat;
                WindowChromeDetail::FillRectCornersCompat(dl, win_pos, win_max,
                                                          ImGui::ColorConvertFloat4ToU32(tinted), rounding, round_corners);
            }
        } else {
            ImVec4 glass_col = base_bg;
            glass_col.w = WindowChromeDetail::ClampFloat(state.glass_opacity, 0.58f, 1.0f);
            WindowChromeDetail::FillRectCornersCompat(dl, win_pos, win_max,
                                                      ImGui::ColorConvertFloat4ToU32(glass_col), rounding, round_corners);
        }

        // Tactile hover / active highlight overlay
        if (hovered || active) {
            const ImU32 hl = is_light
                ? (active ? IM_COL32(0, 0, 0, 38) : IM_COL32(0, 0, 0, 20))
                : (active ? IM_COL32(255, 255, 255, 38) : IM_COL32(255, 255, 255, 20));
            WindowChromeDetail::FillRectCornersCompat(dl, win_pos, win_max, hl, rounding, round_corners);
        }

        // Edge-bezel accent bar hugging the docked monitor border
        ImVec4 accent = st.Colors[ImGuiCol_CheckMark];
        accent.w = hovered ? 0.95f : 0.72f;
        const ImU32 accent_u32 = ImGui::ColorConvertFloat4ToU32(accent);
        const float stripe = 2.5f;
        if (host.dock_edge == 1) {
            dl->AddRectFilled(win_pos, ImVec2(win_pos.x + stripe, win_max.y), accent_u32);
        } else if (host.dock_edge == 2) {
            dl->AddRectFilled(ImVec2(win_max.x - stripe, win_pos.y), win_max, accent_u32);
        } else if (host.dock_edge == 3) {
            dl->AddRectFilled(win_pos, ImVec2(win_max.x, win_pos.y + stripe), accent_u32);
        } else if (host.dock_edge == 4) {
            dl->AddRectFilled(ImVec2(win_pos.x, win_max.y - stripe), win_max, accent_u32);
        }

        // Inward-only rounded border
        ImVec4 bd_col = st.Colors[ImGuiCol_Border];
        bd_col.w = hovered ? (std::min)(1.0f, bd_col.w + 0.30f) : (std::max)(0.45f, bd_col.w);
        WindowChromeDetail::StrokeRectCornersCompat(dl, win_pos, win_max,
                                                    ImGui::ColorConvertFloat4ToU32(bd_col), rounding, 1.0f, round_corners);

        // Directional inward chevron helper
        const ImU32 fg_u32 = ImGui::GetColorU32(ImGuiCol_Text);
        auto drawInwardChevron = [&](const ImVec2& c, float sz) {
            const float hr = sz * 0.36f;
            const float sw = (std::max)(1.3f, sz * 0.13f);
            ImVec2 pts[3];
            if (host.dock_edge == 2) { // Right edge -> point left '<'
                pts[0] = ImVec2(c.x + hr * 0.65f, c.y - hr);
                pts[1] = ImVec2(c.x - hr * 0.65f, c.y);
                pts[2] = ImVec2(c.x + hr * 0.65f, c.y + hr);
            } else if (host.dock_edge == 3) { // Top edge -> point down 'v'
                pts[0] = ImVec2(c.x - hr, c.y - hr * 0.55f);
                pts[1] = ImVec2(c.x,      c.y + hr * 0.65f);
                pts[2] = ImVec2(c.x + hr, c.y - hr * 0.55f);
            } else if (host.dock_edge == 4) { // Bottom edge -> point up '^'
                pts[0] = ImVec2(c.x - hr, c.y + hr * 0.55f);
                pts[1] = ImVec2(c.x,      c.y - hr * 0.65f);
                pts[2] = ImVec2(c.x + hr, c.y + hr * 0.55f);
            } else { // Left edge (1) or default -> point right '>'
                pts[0] = ImVec2(c.x - hr * 0.65f, c.y - hr);
                pts[1] = ImVec2(c.x + hr * 0.65f, c.y);
                pts[2] = ImVec2(c.x - hr * 0.65f, c.y + hr);
            }
            WindowChromeDetail::StrokePoints(dl, pts, 3, fg_u32, sw);
        };

        const char* tab_lbl  = (cfg.dock_tab_label && cfg.dock_tab_label[0] != '\0') ? cfg.dock_tab_label : cfg.title;
        const bool  has_lbl  = (tab_lbl && tab_lbl[0] != '\0');
        const bool  has_icon = (cfg.dock_tab_icon && cfg.dock_tab_icon[0] != '\0');
        const float font_sz  = ImGui::GetFontSize();
        const float glyph_sz = WindowChromeDetail::ClampFloat((std::min)(win_size.x, win_size.y) * 0.52f, 10.0f, (std::max)(14.0f, font_sz));
        const bool  is_horiz = (win_size.x >= win_size.y);

        auto tryDrawNamedIcon = [&](const ImVec2& pos_tl, float sz) -> bool {
            if (!has_icon) return false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            return ImGui::DrawIconUnified(dl, pos_tl, sz, fg_u32, cfg.dock_tab_icon);
#else
            (void)pos_tl; (void)sz;
            return false;
#endif
        };

        const ImVec2 inner_min(win_pos.x + 4.0f, win_pos.y + 3.0f);
        const ImVec2 inner_max(win_max.x - 4.0f, win_max.y - 3.0f);
        dl->PushClipRect(inner_min, inner_max, true);

        if (is_horiz) {
            // Horizontal pill (Top / Bottom edge or wide preview): [chevron] [optional icon] [label]
            const float gap = 5.0f;
            const ImVec2 lsz = has_lbl ? ImGui::CalcTextSize(tab_lbl) : ImVec2(0.0f, 0.0f);
            float total_w = glyph_sz;
            bool icon_resolvable = false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            icon_resolvable = has_icon && ImGui::IsResolvableIcon(cfg.dock_tab_icon);
#endif
            if (icon_resolvable) total_w += gap + glyph_sz;
            const bool show_lbl = has_lbl && (win_size.x >= total_w + 20.0f);
            if (show_lbl) total_w += gap + (std::min)(lsz.x, (std::max)(0.0f, win_size.x - total_w - 14.0f));

            float cx = win_pos.x + (std::max)(6.0f, (win_size.x - total_w) * 0.5f);
            const float mid_y = (win_pos.y + win_max.y) * 0.5f;

            drawInwardChevron(ImVec2(cx + glyph_sz * 0.5f, mid_y), glyph_sz);
            cx += glyph_sz;

            if (icon_resolvable) {
                cx += gap;
                tryDrawNamedIcon(ImVec2(std::floor(cx), std::floor(mid_y - glyph_sz * 0.5f)), glyph_sz);
                cx += glyph_sz;
            }
            if (show_lbl) {
                cx += gap;
                dl->AddText(ImVec2(std::floor(cx), std::floor(mid_y - lsz.y * 0.5f)), fg_u32, tab_lbl);
            }
        } else {
            // Vertical pill (Left / Right edge): stacked [optional icon] + [inward chevron]
            const float mid_x = (win_pos.x + win_max.x) * 0.5f;
            const float mid_y = (win_pos.y + win_max.y) * 0.5f;
            bool icon_resolvable = false;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
            icon_resolvable = has_icon && ImGui::IsResolvableIcon(cfg.dock_tab_icon);
#endif
            if (icon_resolvable && win_size.y >= glyph_sz * 2.0f + 12.0f) {
                const float stack_gap = 6.0f;
                const float y_icon = std::floor(mid_y - glyph_sz - stack_gap * 0.5f);
                const float y_chev = std::floor(mid_y + glyph_sz * 0.5f + stack_gap * 0.5f);
                tryDrawNamedIcon(ImVec2(std::floor(mid_x - glyph_sz * 0.5f), y_icon), glyph_sz);
                drawInwardChevron(ImVec2(mid_x, y_chev), glyph_sz);
            } else {
                drawInwardChevron(ImVec2(mid_x, mid_y), glyph_sz);
            }
        }
        dl->PopClipRect();
    }

    // Contextual delayed TimedTooltip hint (never stock SetTooltip)
    char tip_buf[160];
    const char* name_str = (cfg.dock_tab_label && cfg.dock_tab_label[0] != '\0')
        ? cfg.dock_tab_label
        : ((cfg.title && cfg.title[0] != '\0') ? cfg.title : "Docked Window");
    const char* mode_hint = (host.dock_expand_mode == 0)
        ? "Click to restore floating window"
        : ((host.dock_expand_mode == 1) ? "Click to open edge drawer" : "Hover or click to peek edge drawer");
    std::snprintf(tip_buf, sizeof(tip_buf), "%s -- %s", name_str, mode_hint);
    WindowChromeDetail::ShowChromeTooltip(ImGui::GetID("##wc_dock_tab_hit"), hovered, tip_buf);

    out_actions.measured_chrome_h = win_size.y;
    ImGui::PopID();
}

// ============================================================================
// 7. Standard 1-Call Wrapper: DrawWindowChromeBar(cfg, host, state)
// ============================================================================

inline WindowChromeActions DrawWindowChromeBar(const WindowChromeConfig& cfg,
                                               const WindowChromeHost& host,
                                               WindowChromeState& state) {
    WindowChromeActions actions;
    actions.new_dock_visibility  = host.dock_visibility;
    actions.new_dock_expand_mode = host.dock_expand_mode;
    WindowChromeDetail::ScopedChrome1xFont font_scope;
    WindowChromeDetail::SyncViewportBounds(cfg, state);

    // Mandatory popup/drag hygiene: capture prior dragging state and reset to false every frame
    // so an auto-closed popup or interrupted drag can never strand zoom_slider_dragging = true.
    const bool was_dragging = state.zoom_slider_dragging;
    state.zoom_slider_dragging = false;

    const ImVec2 win_pos = ImGui::GetWindowPos();
    const char* scope_id = (cfg.id_prefix && cfg.id_prefix[0] != '\0') ? cfg.id_prefix : "##imgee_wc";
    ImGui::PushID(scope_id);

    // Level-3 Micro Strip tier (front face + inline back-face Flipside)
    if (cfg.tier == WindowChromeTier::Strip) {
        WindowChromeDetail::DrawWindowChromeStripInternal(cfg, host, state, actions);

        if (was_dragging && !state.zoom_slider_dragging && state._zoom_dirty) {
            state._zoom_commit_immediate = true;
        }
        WindowChromeDetail::FlushZoomCommit(cfg, host, state, actions);

        if (cfg.show_separator) {
            ImGui::Separator();
        }
        actions.measured_chrome_h = (std::max)(0.0f, ImGui::GetCursorScreenPos().y - win_pos.y);
        ImGui::PopID();
        return actions;
    }

    // Snapshot whether popup was actively open at start of frame (before Row-1 [Gear] click runs)
    state._popup_was_open    = state._popup_is_open_imgui;
    state._nested_popup_open = false;

    const bool has_row1 = cfg.enable_row1 && host.is_self_decorated && !host.is_popped_out;
    const float pre_left_w = (!has_row1)
        ? (std::max)(0.0f, ImGui::GetCursorPosX() - ImGui::GetStyle().WindowPadding.x)
        : 0.0f;

    // Decide binary collapsed vs. full inline Row-2 mode (with ~16px deadband hysteresis)
    const bool is_overlay_drawer = WindowChromeDetail::IsPanelOverlayDrawerMode(cfg);
    bool is_collapsed = (cfg.tier == WindowChromeTier::Widget) || is_overlay_drawer;
    if (cfg.tier == WindowChromeTier::Panel && !is_overlay_drawer &&
        cfg.width_policy == WindowChromeWidthPolicy::AdaptiveCollapse) {
        const float min_w   = CalcChromeMinWidth(cfg, &host, pre_left_w);
        state._last_min_width = min_w;
        const float avail_w = ImGui::GetContentRegionAvail().x + pre_left_w;
        const float hyst    = (cfg.collapse_hysteresis_px >= 0.0f) ? cfg.collapse_hysteresis_px : 16.0f;
        if (!state._was_collapsed_init) {
            state._collapsed_to_popover = (avail_w < min_w);
            state._was_collapsed_init   = true;
        } else if (!state._collapsed_to_popover) {
            if (avail_w < min_w) {
                state._collapsed_to_popover = true;
            }
        } else {
            if (avail_w >= min_w + hyst) {
                state._collapsed_to_popover = false;
            }
        }
        is_collapsed = state._collapsed_to_popover;
    } else if (cfg.tier == WindowChromeTier::Panel && !is_overlay_drawer) {
        state._collapsed_to_popover = false;
        state._was_collapsed_init   = true;
    } else if (is_overlay_drawer) {
        state._collapsed_to_popover = true;
        state._was_collapsed_init   = true;
    }
    actions.is_collapsed = is_collapsed;

    const bool need_gear_button = is_collapsed && WindowChromeDetail::HasChromeSettingsControls(cfg, &host);

    // 1. Row 1 (Drag bar + [X] + optional [Gear] + title + optional [Pop-Out/Pop-In])
    if (has_row1) {
        DrawWindowChromeRow1(cfg, host, state, actions, need_gear_button);
    } else if (need_gear_button) {
        // Popped-out / OS-decorated Widget or OverlayDrawer/collapsed Panel:
        // Mirror 2D in-sim Row 1 cleanly -- [X] + [Gear] on the far left, [Pop-In] flush on the far right,
        // plus ephemeral Row-1 HUD readout pill in the open center/right span.
        const ImGuiStyle& st        = ImGui::GetStyle();
        const float fh              = ImGui::GetFrameHeight();
        const float isp             = st.ItemInnerSpacing.x;
        const float sp              = st.ItemSpacing.x;
        const float row_top_y       = ImGui::GetCursorScreenPos().y - win_pos.y;
        const float content_left_x  = ImGui::GetCursorScreenPos().x - win_pos.x;
        const float content_right_x = content_left_x + ImGui::GetContentRegionAvail().x;

        if (cfg.enable_close_button) {
            if (WindowChromeDetail::ChromeGlyphButton(
                    "##wc_standalone_close", WindowChromeGlyph_Close, state, "Close window", ImVec2(fh, fh)))
            {
                actions.close_requested = true;
            }
            ImGui::SameLine(0.0f, isp);
        }
        (void)WindowChromeDetail::ChromeGearButton("##wc_standalone_gear", host, state, ImVec2(fh, fh));
        const float hud_min_x = (state._gear_btn_max.x - win_pos.x) + sp;

        const bool show_standalone_popin = host.is_popped_out && cfg.enable_popout_button && !host.is_in_vr;
        float right_reserved_w = (host.top_right_inset > 0.0f) ? (host.top_right_inset + sp) : 0.0f;
        if (show_standalone_popin) {
            const float popin_x = content_right_x - right_reserved_w - fh;
            ImGui::SameLine(0.0f, 0.0f);
            const float cur_local_x = ImGui::GetCursorScreenPos().x - win_pos.x;
            if (popin_x > cur_local_x) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (popin_x - cur_local_x));
            }
            if (WindowChromeDetail::ChromeGlyphButton(
                    "##wc_standalone_popin", WindowChromeGlyph_PopIn, state,
                    "Pop window back into simulator", ImVec2(fh, fh)))
            {
                actions.popout_toggled = true;
                actions.want_popout    = false;
            }
            right_reserved_w += fh + sp;
        }

        const float hud_max_x = (std::max)(hud_min_x, content_right_x - right_reserved_w);
        WindowChromeDetail::DrawRow1HudPill(state, win_pos, row_top_y, fh, hud_min_x, hud_max_x);
    }

    // 2. Level-1 Full Row 2 (InlineAlways): Left group (Zoom + [Fit]) pinned left; Right group
    //    (Theme + Glass/Opacity/Tint + Cursor + popped-out [Pop-In]) right-justified
    //    flush to the content right edge without ever overlapping the left group.
    if (!is_collapsed && cfg.tier == WindowChromeTier::Panel) {
        const ImGuiStyle& st  = ImGui::GetStyle();
        const float sp        = st.ItemSpacing.x;
        const float group_gap = WindowChromeDetail::CalcRow2GroupGap(sp);
        const float content_right_x = (ImGui::GetCursorScreenPos().x - win_pos.x) + ImGui::GetContentRegionAvail().x;
        const float right_inset = (host.top_right_inset > 0.0f) ? (host.top_right_inset + sp) : 0.0f;

        bool has_left = false;
        // Left group: Top-Left Zoom suite + optional [Fit] (0.0px drift against TopLeft anchor)
        if (cfg.enable_zoom) {
            DrawWindowChromeZoomSuite(cfg, host, state, actions, false);
            has_left = true;
        }

        const bool show_popin = host.is_popped_out && cfg.enable_popout_button && !host.is_in_vr;
        const bool has_right = cfg.enable_theme || cfg.enable_glass || cfg.enable_opacity ||
                               cfg.enable_cursor_toggle || show_popin;
        if (has_right) {
            const int eff_glass_flag = state.IsEffectiveGlass(host) ? 1 : 0;
            const float right_group_w = WindowChromeDetail::CalcRow2RightGroupWidth(cfg, &host, eff_glass_flag, false);

            if (has_left) {
                ImGui::SameLine(0.0f, group_gap);
            }
            const float min_right_x    = ImGui::GetCursorScreenPos().x - win_pos.x;
            const float target_right_x = content_right_x - right_inset - right_group_w;
            if (target_right_x > min_right_x) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (target_right_x - min_right_x));
            }

            bool placed_right = false;
            if (cfg.enable_theme) {
                DrawWindowChromeThemePicker(cfg, state, actions, 0.0f);
                placed_right = true;
            }

            if (cfg.enable_glass || cfg.enable_opacity) {
                if (placed_right) ImGui::SameLine(0.0f, group_gap);
                DrawWindowChromeAppearanceSuite(cfg, host, state, actions, false);
                placed_right = true;
            }

            if (cfg.enable_cursor_toggle) {
                if (placed_right) ImGui::SameLine(0.0f, group_gap);
                DrawWindowChromeCursorToggle(state, actions);
                placed_right = true;
            }

            if (show_popin) {
                const float fh = ImGui::GetFrameHeight();
                if (placed_right) ImGui::SameLine(0.0f, cfg.enable_cursor_toggle ? sp : group_gap);
                if (WindowChromeDetail::ChromeGlyphButton(
                        "##wc_row2_popin", WindowChromeGlyph_PopIn, state,
                        "Pop window back into simulator", ImVec2(fh, fh)))
                {
                    actions.popout_toggled = true;
                    actions.want_popout    = false;
                }
            }
        }

        // If previously collapsed popover was open and we expanded back to Full Row 2, close it cleanly
        if (state.configurator_open || state._popup_is_open_imgui) {
            state.configurator_open    = false;
            state._popup_is_open_imgui = false;
        }
    }

    // 3. Level-2 [Gear] Overlay Drawer (Panel OverlayDrawer) or Configurator Popover (Widget / AdaptiveCollapse)
    if (need_gear_button) {
        if (is_overlay_drawer) {
            WindowChromeDetail::DrawWindowChromeOverlayDrawer(cfg, host, state, actions);
        } else {
            DrawWindowChromeConfiguratorPopup(cfg, host, state, actions);
        }
    }

    // If a slider drag was interrupted (e.g. popup closed mid-drag), commit any pending zoom delta cleanly
    if (was_dragging && !state.zoom_slider_dragging && state._zoom_dirty) {
        state._zoom_commit_immediate = true;
    }

    // Flush immediate or debounced zoom commit
    WindowChromeDetail::FlushZoomCommit(cfg, host, state, actions);

    // Optional bottom separator delimiting fixed-1.0x chrome from zoomed body content
    if (cfg.show_separator) {
        ImGui::Separator();
    }

    actions.measured_chrome_h = (std::max)(0.0f, ImGui::GetCursorScreenPos().y - win_pos.y);

    ImGui::PopID();
    return actions;
}

// ============================================================================
// 8. Canonical Theme Name Helpers & Zero-Alloc WindowChromeState Serializer
// ============================================================================

inline const char* WindowChromeThemeName(int theme_index) {
    switch (theme_index) {
        case WindowChromeTheme_Charcoal: return "Charcoal";
        case WindowChromeTheme_Rusty:    return "Rusty";
        case WindowChromeTheme_Dark:     return "Dark";
        case WindowChromeTheme_Classic:  return "Classic";
        case WindowChromeTheme_Light:    return "Light";
        default:                         return "Charcoal";
    }
}

inline int WindowChromeThemeFromName(const char* name, int fallback = WindowChromeTheme_Charcoal) {
    if (!name || !name[0]) return fallback;
    if (std::strcmp(name, "Charcoal")      == 0) return WindowChromeTheme_Charcoal;
    if (std::strcmp(name, "Rusty")         == 0) return WindowChromeTheme_Rusty;
    if (std::strcmp(name, "Dark")          == 0 || std::strcmp(name, "ImGui Dark") == 0) return WindowChromeTheme_Dark;
    if (std::strcmp(name, "Classic")       == 0 || std::strcmp(name, "ImGui Classic") == 0) return WindowChromeTheme_Classic;
    if (std::strcmp(name, "Light")         == 0 || std::strcmp(name, "Paper Light") == 0 || std::strcmp(name, "ImGui Light") == 0) return WindowChromeTheme_Light;
    return fallback;
}

/** Serializes WindowChromeState into a single newline-free, space-free ASCII line:
 *  `theme=<Name>;glass=<0|1>;alpha=<%.2f>;sat=<%.2f>;cur=<0|1>;zoom=<%.2f>`.
 *  Zero heap allocations; always NUL-terminates when out_cap > 0 and returns
 *  the number of bytes written (excluding the trailing NUL). */
inline size_t SerializeWindowChromeState(const WindowChromeState& state, char* out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return 0;
    const float alpha = WindowChromeDetail::ClampFloat(state.glass_opacity, 0.0f, 1.0f);
    const float sat   = WindowChromeDetail::ClampFloat(state.opaque_saturation, 0.0f, 1.0f);
    const float zoom  = WindowChromeDetail::ClampFloat(state.GetZoom(), 0.25f, 4.0f);
    const int n = std::snprintf(
        out_buf, out_cap,
        "theme=%s;glass=%d;alpha=%.2f;sat=%.2f;cur=%d;zoom=%.2f",
        WindowChromeThemeName(state.theme_index),
        state.glass_on ? 1 : 0,
        static_cast<double>(alpha),
        static_cast<double>(sat),
        state.dynamic_cursors ? 1 : 0,
        static_cast<double>(zoom));
    if (n < 0) {
        out_buf[0] = '\0';
        return 0;
    }
    const size_t written = (static_cast<size_t>(n) < out_cap) ? static_cast<size_t>(n) : (out_cap - 1);
    out_buf[written] = '\0';
    return written;
}

/** Parses WindowChromeState keys (`theme`, `glass`, `alpha`, `sat`, `cur`, `zoom`)
 *  from a semicolon-delimited ASCII persistence string while silently ignoring
 *  any unknown or host-owned keys (e.g. `v=`, `geom=`, `base=`, `anc=`, `dock=`).
 *  Zero heap allocations. Returns true if at least one recognized key parsed. */
inline bool DeserializeWindowChromeState(const char* str, WindowChromeState& state) {
    if (!str || !str[0]) return false;
    bool parsed_any = false;
    const char* p = str;
    while (*p) {
        while (*p == ';' || *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        const char* tok_start = p;
        while (*p && *p != ';' && *p != '\r' && *p != '\n') ++p;
        const char* tok_end = p;
        while (tok_end > tok_start && (tok_end[-1] == ' ' || tok_end[-1] == '\t')) --tok_end;

        const char* eq = tok_start;
        while (eq < tok_end && *eq != '=') ++eq;
        if (eq == tok_end || eq == tok_start) continue;

        const size_t key_len = static_cast<size_t>(eq - tok_start);
        const char*  val     = eq + 1;
        const size_t val_len = static_cast<size_t>(tok_end - val);
        if (val_len == 0 || val_len >= 64) continue;

        char vbuf[64];
        std::memcpy(vbuf, val, val_len);
        vbuf[val_len] = '\0';

        if (key_len == 5 && std::strncmp(tok_start, "theme", 5) == 0) {
            const int parsed_theme = WindowChromeThemeFromName(vbuf, -1);
            if (parsed_theme >= 0) {
                state.theme_index = parsed_theme;
                parsed_any = true;
            }
        } else if (key_len == 5 && std::strncmp(tok_start, "glass", 5) == 0) {
            int g = 1;
            if (WindowChromeDetail::ParseIntStrict(vbuf, g)) {
                state.glass_on = (g != 0);
                parsed_any = true;
            }
        } else if (key_len == 5 && std::strncmp(tok_start, "alpha", 5) == 0) {
            float a = 0.95f;
            if (WindowChromeDetail::ParseFloatStrict(vbuf, a) && a >= 0.0f && a <= 1.0f) {
                state.glass_opacity = a;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "sat", 3) == 0) {
            float s = 1.00f;
            if (WindowChromeDetail::ParseFloatStrict(vbuf, s) && s >= 0.0f && s <= 1.0f) {
                state.opaque_saturation = s;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "cur", 3) == 0) {
            int c = 1;
            if (WindowChromeDetail::ParseIntStrict(vbuf, c)) {
                state.dynamic_cursors = (c != 0);
                parsed_any = true;
            }
        } else if (key_len == 4 && std::strncmp(tok_start, "zoom", 4) == 0) {
            float z = 1.00f;
            if (WindowChromeDetail::ParseFloatStrict(vbuf, z) && z >= 0.25f && z <= 4.0f) {
                state.SetZoom(z);
                parsed_any = true;
            }
        }
    }
    return parsed_any;
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_WINDOW_CHROME_H
#endif // !IMGEE_DISABLE_WINDOW_CHROME
