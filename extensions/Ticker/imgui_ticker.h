// ============================================================================
// ImGee Extension: Ephemeral Feed / Screencast Ticker (imgui_ticker.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone, domain-neutral Layer-2 ephemeral ticker and caption feed engine
// supporting four clean layouts/motion modes over one shared ring buffer:
//   1. ChipShift (HorizontalQueue)   -- oldest-left -> newest-right chips with
//                                       strictly zero scrollbar & tail fade.
//   2. SmoothSweep (HorizontalQueue) -- continuous right-to-left marquee scroll
//                                       at scroll_px_per_sec until exit-left.
//   3. CaptionRoll                   -- static wrapped lines (1..caption_max_lines),
//                                       rolling up and fading on TTL (ATC / dialog).
//   4. VerticalStack                 -- compact stacked rows honoring max_height,
//                                       max_visible_items, and newest_at_bottom.
//
// Core Design Guarantees:
//   - Per-instance ImGui::TickerFeed (zero global singletons; multiple plugins
//     or subsystems remain 100% isolated).
//   - Tail-only chronological coalescing: consecutive pushes sharing coalesce_key
//     within coalesce_window_sec coalesce cleanly into the immediately preceding
//     entry (Count: "x 2", "x 3" or HoldDuration: "0.8s", "1.4s") while any
//     interleaving command breaks coalescing to preserve exact chronological order.
//   - Wall-clock time only (caller-supplied now_sec >= 0, or ImGui::GetTime()
//     when now_sec < 0), plus hoverless VR laser-wand TTL stretch hook.
//   - Strictly 0-vertex idle when no live items match visible_categories.
//   - Zero XPLM / ImgWindow / imgui_internal.h dependencies -- compiles
//     standalone against pure upstream Dear ImGui (v1.84.2 through v1.92+).
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_TICKER
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_TICKER) && \
    !defined(CONTRIB_DISABLE_TICKER) && \
    !defined(IMGUI_DISABLE_TICKER)

#ifndef IMGUI_TICKER_H
#define IMGUI_TICKER_H
#define IMGEE_TICKER_DRAG_HANDLE_DEFINED        1
#define IMGEE_TICKER_SERIALIZE_DEFINED          1
#define IMGEE_TICKER_HOVERLESS_CALLBACK_DEFINED 1
#define IMGEE_TICKER_DISMISS_BUTTON_DEFINED     1
#define IMGEE_TICKER_CONFIG_BUTTON_DEFINED      1
#define IMGEE_TICKER_MIN_WIDTH_DEFINED          1
#define IMGEE_TICKER_PAUSE_BUTTON_DEFINED       1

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
#include <deque>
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
// 1. Public Enums, Item & Configuration Structs
// ============================================================================

enum class TickerLayout : int {
    VerticalStack = 0,
    HorizontalQueue
};

enum class TickerMotionMode : int {
    ChipShift = 0,
    SmoothSweep,
    CaptionRoll
};

enum class TickerRepeatStyle : int {
    Count = 0,
    HoldDuration
};

struct TickerItem {
    uint64_t          id            = 0;
    double            timestamp_sec = 0.0;
    double            last_bump_sec = 0.0;
    float             ttl_sec       = 4.0f;            // <= 0.0f = sticky until cleared
    uint32_t          category_mask = 0x01u;
    std::string       label;                           // Supports StyledText / <badge> / <kbd> when available
    std::string       detail;                          // Optional secondary detail (RenderHistoryLog / delayed tooltip)
    std::string       coalesce_key;                    // Consecutive tail-only coalescing key
    TickerRepeatStyle repeat_style  = TickerRepeatStyle::Count;
    int               repeat_count  = 1;
    ImVec4            accent_color  = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w == 0 uses active theme accent
};

struct TickerConfig {
    TickerLayout     layout                 = TickerLayout::HorizontalQueue;
    TickerMotionMode motion_mode            = TickerMotionMode::ChipShift;
    uint32_t         visible_categories     = 0xFFFFFFFFu;
    float            max_width              = 680.0f;
    float            max_height             = 220.0f;
    int              max_visible_items      = 12;
    int              caption_max_lines      = 3;
    float            scroll_px_per_sec      = 72.0f;
    float            fade_out_sec           = 0.60f;
    float            coalesce_window_sec    = 1.50f;
    bool             newest_at_bottom       = true;
    bool             pause_on_hover         = true;
    bool             force_opaque_backdrop  = true;
    bool             show_repeat_badge      = true;
    bool             show_drag_handle       = false;
    bool             show_dismiss_button    = true;
    bool             show_pause_button      = true;  // Inline [||]/[>] freeze toggle beside [X] (runtime pause state never persisted)
    bool             show_config_button     = false; // Optional [Gear] quick-config trigger beside [X]/[||] (runtime host flag, not persisted)
    bool             config_open            = false; // Input hint: highlights [Gear] & freezes live TTL + fade-out
    float            vr_duration_multiplier = 1.75f;
    float            zoom_scale             = 1.0f;
    float            min_width              = 0.0f;  // Optional unscaled minimum rendered strip width (0 = shrink-wrap)
};

// Host Hoverless-Pointer Query Hook (true strictly in VR laser-wand mode; false in 2D & 3D VR Mouse).
// Auto-wired by ImgWindow/contrib/imgee.h -> ImgWindow::IsUsingVrWand(); defaults to nullptr (2D behavior).
typedef bool (*TickerHostHoverlessPointerFn)();

namespace TickerDetail {
    inline TickerHostHoverlessPointerFn& GetTickerHostHoverlessPointerStorage() {
        static TickerHostHoverlessPointerFn s_Fn = nullptr;
        return s_Fn;
    }

    inline bool IsTickerHostHoverlessPointerActive() {
        const TickerHostHoverlessPointerFn fn = GetTickerHostHoverlessPointerStorage();
        return (fn != nullptr) && fn();
    }
} // namespace TickerDetail

inline void SetTickerHostHoverlessPointerCallback(TickerHostHoverlessPointerFn fn) {
    TickerDetail::GetTickerHostHoverlessPointerStorage() = fn;
}

inline TickerHostHoverlessPointerFn GetTickerHostHoverlessPointerCallback() {
    return TickerDetail::GetTickerHostHoverlessPointerStorage();
}

// ============================================================================
// 2. Internal Helpers (Compat, Theme Polarity, Markup Measurement, Underlay)
// ============================================================================

namespace TickerDetail {

    inline float ClampF(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    inline double ResolveTickerTime(double now_sec) {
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
        const ImVec4& txt = st.Colors[ImGuiCol_Text];
        const float txt_lum = 0.2126f * txt.x + 0.7152f * txt.y + 0.0722f * txt.z;
        if (txt_lum < 0.45f) {
            return true;
        }
        const ImVec4& pop = st.Colors[ImGuiCol_PopupBg];
        const float pop_lum = 0.2126f * pop.x + 0.7152f * pop.y + 0.0722f * pop.z;
        return (pop_lum > 0.60f && pop.w > 0.10f);
    }

    inline ImVec4 ResolveThemeAccent(bool light_theme) {
        const ImGuiStyle& st = ImGui::GetStyle();
        const ImVec4& cand = st.Colors[ImGuiCol_SliderGrabActive];
        if (cand.w > 0.25f) {
            return ImVec4(cand.x, cand.y, cand.z, 1.0f);
        }
        return light_theme ? ImVec4(0.15f, 0.43f, 0.88f, 1.00f)
                           : ImVec4(0.30f, 0.62f, 0.98f, 1.00f);
    }

    inline ImVec4 ResolveItemAccent(const TickerItem& item, bool light_theme) {
        if (item.accent_color.w > 0.0f) {
            return ImVec4(item.accent_color.x, item.accent_color.y, item.accent_color.z, 1.0f);
        }
        return ResolveThemeAccent(light_theme);
    }

    inline ImVec4 ResolveBackdropColor(bool light_theme, bool force_opaque) {
        const ImGuiStyle& st = ImGui::GetStyle();
        ImVec4 bg_f = st.Colors[ImGuiCol_PopupBg];
        const float bg_rgb_sum = bg_f.x + bg_f.y + bg_f.z;
        if (bg_rgb_sum < 0.05f && !light_theme) {
            bg_f = ImVec4(0.11f, 0.13f, 0.17f, 1.00f);
        } else if (light_theme && bg_rgb_sum < 1.50f) {
            bg_f = ImVec4(0.97f, 0.97f, 0.98f, 1.00f);
        }
        bg_f.w = force_opaque ? 1.00f : ClampF(bg_f.w, 0.35f, 1.00f);
        return bg_f;
    }

    inline void StrokeTickerLineCompat(ImDrawList* dl, const ImVec2& p0, const ImVec2& p1, ImU32 col, float thickness) {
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

    inline void DrawTickerDismissXGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "close", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float d  = sz * 0.28f;
        const float sw = (std::max)(1.3f, sz * 0.12f);
        StrokeTickerLineCompat(dl, ImVec2(center.x - d, center.y - d), ImVec2(center.x + d, center.y + d), col, sw);
        StrokeTickerLineCompat(dl, ImVec2(center.x + d, center.y - d), ImVec2(center.x - d, center.y + d), col, sw);
    }

    inline void DrawTickerConfigGearGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "gear", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float r_ring = sz * 0.25f;
        const float r_in   = sz * 0.29f;
        const float r_out  = sz * 0.43f;
        const float sw     = (std::max)(1.25f, sz * 0.11f);
        dl->AddCircle(center, r_ring, col, 16, sw);
        for (int i = 0; i < 8; ++i) {
            const float ang = static_cast<float>(i) * 0.7853981633974483f;
            const float ca  = std::cos(ang);
            const float sa  = std::sin(ang);
            StrokeTickerLineCompat(
                dl,
                ImVec2(center.x + ca * r_in,  center.y + sa * r_in),
                ImVec2(center.x + ca * r_out, center.y + sa * r_out),
                col, sw);
        }
    }

    inline void DrawTickerPauseGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        const ImVec2 tl(center.x - sz * 0.5f, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "pause", nullptr, true, nullptr)) {
            return;
        }
#endif
        const float bar_w = (std::max)(1.8f, std::round(sz * 0.22f));
        const float bar_h = std::round(sz * 0.66f);
        const float gap   = (std::max)(1.6f, std::round(sz * 0.18f));
        const float tot_w = bar_w * 2.0f + gap;
        const float x0    = std::floor(center.x - tot_w * 0.5f);
        const float y0    = std::floor(center.y - bar_h * 0.5f);
        const float r     = (std::min)(1.5f, bar_w * 0.35f);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + bar_w, y0 + bar_h), col, r);
        dl->AddRectFilled(ImVec2(x0 + bar_w + gap, y0), ImVec2(x0 + tot_w, y0 + bar_h), col, r);
    }

    inline void DrawTickerPlayGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        // Shift FA play triangle slightly right so its visual center of mass sits dead-center
        // (procedural vector "play" is already optically balanced inside its box)
        const bool using_fa = ImGui::GetPreferFontAwesomeIcons() &&
                              ImGui::Detail::ActiveFontHasPuaGlyph(0xF04Bu);
        const float opt_x = using_fa ? std::round(sz * 0.08f) : 0.0f;
        const ImVec2 tl(center.x - sz * 0.5f + opt_x, center.y - sz * 0.5f);
        if (ImGui::DrawIconUnified(dl, tl, sz, col, "play", nullptr, true, nullptr)) {
            return;
        }
#endif
        // Optically centered right-pointing play triangle
        const float x0 = center.x - sz * 0.23f;
        const float x1 = center.x + sz * 0.35f;
        const float hy = sz * 0.34f;
        dl->AddTriangleFilled(
            ImVec2(x0, center.y - hy),
            ImVec2(x0, center.y + hy),
            ImVec2(x1, center.y),
            col);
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

    inline bool BeginChildCompat(const char* str_id, const ImVec2& size, bool border, ImGuiWindowFlags flags = 0) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19100)
        return ImGui::BeginChild(str_id, size, border ? ImGuiChildFlags_Borders : ImGuiChildFlags_None, flags);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        return ImGui::BeginChild(str_id, size, border ? ImGuiChildFlags_Border : ImGuiChildFlags_None, flags);
#else
        return ImGui::BeginChild(str_id, size, border, flags);
#endif
    }

    inline bool IsTickerClipboardSupported() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19110)
        return ImGui::GetPlatformIO().Platform_SetClipboardTextFn != nullptr;
#else
        return ImGui::GetIO().SetClipboardTextFn != nullptr;
