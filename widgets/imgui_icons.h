// ============================================================================
// ImGui Contrib: Built-in Procedural Vector Icons Engine
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Description:
//   Provides a zero-dependency, zero-texture, zero-font procedural vector icon
//   engine for Dear ImGui. Renders crisp antialiased vector geometry directly
//   to ImDrawList, completely eliminating missing-glyph diamond boxes () when
//   extended Unicode blocks or custom font icons (e.g. FontAwesome) are missing.
//
// Features:
//   1. Multi-Tier Resolution:
//      - Custom Texture (via xyzzy / RegisterMemoryImage) -> ImGui::Image
//      - Icon Font (if configured by host) -> Font Glyph
//      - Default: Procedural Vector Paths (100% batched into ImDrawList)
//   2. Extensive Icon Catalog:
//      - undo / reset (↺), redo / restore (↻)
//      - external-link (↗), caret-up (▲), caret-down (▼), caret-left (◀), caret-right (▶)
//      - arrow-up (↑), arrow-down (↓), arrow-left (←), arrow-right (→)
//      - check (✓), cross / times (✗), plus (+), minus (-)
//      - gear / settings (⚙), info (ℹ), warning (⚠), star (★)
//      - search (🔍), plane / aircraft (✈), circle (●), square (■)
//   3. Forgiving Name Normalization:
//      Accepts "undo", ":undo:", "ICON_UNDO", "ICON_FA_UNDO", "fa-undo",
//      "reset", and raw Unicode symbols ("↺", "▲", etc.).
//   4. Turnkey Inline Widget:
//      ImGui::Icon(name, size, color)
// ============================================================================

#pragma once

#ifndef IMGUI_ICONS_H
#define IMGUI_ICONS_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_ICONS) && \
    !defined(CONTRIB_DISABLE_ICONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_ICONS) && \
    !defined(IMGUI_DISABLE_ICONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_ICONS)
#define CONTRIB_ICONS_AVAILABLE 1

#if defined(__has_include)
    #if __has_include(<imgui.h>)
        #include <imgui.h>
    #elif __has_include("imgui.h")
        #include "imgui.h"
    #endif
    #if __has_include("imgui_internal.h")
        #include "imgui_internal.h"
    #elif __has_include(<imgui_internal.h>)
        #include <imgui_internal.h>
    #endif
#else
    #include "imgui.h"
    #include "imgui_internal.h"
#endif

#include <string>
#include <cmath>
#include <cstdint>
#include <algorithm>

#ifndef IMGUI_API
#define IMGUI_API
#endif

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

#ifndef IMGEE_GET_ITEM_ID_COMPAT_DEFINED
#define IMGEE_GET_ITEM_ID_COMPAT_DEFINED
namespace ImGui {
namespace Detail {
    inline ImGuiID GetLastItemIDCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM < 18300)
        return (GImGui && GImGui->CurrentWindow) ? GImGui->CurrentWindow->DC.LastItemId : 0;
#else
        return GetItemID();
#endif
    }
} // namespace Detail
} // namespace ImGui
#endif // IMGEE_GET_ITEM_ID_COMPAT_DEFINED

#ifndef IMGUI_LINK_CLICK_RESULT_DEFINED
#define IMGUI_LINK_CLICK_RESULT_DEFINED
namespace ImGui {
namespace Detail {
    struct LinkClickToggleState {
        ImGuiContext* context                 = nullptr;
        int           frame_count             = -1;
        ImGuiID       item_id                 = 0;
        ImVec2        item_min                = ImVec2(-1.0f, -1.0f);
        bool          toggle_mode             = false;
        bool          click_consumed          = false;
        bool          is_menu_item            = false;
        bool          menu_item_selected      = false;
        ImGuiContext* menu_active_context     = nullptr;
        int           menu_active_frame       = -1;
        bool          wheel_latched           = false;
        ImGuiContext* wheel_latch_context     = nullptr;
        int           wheel_latch_alive_frame = -1;
        ImVec2        wheel_latch_mouse_pos   = ImVec2(-1.0f, -1.0f);
    };

    inline LinkClickToggleState& GetLinkClickToggleState() {
        static LinkClickToggleState s_State;
        return s_State;
    }

    inline void RegisterItemTooltipToggle(bool is_toggle_eligible = true) {
        LinkClickToggleState& st = GetLinkClickToggleState();
        ImGuiContext* cur_ctx = GetCurrentContext();
        int cur_frame = GetFrameCount();
        ImGuiID cur_id = GetLastItemIDCompat();
        ImVec2 cur_min = GetItemRectMin();
        bool same_item = (st.context == cur_ctx) && (st.frame_count == cur_frame) &&
                         ((cur_id != 0 && st.item_id == cur_id) ||
                          (cur_id == 0 && st.item_id == 0 && st.item_min.x == cur_min.x && st.item_min.y == cur_min.y));
        if (!same_item) {
            st.context            = cur_ctx;
            st.frame_count        = cur_frame;
            st.item_id            = cur_id;
            st.item_min           = cur_min;
            st.click_consumed     = false;
            st.is_menu_item       = false;
            st.menu_item_selected = false;
        }
        if (IsItemClicked()) {
            st.wheel_latched = false;
        }
        st.toggle_mode = st.click_consumed ? false : is_toggle_eligible;
    }

    inline void RegisterMenuItemSelection(bool is_selected, bool is_clicked = false, bool is_toggle_eligible = false) {
        LinkClickToggleState& st = GetLinkClickToggleState();
        ImGuiContext* cur_ctx = GetCurrentContext();
        int cur_frame = GetFrameCount();
        st.context             = cur_ctx;
        st.frame_count         = cur_frame;
        st.item_id             = GetLastItemIDCompat();
        st.item_min            = GetItemRectMin();
        st.click_consumed      = false;
        st.toggle_mode         = is_toggle_eligible;
        st.is_menu_item        = true;
        st.menu_item_selected  = is_selected;
        st.menu_active_context = cur_ctx;
        st.menu_active_frame   = cur_frame;
        if (is_clicked) {
            st.wheel_latched = false;
        }
    }

    inline bool KeepWheelLatchAlive(bool wheel_stepped) {
        LinkClickToggleState& st = GetLinkClickToggleState();
        ImGuiContext* cur_ctx = GetCurrentContext();
        int cur_frame = GetFrameCount();
        ImVec2 mouse_pos = GetIO().MousePos;
        if (wheel_stepped) {
            st.wheel_latched           = true;
            st.wheel_latch_context     = cur_ctx;
            st.wheel_latch_alive_frame = cur_frame;
            st.wheel_latch_mouse_pos   = mouse_pos;
            return false;
        } else if (st.wheel_latched && st.wheel_latch_context == cur_ctx) {
            float dx = mouse_pos.x - st.wheel_latch_mouse_pos.x;
            float dy = mouse_pos.y - st.wheel_latch_mouse_pos.y;
            if (dx > 6.0f || dx < -6.0f || dy > 6.0f || dy < -6.0f) {
                st.wheel_latched = false;
                return true;
            } else {
                st.wheel_latch_alive_frame = cur_frame;
            }
        }
        return false;
    }

    inline bool ResolveItemTooltipHover(ImGuiID raw_item_id, bool raw_hovered) {
        LinkClickToggleState& st = GetLinkClickToggleState();
        ImGuiContext* cur_ctx = GetCurrentContext();
        int cur_frame = GetFrameCount();
        if (!st.wheel_latched || st.wheel_latch_context != cur_ctx) {
            return raw_hovered;
        }
        ImVec2 mouse_pos = GetIO().MousePos;
        float dx = mouse_pos.x - st.wheel_latch_mouse_pos.x;
        float dy = mouse_pos.y - st.wheel_latch_mouse_pos.y;
        bool menu_still_open = (st.menu_active_context == cur_ctx) && (cur_frame - st.menu_active_frame <= 1);
        if ((!menu_still_open && cur_frame - st.wheel_latch_alive_frame > 2) ||
            dx > 6.0f || dx < -6.0f || dy > 6.0f || dy < -6.0f) {
            st.wheel_latched = false;
            return raw_hovered;
        }
        if (menu_still_open) {
            ImVec2 cur_min = GetItemRectMin();
            bool same_item = (st.context == cur_ctx) && (st.frame_count == cur_frame) &&
                             ((raw_item_id != 0 && st.item_id == raw_item_id) ||
                              (raw_item_id == 0 && st.item_id == 0 && st.item_min.x == cur_min.x && st.item_min.y == cur_min.y));
            if (same_item && st.is_menu_item) {
                return st.menu_item_selected;
            }
            return false;
        }
        return raw_hovered;
    }

    inline void MarkLastItemClickConsumed() {
        LinkClickToggleState& st = GetLinkClickToggleState();
        if (st.context == GetCurrentContext() && st.frame_count == GetFrameCount()) {
            st.click_consumed = true;
            st.toggle_mode    = false;
        }
    }

    inline bool ShouldToggleTooltipOnClick(ImGuiID raw_item_id, bool is_item_active) {
        (void)is_item_active;
        LinkClickToggleState& st = GetLinkClickToggleState();
        ImVec2 cur_min = GetItemRectMin();
        if (st.context == GetCurrentContext() && st.frame_count == GetFrameCount()) {
            if ((raw_item_id != 0 && st.item_id == raw_item_id) ||
                (raw_item_id == 0 && st.item_id == 0 && st.item_min.x == cur_min.x && st.item_min.y == cur_min.y)) {
                return st.toggle_mode;
            }
        }
        return false;
    }
} // namespace Detail

    struct LinkClickResult {
        bool clicked;

        constexpr LinkClickResult(bool is_clicked = false) noexcept : clicked(is_clicked) {}

        operator bool() const noexcept {
            Detail::MarkLastItemClickConsumed();
            return clicked;
        }
    };
} // namespace ImGui
#endif // IMGUI_LINK_CLICK_RESULT_DEFINED

namespace ImGui {

    namespace Detail {
        template <typename T>
        inline T IconMax(T a, T b) { return (a > b) ? a : b; }
        template <typename T>
        inline T IconMin(T a, T b) { return (a < b) ? a : b; }

        // Zero-bias vector stroke helpers: ImDrawList::AddLine adds +0.5f to endpoints for 1px UI borders,
        // which shifts strokes relative to unshifted AddCircle / AddTriangle / PathArcTo geometry.
        inline void StrokeIconLine(ImDrawList* dl, const ImVec2& p1, const ImVec2& p2, ImU32 col, float thickness) {
            dl->PathClear();
            dl->PathLineTo(p1);
            dl->PathLineTo(p2);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->PathStroke(col, thickness, 0);
#else
            dl->PathStroke(col, 0, thickness);
#endif
        }

