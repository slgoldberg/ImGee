// ============================================================================
// ImGee Extension: Interactive Toast / "Growl" Alert Manager (imgui_toast.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone, domain-neutral Layer-2 interactive notification ("Growl") engine
// supporting priority gating, wall-clock TTL, hover-to-pause timers, explicit
// [X] Dismiss vs. Body Consume action dispatch, opaque-backdrop readability,
// optional MarkdownExt / StyledText rich bodies, and shrink-wrap / hit-rect
// reporting for Layer-3 hosts (such as ImgWindow's contrib/ImgToastWindow.h)
// or embedded ImGui panels and WebAssembly demos.
//
// Core Design Guarantees:
//   - Per-instance ImGui::ToastManager (zero global singletons; multiple
//     plugins or subsystems stay 100% isolated).
//   - Wall-clock time only (caller-supplied now_sec >= 0, or ImGui::GetTime()
//     when now_sec < 0), ensuring consistent timing across any frame rate.
//   - Priority gating: incoming lower-priority requests are dropped (returns 0)
//     while a higher-priority non-fading alert is active; matching dedupe_key
//     refreshes an existing alert in place.
//   - Explicit Dismiss vs. Consume: left-side [X] invokes Dismiss() (never
//     fires on_click); clicking the body invokes Consume() (defers on_click
//     until AFTER popping all ImGui style/font/ID scopes, then clears cleanly).
//   - Zero XPLM / ImgWindow / imgui_internal.h dependencies -- compiles
//     standalone against pure upstream Dear ImGui (v1.84.2 through v1.92+).
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_TOAST
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_TOAST) && \
    !defined(CONTRIB_DISABLE_TOAST) && \
    !defined(IMGUI_DISABLE_TOAST)

#ifndef IMGUI_TOAST_H
#define IMGUI_TOAST_H
#define IMGEE_TOAST_DRAG_HANDLE_DEFINED        1
#define IMGEE_TOAST_SERIALIZE_DEFINED          1
#define IMGEE_TOAST_HOVERLESS_CALLBACK_DEFINED 1
#define IMGEE_TOAST_CONFIG_BUTTON_DEFINED      1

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

// Pull in ImGee font roles when available (respecting IMGEE_DISABLE_TYPOGRAPHY)
#if !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_CONTRIB_DISABLE_TYPOGRAPHY) && !defined(IMGUI_DISABLE_TYPOGRAPHY)
#if defined(__has_include)
    #if __has_include("../Typography/imgui_font_roles.h")
        #include "../Typography/imgui_font_roles.h"
    #endif
#else
    #include "../Typography/imgui_font_roles.h"
#endif
#endif

// Pull in unified ImGee icon resolution when available (respecting IMGEE_DISABLE_WIDGETS / IMGEE_DISABLE_ICONS)
#if !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_ICONS) && !defined(IMGUI_DISABLE_ICONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_ICONS)
#if defined(__has_include)
    #if __has_include("../../widgets/imgui_icons.h")
        #include "../../widgets/imgui_icons.h"
    #endif
#else
    #include "../../widgets/imgui_icons.h"
#endif
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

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
// 1. Public Enums, Request & Configuration Structs
// ============================================================================

enum class ToastSeverity : int {
    Info = 0,
    Success,
    Warning,
    Error
};

struct ToastRequest {
    std::string           title;                       // Optional bold header (body-only allowed)
    std::string           body;                        // Plain wrapped text or MarkdownExt/StyledText
    ToastSeverity         severity       = ToastSeverity::Info;
    int                   priority       = 0;          // Higher wins; lower dropped while higher active
    float                 duration_sec   = 5.0f;       // Wall-clock TTL (<= 0.0f = sticky until dismissed/consumed)
    bool                  pause_on_hover = true;       // Freeze TTL countdown while pointer hovers toast
    bool                  use_markdown   = false;      // true = MarkdownExt/StyledText when available
    std::string           action_hint;                 // Optional subtle footer hint (e.g. "Click to open Settings")
    std::string           dedupe_key;                  // Optional: replaces/refreshes matching active toast in place
    std::function<void()> on_click;                    // Invoked ONLY by Consume(), never by Dismiss()
};

struct ToastConfig {
    int   max_visible           = 1;      // Default 1 (single-slot priority Growl); >1 enables stacked alerts
    float min_width             = 260.0f;
    float max_width             = 440.0f;
    float fade_in_sec           = 0.15f;
    float fade_out_sec          = 0.25f;
    bool  force_opaque_backdrop = true;   // Stay legible over translucent Glass windows
    bool  show_progress_bar     = true;   // Thin remaining-TTL progress bar along bottom edge
    bool  show_dismiss_button   = true;   // Left-side [X] Dismiss button (never invokes on_click)
    bool  allow_body_consume    = true;   // Clicking body calls Consume() (invokes on_click + clears)
    bool  grow_upward           = false;  // true for bottom-anchored stacks, false for top-anchored
    bool  show_drag_handle      = false;  // Top-center left-drag grip pill (excluded from Consume() click)
    float zoom_scale            = 1.0f;
    bool  pause_all_on_hover    = true;   // Hovering any visible stacked toast pauses TTL & fade on all visible toasts
    float vr_duration_multiplier = 1.75f; // Clamped >= 1.0f; applied ONLY when hoverless VR pointer is active
    bool  show_vr_hold_button    = true;  // Renders compact [||] Hold/Pin toggle beside [X] ONLY when hoverless
    bool  show_config_button     = false; // Optional compact [Gear] quick-config trigger beside [X] (runtime host flag, not persisted)
    bool  config_open            = false; // Input hint: highlights [Gear] & freezes TTL + fade-out across all visible toasts
};

// Host Hoverless-Pointer Query Hook (true strictly in VR laser-wand mode; false in 2D & 3D VR Mouse).
// Auto-wired by ImgWindow/contrib/imgee.h -> ImgWindow::IsUsingVrWand(); defaults to nullptr (2D behavior).
typedef bool (*ToastHostHoverlessPointerFn)();

namespace ToastDetail {
    inline ToastHostHoverlessPointerFn& GetToastHostHoverlessPointerStorage() {
        static ToastHostHoverlessPointerFn s_Fn = nullptr;
        return s_Fn;
    }

    inline bool IsToastHostHoverlessPointerActive() {
        const ToastHostHoverlessPointerFn fn = GetToastHostHoverlessPointerStorage();
        return (fn != nullptr) && fn();
    }
} // namespace ToastDetail

inline void SetToastHostHoverlessPointerCallback(ToastHostHoverlessPointerFn fn) {
    ToastDetail::GetToastHostHoverlessPointerStorage() = fn;
}

inline ToastHostHoverlessPointerFn GetToastHostHoverlessPointerCallback() {
    return ToastDetail::GetToastHostHoverlessPointerStorage();
}

// ============================================================================
// 2. Internal Helpers (Theme Polarity, Severity Accents, Vector Fallbacks)
// ============================================================================

namespace ToastDetail {

    inline float ClampF(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    inline double ResolveToastTime(double now_sec) {
        if (now_sec >= 0.0) {
            return now_sec;
        }
        if (ImGui::GetCurrentContext() != nullptr) {
            return ImGui::GetTime();
        }
        return 0.0;
    }

    inline bool IsLightThemeActive() {
        const ImGuiStyle& st = ImGui::GetStyle();
        // Use Text luminance primarily because hosts like ImgToastWindow zero out WindowBg.w.
        const ImVec4& txt = st.Colors[ImGuiCol_Text];
        const float txt_lum = 0.2126f * txt.x + 0.7152f * txt.y + 0.0722f * txt.z;
        if (txt_lum < 0.45f) {
            return true;
        }
        const ImVec4& pop = st.Colors[ImGuiCol_PopupBg];
        const float pop_lum = 0.2126f * pop.x + 0.7152f * pop.y + 0.0722f * pop.z;
        return (pop_lum > 0.60f && pop.w > 0.10f);
    }

    inline ImVec4 GetSeverityAccent(ToastSeverity sev, bool light_theme) {
        switch (sev) {
            case ToastSeverity::Success:
                return light_theme ? ImVec4(0.09f, 0.58f, 0.27f, 1.00f)
                                   : ImVec4(0.18f, 0.78f, 0.42f, 1.00f);
            case ToastSeverity::Warning:
                return light_theme ? ImVec4(0.82f, 0.48f, 0.03f, 1.00f)
                                   : ImVec4(0.96f, 0.68f, 0.14f, 1.00f);
            case ToastSeverity::Error:
                return light_theme ? ImVec4(0.84f, 0.16f, 0.18f, 1.00f)
                                   : ImVec4(0.95f, 0.30f, 0.30f, 1.00f);
            case ToastSeverity::Info:
            default:
                return light_theme ? ImVec4(0.15f, 0.43f, 0.88f, 1.00f)
                                   : ImVec4(0.30f, 0.62f, 0.98f, 1.00f);
        }
    }

    inline void AddRectCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                              ImU32 col, float rounding, float thickness) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddRect(p_min, p_max, col, rounding, thickness, ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddRect(p_min, p_max, col, rounding, ImDrawFlags_None, thickness);
#else
        dl->AddRect(p_min, p_max, col, rounding, 0, thickness);
#endif
    }

    inline void AddRectFilledLeftRoundedCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                               ImU32 col, float rounding) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawFlags_RoundCornersLeft);
#else
        dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawCornerFlags_Left);
#endif
    }

    inline void AddRectFilledBottomRoundedCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                                 ImU32 col, float rounding) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawFlags_RoundCornersBottomLeft);
#else
        dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawCornerFlags_BotLeft);
#endif
    }

    inline void StrokeToastLineCompat(ImDrawList* dl, const ImVec2& p0, const ImVec2& p1, ImU32 col, float thickness) {
        if (!dl) return;
        dl->PathClear();
        dl->PathLineTo(p0);
        dl->PathLineTo(p1);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, thickness, 0);
#else
        dl->PathStroke(col, 0, thickness);
