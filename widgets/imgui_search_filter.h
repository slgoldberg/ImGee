// ============================================================================
// ImGee Widgets: Compact Search Filter Bar (widgets/imgui_search_filter.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone, pure public-imgui.h single-line search filter bar and multi-token
// case-insensitive matching helper:
//   - Unified leading "search" icon (via DrawIconUnified or zero-font fallback)
//   - Placeholder hint text via InputTextWithHint
//   - Inline trailing [X] clear button (Hand cursor + delayed TimedTooltip)
//   - Optional compact match-count badge ("12 / 48" or "12")
//   - Escape-to-clear while focused & opt-in Ctrl/Cmd+F focus capture
//   - ImGui::PassesSearchFilter(haystack, query) zero-alloc multi-token matcher
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGUI_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_EXTRA_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGEE_DISABLE_SEARCH_FILTER) && \
    !defined(CONTRIB_DISABLE_SEARCH_FILTER) && \
    !defined(IMGUI_CONTRIB_DISABLE_SEARCH_FILTER) && \
    !defined(IMGUI_DISABLE_SEARCH_FILTER)
#ifndef IMGUI_SEARCH_FILTER_H
#define IMGUI_SEARCH_FILTER_H
#define IMGEE_SEARCH_FILTER_DEFINED 1

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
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

    namespace SearchFilterDetail {

        inline unsigned char AsciiLower(unsigned char c) {
            return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
        }

        inline bool AsciiSpace(unsigned char c) {
            return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
        }

        inline bool ContainsCaseInsensitiveSlice(const char* haystack, const char* needle, size_t needle_len) {
            if (needle_len == 0) return true;
            if (!haystack || !haystack[0]) return false;
            const unsigned char first = AsciiLower(static_cast<unsigned char>(needle[0]));
            for (const char* h = haystack; *h != '\0'; ++h) {
                if (AsciiLower(static_cast<unsigned char>(*h)) != first) continue;
                size_t k = 1;
                while (k < needle_len && h[k] != '\0' &&
                       AsciiLower(static_cast<unsigned char>(h[k])) ==
                       AsciiLower(static_cast<unsigned char>(needle[k]))) {
                    ++k;
                }
                if (k == needle_len) return true;
                if (h[k] == '\0') return false;
            }
            return false;
        }

        inline bool IsEscapePressedCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
#else
            const int idx = ImGui::GetIO().KeyMap[ImGuiKey_Escape];
            return (idx >= 0) ? ImGui::IsKeyPressed(idx, false) : false;
#endif
        }

        inline bool IsCtrlFPressedCompat() {
            const ImGuiIO& io = ImGui::GetIO();
            if (!io.KeyCtrl && !io.KeySuper) return false;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            return ImGui::IsKeyPressed(ImGuiKey_F, false);
#else
            return ImGui::IsKeyPressed(static_cast<int>('F'), false);
#endif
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

        inline void DrawSearchGlyph(ImDrawList* dl, const ImVec2& pos, float sz, ImU32 col) {
            if (!dl || sz <= 2.0f) return;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS)
            if (ImGui::DrawIconUnified(dl, pos, sz, col, "search", nullptr, true, nullptr)) {
                return;
            }
#endif
            const ImVec2 c(pos.x + sz * 0.44f, pos.y + sz * 0.44f);
            const float r = sz * 0.24f;
            const float th = (std::max)(1.2f, sz * 0.10f);
            dl->AddCircle(c, r, col, 16, th);
            dl->AddLine(ImVec2(c.x + r * 0.707f, c.y + r * 0.707f),
                        ImVec2(pos.x + sz * 0.88f, pos.y + sz * 0.88f),
                        col, th * 1.3f);
        }

        inline void DrawClearGlyph(ImDrawList* dl, const ImVec2& pos, float sz, ImU32 col) {
            if (!dl || sz <= 2.0f) return;
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS)
            if (ImGui::DrawIconUnified(dl, pos, sz, col, "cross", nullptr, true, nullptr)) {
                return;
            }