        inline void StrokeIconPolyline(ImDrawList* dl, const ImVec2* pts, int count, ImU32 col, float thickness, ImDrawFlags flags = 0) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->AddPolyline(pts, count, col, thickness, flags);
#else
            dl->AddPolyline(pts, count, col, flags, thickness);
#endif
        }

        inline void StrokeIconRect(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, float thickness) {
            dl->PathClear();
            dl->PathRect(p_min, p_max, rounding);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->PathStroke(col, thickness, ImDrawFlags_Closed);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->PathStroke(col, ImDrawFlags_Closed, thickness);
#else
            dl->PathStroke(col, true, thickness);
#endif
        }
    }

    // -------------------------------------------------------------------------
    // 1. Icon Name Normalization
    // -------------------------------------------------------------------------

    /// Normalizes diverse icon strings ("ICON_FA_UNDO", ":undo:", "caret_up", "↺", "▲")
    /// into canonical lowercase hyphenated identifiers ("undo", "caret-up", etc.).
    inline std::string NormalizeIconName(const char* name) {
        if (!name || !*name) return "";

        std::string s(name);

        // Trim punctuation wrappers (":", "[", "]", "(", ")", "#", whitespace) first
        // so bracketed/padded raw UTF-8 glyphs like "[↺]" or " ▲ " normalize cleanly too:
        size_t start = 0;
        while (start < s.size() && (s[start] == ':' || s[start] == ' ' || s[start] == '\t' ||
                                    s[start] == '#' || s[start] == '[' || s[start] == ']' ||
                                    s[start] == '(' || s[start] == ')')) {
            start++;
        }
        size_t end = s.size();
        while (end > start && (s[end - 1] == ':' || s[end - 1] == ' ' || s[end - 1] == '\t' ||
                              s[end - 1] == '#' || s[end - 1] == '[' || s[end - 1] == ']' ||
                              s[end - 1] == '(' || s[end - 1] == ')')) {
            end--;
        }
        s = s.substr(start, end - start);

        // Check for raw UTF-8 Unicode glyphs:
        if (s == "\xE2\x86\xBA") return "undo";        // ↺ U+21BA
        if (s == "\xE2\x86\xBB") return "redo";        // ↻ U+21BB
        if (s == "\xE2\x86\x97") return "external-link";    // ↗ U+2197
        if (s == "\xE2\x86\x98") return "arrow-down-right"; // ↘ U+2198
        if (s == "\xE2\x86\x96") return "arrow-up-left";   // ↖ U+2196
        if (s == "\xE2\x86\x99") return "arrow-down-left"; // ↙ U+2199
        if (s == "\xE2\x96\xB2") return "caret-up";    // ▲ U+25B2
        if (s == "\xE2\x96\xBE") return "caret-down";  // ▾ U+25BE
        if (s == "\xE2\x96\xBC") return "caret-down";  // ▼ U+25BC
        if (s == "\xE2\x97\x80") return "caret-left";  // ◀ U+25C0
        if (s == "\xE2\x96\xB6") return "caret-right"; // ▶ U+25B6
        if (s == "\xE2\x9C\x93") return "check";       // ✓ U+2713
        if (s == "\xE2\x9C\x94") return "check";       // ✔ U+2714
        if (s == "\xE2\x9C\x97") return "cross";       // ✗ U+2717
        if (s == "\xE2\x9C\x98") return "cross";       // ✘ U+2718
        if (s == "\xE2\x86\x90") return "arrow-left";  // ← U+2190
        if (s == "\xE2\x86\x91") return "arrow-up";    // ↑ U+2191
        if (s == "\xE2\x86\x92") return "arrow-right"; // → U+2192
        if (s == "\xE2\x86\x93") return "arrow-down";  // ↓ U+2193
        if (s == "\xE2\x9A\x99") return "gear";        // ⚙ U+2699
        if (s == "\xE2\x84\xB9") return "info";        // ℹ U+2139
        if (s == "\xE2\x9A\xA0") return "warning";     // ⚠ U+26A0
        if (s == "\xE2\x98\x85") return "star";        // ★ U+2605
        if (s == "\xE2\x9C\x88") return "plane";       // ✈ U+2708
        if (s == "\xF0\x9F\x90\x89") return "ouroboros";     // 🐉 U+1F409
        if (s == "\xF0\x9F\x90\xB2") return "ouroboros-alt"; // 🐲 U+1F432

        for (char& c : s) {
            c = (char)tolower((unsigned char)c);
            if (c == '_') c = '-';
        }

        // Strip conventional icon prefixes
        if (s.rfind("icon-fa-", 0) == 0)      s = s.substr(8);
        else if (s.rfind("icon-", 0) == 0)   s = s.substr(5);
        else if (s.rfind("fa-", 0) == 0)     s = s.substr(3);

        // Canonical aliases
        if (s == "reset" || s == "undo-alt" || s == "rotate-left" || s == "refresh" || s == "reload" || s == "sync" || s == "retweet") return "undo";
        if (s == "restore" || s == "redo-alt" || s == "rotate-right") return "redo";
        if (s == "external" || s == "open-in-new" || s == "link-external" || s == "external-link-alt" || s == "arrow-up-right") return "external-link";
        if (s == "folder-open" || s == "directory") return "folder";
        if (s == "lock-open" || s == "unlocked") return "unlock";
        if (s == "chevron-up" || s == "triangle-up" || s == "up-caret" || s == "^") return "caret-up";
        if (s == "chevron-down" || s == "triangle-down" || s == "down-caret" || s == "v") return "caret-down";
        if (s == "chevron-left" || s == "triangle-left" || s == "left-caret" || s == "<") return "caret-left";
        if (s == "chevron-right" || s == "triangle-right" || s == "right-caret" || s == ">") return "caret-right";
        if (s == "up-arrow") return "arrow-up";
        if (s == "down-arrow") return "arrow-down";
        if (s == "left-arrow") return "arrow-left";
        if (s == "right-arrow") return "arrow-right";
        if (s == "checkmark" || s == "ok" || s == "yes") return "check";
        if (s == "times" || s == "cancel" || s == "close" || s == "x") return "cross";
        if (s == "add") return "plus";
        if (s == "remove") return "minus";
        if (s == "settings" || s == "cog") return "gear";
        if (s == "info-circle" || s == "information") return "info";
        if (s == "bulb" || s == "idea" || s == "tip") return "lightbulb";
        if (s == "report") return "important";
        if (s == "octagon" || s == "stop") return "caution";
        if (s == "alert" || s == "exclamation-triangle" || s == "exclamation" || s == "exclamation-circle" || s == "warn") return "warning";
        if (s == "favorite") return "star";
        if (s == "magnifier" || s == "find") return "search";
        if (s == "aircraft" || s == "airplane") return "plane";
        if (s == "heading" || s == "hdg" || s == "navigation" || s == "rose") return "compass";
        if (s == "dot") return "circle";
        if (s == "ouroboros" || s == "dragon" || s == "gee-crest") return "ouroboros";
        if (s == "ouroboros-alt" || s == "dragon-alt") return "ouroboros-alt";
        if (s == "imgee" || s == "imgee-logo" || s == "imgee-mark" || s == "imgee-icon") return "imgee";
        if (s == "vr-follow" || s == "follow") return "magnet";

        return s;
    }

    /// Returns true if the specified string identifies a recognized vector icon.
    inline bool IsVectorIcon(const char* name) {
        if (!name || !*name) return false;
        std::string n = NormalizeIconName(name);
        return (n == "undo" || n == "redo" || n == "external-link" ||
                n == "caret-up" || n == "caret-down" || n == "caret-left" || n == "caret-right" ||
                n == "arrow-up" || n == "arrow-down" || n == "arrow-left" || n == "arrow-right" ||
                n == "check" || n == "cross" || n == "plus" || n == "minus" ||
                n == "gear" || n == "info" || n == "lightbulb" || n == "important" ||
                n == "warning" || n == "caution" || n == "star" ||
                n == "search" || n == "plane" || n == "compass" || n == "circle" || n == "square" ||
                n == "ouroboros" || n == "ouroboros-alt" || n == "imgee" || n == "magnet" ||
                n == "pause" || n == "play");
    }

    // -------------------------------------------------------------------------
    // 2. Procedural Vector Icon Renderer
    // -------------------------------------------------------------------------

    /// Actively draws a crisp procedural vector icon into draw_list inside the bounding
    /// box [pos.x .. pos.x + size, pos.y .. pos.y + size].
    /// Completely free of font atlas or texture dependencies!
    inline IMGUI_API bool DrawVectorIcon(ImDrawList* draw_list, ImVec2 pos, float size, ImU32 col, const char* name) {
        if (!draw_list || size <= 0.0f || !name || !*name) return false;

        std::string id = NormalizeIconName(name);
        if (id.empty()) return false;

        const float kPI = 3.14159265358979323846f;
        ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);

        if (id == "caret-up") {
            float r = size * 0.40f;
            ImVec2 a(center.x, center.y - r * 0.85f);
            ImVec2 b(center.x - r * 0.95f, center.y + r * 0.75f);
            ImVec2 c(center.x + r * 0.95f, center.y + r * 0.75f);
            draw_list->AddTriangleFilled(a, b, c, col);
            return true;
        }

        if (id == "caret-down") {
            float r = size * 0.40f;
            ImVec2 a(center.x, center.y + r * 0.85f);
            ImVec2 b(center.x - r * 0.95f, center.y - r * 0.75f);
            ImVec2 c(center.x + r * 0.95f, center.y - r * 0.75f);
            draw_list->AddTriangleFilled(a, b, c, col);
            return true;
        }

        if (id == "caret-left") {
            float r = size * 0.40f;
            ImVec2 a(center.x - r * 0.85f, center.y);
            ImVec2 b(center.x + r * 0.75f, center.y - r * 0.95f);
            ImVec2 c(center.x + r * 0.75f, center.y + r * 0.95f);
            draw_list->AddTriangleFilled(a, b, c, col);
            return true;
        }

        if (id == "caret-right") {
            float r = size * 0.40f;
            ImVec2 a(center.x + r * 0.85f, center.y);
            ImVec2 b(center.x - r * 0.75f, center.y - r * 0.95f);
            ImVec2 c(center.x - r * 0.75f, center.y + r * 0.95f);
            draw_list->AddTriangleFilled(a, b, c, col);
            return true;
        }

        if (id == "arrow-up" || id == "arrow-down" || id == "arrow-left" || id == "arrow-right") {
            // Crisp straight keyboard-style arrow: straight shaft + open 90-degree V-chevron arrowhead
            float dx = 0.0f;
            float dy = 0.0f;
            if (id == "arrow-up")         dy = -1.0f;
            else if (id == "arrow-down")  dy =  1.0f;
            else if (id == "arrow-left")  dx = -1.0f;
            else                          dx =  1.0f;
            const float px = -dy;
            const float py =  dx;

            const float thickness = Detail::IconMax(1.3f, size * 0.105f);
            const float half_ink  = size * 0.34f;
            // Compensate the 90-degree chevron tip inward by its outward miter extension
            // (thickness * 0.5 * sqrt(2)) so the actual inked bounds [tail .. outer_miter_tip]
            // are mathematically symmetric around center in all 4 directions.
            const float miter_ext = thickness * 0.5f * 1.41421356f;
            const float tip_dist  = (half_ink > miter_ext) ? (half_ink - miter_ext) : (half_ink * 0.5f);
            const float wing      = size * 0.24f;
            const float tip_inset = thickness * 0.35f;

            const ImVec2 tip(center.x + dx * tip_dist, center.y + dy * tip_dist);
            const ImVec2 tail(center.x - dx * half_ink, center.y - dy * half_ink);
            const ImVec2 shaft_end(tip.x - dx * tip_inset, tip.y - dy * tip_inset);
            Detail::StrokeIconLine(draw_list, tail, shaft_end, col, thickness);

            const ImVec2 head_pts[3] = {
                ImVec2(tip.x - dx * wing + px * wing, tip.y - dy * wing + py * wing),
                tip,
                ImVec2(tip.x - dx * wing - px * wing, tip.y - dy * wing - py * wing)
            };
            Detail::StrokeIconPolyline(draw_list, head_pts, 3, col, thickness, 0);
            return true;
        }

        if (id == "undo") {
            // Counter-clockwise circular arc + tangent arrowhead (matching ICON_FA_UNDO / U+21BA):
            // In ImGui screen coordinates (+Y down):
            //   -0.54*PI is ~11:00 (top-left arrowhead neck), -0.50*PI is 12:00 (top),
            //    0.00*PI is  3:00 (right),                    +0.50*PI is  6:00 (bottom),
            //   +0.72*PI is ~7:30 (bottom-left tail).
            // Sweeps counter-clockwise from bottom-left around the right to top-left!
            ImVec2 arc_center(pos.x + size * 0.52f, pos.y + size * 0.52f);
            float radius = size * 0.25f;
            float thickness = Detail::IconMax(1.2f, size * 0.095f);

            const float a_neck = -0.54f * kPI; // back of arrowhead sits directly on the circle here
            const float a_stroke_start = a_neck - 0.10f; // extend stroke slightly inside triangle body
            const float a_tail =  0.72f * kPI;
            draw_list->PathArcTo(arc_center, radius, a_stroke_start, a_tail, 16);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, thickness, 0);