#endif
    }

    inline void StrokeToastPolylineCompat(ImDrawList* dl, const ImVec2* pts, int count, ImU32 col, float thickness, bool closed = false) {
        if (!dl || !pts || count < 2) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddPolyline(pts, count, col, thickness, closed ? ImDrawFlags_Closed : ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddPolyline(pts, count, col, closed ? ImDrawFlags_Closed : ImDrawFlags_None, thickness);
#else
        dl->AddPolyline(pts, count, col, closed, thickness);
#endif
    }

    inline void DrawSeverityGlyph(ImDrawList* dl, const ImVec2& top_left, float sz,
                                  ImU32 col, ToastSeverity sev) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const char* icon_name = "info";
        switch (sev) {
            case ToastSeverity::Success: icon_name = "success"; break;
            case ToastSeverity::Warning: icon_name = "warning"; break;
            case ToastSeverity::Error:   icon_name = "error";   break;
            case ToastSeverity::Info:
            default:                     icon_name = "info";    break;
        }
        if (ImGui::DrawIconUnified(dl, top_left, sz, col, icon_name, nullptr, true, nullptr)) {
            return;
        }
#endif
        const ImVec2 c(top_left.x + sz * 0.5f, top_left.y + sz * 0.5f);
        const float r  = sz * 0.43f;
        const float sw = (std::max)(1.35f, sz * 0.115f);

        switch (sev) {
            case ToastSeverity::Success: {
                dl->AddCircle(c, r, col, 24, sw);
                const ImVec2 pts[3] = {
                    ImVec2(c.x - r * 0.44f, c.y + r * 0.04f),
                    ImVec2(c.x - r * 0.11f, c.y + r * 0.37f),
                    ImVec2(c.x + r * 0.46f, c.y - r * 0.30f)
                };
                StrokeToastPolylineCompat(dl, pts, 3, col, sw * 1.15f, false);
                break;
            }
            case ToastSeverity::Warning: {
                const ImVec2 tri[3] = {
                    ImVec2(c.x,             c.y - r * 0.92f),
                    ImVec2(c.x - r * 0.94f, c.y + r * 0.78f),
                    ImVec2(c.x + r * 0.94f, c.y + r * 0.78f)
                };
                StrokeToastPolylineCompat(dl, tri, 3, col, sw, true);
                StrokeToastLineCompat(dl, ImVec2(c.x, c.y - r * 0.34f), ImVec2(c.x, c.y + r * 0.22f), col, sw * 1.12f);
                dl->AddCircleFilled(ImVec2(c.x, c.y + r * 0.49f), (std::max)(1.05f, sw * 0.62f), col, 12);
                break;
            }
            case ToastSeverity::Error: {
                dl->AddCircle(c, r, col, 24, sw);
                const float d = r * 0.40f;
                StrokeToastLineCompat(dl, ImVec2(c.x - d, c.y - d), ImVec2(c.x + d, c.y + d), col, sw * 1.12f);
                StrokeToastLineCompat(dl, ImVec2(c.x + d, c.y - d), ImVec2(c.x - d, c.y + d), col, sw * 1.12f);
                break;
            }
            case ToastSeverity::Info:
            default: {
                dl->AddCircle(c, r, col, 24, sw);
                dl->AddCircleFilled(ImVec2(c.x, c.y - r * 0.42f), (std::max)(1.05f, sw * 0.62f), col, 12);
                StrokeToastLineCompat(dl, ImVec2(c.x, c.y - r * 0.12f), ImVec2(c.x, c.y + r * 0.46f), col, sw * 1.12f);
                break;
            }
        }
    }

    inline void DrawDismissXGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        // Pass exact unrounded top-left so DrawIconUnified sees pos + sz * 0.5f == center with zero double-flooring
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "close", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float d  = sz * 0.28f;
        const float sw = (std::max)(1.3f, sz * 0.12f);
        StrokeToastLineCompat(dl, ImVec2(center.x - d, center.y - d), ImVec2(center.x + d, center.y + d), col, sw);
        StrokeToastLineCompat(dl, ImVec2(center.x + d, center.y - d), ImVec2(center.x - d, center.y + d), col, sw);
    }

    inline void DrawHoldPauseGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col, bool pinned) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, pinned ? "pin" : "pause", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float half_h = sz * 0.31f;
        const float bar_w  = (std::max)(1.5f, sz * (pinned ? 0.17f : 0.14f));
        const float gap_x  = sz * 0.14f;
        const float r      = bar_w * 0.35f;
        dl->AddRectFilled(
            ImVec2(center.x - gap_x - bar_w, center.y - half_h),
            ImVec2(center.x - gap_x,         center.y + half_h),
            col, r);
        dl->AddRectFilled(
            ImVec2(center.x + gap_x,         center.y - half_h),
            ImVec2(center.x + gap_x + bar_w, center.y + half_h),
            col, r);
    }

    inline void DrawConfigGearGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "gear", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float r_ring  = sz * 0.25f;
        const float r_in    = sz * 0.29f;
        const float r_out   = sz * 0.43f;
        const float sw      = (std::max)(1.25f, sz * 0.11f);
        dl->AddCircle(center, r_ring, col, 16, sw);
        for (int i = 0; i < 8; ++i) {
            const float ang = static_cast<float>(i) * 0.7853981633974483f;
            const float ca  = std::cos(ang);
            const float sa  = std::sin(ang);
            StrokeToastLineCompat(
                dl,
                ImVec2(center.x + ca * r_in,  center.y + sa * r_in),
                ImVec2(center.x + ca * r_out, center.y + sa * r_out),
                col, sw);
        }
    }

    inline ImFont* ResolveToastRegularFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* explicit_reg = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Regular)) {
            return explicit_reg;
        }
        if (ImGui::GetCurrentContext() != nullptr) {
            ImGuiIO& io = ImGui::GetIO();
            if (io.FontDefault != nullptr) {
                return io.FontDefault;
            }
        }
        ImFont* f = ImGui::GetFont(ImGui::ImFontRole::Regular);
        if (f) return f;
#endif
        return nullptr;
    }

    inline ImFont* ResolveToastBoldFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        ImFont* f = ImGui::GetFont(ImGui::ImFontRole::Bold);
        if (f) return f;
#endif
        return nullptr;
    }

    struct ScopedToastFontScale {
        bool  pushed_font        = false;
        bool  changed_scale      = false;
        bool  changed_scale_main = false;
        float prev_win_scale     = 1.0f;
        float prev_scale_main    = 1.0f;

        explicit ScopedToastFontScale(ImFont* desired_font, float zoom_scale, bool apply_zoom = true, float rel_scale = 1.0f) {
            const float eff_scale = ClampF(zoom_scale, 0.50f, 3.0f);
            const float eff_rel   = ClampF(rel_scale,  0.50f, 2.0f);
            ImFont* cur_font = ImGui::GetFont();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            ImGuiStyle& st = ImGui::GetStyle();
            prev_scale_main = st.FontScaleMain;
            const float mult = (apply_zoom ? eff_scale : 1.0f) * eff_rel;
            if (std::fabs(mult - 1.0f) > 0.005f) {
                st.FontScaleMain   = prev_scale_main * mult;
                changed_scale_main = true;
            }
            ImFont* target = desired_font ? desired_font : cur_font;
            if (changed_scale_main || (desired_font && desired_font != cur_font)) {
                const float base_sz = (target && target->LegacySize > 0.0f)
                    ? target->LegacySize
                    : ((st.FontSizeBase > 0.0f) ? st.FontSizeBase : 14.0f);
                // Keep base_sz unscaled: st.FontScaleMain applies eff_scale * eff_rel uniformly
                // across plain text, MarkdownExt (PushMarkdownFont / headings / size tags),
                // StyledText, badges, icons, and MeasureMarkdownLineWidth without snapping back.
                ImGui::PushFont(target, base_sz);
                pushed_font = true;
            }
#else
            const float global_scale = (ImGui::GetIO().FontGlobalScale > 0.05f) ? ImGui::GetIO().FontGlobalScale : 1.0f;
            if (cur_font && cur_font->FontSize > 0.0f && ImGui::GetFontSize() > 0.0f) {
                const float observed = ImGui::GetFontSize() / (cur_font->FontSize * global_scale);
                if (observed > 0.05f) {
                    const float target_scale = apply_zoom ? (eff_scale * eff_rel) : (observed * eff_rel);
                    if (std::fabs(observed - target_scale) > 0.005f) {
                        prev_win_scale = observed;
                        ImGui::SetWindowFontScale(target_scale);
                        changed_scale = true;
                    }
                }
            }
            if (desired_font && desired_font != cur_font) {
                ImGui::PushFont(desired_font);
                pushed_font = true;
            }
#endif
        }

        ~ScopedToastFontScale() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            if (changed_scale_main) {
                ImGui::GetStyle().FontScaleMain = prev_scale_main;
            }
            if (pushed_font) {
                ImGui::PopFont();
            }
#else
            if (pushed_font) {
                ImGui::PopFont();
            }
            if (changed_scale) {
                ImGui::SetWindowFontScale(prev_win_scale);
            }
#endif
        }
    };

    // Temporarily restores host Style.FontScaleMain around TimedTooltip calls inside
    // a zoomed Toast card so [||]/[Gear] tooltips stay crisp at host scale rather than
    // shrinking at 0.5x-0.75x zoom or inflating at 2x+ zoom.
    struct ScopedToastTooltipHostScale {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        bool  restored         = false;
        float toast_scale_main = 1.0f;

        explicit ScopedToastTooltipHostScale(const ScopedToastFontScale& scope) {
            if (scope.changed_scale_main) {
                ImGuiStyle& st   = ImGui::GetStyle();
                toast_scale_main = st.FontScaleMain;
                st.FontScaleMain = scope.prev_scale_main;
                ImGui::PushFont(nullptr, 0.0f);
                restored = true;
            }
        }

        ~ScopedToastTooltipHostScale() {
            if (restored) {
                ImGui::GetStyle().FontScaleMain = toast_scale_main;
                ImGui::PopFont();
            }
        }
#else
        explicit ScopedToastTooltipHostScale(const ScopedToastFontScale&) {}
#endif
    };

    inline bool HasStyledHintMarkup(const std::string& s) {
        if (s.empty()) return false;
        if (s.find('<') != std::string::npos) return true;
        // Detect :shortcode: patterns on non-alnum boundaries (e.g. :close:, :gear:)
        const size_t n = s.size();
        for (size_t i = 0; i < n; ++i) {
            if (s[i] != ':') continue;
            const bool boundary = (i == 0 || (!std::isalnum(static_cast<unsigned char>(s[i - 1])) && s[i - 1] != ':' && s[i - 1] != '\\'));
            if (!boundary) continue;
            for (size_t k = i + 1; k < n && (k - i) < 40 && s[k] != ' ' && s[k] != '\t' && s[k] != '\n' && s[k] != '\r'; ++k) {
                if (s[k] == ':' && k > i + 1) {
                    return true;
                }
            }
        }
        return false;
    }

    inline float MeasureMaxLineWidth(const std::string& text) {
        if (text.empty()) return 0.0f;
        float max_w = 0.0f;
        const char* p   = text.c_str();
        const char* end = p + text.size();
        while (p < end) {
            const char* nl = p;
            while (nl < end && *nl != '\n') ++nl;
            if (nl > p) {
                const float w = ImGui::CalcTextSize(p, nl, false).x;
                if (w > max_w) max_w = w;
            }
            p = (nl < end) ? (nl + 1) : end;
        }
        return max_w;
    }

    // High-contrast active pill palette for latched utility buttons ([Gear] config_open, [||] user_pinned).
    // Uses a crisp solid/rich accent pill paired with luminance-matched ink (pure white on dark/mid accents,
    // crisp dark charcoal on bright accents like Warning amber) so active toggles pop cleanly in Dark & Light themes.
    inline void ComputeActivePillColors(const ImVec4& accent, bool hovered, bool held,
                                        ImVec4& out_bg, ImVec4& out_border, ImVec4& out_glyph) {
        const float lum = 0.2126f * accent.x + 0.7152f * accent.y + 0.0722f * accent.z;
        out_bg   = accent;
        out_bg.w = held ? 0.98f : (hovered ? 0.94f : 0.86f);
        if (lum > 0.55f) {
            out_border = ImVec4(accent.x * 0.62f, accent.y * 0.62f, accent.z * 0.62f, 0.95f);
            out_glyph  = ImVec4(0.08f, 0.09f, 0.12f, 1.00f);
        } else {
            out_border = ImVec4((std::min)(1.0f, accent.x + 0.24f),
                                (std::min)(1.0f, accent.y + 0.24f),
                                (std::min)(1.0f, accent.z + 0.24f), 0.95f);
            out_glyph  = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
        }
    }

    // Visual single-line width measurement that avoids inflating card width with raw markup
    // syntax characters (**, <pill>, <icon .../>, :shortcode:) while resolving true Bold,
    // Italic, Monospace, and inline-code capsule metrics matching MarkdownExt().
    inline float MeasureVisualMaxLineWidth(const std::string& text, bool treat_as_markup) {
        if (text.empty()) return 0.0f;
        if (!treat_as_markup) {
            return MeasureMaxLineWidth(text);
        }
        float max_w = 0.0f;
        const float font_sz = (std::max)(8.0f, ImGui::GetFontSize());
        const char* p   = text.c_str();
        const char* end = p + text.size();
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        // Resolve typography font roles (Regular/Bold/Italic/Monospace) identically to MarkdownExt()
        // so bold runs (**29.92 inHg**) and inline code spans (`STD` / <code>STD</code>) measure accurately.
        ImGui::MarkdownConfig resolved_md;
        if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
            resolved_md = *def_md;
        }
        ImGui::ResolveMarkdownConfigFonts(resolved_md);