#endif
    }

    inline ImFont* ResolveTickerRegularFont() {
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

    struct ScopedTickerFontScale {
        bool  pushed_font        = false;
        bool  changed_scale      = false;
        bool  changed_scale_main = false;
        float prev_win_scale     = 1.0f;
        float prev_scale_main    = 1.0f;

        explicit ScopedTickerFontScale(ImFont* desired_font, float zoom_scale, bool apply_zoom = true) {
            const float eff_scale = ClampF(zoom_scale, 0.50f, 3.0f);
            ImFont* cur_font = ImGui::GetFont();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            ImGuiStyle& st = ImGui::GetStyle();
            prev_scale_main = st.FontScaleMain;
            if (apply_zoom && std::fabs(eff_scale - 1.0f) > 0.005f) {
                st.FontScaleMain   = prev_scale_main * eff_scale;
                changed_scale_main = true;
            }
            ImFont* target = desired_font ? desired_font : cur_font;
            if (changed_scale_main || (desired_font && desired_font != cur_font)) {
                const float base_sz = (target && target->LegacySize > 0.0f)
                    ? target->LegacySize
                    : ((st.FontSizeBase > 0.0f) ? st.FontSizeBase : 14.0f);
                // Keep base_sz unscaled: st.FontScaleMain applies eff_scale uniformly across
                // plain text, StyledText (<b>/<mono>/<big>/<small>/badges/icons), MarkdownExt,
                // and MeasureTickerLabelWidth without snapping back to 1.0x.
                ImGui::PushFont(target, base_sz);
                pushed_font = true;
            }
#else
            if (apply_zoom) {
                const float global_scale = (ImGui::GetIO().FontGlobalScale > 0.05f) ? ImGui::GetIO().FontGlobalScale : 1.0f;
                if (cur_font && cur_font->FontSize > 0.0f && ImGui::GetFontSize() > 0.0f) {
                    const float observed = ImGui::GetFontSize() / (cur_font->FontSize * global_scale);
                    if (observed > 0.05f && std::fabs(observed - eff_scale) > 0.005f) {
                        prev_win_scale = observed;
                        ImGui::SetWindowFontScale(eff_scale);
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

        ~ScopedTickerFontScale() {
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
    // a zoomed Ticker strip / history log so [X]/[Gear]/detail tooltips stay crisp at host scale.
    struct ScopedTickerTooltipHostScale {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        bool  restored          = false;
        float ticker_scale_main = 1.0f;

        explicit ScopedTickerTooltipHostScale(const ScopedTickerFontScale& scope) {
            if (scope.changed_scale_main) {
                ImGuiStyle& st    = ImGui::GetStyle();
                ticker_scale_main = st.FontScaleMain;
                st.FontScaleMain  = scope.prev_scale_main;
                ImGui::PushFont(nullptr, 0.0f);
                restored = true;
            }
        }

        ~ScopedTickerTooltipHostScale() {
            if (restored) {
                ImGui::GetStyle().FontScaleMain = ticker_scale_main;
                ImGui::PopFont();
            }
        }
#else
        explicit ScopedTickerTooltipHostScale(const ScopedTickerFontScale&) {}
#endif
    };

    inline bool IsXmlTagOpenChar(char c) {
        const unsigned char uc = static_cast<unsigned char>(c);
        return (std::isalpha(uc) != 0) || c == '/';
    }

    inline bool HasTickerMarkup(const std::string& s) {
        if (s.empty()) return false;
        const size_t n = s.size();
        for (size_t i = 0; i < n; ++i) {
            if (s[i] == '<' && i + 1 < n && IsXmlTagOpenChar(s[i + 1])) {
                if (s.find('>', i + 2) != std::string::npos) {
                    return true;
                }
            }
            if (s[i] == ':') {
                const bool boundary = (i == 0 || (!std::isalnum(static_cast<unsigned char>(s[i - 1])) && s[i - 1] != ':' && s[i - 1] != '\\'));
                if (!boundary) continue;
                for (size_t k = i + 1; k < n && (k - i) < 40 && s[k] != ' ' && s[k] != '\t' && s[k] != '\n' && s[k] != '\r'; ++k) {
                    if (s[k] == ':' && k > i + 1) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    inline bool TagNameEqualsIgnoreCase(const char* name_start, size_t name_len, const char* lit) {
        const size_t lit_len = std::strlen(lit);
        if (name_len != lit_len) return false;
        for (size_t i = 0; i < name_len; ++i) {
            if (std::tolower(static_cast<unsigned char>(name_start[i])) != static_cast<unsigned char>(lit[i])) {
                return false;
            }
        }
        return true;
    }

    // Strips recognized XML styling tags cleanly for plain-text fallback & Copy-All transcripts,
    // while preserving literal comparisons like "ALT < 2500".
    inline std::string StripXmlTagsPlain(const std::string& s) {
        if (s.empty()) return std::string();
        std::string out;
        out.reserve(s.size());
        const size_t n = s.size();
        for (size_t i = 0; i < n; ) {
            if (s[i] == '<' && i + 1 < n && IsXmlTagOpenChar(s[i + 1])) {
                const size_t gt = s.find('>', i + 2);
                if (gt != std::string::npos) {
                    i = gt + 1;
                    continue;
                }
            }
            out.push_back(s[i++]);
        }
        return out;
    }

    // Estimates single-line visual width of a TickerItem label, accounting for StyledText
    // capsule padding (<badge>/<pill>/<tag>/<kbd>/<key>) and inline <icon> width without
    // requiring MarkdownExt to be included.
    inline float MeasureTickerLabelWidth(const std::string& label, float scale) {
        if (label.empty()) return 0.0f;
        if (!HasTickerMarkup(label)) {
            return ImGui::CalcTextSize(label.c_str(), label.c_str() + label.size(), false).x;
        }
        const float font_sz = (std::max)(8.0f, ImGui::GetFontSize());
        std::string plain;
        plain.reserve(label.size());
        float extra_w = 0.0f;
        const size_t n = label.size();
        for (size_t i = 0; i < n; ) {
            if (label[i] == '<' && i + 1 < n && IsXmlTagOpenChar(label[i + 1])) {
                const size_t gt = label.find('>', i + 2);
                if (gt != std::string::npos) {
                    const bool closing = (label[i + 1] == '/');
                    size_t ns = i + (closing ? 2 : 1);
                    size_t ne = ns;
                    while (ne < gt && !std::isspace(static_cast<unsigned char>(label[ne])) &&
                           label[ne] != '=' && label[ne] != '/') {
                        ++ne;
                    }
                    const size_t tlen = ne - ns;
                    if (!closing && tlen > 0) {
                        const char* tn = label.c_str() + ns;
                        if (TagNameEqualsIgnoreCase(tn, tlen, "icon") || TagNameEqualsIgnoreCase(tn, tlen, "img")) {
                            extra_w += font_sz + 3.0f * scale;
                        } else if (TagNameEqualsIgnoreCase(tn, tlen, "badge") ||
                                   TagNameEqualsIgnoreCase(tn, tlen, "pill") ||
                                   TagNameEqualsIgnoreCase(tn, tlen, "tag") ||
                                   TagNameEqualsIgnoreCase(tn, tlen, "kbd") ||
                                   TagNameEqualsIgnoreCase(tn, tlen, "key") ||
                                   TagNameEqualsIgnoreCase(tn, tlen, "keycap")) {
                            extra_w += std::round(14.0f * scale);
                        }
                    }
                    i = gt + 1;
                    continue;
                }
            }
            plain.push_back(label[i++]);
        }
        const float text_w = plain.empty()
            ? 0.0f
            : ImGui::CalcTextSize(plain.c_str(), plain.c_str() + plain.size(), false).x;
        return text_w + extra_w;
    }

    inline void RenderTickerLabel(const std::string& label, bool wrap) {
        if (label.empty()) return;
        const bool rich = HasTickerMarkup(label);
        if (rich) {
#if defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
            if (wrap) {
                ImGui::StyledTextWrappedUnformatted(label.c_str(), label.c_str() + label.size());
            } else {
                ImGui::StyledTextUnformatted(label.c_str(), label.c_str() + label.size());
            }
            return;
#else
            const std::string plain = StripXmlTagsPlain(label);
            if (wrap) {
                ImGui::TextWrapped("%s", plain.c_str());
            } else {
                ImGui::TextUnformatted(plain.c_str(), plain.c_str() + plain.size());
            }
            return;
#endif
        }
        if (wrap) {
            ImGui::TextWrapped("%s", label.c_str());
        } else {
            ImGui::TextUnformatted(label.c_str(), label.c_str() + label.size());
        }
    }

    inline bool FormatRepeatBadgeText(const TickerItem& item, char* out_buf, size_t out_cap) {
        if (!out_buf || out_cap == 0) return false;
        out_buf[0] = '\0';
        if (item.repeat_style == TickerRepeatStyle::HoldDuration) {
            const double hold_sec = (item.last_bump_sec > item.timestamp_sec)
                ? (item.last_bump_sec - item.timestamp_sec)
                : 0.0;
            if (hold_sec >= 0.05 || item.repeat_count > 1) {
                const double shown = (hold_sec >= 0.05) ? hold_sec : 0.1;
                std::snprintf(out_buf, out_cap, "%.1fs", shown);
                return true;
            }
            return false;
        }
        if (item.repeat_count > 1) {
            std::snprintf(out_buf, out_cap, "x %d", item.repeat_count);
            return true;
        }
        return false;
    }

    inline float MeasureRepeatPillWidth(const char* badge_txt, float scale) {
        if (!badge_txt || !badge_txt[0]) return 0.0f;
        const float pad_x = std::round(5.0f * scale);
        return std::ceil(ImGui::CalcTextSize(badge_txt).x + pad_x * 2.0f);
    }

    inline void DrawRepeatPillInline(ImDrawList* dl, const ImVec2& pos, float pill_h,
                                     const char* badge_txt, const ImVec4& accent,
                                     bool light_theme, float scale, float alpha_mul) {
        if (!dl || !badge_txt || !badge_txt[0]) return;
        const float pad_x = std::round(5.0f * scale);
        const ImVec2 tsz  = ImGui::CalcTextSize(badge_txt);
        const float pill_w = std::ceil(tsz.x + pad_x * 2.0f);
        const ImVec2 p_min(std::floor(pos.x), std::floor(pos.y));
        const ImVec2 p_max(p_min.x + pill_w, p_min.y + pill_h);
        const float rounding = pill_h * 0.45f;

        ImVec4 bg_col = accent;
        bg_col.w = (light_theme ? 0.18f : 0.28f) * alpha_mul;
        ImVec4 bd_col = accent;
        bd_col.w = (light_theme ? 0.65f : 0.72f) * alpha_mul;
        ImVec4 fg_col = light_theme
            ? ImVec4(accent.x * 0.55f, accent.y * 0.55f, accent.z * 0.55f, alpha_mul)
            : ImVec4(0.95f, 0.97f, 1.00f, alpha_mul);

        dl->AddRectFilled(p_min, p_max, ImGui::GetColorU32(bg_col), rounding);
        AddRectCompat(dl, p_min, p_max, ImGui::GetColorU32(bd_col), rounding, 1.0f);
        const ImVec2 text_pos(
            std::floor(p_min.x + (pill_w - tsz.x) * 0.5f),
            std::floor(p_min.y + (pill_h - tsz.y) * 0.5f));
        dl->AddText(text_pos, ImGui::GetColorU32(fg_col), badge_txt);
    }

    inline int EstimateWrappedLines(const std::string& label, float wrap_w, float scale) {
        if (wrap_w <= 10.0f) return 1;
        const std::string plain = HasTickerMarkup(label) ? StripXmlTagsPlain(label) : label;
        if (plain.empty()) return 1;
        // Count explicit newlines and estimate word-wrapped line count per segment.
        int lines = 0;
        const float extra_pad = HasTickerMarkup(label) ? (MeasureTickerLabelWidth(label, scale) - ImGui::CalcTextSize(plain.c_str(), plain.c_str() + plain.size(), false).x) : 0.0f;
        const char* p = plain.c_str();
        const char* end = p + plain.size();
        bool first_seg = true;
        while (p <= end) {
            const char* nl = p;
            while (nl < end && *nl != '\n') ++nl;
            const float seg_w = ((nl > p) ? ImGui::CalcTextSize(p, nl, false).x : 0.0f) + (first_seg && extra_pad > 0.0f ? extra_pad : 0.0f);
            first_seg = false;
            const int seg_lines = (seg_w > wrap_w) ? static_cast<int>(std::ceil(seg_w / wrap_w)) : 1;
            lines += (std::max)(1, seg_lines);
            if (nl >= end) break;
            p = nl + 1;
        }
        return (std::max)(1, lines);
    }

    inline void FormatTimestampShort(double sec, char* out_buf, size_t out_cap) {
        if (!out_buf || out_cap == 0) return;
        const double clamped = (sec >= 0.0 && std::isfinite(sec)) ? sec : 0.0;
        const long long total_sec = static_cast<long long>(std::floor(clamped));
        const long long hours = total_sec / 3600;
        const long long mins  = (total_sec % 3600) / 60;
        const long long secs  = total_sec % 60;
        const int tenths      = static_cast<int>(std::floor((clamped - static_cast<double>(total_sec)) * 10.0)) % 10;
        if (hours > 0) {
            std::snprintf(out_buf, out_cap, "%02lld:%02lld:%02lld", hours, mins, secs);
        } else {
            std::snprintf(out_buf, out_cap, "%02lld:%02lld.%d", mins, secs, tenths);
        }
    }

    // Nesting-safe draw-list underlay scope (zero ImDrawListSplitter so nested StyledText
    // capsules/icons never assert when painting backdrops behind measured content).
    struct TickerUnderlayScope {
        ImDrawList* dl           = nullptr;
        int         fg_cmd_start = 0;
        int         fg_idx_start = 0;
        int         bg_cmd_start = 0;
        int         bg_idx_start = 0;

        explicit TickerUnderlayScope(ImDrawList* draw_list) : dl(draw_list) {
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

} // namespace TickerDetail

// ============================================================================
// 3. TickerFeed (Per-Plugin Ephemeral Feed Ring Buffer & Multi-Mode Renderer)
// ============================================================================

class TickerFeed {
public:
    TickerFeed() = default;
    explicit TickerFeed(size_t max_history)
        : m_max_history((max_history > 0) ? max_history : 1) {}
    ~TickerFeed() = default;

    /** Pushes an item onto the ticker feed.
     *  - Tail-only chronological coalescing: if coalesce_window_sec > 0 and item.coalesce_key
     *    is non-empty and matches ONLY the immediately preceding live entry (within
     *    coalesce_window_sec), updates that tail entry in place (refreshing TTL, updating
     *    last_bump_sec, and incrementing repeat_count for Count or tracking elapsed hold
     *    duration for HoldDuration) and returns its existing ID.
     *  - Any interleaving command with a different (or empty) coalesce_key breaks coalescing
     *    and appends a new entry to preserve exact chronological order. */
    uint64_t Push(TickerItem item, double now_sec = -1.0, float coalesce_window_sec = 1.50f) {
        const double now = TickerDetail::ResolveTickerTime(now_sec);
        if (item.repeat_count < 1) {
            item.repeat_count = 1;
        }

        const uint64_t eff_frozen_max_id = EffectiveFrozenMaxId();

        // Tail-only consecutive coalescing (never mutate a frozen visible entry in place)
        if (coalesce_window_sec > 0.0f && !item.coalesce_key.empty() && !m_history.empty()) {
            TickerEntry& tail = m_history.back();
            const bool tail_frozen = (eff_frozen_max_id > 0 && tail.item.id <= eff_frozen_max_id);
            const double since_bump = (now >= tail.item.last_bump_sec) ? (now - tail.item.last_bump_sec) : 0.0;
            const bool tail_live = !tail.live_cleared && !tail.sweep_exited && !IsExpiredAt(tail, now);
            if (!tail_frozen &&
                tail_live &&
                tail.item.coalesce_key == item.coalesce_key &&
                tail.item.category_mask == item.category_mask &&
                since_bump <= static_cast<double>(coalesce_window_sec)) {
                tail.item.last_bump_sec = now;
                tail.item.repeat_count += item.repeat_count;
                tail.item.repeat_style  = item.repeat_style;
                if (!item.label.empty()) {
                    tail.item.label = std::move(item.label);
                }
                if (!item.detail.empty()) {
                    tail.item.detail = std::move(item.detail);
                }
                if (item.accent_color.w > 0.0f) {
                    tail.item.accent_color = item.accent_color;
                }
                if (std::fabs(item.ttl_sec - tail.base_ttl_sec) > 1e-4f) {
                    tail.base_ttl_sec = item.ttl_sec;
                    tail.item.ttl_sec = item.ttl_sec;
                    tail.vr_extended  = false;
                }
                tail.elapsed_active = 0.0;
                tail.last_tick_at   = now;
                return tail.item.id;
            }
        }

        TickerEntry entry;
        entry.item                = std::move(item);
        entry.item.id             = ++m_next_id;
        entry.item.timestamp_sec  = now;
        entry.item.last_bump_sec  = now;
        entry.base_ttl_sec        = entry.item.ttl_sec;
        entry.last_tick_at        = now;
        entry.elapsed_active      = 0.0;
        entry.live_cleared        = false;
        entry.vr_extended         = false;
        entry.sweep_started       = false;
        entry.sweep_exited        = false;
        entry.sweep_x             = 0.0f;
        entry.sweep_width         = 0.0f;

        const uint64_t assigned_id   = entry.item.id;
        const uint32_t assigned_mask = entry.item.category_mask;
        m_history.push_back(std::move(entry));
        while (m_history.size() > m_max_history) {
            m_history.pop_front();
        }
        // Auto-reset freeze barrier cleanly if ring-buffer eviction purged all frozen entries
        if (m_user_paused && m_frozen_max_id > 0 &&
            (m_history.empty() || m_history.front().item.id > m_frozen_max_id)) {
            m_user_paused      = false;
            m_frozen_max_id    = 0;
            m_paused_new_count = 0;
        }
        if (m_user_paused && assigned_id > m_frozen_max_id &&
            (assigned_mask & m_last_visible_categories) != 0u) {
            ++m_paused_new_count;
        }
        return assigned_id;
    }

    /** Explicitly pauses or resumes live viewport updates via a high-water mark.
     *  - Pausing captures the current high-water mark so visible entries freeze in place
     *    while newcomers continue recording into History and increment PausedNewCount().
     *  - Resuming clears the freeze barrier and background counter cleanly. */
    void SetPaused(bool paused) {
        if (paused) {
            if (!m_user_paused) {
                m_user_paused      = true;
                m_frozen_max_id    = m_next_id;
                m_paused_new_count = 0;
            }
        } else {
            m_user_paused      = false;
            m_frozen_max_id    = 0;
            m_paused_new_count = 0;
        }
    }

    bool IsPaused() const {
        return m_user_paused;
    }

    void TogglePaused() {
        SetPaused(!m_user_paused);
    }

    /** Returns count of visible-category items pushed with id > m_frozen_max_id while user-paused. */
    size_t PausedNewCount() const {
        return m_user_paused ? m_paused_new_count : 0;
    }

    /** Hides all currently live items from the overlay while preserving full history. */
    void ClearLive(double now_sec = -1.0) {
        for (size_t i = 0; i < m_history.size(); ++i) {
            m_history[i].live_cleared = true;
            m_history[i].sweep_exited = true;
        }
        if (now_sec >= 0.0) {
            m_last_render_time = now_sec;
            m_has_render_time  = true;
        }
        ClearFreezeState();
        m_last_rendered_max_id    = 0;
        m_hovered_last_frame      = false;
        m_pause_active_last_frame = false;
        m_strip_press_active      = false;
        m_strip_clicked           = false;
        m_config_clicked          = false;
        m_last_drag_handle_rect   = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    /** Purges both live items and stored history. */
    void ClearHistory() {
        m_history.clear();
        ClearFreezeState();
        m_last_rendered_max_id    = 0;
        m_hovered_last_frame      = false;
        m_pause_active_last_frame = false;
        m_strip_press_active      = false;
        m_strip_clicked           = false;
        m_config_clicked          = false;
        m_has_render_time         = false;
        m_last_drag_handle_rect   = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    bool HasLiveItems(uint32_t category_mask = 0xFFFFFFFFu, double now_sec = -1.0) const {
        return LiveCount(category_mask, now_sec) > 0;
    }

    size_t LiveCount(uint32_t category_mask = 0xFFFFFFFFu, double now_sec = -1.0) const {
        const double now = TickerDetail::ResolveTickerTime(now_sec);
        size_t count = 0;
        for (size_t i = 0; i < m_history.size(); ++i) {
            if (IsLiveAt(m_history[i], category_mask, now)) {
                ++count;
            }
        }
        return count;
    }

    size_t HistoryCount() const {
        return m_history.size();
    }

    /** Returns local window coordinates (x0, y0, x1, y1) of the drag handle hit zone
     *  rendered during the most recent RenderOverlay() call, or (0, 0, 0, 0) when
     *  show_drag_handle is false or the strip was idle. */
    ImVec4 GetLastDragHandleRect() const {
        return m_last_drag_handle_rect;
    }

    /** Returns true if the user clicked the ticker strip body (clear of the drag handle,
     *  [X] dismiss button, and [Gear] config button) during the most recent RenderOverlay() call. */
    bool WasStripClicked() const {
        return m_strip_clicked;
    }

    /** Returns true if the user left-clicked the opt-in [Gear] quick-config button
     *  during the most recent RenderOverlay() call. */
    bool WasConfigClicked() const {
        return m_config_clicked;
    }

    /** Renders the live ephemeral ticker overlay into the current ImGui window.
     *  - Returns ImVec2(0, 0) and emits strictly 0 vertices when no live items match
     *    cfg.visible_categories.
     *  - Populates optional out_hit_rects with local window coords (min_x, min_y, max_x, max_y). */
    ImVec2 RenderOverlay(const TickerConfig& cfg,
                         double now_sec = -1.0,
                         std::vector<ImVec4>* out_hit_rects = nullptr) {
        if (out_hit_rects) {
            out_hit_rects->clear();
        }
        m_last_drag_handle_rect = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        m_strip_clicked         = false;
        m_config_clicked        = false;

        const double now = TickerDetail::ResolveTickerTime(now_sec);
        const uint64_t prev_rendered_max_id = m_last_rendered_max_id;
        const bool is_caption_mode = (cfg.motion_mode == TickerMotionMode::CaptionRoll);
        const bool is_vertical_mode = (!is_caption_mode && cfg.layout == TickerLayout::VerticalStack);
        const bool is_sweep_mode    = (!is_caption_mode && !is_vertical_mode &&
                                       cfg.motion_mode == TickerMotionMode::SmoothSweep);

        // 0. Hoverless VR laser-wand check: apply one-time vr_duration_multiplier inside RenderOverlay()
        //    (safe when Push() was called off-frame from a flight loop) before advancing TTLs.
        const bool  is_hoverless = TickerDetail::IsTickerHostHoverlessPointerActive();
        const float eff_vr_mult  = (cfg.vr_duration_multiplier > 1.0f) ? cfg.vr_duration_multiplier : 1.0f;
        if (is_hoverless && eff_vr_mult > 1.0f) {
            for (size_t i = 0; i < m_history.size(); ++i) {
                TickerEntry& e = m_history[i];
                if (!e.live_cleared && !e.sweep_exited && !e.vr_extended && e.item.ttl_sec > 0.0f) {
                    e.item.ttl_sec *= eff_vr_mult;
                    e.vr_extended = true;
                }
            }
        }

        m_last_visible_categories = cfg.visible_categories;

        uint64_t eff_frozen_max_id = EffectiveFrozenMaxId();

        // 1. Advance active TTL timers on live items:
        //    - When frozen (eff_frozen_max_id > 0), entries <= barrier freeze indefinitely while
        //      background newcomers (> barrier) age normally on wall-clock 'now' so resuming never
        //      floods the viewport with stale items.
        //    - When unfrozen, pause timers on hover (when pause_on_hover) or config_open.
        const bool hover_or_cfg_paused = cfg.config_open || (cfg.pause_on_hover && m_hovered_last_frame);
        m_pause_active_last_frame      = m_user_paused || hover_or_cfg_paused;
        for (size_t i = 0; i < m_history.size(); ++i) {
            TickerEntry& e = m_history[i];
            if (e.live_cleared || e.sweep_exited) {
                e.last_tick_at = now;
                continue;
            }
            if (e.item.ttl_sec > 0.0f) {
                const double dt = (now > e.last_tick_at) ? (now - e.last_tick_at) : 0.0;
                // In SmoothSweep mode, active sweeping utterances exit naturally off the left edge
                // rather than vanishing mid-sentence on a short TTL. Switching away from SmoothSweep
                // clears sweep_started so normal TTL expiry resumes cleanly.
                if (!is_sweep_mode && e.sweep_started) {
                    e.sweep_started = false;
                }
                const bool hold_for_sweep = is_sweep_mode && e.sweep_started && !e.sweep_exited;
                const bool entry_paused   = (eff_frozen_max_id > 0)
                    ? (e.item.id <= eff_frozen_max_id)
                    : hover_or_cfg_paused;
                if (!entry_paused && !hold_for_sweep) {
                    e.elapsed_active += dt;
                }
            } else if (!is_sweep_mode && e.sweep_started) {
                e.sweep_started = false;
            }
            e.last_tick_at = now;
        }

        // 2. Collect live candidate indices matching visible_categories (respecting freeze barrier).
        std::vector<size_t> live_indices;
        live_indices.reserve(m_history.size());
        auto collect_live = [&](uint64_t barrier) {
            live_indices.clear();
            for (size_t i = 0; i < m_history.size(); ++i) {
                const TickerEntry& e = m_history[i];
                if (e.live_cleared || e.sweep_exited) continue;
                if ((e.item.category_mask & cfg.visible_categories) == 0u) continue;
                if (barrier > 0 && e.item.id > barrier) continue;
                const bool active_sweep_alive = is_sweep_mode && e.sweep_started && !e.sweep_exited;
                if (!active_sweep_alive && IsExpiredAt(e, now)) continue;
                live_indices.push_back(i);
            }
        };
        collect_live(eff_frozen_max_id);
        if (eff_frozen_max_id > 0 && live_indices.empty()) {
            // Auto-reset safety: zero frozen entries remain -> clear freeze and fall through cleanly
            ClearFreezeState();
            eff_frozen_max_id = 0;
            collect_live(0);
        }

        // Recompute background arrival counter against current visible_categories while user-paused
        if (m_user_paused) {
            size_t new_cnt = 0;
            for (size_t i = 0; i < m_history.size(); ++i) {
                const TickerEntry& e = m_history[i];
                if (e.item.id > m_frozen_max_id &&
                    (e.item.category_mask & cfg.visible_categories) != 0u) {
                    ++new_cnt;
                }
            }
            m_paused_new_count = new_cnt;
        } else {
            m_paused_new_count = 0;
        }

        const bool timer_paused = (eff_frozen_max_id > 0) || hover_or_cfg_paused;

        const float raw_frame_dt = (m_has_render_time && now > m_last_render_time)
            ? static_cast<float>(now - m_last_render_time)
            : 0.0f;
        m_last_render_time = now;
        m_has_render_time  = true;

        if (live_indices.empty()) {
            m_hovered_last_frame      = false;
            m_pause_active_last_frame = false;
            m_strip_press_active      = false;
            m_last_rendered_max_id    = 0;
            return ImVec2(0.0f, 0.0f);
        }

        const float scale      = TickerDetail::ClampF(cfg.zoom_scale, 0.50f, 3.0f);
        const float eff_min_w  = (cfg.min_width > 0.0f) ? std::ceil(cfg.min_width * scale) : 0.0f;
        const int   max_vis    = (cfg.max_visible_items > 0) ? cfg.max_visible_items : 12;
        const bool  light_theme = TickerDetail::IsLightThemeActive();
        const ImGuiStyle& st   = ImGui::GetStyle();
        const ImVec2 win_pos   = ImGui::GetWindowPos();
        const ImVec2 start_pos = ImGui::GetCursorScreenPos();
        ImDrawList* dl         = ImGui::GetWindowDrawList();

        ImVec2 strip_min(std::floor(start_pos.x), std::floor(start_pos.y));
        ImVec2 strip_max = strip_min;
        ImVec2 grip_min(0.0f, 0.0f);
        ImVec2 grip_max(0.0f, 0.0f);
        bool   grip_valid      = false;
        bool   grip_hovered    = false;
        ImVec2 ctrl_origin(0.0f, 0.0f);
        float  ctrl_btn_sz_out = 0.0f;
        bool   ctrl_valid      = false;
        bool   dismiss_hovered     = false;
        bool   dismiss_clicked     = false;
        bool   pause_hovered       = false;
        bool   pause_clicked       = false;
        bool   paused_pill_hovered = false;
        bool   config_hovered      = false;
        bool   config_clicked      = false;
        uint64_t rendered_max_id   = 0;
        std::string hovered_detail;

        ImGui::PushID(static_cast<const void*>(this));
        {
            ImFont* const reg_font = TickerDetail::ResolveTickerRegularFont();
            TickerDetail::ScopedTickerFontScale font_scope(reg_font, scale);

            const float font_sz       = (std::max)(8.0f, ImGui::GetFontSize());
            const float line_h        = (std::max)(font_sz, ImGui::GetTextLineHeight());
            const float rounding      = std::round(6.0f * scale);
            const float ctrl_btn_sz   = std::round((std::max)(16.0f * scale, (std::min)(line_h + 2.0f * scale, 20.0f * scale)));
            const float ctrl_inner_gp = std::round(3.0f * scale);
            const float ctrl_pill_gp  = std::round(5.0f * scale);
            const float ctrl_end_gap  = std::round(5.0f * scale);
            char paused_new_buf[16]   = {};
            const bool show_paused_new_pill = m_user_paused && (m_paused_new_count > 0);
            float paused_new_pill_w   = 0.0f;
            const float paused_pill_h = std::round((std::min)(ctrl_btn_sz, line_h * 0.96f));
            if (show_paused_new_pill) {
                if (m_paused_new_count > 99) {
                    std::snprintf(paused_new_buf, sizeof(paused_new_buf), "+99+");
                } else {
                    std::snprintf(paused_new_buf, sizeof(paused_new_buf), "+%zu", m_paused_new_count);
                }
                paused_new_pill_w = TickerDetail::MeasureRepeatPillWidth(paused_new_buf, scale);
            }
            const int ctrl_btn_count =
                (cfg.show_dismiss_button ? 1 : 0) +
                (cfg.show_pause_button   ? 1 : 0) +
                (cfg.show_config_button  ? 1 : 0);
            const int ctrl_count = ctrl_btn_count + (show_paused_new_pill ? 1 : 0);
            const float base_ctrl_cluster_w = (ctrl_btn_count > 0)
                ? (static_cast<float>(ctrl_btn_count) * ctrl_btn_sz +
                   static_cast<float>(ctrl_btn_count - 1) * ctrl_inner_gp)
                : 0.0f;
            const float base_ctrl_res = (ctrl_btn_count > 0) ? (base_ctrl_cluster_w + ctrl_end_gap) : 0.0f;
            float ctrl_cluster_w = 0.0f;
            {
                bool has_prev_ctrl = false;
                if (cfg.show_dismiss_button) {
                    ctrl_cluster_w += ctrl_btn_sz;
                    has_prev_ctrl = true;
                }
                if (cfg.show_pause_button) {
                    if (has_prev_ctrl) ctrl_cluster_w += ctrl_inner_gp;
                    ctrl_cluster_w += ctrl_btn_sz;
                    has_prev_ctrl = true;
                }
                if (show_paused_new_pill) {
                    if (has_prev_ctrl) ctrl_cluster_w += ctrl_pill_gp;
                    ctrl_cluster_w += paused_new_pill_w;
                    has_prev_ctrl = true;
                }
                if (cfg.show_config_button) {
                    if (has_prev_ctrl) ctrl_cluster_w += show_paused_new_pill ? ctrl_pill_gp : ctrl_inner_gp;
                    ctrl_cluster_w += ctrl_btn_sz;
                }
            }
            const float left_ctrl_res       = (ctrl_count > 0) ? (ctrl_cluster_w + ctrl_end_gap) : 0.0f;
            const float paused_pill_extra_w = (std::max)(0.0f, left_ctrl_res - base_ctrl_res);
            const ImVec4 bg_f               = TickerDetail::ResolveBackdropColor(light_theme, cfg.force_opaque_backdrop);
            const ImVec4 border_col = ImVec4(
                st.Colors[ImGuiCol_Border].x,
                st.Colors[ImGuiCol_Border].y,
                st.Colors[ImGuiCol_Border].z,
                (std::max)(st.Colors[ImGuiCol_Border].w, 0.65f));

            // ----------------------------------------------------------------
            // Mode A: SmoothSweep (HorizontalQueue continuous right-to-left marquee)
            // ----------------------------------------------------------------
            if (is_sweep_mode) {
                const float strip_w     = (std::max)(eff_min_w, (std::max)(120.0f * scale, cfg.max_width * scale)) + paused_pill_extra_w;
                const float pad_x       = std::round(8.0f * scale);
                const float pad_y       = std::round(5.0f * scale);
                const float grip_w      = cfg.show_drag_handle ? std::round(14.0f * scale) : 0.0f;
                const float item_gap    = std::round(24.0f * scale);
                const float dot_r       = (std::max)(2.5f, std::round(3.0f * scale));
                const float dot_space   = dot_r * 2.0f + std::round(6.0f * scale);
                const float pill_gap    = std::round(6.0f * scale);
                const float pill_h      = std::round(line_h * 0.96f);
                const float content_h   = std::ceil((std::max)((std::max)(line_h + 4.0f * scale, pill_h + 2.0f * scale), (ctrl_count > 0) ? ctrl_btn_sz : 0.0f));
                const float strip_h     = std::ceil(pad_y * 2.0f + content_h);
                const float vp_x0       = strip_min.x + grip_w + pad_x + left_ctrl_res;
                const float vp_x1       = strip_min.x + strip_w - pad_x;
                const float vp_w        = (std::max)(24.0f, vp_x1 - vp_x0);

                // Clamp dt (100ms hitch protection) & freeze marquee when hovered + pause_on_hover.
                const float dt_sweep   = timer_paused ? 0.0f : TickerDetail::ClampF(raw_frame_dt, 0.0f, 0.10f);
                const float base_speed = (std::max)(8.0f, cfg.scroll_px_per_sec) * scale;
                const float eff_speed  = (is_hoverless && eff_vr_mult > 1.0f) ? (base_speed / eff_vr_mult) : base_speed;

                // Advance active sweeping utterances and queue newcomers cleanly after trailing edge.
                bool  has_prev_active = false;
                float prev_end        = 0.0f;
                std::vector<size_t> visible_sweep;
                visible_sweep.reserve(live_indices.size());

                for (size_t li = 0; li < live_indices.size(); ++li) {
                    TickerEntry& e = m_history[live_indices[li]];
                    char badge_buf[32];
                    const bool has_badge = cfg.show_repeat_badge &&
                        TickerDetail::FormatRepeatBadgeText(e.item, badge_buf, sizeof(badge_buf));
                    const float label_w = TickerDetail::MeasureTickerLabelWidth(e.item.label, scale);
                    const float badge_w = has_badge ? (pill_gap + TickerDetail::MeasureRepeatPillWidth(badge_buf, scale)) : 0.0f;
                    e.sweep_width = std::ceil(dot_space + label_w + badge_w);

                    if (!e.sweep_started) {
                        e.sweep_started = true;
                        if (has_prev_active) {
                            e.sweep_x = (std::max)(vp_w, prev_end + item_gap);
                        } else {
                            // Start leading edge just inside the right edge so Frame 0 immediately shows motion entry.
                            e.sweep_x = (std::max)(0.0f, vp_w - (std::min)(24.0f * scale, vp_w * 0.15f));
                        }
                    } else {
                        e.sweep_x -= eff_speed * dt_sweep;
                    }

                    if (e.sweep_x + e.sweep_width <= 0.0f) {
                        e.sweep_exited = true;
                        e.live_cleared = true;
                        continue;
                    }

                    has_prev_active = true;
                    prev_end        = e.sweep_x + e.sweep_width;
                    visible_sweep.push_back(live_indices[li]);
                }

                if (visible_sweep.empty()) {
                    // All utterances just swept off-left -> strictly 0 vertices!
                    m_hovered_last_frame      = false;
                    m_pause_active_last_frame = false;
                    m_strip_press_active      = false;
                    strip_max = strip_min;
                } else {
                    strip_max = ImVec2(strip_min.x + strip_w, strip_min.y + strip_h);
                    if (cfg.show_drag_handle) {
                        grip_min   = strip_min;
                        grip_max   = ImVec2(strip_min.x + grip_w, strip_max.y);
                        grip_valid = true;
                        grip_hovered = ImGui::IsMouseHoveringRect(grip_min, grip_max, true);
                    }
                    if (ctrl_count > 0) {
                        ctrl_origin     = ImVec2(std::floor(strip_min.x + grip_w + pad_x),
                                                 std::floor(strip_min.y + (strip_h - ctrl_btn_sz) * 0.5f));
                        ctrl_btn_sz_out = ctrl_btn_sz;
                        ctrl_valid      = true;
                    }

                    if (dl) {
                        dl->AddRectFilled(strip_min, strip_max, ImGui::GetColorU32(bg_f), rounding);
                        TickerDetail::AddRectCompat(dl, strip_min, strip_max, ImGui::GetColorU32(border_col), rounding, 1.0f);

                        // Draw left-edge vertical grip pill when enabled
                        if (grip_valid) {
                            const float pw = (std::max)(2.5f, std::round(3.0f * scale));
                            const float ph = (std::max)(8.0f, (std::min)(std::round(16.0f * scale), strip_h - 10.0f * scale));
                            const float px = std::floor((grip_min.x + grip_max.x - pw) * 0.5f);
                            const float py = std::floor((grip_min.y + grip_max.y - ph) * 0.5f);
                            ImVec4 pcol = light_theme
                                ? ImVec4(0.18f, 0.20f, 0.24f, grip_hovered ? 0.62f : 0.28f)
                                : ImVec4(0.92f, 0.94f, 0.98f, grip_hovered ? 0.65f : 0.28f);
                            dl->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + ph), ImGui::GetColorU32(pcol), pw * 0.5f);
                        }
                    }

                    // Clipped marquee viewport in a zero-padding, zero-scrollbar, NoInputs child
                    // so long utterances never expand the parent window's ScrollMax.x or AutoResize bounds.
                    const float vp_h = (std::max)(4.0f, strip_h - 2.0f);
                    ImGui::SetCursorScreenPos(ImVec2(vp_x0, strip_min.y + 1.0f));
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
                    const ImGuiWindowFlags sweep_child_flags =
                        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoInputs;
                    if (TickerDetail::BeginChildCompat("##tk_sweep_vp", ImVec2(vp_w, vp_h), false, sweep_child_flags)) {
                        TickerDetail::ScopedTickerFontScale child_font_scope(reg_font, 1.0f, false);
                        ImDrawList* cdl    = ImGui::GetWindowDrawList();
                        const float text_y = std::floor(strip_min.y + (strip_h - line_h) * 0.5f);
                        const float dot_cy = strip_min.y + strip_h * 0.5f;

                        for (size_t vi = 0; vi < visible_sweep.size(); ++vi) {
                            const TickerEntry& e = m_history[visible_sweep[vi]];
                            if (e.sweep_x > vp_w || (e.sweep_x + e.sweep_width) < 0.0f) {
                                continue;
                            }
                            const float draw_x = vp_x0 + e.sweep_x;
                            const ImVec4 acc   = TickerDetail::ResolveItemAccent(e.item, light_theme);

                            if (cdl) {
                                cdl->AddCircleFilled(ImVec2(draw_x + dot_r, dot_cy), dot_r, ImGui::GetColorU32(acc), 10);
                            }

                            ImGui::SetCursorScreenPos(ImVec2(draw_x + dot_space, text_y));
                            ImGui::BeginGroup();
                            if (e.item.label.empty()) {
                                ImGui::Dummy(ImVec2(0.0f, line_h));
                            } else {
                                TickerDetail::RenderTickerLabel(e.item.label, false);
                            }
                            ImGui::EndGroup();
                            const ImVec2 lbl_max = ImGui::GetItemRectMax();

                            char badge_buf[32];
                            if (cdl && cfg.show_repeat_badge &&
                                TickerDetail::FormatRepeatBadgeText(e.item, badge_buf, sizeof(badge_buf))) {
                                const float py = std::floor(strip_min.y + (strip_h - pill_h) * 0.5f);
                                TickerDetail::DrawRepeatPillInline(
                                    cdl, ImVec2(lbl_max.x + pill_gap, py), pill_h,
                                    badge_buf, acc, light_theme, scale, 1.0f);
                            }

                            if (!e.item.detail.empty() && !grip_hovered &&
                                ImGui::IsMouseHoveringRect(
                                    ImVec2((std::max)(vp_x0, draw_x), strip_min.y),
                                    ImVec2((std::min)(vp_x1, draw_x + e.sweep_width), strip_max.y), true)) {
                                hovered_detail = e.item.detail;
                            }
                        }

                        // Subtle edge feathering over marquee viewport edges
                        const float feather_w = (std::min)(std::round(12.0f * scale), vp_w * 0.15f);
                        if (cdl && feather_w >= 2.0f) {
                            const ImU32 solid_bg = ImGui::GetColorU32(bg_f);
                            const ImU32 clear_bg = ImGui::GetColorU32(ImVec4(bg_f.x, bg_f.y, bg_f.z, 0.0f));
                            cdl->AddRectFilledMultiColor(
                                ImVec2(vp_x0, strip_min.y + 1.0f),
                                ImVec2(vp_x0 + feather_w, strip_max.y - 1.0f),
                                solid_bg, clear_bg, clear_bg, solid_bg);
                            cdl->AddRectFilledMultiColor(
                                ImVec2(vp_x1 - feather_w, strip_min.y + 1.0f),
                                ImVec2(vp_x1, strip_max.y - 1.0f),
                                clear_bg, solid_bg, solid_bg, clear_bg);
                        }
                    }
                    ImGui::EndChild();
                    ImGui::PopStyleVar();
                }
            }
            // ----------------------------------------------------------------
            // Mode B: ChipShift (HorizontalQueue discrete chips, zero scrollbar)
            // ----------------------------------------------------------------
            else if (!is_caption_mode && !is_vertical_mode) {
                const float max_w       = (std::max)(eff_min_w, (std::max)(120.0f * scale, cfg.max_width * scale));
                const float outer_pad_x = std::round(7.0f * scale);
                const float outer_pad_y = std::round(5.0f * scale);
                const float grip_w      = cfg.show_drag_handle ? std::round(14.0f * scale) : 0.0f;
                const float chip_pad_x  = std::round(7.0f * scale);
                const float chip_pad_y  = std::round(3.0f * scale);
                const float chip_gap    = std::round(6.0f * scale);
                const float dot_r       = (std::max)(2.5f, std::round(3.0f * scale));
                const float dot_space   = dot_r * 2.0f + std::round(5.0f * scale);
                const float pill_gap    = std::round(5.0f * scale);
                const float pill_h      = std::round(line_h * 0.92f);
                const float chip_h      = std::ceil((std::max)((std::max)(line_h + chip_pad_y * 2.0f, pill_h + chip_pad_y * 2.0f), (ctrl_count > 0) ? ctrl_btn_sz : 0.0f));
                const float strip_h     = std::ceil(outer_pad_y * 2.0f + chip_h);
                const float avail_w     = (std::max)(36.0f, max_w - outer_pad_x * 2.0f - grip_w - base_ctrl_res);

                // Cap candidate slice to newest max_vis live items
                const size_t cand_start = (live_indices.size() > static_cast<size_t>(max_vis))
                    ? (live_indices.size() - static_cast<size_t>(max_vis))
                    : 0;

                struct MeasuredChip {
                    size_t hist_idx  = 0;
                    float  width     = 0.0f;
                    float  alpha     = 1.0f;
                    bool   has_badge = false;
                    char   badge_txt[32] = {};
                };

                // Walk backward newest-to-oldest within avail_w
                std::vector<MeasuredChip> chosen_rev;
                float used_w = 0.0f;
                for (size_t k = live_indices.size(); k > cand_start; --k) {
                    const size_t hidx = live_indices[k - 1];
                    const TickerEntry& e = m_history[hidx];

                    MeasuredChip mc;
                    mc.hist_idx  = hidx;
                    mc.alpha     = ComputeItemAlpha(e, cfg, timer_paused);
                    mc.has_badge = cfg.show_repeat_badge &&
                        TickerDetail::FormatRepeatBadgeText(e.item, mc.badge_txt, sizeof(mc.badge_txt));

                    const float lbl_w = TickerDetail::MeasureTickerLabelWidth(e.item.label, scale);
                    const float bdg_w = mc.has_badge
                        ? (pill_gap + TickerDetail::MeasureRepeatPillWidth(mc.badge_txt, scale))
                        : 0.0f;
                    const float raw_cw = std::ceil(chip_pad_x * 2.0f + dot_space + lbl_w + bdg_w);
                    mc.width = (std::min)(raw_cw, avail_w);

                    if (chosen_rev.empty()) {
                        chosen_rev.push_back(mc);
                        used_w = mc.width;
                    } else if (used_w + chip_gap + mc.width <= avail_w) {
                        chosen_rev.push_back(mc);
                        used_w += chip_gap + mc.width;
                    } else {
                        break;
                    }
                }

                const float strip_w = (std::max)(eff_min_w, (std::min)(max_w + paused_pill_extra_w, std::ceil(grip_w + outer_pad_x * 2.0f + left_ctrl_res + used_w)));
                strip_max = ImVec2(strip_min.x + strip_w, strip_min.y + strip_h);
                if (cfg.show_drag_handle) {
                    grip_min     = strip_min;
                    grip_max     = ImVec2(strip_min.x + grip_w, strip_max.y);
                    grip_valid   = true;
                    grip_hovered = ImGui::IsMouseHoveringRect(grip_min, grip_max, true);
                }
                if (ctrl_count > 0) {
                    ctrl_origin     = ImVec2(std::floor(strip_min.x + grip_w + outer_pad_x),
                                             std::floor(strip_min.y + (strip_h - ctrl_btn_sz) * 0.5f));
                    ctrl_btn_sz_out = ctrl_btn_sz;
                    ctrl_valid      = true;
                }

                TickerDetail::TickerUnderlayScope strip_underlay(dl);

                if (dl && grip_valid) {
                    const float pw = (std::max)(2.5f, std::round(3.0f * scale));
                    const float ph = (std::max)(8.0f, (std::min)(std::round(16.0f * scale), strip_h - 10.0f * scale));
                    const float px = std::floor((grip_min.x + grip_max.x - pw) * 0.5f);
                    const float py = std::floor((grip_min.y + grip_max.y - ph) * 0.5f);
                    ImVec4 pcol = light_theme
                        ? ImVec4(0.18f, 0.20f, 0.24f, grip_hovered ? 0.62f : 0.28f)
                        : ImVec4(0.92f, 0.94f, 0.98f, grip_hovered ? 0.65f : 0.28f);
                    dl->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + ph), ImGui::GetColorU32(pcol), pw * 0.5f);
                }

                // Draw oldest-left -> newest-right
                float cur_x = strip_min.x + grip_w + outer_pad_x + left_ctrl_res;
                const float chip_y0 = strip_min.y + outer_pad_y;
                const float chip_r  = std::round(4.0f * scale);

                for (size_t ri = chosen_rev.size(); ri > 0; --ri) {
                    const MeasuredChip& mc = chosen_rev[ri - 1];
                    const TickerEntry& e   = m_history[mc.hist_idx];
                    const ImVec4 acc       = TickerDetail::ResolveItemAccent(e.item, light_theme);

                    const ImVec2 c_min(std::floor(cur_x), std::floor(chip_y0));
                    const ImVec2 c_max(c_min.x + mc.width, c_min.y + chip_h);

                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * mc.alpha);
                    {
                        TickerDetail::TickerUnderlayScope chip_underlay(dl);
                        if (dl) {
                            dl->PushClipRect(c_min, c_max, true);
                            ImVec4 dot_col = acc;
                            dot_col.w = mc.alpha;
                            dl->AddCircleFilled(
                                ImVec2(c_min.x + chip_pad_x + dot_r, (c_min.y + c_max.y) * 0.5f),
                                dot_r, ImGui::GetColorU32(dot_col), 10);
                        }

                        const float txt_x = c_min.x + chip_pad_x + dot_space;
                        const float txt_y = std::floor(c_min.y + (chip_h - line_h) * 0.5f);
                        ImGui::SetCursorScreenPos(ImVec2(txt_x, txt_y));
                        ImGui::BeginGroup();
                        if (e.item.label.empty()) {
                            ImGui::Dummy(ImVec2(0.0f, line_h));
                        } else {
                            TickerDetail::RenderTickerLabel(e.item.label, false);
                        }
                        ImGui::EndGroup();
                        const ImVec2 lbl_max = ImGui::GetItemRectMax();

                        if (dl && mc.has_badge) {
                            const float bx = (std::min)(lbl_max.x + pill_gap,
                                c_max.x - chip_pad_x - TickerDetail::MeasureRepeatPillWidth(mc.badge_txt, scale));
                            const float by = std::floor(c_min.y + (chip_h - pill_h) * 0.5f);
                            TickerDetail::DrawRepeatPillInline(
                                dl, ImVec2((std::max)(txt_x, bx), by), pill_h,
                                mc.badge_txt, acc, light_theme, scale, mc.alpha);
                        }

                        if (dl) {
                            dl->PopClipRect();
                            chip_underlay.BeginBackground();
                            ImVec4 chip_bg = light_theme
                                ? ImVec4(0.90f, 0.92f, 0.96f, 0.92f * mc.alpha)
                                : ImVec4(0.18f, 0.21f, 0.27f, 0.92f * mc.alpha);
                            ImVec4 chip_bd = acc;
                            chip_bd.w = (light_theme ? 0.45f : 0.55f) * mc.alpha;
                            dl->AddRectFilled(c_min, c_max, ImGui::GetColorU32(chip_bg), chip_r);
                            TickerDetail::AddRectCompat(dl, c_min, c_max, ImGui::GetColorU32(chip_bd), chip_r, 1.0f);
                            chip_underlay.EndUnderlay();
                        }
                    }
                    ImGui::PopStyleVar();

                    if (!e.item.detail.empty() && !grip_hovered && ImGui::IsMouseHoveringRect(c_min, c_max, true)) {
                        hovered_detail = e.item.detail;
                    }

                    cur_x += mc.width + chip_gap;
                }

                if (dl) {
                    strip_underlay.BeginBackground();
                    dl->AddRectFilled(strip_min, strip_max, ImGui::GetColorU32(bg_f), rounding);
                    TickerDetail::AddRectCompat(dl, strip_min, strip_max, ImGui::GetColorU32(border_col), rounding, 1.0f);
                    strip_underlay.EndUnderlay();
                }
            }
            // ----------------------------------------------------------------
            // Mode C: CaptionRoll (Static wrapped lines 1..caption_max_lines)
            // Mode D: VerticalStack (Compact stacked rows capped by max_height)
            // ----------------------------------------------------------------
            else {
                const float max_w          = (std::max)(eff_min_w, (std::max)(160.0f * scale, cfg.max_width * scale));
                const float min_w          = (std::max)(eff_min_w, (std::min)(max_w, (is_caption_mode ? 220.0f : 180.0f) * scale));
                const float pad_x          = std::round(10.0f * scale);
                const float pad_y          = std::round(7.0f * scale);
                const float grip_top_extra = cfg.show_drag_handle ? std::round(6.0f * scale) : 0.0f;
                const float stripe_w       = std::round(3.0f * scale);
                const float stripe_gap     = std::round(7.0f * scale);
                const float row_gap        = std::round((is_caption_mode ? 3.0f : 4.0f) * scale);
                const float pill_gap       = std::round(6.0f * scale);
                const float pill_h         = std::round(line_h * 0.90f);
                const float line_step_h    = (std::max)(line_h, ImGui::GetTextLineHeightWithSpacing());
                const int   max_cap_lines  = (cfg.caption_max_lines >= 1) ? cfg.caption_max_lines : 3;
                const float max_h_budget   = is_caption_mode
                    ? std::ceil(pad_y * 2.0f + grip_top_extra + static_cast<float>(max_cap_lines) * line_step_h +
                                static_cast<float>((std::max)(0, max_cap_lines - 1)) * row_gap + 2.0f * scale)
                    : (std::max)(40.0f * scale, cfg.max_height * scale);

                const size_t cand_start = (live_indices.size() > static_cast<size_t>(max_vis))
                    ? (live_indices.size() - static_cast<size_t>(max_vis))
                    : 0;

                // Measure natural width so box shrink-wraps up to max_w
                float natural_inner_w = 0.0f;
                for (size_t k = cand_start; k < live_indices.size(); ++k) {
                    const TickerEntry& e = m_history[live_indices[k]];
                    char bbuf[32];
                    const bool hb = cfg.show_repeat_badge && TickerDetail::FormatRepeatBadgeText(e.item, bbuf, sizeof(bbuf));
                    const float lw = TickerDetail::MeasureTickerLabelWidth(e.item.label, scale) +
                                     (hb ? (pill_gap + TickerDetail::MeasureRepeatPillWidth(bbuf, scale)) : 0.0f);
                    if (lw > natural_inner_w) natural_inner_w = lw;
                }
                const float box_w = TickerDetail::ClampF(
                    std::ceil(pad_x * 2.0f + left_ctrl_res + stripe_w + stripe_gap + natural_inner_w + 4.0f * scale),
                    min_w, max_w + paused_pill_extra_w);
                const float stripe_x      = strip_min.x + pad_x + left_ctrl_res;
                const float content_x     = stripe_x + stripe_w + stripe_gap;
                const float content_max_x = strip_min.x + box_w - pad_x;
                const float wrap_w        = (std::max)(40.0f, content_max_x - content_x);

                // Select visible rows walking newest-to-oldest within line / height budget
                std::vector<size_t> selected_rev;
                int   used_lines = 0;
                float used_h     = pad_y * 2.0f + grip_top_extra;

                for (size_t k = live_indices.size(); k > cand_start; --k) {
                    const size_t hidx = live_indices[k - 1];
                    const TickerEntry& e = m_history[hidx];
                    const int est_lines = TickerDetail::EstimateWrappedLines(e.item.label, wrap_w, scale);
                    const float est_row_h = static_cast<float>(est_lines) * line_step_h;

                    if (is_caption_mode) {
                        if (selected_rev.empty()) {
                            selected_rev.push_back(hidx);
                            used_lines = est_lines;
                        } else if (used_lines + est_lines <= max_cap_lines) {
                            selected_rev.push_back(hidx);
                            used_lines += est_lines;
                        } else {
                            break;
                        }
                    } else {
                        const float added_h = est_row_h + (selected_rev.empty() ? 0.0f : row_gap);
                        if (selected_rev.empty() || (used_h + added_h <= max_h_budget)) {
                            selected_rev.push_back(hidx);
                            used_h += added_h;
                        } else {
                            break;
                        }
                    }
                }

                // Order top-to-bottom honoring cfg.newest_at_bottom
                std::vector<size_t> draw_order;
                draw_order.reserve(selected_rev.size());
                if (cfg.newest_at_bottom) {
                    for (size_t ri = selected_rev.size(); ri > 0; --ri) {
                        draw_order.push_back(selected_rev[ri - 1]);
                    }
                } else {
                    draw_order = selected_rev;
                }

                // Optional top-center drag handle (mirrors ToastManager geometry, kept clear of left [X] / [Gear])
                if (cfg.show_drag_handle) {
                    const float grip_hit_h = std::round(11.0f * scale);
                    const float pill_w     = std::round(36.0f * scale);
                    const float min_gx     = (ctrl_count > 0) ? (strip_min.x + pad_x + ctrl_cluster_w + 4.0f * scale) : (strip_min.x + pad_x);
                    const float max_gx     = strip_min.x + box_w - pad_x;
                    if (max_gx > min_gx + 12.0f * scale) {
                        const float avail_gw  = max_gx - min_gx;
                        const float eff_hit_w = (std::min)(avail_gw, (std::max)(pill_w + 24.0f * scale, (std::min)(box_w * 0.50f, 96.0f * scale)));
                        float gx0 = strip_min.x + (box_w - eff_hit_w) * 0.5f;
                        if (gx0 < min_gx) gx0 = min_gx;
                        if (gx0 + eff_hit_w > max_gx) gx0 = max_gx - eff_hit_w;
                        grip_min     = ImVec2(std::floor(gx0), strip_min.y);
                        grip_max     = ImVec2(std::ceil(gx0 + eff_hit_w), strip_min.y + grip_hit_h);
                        grip_valid   = true;
                        grip_hovered = ImGui::IsMouseHoveringRect(grip_min, grip_max, true);
                    }
                }
                if (ctrl_count > 0) {
                    ctrl_origin     = ImVec2(std::floor(strip_min.x + pad_x),
                                             std::floor(strip_min.y + pad_y + grip_top_extra));
                    ctrl_btn_sz_out = ctrl_btn_sz;
                    ctrl_valid      = true;
                }

                TickerDetail::TickerUnderlayScope box_underlay(dl);

                if (dl && grip_valid) {
                    const float pw = (std::min)(std::round(36.0f * scale), (grip_max.x - grip_min.x) - 4.0f * scale);
                    const float ph = (std::max)(2.5f, std::round(3.0f * scale));
                    if (pw >= 8.0f) {
                        const float px0 = std::floor((grip_min.x + grip_max.x - pw) * 0.5f);
                        const float py0 = std::floor(strip_min.y + std::round(4.0f * scale));
                        ImVec4 pcol = light_theme
                            ? ImVec4(0.18f, 0.20f, 0.24f, grip_hovered ? 0.58f : 0.26f)
                            : ImVec4(0.92f, 0.94f, 0.98f, grip_hovered ? 0.62f : 0.26f);
                        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), ImGui::GetColorU32(pcol), ph * 0.5f);
                    }
                }

                const float clip_bot_y = strip_min.y + max_h_budget;
                if (dl) {
                    dl->PushClipRect(strip_min, ImVec2(strip_min.x + box_w, clip_bot_y), true);
                }

                const float content_top_y = strip_min.y + pad_y + grip_top_extra;
                float single_row_y_offset = 0.0f;
                if (draw_order.size() == 1 && ctrl_count > 0 && ctrl_btn_sz > line_h) {
                    const TickerEntry& e0 = m_history[draw_order[0]];
                    char bbuf0[32];
                    const bool hb0 = cfg.show_repeat_badge &&
                        TickerDetail::FormatRepeatBadgeText(e0.item, bbuf0, sizeof(bbuf0));
                    const float bres0 = hb0
                        ? (pill_gap + TickerDetail::MeasureRepeatPillWidth(bbuf0, scale))
                        : 0.0f;
                    const float row0_wrap_w = (std::max)(32.0f, (content_max_x - bres0) - content_x);
                    if (TickerDetail::EstimateWrappedLines(e0.item.label, row0_wrap_w, scale) <= 1) {
                        single_row_y_offset = std::floor((ctrl_btn_sz - line_h) * 0.5f);
                    }
                }

                float cur_y        = content_top_y + single_row_y_offset;
                float first_row_y0 = std::floor(cur_y);
                float first_row_y1 = first_row_y0 + line_h;
                for (size_t di = 0; di < draw_order.size(); ++di) {
                    const TickerEntry& e = m_history[draw_order[di]];
                    const float item_alpha = ComputeItemAlpha(e, cfg, timer_paused);
                    const ImVec4 acc = TickerDetail::ResolveItemAccent(e.item, light_theme);

                    char badge_buf[32];
                    const bool has_badge = cfg.show_repeat_badge &&
                        TickerDetail::FormatRepeatBadgeText(e.item, badge_buf, sizeof(badge_buf));
                    const float badge_reserve = has_badge
                        ? (pill_gap + TickerDetail::MeasureRepeatPillWidth(badge_buf, scale))
                        : 0.0f;
                    const float row_wrap_max_x = (std::max)(content_x + 32.0f, content_max_x - badge_reserve);

                    const float row_y0 = std::floor(cur_y);
                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * item_alpha);
                    ImGui::SetCursorScreenPos(ImVec2(content_x, row_y0));
                    ImGui::BeginGroup();
                    ImGui::PushTextWrapPos(row_wrap_max_x - win_pos.x);
                    if (e.item.label.empty()) {
                        ImGui::Dummy(ImVec2(0.0f, line_h));
                    } else {
                        TickerDetail::RenderTickerLabel(e.item.label, true);
                    }
                    ImGui::PopTextWrapPos();
                    ImGui::EndGroup();
                    ImGui::PopStyleVar();

                    const ImVec2 row_rect_max = ImGui::GetItemRectMax();
                    const float row_y1 = (std::max)(row_y0 + line_h, std::ceil(row_rect_max.y));
                    if (di == 0) {
                        first_row_y0 = row_y0;
                        first_row_y1 = row_y1;
                    }

                    if (dl) {
                        // Crisp left accent bar per utterance/row
                        ImVec4 bar_col = acc;
                        bar_col.w = item_alpha;
                        dl->AddRectFilled(
                            ImVec2(stripe_x, row_y0 + 1.0f),
                            ImVec2(stripe_x + stripe_w, row_y1 - 1.0f),
                            ImGui::GetColorU32(bar_col),
                            stripe_w * 0.5f);

                        if (has_badge) {
                            const float bw = TickerDetail::MeasureRepeatPillWidth(badge_buf, scale);
                            const float bx = content_max_x - bw;
                            const float by = std::round(row_y0 + ((std::min)(line_h, row_y1 - row_y0) - pill_h) * 0.5f);
                            TickerDetail::DrawRepeatPillInline(
                                dl, ImVec2(bx, by), pill_h, badge_buf, acc, light_theme, scale, item_alpha);
                        }
                    }

                    if (!e.item.detail.empty() && !grip_hovered &&
                        ImGui::IsMouseHoveringRect(ImVec2(strip_min.x, row_y0), ImVec2(strip_min.x + box_w, row_y1), true)) {
                        hovered_detail = e.item.detail;
                    }

                    cur_y = row_y1 + ((di + 1 < draw_order.size()) ? row_gap : 0.0f);
                }

                if (dl) {
                    dl->PopClipRect();
                }

                const float min_box_h = (std::max)(line_h, (ctrl_count > 0) ? ctrl_btn_sz : 0.0f) + pad_y * 2.0f + grip_top_extra;
                const float natural_h = std::ceil((cur_y - strip_min.y) + pad_y);
                const float final_h   = (std::min)(max_h_budget, (std::max)(min_box_h, natural_h));
                strip_max = ImVec2(strip_min.x + box_w, strip_min.y + final_h);

                // If a single wrapped row grew taller than ctrl_btn_sz, center [X]/[Gear] on it cleanly
                if (draw_order.size() == 1 && ctrl_valid) {
                    const float vis_row_y1 = (std::min)(first_row_y1, strip_max.y - pad_y);
                    const float vis_row_h  = vis_row_y1 - first_row_y0;
                    if (vis_row_h > ctrl_btn_sz) {
                        ctrl_origin.y = std::floor(first_row_y0 + (vis_row_h - ctrl_btn_sz) * 0.5f);
                    }
                }

                if (dl) {
                    box_underlay.BeginBackground();
                    dl->AddRectFilled(strip_min, strip_max, ImGui::GetColorU32(bg_f), rounding);
                    TickerDetail::AddRectCompat(dl, strip_min, strip_max, ImGui::GetColorU32(border_col), rounding, 1.0f);
                    box_underlay.EndUnderlay();
                }
            }

            // Claim exact rendered strip bounds in parent ImGui layout (zero IsSetPos warning!)
            const float total_w = (std::max)(0.0f, strip_max.x - strip_min.x);
            const float total_h = (std::max)(0.0f, strip_max.y - strip_min.y);
            if (total_w > 0.0f && total_h > 0.0f) {
                // Compact left-side control cluster: [X] dismiss, [||]/[>] pause-freeze, [+N] badge, [Gear] quick-config
                // (all strictly excluded from WasStripClicked() and drag handle)
                if (ctrl_valid) {
                    float next_ctrl_x = ctrl_origin.x;
                    bool  has_prev_ctrl = false;
                    if (cfg.show_dismiss_button) {
                        ImGui::SetCursorScreenPos(ImVec2(next_ctrl_x, ctrl_origin.y));
                        dismiss_clicked = ImGui::InvisibleButton("##ticker_dismiss", ImVec2(ctrl_btn_sz_out, ctrl_btn_sz_out)) &&
                                          !ImGui::IsMouseClicked(1);
                        dismiss_hovered = ImGui::IsItemHovered();
                        const bool dismiss_held = ImGui::IsItemActive();
                        if (dismiss_hovered) {
                            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                        {
                            TickerDetail::ScopedTickerTooltipHostScale tt_scale_guard(font_scope);
                            ImGui::TimedTooltip::Text("%s", "Dismiss ticker (history kept)");
                        }
#endif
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
                            TickerDetail::DrawTickerDismissXGlyph(
                                dl,
                                ImVec2((b_min.x + b_max.x) * 0.5f, (b_min.y + b_max.y) * 0.5f),
                                ctrl_btn_sz_out * 0.80f,
                                ImGui::GetColorU32(xcol));
                        }
                        next_ctrl_x += ctrl_btn_sz_out;
                        has_prev_ctrl = true;
                    }

                    if (cfg.show_pause_button) {
                        if (has_prev_ctrl) next_ctrl_x += ctrl_inner_gp;
                        ImGui::SetCursorScreenPos(ImVec2(next_ctrl_x, ctrl_origin.y));
                        (void)ImGui::InvisibleButton("##ticker_pause", ImVec2(ctrl_btn_sz_out, ctrl_btn_sz_out));
                        pause_hovered = ImGui::IsItemHovered();
                        const bool pause_held = ImGui::IsItemActive();
                        pause_clicked = ImGui::IsItemActivated() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                        if (pause_hovered) {
                            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        }
                        if (pause_clicked) {
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                            ImGui::TimedTooltip::MarkItemInteracted();
#endif
                        }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                        {
                            TickerDetail::ScopedTickerTooltipHostScale tt_scale_guard(font_scope);
                            char pause_tip[192];
                            if (!m_user_paused) {
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                                ImGui::TimedTooltip::TextMD(
                                    "%s",
                                    "**Pause Ticker**\n\nFreeze this live feed so you can read it.\nNew events are still saved to History.");
#else
                                ImGui::TimedTooltip::Text(
                                    "%s",
                                    "Pause Ticker\n\nFreeze this live feed so you can read it.\nNew events are still saved to History.");
#endif
                            } else if (m_paused_new_count == 0) {
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                                ImGui::TimedTooltip::TextMD(
                                    "%s",
                                    "**Ticker Paused**\n\nClick to resume live updates.");
#else
                                ImGui::TimedTooltip::Text(
                                    "%s",
                                    "Ticker Paused\n\nClick to resume live updates.");
#endif
                            } else {
                                const char* ev_word = (m_paused_new_count == 1) ? "event" : "events";
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                                std::snprintf(
                                    pause_tip, sizeof(pause_tip),
                                    "**Ticker Paused (+%zu new)**\n\n%zu new %s captured in History while paused.\nClick to resume live updates.",
                                    m_paused_new_count, m_paused_new_count, ev_word);
                                ImGui::TimedTooltip::TextMD("%s", pause_tip);
#else
                                std::snprintf(
                                    pause_tip, sizeof(pause_tip),
                                    "Ticker Paused (+%zu new)\n\n%zu new %s captured in History while paused.\nClick to resume live updates.",
                                    m_paused_new_count, m_paused_new_count, ev_word);
                                ImGui::TimedTooltip::Text("%s", pause_tip);
#endif
                            }
                        }
#endif
                        if (dl) {
                            const ImVec2 pb_min = ImGui::GetItemRectMin();
                            const ImVec2 pb_max = ImGui::GetItemRectMax();
                            const float  pb_r   = std::round(4.0f * scale);
                            const ImVec4 acc_f  = TickerDetail::ResolveThemeAccent(light_theme);
                            ImVec4 pcol         = st.Colors[ImGuiCol_Text];
                            if (m_user_paused) {
                                const float acc_lum = 0.2126f * acc_f.x + 0.7152f * acc_f.y + 0.0722f * acc_f.z;
                                ImVec4 abg = acc_f;
                                abg.w = pause_held ? 0.98f : (pause_hovered ? 0.94f : 0.86f);
                                dl->AddRectFilled(pb_min, pb_max, ImGui::GetColorU32(abg), pb_r);
                                ImVec4 abd = (acc_lum > 0.55f)
                                    ? ImVec4(acc_f.x * 0.62f, acc_f.y * 0.62f, acc_f.z * 0.62f, 0.95f)
                                    : ImVec4((std::min)(1.0f, acc_f.x + 0.24f),
                                             (std::min)(1.0f, acc_f.y + 0.24f),
                                             (std::min)(1.0f, acc_f.z + 0.24f), 0.95f);
                                TickerDetail::AddRectCompat(dl, pb_min, pb_max, ImGui::GetColorU32(abd), pb_r, 1.0f);
                                pcol = (acc_lum > 0.55f)
                                    ? ImVec4(0.08f, 0.09f, 0.12f, 1.00f)
                                    : ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
                            } else {
                                if (pause_hovered || pause_held) {
                                    ImVec4 hcol = light_theme ? ImVec4(0.0f, 0.0f, 0.0f, pause_held ? 0.18f : 0.10f)
                                                              : ImVec4(1.0f, 1.0f, 1.0f, pause_held ? 0.22f : 0.13f);
                                    dl->AddRectFilled(pb_min, pb_max, ImGui::GetColorU32(hcol), pb_r);
                                }
                                pcol.w *= pause_hovered ? 0.98f : 0.72f;
                            }
                            const ImVec2 pb_ctr((pb_min.x + pb_max.x) * 0.5f, (pb_min.y + pb_max.y) * 0.5f);
                            if (m_user_paused) {
                                TickerDetail::DrawTickerPlayGlyph(dl, pb_ctr, ctrl_btn_sz_out * 0.80f, ImGui::GetColorU32(pcol));
                            } else {
                                TickerDetail::DrawTickerPauseGlyph(dl, pb_ctr, ctrl_btn_sz_out * 0.80f, ImGui::GetColorU32(pcol));
                            }
                        }
                        next_ctrl_x += ctrl_btn_sz_out;
                        has_prev_ctrl = true;
                    }

                    if (show_paused_new_pill) {
                        if (has_prev_ctrl) next_ctrl_x += ctrl_pill_gp;
                        const float pp_y = std::floor(ctrl_origin.y + (ctrl_btn_sz_out - paused_pill_h) * 0.5f);
                        const ImVec2 pp_min(std::floor(next_ctrl_x), pp_y);
                        const ImVec2 pp_max(pp_min.x + paused_new_pill_w, pp_min.y + paused_pill_h);
                        paused_pill_hovered = ImGui::IsMouseHoveringRect(pp_min, pp_max, true);
                        if (dl) {
                            const ImVec4 acc_f = TickerDetail::ResolveThemeAccent(light_theme);
                            TickerDetail::DrawRepeatPillInline(
                                dl, pp_min, paused_pill_h, paused_new_buf, acc_f, light_theme, scale, 0.95f);
                        }
                        next_ctrl_x += paused_new_pill_w;
                        has_prev_ctrl = true;
                    }

                    if (cfg.show_config_button) {
                        if (has_prev_ctrl) next_ctrl_x += show_paused_new_pill ? ctrl_pill_gp : ctrl_inner_gp;
                        ImGui::SetCursorScreenPos(ImVec2(next_ctrl_x, ctrl_origin.y));
                        config_clicked = ImGui::InvisibleButton("##ticker_config", ImVec2(ctrl_btn_sz_out, ctrl_btn_sz_out)) &&
                                         !ImGui::IsMouseClicked(1);
                        config_hovered = ImGui::IsItemHovered();
                        const bool config_held = ImGui::IsItemActive();
                        if (config_hovered) {
                            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        }
                        if (config_clicked) {
                            m_config_clicked = true;
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                            ImGui::TimedTooltip::MarkItemInteracted();
#endif
                        }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                        {
                            TickerDetail::ScopedTickerTooltipHostScale tt_scale_guard(font_scope);
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                            ImGui::TimedTooltip::TextMD("%s", is_hoverless
                                ? "Adjust ticker size & options"
                                : "Adjust ticker size & options\n*Tip: right-click anywhere, or hold Ctrl/Cmd + wheel to zoom*");
#else
                            ImGui::TimedTooltip::Text("%s", is_hoverless
                                ? "Adjust ticker size & options"
                                : "Adjust ticker size & options\nTip: right-click anywhere, or hold Ctrl/Cmd + wheel to zoom");
#endif
                        }
#endif
                        if (dl) {
                            const ImVec2 cb_min = ImGui::GetItemRectMin();
                            const ImVec2 cb_max = ImGui::GetItemRectMax();
                            const float  cb_r   = std::round(4.0f * scale);
                            const ImVec4 acc_f  = TickerDetail::ResolveThemeAccent(light_theme);
                            ImVec4 gcol         = st.Colors[ImGuiCol_Text];
                            if (cfg.config_open) {
                                const float acc_lum = 0.2126f * acc_f.x + 0.7152f * acc_f.y + 0.0722f * acc_f.z;
                                ImVec4 abg = acc_f;
                                abg.w = config_held ? 0.98f : (config_hovered ? 0.94f : 0.86f);
                                dl->AddRectFilled(cb_min, cb_max, ImGui::GetColorU32(abg), cb_r);
                                ImVec4 abd = (acc_lum > 0.55f)
                                    ? ImVec4(acc_f.x * 0.62f, acc_f.y * 0.62f, acc_f.z * 0.62f, 0.95f)
                                    : ImVec4((std::min)(1.0f, acc_f.x + 0.24f),
                                             (std::min)(1.0f, acc_f.y + 0.24f),
                                             (std::min)(1.0f, acc_f.z + 0.24f), 0.95f);
                                TickerDetail::AddRectCompat(dl, cb_min, cb_max, ImGui::GetColorU32(abd), cb_r, 1.0f);
                                gcol = (acc_lum > 0.55f)
                                    ? ImVec4(0.08f, 0.09f, 0.12f, 1.00f)
                                    : ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
                            } else {
                                if (config_hovered || config_held) {
                                    ImVec4 hcol = light_theme ? ImVec4(0.0f, 0.0f, 0.0f, config_held ? 0.18f : 0.10f)
                                                              : ImVec4(1.0f, 1.0f, 1.0f, config_held ? 0.22f : 0.13f);
                                    dl->AddRectFilled(cb_min, cb_max, ImGui::GetColorU32(hcol), cb_r);
                                }
                                gcol.w *= config_hovered ? 0.98f : 0.72f;
                            }
                            TickerDetail::DrawTickerConfigGearGlyph(
                                dl,
                                ImVec2((cb_min.x + cb_max.x) * 0.5f, (cb_min.y + cb_max.y) * 0.5f),
                                ctrl_btn_sz_out * 0.92f,
                                ImGui::GetColorU32(gcol));
                        }
                    }
                }

                ImGui::SetCursorScreenPos(strip_min);
                ImGui::Dummy(ImVec2(total_w, total_h));

                if (grip_valid) {
                    m_last_drag_handle_rect = ImVec4(
                        grip_min.x - win_pos.x,
                        grip_min.y - win_pos.y,
                        grip_max.x - win_pos.x,
                        grip_max.y - win_pos.y);
                    if (grip_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeAll);
                    }
                }

                const bool strip_hovered = ImGui::IsMouseHoveringRect(strip_min, strip_max, true);
                m_hovered_last_frame      = strip_hovered;
                m_pause_active_last_frame = m_user_paused || cfg.config_open || (cfg.pause_on_hover && strip_hovered);

                const bool body_hovered = strip_hovered && !grip_hovered && !dismiss_hovered && !pause_hovered && !paused_pill_hovered && !config_hovered && !ImGui::IsAnyItemHovered();
                if (body_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }

                // Belt-and-suspenders click-vs-drag rule: strip click fires ONLY on MouseUp,
                // ONLY when released still inside body_hovered ("chess-piece" cancel), and
                // cancels immediately if pointer travel exceeds 6px from press_pos while held.
                static constexpr float kTickerClickDragDeadzonePx = 6.0f;
                const ImVec2 mouse_pos = ImGui::GetMousePos();
                if (dismiss_clicked || dismiss_hovered || pause_clicked || pause_hovered || paused_pill_hovered || config_clicked || config_hovered || grip_hovered) {
                    m_strip_press_active = false;
                } else {
                    if (body_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        m_strip_press_active = true;
                        m_strip_press_pos    = mouse_pos;
                    }
                    if (m_strip_press_active) {
                        const float dx = std::fabs(mouse_pos.x - m_strip_press_pos.x);
                        const float dy = std::fabs(mouse_pos.y - m_strip_press_pos.y);
                        if (dx > kTickerClickDragDeadzonePx || dy > kTickerClickDragDeadzonePx) {
                            m_strip_press_active = false;
                        } else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                            m_strip_press_active = false;
                            if (body_hovered) {
                                m_strip_clicked = true;
                            }
                        } else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                            m_strip_press_active = false;
                        }
                    }
                }

                if (out_hit_rects) {
                    out_hit_rects->push_back(ImVec4(
                        strip_min.x - win_pos.x,
                        strip_min.y - win_pos.y,
                        strip_max.x - win_pos.x,
                        strip_max.y - win_pos.y));
                }

#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                if (!hovered_detail.empty() && body_hovered) {
                    TickerDetail::ScopedTickerTooltipHostScale tt_scale_guard(font_scope);
                    ImGui::TimedTooltip::Text("%s", hovered_detail.c_str());
                }
#else
                (void)hovered_detail;
#endif
                for (size_t li = 0; li < live_indices.size(); ++li) {
                    const TickerEntry& e = m_history[live_indices[li]];
                    if (e.sweep_exited) continue;
                    if (e.item.id > rendered_max_id) {
                        rendered_max_id = e.item.id;
                    }
                }
            }
        }
        ImGui::PopID();

        // Execute deferred early-dismiss or pause-freeze toggle AFTER popping all ImGui scopes
        if (dismiss_clicked) {
            ClearLive(now);
            if (out_hit_rects) {
                out_hit_rects->clear();
            }
            return ImVec2(0.0f, 0.0f);
        }
        if (pause_clicked) {
            if (!m_user_paused) {
                bool can_latch_prev = false;
                if (prev_rendered_max_id > 0) {
                    for (size_t i = 0; i < m_history.size(); ++i) {
                        const TickerEntry& e = m_history[i];
                        if (e.item.id > prev_rendered_max_id) continue;
                        if (e.live_cleared || e.sweep_exited) continue;
                        if ((e.item.category_mask & cfg.visible_categories) == 0u) continue;
                        const bool active_sweep_alive = is_sweep_mode && e.sweep_started && !e.sweep_exited;
                        if (!active_sweep_alive && IsExpiredAt(e, now)) continue;
                        can_latch_prev = true;
                        break;
                    }
                }
                if (can_latch_prev) {
                    m_user_paused      = true;
                    m_frozen_max_id    = prev_rendered_max_id;
                    m_paused_new_count = 0;
                    for (size_t i = 0; i < m_history.size(); ++i) {
                        TickerEntry& e = m_history[i];
                        if (e.item.id > m_frozen_max_id) {
                            if (is_sweep_mode && e.sweep_started && !e.sweep_exited) {
                                e.sweep_started = false;
                                e.sweep_x       = 0.0f;
                            }
                            if ((e.item.category_mask & cfg.visible_categories) != 0u) {
                                ++m_paused_new_count;
                            }
                        }
                    }
                    rendered_max_id = prev_rendered_max_id;
                } else {
                    SetPaused(true);
                }
            } else {
                SetPaused(false);
            }
            m_pause_active_last_frame = m_user_paused || cfg.config_open || (cfg.pause_on_hover && m_hovered_last_frame);
        }
        m_last_rendered_max_id = rendered_max_id;

        return ImVec2((std::max)(0.0f, strip_max.x - strip_min.x),
                      (std::max)(0.0f, strip_max.y - strip_min.y));
    }

    /** Renders a scrollable catch-up history log showing both live and expired entries
     *  with timestamps, optional category filter pills, and a Copy-All button. */
    void RenderHistoryLog(const TickerConfig& cfg,
                          uint32_t* in_out_category_filter = nullptr,
                          const char* const* category_names = nullptr,
                          int category_count = 0) {
        const float scale       = TickerDetail::ClampF(cfg.zoom_scale, 0.50f, 3.0f);
        const bool  light_theme = TickerDetail::IsLightThemeActive();
        const double now        = TickerDetail::ResolveTickerTime(-1.0);
        const ImGuiStyle& st    = ImGui::GetStyle();

        ImGui::PushID(static_cast<const void*>(this));
        ImGui::PushID("##ticker_history_log");
        {
            TickerDetail::ScopedTickerFontScale font_scope(TickerDetail::ResolveTickerRegularFont(), scale);

            const uint32_t eff_filter = in_out_category_filter ? *in_out_category_filter : cfg.visible_categories;
            uint32_t active_filter    = eff_filter;

            // 1. Optional Category Filter Pills + Copy-All Toolbar
            if (in_out_category_filter != nullptr && category_names != nullptr && category_count > 0) {
                const int capped_cats = (std::min)(category_count, 32);
                const uint32_t all_bits = (capped_cats == 32)
                    ? 0xFFFFFFFFu
                    : ((1u << static_cast<unsigned int>(capped_cats)) - 1u);
                const bool all_on = ((active_filter & all_bits) == all_bits);

                if (all_on) {
                    ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_ButtonActive]);
                }
                if (ImGui::SmallButton("All##tk_cat_all")) {
                    active_filter = 0xFFFFFFFFu;
                    *in_out_category_filter = active_filter;
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
                if (all_on) {
                    ImGui::PopStyleColor();
                }

                for (int c = 0; c < capped_cats; ++c) {
                    ImGui::SameLine(0.0f, std::round(4.0f * scale));
                    const uint32_t bit = (1u << static_cast<unsigned int>(c));
                    const bool is_on = ((active_filter & bit) != 0u);
                    if (is_on) {
                        ImGui::PushStyleColor(ImGuiCol_Button, st.Colors[ImGuiCol_ButtonActive]);
                    } else {
                        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * 0.55f);
                    }
                    ImGui::PushID(c);
                    const char* cname = (category_names[c] && category_names[c][0]) ? category_names[c] : "Cat";
                    if (ImGui::SmallButton(cname)) {
                        active_filter ^= bit;
                        *in_out_category_filter = active_filter;
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    ImGui::PopID();
                    if (is_on) {
                        ImGui::PopStyleColor();
                    } else {
                        ImGui::PopStyleVar();
                    }
                }
                ImGui::SameLine(0.0f, std::round(10.0f * scale));
            }

            // Collect filtered indices for count & Copy-All
            std::vector<size_t> filtered;
            filtered.reserve(m_history.size());
            for (size_t i = 0; i < m_history.size(); ++i) {
                if ((m_history[i].item.category_mask & active_filter) != 0u) {
                    filtered.push_back(i);
                }
            }

            // Copy-All button (respecting clipboard availability cleanly on v1.84.2 & v1.92+)
            const bool clip_ok    = TickerDetail::IsTickerClipboardSupported();
            const bool can_copy   = clip_ok && !filtered.empty();
            const bool just_copied = (now >= m_last_copy_time && (now - m_last_copy_time) < 1.5);
            const char* copy_lbl  = just_copied ? "Copied!##tk_copy_all" : "Copy All##tk_copy_all";

            if (!can_copy) {
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * 0.45f);
            }
            const bool copy_clicked = ImGui::SmallButton(copy_lbl);
            if (ImGui::IsItemHovered() && can_copy) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            if (!can_copy) {
                ImGui::PopStyleVar();
            }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            {
                TickerDetail::ScopedTickerTooltipHostScale tt_scale_guard(font_scope);
                ImGui::TimedTooltip::Text("%s", clip_ok
                    ? (filtered.empty() ? "No entries to copy" : "Copy filtered ticker log to clipboard")
                    : "Clipboard unavailable in this host environment");
            }
#endif
            if (copy_clicked && can_copy) {
                std::string transcript;
                transcript.reserve(filtered.size() * 64);
                for (size_t fi = 0; fi < filtered.size(); ++fi) {
                    const size_t idx = cfg.newest_at_bottom
                        ? filtered[fi]
                        : filtered[filtered.size() - 1 - fi];
                    const TickerItem& it = m_history[idx].item;
                    char ts_buf[24];
                    TickerDetail::FormatTimestampShort(it.timestamp_sec, ts_buf, sizeof(ts_buf));
                    transcript += "[";
                    transcript += ts_buf;
                    transcript += "] ";
                    transcript += TickerDetail::StripXmlTagsPlain(it.label);
                    char rbuf[32];
                    if (cfg.show_repeat_badge && TickerDetail::FormatRepeatBadgeText(it, rbuf, sizeof(rbuf))) {
                        transcript += " (";
                        transcript += rbuf;
                        transcript += ")";
                    }
                    if (!it.detail.empty()) {
                        transcript += " -- ";
                        transcript += it.detail;
                    }
                    transcript += "\n";
                }
                ImGui::SetClipboardText(transcript.c_str());
                m_last_copy_time = now;
            }

            ImGui::SameLine(0.0f, std::round(8.0f * scale));
            ImGui::TextDisabled("%zu / %zu", filtered.size(), m_history.size());

            // 2. Scrollable History List
            const float avail_h = ImGui::GetContentRegionAvail().y;
            const float child_h = (avail_h > 60.0f * scale)
                ? avail_h
                : (std::max)(80.0f * scale, cfg.max_height * scale);

            if (TickerDetail::BeginChildCompat("##tk_hist_scroll", ImVec2(0.0f, child_h), true, 0)) {
                if (filtered.empty()) {
                    ImGui::TextDisabled("No ticker history entries.");
                } else {
                    ImDrawList* dl    = ImGui::GetWindowDrawList();
                    const float line_h = (std::max)(8.0f, ImGui::GetTextLineHeight());
                    const float pill_h = std::round(line_h * 0.90f);
                    const float dot_r  = (std::max)(2.5f, std::round(3.0f * scale));

                    for (size_t fi = 0; fi < filtered.size(); ++fi) {
                        const size_t idx = cfg.newest_at_bottom
                            ? filtered[fi]
                            : filtered[filtered.size() - 1 - fi];
                        const TickerEntry& e = m_history[idx];
                        const bool is_live   = IsLiveAt(e, active_filter, now);
                        const ImVec4 acc     = TickerDetail::ResolveItemAccent(e.item, light_theme);

                        char ts_buf[24];
                        TickerDetail::FormatTimestampShort(e.item.timestamp_sec, ts_buf, sizeof(ts_buf));

                        ImGui::PushID(static_cast<int>(fi));
                        ImGui::TextDisabled("[%s]", ts_buf);
                        ImGui::SameLine(0.0f, std::round(6.0f * scale));

                        // Live vs. expired accent indicator dot
                        const ImVec2 dot_pos = ImGui::GetCursorScreenPos();
                        ImGui::Dummy(ImVec2(dot_r * 2.0f, line_h));
                        if (dl) {
                            ImVec4 dcol = acc;
                            dcol.w = is_live ? 1.0f : 0.40f;
                            dl->AddCircleFilled(
                                ImVec2(dot_pos.x + dot_r, dot_pos.y + line_h * 0.5f),
                                dot_r, ImGui::GetColorU32(dcol), 10);
                        }
                        ImGui::SameLine(0.0f, std::round(5.0f * scale));

                        if (!is_live) {
                            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, st.Alpha * 0.78f);
                        }
                        TickerDetail::RenderTickerLabel(e.item.label, false);
                        if (!is_live) {
                            ImGui::PopStyleVar();
                        }

                        char rbuf[32];
                        if (cfg.show_repeat_badge &&
                            TickerDetail::FormatRepeatBadgeText(e.item, rbuf, sizeof(rbuf))) {
                            ImGui::SameLine(0.0f, std::round(6.0f * scale));
                            const float pw = TickerDetail::MeasureRepeatPillWidth(rbuf, scale);
                            const ImVec2 ppos = ImGui::GetCursorScreenPos();
                            ImGui::Dummy(ImVec2(pw, line_h));
                            if (dl) {
                                TickerDetail::DrawRepeatPillInline(
                                    dl, ImVec2(ppos.x, ppos.y + (line_h - pill_h) * 0.5f),
                                    pill_h, rbuf, acc, light_theme, scale, is_live ? 1.0f : 0.75f);
                            }
                        }

                        if (!e.item.detail.empty()) {
                            ImGui::Indent(std::round(18.0f * scale));
                            ImGui::TextDisabled("%s", e.item.detail.c_str());
                            ImGui::Unindent(std::round(18.0f * scale));
                        }
                        ImGui::PopID();
                    }
                }
            }
            ImGui::EndChild();
        }
        ImGui::PopID();
        ImGui::PopID();
    }