#else
            draw_list->PathStroke(col, 0, thickness);
#endif
            const float a_dir = a_neck - 0.08f;
            const float cos_d = std::cos(a_dir);
            const float sin_d = std::sin(a_dir);
            const float tx =  sin_d; // counter-clockwise tangent
            const float ty = -cos_d;
            const float nx =  cos_d; // outward normal
            const float ny =  sin_d;

            const float arrow_len = radius * 0.95f;
            const float arrow_w   = radius * 0.66f;
            ImVec2 back(arc_center.x + radius * std::cos(a_neck), arc_center.y + radius * std::sin(a_neck));
            ImVec2 tip(back.x + tx * arrow_len, back.y + ty * arrow_len);
            ImVec2 p1(back.x + nx * arrow_w, back.y + ny * arrow_w);
            ImVec2 p2(back.x - nx * arrow_w, back.y - ny * arrow_w);
            // Clockwise winding in screen space (+Y down): (tip, p1, p2)
            draw_list->AddTriangleFilled(tip, p1, p2, col);
            return true;
        }

        if (id == "redo") {
            // Clockwise circular arc + tangent arrowhead (horizontal mirror of undo)
            ImVec2 arc_center(pos.x + size * 0.48f, pos.y + size * 0.52f);
            float radius = size * 0.25f;
            float thickness = Detail::IconMax(1.2f, size * 0.095f);

            const float a_tail = 0.28f * kPI;
            const float a_neck = 1.54f * kPI; // back of arrowhead sits directly on the circle here
            const float a_stroke_end = a_neck + 0.10f; // extend stroke slightly inside triangle body
            draw_list->PathArcTo(arc_center, radius, a_tail, a_stroke_end, 16);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, thickness, 0);
#else
            draw_list->PathStroke(col, 0, thickness);
#endif
            const float a_dir = a_neck + 0.08f;
            const float cos_d = std::cos(a_dir);
            const float sin_d = std::sin(a_dir);
            const float tx = -sin_d; // clockwise tangent
            const float ty =  cos_d;
            const float nx =  cos_d; // outward normal
            const float ny =  sin_d;

            const float arrow_len = radius * 0.95f;
            const float arrow_w   = radius * 0.66f;
            ImVec2 back(arc_center.x + radius * std::cos(a_neck), arc_center.y + radius * std::sin(a_neck));
            ImVec2 tip(back.x + tx * arrow_len, back.y + ty * arrow_len);
            ImVec2 p1(back.x + nx * arrow_w, back.y + ny * arrow_w);
            ImVec2 p2(back.x - nx * arrow_w, back.y - ny * arrow_w);
            // Clockwise winding in screen space (+Y down): (tip, p2, p1)
            draw_list->AddTriangleFilled(tip, p2, p1, col);
            return true;
        }

        if (id == "check") {
            float thickness = Detail::IconMax(1.5f, size * 0.12f);
            float s = size * 0.70f;
            const ImVec2 pts[3] = {
                ImVec2(center.x - s * 0.38f, center.y + s * 0.05f),
                ImVec2(center.x - s * 0.08f, center.y + s * 0.38f),
                ImVec2(center.x + s * 0.42f, center.y - s * 0.38f)
            };
            Detail::StrokeIconPolyline(draw_list, pts, 3, col, thickness, 0);
            return true;
        }

        if (id == "cross") {
            float thickness = Detail::IconMax(1.5f, size * 0.12f);
            float r = size * 0.28f;
            Detail::StrokeIconLine(draw_list, ImVec2(center.x - r, center.y - r), ImVec2(center.x + r, center.y + r), col, thickness);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x + r, center.y - r), ImVec2(center.x - r, center.y + r), col, thickness);
            return true;
        }

        if (id == "plus") {
            float thickness = Detail::IconMax(1.5f, size * 0.12f);
            float r = size * 0.32f;
            Detail::StrokeIconLine(draw_list, ImVec2(center.x - r, center.y), ImVec2(center.x + r, center.y), col, thickness);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y - r), ImVec2(center.x, center.y + r), col, thickness);
            return true;
        }

        if (id == "minus") {
            float thickness = Detail::IconMax(1.5f, size * 0.12f);
            float r = size * 0.32f;
            Detail::StrokeIconLine(draw_list, ImVec2(center.x - r, center.y), ImVec2(center.x + r, center.y), col, thickness);
            return true;
        }

        if (id == "gear") {
            float r_outer = size * 0.43f;
            float r_inner = size * 0.31f;
            float r_hole  = size * 0.16f;
            float r_mid   = (r_inner + r_hole) * 0.5f;
            float ring_th = r_inner - r_hole;
            const int teeth = 8;
            const float half_tip  = kPI / (teeth * 2.8f);
            const float half_base = half_tip + 0.10f;
            for (int t = 0; t < teeth; ++t) {
                float ac = (t * 2.0f * kPI) / teeth;
                float a0 = ac - half_tip;
                float a1 = ac + half_tip;
                ImVec2 tip(center.x + r_outer * std::cos(a0), center.y + r_outer * std::sin(a0));
                ImVec2 tip2(center.x + r_outer * std::cos(a1), center.y + r_outer * std::sin(a1));
                ImVec2 b0(center.x + r_mid * std::cos(ac - half_base), center.y + r_mid * std::sin(ac - half_base));
                ImVec2 b1(center.x + r_mid * std::cos(ac + half_base), center.y + r_mid * std::sin(ac + half_base));
                draw_list->AddQuadFilled(b0, tip, tip2, b1, col);
            }
            draw_list->AddCircle(center, r_mid, col, 24, ring_th);
            return true;
        }

        if (id == "info") {
            const float r = size * 0.42f;
            const float thickness = Detail::IconMin(2.5f, Detail::IconMax(1.2f, size * 0.095f));
            draw_list->AddCircle(center, r, col, 24, thickness);
            draw_list->AddCircleFilled(ImVec2(center.x, center.y - r * 0.42f), thickness * 0.75f, col, 12);
            Detail::StrokeIconLine(draw_list,
                                   ImVec2(center.x, center.y - r * 0.08f),
                                   ImVec2(center.x, center.y + r * 0.50f),
                                   col,
                                   thickness * 1.15f);
            return true;
        }

        if (id == "lightbulb") {
            float thickness = Detail::IconMax(1.2f, size * 0.09f);
            ImVec2 bulb_c(center.x, center.y - size * 0.11f);
            float r = size * 0.29f;
            float neck_half_w = r * 0.56f;
            float neck_bot_y = center.y + size * 0.23f;

            // Single continuous closed symmetric silhouette: bulb dome + tapered neck + flat base
            draw_list->PathClear();
            const int arc_segs = 16;
            const float half_sweep = 0.74f * kPI;
            for (int i = 0; i <= arc_segs; ++i) {
                float frac = (static_cast<float>(i) / static_cast<float>(arc_segs)) - 0.5f;
                float a = 1.5f * kPI + frac * (2.0f * half_sweep);
                draw_list->PathLineTo(ImVec2(bulb_c.x + r * std::cos(a), bulb_c.y + r * std::sin(a)));
            }
            draw_list->PathLineTo(ImVec2(center.x + neck_half_w, neck_bot_y));
            draw_list->PathLineTo(ImVec2(center.x - neck_half_w, neck_bot_y));
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, thickness, ImDrawFlags_Closed);
#else
            draw_list->PathStroke(col, ImDrawFlags_Closed, thickness);