#endif
        while (p < end) {
            const char* nl = p;
            while (nl < end && *nl != '\n') ++nl;
            if (nl > p) {
                float w = 0.0f;
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                const size_t seg_len = static_cast<size_t>(nl - p);
                std::string preprocessed_line;
                const bool had_pp = (std::memchr(p, ':', seg_len) != nullptr)
                    ? ImGui::PreprocessMarkdownIconsAndShortcodes(p, seg_len, preprocessed_line)
                    : false;
                if (had_pp) {
                    w = ImGui::MeasureMarkdownLineWidth(preprocessed_line.c_str(), preprocessed_line.size(), &resolved_md);
                } else {
                    w = ImGui::MeasureMarkdownLineWidth(p, seg_len, &resolved_md);
                }
                // Account for per-segment SameLine(0, 0) integer rounding slack across inline bold/code runs
                if (std::memchr(p, '*', seg_len) != nullptr ||
                    std::memchr(p, '`', seg_len) != nullptr ||
                    std::memchr(p, '<', seg_len) != nullptr) {
                    w += 4.0f * (font_sz / 14.0f);
                }
#else
                // Lightweight standalone tag-stripper fallback when MarkdownExt is not included
                std::string plain;
                plain.reserve(static_cast<size_t>(nl - p));
                float extra_icon_w = 0.0f;
                for (const char* q = p; q < nl; ) {
                    if (*q == '<') {
                        const char* gt = q + 1;
                        while (gt < nl && *gt != '>') ++gt;
                        if (gt < nl) {
                            // Count <icon ...> / <img ...> as roughly 1 font_sz wide
                            const size_t tlen = static_cast<size_t>(gt - (q + 1));
                            if (tlen >= 4 &&
                                (q[1] == 'i' || q[1] == 'I') &&
                                (q[2] == 'c' || q[2] == 'C') &&
                                (q[3] == 'o' || q[3] == 'O') &&
                                (q[4] == 'n' || q[4] == 'N')) {
                                extra_icon_w += font_sz;
                            }
                            q = gt + 1;
                            continue;
                        }
                    }
                    plain.push_back(*q++);
                }
                w = (plain.empty() ? 0.0f : ImGui::CalcTextSize(plain.c_str(), plain.c_str() + plain.size(), false).x) + extra_icon_w;
#endif
                if (w > max_w) max_w = w;
            }
            p = (nl < end) ? (nl + 1) : end;
        }
        (void)font_sz;
        return max_w;
    }

    // Nesting-safe draw-list underlay scope (zero ImDrawListSplitter so Markdown
    // callouts, tables, and fenced code blocks inside rich toast bodies never assert).
    struct ToastUnderlayScope {
        ImDrawList* dl           = nullptr;
        int         fg_cmd_start = 0;
        int         fg_idx_start = 0;
        int         bg_cmd_start = 0;
        int         bg_idx_start = 0;

        explicit ToastUnderlayScope(ImDrawList* draw_list) : dl(draw_list) {
            if (!dl) return;
            if (dl->CmdBuffer.Size == 0 || dl->CmdBuffer.back().ElemCount > 0 || dl->CmdBuffer.back().UserCallback != nullptr) {
                dl->AddDrawCmd();
            }
            fg_cmd_start = dl->CmdBuffer.Size - 1;
            fg_idx_start = dl->IdxBuffer.Size;
        }

        void BeginBackground() {
            if (!dl) return;
            while (dl->CmdBuffer.Size > fg_cmd_start &&
                   dl->CmdBuffer.back().ElemCount == 0 &&
                   dl->CmdBuffer.back().UserCallback == nullptr) {
                dl->CmdBuffer.pop_back();
            }
            dl->AddDrawCmd();
            bg_cmd_start = dl->CmdBuffer.Size - 1;
            bg_idx_start = dl->IdxBuffer.Size;
        }

        void EndUnderlay() {
            if (!dl) return;
            while (dl->CmdBuffer.Size > bg_cmd_start &&
                   dl->CmdBuffer.back().ElemCount == 0 &&
                   dl->CmdBuffer.back().UserCallback == nullptr) {
                dl->CmdBuffer.pop_back();
            }
            const int total_cmds = dl->CmdBuffer.Size;
            const int total_idxs = dl->IdxBuffer.Size;
            if (bg_cmd_start > fg_cmd_start && total_cmds > bg_cmd_start &&
                bg_idx_start > fg_idx_start && total_idxs > bg_idx_start) {
                unsigned int running_idx_offset = dl->CmdBuffer.Data[fg_cmd_start].IdxOffset;
                std::rotate(dl->IdxBuffer.Data + fg_idx_start,
                            dl->IdxBuffer.Data + bg_idx_start,
                            dl->IdxBuffer.Data + total_idxs);
                std::rotate(dl->CmdBuffer.Data + fg_cmd_start,
                            dl->CmdBuffer.Data + bg_cmd_start,
                            dl->CmdBuffer.Data + total_cmds);
                for (int c = fg_cmd_start; c < total_cmds; ++c) {
                    dl->CmdBuffer.Data[c].IdxOffset = running_idx_offset;
                    running_idx_offset += dl->CmdBuffer.Data[c].ElemCount;
                }
                dl->_IdxWritePtr = dl->IdxBuffer.Data + dl->IdxBuffer.Size;
            }
            if (dl->CmdBuffer.Size == 0 || dl->CmdBuffer.back().ElemCount > 0 || dl->CmdBuffer.back().UserCallback != nullptr) {
                dl->AddDrawCmd();
            }
        }
    };

} // namespace ToastDetail

// ============================================================================
// 3. ToastManager (Per-Plugin Instance -- Priority, TTL, Dismiss vs. Consume)
// ============================================================================

class ToastManager {
public:
    ToastManager() = default;
    ~ToastManager() = default;

    /** Posts a toast alert.
     *  - Drops incoming requests (returning 0) when any active non-fading toast
     *    has strictly higher priority (existing.priority > req.priority).
     *  - When req.dedupe_key is non-empty and matches an active toast (whose
     *    priority is <= req.priority), refreshes/replaces that toast in place
     *    and returns its existing ID.
     *  - Accepts now_sec < 0 to default to ImGui::GetTime() (or pass an explicit
     *    monotonic clock such as XPLMGetElapsedTime() across off-frame calls). */
    uint64_t Post(ToastRequest req, double now_sec = -1.0) {
        const double now = ToastDetail::ResolveToastTime(now_sec);
        PruneExpired(now);

        // Priority gating: never let lower priority clobber a higher-priority non-fading toast.
        for (size_t i = 0; i < m_entries.size(); ++i) {
            const ToastEntry& e = m_entries[i];
            if (!IsFadingOutAt(e, now) && e.req.priority > req.priority) {
                return 0;
            }
        }

        // Dedupe in place when dedupe_key matches an existing active entry.
        if (!req.dedupe_key.empty()) {
            for (size_t i = 0; i < m_entries.size(); ++i) {
                if (m_entries[i].req.dedupe_key == req.dedupe_key) {
                    ToastEntry& e = m_entries[i];
                    e.req                = std::move(req);
                    e.created_at         = now;
                    e.last_tick_at       = now;
                    e.elapsed_active          = 0.0;
                    e.hovered_last_frame      = false;
                    e.stack_paused_last_frame = false;
                    e.body_press_active       = false;
                    e.body_press_pos          = ImVec2(0.0f, 0.0f);
                    e.vr_extended             = false;
                    e.user_pinned             = false;
                    e.seq                = ++m_next_seq;
                    const uint64_t kept_id = e.id;
                    SortEntries();
                    return kept_id;
                }
            }
        }

        ToastEntry entry;
        entry.id                 = ++m_next_id;
        entry.seq                = ++m_next_seq;
        entry.req                = std::move(req);
        entry.created_at         = now;
        entry.last_tick_at       = now;
        entry.elapsed_active          = 0.0;
        entry.hovered_last_frame      = false;
        entry.stack_paused_last_frame = false;
        entry.body_press_active       = false;
        entry.body_press_pos          = ImVec2(0.0f, 0.0f);
        entry.vr_extended             = false;
        entry.user_pinned             = false;

        m_entries.push_back(std::move(entry));
        SortEntries();

        // Bound queue size defensively against runaway off-frame posting loops.
        static constexpr size_t kMaxQueuedEntries = 32;
        if (m_entries.size() > kMaxQueuedEntries) {
            m_entries.resize(kMaxQueuedEntries);
        }

        return m_next_id;
    }