#endif
            const float pad = sz * 0.22f;
            const float th  = (std::max)(1.3f, sz * 0.12f);
            dl->AddLine(ImVec2(pos.x + pad, pos.y + pad),
                        ImVec2(pos.x + sz - pad, pos.y + sz - pad), col, th);
            dl->AddLine(ImVec2(pos.x + sz - pad, pos.y + pad),
                        ImVec2(pos.x + pad, pos.y + sz - pad), col, th);
        }

        inline void AttachDelayedTooltip(const char* text) {
            if (!text || !text[0]) return;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::Text("%s", text);
#else
            // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
            (void)text;
#endif
        }

    } // namespace SearchFilterDetail

    /** Configuration options for ImGui::SearchFilterBar(). */
    struct SearchFilterBarOptions {
        const char*         placeholder      = "Search...";     // Hint text inside empty field
        const char*         clear_tooltip    = "Clear search";  // Delayed TimedTooltip on inline [X] clear button
        float               width            = 0.0f;            // 0 = CalcItemWidth(); < 0 = fill available (-FLT_MIN / inset); > 0 = explicit px
        int                 match_count      = -1;              // >= 0 shows match count badge ("12 / 48" or "12")
        int                 total_count      = -1;              // >= 0 pairs with match_count ("12 / 48")
        bool                show_search_icon = true;            // Leading unified "search" icon inside the input pill
        bool                show_clear_btn   = true;            // Inline trailing [X] clear button when query non-empty
        bool                focus_on_ctrl_f  = false;           // Opt-in Ctrl/Cmd+F focus shortcut (off by default)
        bool                clear_on_escape  = true;            // Clear text when pressing Escape while input is focused
        ImGuiInputTextFlags input_flags      = 0;               // Additional flags forwarded to InputTextWithHint
    };

    /** Case-insensitive multi-token substring matcher (zero heap allocations).
     *  Splits `query` on ASCII whitespace; every non-empty token must appear
     *  somewhere inside `haystack` (AND semantics). Empty/whitespace query matches all. */
    inline IMGUI_API bool PassesSearchFilter(const char* haystack, const char* query) {
        if (!query || !query[0]) return true;
        const char* p = query;
        while (*p != '\0') {
            while (*p != '\0' && SearchFilterDetail::AsciiSpace(static_cast<unsigned char>(*p))) {
                ++p;
            }
            if (*p == '\0') break;
            const char* tok_start = p;
            while (*p != '\0' && !SearchFilterDetail::AsciiSpace(static_cast<unsigned char>(*p))) {
                ++p;
            }
            if (!SearchFilterDetail::ContainsCaseInsensitiveSlice(
                    haystack, tok_start, static_cast<size_t>(p - tok_start))) {
                return false;
            }
        }
        return true;
    }

    inline IMGUI_API bool PassesSearchFilter(const std::string& haystack, const std::string& query) {
        return PassesSearchFilter(haystack.c_str(), query.c_str());
    }

    /** Renders a compact single-line search filter bar with unified leading "search" icon,
     *  placeholder hint, inline [X] clear button (Hand cursor + delayed TimedTooltip), and
     *  optional match-count badge ("12 / 48"). Returns true whenever `buf` changed. */
    inline IMGUI_API bool SearchFilterBar(const char* str_id,
                                          char* buf,
                                          size_t buf_size,
                                          const SearchFilterBarOptions& opts = SearchFilterBarOptions()) {
        if (!str_id || !buf || buf_size == 0) return false;

        const ImGuiStyle& style = ImGui::GetStyle();
        const float frame_h = ImGui::GetFrameHeight();
        const float font_sz = ImGui::GetFontSize();

        float total_w = 0.0f;
        if (opts.width > 0.0f) {
            total_w = opts.width;
        } else if (opts.width < 0.0f) {
            const float avail = ImGui::GetContentRegionAvail().x;
            total_w = (opts.width <= -1.0f && opts.width > -FLT_MAX * 0.5f)
                ? (std::max)(80.0f, avail + opts.width)
                : (std::max)(80.0f, avail);
        } else {
            total_w = ImGui::CalcItemWidth();
        }
        if (total_w < 60.0f) total_w = 60.0f;

        char badge_buf[48];
        badge_buf[0] = '\0';
        const bool show_badge = (opts.match_count >= 0);
        float badge_w = 0.0f;
        float badge_gap = 0.0f;
        if (show_badge) {
            if (opts.total_count >= 0) {
                std::snprintf(badge_buf, sizeof(badge_buf), "%d / %d", opts.match_count, opts.total_count);
            } else {
                std::snprintf(badge_buf, sizeof(badge_buf), "%d", opts.match_count);
            }
            const ImVec2 b_txt = ImGui::CalcTextSize(badge_buf);
            badge_w   = std::ceil(b_txt.x + style.FramePadding.x * 2.0f + 4.0f);
            badge_gap = style.ItemInnerSpacing.x;
        }

        const float input_pill_w = (std::max)(60.0f, total_w - (show_badge ? (badge_w + badge_gap) : 0.0f));
        const bool has_query = (buf[0] != '\0');
        const float icon_sz = std::round(font_sz * 0.85f);
        const float lead_w  = opts.show_search_icon ? (style.FramePadding.x + icon_sz + style.ItemInnerSpacing.x) : 0.0f;
        const float clear_w = (has_query && opts.show_clear_btn) ? frame_h : 0.0f;
        const float text_w  = (std::max)(24.0f, input_pill_w - lead_w - clear_w);

        bool changed = false;

        ImGui::BeginGroup();
        ImGui::PushID(str_id);

        const ImVec2 pill_min = ImGui::GetCursorScreenPos();
        const ImVec2 pill_max(pill_min.x + input_pill_w, pill_min.y + frame_h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImDrawListSplitter splitter;
        const bool use_splitter = (dl != nullptr);
        if (use_splitter) {
            splitter.Split(dl, 2);
            splitter.SetCurrentChannel(dl, 1);
        }

        if (lead_w > 0.0f) {
            ImGui::Dummy(ImVec2(lead_w, frame_h));
            ImGui::SameLine(0.0f, 0.0f);
        }

        if (opts.focus_on_ctrl_f &&
            ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            !ImGui::IsAnyItemActive() &&
            SearchFilterDetail::IsCtrlFPressedCompat()) {
            ImGui::SetKeyboardFocusHere();
        }

        const char* hint = (opts.placeholder && opts.placeholder[0]) ? opts.placeholder : "";
        ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::SetNextItemWidth(text_w);
        if (ImGui::InputTextWithHint("##query", hint, buf, buf_size, opts.input_flags)) {
            changed = true;
        }
        ImGui::PopStyleVar(1);
        ImGui::PopStyleColor(3);

        const bool input_hovered = ImGui::IsItemHovered();
        const bool input_active  = ImGui::IsItemActive();

        if (opts.clear_on_escape && input_active && buf[0] != '\0' && SearchFilterDetail::IsEscapePressedCompat()) {
            buf[0] = '\0';
            changed = true;
        }

        bool clear_hovered = false;
        bool clear_held    = false;
        if (clear_w > 0.0f) {
            ImGui::SameLine(0.0f, 0.0f);
            if (ImGui::InvisibleButton("##clear", ImVec2(clear_w, frame_h))) {
                buf[0] = '\0';
                changed = true;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
                ImGui::TimedTooltip::ClearActiveTooltip();
                ImGui::TimedTooltip::MarkItemInteracted();
#endif
            }
            clear_hovered = ImGui::IsItemHovered();
            clear_held    = ImGui::IsItemActive();
            if (clear_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            SearchFilterDetail::AttachDelayedTooltip(opts.clear_tooltip);

            if (dl) {
                const ImVec2 c_min = ImGui::GetItemRectMin();
                const ImVec2 c_max = ImGui::GetItemRectMax();
                if (clear_hovered || clear_held) {
                    const ImU32 hov_col = ImGui::GetColorU32(clear_held ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered);
                    const float c_pad = 2.0f;
                    const float c_rad = (std::max)(2.0f, (std::min)(style.FrameRounding, (frame_h - c_pad * 2.0f) * 0.5f));
                    dl->AddRectFilled(ImVec2(c_min.x + c_pad, c_min.y + c_pad),
                                      ImVec2(c_max.x - c_pad, c_max.y - c_pad),
                                      hov_col, c_rad);
                }
                const float x_sz = std::round(font_sz * 0.65f);
                const ImVec2 x_pos(std::floor((c_min.x + c_max.x - x_sz) * 0.5f + 0.5f),
                                   std::floor((c_min.y + c_max.y - x_sz) * 0.5f + 0.5f));
                const ImU32 x_col = ImGui::GetColorU32((clear_hovered || clear_held) ? ImGuiCol_Text : ImGuiCol_TextDisabled);
                SearchFilterDetail::DrawClearGlyph(dl, x_pos, x_sz, x_col);
            }
        }

        if (use_splitter) {
            splitter.SetCurrentChannel(dl, 0);
            const bool pill_hovered = input_hovered || clear_hovered ||
                                      ImGui::IsMouseHoveringRect(pill_min, pill_max);
            const ImU32 bg_col = ImGui::GetColorU32(
                input_active ? ImGuiCol_FrameBgActive
                             : (pill_hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg));
            dl->AddRectFilled(pill_min, pill_max, bg_col, style.FrameRounding);
            if (style.FrameBorderSize > 0.0f || input_active) {
                const ImU32 bd_col = ImGui::GetColorU32(input_active ? ImGuiCol_SliderGrabActive : ImGuiCol_Border);
                const float bd_th  = (style.FrameBorderSize > 0.0f) ? style.FrameBorderSize : 1.0f;
                SearchFilterDetail::AddRectCompat(dl, pill_min, pill_max, bd_col, style.FrameRounding, bd_th);
            }
            if (opts.show_search_icon) {
                const ImVec2 icon_pos(std::floor(pill_min.x + style.FramePadding.x + 0.5f),
                                      std::floor(pill_min.y + (frame_h - icon_sz) * 0.5f + 0.5f));
                const ImU32 ic_col = ImGui::GetColorU32((input_active || buf[0] != '\0') ? ImGuiCol_Text : ImGuiCol_TextDisabled);
                SearchFilterDetail::DrawSearchGlyph(dl, icon_pos, icon_sz, ic_col);
            }
            splitter.Merge(dl);
        }

        if (show_badge) {
            ImGui::SameLine(0.0f, badge_gap);
            const ImVec2 b_min = ImGui::GetCursorScreenPos();
            const ImVec2 b_max(b_min.x + badge_w, b_min.y + frame_h);
            ImGui::Dummy(ImVec2(badge_w, frame_h));
            if (dl) {
                const bool zero_hits = (opts.match_count == 0 && buf[0] != '\0');
                const ImU32 badge_bg = zero_hits
                    ? ImGui::GetColorU32(ImVec4(0.65f, 0.22f, 0.22f, 0.35f))
                    : ImGui::GetColorU32(ImGuiCol_FrameBg);
                const ImU32 badge_fg = zero_hits
                    ? ImGui::GetColorU32(ImVec4(0.95f, 0.45f, 0.45f, 1.0f))
                    : ImGui::GetColorU32(ImGuiCol_TextDisabled);
                const float b_round = (std::min)(style.FrameRounding, frame_h * 0.45f);
                dl->AddRectFilled(b_min, b_max, badge_bg, b_round);
                if (style.FrameBorderSize > 0.0f) {
                    SearchFilterDetail::AddRectCompat(dl, b_min, b_max,
                                                      ImGui::GetColorU32(ImGuiCol_Border),
                                                      b_round, style.FrameBorderSize);
                }
                const ImVec2 tsz = ImGui::CalcTextSize(badge_buf);
                const ImVec2 tpos(std::floor((b_min.x + b_max.x - tsz.x) * 0.5f + 0.5f),
                                  std::floor((b_min.y + b_max.y - tsz.y) * 0.5f + 0.5f));
                dl->AddText(tpos, badge_fg, badge_buf);
            }
        }

        ImGui::PopID();
        ImGui::EndGroup();
        return changed;
    }

    /** Convenience overload for compact 1-line SearchFilterBar() calls. */
    inline IMGUI_API bool SearchFilterBar(const char* str_id,
                                          char* buf,
                                          size_t buf_size,
                                          const char* placeholder,
                                          int match_count = -1,
                                          int total_count = -1,
                                          float width = 0.0f) {
        SearchFilterBarOptions opts;
        if (placeholder) opts.placeholder = placeholder;
        opts.match_count = match_count;
        opts.total_count = total_count;
        opts.width       = width;
        return SearchFilterBar(str_id, buf, buf_size, opts);
    }

    /** std::string overload for SearchFilterBar(). */
    inline IMGUI_API bool SearchFilterBar(const char* str_id,
                                          std::string* query,
                                          const SearchFilterBarOptions& opts = SearchFilterBarOptions()) {
        if (!query) return false;
        const size_t cap = (std::max)(static_cast<size_t>(256), query->size() + 64);
        std::vector<char> scratch(cap, '\0');
        if (!query->empty()) {
            std::memcpy(scratch.data(), query->data(), query->size());
            scratch[query->size()] = '\0';
        }
        const bool changed = SearchFilterBar(str_id, scratch.data(), scratch.size(), opts);
        if (changed) {
            query->assign(scratch.data());
        }
        return changed;
    }

    inline IMGUI_API bool SearchFilterBar(const char* str_id,
                                          std::string* query,
                                          const char* placeholder,
                                          int match_count = -1,
                                          int total_count = -1,
                                          float width = 0.0f) {
        SearchFilterBarOptions opts;
        if (placeholder) opts.placeholder = placeholder;
        opts.match_count = match_count;
        opts.total_count = total_count;
        opts.width       = width;
        return SearchFilterBar(str_id, query, opts);
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_SEARCH_FILTER_H
#endif // !IMGEE_DISABLE_SEARCH_FILTER