#endif

            // Crisp zero-bias screw-cap bar beneath the flat base:
            float cap_half_w = neck_half_w * 0.72f;
            float cap_y = neck_bot_y + Detail::IconMax(1.8f, size * 0.135f);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x - cap_half_w, cap_y), ImVec2(center.x + cap_half_w, cap_y), col, thickness);
            return true;
        }

        if (id == "important") {
            float r = size * 0.38f;
            float thickness = Detail::IconMax(1.2f, size * 0.09f);
            draw_list->AddCircle(center, r, col, 16, thickness);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y - r * 0.48f), ImVec2(center.x, center.y + r * 0.12f), col, thickness * 1.35f);
            draw_list->AddCircleFilled(ImVec2(center.x, center.y + r * 0.46f), Detail::IconMax(1.0f, size * 0.065f), col, 8);
            return true;
        }

        if (id == "caution") {
            float r = size * 0.39f;
            float thickness = Detail::IconMax(1.2f, size * 0.09f);
            ImVec2 pts[8];
            for (int i = 0; i < 8; ++i) {
                float a = (i * kPI * 0.25f) + (kPI * 0.125f);
                pts[i] = ImVec2(center.x + r * std::cos(a), center.y + r * std::sin(a));
            }
            Detail::StrokeIconPolyline(draw_list, pts, 8, col, thickness, ImDrawFlags_Closed);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y - r * 0.46f), ImVec2(center.x, center.y + r * 0.10f), col, thickness * 1.35f);
            draw_list->AddCircleFilled(ImVec2(center.x, center.y + r * 0.44f), Detail::IconMax(1.0f, size * 0.065f), col, 8);
            return true;
        }

        if (id == "warning") {
            float h = size * 0.40f;
            float thickness = Detail::IconMax(1.3f, size * 0.09f);
            ImVec2 a(center.x, center.y - h);
            ImVec2 b(center.x - h * 1.05f, center.y + h * 0.85f);
            ImVec2 c(center.x + h * 1.05f, center.y + h * 0.85f);
            draw_list->AddTriangle(a, b, c, col, thickness);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y - h * 0.30f), ImVec2(center.x, center.y + h * 0.25f), col, thickness);
            draw_list->AddCircleFilled(ImVec2(center.x, center.y + h * 0.55f), Detail::IconMax(1.0f, size * 0.065f), col, 8);
            return true;
        }

        if (id == "star") {
            const int points = 5;
            float r_out = size * 0.42f;
            float r_in  = size * 0.17f;
            ImVec2 pts[10];
            for (int p = 0; p < points * 2; ++p) {
                float a = (p * kPI) / points - (kPI * 0.5f);
                float r = (p % 2 == 0) ? r_out : r_in;
                pts[p] = ImVec2(center.x + r * std::cos(a), center.y + r * std::sin(a));
            }
            // A 5-pointed star is concave; decompose into 5 convex point kites + inner pentagon
            // so outer edges get a clean single-pass AA fringe and inner seams are covered.
            for (int i = 0; i < points; ++i) {
                const ImVec2 kite[4] = {
                    center,
                    pts[(2 * i + 9) % 10],
                    pts[2 * i],
                    pts[(2 * i + 1) % 10]
                };
                draw_list->AddConvexPolyFilled(kite, 4, col);
            }
            const ImVec2 inner_pent[5] = { pts[1], pts[3], pts[5], pts[7], pts[9] };
            draw_list->AddConvexPolyFilled(inner_pent, 5, col);
            return true;
        }

        if (id == "search") {
            float r = size * 0.22f;
            float thickness = Detail::IconMax(1.2f, size * 0.09f);
            ImVec2 ring_center(center.x - size * 0.06f, center.y - size * 0.06f);
            draw_list->AddCircle(ring_center, r, col, 16, thickness);
            ImVec2 h_start(ring_center.x + r * 0.707f, ring_center.y + r * 0.707f);
            ImVec2 h_end(center.x + size * 0.38f, center.y + size * 0.38f);
            Detail::StrokeIconLine(draw_list, h_start, h_end, col, thickness * 1.4f);
            return true;
        }

        if (id == "plane") {
            // Swept-wing aircraft silhouette
            float s = size * 0.42f;
            ImVec2 nose(center.x, center.y - s * 0.90f);
            ImVec2 tail(center.x, center.y + s * 0.90f);
            Detail::StrokeIconLine(draw_list, nose, tail, col, Detail::IconMax(1.5f, size * 0.12f));
            // Main wings
            const ImVec2 wing_pts[3] = {
                ImVec2(center.x - s * 0.95f, center.y + s * 0.10f),
                ImVec2(center.x, center.y - s * 0.20f),
                ImVec2(center.x + s * 0.95f, center.y + s * 0.10f)
            };
            Detail::StrokeIconPolyline(draw_list, wing_pts, 3, col, Detail::IconMax(1.3f, size * 0.10f), 0);
            // Tail stabilizer (swept aft/downward matching the main wings)
            const ImVec2 tail_pts[3] = {
                ImVec2(center.x - s * 0.45f, center.y + s * 0.90f),
                ImVec2(center.x, center.y + s * 0.68f),
                ImVec2(center.x + s * 0.45f, center.y + s * 0.90f)
            };
            Detail::StrokeIconPolyline(draw_list, tail_pts, 3, col, Detail::IconMax(1.1f, size * 0.08f), 0);
            return true;
        }

        if (id == "compass") {
            // Crisp aviation/navigation compass: bezel ring + 4 cardinal ticks + diamond needle
            const float r = size * 0.42f;
            const float thickness = Detail::IconMin(2.3f, Detail::IconMax(1.2f, size * 0.085f));
            draw_list->AddCircle(center, r, col, 24, thickness);

            const float tick_outer = r - thickness * 0.35f;
            const float tick_inner = r * 0.74f;
            const float tick_th    = Detail::IconMax(1.0f, thickness * 0.80f);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y - tick_outer), ImVec2(center.x, center.y - tick_inner), col, tick_th);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x, center.y + tick_outer), ImVec2(center.x, center.y + tick_inner), col, tick_th);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x - tick_outer, center.y), ImVec2(center.x - tick_inner, center.y), col, tick_th);
            Detail::StrokeIconLine(draw_list, ImVec2(center.x + tick_outer, center.y), ImVec2(center.x + tick_inner, center.y), col, tick_th);

            const float needle_len = r * 0.66f;
            const float needle_w   = r * 0.27f;
            const ImVec2 n_tip(center.x, center.y - needle_len);
            const ImVec2 s_tip(center.x, center.y + needle_len);
            const ImVec2 l_waist(center.x - needle_w, center.y);
            const ImVec2 r_waist(center.x + needle_w, center.y);
            draw_list->AddTriangleFilled(n_tip, r_waist, l_waist, col);
            const ImVec2 s_pts[3] = { l_waist, s_tip, r_waist };
            Detail::StrokeIconPolyline(draw_list, s_pts, 3, col, Detail::IconMax(1.0f, thickness * 0.85f), 0);
            return true;
        }

        if (id == "circle") {
            draw_list->AddCircleFilled(center, size * 0.30f, col, 16);
            return true;
        }

        if (id == "square") {
            float r = size * 0.30f;
            draw_list->AddRectFilled(ImVec2(center.x - r, center.y - r), ImVec2(center.x + r, center.y + r), col, size * 0.08f);
            return true;
        }

        if (id == "external-link") {
            float thickness = Detail::IconMax(1.2f, size * 0.095f);
            // Box with open top-right corner (single mitered polyline)
            const ImVec2 box_pts[5] = {
                ImVec2(pos.x + size * 0.40f, pos.y + size * 0.32f),
                ImVec2(pos.x + size * 0.12f, pos.y + size * 0.32f),
                ImVec2(pos.x + size * 0.12f, pos.y + size * 0.88f),
                ImVec2(pos.x + size * 0.68f, pos.y + size * 0.88f),
                ImVec2(pos.x + size * 0.68f, pos.y + size * 0.52f)
            };
            Detail::StrokeIconPolyline(draw_list, box_pts, 5, col, thickness, 0);

            // 45-degree breakout arrow + mitered arrowhead
            ImVec2 a_tail(pos.x + size * 0.42f, pos.y + size * 0.58f);
            ImVec2 a_tip(pos.x + size * 0.88f, pos.y + size * 0.12f);
            Detail::StrokeIconLine(draw_list, a_tail, a_tip, col, thickness);

            float fin = size * 0.28f;
            const ImVec2 head_pts[3] = {
                ImVec2(a_tip.x - fin, a_tip.y),
                a_tip,
                ImVec2(a_tip.x, a_tip.y + fin)
            };
            Detail::StrokeIconPolyline(draw_list, head_pts, 3, col, thickness, 0);
            return true;
        }

        if (id == "ouroboros" || id == "ouroboros-alt") {
            // House of Gee Ouroboros Chinese Dragons (born from swapped Lightbox arc/jaw radians!)
            const float ar = size * 0.38f;
            const float u  = ar / 5.4f;
            const float stroke_arc = Detail::IconMax(1.15f, 1.65f * u);
            const float stroke_jaw = Detail::IconMax(1.10f, 1.60f * u);
            draw_list->PathClear();
            if (id == "ouroboros") {
                draw_list->PathArcTo(center, ar, -0.59f, 4.11f, 20);
            } else {
                draw_list->PathArcTo(center, ar, -2.55f, 2.15f, 20);
            }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, stroke_arc, 0);
#else
            draw_list->PathStroke(col, 0, stroke_arc);
#endif
            if (id == "ouroboros") {
                const ImVec2 tip(center.x + std::cos(-2.55f) * ar, center.y + std::sin(-2.55f) * ar);
                const ImVec2 jaws[3] = {
                    ImVec2(tip.x + 3.6f * u, tip.y - 1.2f * u),
                    tip,
                    ImVec2(tip.x + 0.8f * u, tip.y + 3.4f * u)
                };
                Detail::StrokeIconPolyline(draw_list, jaws, 3, col, stroke_jaw, 0);
            } else {
                const ImVec2 tip(center.x + std::cos(-0.59f) * ar, center.y + std::sin(-0.59f) * ar);
                const ImVec2 jaws[3] = {
                    ImVec2(tip.x - 3.6f * u, tip.y - 1.2f * u),
                    tip,
                    ImVec2(tip.x - 0.8f * u, tip.y - 0.0f + 3.4f * u)
                };
                Detail::StrokeIconPolyline(draw_list, jaws, 3, col, stroke_jaw, 0);
            }
            return true;
        }

        if (id == "imgee") {
            // Crisp minimal ImGee mark: rounded cockpit-window frame enclosing a bold geometric "G"
            const float frame_inset = size * 0.10f;
            const float sw_frame    = Detail::IconMax(1.10f, size * 0.085f);
            const ImVec2 f_min(pos.x + frame_inset, pos.y + frame_inset);
            const ImVec2 f_max(pos.x + size - frame_inset, pos.y + size - frame_inset);
            Detail::StrokeIconRect(draw_list, f_min, f_max, col, size * 0.22f, sw_frame);

            const float gr   = size * 0.255f;
            const float sw_g = Detail::IconMax(1.25f, size * 0.105f);
            draw_list->PathClear();
            draw_list->PathArcTo(center, gr, 0.0f, 1.76f * 3.14159265f, 20);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, sw_g, 0);