    bool HasActive(double now_sec = -1.0) const {
        return ActiveCount(now_sec) > 0;
    }

    int ActiveCount(double now_sec = -1.0) const {
        const double now = ToastDetail::ResolveToastTime(now_sec);
        int count = 0;
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (!IsExpiredAt(m_entries[i], now)) {
                ++count;
            }
        }
        return count;
    }

    int HighestActivePriority(double now_sec = -1.0) const {
        const double now = ToastDetail::ResolveToastTime(now_sec);
        bool found = false;
        int best = 0;
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (IsExpiredAt(m_entries[i], now)) continue;
            if (!found || m_entries[i].req.priority > best) {
                best  = m_entries[i].req.priority;
                found = true;
            }
        }
        return best;
    }

    /** Explicitly clears a toast WITHOUT invoking its on_click callback. */
    bool Dismiss(uint64_t id) {
        if (id == 0) return false;
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].id == id) {
                m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    /** Invokes the toast's on_click callback (if set) after removing the toast
     *  so the callback may safely post follow-up alerts or inspect HasActive(). */
    bool Consume(uint64_t id) {
        if (id == 0) return false;
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].id == id) {
                std::function<void()> cb = std::move(m_entries[i].req.on_click);
                m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(i));
                if (cb) {
                    cb();
                }
                return true;
            }
        }
        return false;
    }

    /** Dismisses the front (highest-priority / newest) active toast without invoking on_click. */
    bool DismissActive() {
        if (m_entries.empty()) return false;
        m_entries.erase(m_entries.begin());
        return true;
    }

    /** Consumes the front (highest-priority / newest) active toast, invoking on_click if set. */
    bool ConsumeActive() {
        if (m_entries.empty()) return false;
        std::function<void()> cb = std::move(m_entries.front().req.on_click);
        m_entries.erase(m_entries.begin());
        if (cb) {
            cb();
        }
        return true;
    }

    /** Clears all active and queued toasts without invoking any on_click callbacks. */
    void DismissAll() {
        m_entries.clear();
        m_last_drag_handle_rect  = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        m_config_clicked         = false;
        m_config_open_last_frame = false;
    }

    /** Returns the local window coordinates (x0, y0, x1, y1) of the top-center drag handle
     *  hit zone rendered during the most recent Render() call, or (0, 0, 0, 0) when disabled
     *  or no active toast was rendered. */
    ImVec4 GetLastDragHandleRect() const {
        return m_last_drag_handle_rect;
    }

    /** Returns true if the user left-clicked the opt-in [Gear] quick-config button
     *  on any visible card during the most recent Render() call. */
    bool WasConfigClicked() const {
        return m_config_clicked;
    }

    /** Removes all toasts whose wall-clock TTL has elapsed at now_sec. */
    void PruneExpired(double now_sec = -1.0) {
        const double now = ToastDetail::ResolveToastTime(now_sec);
        size_t write_idx = 0;
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (!IsExpiredAt(m_entries[i], now)) {
                if (write_idx != i) {
                    m_entries[write_idx] = std::move(m_entries[i]);
                }
                ++write_idx;
            }
        }
        m_entries.resize(write_idx);
    }

    /** Renders visible active toasts into the current ImGui window.
     *  - Returns the total rendered bounding box (width, height) for shrink-wrap hosts.
     *  - When out_hit_rects is non-null, appends each rendered card's local window rect
     *    as ImVec4(min_x, min_y, max_x, max_y) for selective overlay click-through. */
    ImVec2 Render(const ToastConfig& cfg,
                  double now_sec = -1.0,
                  std::vector<ImVec4>* out_hit_rects = nullptr) {
        if (out_hit_rects) {
            out_hit_rects->clear();
        }
        m_last_drag_handle_rect  = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        m_config_clicked         = false;
        m_config_open_last_frame = cfg.config_open;
        const double now = ToastDetail::ResolveToastTime(now_sec);
        m_last_fade_out_sec = (cfg.fade_out_sec > 0.0f) ? cfg.fade_out_sec : 0.0f;

        // 0. Hoverless VR laser-wand check: apply one-time vr_duration_multiplier inside Render()
        //    (safe when Post() was invoked off-frame from a flight loop) before TTL pruning.
        const bool  is_hoverless = ToastDetail::IsToastHostHoverlessPointerActive();
        const float eff_vr_mult  = (cfg.vr_duration_multiplier > 1.0f) ? cfg.vr_duration_multiplier : 1.0f;
        if (is_hoverless && eff_vr_mult > 1.0f) {
            for (size_t i = 0; i < m_entries.size(); ++i) {
                ToastEntry& e = m_entries[i];
                if (!e.vr_extended && e.req.duration_sec > 0.0f) {
                    e.req.duration_sec *= eff_vr_mult;
                    e.vr_extended = true;
                }
            }
        }

        // 1. Advance active TTL timers (freezing pinned entries, hovered entries, and all visible
        //    stacked entries when pause_all_on_hover is enabled whenever pause_on_hover is true)
        const int    max_vis       = (cfg.max_visible >= 1) ? cfg.max_visible : 1;
        const size_t pre_vis_count = (std::min)(static_cast<size_t>(max_vis), m_entries.size());
        bool any_visible_hovered = false;
        if (cfg.pause_all_on_hover) {
            for (size_t i = 0; i < pre_vis_count; ++i) {
                if (m_entries[i].hovered_last_frame) {
                    any_visible_hovered = true;
                    break;
                }
            }
        }
        for (size_t i = 0; i < m_entries.size(); ++i) {
            ToastEntry& e = m_entries[i];
            const bool is_visible_slot = (i < pre_vis_count);
            const bool is_stack_paused = cfg.pause_all_on_hover && any_visible_hovered && is_visible_slot;
            e.stack_paused_last_frame  = is_stack_paused;
            if (e.req.duration_sec > 0.0f) {
                const double dt = (now > e.last_tick_at) ? (now - e.last_tick_at) : 0.0;
                const bool is_timer_paused = cfg.config_open || e.user_pinned ||
                    (e.req.pause_on_hover && (e.hovered_last_frame || is_stack_paused));
                if (!is_timer_paused) {
                    e.elapsed_active += dt;
                }
            }
            e.last_tick_at = now;
        }
        PruneExpired(now);

        if (m_entries.empty()) {
            m_config_open_last_frame = false;
            return ImVec2(0.0f, 0.0f);
        }

        // In single-slot Growl mode (max_visible <= 1), preempted lower/older entries
        // are replaced cleanly so dismissing the visible card hides the host immediately.
        if (max_vis == 1 && m_entries.size() > 1) {
            m_entries.resize(1);
        }

        const size_t vis_count = (std::min)(static_cast<size_t>(max_vis), m_entries.size());
        bool stack_hover_paused = false;
        if (cfg.pause_all_on_hover) {
            for (size_t i = 0; i < vis_count; ++i) {
                if (m_entries[i].hovered_last_frame) {
                    stack_hover_paused = true;
                    break;
                }
            }
        }
        const float  scale     = ToastDetail::ClampF(cfg.zoom_scale, 0.50f, 3.0f);
        const float  min_w     = (std::max)(140.0f, cfg.min_width * scale);
        const float  max_w     = (std::max)(min_w,  cfg.max_width * scale);
        // Tight abutting divider seam so stacked cards stay compact and align with the flush Quick-Config strip
        const float  card_gap  = (std::max)(1.0f, std::round(2.0f * scale));

        const ImVec2 win_pos   = ImGui::GetWindowPos();
        const ImVec2 start_pos = ImGui::GetCursorScreenPos();
        ImDrawList*  dl        = ImGui::GetWindowDrawList();
        const ImGuiStyle& st   = ImGui::GetStyle();
        const float host_alpha = st.Alpha;
        const bool light_theme = ToastDetail::IsLightThemeActive();

        std::vector<uint64_t> to_dismiss;
        std::vector<uint64_t> to_consume;

        float cur_y   = start_pos.y;
        float max_rw  = 0.0f;

        {
            ToastDetail::ScopedToastFontScale base_font_scope(ToastDetail::ResolveToastRegularFont(), scale);

            // Structured slot typography scales: prominent 1.08x bold title, 1.0x body, 0.88x muted hint
            static constexpr float kTitleRelScale = 1.08f;
            static constexpr float kHintRelScale  = 0.88f;

            const float font_sz      = (std::max)(8.0f, ImGui::GetFontSize());
            ImFont* const bold_font  = ToastDetail::ResolveToastBoldFont();
            float title_font_sz      = font_sz;
            float title_line_h       = (std::max)(font_sz, ImGui::GetTextLineHeight());
            {
                ToastDetail::ScopedToastFontScale bold_probe(bold_font, 1.0f, false, kTitleRelScale);
                title_font_sz = (std::max)(title_font_sz, ImGui::GetFontSize());
                title_line_h  = (std::max)(title_line_h, ImGui::GetTextLineHeight());
            }
            const float title_ref_sz = (std::max)(font_sz, title_font_sz);
            const float stripe_w     = std::round(4.0f * scale);
            const float pad_x        = std::round(10.0f * scale);
            const float pad_y        = std::round(8.0f * scale);
            const float rounding     = std::round(6.0f * scale);
            const float btn_sz       = std::round((std::max)(18.0f * scale, font_sz * 1.15f));
            const float btn_gap      = std::round(8.0f * scale);
            const float hold_btn_gap = std::round(4.0f * scale);
            const float icon_sz      = std::round(title_ref_sz * 1.18f);
            const float icon_gap     = std::round(6.0f * scale);

            // Pre-measure every visible card so stacked cards share one crisp uniform width (stack_w)
            // matching the flush Quick-Config strip edge-to-edge without jagged stair-step right edges.
            float stack_w = min_w;
            for (size_t pi = 0; pi < vis_count; ++pi) {
                const size_t pidx = cfg.grow_upward ? (vis_count - 1 - pi) : pi;
                const ToastEntry& pe = m_entries[pidx];
                const bool p_layout_b  = (pe.req.severity == ToastSeverity::Warning ||
                                          pe.req.severity == ToastSeverity::Error);
                const bool p_hold_btn  = is_hoverless && cfg.show_vr_hold_button && (pe.req.duration_sec > 0.0f);
                const bool p_cfg_btn   = cfg.show_config_button;
                const int  p_btn_count = (cfg.show_dismiss_button ? 1 : 0) +
                                         (p_hold_btn ? 1 : 0) +
                                         (p_cfg_btn ? 1 : 0);
                const float p_btns_w   = (p_btn_count > 0)
                    ? (static_cast<float>(p_btn_count) * btn_sz +
                       static_cast<float>(p_btn_count - 1) * hold_btn_gap)
                    : 0.0f;
                const float p_emblem_w = p_layout_b
                    ? (std::max)(icon_sz + std::round(6.0f * scale), btn_sz + std::round(4.0f * scale))
                    : icon_sz;
                float p_title_w = 0.0f;
                if (!pe.req.title.empty()) {
                    ToastDetail::ScopedToastFontScale bold_measure(bold_font, 1.0f, false, kTitleRelScale);
                    p_title_w = ToastDetail::MeasureMaxLineWidth(pe.req.title);
                }
                const float p_top_w = p_layout_b
                    ? (((p_btns_w > 0.0f) ? (p_btns_w + btn_gap) : 0.0f) +
                       p_title_w + ((p_title_w > 0.0f) ? btn_gap : 0.0f) + p_emblem_w)
                    : (icon_sz + ((p_title_w > 0.0f) ? (icon_gap + p_title_w) : 0.0f) +
                       ((p_btns_w > 0.0f) ? (btn_gap + p_btns_w) : 0.0f));
                float p_inner_w = p_top_w;
                if (!pe.req.body.empty()) {
                    p_inner_w = (std::max)(p_inner_w,
                        ToastDetail::MeasureVisualMaxLineWidth(pe.req.body, pe.req.use_markdown));
                }
                if (!pe.req.action_hint.empty()) {
                    const bool p_hint_rich = pe.req.use_markdown || ToastDetail::HasStyledHintMarkup(pe.req.action_hint);
                    ToastDetail::ScopedToastFontScale hint_measure(nullptr, 1.0f, false, kHintRelScale);
                    p_inner_w = (std::max)(p_inner_w,
                        ToastDetail::MeasureVisualMaxLineWidth(pe.req.action_hint, p_hint_rich));
                }
                const float p_card_w = ToastDetail::ClampF(
                    std::ceil(stripe_w + pad_x * 2.0f + p_inner_w + 8.0f * scale),
                    min_w, max_w);
                if (p_card_w > stack_w) stack_w = p_card_w;
            }

            for (size_t di = 0; di < vis_count; ++di) {
                const size_t idx = cfg.grow_upward ? (vis_count - 1 - di) : di;
                ToastEntry& entry = m_entries[idx];

                // Compute fade-in / fade-out alpha
                const double age_sec = (now > entry.created_at) ? (now - entry.created_at) : 0.0;
                const float a_in = (cfg.fade_in_sec > 0.001f)
                    ? ToastDetail::ClampF(static_cast<float>(age_sec / static_cast<double>(cfg.fade_in_sec)), 0.0f, 1.0f)
                    : 1.0f;
                float a_out = 1.0f;
                const bool is_hover_paused = entry.req.pause_on_hover &&
                    (entry.hovered_last_frame || stack_hover_paused);
                const bool is_timer_paused = cfg.config_open || entry.user_pinned || is_hover_paused;
                if (entry.req.duration_sec > 0.0f && !is_timer_paused && cfg.fade_out_sec > 0.001f) {
                    const double rem = static_cast<double>(entry.req.duration_sec) - entry.elapsed_active;
                    if (rem < static_cast<double>(cfg.fade_out_sec)) {
                        a_out = ToastDetail::ClampF(static_cast<float>(rem / static_cast<double>(cfg.fade_out_sec)), 0.0f, 1.0f);
                    }
                }
                const float card_alpha = ToastDetail::ClampF(a_in * a_out, 0.0f, 1.0f);

                ImGui::PushID(reinterpret_cast<const void*>(static_cast<uintptr_t>(entry.id)));
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, host_alpha * card_alpha);

                {
                    const float progress_h   = (cfg.show_progress_bar && entry.req.duration_sec > 0.0f)
                        ? (std::max)(2.0f, std::round(3.0f * scale))
                        : 0.0f;

                    // Live A/B structured slot layout across severities:
                    // - Layout A (Info & Success): Top row = Left Severity Emblem + Bold Title + Top-Right [||]/[Gear]/[X]
                    // - Layout B (Warning & Error): Top row = Top-Left [X]/[||]/[Gear] + Bold Title + Top-Right Severity Badge
                    // Show [Gear] (and VR [||]) consistently on every card in the stack.
                    const bool use_layout_b   = (entry.req.severity == ToastSeverity::Warning ||
                                                 entry.req.severity == ToastSeverity::Error);
                    const bool show_hold_btn  = is_hoverless && cfg.show_vr_hold_button && (entry.req.duration_sec > 0.0f);
                    const bool show_cfg_btn   = cfg.show_config_button;
                    const int  util_btn_count = (cfg.show_dismiss_button ? 1 : 0) +
                                                (show_hold_btn ? 1 : 0) +
                                                (show_cfg_btn ? 1 : 0);
                    const float util_btns_w   = (util_btn_count > 0)
                        ? (static_cast<float>(util_btn_count) * btn_sz +
                           static_cast<float>(util_btn_count - 1) * hold_btn_gap)
                        : 0.0f;
                    const float emblem_slot_sz = use_layout_b
                        ? (std::max)(icon_sz + std::round(6.0f * scale), btn_sz + std::round(4.0f * scale))
                        : icon_sz;

                    const bool hint_is_rich = !entry.req.action_hint.empty() &&
                                              (entry.req.use_markdown || ToastDetail::HasStyledHintMarkup(entry.req.action_hint));

                    const float card_w = stack_w;

                const ImVec2 card_min(std::floor(start_pos.x), std::floor(cur_y));
                const bool   has_drag_handle = (cfg.show_drag_handle && di == 0);
                const float  grip_top_extra  = has_drag_handle ? std::round(8.0f * scale) : 0.0f;
                const float  content_top_y   = card_min.y + pad_y + grip_top_extra;
                const float  inner_x0        = card_min.x + stripe_w + pad_x;
                const float  inner_x1        = card_min.x + card_w - pad_x;
                const float  body_wrap_w     = (std::max)(40.0f, inner_x1 - inner_x0);
                (void)body_wrap_w;

                // Compute top-center drag handle hit zone (sits cleanly above content_top_y,
                // clear of top-row utility buttons in both Layout A and Layout B)
                ImVec2 grip_min(0.0f, 0.0f);
                ImVec2 grip_max(0.0f, 0.0f);
                bool   grip_valid   = false;
                bool   grip_hovered = false;
                if (has_drag_handle) {
                    const float grip_hit_h = std::round(11.0f * scale);
                    const float pill_w     = std::round(36.0f * scale);
                    const float desired_hit_w = (std::max)(pill_w + 24.0f * scale, (std::min)(card_w * 0.50f, 96.0f * scale));
                    const float min_grip_x = inner_x0;
                    const float max_grip_x = inner_x1;
                    if (max_grip_x > min_grip_x + 12.0f * scale) {
                        const float avail_grip_w = max_grip_x - min_grip_x;
                        const float eff_hit_w    = (std::min)(desired_hit_w, avail_grip_w);
                        const float ideal_cx     = card_min.x + card_w * 0.5f;
                        float gx0 = ideal_cx - eff_hit_w * 0.5f;
                        if (gx0 < min_grip_x) gx0 = min_grip_x;
                        if (gx0 + eff_hit_w > max_grip_x) gx0 = max_grip_x - eff_hit_w;
                        grip_min   = ImVec2(std::floor(gx0), card_min.y);
                        grip_max   = ImVec2(std::ceil(gx0 + eff_hit_w), card_min.y + grip_hit_h);
                        grip_valid = true;
                        m_last_drag_handle_rect = ImVec4(
                            grip_min.x - win_pos.x,
                            grip_min.y - win_pos.y,
                            grip_max.x - win_pos.x,
                            grip_max.y - win_pos.y);
                        grip_hovered = ImGui::IsMouseHoveringRect(grip_min, grip_max, true);
                        if (grip_hovered) {
                            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeAll);
                        }
                    }
                }

                const ImVec4 accent_f = ToastDetail::GetSeverityAccent(entry.req.severity, light_theme);

                // Nesting-safe underlay: draw content first to measure exact wrapped height,
                // then paint the opaque backdrop & accent stripe cleanly behind it.
                ToastDetail::ToastUnderlayScope underlay(dl);

                // Draw subtle centered top grab pill when show_drag_handle is active
                if (dl && grip_valid) {
                    const float pill_w = (std::min)(std::round(36.0f * scale), (grip_max.x - grip_min.x) - 4.0f * scale);
                    const float pill_h = (std::max)(2.5f, std::round(3.0f * scale));
                    if (pill_w >= 8.0f) {
                        const float px0 = std::floor((grip_min.x + grip_max.x - pill_w) * 0.5f);
                        const float py0 = std::floor(card_min.y + std::round(4.0f * scale));
                        ImVec4 pill_col = light_theme
                            ? ImVec4(0.18f, 0.20f, 0.24f, grip_hovered ? 0.58f : 0.26f)
                            : ImVec4(0.92f, 0.94f, 0.98f, grip_hovered ? 0.62f : 0.26f);
                        dl->AddRectFilled(
                            ImVec2(px0, py0),
                            ImVec2(px0 + pill_w, py0 + pill_h),
                            ImGui::GetColorU32(pill_col),
                            pill_h * 0.5f);
                    }
                }

                // Utility button emitters shared across Layout A (top-right: [||] [Gear] [X])
                // and Layout B (top-left: [X] [||] [Gear]).
                bool dismiss_hovered = false;
                bool dismiss_clicked = false;
                bool hold_hovered    = false;
                bool hold_clicked    = false;
                bool cfg_hovered     = false;
                bool cfg_clicked     = false;

                auto drawDismissButton = [&](float bx, float by) {
                    ImGui::SetCursorScreenPos(ImVec2(bx, by));
                    dismiss_clicked = ImGui::InvisibleButton("##toast_dismiss", ImVec2(btn_sz, btn_sz));
                    dismiss_hovered = ImGui::IsItemHovered();
                    const bool dismiss_held = ImGui::IsItemActive();
                    if (dismiss_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    if (dl) {
                        const ImVec2 b_min = ImGui::GetItemRectMin();
                        const ImVec2 b_max = ImGui::GetItemRectMax();
                        if (dismiss_hovered || dismiss_held) {
                            ImVec4 hcol = light_theme ? ImVec4(0.0f, 0.0f, 0.0f, dismiss_held ? 0.18f : 0.10f)
                                                      : ImVec4(1.0f, 1.0f, 1.0f, dismiss_held ? 0.22f : 0.13f);
                            dl->AddRectFilled(b_min, b_max, ImGui::GetColorU32(hcol), std::round(4.0f * scale));
                        }
                        ImVec4 xcol = st.Colors[ImGuiCol_Text];
                        xcol.w *= dismiss_hovered ? 0.98f : 0.72f;
                        ToastDetail::DrawDismissXGlyph(
                            dl,
                            ImVec2((b_min.x + b_max.x) * 0.5f, (b_min.y + b_max.y) * 0.5f),
                            btn_sz * 0.85f,
                            ImGui::GetColorU32(xcol));
                    }
                };

                auto drawHoldButton = [&](float bx, float by) {
                    ImGui::SetCursorScreenPos(ImVec2(bx, by));
                    hold_clicked = ImGui::InvisibleButton("##toast_hold", ImVec2(btn_sz, btn_sz));
                    hold_hovered = ImGui::IsItemHovered();
                    const bool hold_held = ImGui::IsItemActive();
                    if (hold_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    if (hold_clicked) {
                        entry.user_pinned = !entry.user_pinned;
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                        ImGui::TimedTooltip::MarkItemInteracted();
#endif
                    }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                    {
                        ToastDetail::ScopedToastTooltipHostScale tt_scale_guard(base_font_scope);
                        ImGui::TimedTooltip::Text("%s", entry.user_pinned ? "Resume countdown" : "Hold alert open");
                    }
#endif
                    if (dl) {
                        const ImVec2 hb_min = ImGui::GetItemRectMin();
                        const ImVec2 hb_max = ImGui::GetItemRectMax();
                        const float  hb_r   = std::round(4.0f * scale);
                        ImVec4 gcol = st.Colors[ImGuiCol_Text];
                        if (entry.user_pinned) {
                            ImVec4 pbg, pbd;
                            ToastDetail::ComputeActivePillColors(accent_f, hold_hovered, hold_held, pbg, pbd, gcol);
                            dl->AddRectFilled(hb_min, hb_max, ImGui::GetColorU32(pbg), hb_r);
                            ToastDetail::AddRectCompat(dl, hb_min, hb_max, ImGui::GetColorU32(pbd), hb_r, 1.0f);
                        } else {
                            if (hold_hovered || hold_held) {
                                ImVec4 hcol = light_theme ? ImVec4(0.0f, 0.0f, 0.0f, hold_held ? 0.18f : 0.10f)
                                                          : ImVec4(1.0f, 1.0f, 1.0f, hold_held ? 0.22f : 0.13f);
                                dl->AddRectFilled(hb_min, hb_max, ImGui::GetColorU32(hcol), hb_r);
                            }
                            gcol.w *= hold_hovered ? 0.98f : 0.72f;
                        }
                        ToastDetail::DrawHoldPauseGlyph(
                            dl,
                            ImVec2((hb_min.x + hb_max.x) * 0.5f, (hb_min.y + hb_max.y) * 0.5f),
                            btn_sz * 0.85f,
                            ImGui::GetColorU32(gcol),
                            entry.user_pinned);
                    }
                };

                auto drawConfigButton = [&](float bx, float by) {
                    ImGui::SetCursorScreenPos(ImVec2(bx, by));
                    cfg_clicked = ImGui::InvisibleButton("##toast_config", ImVec2(btn_sz, btn_sz));
                    cfg_hovered = ImGui::IsItemHovered();
                    const bool cfg_held = ImGui::IsItemActive();
                    if (cfg_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    if (cfg_clicked) {
                        m_config_clicked = true;
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                        ImGui::TimedTooltip::MarkItemInteracted();
#endif
                    }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                    {
                        ToastDetail::ScopedToastTooltipHostScale tt_scale_guard(base_font_scope);
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                        ImGui::TimedTooltip::TextMD("%s", is_hoverless
                            ? "Adjust alert size & options"
                            : "Adjust alert size & options\n*Tip: right-click anywhere, or hold Ctrl/Cmd + wheel to zoom*");
#else
                        ImGui::TimedTooltip::Text("%s", is_hoverless
                            ? "Adjust alert size & options"
                            : "Adjust alert size & options\nTip: right-click anywhere, or hold Ctrl/Cmd + wheel to zoom");
#endif
                    }
#endif
                    if (dl) {
                        const ImVec2 cb_min = ImGui::GetItemRectMin();
                        const ImVec2 cb_max = ImGui::GetItemRectMax();
                        const float  cb_r   = std::round(4.0f * scale);
                        ImVec4 gcol = st.Colors[ImGuiCol_Text];
                        if (cfg.config_open) {
                            ImVec4 abg, abd;
                            ToastDetail::ComputeActivePillColors(accent_f, cfg_hovered, cfg_held, abg, abd, gcol);
                            dl->AddRectFilled(cb_min, cb_max, ImGui::GetColorU32(abg), cb_r);
                            ToastDetail::AddRectCompat(dl, cb_min, cb_max, ImGui::GetColorU32(abd), cb_r, 1.0f);
                        } else {
                            if (cfg_hovered || cfg_held) {
                                ImVec4 hcol = light_theme ? ImVec4(0.0f, 0.0f, 0.0f, cfg_held ? 0.18f : 0.10f)
                                                          : ImVec4(1.0f, 1.0f, 1.0f, cfg_held ? 0.22f : 0.13f);
                                dl->AddRectFilled(cb_min, cb_max, ImGui::GetColorU32(hcol), cb_r);
                            }
                            gcol.w *= cfg_hovered ? 0.98f : 0.72f;
                        }
                        ToastDetail::DrawConfigGearGlyph(
                            dl,
                            ImVec2((cb_min.x + cb_max.x) * 0.5f, (cb_min.y + cb_max.y) * 0.5f),
                            btn_sz * 0.96f,
                            ImGui::GetColorU32(gcol));
                    }
                };

                // ============================================================
                // Row 1 (Header): Layout A (Info/Success) vs Layout B (Warning/Error)
                // ============================================================
                const float top_row_min_h = (std::max)(
                    title_line_h,
                    (std::max)(emblem_slot_sz, (util_btn_count > 0) ? btn_sz : 0.0f));
                const float util_btn_y = content_top_y + std::floor((std::max)(0.0f, (top_row_min_h - btn_sz) * 0.5f));
                float top_row_bot_y = content_top_y + top_row_min_h;

                if (!use_layout_b) {
                    // Layout A (Info & Success):
                    // Left: Severity emblem + Bold 1.08x Title | Right: [||] [Gear] [X]
                    const float util_x0 = inner_x1 - util_btns_w;
                    if (util_btn_count > 0) {
                        float bx = util_x0;
                        if (show_hold_btn) {
                            drawHoldButton(bx, util_btn_y);
                            bx += btn_sz + hold_btn_gap;
                        }
                        if (show_cfg_btn) {
                            drawConfigButton(bx, util_btn_y);
                            bx += btn_sz + hold_btn_gap;
                        }
                        if (cfg.show_dismiss_button) {
                            drawDismissButton(bx, util_btn_y);
                        }
                    }

                    if (dl) {
                        const float glyph_y = content_top_y + std::round((top_row_min_h - icon_sz) * 0.5f);
                        ToastDetail::DrawSeverityGlyph(
                            dl, ImVec2(inner_x0, glyph_y), icon_sz,
                            ImGui::GetColorU32(accent_f), entry.req.severity);
                    }

                    if (!entry.req.title.empty()) {
                        const float title_x0    = inner_x0 + icon_sz + icon_gap;
                        const float title_max_x = (util_btns_w > 0.0f) ? (util_x0 - btn_gap) : inner_x1;
                        const float title_y0    = content_top_y + std::floor((std::max)(0.0f, (top_row_min_h - title_line_h) * 0.5f));
                        ImGui::SetCursorScreenPos(ImVec2(title_x0, title_y0));
                        ImGui::BeginGroup();
                        ImGui::PushTextWrapPos((std::max)(title_x0 + 24.0f, title_max_x) - win_pos.x);
                        {
                            ToastDetail::ScopedToastFontScale title_font_scope(bold_font, 1.0f, false, kTitleRelScale);
                            ImGui::PushStyleColor(ImGuiCol_Text, st.Colors[ImGuiCol_Text]);
                            ImGui::TextWrapped("%s", entry.req.title.c_str());
                            ImGui::PopStyleColor();
                        }
                        ImGui::PopTextWrapPos();
                        ImGui::EndGroup();
                        top_row_bot_y = (std::max)(top_row_bot_y, ImGui::GetItemRectMax().y);
                    }
                } else {
                    // Layout B (Warning & Error):
                    // Left: [X] [||] [Gear] + Bold 1.08x Title | Right: Dedicated Severity Emblem Badge Slot
                    if (util_btn_count > 0) {
                        float bx = inner_x0;
                        if (cfg.show_dismiss_button) {
                            drawDismissButton(bx, util_btn_y);
                            bx += btn_sz + hold_btn_gap;
                        }
                        if (show_hold_btn) {
                            drawHoldButton(bx, util_btn_y);
                            bx += btn_sz + hold_btn_gap;
                        }
                        if (show_cfg_btn) {
                            drawConfigButton(bx, util_btn_y);
                        }
                    }

                    const float emblem_x0 = inner_x1 - emblem_slot_sz;
                    const float emblem_y0 = content_top_y + std::floor((std::max)(0.0f, (top_row_min_h - emblem_slot_sz) * 0.5f));
                    if (dl) {
                        const ImVec2 eb_min(emblem_x0, emblem_y0);
                        const ImVec2 eb_max(emblem_x0 + emblem_slot_sz, emblem_y0 + emblem_slot_sz);
                        const float  eb_r = std::round(5.0f * scale);
                        ImVec4 eb_bg = accent_f;
                        eb_bg.w = light_theme ? 0.14f : 0.18f;
                        ImVec4 eb_bd = accent_f;
                        eb_bd.w = light_theme ? 0.45f : 0.50f;
                        dl->AddRectFilled(eb_min, eb_max, ImGui::GetColorU32(eb_bg), eb_r);
                        ToastDetail::AddRectCompat(dl, eb_min, eb_max, ImGui::GetColorU32(eb_bd), eb_r, 1.0f);
                        const float gx = emblem_x0 + (emblem_slot_sz - icon_sz) * 0.5f;
                        const float gy = emblem_y0 + (emblem_slot_sz - icon_sz) * 0.5f;
                        ToastDetail::DrawSeverityGlyph(
                            dl, ImVec2(gx, gy), icon_sz,
                            ImGui::GetColorU32(accent_f), entry.req.severity);
                    }

                    if (!entry.req.title.empty()) {
                        const float title_x0    = inner_x0 + ((util_btns_w > 0.0f) ? (util_btns_w + btn_gap) : 0.0f);
                        const float title_max_x = emblem_x0 - btn_gap;
                        const float title_y0    = content_top_y + std::floor((std::max)(0.0f, (top_row_min_h - title_line_h) * 0.5f));
                        ImGui::SetCursorScreenPos(ImVec2(title_x0, title_y0));
                        ImGui::BeginGroup();
                        ImGui::PushTextWrapPos((std::max)(title_x0 + 24.0f, title_max_x) - win_pos.x);
                        {
                            ToastDetail::ScopedToastFontScale title_font_scope(bold_font, 1.0f, false, kTitleRelScale);
                            ImGui::PushStyleColor(ImGuiCol_Text, st.Colors[ImGuiCol_Text]);
                            ImGui::TextWrapped("%s", entry.req.title.c_str());
                            ImGui::PopStyleColor();
                        }
                        ImGui::PopTextWrapPos();
                        ImGui::EndGroup();
                        top_row_bot_y = (std::max)(top_row_bot_y, ImGui::GetItemRectMax().y);
                    }
                }

                // ============================================================
                // Row 2 (Body) & Row 3 (action_hint at 0.88x): Full Card Width
                // ============================================================
                float content_bot_y = top_row_bot_y;
                if (!entry.req.body.empty() || !entry.req.action_hint.empty()) {
                    const float body_y0 = std::ceil(top_row_bot_y) + std::round(4.0f * scale);
                    ImGui::SetCursorScreenPos(ImVec2(inner_x0, body_y0));
                    ImGui::BeginGroup();
                    ImGui::PushTextWrapPos(inner_x1 - win_pos.x);

                    if (!entry.req.body.empty()) {
                        if (entry.req.use_markdown) {
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                            ImGui::MarkdownConfig md_cfg;
                            if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
                                md_cfg = *def_md;
                            }
                            md_cfg.wrapWidth = body_wrap_w;
                            md_cfg.showCodeCopyButton = false;
                            ImGui::MarkdownExt(entry.req.body.c_str(), entry.req.body.size(), &md_cfg);
#elif defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
                            ImGui::StyledTextWrapped("%s", entry.req.body.c_str());
#else
                            ImGui::TextWrapped("%s", entry.req.body.c_str());
#endif
                        } else {
                            ImGui::TextWrapped("%s", entry.req.body.c_str());
                        }
                    }

                    if (!entry.req.action_hint.empty()) {
                        if (!entry.req.body.empty()) {
                            ImGui::Dummy(ImVec2(0.0f, std::round(4.0f * scale)));
                        }
                        ToastDetail::ScopedToastFontScale hint_font_scope(nullptr, 1.0f, false, kHintRelScale);
                        ImVec4 hint_col = st.Colors[ImGuiCol_TextDisabled];
                        if (hint_col.w < 0.45f) {
                            hint_col = st.Colors[ImGuiCol_Text];
                            hint_col.w *= 0.68f;
                        }
                        ImGui::PushStyleColor(ImGuiCol_Text, hint_col);
                        if (entry.req.use_markdown) {
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                            ImGui::MarkdownConfig hint_md_cfg;
                            if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
                                hint_md_cfg = *def_md;
                            }
                            hint_md_cfg.wrapWidth = body_wrap_w;
                            hint_md_cfg.showCodeCopyButton = false;
                            ImGui::MarkdownExt(entry.req.action_hint.c_str(), entry.req.action_hint.size(), &hint_md_cfg);
#elif defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
                            ImGui::StyledTextWrapped("%s", entry.req.action_hint.c_str());
#else
                            ImGui::TextWrapped("%s", entry.req.action_hint.c_str());
#endif
                        } else if (hint_is_rich) {
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
                            ImGui::StyledTextWrapped("%s", entry.req.action_hint.c_str());
#elif defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                            ImGui::MarkdownConfig hint_md_cfg;
                            if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
                                hint_md_cfg = *def_md;
                            }
                            hint_md_cfg.wrapWidth = body_wrap_w;
                            hint_md_cfg.showCodeCopyButton = false;
                            ImGui::MarkdownExt(entry.req.action_hint.c_str(), entry.req.action_hint.size(), &hint_md_cfg);
#else
                            ImGui::TextWrapped("%s", entry.req.action_hint.c_str());
#endif
                        } else {
                            ImGui::TextWrapped("%s", entry.req.action_hint.c_str());
                        }
                        ImGui::PopStyleColor();
                    }

                    ImGui::PopTextWrapPos();
                    ImGui::EndGroup();
                    content_bot_y = (std::max)(content_bot_y, ImGui::GetItemRectMax().y);
                }

                const float  min_card_h      = std::round(38.0f * scale);
                const float  ttl_extra_gap   = (progress_h > 0.0f) ? std::round(2.0f * scale) : 0.0f;
                const float  card_h          = std::ceil((std::max)(min_card_h, (content_bot_y - card_min.y) + pad_y + ttl_extra_gap + progress_h));
                const ImVec2 card_max(card_min.x + card_w, card_min.y + card_h);

                // Claim exact card bounding box in parent ImGui layout (zero IsSetPos warning!)
                ImGui::SetCursorScreenPos(card_min);
                ImGui::Dummy(ImVec2(card_w, card_h));

                // C. Hover-to-pause tracking, hit-rect reporting & Body Consume press-release
                const bool card_hovered = ImGui::IsMouseHoveringRect(card_min, card_max, true);
                entry.hovered_last_frame = card_hovered;

                // Exclude [X] Dismiss, [||] Hold/Pin, [Gear] Config, and top-center drag handle so
                // clicking/dragging them never triggers Consume() / on_click.
                // Belt-and-suspenders click-vs-drag rule: Consume() fires ONLY on MouseUp, ONLY
                // when released still inside body_hovered ("chess-piece" cancel), and cancels
                // immediately if pointer travel exceeds 6px from press_pos while held.
                static constexpr float kToastClickDragDeadzonePx = 6.0f;
                const bool body_hovered = card_hovered && !dismiss_hovered && !hold_hovered && !cfg_hovered && !grip_hovered && !ImGui::IsAnyItemHovered();
                bool consume_clicked = false;
                if (cfg.allow_body_consume && !dismiss_clicked && !hold_clicked && !cfg_clicked && !grip_hovered) {
                    if (body_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    const ImVec2 mouse_pos = ImGui::GetMousePos();
                    if (body_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        entry.body_press_active = true;
                        entry.body_press_pos    = mouse_pos;
                    }
                    if (entry.body_press_active) {
                        const float dx = std::fabs(mouse_pos.x - entry.body_press_pos.x);
                        const float dy = std::fabs(mouse_pos.y - entry.body_press_pos.y);
                        if (dx > kToastClickDragDeadzonePx || dy > kToastClickDragDeadzonePx) {
                            entry.body_press_active = false;
                        } else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                            entry.body_press_active = false;
                            if (body_hovered) {
                                consume_clicked = true;
                            }
                        } else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                            entry.body_press_active = false;
                        }
                    }
                } else {
                    entry.body_press_active = false;
                }

                if (out_hit_rects) {
                    out_hit_rects->push_back(ImVec4(
                        card_min.x - win_pos.x,
                        card_min.y - win_pos.y,
                        card_max.x - win_pos.x,
                        card_max.y - win_pos.y));
                }

                // D. Underlay background: opaque card backdrop, left severity accent stripe, border & TTL bar
                if (dl) {
                    underlay.BeginBackground();

                    ImVec4 bg_f = st.Colors[ImGuiCol_PopupBg];
                    const float bg_rgb_sum = bg_f.x + bg_f.y + bg_f.z;
                    if (bg_rgb_sum < 0.05f && !light_theme) {
                        bg_f = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
                    } else if (light_theme && bg_rgb_sum < 1.50f) {
                        bg_f = ImVec4(0.97f, 0.97f, 0.98f, 1.00f);
                    }
                    bg_f.w = cfg.force_opaque_backdrop ? 1.00f : ToastDetail::ClampF(bg_f.w, 0.35f, 1.00f);

                    // Subtle hover lift on interactive body
                    if (body_hovered && cfg.allow_body_consume) {
                        if (light_theme) {
                            bg_f.x = (std::max)(0.0f, bg_f.x - 0.025f);
                            bg_f.y = (std::max)(0.0f, bg_f.y - 0.025f);
                            bg_f.z = (std::max)(0.0f, bg_f.z - 0.020f);
                        } else {
                            bg_f.x = (std::min)(1.0f, bg_f.x + 0.035f);
                            bg_f.y = (std::min)(1.0f, bg_f.y + 0.035f);
                            bg_f.z = (std::min)(1.0f, bg_f.z + 0.045f);
                        }
                    }

                    // Backdrop fill
                    dl->AddRectFilled(card_min, card_max, ImGui::GetColorU32(bg_f), rounding);

                    // Left severity stripe
                    ToastDetail::AddRectFilledLeftRoundedCompat(
                        dl,
                        card_min,
                        ImVec2(card_min.x + stripe_w, card_max.y),
                        ImGui::GetColorU32(accent_f),
                        rounding);

                    // Bottom remaining-TTL progress bar
                    if (progress_h > 0.0f && entry.req.duration_sec > 0.0f) {
                        const float rem_frac = ToastDetail::ClampF(
                            1.0f - static_cast<float>(entry.elapsed_active / static_cast<double>(entry.req.duration_sec)),
                            0.0f, 1.0f);
                        const float bar_x0 = card_min.x + stripe_w;
                        const float bar_w  = (card_max.x - bar_x0) * rem_frac;
                        if (entry.user_pinned) {
                            // Distinct held/pinned state: full-width subtle track + crisp latched fill & cap
                            ImVec4 track_col = accent_f;
                            track_col.w *= 0.22f;
                            ToastDetail::AddRectFilledBottomRoundedCompat(
                                dl,
                                ImVec2(bar_x0, card_max.y - progress_h),
                                ImVec2(card_max.x, card_max.y),
                                ImGui::GetColorU32(track_col),
                                0.0f);
                            if (bar_w > 0.5f) {
                                ImVec4 held_col = accent_f;
                                held_col.w *= 0.95f;
                                ToastDetail::AddRectFilledBottomRoundedCompat(
                                    dl,
                                    ImVec2(bar_x0, card_max.y - progress_h),
                                    ImVec2(bar_x0 + bar_w, card_max.y),
                                    ImGui::GetColorU32(held_col),
                                    0.0f);
                                const float cap_w = (std::max)(2.0f, std::round(2.5f * scale));
                                const float cap_x0 = (std::max)(bar_x0, bar_x0 + bar_w - cap_w);
                                dl->AddRectFilled(
                                    ImVec2(cap_x0, card_max.y - progress_h),
                                    ImVec2(bar_x0 + bar_w, card_max.y),
                                    light_theme ? IM_COL32(255, 255, 255, 230) : IM_COL32(255, 255, 255, 240));
                            }
                        } else if (bar_w > 0.5f) {
                            ImVec4 bar_col = accent_f;
                            bar_col.w *= ((is_hover_paused || cfg.config_open) ? 0.45f : 0.78f);
                            ToastDetail::AddRectFilledBottomRoundedCompat(
                                dl,
                                ImVec2(bar_x0, card_max.y - progress_h),
                                ImVec2(bar_x0 + bar_w, card_max.y),
                                ImGui::GetColorU32(bar_col),
                                0.0f);
                        }
                    }

                    // Crisp subtle card border
                    ImVec4 border_f = st.Colors[ImGuiCol_Border];
                    border_f.x = border_f.x * 0.55f + accent_f.x * 0.45f;
                    border_f.y = border_f.y * 0.55f + accent_f.y * 0.45f;
                    border_f.z = border_f.z * 0.55f + accent_f.z * 0.45f;
                    border_f.w = (std::max)(border_f.w, 0.70f);
                    ToastDetail::AddRectCompat(dl, card_min, card_max, ImGui::GetColorU32(border_f), rounding, 1.0f);

                    underlay.EndUnderlay();
                }

                if (dismiss_clicked) {
                    to_dismiss.push_back(entry.id);
                } else if (consume_clicked) {
                    to_consume.push_back(entry.id);
                }

                if (card_w > max_rw) max_rw = card_w;
                cur_y = card_max.y + ((di + 1 < vis_count) ? card_gap : 0.0f);
            }

            ImGui::PopStyleVar(); // ImGuiStyleVar_Alpha
            ImGui::PopID();

            if (di + 1 < vis_count) {
                ImGui::SetCursorScreenPos(ImVec2(start_pos.x, cur_y));
            }
        }
        } // end base_font_scope

        // 2. Execute deferred Dismiss / Consume actions AFTER popping ALL ImGui scopes!
        for (size_t i = 0; i < to_dismiss.size(); ++i) {
            Dismiss(to_dismiss[i]);
        }
        for (size_t i = 0; i < to_consume.size(); ++i) {
            Consume(to_consume[i]);
        }

        // Refresh stack_paused_last_frame on surviving entries so off-frame HasActive()/ActiveCount()/Post()
        // queries honor pause_all_on_hover consistently between Render() frames.
        const size_t post_vis_count = (std::min)(static_cast<size_t>(max_vis), m_entries.size());
        bool post_any_hovered = false;
        if (cfg.pause_all_on_hover) {
            for (size_t i = 0; i < post_vis_count; ++i) {
                if (m_entries[i].hovered_last_frame) {
                    post_any_hovered = true;
                    break;
                }
            }
        }
        for (size_t i = 0; i < m_entries.size(); ++i) {
            m_entries[i].stack_paused_last_frame = (cfg.pause_all_on_hover && post_any_hovered && i < post_vis_count);
        }

        const float total_h = (std::max)(0.0f, cur_y - start_pos.y);
        return ImVec2(max_rw, total_h);
    }