private:
    struct TickerEntry {
        TickerItem item;
        float      base_ttl_sec   = 4.0f;
        double     last_tick_at   = 0.0;
        double     elapsed_active = 0.0;
        bool       live_cleared   = false;
        bool       vr_extended    = false;
        bool       sweep_started  = false;
        bool       sweep_exited   = false;
        float      sweep_x        = 0.0f;
        float      sweep_width    = 0.0f;
    };

    uint64_t EffectiveFrozenMaxId() const {
        return m_user_paused ? m_frozen_max_id : 0;
    }

    void ClearFreezeState() {
        m_user_paused      = false;
        m_frozen_max_id    = 0;
        m_paused_new_count = 0;
    }

    double EffectiveElapsedAt(const TickerEntry& e, double now) const {
        if (e.item.ttl_sec <= 0.0f) {
            return 0.0;
        }
        const uint64_t barrier = EffectiveFrozenMaxId();
        if (barrier > 0) {
            if (e.item.id <= barrier) {
                return e.elapsed_active;
            }
            const double dt = (now > e.last_tick_at) ? (now - e.last_tick_at) : 0.0;
            return e.elapsed_active + dt;
        }
        const double dt = (now > e.last_tick_at && !m_pause_active_last_frame)
            ? (now - e.last_tick_at)
            : 0.0;
        return e.elapsed_active + dt;
    }

    bool IsExpiredAt(const TickerEntry& e, double now) const {
        if (e.item.ttl_sec <= 0.0f) {
            return false; // Sticky
        }
        return EffectiveElapsedAt(e, now) >= static_cast<double>(e.item.ttl_sec);
    }

    bool IsLiveAt(const TickerEntry& e, uint32_t category_mask, double now) const {
        if (e.live_cleared || e.sweep_exited) {
            return false;
        }
        if ((e.item.category_mask & category_mask) == 0u) {
            return false;
        }
        if (e.sweep_started && !e.sweep_exited) {
            return true;
        }
        return !IsExpiredAt(e, now);
    }

    static float ComputeItemAlpha(const TickerEntry& e, const TickerConfig& cfg, bool timer_paused) {
        if (e.item.ttl_sec <= 0.0f || timer_paused || cfg.fade_out_sec <= 0.001f) {
            return 1.0f;
        }
        const double rem = static_cast<double>(e.item.ttl_sec) - e.elapsed_active;
        if (rem >= static_cast<double>(cfg.fade_out_sec)) {
            return 1.0f;
        }
        return TickerDetail::ClampF(static_cast<float>(rem / static_cast<double>(cfg.fade_out_sec)), 0.0f, 1.0f);
    }

    std::deque<TickerEntry> m_history;
    size_t                  m_max_history             = 200;
    uint64_t                m_next_id                 = 0;
    double                  m_last_render_time        = 0.0;
    bool                    m_has_render_time         = false;
    bool                    m_hovered_last_frame      = false;
    bool                    m_pause_active_last_frame = false;
    bool                    m_strip_press_active      = false;
    ImVec2                  m_strip_press_pos         = ImVec2(0.0f, 0.0f);
    bool                    m_strip_clicked           = false;
    bool                    m_config_clicked          = false;
    bool                    m_user_paused             = false;
    uint64_t                m_frozen_max_id           = 0;
    size_t                  m_paused_new_count        = 0;
    uint64_t                m_last_rendered_max_id    = 0;
    uint32_t                m_last_visible_categories = 0xFFFFFFFFu;
    double                  m_last_copy_time          = -100.0;
    ImVec4                  m_last_drag_handle_rect   = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
};