#else
            draw_list->PathStroke(col, 0, sw_g);
#endif
            Detail::StrokeIconLine(
                draw_list,
                ImVec2(center.x - size * 0.01f, center.y),
                ImVec2(center.x + gr + sw_g * 0.35f, center.y),
                col, sw_g);
            return true;
        }
        if (id == "magnet") {
            // Crisp zero-bias symmetric U-magnet: two flat top pole-tip accents + smooth bottom U-arch
            const float mr        = size * 0.28f;
            const float sw        = Detail::IconMax(1.4f, size * 0.155f);
            const float cap_hw    = sw * 0.58f;
            const float top_y     = pos.y + size * 0.13f;
            const float tip_bot_y = pos.y + size * 0.24f;
            const float body_y    = pos.y + size * 0.33f;
            const float arch_cy   = pos.y + size * 0.54f;

            draw_list->AddRectFilled(ImVec2(center.x - mr - cap_hw, top_y),
                                     ImVec2(center.x - mr + cap_hw, tip_bot_y), col);
            draw_list->AddRectFilled(ImVec2(center.x + mr - cap_hw, top_y),
                                     ImVec2(center.x + mr + cap_hw, tip_bot_y), col);

            draw_list->PathClear();
            draw_list->PathLineTo(ImVec2(center.x - mr, body_y));
            draw_list->PathLineTo(ImVec2(center.x - mr, arch_cy));
            draw_list->PathArcTo(ImVec2(center.x, arch_cy), mr, kPI, 0.0f, 18);
            draw_list->PathLineTo(ImVec2(center.x + mr, body_y));
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, sw, 0);
#else
            draw_list->PathStroke(col, 0, sw);
#endif
            return true;
        }
        if (id == "pause") {
            // Two slim, refined vertical rounded bars centered symmetrically inside [pos .. pos + size]
            const float bar_w  = size * 0.16f;
            const float gap    = size * 0.20f;
            const float bar_h  = size * 0.62f;
            const float tot_w  = bar_w * 2.0f + gap;
            const float x0     = center.x - tot_w * 0.5f;
            const float y0     = center.y - bar_h * 0.5f;
            const float r      = Detail::IconMin(size * 0.045f, bar_w * 0.35f);
            draw_list->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + bar_w, y0 + bar_h), col, r);
            draw_list->AddRectFilled(ImVec2(x0 + bar_w + gap, y0), ImVec2(x0 + tot_w, y0 + bar_h), col, r);
            return true;
        }
        if (id == "play") {
            // Optically centered right-pointing triangle matching DrawTickerPlayGlyph's optical balance
            const float x0 = center.x - size * 0.23f;
            const float x1 = center.x + size * 0.35f;
            const float hy = size * 0.34f;
            draw_list->AddTriangleFilled(
                ImVec2(x0, center.y - hy),
                ImVec2(x0, center.y + hy),
                ImVec2(x1, center.y),
                col);
            return true;
        }

        return false;
    }

    /// Returns the actual inked horizontal span [out_min_frac, out_max_frac]
    /// (fractions of `size`, relative to pos.x in [0..1], including stroke/miter)
    /// for any recognized vector icon name or alias. Defaults to [0.10f, 0.90f].
    inline IMGUI_API void GetVectorIconHorizontalBounds(const char* name,
                                                        float& out_min_frac,
                                                        float& out_max_frac) {
        out_min_frac = 0.10f;
        out_max_frac = 0.90f;
        if (!name || !*name) return;

        const std::string id = NormalizeIconName(name);
        if (id.empty()) return;

        if      (id == "undo")          { out_min_frac = 0.256f; out_max_frac = 0.817f; }
        else if (id == "redo")          { out_min_frac = 0.183f; out_max_frac = 0.744f; }
        else if (id == "external-link") { out_min_frac = 0.072f; out_max_frac = 0.928f; }
        else if (id == "caret-up")      { out_min_frac = 0.120f; out_max_frac = 0.880f; }
        else if (id == "caret-down")    { out_min_frac = 0.120f; out_max_frac = 0.880f; }
        else if (id == "caret-left")    { out_min_frac = 0.160f; out_max_frac = 0.800f; }
        else if (id == "caret-right")   { out_min_frac = 0.200f; out_max_frac = 0.840f; }
        else if (id == "arrow-up")      { out_min_frac = 0.223f; out_max_frac = 0.777f; }
        else if (id == "arrow-down")    { out_min_frac = 0.223f; out_max_frac = 0.777f; }
        else if (id == "arrow-left")    { out_min_frac = 0.197f; out_max_frac = 0.840f; }
        else if (id == "arrow-right")   { out_min_frac = 0.160f; out_max_frac = 0.803f; }
        else if (id == "check")         { out_min_frac = 0.190f; out_max_frac = 0.844f; }
        else if (id == "cross")         { out_min_frac = 0.178f; out_max_frac = 0.822f; }
        else if (id == "plus")          { out_min_frac = 0.180f; out_max_frac = 0.820f; }
        else if (id == "minus")         { out_min_frac = 0.180f; out_max_frac = 0.820f; }
        else if (id == "gear")          { out_min_frac = 0.074f; out_max_frac = 0.926f; }
        else if (id == "info")          { out_min_frac = 0.053f; out_max_frac = 0.947f; }
        else if (id == "lightbulb")     { out_min_frac = 0.167f; out_max_frac = 0.833f; }
        else if (id == "important")     { out_min_frac = 0.097f; out_max_frac = 0.903f; }
        else if (id == "warning")       { out_min_frac = 0.041f; out_max_frac = 0.959f; }
        else if (id == "caution")       { out_min_frac = 0.095f; out_max_frac = 0.905f; }
        else if (id == "star")          { out_min_frac = 0.101f; out_max_frac = 0.899f; }
        else if (id == "search")        { out_min_frac = 0.197f; out_max_frac = 0.925f; }
        else if (id == "plane")         { out_min_frac = 0.086f; out_max_frac = 0.914f; }
        else if (id == "compass")       { out_min_frac = 0.058f; out_max_frac = 0.942f; }
        else if (id == "circle")        { out_min_frac = 0.200f; out_max_frac = 0.800f; }
        else if (id == "square")        { out_min_frac = 0.200f; out_max_frac = 0.800f; }
        else if (id == "ouroboros")     { out_min_frac = 0.062f; out_max_frac = 0.936f; }
        else if (id == "ouroboros-alt") { out_min_frac = 0.141f; out_max_frac = 0.938f; }
        else if (id == "imgee")         { out_min_frac = 0.058f; out_max_frac = 0.942f; }
        else if (id == "magnet")        { out_min_frac = 0.130f; out_max_frac = 0.870f; }
        else if (id == "pause")         { out_min_frac = 0.240f; out_max_frac = 0.760f; }
        else if (id == "play")          { out_min_frac = 0.270f; out_max_frac = 0.850f; }
    }

    // -------------------------------------------------------------------------
    // 2b. Unified Named-Texture -> Procedural Vector Icon Resolution
    // -------------------------------------------------------------------------

#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
    namespace Detail {
        typedef ImTextureID (*NamedTextureResolverFn)(const char* name, ImVec2* outSize);
        inline NamedTextureResolverFn& GetNamedTextureResolver() {
            static NamedTextureResolverFn s_Resolver = nullptr;
            return s_Resolver;
        }
    }
#endif
#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
    namespace Detail {
        inline uint32_t& GetNamedTextureResolverEpoch() {
            static uint32_t s_Epoch = 1u;
            return s_Epoch;
        }
    }
#endif
#ifndef IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
    inline void SetNamedTextureResolver(Detail::NamedTextureResolverFn fn) {
        Detail::GetNamedTextureResolver() = fn;
        ++Detail::GetNamedTextureResolverEpoch();
    }