private:
    struct ToastEntry {
        uint64_t     id                 = 0;
        uint64_t     seq                = 0;
        ToastRequest req;
        double       created_at         = 0.0;
        double       last_tick_at       = 0.0;
        double       elapsed_active     = 0.0;
        bool         hovered_last_frame      = false;
        bool         stack_paused_last_frame = false;
        bool         body_press_active       = false;
        ImVec2       body_press_pos          = ImVec2(0.0f, 0.0f);
        bool         vr_extended             = false;
        bool         user_pinned             = false;
    };

    double EffectiveElapsedAt(const ToastEntry& e, double now) const {
        if (e.req.duration_sec <= 0.0f) {
            return 0.0;
        }
        const bool paused = m_config_open_last_frame || e.user_pinned ||
            (e.req.pause_on_hover && (e.hovered_last_frame || e.stack_paused_last_frame));
        const double dt = (now > e.last_tick_at && !paused)
            ? (now - e.last_tick_at)
            : 0.0;
        return e.elapsed_active + dt;
    }

    bool IsExpiredAt(const ToastEntry& e, double now) const {
        if (e.req.duration_sec <= 0.0f || e.user_pinned) {
            return false; // Sticky or user-pinned
        }
        return EffectiveElapsedAt(e, now) >= static_cast<double>(e.req.duration_sec);
    }

    bool IsFadingOutAt(const ToastEntry& e, double now) const {
        if (e.req.duration_sec <= 0.0f || e.user_pinned || m_config_open_last_frame) {
            return false;
        }
        if (e.req.pause_on_hover && (e.hovered_last_frame || e.stack_paused_last_frame)) {
            return false;
        }
        const double rem = static_cast<double>(e.req.duration_sec) - EffectiveElapsedAt(e, now);
        return rem <= static_cast<double>(m_last_fade_out_sec);
    }

    void SortEntries() {
        std::stable_sort(m_entries.begin(), m_entries.end(),
                         [](const ToastEntry& a, const ToastEntry& b) {
                             if (a.req.priority != b.req.priority) {
                                 return a.req.priority > b.req.priority;
                             }
                             return a.seq > b.seq;
                         });
    }

    std::vector<ToastEntry> m_entries;
    uint64_t                m_next_id                = 0;
    uint64_t                m_next_seq               = 0;
    float                   m_last_fade_out_sec      = 0.25f;
    ImVec4                  m_last_drag_handle_rect  = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    bool                    m_config_clicked         = false;
    bool                    m_config_open_last_frame = false;
};