// ============================================================================
// 4. Zero-Alloc Single-Line TickerConfig Persistence Codec
// ============================================================================

namespace TickerSerializeDetail {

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

    inline const char* LayoutToken(TickerLayout layout) {
        return (layout == TickerLayout::VerticalStack) ? "v" : "h";
    }

    inline const char* MotionToken(TickerMotionMode mode) {
        switch (mode) {
            case TickerMotionMode::SmoothSweep: return "sweep";
            case TickerMotionMode::CaptionRoll: return "cap";
            case TickerMotionMode::ChipShift:
            default:                            return "chip";
        }
    }

} // namespace TickerSerializeDetail

/** Serializes user-facing TickerConfig preferences as a single newline-free,
 *  space-free ASCII key=value; string:
 *    `lay=h|v;mot=chip|sweep|cap;zoom=%.2f;mw=%.0f;mh=%.0f;ml=%d;spd=%.0f;op=%d;nb=%d`
 *  appending optional `;vrm=%.2f` only when non-default (`!= 1.75`).
 *  Zero heap allocations; always NUL-terminates when out_cap > 0 and returns
 *  the number of bytes written (excluding the trailing NUL). */
inline size_t SerializeTickerConfig(const TickerConfig& cfg, char* out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return 0;

    const float clamped_zoom = TickerDetail::ClampF(cfg.zoom_scale, 0.50f, 3.0f);
    const float clamped_mw   = TickerDetail::ClampF(cfg.max_width, 120.0f, 4096.0f);
    const float clamped_mh   = TickerDetail::ClampF(cfg.max_height, 40.0f, 2048.0f);
    const int   clamped_ml   = (cfg.caption_max_lines < 1) ? 1 : ((cfg.caption_max_lines > 12) ? 12 : cfg.caption_max_lines);
    const float clamped_spd  = TickerDetail::ClampF(cfg.scroll_px_per_sec, 8.0f, 1000.0f);
    const float clamped_vrm  = TickerDetail::ClampF(cfg.vr_duration_multiplier, 1.0f, 10.0f);
    const bool  emit_vrm     = (std::fabs(clamped_vrm - 1.75f) > 0.005f);
    const bool  emit_sdb     = !cfg.show_dismiss_button;
    const bool  emit_spb     = !cfg.show_pause_button;

    const int n = std::snprintf(
        out_buf, out_cap,
        "lay=%s;mot=%s;zoom=%.2f;mw=%.0f;mh=%.0f;ml=%d;spd=%.0f;op=%d;nb=%d",
        TickerSerializeDetail::LayoutToken(cfg.layout),
        TickerSerializeDetail::MotionToken(cfg.motion_mode),
        static_cast<double>(clamped_zoom),
        static_cast<double>(clamped_mw),
        static_cast<double>(clamped_mh),
        clamped_ml,
        static_cast<double>(clamped_spd),
        cfg.force_opaque_backdrop ? 1 : 0,
        cfg.newest_at_bottom ? 1 : 0);
    if (n < 0) {
        out_buf[0] = '\0';
        return 0;
    }
    size_t written = (static_cast<size_t>(n) < out_cap) ? static_cast<size_t>(n) : (out_cap - 1);
    if (emit_vrm && written + 1 < out_cap) {
        const int extra = std::snprintf(out_buf + written, out_cap - written, ";vrm=%.2f", static_cast<double>(clamped_vrm));
        if (extra > 0) {
            written = (written + static_cast<size_t>(extra) < out_cap)
                ? (written + static_cast<size_t>(extra))
                : (out_cap - 1);
        }
    }
    if (emit_sdb && written + 1 < out_cap) {
        const int extra = std::snprintf(out_buf + written, out_cap - written, ";sdb=%d", cfg.show_dismiss_button ? 1 : 0);
        if (extra > 0) {
            written = (written + static_cast<size_t>(extra) < out_cap)
                ? (written + static_cast<size_t>(extra))
                : (out_cap - 1);
        }
    }
    if (emit_spb && written + 1 < out_cap) {
        const int extra = std::snprintf(out_buf + written, out_cap - written, ";spb=%d", cfg.show_pause_button ? 1 : 0);
        if (extra > 0) {
            written = (written + static_cast<size_t>(extra) < out_cap)
                ? (written + static_cast<size_t>(extra))
                : (out_cap - 1);
        }
    }
    out_buf[written] = '\0';
    return written;
}