#endif

    namespace Detail {
        typedef ImTextureID (*IconTextureFallbackResolverFn)(const char* name, ImVec2* outSize);
        inline IconTextureFallbackResolverFn& GetIconTextureFallbackResolver() {
            static IconTextureFallbackResolverFn s_Fn = nullptr;
            return s_Fn;
        }

        inline ImTextureID QueryRegisteredNamedTexture(const char* name, ImVec2* out_size) {
            if (!name || !*name) return (ImTextureID)0;
            ImVec2 native_sz(0.0f, 0.0f);
            ImTextureID tex = (ImTextureID)0;
#if defined(IMGEE_HOST_BACKEND_H)
            const ImGee::HostBackend& backend = ImGee::GetHostBackend();
            if (backend.ResolveNamedTexture) {
                tex = backend.ResolveNamedTexture(name, &native_sz, backend.UserData);
            }
#endif
            if (tex == (ImTextureID)0 && GetNamedTextureResolver()) {
                tex = GetNamedTextureResolver()(name, &native_sz);
            }
            if (tex == (ImTextureID)0 && GetIconTextureFallbackResolver()) {
                tex = GetIconTextureFallbackResolver()(name, &native_sz);
            }
            if (tex != (ImTextureID)0 && out_size) {
                *out_size = native_sz;
            }
            return tex;
        }

        // Decodes a single 3-byte UTF-8 Private Use Area codepoint (U+E000..U+F8FF,
        // covering all FontAwesome 5/6 ICON_FA_* macros). Returns false for any
        // non-PUA or multi-codepoint string.
        inline bool DecodeSinglePuaUtf8(const char* name, unsigned int& out_cp) {
            if (!name) return false;
            const unsigned char b0 = static_cast<unsigned char>(name[0]);
            if (b0 != 0xEEu && b0 != 0xEFu) return false;
            const unsigned char b1 = static_cast<unsigned char>(name[1]);
            if ((b1 & 0xC0u) != 0x80u) return false;
            const unsigned char b2 = static_cast<unsigned char>(name[2]);
            if ((b2 & 0xC0u) != 0x80u) return false;
            if (name[3] != '\0') return false;
            const unsigned int cp = ((static_cast<unsigned int>(b0 & 0x0Fu) << 12) |
                                     (static_cast<unsigned int>(b1 & 0x3Fu) << 6) |
                                     static_cast<unsigned int>(b2 & 0x3Fu));
            if (cp < 0xE000u || cp > 0xF8FFu) return false;
            out_cp = cp;
            return true;
        }

        // Returns true strictly when the active ImGui font contains a non-fallback glyph
        // for `cp` (e.g. merged FontAwesome), returning false cleanly when unmerged so
        // callers never render garbled tofu boxes.
        inline bool ActiveFontHasPuaGlyph(unsigned int cp) {
            if (ImGui::GetCurrentContext() == nullptr) return false;
            ImFont* font = ImGui::GetFont();
            if (!font) return false;
            const ImWchar wc = static_cast<ImWchar>(cp);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            if (ImFontBaked* baked = ImGui::GetFontBaked()) {
                return baked->FindGlyphNoFallback(wc) != nullptr;
            }
            return font->IsGlyphInFont(wc);
#else
            return font->FindGlyphNoFallback(wc) != nullptr;
#endif
        }

        inline bool DrawPuaIconGlyph(ImDrawList* draw_list,
                                     ImVec2 pos,
                                     float size,
                                     ImU32 col,
                                     const char* name,
                                     ImVec2* out_rendered_size = nullptr);

        inline bool& GetPreferFontAwesomeIconsStorage() {
            static bool s_Prefer = true;
            return s_Prefer;
        }

        // Encodes a single PUA codepoint (U+E000..U+F8FF) into a NUL-terminated 3-byte UTF-8 buffer.
        inline void EncodePuaUtf8(unsigned int cp, char out_utf8[4]) {
            out_utf8[0] = static_cast<char>(0xE0u | ((cp >> 12) & 0x0Fu));
            out_utf8[1] = static_cast<char>(0x80u | ((cp >> 6)  & 0x3Fu));
            out_utf8[2] = static_cast<char>(0x80u | (cp         & 0x3Fu));
            out_utf8[3] = '\0';
        }

        // Lightweight semantic icon name -> FontAwesome 5/6 Free Solid PUA codepoint lookup.
        // Returns 0 when no canonical FA5/6 Free Solid glyph maps to `name` (e.g. custom crests).
        inline unsigned int LookupSemanticFontAwesomeCodepoint(const char* name) {
            if (!name || !*name) return 0u;
            const std::string id = NormalizeIconName(name);
            if (id.empty()) return 0u;

            if (id == "info")                                         return 0xF05Au; // fa-info-circle
            if (id == "check")                                        return 0xF00Cu; // fa-check
            if (id == "success" || id == "check-circle")              return 0xF058u; // fa-check-circle
            if (id == "warning")                                      return 0xF071u; // fa-exclamation-triangle
            if (id == "error" || id == "times-circle")                return 0xF057u; // fa-times-circle
            if (id == "cross")                                        return 0xF00Du; // fa-times (close/times/cancel/x)
            if (id == "pause")                                        return 0xF04Cu; // fa-pause
            if (id == "pin" || id == "thumbtack")                     return 0xF08Du; // fa-thumbtack
            if (id == "search")                                       return 0xF002u; // fa-search
            if (id == "gear")                                         return 0xF013u; // fa-cog
            if (id == "undo")                                         return 0xF0E2u; // fa-undo
            if (id == "redo")                                         return 0xF01Eu; // fa-redo
            if (id == "compass")                                      return 0xF14Eu; // fa-compass
            if (id == "copy" || id == "clone")                        return 0xF0C5u; // fa-copy
            if (id == "external-link")                                return 0xF35Du; // fa-external-link-alt
            if (id == "star")                                         return 0xF005u; // fa-star
            if (id == "folder")                                       return 0xF07Bu; // fa-folder
            if (id == "file")                                         return 0xF15Bu; // fa-file
            if (id == "book")                                         return 0xF02Du; // fa-book
            if (id == "book-open" || id == "open-book" || id == "guide") return 0xF518u; // fa-book-open
            if (id == "help" || id == "question" || id == "question-circle") return 0xF059u; // fa-question-circle
            if (id == "plus")                                         return 0xF067u; // fa-plus
            if (id == "minus")                                        return 0xF068u; // fa-minus
            if (id == "lightbulb")                                    return 0xF0EBu; // fa-lightbulb
            if (id == "important" || id == "caution")                 return 0xF06Au; // fa-exclamation-circle
            if (id == "plane")                                        return 0xF072u; // fa-plane
            if (id == "caret-up")                                     return 0xF0D8u; // fa-caret-up
            if (id == "caret-down")                                   return 0xF0D7u; // fa-caret-down
            if (id == "caret-left")                                   return 0xF0D9u; // fa-caret-left
            if (id == "caret-right")                                  return 0xF0DAu; // fa-caret-right
            if (id == "arrow-up")                                     return 0xF062u; // fa-arrow-up
            if (id == "arrow-down")                                   return 0xF063u; // fa-arrow-down
            if (id == "arrow-left")                                   return 0xF060u; // fa-arrow-left
            if (id == "arrow-right")                                  return 0xF061u; // fa-arrow-right
            if (id == "circle")                                       return 0xF111u; // fa-circle
            if (id == "square")                                       return 0xF0C8u; // fa-square
            if (id == "lock")                                         return 0xF023u; // fa-lock
            if (id == "unlock")                                       return 0xF09Cu; // fa-unlock
            if (id == "play")                                         return 0xF04Bu; // fa-play
            if (id == "trash" || id == "delete")                      return 0xF1F8u; // fa-trash
            if (id == "save")                                         return 0xF0C7u; // fa-save
            if (id == "download")                                     return 0xF019u; // fa-download
            if (id == "upload")                                       return 0xF093u; // fa-upload
            if (id == "bell")                                         return 0xF0F3u; // fa-bell
            if (id == "home")                                         return 0xF015u; // fa-home
            if (id == "sliders")                                      return 0xF1DEu; // fa-sliders-h
            if (id == "eye")                                          return 0xF06Eu; // fa-eye
            if (id == "eye-slash")                                    return 0xF070u; // fa-eye-slash
            if (id == "magnet")                                       return 0xF076u; // fa-magnet
            return 0u;
        }

        inline bool DrawPuaCodepointGlyph(ImDrawList* draw_list,
                                          ImVec2 pos,
                                          float size,
                                          ImU32 col,
                                          unsigned int cp,
                                          ImVec2* out_rendered_size = nullptr) {
            if (!draw_list || size <= 0.0f || cp < 0xE000u || cp > 0xF8FFu) return false;
            if (ImGui::GetCurrentContext() == nullptr) return false;
            ImFont* font = ImGui::GetFont();
            if (!font) return false;

            const ImWchar wc = static_cast<ImWchar>(cp);
            const ImFontGlyph* g = nullptr;
            float ref_size = 0.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            if (ImFontBaked* baked = ImGui::GetFontBaked()) {
                g = baked->FindGlyphNoFallback(wc);
                ref_size = baked->Size;
            }
            if (!g) {
                if (!font->IsGlyphInFont(wc)) return false;
                if (ImFontBaked* baked_at = font->GetFontBaked(size)) {
                    g = baked_at->FindGlyphNoFallback(wc);
                    ref_size = baked_at->Size;
                }
            }
            if (!g) return false;
#else
            g = font->FindGlyphNoFallback(wc);
            ref_size = font->FontSize;
            if (!g) return false;
#endif
            if (ref_size <= 0.0f) {
                ref_size = (std::max)(1.0f, ImGui::GetFontSize());
            }

            char utf8[4];
            EncodePuaUtf8(cp, utf8);
            const char* utf8_end = utf8 + 3;

            // Size optically by actual inked glyph bounds so merged FontAwesome glyphs
            // (often merged at -2px / ~0.80x into Roboto) fill ~88% of `size` and center
            // on their inked midpoint rather than the host font's ascender/descender box.
            const float ink_w   = g->X1 - g->X0;
            const float ink_h   = g->Y1 - g->Y0;
            const float ink_max = (ink_w > ink_h) ? ink_w : ink_h;
            if (ink_max > 0.0f) {
                // fa-pause (0xF04C) has very high solid-slab ink density; apply ~0.82x optical trim
                // so its inline weight balances cleanly next to fa-times, fa-cog, and fa-play.
                const float optical_fill = (cp == 0xF04Cu) ? 0.72f : 0.88f;
                const float target_ink   = size * optical_fill;
                float glyph_px = ref_size * (target_ink / ink_max);
                const float min_px = size * 0.50f;
                const float max_px = size * 1.65f;
                if (glyph_px < min_px) glyph_px = min_px;
                if (glyph_px > max_px) glyph_px = max_px;

                const ImFontGlyph* draw_g = g;
                float scale_ratio = glyph_px / ref_size;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                ImFontBaked* draw_baked = nullptr;
                if (ImFontBaked* target_baked = font->GetFontBaked(glyph_px)) {
                    if (const ImFontGlyph* tg = target_baked->FindGlyphNoFallback(wc)) {
                        if (tg->X1 > tg->X0 || tg->Y1 > tg->Y0) {
                            draw_g      = tg;
                            draw_baked  = target_baked;
                            scale_ratio = (target_baked->Size > 0.0f) ? (glyph_px / target_baked->Size) : 1.0f;
                        }
                    }
                }
#endif
                const float rw = (draw_g->X1 > draw_g->X0) ? ((draw_g->X1 - draw_g->X0) * scale_ratio) : size;
                const float rh = (draw_g->Y1 > draw_g->Y0) ? ((draw_g->Y1 - draw_g->Y0) * scale_ratio) : size;

                // Emit the glyph atlas quad directly centered on (pos + size * 0.5f) and snapped to
                // the device pixel grid (1px on 1x displays, 0.5px on 2x Retina) so ImFont::RenderText's
                // integer IM_TRUNC(pos) + fractional oversample X0 offset never introduces a ~1px left bias.
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                ImFontAtlas* const glyph_atlas = font->OwnerAtlas;
#else
                ImFontAtlas* const glyph_atlas = font->ContainerAtlas;
#endif
                if (draw_g->Visible && glyph_atlas != nullptr && rw > 0.0f && rh > 0.0f) {
                    float snap_density = (std::max)(1.0f, ImGui::GetIO().DisplayFramebufferScale.x);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                    if (draw_baked && draw_baked->RasterizerDensity > snap_density) {
                        snap_density = draw_baked->RasterizerDensity;
                    }
#endif
                    const float qx0 = std::floor((pos.x + size * 0.5f - rw * 0.5f) * snap_density + 0.5f) / snap_density;
                    const float qy0 = std::floor((pos.y + size * 0.5f - rh * 0.5f) * snap_density + 0.5f) / snap_density;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                    const ImU32 glyph_col = draw_g->Colored ? (col | ~IM_COL32_A_MASK) : col;
                    draw_list->AddImage(glyph_atlas->TexRef,
                                        ImVec2(qx0, qy0), ImVec2(qx0 + rw, qy0 + rh),
                                        ImVec2(draw_g->U0, draw_g->V0), ImVec2(draw_g->U1, draw_g->V1),
                                        glyph_col);
#else
                    draw_list->AddImage(glyph_atlas->TexID,
                                        ImVec2(qx0, qy0), ImVec2(qx0 + rw, qy0 + rh),
                                        ImVec2(draw_g->U0, draw_g->V0), ImVec2(draw_g->U1, draw_g->V1),
                                        col);
#endif
                } else {
                    const float draw_x = std::floor(pos.x + size * 0.5f - (draw_g->X0 + draw_g->X1) * 0.5f * scale_ratio + 0.5f);
                    const float draw_y = std::floor(pos.y + size * 0.5f - (draw_g->Y0 + draw_g->Y1) * 0.5f * scale_ratio + 0.5f);
                    draw_list->AddText(font, glyph_px, ImVec2(draw_x, draw_y), col, utf8, utf8_end);
                }
                if (out_rendered_size) {
                    *out_rendered_size = ImVec2(rw, rh);
                }
                return true;
            }

            // Fallback when glyph reports degenerate inked bounds (ink_max <= 0)
            float glyph_px = size;
            ImVec2 gsz = font->CalcTextSizeA(glyph_px, FLT_MAX, -1.0f, utf8, utf8_end);
            if (gsz.x > size * 1.05f || gsz.y > size * 1.05f) {
                const float max_dim = (gsz.x > gsz.y) ? gsz.x : gsz.y;
                if (max_dim > 0.0f) {
                    glyph_px = size * (size / max_dim);
                    gsz = font->CalcTextSizeA(glyph_px, FLT_MAX, -1.0f, utf8, utf8_end);
                }
            }
            const ImVec2 draw_pos(std::floor(pos.x + (size - gsz.x) * 0.5f + 0.5f),
                                  std::floor(pos.y + (size - gsz.y) * 0.5f + 0.5f));
            draw_list->AddText(font, glyph_px, draw_pos, col, utf8, utf8_end);
            if (out_rendered_size) {
                *out_rendered_size = ImVec2(gsz.x > 0.0f ? gsz.x : size, gsz.y > 0.0f ? gsz.y : size);
            }
            return true;
        }

        inline bool DrawPuaIconGlyph(ImDrawList* draw_list,
                                     ImVec2 pos,
                                     float size,
                                     ImU32 col,
                                     const char* name,
                                     ImVec2* out_rendered_size) {
            unsigned int cp = 0;
            if (!DecodeSinglePuaUtf8(name, cp)) return false;
            return DrawPuaCodepointGlyph(draw_list, pos, size, col, cp, out_rendered_size);
        }
    } // namespace Detail