// ============================================================================
// 4. Zero-Alloc Single-Line ToastConfig Persistence Codec
// ============================================================================

namespace ToastSerializeDetail {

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

} // namespace ToastSerializeDetail

/** Serializes user-facing ToastConfig preferences as a single newline-free,
 *  space-free ASCII key=value; string (`zoom=%.2f;max=%d;op=%d;pb=%d;gu=%d;pah=%d`,
 *  appending optional `;vrm=%.2f` / `;vrh=%d` only when non-default for backward compatibility).
 *  Zero heap allocations; always NUL-terminates when out_cap > 0 and returns
 *  the number of bytes written (excluding the trailing NUL). */
inline size_t SerializeToastConfig(const ToastConfig& cfg, char* out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return 0;
    const float clamped_zoom = ToastDetail::ClampF(cfg.zoom_scale, 0.50f, 3.0f);
    const int   clamped_max  = (cfg.max_visible >= 1) ? cfg.max_visible : 1;
    const float clamped_vrm  = ToastDetail::ClampF(cfg.vr_duration_multiplier, 1.0f, 10.0f);
    const bool  emit_vrm     = (std::fabs(clamped_vrm - 1.75f) > 0.005f);
    const bool  emit_vrh     = !cfg.show_vr_hold_button;

    int n = std::snprintf(
        out_buf, out_cap,
        "zoom=%.2f;max=%d;op=%d;pb=%d;gu=%d;pah=%d",
        static_cast<double>(clamped_zoom),
        clamped_max,
        cfg.force_opaque_backdrop ? 1 : 0,
        cfg.show_progress_bar ? 1 : 0,
        cfg.grow_upward ? 1 : 0,
        cfg.pause_all_on_hover ? 1 : 0);
    if (n < 0) {
        out_buf[0] = '\0';
        return 0;
    }
    size_t written = (static_cast<size_t>(n) < out_cap) ? static_cast<size_t>(n) : (out_cap - 1);
    if (emit_vrm && written + 1 < out_cap) {
        const int extra = std::snprintf(out_buf + written, out_cap - written, ";vrm=%.2f", static_cast<double>(clamped_vrm));
        if (extra > 0) {
            written = (written + static_cast<size_t>(extra) < out_cap) ? (written + static_cast<size_t>(extra)) : (out_cap - 1);
        }
    }
    if (emit_vrh && written + 1 < out_cap) {
        const int extra = std::snprintf(out_buf + written, out_cap - written, ";vrh=%d", cfg.show_vr_hold_button ? 1 : 0);
        if (extra > 0) {
            written = (written + static_cast<size_t>(extra) < out_cap) ? (written + static_cast<size_t>(extra)) : (out_cap - 1);
        }
    }
    out_buf[written] = '\0';
    return written;
}