/** Parses TickerConfig keys (`lay`, `mot`, `zoom`, `mw`, `mh`, `ml`, `spd`, `op`, `nb`,
 *  plus optional `vrm`) from a semicolon-delimited ASCII persistence string while
 *  silently ignoring any unknown or host-owned keys (`v=`, `anc=`, `pos=`, etc.).
 *  Zero heap allocations. Returns true if at least one recognized key parsed. */
inline bool DeserializeTickerConfig(const char* str, TickerConfig& cfg) {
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

        if (key_len == 3 && std::strncmp(tok_start, "lay", 3) == 0) {
            if (std::strcmp(vbuf, "h") == 0) {
                cfg.layout = TickerLayout::HorizontalQueue;
                parsed_any = true;
            } else if (std::strcmp(vbuf, "v") == 0) {
                cfg.layout = TickerLayout::VerticalStack;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "mot", 3) == 0) {
            if (std::strcmp(vbuf, "chip") == 0) {
                cfg.motion_mode = TickerMotionMode::ChipShift;
                parsed_any = true;
            } else if (std::strcmp(vbuf, "sweep") == 0) {
                cfg.motion_mode = TickerMotionMode::SmoothSweep;
                parsed_any = true;
            } else if (std::strcmp(vbuf, "cap") == 0) {
                cfg.motion_mode = TickerMotionMode::CaptionRoll;
                parsed_any = true;
            }
        } else if (key_len == 4 && std::strncmp(tok_start, "zoom", 4) == 0) {
            float zs = 1.0f;
            if (TickerSerializeDetail::ParseFloatStrict(vbuf, zs) && zs >= 0.50f && zs <= 3.0f) {
                cfg.zoom_scale = zs;
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "mw", 2) == 0) {
            float mw = 680.0f;
            if (TickerSerializeDetail::ParseFloatStrict(vbuf, mw) && mw >= 120.0f && mw <= 4096.0f) {
                cfg.max_width = mw;
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "mh", 2) == 0) {
            float mh = 220.0f;
            if (TickerSerializeDetail::ParseFloatStrict(vbuf, mh) && mh >= 40.0f && mh <= 2048.0f) {
                cfg.max_height = mh;
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "ml", 2) == 0) {
            int ml = 3;
            if (TickerSerializeDetail::ParseIntStrict(vbuf, ml) && ml >= 1 && ml <= 12) {
                cfg.caption_max_lines = ml;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "spd", 3) == 0) {
            float spd = 72.0f;
            if (TickerSerializeDetail::ParseFloatStrict(vbuf, spd) && spd >= 8.0f && spd <= 1000.0f) {
                cfg.scroll_px_per_sec = spd;
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "op", 2) == 0) {
            int iv = 1;
            if (TickerSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.force_opaque_backdrop = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 2 && std::strncmp(tok_start, "nb", 2) == 0) {
            int iv = 1;
            if (TickerSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.newest_at_bottom = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "vrm", 3) == 0) {
            float mv = 1.75f;
            if (TickerSerializeDetail::ParseFloatStrict(vbuf, mv) && mv >= 1.0f && mv <= 10.0f) {
                cfg.vr_duration_multiplier = mv;
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "sdb", 3) == 0) {
            int iv = 1;
            if (TickerSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.show_dismiss_button = (iv != 0);
                parsed_any = true;
            }
        } else if (key_len == 3 && std::strncmp(tok_start, "spb", 3) == 0) {
            int iv = 1;
            if (TickerSerializeDetail::ParseIntStrict(vbuf, iv)) {
                cfg.show_pause_button = (iv != 0);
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

#endif // IMGUI_TICKER_H
#endif // !IMGEE_DISABLE_TICKER