#ifndef IMGEE_PREFER_FONTAWESOME_ICONS_DEFINED
#define IMGEE_PREFER_FONTAWESOME_ICONS_DEFINED 1
    /// Enables or disables preferring merged FontAwesome 5/6 Free Solid glyphs when
    /// DrawIconUnified() resolves semantic icon names (default true). Hosts without
    /// FontAwesome merged fall back cleanly to procedural vectors with zero tofu boxes.
    inline IMGUI_API void SetPreferFontAwesomeIcons(bool enable = true) {
        Detail::GetPreferFontAwesomeIconsStorage() = enable;
    }

    inline IMGUI_API bool GetPreferFontAwesomeIcons() {
        return Detail::GetPreferFontAwesomeIconsStorage();
    }
#endif // IMGEE_PREFER_FONTAWESOME_ICONS_DEFINED

    /// Resolves a registered named memory texture by icon name (exact name first,
    /// then canonical NormalizeIconName() alias if different). Returns (ImTextureID)0
    /// if no named texture is registered for `name`.
    inline ImTextureID ResolveNamedIconTexture(const char* name, ImVec2* out_size = nullptr) {
        if (!name || !*name) return (ImTextureID)0;
        ImVec2 sz(0.0f, 0.0f);
        ImTextureID tex = Detail::QueryRegisteredNamedTexture(name, &sz);
        if (tex == (ImTextureID)0) {
            const std::string norm = NormalizeIconName(name);
            if (!norm.empty() && norm != name) {
                tex = Detail::QueryRegisteredNamedTexture(norm.c_str(), &sz);
            }
        }
        if (tex != (ImTextureID)0 && out_size) {
            *out_size = sz;
        }
        return tex;
    }

    /// Returns true if `name` resolves to a registered named memory texture,
    /// a merged PUA glyph (raw ICON_FA_* or semantic FontAwesome lookup when enabled),
    /// OR a built-in procedural vector icon.
    inline bool IsResolvableIcon(const char* name) {
        if (!name || !*name) return false;
        if (ResolveNamedIconTexture(name, nullptr) != (ImTextureID)0) return true;
        unsigned int pua_cp = 0;
        if (Detail::DecodeSinglePuaUtf8(name, pua_cp)) {
            return Detail::ActiveFontHasPuaGlyph(pua_cp);
        }
        if (GetPreferFontAwesomeIcons()) {
            const unsigned int fa_cp = Detail::LookupSemanticFontAwesomeCodepoint(name);
            if (fa_cp != 0u && Detail::ActiveFontHasPuaGlyph(fa_cp)) {
                return true;
            }
        }
        const std::string norm = NormalizeIconName(name);
        return IsVectorIcon(norm.c_str());
    }

    /// Draws an icon into `draw_list` checking registered named memory textures FIRST,
    /// then merged FontAwesome / PUA UTF-8 glyphs (`U+E000..U+F8FF`) in the active font,
    /// and falling back cleanly to DrawVectorIcon().
    /// - Named textures render untinted (white * style.Alpha) when `explicit_tint == nullptr`
    ///   so full-color PNG icons stay vivid across both dark and light themes; explicit
    ///   tint colors multiply the texture cleanly.
    /// - When `fit_in_square` is true, non-square textures scale proportionally to fit
    ///   centered inside `[pos, pos + (size, size)]`. When false, height is `size` and
    ///   width scales proportionally (`size * aspect`).
    inline IMGUI_API bool DrawIconUnified(ImDrawList* draw_list,
                                          ImVec2 pos,
                                          float size,
                                          ImU32 vector_col,
                                          const char* name,
                                          const ImVec4* explicit_tint = nullptr,
                                          bool fit_in_square = true,
                                          ImVec2* out_rendered_size = nullptr) {
        if (!draw_list || !name || !*name || size <= 0.0f) return false;

        ImVec2 native_sz(0.0f, 0.0f);
        const ImTextureID tex = ResolveNamedIconTexture(name, &native_sz);
        if (tex != (ImTextureID)0) {
            float draw_w = size;
            float draw_h = size;
            if (native_sz.x > 0.0f && native_sz.y > 0.0f) {
                const float aspect = native_sz.x / native_sz.y;
                if (fit_in_square) {
                    if (aspect >= 1.0f) {
                        draw_w = size;
                        draw_h = size / aspect;
                    } else {
                        draw_h = size;
                        draw_w = size * aspect;
                    }
                } else {
                    draw_h = size;
                    draw_w = std::round(size * aspect);
                }
            }
            const float ox = fit_in_square ? ((size - draw_w) * 0.5f) : 0.0f;
            const float oy = fit_in_square ? ((size - draw_h) * 0.5f) : 0.0f;
            const ImVec2 p_min(pos.x + ox, pos.y + oy);
            const ImVec2 p_max(p_min.x + draw_w, p_min.y + draw_h);
            const ImU32 tint_u32 = explicit_tint
                ? GetColorU32(*explicit_tint)
                : GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            draw_list->AddImage(tex, p_min, p_max, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint_u32);
            if (out_rendered_size) {
                *out_rendered_size = ImVec2(draw_w, draw_h);
            }
            return true;
        }

        const ImU32 glyph_col = explicit_tint ? GetColorU32(*explicit_tint) : vector_col;
        if (Detail::DrawPuaIconGlyph(draw_list, pos, size, glyph_col, name, out_rendered_size)) {
            return true;
        }

        if (GetPreferFontAwesomeIcons()) {
            const unsigned int fa_cp = Detail::LookupSemanticFontAwesomeCodepoint(name);
            if (fa_cp != 0u && Detail::DrawPuaCodepointGlyph(draw_list, pos, size, glyph_col, fa_cp, out_rendered_size)) {
                return true;
            }
        }

        if (DrawVectorIcon(draw_list, pos, size, vector_col, name)) {
            if (out_rendered_size) {
                *out_rendered_size = ImVec2(size, size);
            }
            return true;
        }
        return false;
    }

    // -------------------------------------------------------------------------
    // 3. Immediate-Mode Inline Icon Widget
    // -------------------------------------------------------------------------

    /// Submits an inline icon into the current ImGui layout (checks registered named
    /// memory textures first, falling back cleanly to built-in procedural vector icons).
    /// Scales automatically to the active font size (GetFontSize()) if size <= 0.0f.
    /// Centers vertically with the text baseline.
    inline IMGUI_API void Icon(const char* name, float size = 0.0f, const ImVec4* color = nullptr) {
        if (!name || !*name) return;
        float font_size = GetFontSize();
        float sz = (size > 0.0f) ? size : (font_size * 0.90f);
        ImVec2 p = GetCursorScreenPos();
        ImU32 col = color ? GetColorU32(*color) : GetColorU32(ImGuiCol_Text);
        ImDrawList* draw_list = GetWindowDrawList();

        ImVec2 native_sz(0.0f, 0.0f);
        const ImTextureID tex = ResolveNamedIconTexture(name, &native_sz);
        float draw_w = sz;
        if (tex != (ImTextureID)0 && native_sz.x > 0.0f && native_sz.y > 0.0f) {
            draw_w = std::round(sz * (native_sz.x / native_sz.y));
        }

        // Center vertically within the font line height:
        float offset_y = std::round((font_size - sz) * 0.5f);
        ImVec2 icon_pos(p.x, p.y + offset_y);

        Dummy(ImVec2(draw_w, font_size));
        Detail::RegisterItemTooltipToggle(true);
        DrawIconUnified(draw_list, icon_pos, sz, col, name, color, false, nullptr);
    }

    // -------------------------------------------------------------------------
    // 4. Immediate-Mode Procedural Vector Push-Buttons
    // -------------------------------------------------------------------------

    namespace Detail {
        typedef void (*IconTooltipHandlerFn)(const char* tooltip);
        inline IconTooltipHandlerFn& GetIconTooltipHandler() {
            static IconTooltipHandlerFn s_Fn = nullptr;
            return s_Fn;
        }

        inline void AttachIconTooltip(const char* tooltip) {
            if (!tooltip || !*tooltip) return;
            if (IconTooltipHandlerFn fn = GetIconTooltipHandler()) {
                fn(tooltip);
                return;
            }
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
            TimedTooltip::Text("%s", tooltip);
#endif
        }
    } // namespace Detail