/** Parses ToastConfig keys (`zoom`, `max`, `op`, `pb`, `gu`, `pah`, plus optional `vrm`, `vrh`)
 *  from a semicolon-delimited ASCII persistence string while silently ignoring any
 *  unknown or host-owned keys (e.g. `v=`, `anc=`, `mar=`, `pos=`, `vrp=`).
 *  Zero heap allocations. Returns true if at least one recognized key parsed. */
inline bool DeserializeToastConfig(const char* str, ToastConfig& cfg) {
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

        if (key_len == 4 && std::strncmp(tok_start, "zoom", 4) == 0) {
            float zs = 1.0f;
            if (ToastSerializeDetail::ParseFloatStrict(vbuf, zs) && zs >= 0.50f && zs <= 3.0f) {
                cfg.zoom_scale = zs;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "max", 3) == 0) {
            int mv = 1;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, mv) && mv >= 1 && mv <= 32) {
                cfg.max_visible = mv;
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "op", 2) == 0) {
            int iv = 1;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.force_opaque_backdrop = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "pb", 2) == 0) {
            int iv = 1;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.show_progress_bar = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "gu", 2) == 0) {
            int iv = 0;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.grow_upward = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "pah", 3) == 0) {
            int iv = 1;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.pause_all_on_hover = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "vrm", 3) == 0) {
            float mv = 1.75f;
            if (ToastSerializeDetail::ParseFloatStrict(vbuf, mv) && mv >= 1.0f && mv <= 10.0f) {
                cfg.vr_duration_multiplier = mv;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "vrh", 3) == 0) {
            int iv = 1;
            if (ToastSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.show_vr_hold_button = (iv != 0);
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

#endif // IMGUI_TOAST_H
#endif // !IMGEE_DISABLE_TOAST