#if !defined(IMGEE_DISABLE_ICON_BUTTON) && !defined(CONTRIB_DISABLE_ICON_BUTTON) && !defined(IMGUI_DISABLE_ICON_BUTTON)

    /// Renders a push button containing a centered procedural vector icon.
    /// - If size.x <= 0.0f, defaults to a square button matching ImGui::GetFrameHeight().
    /// - If size.y <= 0.0f, defaults to ImGui::GetFrameHeight().
    /// - Automatically sets ImGuiMouseCursor_Hand on hover.
    /// - Displays tooltip (if provided) when hovered.
    /// - Returns true on click.
    inline IMGUI_API bool IconButton(const char* str_id,
                                     const char* icon_name,
                                     const ImVec2& size = ImVec2(0.0f, 0.0f),
                                     const char* tooltip = nullptr,
                                     const ImVec4* icon_color = nullptr) {
        if (!str_id || !icon_name) return false;

        float frame_h = GetFrameHeight();
        ImVec2 btn_sz = size;
        if (btn_sz.x <= 0.0f) btn_sz.x = (btn_sz.y > 0.0f) ? btn_sz.y : frame_h;
        if (btn_sz.y <= 0.0f) btn_sz.y = frame_h;

        // Build invisible label (starting with ###) so ImGui draws no font text
        std::string id_str(str_id);
        std::string invisible_label;
        size_t id_pos_triple = id_str.find("###");
        if (id_pos_triple != std::string::npos) {
            invisible_label = id_str.substr(id_pos_triple);
        } else {
            size_t id_pos_double = id_str.find("##");
            if (id_pos_double != std::string::npos) {
                invisible_label = "###" + id_str.substr(id_pos_double + 2);
            } else {
                invisible_label = "###" + id_str;
            }
        }

        bool clicked = Button(invisible_label.c_str(), btn_sz);
        if (IsItemHovered()) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }
        Detail::AttachIconTooltip(tooltip);

        ImVec2 p_min = GetItemRectMin();
        ImVec2 p_max = GetItemRectMax();
        float font_size = GetFontSize();
        float min_dim = Detail::IconMin(btn_sz.x, btn_sz.y);
        float icon_sz = Detail::IconMin(min_dim * 0.60f, font_size * 1.0f);
        if (icon_sz < 8.0f) icon_sz = Detail::IconMax(min_dim - 4.0f, 6.0f);

        ImVec2 center((p_min.x + p_max.x) * 0.5f, (p_min.y + p_max.y) * 0.5f);
        ImVec2 icon_pos(std::round(center.x - icon_sz * 0.5f), std::round(center.y - icon_sz * 0.5f));

        ImU32 col = icon_color ? GetColorU32(*icon_color) : GetColorU32(ImGuiCol_Text);
        ImDrawList* draw_list = GetWindowDrawList();
        DrawIconUnified(draw_list, icon_pos, icon_sz, col, icon_name, icon_color, true);

        return clicked;
    }

    /// Renders a push button containing both a procedural vector icon and text.
    /// - If icon_on_right == false (default): [Icon] [Text]
    /// - If icon_on_right == true:           [Text] [Icon]
    /// - If size <= (0, 0), auto-sizes to fit the icon, spacing, text, and frame padding.
    /// - Automatically sets ImGuiMouseCursor_Hand on hover.
    /// - Displays tooltip (if provided) when hovered.
    /// - Returns true on click.
    inline IMGUI_API bool ButtonIcon(const char* label,
                                     const char* icon_name,
                                     const ImVec2& size = ImVec2(0.0f, 0.0f),
                                     bool icon_on_right = false,
                                     const char* tooltip = nullptr,
                                     const ImVec4* icon_color = nullptr) {
        if (!label) return false;
        if (!icon_name || !*icon_name || !IsResolvableIcon(icon_name)) {
            bool clicked = Button(label, size);
            if (IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            Detail::AttachIconTooltip(tooltip);
            return clicked;
        }

        ImGuiStyle& style = GetStyle();
        float frame_h = GetFrameHeight();
        float font_size = GetFontSize();

        // Separate visible text and ID
        std::string full_str(label);
        std::string visible_text = full_str;
        std::string id_part = full_str;
        size_t id_pos_triple = full_str.find("###");
        if (id_pos_triple != std::string::npos) {
            visible_text = full_str.substr(0, id_pos_triple);
            id_part = full_str.substr(id_pos_triple + 3);
        } else {
            size_t id_pos_double = full_str.find("##");
            if (id_pos_double != std::string::npos) {
                visible_text = full_str.substr(0, id_pos_double);
                id_part = full_str.substr(id_pos_double + 2);
            }
        }

        float icon_sz = std::round(font_size * 0.90f);
        ImVec2 native_tex_sz(0.0f, 0.0f);
        const ImTextureID named_tex = ResolveNamedIconTexture(icon_name, &native_tex_sz);
        float icon_w = icon_sz;
        if (named_tex != (ImTextureID)0 && native_tex_sz.x > 0.0f && native_tex_sz.y > 0.0f) {
            icon_w = std::round(icon_sz * (native_tex_sz.x / native_tex_sz.y));
        }
        ImVec2 text_sz = visible_text.empty() ? ImVec2(0.0f, 0.0f) : CalcTextSize(visible_text.c_str());
        float spacing = visible_text.empty() ? 0.0f : style.ItemInnerSpacing.x;
        float content_w = visible_text.empty() ? icon_w : (icon_w + spacing + text_sz.x);

        ImVec2 btn_sz = size;
        if (btn_sz.x <= 0.0f) btn_sz.x = visible_text.empty() ? Detail::IconMax(frame_h, icon_w + style.FramePadding.x * 2.0f) : (content_w + style.FramePadding.x * 2.0f);
        if (btn_sz.y <= 0.0f) btn_sz.y = frame_h;

        std::string invisible_label = "###" + id_part;
        bool clicked = Button(invisible_label.c_str(), btn_sz);
        if (IsItemHovered()) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }
        Detail::AttachIconTooltip(tooltip);

        ImVec2 p_min = GetItemRectMin();
        ImVec2 p_max = GetItemRectMax();
        ImDrawList* draw_list = GetWindowDrawList();
        ImU32 text_col = GetColorU32(ImGuiCol_Text);
        ImU32 col = icon_color ? GetColorU32(*icon_color) : text_col;

        float start_x = std::round((p_min.x + p_max.x - content_w) * 0.5f);
        auto drawButtonIcon = [&](const ImVec2& ipos) {
            DrawIconUnified(draw_list, ipos, icon_sz, col, icon_name, icon_color, false, nullptr);
        };
        if (visible_text.empty()) {
            ImVec2 icon_pos(start_x, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
            drawButtonIcon(icon_pos);
        } else if (!icon_on_right) {
            ImVec2 icon_pos(start_x, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
            drawButtonIcon(icon_pos);
            ImVec2 text_pos(start_x + icon_w + spacing, std::round((p_min.y + p_max.y - text_sz.y) * 0.5f));
            draw_list->AddText(text_pos, text_col, visible_text.c_str());
        } else {
            ImVec2 text_pos(start_x, std::round((p_min.y + p_max.y - text_sz.y) * 0.5f));
            draw_list->AddText(text_pos, text_col, visible_text.c_str());
            ImVec2 icon_pos(start_x + text_sz.x + spacing, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
            drawButtonIcon(icon_pos);
        }

        return clicked;
    }

#endif // !CONTRIB_DISABLE_ICON_BUTTON

} // namespace ImGui

#endif // !CONTRIB_DISABLE_ICONS

#if defined(IMGUI_MARKDOWN_READY) && defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGUI_MARKDOWN_ICONS_BRIDGE_DEFINED)
#define IMGUI_MARKDOWN_ICONS_BRIDGE_DEFINED
namespace ImGui {
namespace MarkdownDetail {
    struct MarkdownVectorIconBridgeRunner {
        MarkdownVectorIconBridgeRunner() {
            GetDrawVectorIconFn() = &ImGui::DrawVectorIcon;
        }
    };
    static MarkdownVectorIconBridgeRunner s_MarkdownVectorIconBridgeRunner;
} // namespace MarkdownDetail
} // namespace ImGui
#endif

#if defined(IMGUI_TOOLTIP_EXT_READY) && defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGUI_INFOCARD_ICONS_BRIDGE_DEFINED)
#define IMGUI_INFOCARD_ICONS_BRIDGE_DEFINED
namespace ImGui {
namespace InfoCardDetail {
    inline bool DrawInfoCardUnifiedIconBridge(ImDrawList* dl, ImVec2 pos, float size, ImU32 col, const char* name, const ImVec4* explicit_tint) {
        return ImGui::DrawIconUnified(dl, pos, size, col, name, explicit_tint, false, nullptr);
    }
    inline float MeasureInfoCardUnifiedIconBridge(const char* name, float size) {
        if (!name || !name[0] || size <= 0.0f) return 0.0f;
        ImVec2 native_sz(0.0f, 0.0f);
        if (ImGui::ResolveNamedIconTexture(name, &native_sz) != (ImTextureID)0) {
            return (native_sz.x > 0.0f && native_sz.y > 0.0f) ? std::round(size * (native_sz.x / native_sz.y)) : size;
        }
        return ImGui::IsResolvableIcon(name) ? size : 0.0f;
    }
    struct InfoCardIconsBridgeRunner {
        InfoCardIconsBridgeRunner() {
            GetIconDrawFn()         = &DrawInfoCardUnifiedIconBridge;
            GetIconMeasureWidthFn() = &MeasureInfoCardUnifiedIconBridge;
        }
    };
    static InfoCardIconsBridgeRunner s_InfoCardIconsBridgeRunner;
} // namespace InfoCardDetail
} // namespace ImGui
#endif

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_ICONS_H
