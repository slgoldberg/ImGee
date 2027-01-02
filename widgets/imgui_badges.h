// ============================================================================
// ImGui Contrib Widgets: Badges, Pills & Key Caps (imgui_badges.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Standalone C++ badge, status pill, and keyboard shortcut UI widgets for
// Dear ImGui. Provides pixel-balanced rounded backgrounds, semantic styling
// (success, warning, danger, info), and auto-contrasting text colors without
// requiring Markdown parsing.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_BADGES) && \
    !defined(IMGEE_DISABLE_BADGE) && \
    !defined(CONTRIB_DISABLE_BADGES) && \
    !defined(CONTRIB_DISABLE_BADGE) && \
    !defined(IMGUI_CONTRIB_DISABLE_BADGES) && \
    !defined(IMGUI_CONTRIB_DISABLE_BADGE) && \
    !defined(IMGUI_DISABLE_CONTRIB_BADGES) && \
    !defined(IMGUI_DISABLE_CONTRIB_BADGE) && \
    !defined(IMGUI_DISABLE_EXTRA_BADGES) && \
    !defined(IMGUI_DISABLE_EXTRA_BADGE)
#ifndef IMGUI_BADGES_H
#define IMGUI_BADGES_H
#define IMGUI_EXTRA_BADGES_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#if defined(__has_include)
    #if __has_include("imgui_internal.h")
        #include "imgui_internal.h"
    #elif __has_include(<imgui_internal.h>)
        #include <imgui_internal.h>
    #endif
#else
    #include "imgui_internal.h"
#endif
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>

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

#if !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGUI_CONTRIB_DISABLE_ICONS)
#if defined(IMGUI_ICONS_H)
    #define CONTRIB_BADGES_HAS_ICONS 1
#elif defined(__has_include)
    #if __has_include("imgui_icons.h")
        #include "imgui_icons.h"
        #define CONTRIB_BADGES_HAS_ICONS 1
    #elif __has_include("widgets/imgui_icons.h")
        #include "widgets/imgui_icons.h"
        #define CONTRIB_BADGES_HAS_ICONS 1
    #endif
#else
    #include "imgui_icons.h"
    #define CONTRIB_BADGES_HAS_ICONS 1
#endif
#endif

namespace ImGui {

    enum ImGuiBadgeVariant {
        ImGuiBadgeVariant_Default = 0,
        ImGuiBadgeVariant_Primary,
        ImGuiBadgeVariant_Success,
        ImGuiBadgeVariant_Warning,
        ImGuiBadgeVariant_Danger,
        ImGuiBadgeVariant_Info
    };

    namespace Detail {
#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_DEFINED
        typedef ImTextureID (*NamedTextureResolverFn)(const char* name, ImVec2* outSize);
        inline NamedTextureResolverFn& GetNamedTextureResolver() {
            static NamedTextureResolverFn s_Resolver = nullptr;
            return s_Resolver;
        }
#endif
#ifndef IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
#define IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED
        inline uint32_t& GetNamedTextureResolverEpoch() {
            static uint32_t s_Epoch = 1u;
            return s_Epoch;
        }
#endif

        inline ImTextureID ResolveBadgeNamedTexture(const char* name, ImVec2* out_size = nullptr) {
            if (!name || !*name) return (ImTextureID)0;
#if defined(CONTRIB_BADGES_HAS_ICONS)
            return ImGui::ResolveNamedIconTexture(name, out_size);
#else
            ImVec2 sz(0.0f, 0.0f);
            ImTextureID tex = (ImTextureID)0;
#if defined(IMGEE_HOST_BACKEND_H)
            const ImGee::HostBackend& backend = ImGee::GetHostBackend();
            if (backend.ResolveNamedTexture) {
                tex = backend.ResolveNamedTexture(name, &sz, backend.UserData);
            }
#endif
            if (tex == (ImTextureID)0 && GetNamedTextureResolver()) {
                tex = GetNamedTextureResolver()(name, &sz);
            }
            if (tex != (ImTextureID)0 && out_size) {
                *out_size = sz;
            }
            return tex;
#endif
        }

        inline void GetBadgeColors(ImGuiBadgeVariant variant, ImVec4& out_bg, ImVec4& out_fg) {
            switch (variant) {
                case ImGuiBadgeVariant_Primary:
                    out_bg = ImVec4(0.20f, 0.50f, 0.95f, 1.0f);
                    out_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    break;
                case ImGuiBadgeVariant_Success:
                    out_bg = ImVec4(0.15f, 0.70f, 0.25f, 1.0f);
                    out_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    break;
                case ImGuiBadgeVariant_Warning:
                    out_bg = ImVec4(0.95f, 0.75f, 0.10f, 1.0f);
                    out_fg = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
                    break;
                case ImGuiBadgeVariant_Danger:
                    out_bg = ImVec4(0.85f, 0.15f, 0.15f, 1.0f);
                    out_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    break;
                case ImGuiBadgeVariant_Info:
                    out_bg = ImVec4(0.20f, 0.55f, 0.90f, 1.0f);
                    out_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    break;
                case ImGuiBadgeVariant_Default:
                default:
                    out_bg = ImVec4(0.25f, 0.25f, 0.30f, 1.0f);
                    out_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    break;
            }
        }

        // Unified inline capsule run segment (shared by Badge, Pill, and Kbd/Key).
        struct CapsuleSegment {
            bool        is_icon = false;
            std::string text; // plain text when !is_icon, canonical vector icon name when is_icon
        };
        using KbdSegment = CapsuleSegment;

        // Tokenize a capsule label (up to text_end) into an ordered sequence of plain-text
        // runs and inline vector-icon runs. Preserves exact spaces and order, supporting:
        //   1. <icon name /> or <icon name> tags (emitted by Markdown or written directly)
        //   2. :shortcode: tokens on non-alphanumeric boundaries (e.g. :arrow-up:, :up-arrow:)
        //   3. Raw multi-byte UTF-8 rescued glyphs (e.g. ↑, ↓, ←, →, ↺, ↻, ▲, ▼, ◀, ▶, ✓, ✗, ⚙, ℹ, ⚠, ★, ✈)
        //   4. Optional whole-string bare icon name fallback (enabled for Kbd/Key so ImGui::Key("arrow-up") works,
        //      disabled for Badge/Pill so labels like ImGui::Badge("OK") or ImGui::Badge("WARNING") stay text).
        inline void TokenizeCapsuleLabel(const char* label, const char* text_end,
                                         std::vector<CapsuleSegment>& out_segments,
                                         bool allow_bare_whole_icon = true) {
            out_segments.clear();
            if (!label || !text_end || label >= text_end) return;

            auto appendText = [&](const char* start, const char* stop) {
                if (!start || stop <= start) return;
                if (!out_segments.empty() && !out_segments.back().is_icon) {
                    out_segments.back().text.append(start, static_cast<size_t>(stop - start));
                } else {
                    CapsuleSegment seg;
                    seg.is_icon = false;
                    seg.text.assign(start, static_cast<size_t>(stop - start));
                    out_segments.push_back(seg);
                }
            };

#if defined(CONTRIB_BADGES_HAS_ICONS)
            const size_t total_len = static_cast<size_t>(text_end - label);
            const std::string full_str(label, total_len);
            bool found_inline_icon = false;
            bool prev_was_icon = false;
            size_t i = 0;
            size_t run_start = 0;

            auto flushRun = [&](size_t end_idx) {
                if (end_idx > run_start) {
                    appendText(label + run_start, label + end_idx);
                    prev_was_icon = false;
                }
            };

            while (i < total_len) {
                // 1. <icon name /> or <icon name>
                if (label[i] == '<' && i + 6 < total_len &&
                    (label[i + 1] == 'i' || label[i + 1] == 'I') &&
                    (label[i + 2] == 'c' || label[i + 2] == 'C') &&
                    (label[i + 3] == 'o' || label[i + 3] == 'O') &&
                    (label[i + 4] == 'n' || label[i + 4] == 'N') &&
                    (label[i + 5] == ' ' || label[i + 5] == '\t')) {
                    size_t close_gt = full_str.find('>', i + 6);
                    if (close_gt != std::string::npos) {
                        std::string inside = full_str.substr(i + 6, close_gt - (i + 6));
                        while (!inside.empty() && (inside.back() == '/' || inside.back() == ' ' || inside.back() == '\t')) inside.pop_back();
                        while (!inside.empty() && (inside.front() == ' ' || inside.front() == '\t')) inside.erase(0, 1);
                        size_t sp = inside.find_first_of(" \t");
                        if (sp != std::string::npos) inside.erase(sp);
                        if (!inside.empty()) {
                            const bool has_named_tex = (ResolveBadgeNamedTexture(inside.c_str(), nullptr) != (ImTextureID)0);
                            std::string norm = has_named_tex ? inside : NormalizeIconName(inside.c_str());
                            if (has_named_tex || IsVectorIcon(norm.c_str())) {
                                flushRun(i);
                                CapsuleSegment seg;
                                seg.is_icon = true;
                                seg.text = norm;
                                out_segments.push_back(seg);
                                found_inline_icon = true;
                                prev_was_icon = true;
                                i = close_gt + 1;
                                run_start = i;
                                continue;
                            }
                        }
                    }
                }

                // 2. :shortcode: tokens on non-alphanumeric boundaries
                if (label[i] == ':') {
                    const bool is_boundary = (i == 0 || prev_was_icon ||
                        (!std::isalnum(static_cast<unsigned char>(label[i - 1])) &&
                         label[i - 1] != ':' && label[i - 1] != '\\'));
                    if (is_boundary) {
                        size_t next_colon = std::string::npos;
                        for (size_t k = i + 1; k < total_len && (k - i) < 32 &&
                                               label[k] != '\n' && label[k] != '\r' &&
                                               label[k] != ' ' && label[k] != '\t'; ++k) {
                            if (label[k] == ':') { next_colon = k; break; }
                        }
                        if (next_colon != std::string::npos && next_colon > i + 1) {
                            std::string candidate = full_str.substr(i + 1, next_colon - (i + 1));
                            const bool has_named_tex = (ResolveBadgeNamedTexture(candidate.c_str(), nullptr) != (ImTextureID)0);
                            std::string norm = has_named_tex ? candidate : NormalizeIconName(candidate.c_str());
                            if (has_named_tex || IsVectorIcon(norm.c_str())) {
                                flushRun(i);
                                CapsuleSegment seg;
                                seg.is_icon = true;
                                seg.text = norm;
                                out_segments.push_back(seg);
                                found_inline_icon = true;
                                prev_was_icon = true;
                                i = next_colon + 1;
                                run_start = i;
                                continue;
                            }
                        }
                    }
                }

                // 3. Raw multi-byte UTF-8 rescued glyphs (3-byte 0xE0..0xEF or 4-byte 0xF0..0xF7)
                const unsigned char ch = static_cast<unsigned char>(label[i]);
                if (ch >= 0xE0) {
                    size_t utf8_len = 0;
                    if ((ch & 0xF0) == 0xE0 && i + 3 <= total_len) utf8_len = 3;
                    else if ((ch & 0xF8) == 0xF0 && i + 4 <= total_len) utf8_len = 4;
                    if (utf8_len > 0) {
                        std::string glyph = full_str.substr(i, utf8_len);
                        std::string norm = NormalizeIconName(glyph.c_str());
                        if (IsVectorIcon(norm.c_str())) {
                            flushRun(i);
                            CapsuleSegment seg;
                            seg.is_icon = true;
                            seg.text = norm;
                            out_segments.push_back(seg);
                            found_inline_icon = true;
                            prev_was_icon = true;
                            i += utf8_len;
                            run_start = i;
                            continue;
                        }
                    }
                }

                prev_was_icon = false;
                ++i;
            }
            flushRun(total_len);

            // 4. Optional whole-string bare icon name fallback (preserves ImGui::Key("arrow-up"),
            //    ImGui::Key("up-arrow"), ImGui::Key("undo"), etc., without hijacking literal
            //    single-ASCII keycaps like <key>V</key>, <key>X</key>, <key><</key>, <key>></key>, <key>^</key>).
            if (!found_inline_icon && allow_bare_whole_icon) {
                size_t t0 = 0;
                while (t0 < full_str.size() && (full_str[t0] == ' ' || full_str[t0] == '\t')) ++t0;
                size_t t1 = full_str.size();
                while (t1 > t0 && (full_str[t1 - 1] == ' ' || full_str[t1 - 1] == '\t')) --t1;
                const bool is_single_ascii_key = (t1 - t0 == 1 && static_cast<unsigned char>(full_str[t0]) < 0x80);
                if (!is_single_ascii_key) {
                    std::string norm = NormalizeIconName(full_str.c_str());
                    if (IsVectorIcon(norm.c_str())) {
                        out_segments.clear();
                        CapsuleSegment seg;
                        seg.is_icon = true;
                        seg.text = norm;
                        out_segments.push_back(seg);
                    }
                }
            }
#else
            (void)allow_bare_whole_icon;
            appendText(label, text_end);
#endif
        }

        // Backward-compatible alias used by keycap helpers and regression tests
        inline void TokenizeKbdLabel(const char* key_label, const char* text_end, std::vector<KbdSegment>& out_segments) {
            TokenizeCapsuleLabel(key_label, text_end, out_segments, true);
        }

        // Plain-text projection of a capsule label with inline icon tokens omitted (for search highlighting)
        inline std::string StripCapsuleIconTags(const char* label, bool allow_bare_whole_icon = false) {
            if (!label || !*label) return std::string();
            const char* text_end = FindRenderedTextEnd(label);
            if (text_end <= label) return std::string();
            std::vector<CapsuleSegment> segments;
            TokenizeCapsuleLabel(label, text_end, segments, allow_bare_whole_icon);
            std::string plain;
            for (size_t i = 0; i < segments.size(); ++i) {
                if (!segments[i].is_icon) plain.append(segments[i].text);
            }
            return plain;
        }

        // Geometry-driven horizontal advance for inline icons inside capsules:
        //   - Named texture icons: scale width proportionally by native aspect ratio.
        //   - Standalone icon-only capsules (!is_mixed): uniform full icon_sz width
        //     so arrow keycaps ([↑]/[→]/[↓]/[←]) match identically.
        //   - Mixed vector capsules (is_mixed): query the icon's true inked span [min_f, max_f]
        //     and add a uniform 0.07*icon_sz optical sidebearing on both sides.
        inline float CalcInlineIconAdvance(const std::string& canonical_icon, float icon_sz, bool is_mixed) {
            ImVec2 tex_sz(0.0f, 0.0f);
            if (ResolveBadgeNamedTexture(canonical_icon.c_str(), &tex_sz) != (ImTextureID)0) {
                if (tex_sz.x > 0.0f && tex_sz.y > 0.0f) {
                    return std::round(icon_sz * (tex_sz.x / tex_sz.y));
                }
                return icon_sz;
            }
            if (!is_mixed) return icon_sz;
#if defined(CONTRIB_BADGES_HAS_ICONS)
            float min_f = 0.10f, max_f = 0.90f;
            GetVectorIconHorizontalBounds(canonical_icon.c_str(), min_f, max_f);
            return (max_f - min_f) * icon_sz + icon_sz * 0.14f;
#else
            (void)canonical_icon;
            return icon_sz;
#endif
        }

        // Shared ordered-run width measurement (used by Badge, Pill, Kbd, Markdown, and StyledText).
        inline float CalcCapsuleContentWidth(const std::vector<CapsuleSegment>& segments,
                                             ImFont* font, float inner_font_sz, float icon_sz,
                                             bool force_mixed = false) {
            const bool is_mixed = force_mixed || (segments.size() > 1);
            float content_w = 0.0f;
            for (size_t i = 0; i < segments.size(); ++i) {
                const CapsuleSegment& seg = segments[i];
                if (seg.is_icon) {
                    content_w += CalcInlineIconAdvance(seg.text, icon_sz, is_mixed);
                } else if (!seg.text.empty()) {
                    const char* s_beg = seg.text.c_str();
                    const char* s_end = s_beg + seg.text.size();
                    content_w += font
                        ? font->CalcTextSizeA(inner_font_sz, FLT_MAX, 0.0f, s_beg, s_end).x
                        : CalcTextSize(s_beg, s_end, false).x;
                }
            }
            return content_w;
        }

        // Shared ordered-run renderer: exact floating-point centering for vector icons
        // (zero floor bias) and integer-snapped coordinates for bitmap text runs.
        inline void DrawCapsuleRuns(ImDrawList* dl,
                                    const std::vector<CapsuleSegment>& segments,
                                    float start_x, float face_min_y, float face_h,
                                    ImFont* font, float inner_font_sz, float icon_sz,
                                    ImU32 fg_u32, bool force_mixed = false) {
            const bool is_mixed = force_mixed || (segments.size() > 1);
            float cur_x = start_x;
            for (size_t i = 0; i < segments.size(); ++i) {
                const CapsuleSegment& seg = segments[i];
#if defined(CONTRIB_BADGES_HAS_ICONS)
                if (seg.is_icon) {
                    const float adv = CalcInlineIconAdvance(seg.text, icon_sz, is_mixed);
                    ImVec2 tex_sz(0.0f, 0.0f);
                    const ImTextureID tex = ResolveBadgeNamedTexture(seg.text.c_str(), &tex_sz);
                    const float icon_y = face_min_y + (face_h - icon_sz) * 0.5f;
                    if (tex != (ImTextureID)0) {
                        const ImU32 tint_u32 = GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                        dl->AddImage(tex, ImVec2(cur_x, icon_y), ImVec2(cur_x + adv, icon_y + icon_sz),
                                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint_u32);
                    } else {
                        float icon_x = cur_x;
                        if (is_mixed) {
                            float min_f = 0.10f, max_f = 0.90f;
                            GetVectorIconHorizontalBounds(seg.text.c_str(), min_f, max_f);
                            const float ink_mid = (min_f + max_f) * 0.5f * icon_sz;
                            icon_x = cur_x + adv * 0.5f - ink_mid;
                        }
                        DrawVectorIcon(dl, ImVec2(icon_x, icon_y), icon_sz, fg_u32, seg.text.c_str());
                    }
                    cur_x += adv;
                    continue;
                }
#else
                (void)is_mixed;
                (void)icon_sz;
#endif
                if (!seg.text.empty()) {
                    const char* s_beg = seg.text.c_str();
                    const char* s_end = s_beg + seg.text.size();
                    const ImVec2 seg_sz = font
                        ? font->CalcTextSizeA(inner_font_sz, FLT_MAX, 0.0f, s_beg, s_end)
                        : CalcTextSize(s_beg, s_end, false);
                    const float seg_y = std::floor(face_min_y + (face_h - seg_sz.y) * 0.5f);
                    dl->AddText(font, inner_font_sz, ImVec2(std::floor(cur_x), seg_y), fg_u32, s_beg, s_end);
                    cur_x += seg_sz.x;
                }
            }
        }

        // Shared Badge/Pill total outer width calculation (matches ImGui::Badge & ImGui::Pill 1:1).
        inline float CalcCapsuleWidth(const char* text,
                                      bool is_pill,
                                      ImTextureID icon = (ImTextureID)0,
                                      ImVec2 icon_size = ImVec2(0.0f, 0.0f),
                                      const char* icon_name = nullptr) {
            ImTextureID resolved_tex = icon;
            ImVec2 resolved_icon_size = icon_size;
            if (resolved_tex == (ImTextureID)0 && icon_name && *icon_name) {
                ImVec2 native_sz(0.0f, 0.0f);
                resolved_tex = ResolveBadgeNamedTexture(icon_name, &native_sz);
                if (resolved_tex != (ImTextureID)0 && resolved_icon_size.x <= 0.0f && resolved_icon_size.y <= 0.0f) {
                    resolved_icon_size = native_sz;
                }
            }
            const bool has_tex_icon = (resolved_tex != (ImTextureID)0);
            bool has_vec_icon = false;
#if defined(CONTRIB_BADGES_HAS_ICONS)
            if (!has_tex_icon && icon_name && *icon_name) {
                std::string norm = NormalizeIconName(icon_name);
                if (IsVectorIcon(norm.c_str())) has_vec_icon = true;
            }
#endif
            const bool has_leading_icon = (has_tex_icon || has_vec_icon);
            const bool has_raw_text = (text != nullptr && *text != '\0');
            if (!has_leading_icon && !has_raw_text) return 0.0f;

            const float font_size = GetFontSize();
            const float inner_font_sz = ImMax(8.0f, std::round(font_size * 0.82f));
            const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
            const float icon_sz = std::round(inner_font_sz * 0.92f);

            std::vector<CapsuleSegment> segments;
            if (has_raw_text) {
                const char* text_end = FindRenderedTextEnd(text);
                if (text_end > text) {
                    TokenizeCapsuleLabel(text, text_end, segments, false);
                }
            }
            const bool has_segments = !segments.empty();
            if (!has_leading_icon && !has_segments) return 0.0f;

            ImVec2 actual_icon_size = resolved_icon_size;
            if (has_leading_icon) {
                if (actual_icon_size.y <= 0.0f) {
                    float target_h = has_vec_icon ? icon_sz : inner_font_sz;
                    float aspect = (actual_icon_size.x > 0.0f && actual_icon_size.y > 0.0f) ? (actual_icon_size.x / actual_icon_size.y) : 1.0f;
                    actual_icon_size = ImVec2(target_h * aspect, target_h);
                } else if (actual_icon_size.x <= 0.0f) {
                    actual_icon_size.x = actual_icon_size.y;
                }
            } else {
                actual_icon_size = ImVec2(0.0f, 0.0f);
            }

            const bool is_unary_icon_only = (has_leading_icon && !has_segments) ||
                                            (!has_leading_icon && segments.size() == 1 && segments[0].is_icon);
            float pad_x = is_pill ? ImMax(6.0f * scale, 5.0f) : ImMax(4.5f * scale, 3.5f);
            if (is_unary_icon_only) {
                pad_x = is_pill ? ImMax(4.5f * scale, 3.5f) : ImMax(3.5f * scale, 3.0f);
            }
            const float gap_x = (has_leading_icon && has_segments) ? ImMax(3.5f * scale, 2.5f) : 0.0f;
            const float runs_w = has_segments
                ? CalcCapsuleContentWidth(segments, GetFont(), inner_font_sz, icon_sz, has_leading_icon)
                : 0.0f;
            const float content_w = (has_leading_icon ? actual_icon_size.x : 0.0f) + gap_x + runs_w;
            return std::round(content_w + pad_x * 2.0f);
        }

        // Shared Keycap total outer width calculation (matches ImGui::Kbd & ImGui::Key 1:1).
        inline float CalcKbdWidth(const char* key_label) {
            if (!key_label || !*key_label) return 0.0f;
            const char* text_end = FindRenderedTextEnd(key_label);
            if (text_end <= key_label) return 0.0f;

            const float font_size = GetFontSize();
            const float inner_font_sz = ImMax(8.0f, std::round(font_size * 0.84f));
            const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
            const float icon_sz = std::round(inner_font_sz * 0.92f);
            const float pad_x = ImMax(4.5f * scale, 4.0f);

            std::vector<CapsuleSegment> segments;
            TokenizeCapsuleLabel(key_label, text_end, segments, true);
            const float content_w = CalcCapsuleContentWidth(segments, GetFont(), inner_font_sz, icon_sz, false);
            return std::round(content_w + pad_x * 2.0f);
        }
    } // namespace Detail

#ifndef IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
#define IMGUI_SET_NAMED_TEXTURE_RESOLVER_DEFINED
    inline IMGUI_API void SetNamedTextureResolver(Detail::NamedTextureResolverFn fn) {
        Detail::GetNamedTextureResolver() = fn;
        ++Detail::GetNamedTextureResolverEpoch();
    }
#endif

    // Core Badge renderer (supports text, inline icons/shortcodes/UTF-8 glyphs, texture icons, and icon-only annunciators)
    inline IMGUI_API void Badge(const char* text,
                                const ImVec4& bg_col,
                                const ImVec4* fg_col = nullptr,
                                float custom_rounding = -1.0f,
                                ImTextureID icon = (ImTextureID)0,
                                ImVec2 icon_size = ImVec2(0.0f, 0.0f),
                                const char* icon_name = nullptr) {
        if (icon == (ImTextureID)0 && icon_name && *icon_name) {
            ImVec2 native_sz(0.0f, 0.0f);
            ImTextureID resolved_tex = Detail::ResolveBadgeNamedTexture(icon_name, &native_sz);
            if (resolved_tex != (ImTextureID)0) {
                icon = resolved_tex;
                if (icon_size.x <= 0.0f && icon_size.y <= 0.0f) {
                    icon_size = native_sz;
                }
            }
        }
        const bool has_tex_icon = (icon != (ImTextureID)0);
        bool has_vec_icon = false;
        std::string vec_icon_name;
#if defined(CONTRIB_BADGES_HAS_ICONS)
        if (!has_tex_icon && icon_name && *icon_name) {
            std::string norm = NormalizeIconName(icon_name);
            if (IsVectorIcon(norm.c_str())) {
                has_vec_icon = true;
                vec_icon_name = norm;
            }
        }
#else
        (void)icon_name;
#endif
        const bool has_leading_icon = (has_tex_icon || has_vec_icon);
        const bool has_raw_text = (text != nullptr && *text != '\0');
        if (!has_leading_icon && !has_raw_text) return;

        ImGuiWindow* window = GetCurrentWindow();
        if (window->SkipItems) return;

        ImVec4 text_col;
        if (fg_col) {
            text_col = *fg_col;
        } else {
            // Auto-contrast: dark text on light backgrounds, light text on dark backgrounds
            float lum = bg_col.x * 0.299f + bg_col.y * 0.587f + bg_col.z * 0.114f;
            text_col = (lum > 0.65f) ? ImVec4(0.0f, 0.0f, 0.0f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        }

        const float font_size = GetFontSize();
        const float inner_font_sz = ImMax(8.0f, std::round(font_size * 0.82f));
        const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
        const float icon_sz = std::round(inner_font_sz * 0.92f);
        ImFont* font = GetFont();

        std::vector<Detail::CapsuleSegment> segments;
        if (has_raw_text) {
            const char* text_end = FindRenderedTextEnd(text);
            if (text_end > text) {
                Detail::TokenizeCapsuleLabel(text, text_end, segments, false);
            }
        }
        const bool has_segments = !segments.empty();
        if (!has_leading_icon && !has_segments) return;

        // Calculate explicit leading icon dimensions (scaled cleanly to inner_font_sz so capsules stay line-contained)
        ImVec2 actual_icon_size = icon_size;
        if (has_leading_icon) {
            if (actual_icon_size.y <= 0.0f) {
                float target_h = has_vec_icon ? icon_sz : inner_font_sz;
                float aspect = (actual_icon_size.x > 0.0f && actual_icon_size.y > 0.0f) ? (actual_icon_size.x / actual_icon_size.y) : 1.0f;
                actual_icon_size = ImVec2(target_h * aspect, target_h);
            } else if (actual_icon_size.x <= 0.0f) {
                actual_icon_size.x = actual_icon_size.y;
            }
        } else {
            actual_icon_size = ImVec2(0.0f, 0.0f);
        }

        // Intrinsic padding: compact line-contained capsule fitting cleanly within font_size
        const bool is_pill = (custom_rounding > 4.0f * scale || custom_rounding >= 900.0f);
        const bool is_unary_icon_only = (has_leading_icon && !has_segments) ||
                                        (!has_leading_icon && segments.size() == 1 && segments[0].is_icon);
        float pad_x = is_pill ? ImMax(6.0f * scale, 5.0f) : ImMax(4.5f * scale, 3.5f);
        const float pad_y = ImMax(1.0f * scale, 1.0f);
        if (is_unary_icon_only) {
            pad_x = is_pill ? ImMax(4.5f * scale, 3.5f) : ImMax(3.5f * scale, 3.0f);
        }
        const float gap_x = (has_leading_icon && has_segments) ? ImMax(3.5f * scale, 2.5f) : 0.0f;

        const float runs_w = has_segments
            ? Detail::CalcCapsuleContentWidth(segments, font, inner_font_sz, icon_sz, has_leading_icon)
            : 0.0f;
        const float content_w = (has_leading_icon ? actual_icon_size.x : 0.0f) + gap_x + runs_w;
        const float content_h = ImMax(has_leading_icon ? actual_icon_size.y : 0.0f,
                                      has_segments ? inner_font_sz : 0.0f);

        const float total_w = std::round(content_w + pad_x * 2.0f);
        const float raw_h   = content_h + pad_y * 2.0f;
        const float total_h = (has_leading_icon && actual_icon_size.y > font_size)
            ? std::floor(raw_h)
            : std::floor(ImMin(font_size, raw_h));
        const float effective_line_h = ImMax(font_size, window->DC.CurrLineSize.y - window->DC.CurrLineTextBaseOffset * 2.0f);
        const float line_h  = ImMax(effective_line_h, total_h);

        // Continuous baseline alignment with integer-snapped outer capsule bounds
        const ImVec2 pos = window->DC.CursorPos;
        const float bx     = std::floor(pos.x);
        const float text_y = pos.y + window->DC.CurrLineTextBaseOffset;
        const float box_y  = std::floor(text_y + (line_h - total_h) * 0.5f);

        const ImRect bb(ImVec2(bx, box_y), ImVec2(bx + total_w, box_y + total_h));

        ItemSize(ImVec2(total_w, ImMax(font_size, total_h)), 0.0f);
        const ImGuiID id = window->GetID(has_raw_text ? text : (has_vec_icon ? vec_icon_name.c_str() : (has_tex_icon ? (const void*)icon : "##badge")));
        if (!ItemAdd(bb, id)) return;
        Detail::RegisterItemTooltipToggle(true);

        const float badge_max_r = ImMax(3.0f * scale, total_h * 0.25f);
        const float default_rounding = is_pill
            ? (total_h * 0.5f)
            : ImMin(ImMax(3.0f * scale, GetStyle().FrameRounding), badge_max_r);
        const float rounding = (custom_rounding >= 900.0f) ? (total_h * 0.5f) : ((custom_rounding >= 0.0f) ? custom_rounding : default_rounding);

        ImDrawList* dl = GetWindowDrawList();
        const ImU32 text_col_u32 = GetColorU32(text_col);

        // Render background framing
        dl->AddRectFilled(bb.Min, bb.Max, GetColorU32(bg_col), rounding);

        float cur_x = bx + (total_w - content_w) * 0.5f;

        // Render explicit leading icon (texture or vector)
        if (has_leading_icon) {
            const float icon_y = box_y + (total_h - actual_icon_size.y) * 0.5f;
            const ImVec2 icon_min(cur_x, icon_y);
            if (has_tex_icon) {
                ImVec2 icon_max(icon_min.x + actual_icon_size.x, icon_min.y + actual_icon_size.y);
                dl->AddImage(icon, icon_min, icon_max, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE);
            }
#if defined(CONTRIB_BADGES_HAS_ICONS)
            else if (has_vec_icon) {
                DrawVectorIcon(dl, icon_min, actual_icon_size.y, text_col_u32, vec_icon_name.c_str());
            }
#endif
            cur_x += actual_icon_size.x + gap_x;
        }

        // Render ordered text + inline vector-icon runs
        if (has_segments) {
            Detail::DrawCapsuleRuns(dl, segments, cur_x, box_y, total_h, font, inner_font_sz, icon_sz, text_col_u32, has_leading_icon);
        }
    }

    inline IMGUI_API void Badge(const char* text, ImU32 bg_col, ImU32 fg_col = 0, float custom_rounding = -1.0f, ImTextureID icon = (ImTextureID)0, ImVec2 icon_size = ImVec2(0.0f, 0.0f), const char* icon_name = nullptr) {
        ImVec4 bg = ColorConvertU32ToFloat4(bg_col);
        if (fg_col != 0) {
            ImVec4 fg = ColorConvertU32ToFloat4(fg_col);
            Badge(text, bg, &fg, custom_rounding, icon, icon_size, icon_name);
        } else {
            Badge(text, bg, nullptr, custom_rounding, icon, icon_size, icon_name);
        }
    }

    inline IMGUI_API void Badge(const char* text, ImGuiBadgeVariant variant = ImGuiBadgeVariant_Default, float custom_rounding = -1.0f, ImTextureID icon = (ImTextureID)0, ImVec2 icon_size = ImVec2(0.0f, 0.0f), const char* icon_name = nullptr) {
        ImVec4 bg, fg;
        Detail::GetBadgeColors(variant, bg, fg);
        Badge(text, bg, &fg, custom_rounding, icon, icon_size, icon_name);
    }

    inline IMGUI_API void Badge(ImTextureID icon, const ImVec4& bg_col = ImVec4(0.25f, 0.25f, 0.30f, 1.0f), float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        Badge(nullptr, bg_col, nullptr, custom_rounding, icon, icon_size);
    }

    inline IMGUI_API void Badge(ImTextureID icon, ImU32 bg_col, float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        Badge(nullptr, bg_col, 0, custom_rounding, icon, icon_size);
    }

    // Pill aliases (fully rounded badge)
    inline IMGUI_API void Pill(const char* text, ImGuiBadgeVariant variant = ImGuiBadgeVariant_Default, ImTextureID icon = (ImTextureID)0, ImVec2 icon_size = ImVec2(0.0f, 0.0f), const char* icon_name = nullptr) {
        Badge(text, variant, 999.0f, icon, icon_size, icon_name);
    }

    inline IMGUI_API void Pill(const char* text, const ImVec4& bg_col, const ImVec4* fg_col = nullptr, ImTextureID icon = (ImTextureID)0, ImVec2 icon_size = ImVec2(0.0f, 0.0f), const char* icon_name = nullptr) {
        Badge(text, bg_col, fg_col, 999.0f, icon, icon_size, icon_name);
    }

    inline IMGUI_API void Pill(const char* text, ImU32 bg_col, ImU32 fg_col = 0, ImTextureID icon = (ImTextureID)0, ImVec2 icon_size = ImVec2(0.0f, 0.0f), const char* icon_name = nullptr) {
        Badge(text, bg_col, fg_col, 999.0f, icon, icon_size, icon_name);
    }

    inline IMGUI_API void Pill(ImTextureID icon, const ImVec4& bg_col = ImVec4(0.20f, 0.50f, 0.95f, 1.0f), ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        Badge(nullptr, bg_col, nullptr, 999.0f, icon, icon_size);
    }

    inline IMGUI_API void Pill(ImTextureID icon, ImU32 bg_col, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        Badge(nullptr, bg_col, 0, 999.0f, icon, icon_size);
    }

    // Named Texture & Vector Icon Pill and Badge APIs
    inline IMGUI_API void BadgeNamed(const char* imageName, const char* text = nullptr, const ImVec4& bg_col = ImVec4(0.25f, 0.25f, 0.30f, 1.0f), const ImVec4* fg_col = nullptr, float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        ImTextureID tex = (ImTextureID)0;
        ImVec2 native_sz(0.0f, 0.0f);
        if (imageName && *imageName) {
            tex = Detail::ResolveBadgeNamedTexture(imageName, &native_sz);
        }
        if (tex != (ImTextureID)0 && icon_size.x <= 0.0f && icon_size.y <= 0.0f) icon_size = native_sz;
        Badge(text, bg_col, fg_col, custom_rounding, tex, icon_size, imageName);
    }

    inline IMGUI_API void BadgeNamed(const char* imageName, const ImVec4& bg_col, const ImVec4* fg_col = nullptr, float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        BadgeNamed(imageName, nullptr, bg_col, fg_col, custom_rounding, icon_size);
    }

    inline IMGUI_API void BadgeNamed(const char* imageName, const char* text, ImU32 bg_col, ImU32 fg_col = 0, float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        ImVec4 bg = ColorConvertU32ToFloat4(bg_col);
        if (fg_col != 0) {
            ImVec4 fg = ColorConvertU32ToFloat4(fg_col);
            BadgeNamed(imageName, text, bg, &fg, custom_rounding, icon_size);
        } else {
            BadgeNamed(imageName, text, bg, nullptr, custom_rounding, icon_size);
        }
    }

    inline IMGUI_API void BadgeNamed(const char* imageName, ImU32 bg_col, float custom_rounding = -1.0f, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        BadgeNamed(imageName, nullptr, bg_col, 0, custom_rounding, icon_size);
    }

    inline IMGUI_API void PillNamed(const char* imageName, const char* text = nullptr, const ImVec4& bg_col = ImVec4(0.20f, 0.50f, 0.95f, 1.0f), const ImVec4* fg_col = nullptr, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        BadgeNamed(imageName, text, bg_col, fg_col, 999.0f, icon_size);
    }

    inline IMGUI_API void PillNamed(const char* imageName, const ImVec4& bg_col, const ImVec4* fg_col = nullptr, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        BadgeNamed(imageName, nullptr, bg_col, fg_col, 999.0f, icon_size);
    }

    inline IMGUI_API void PillNamed(const char* imageName, const char* text, ImU32 bg_col, ImU32 fg_col = 0, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        BadgeNamed(imageName, text, bg_col, fg_col, 999.0f, icon_size);
    }

    inline IMGUI_API void PillNamed(const char* imageName, ImU32 bg_col, ImVec2 icon_size = ImVec2(0.0f, 0.0f)) {
        PillNamed(imageName, nullptr, bg_col, 0, icon_size);
    }

    // Keyboard Key Cap widget: <key>, <kbd>, or Kbd("Ctrl+C")
    // Supports plain text, icon-only labels, mixed text + inline vector icons
    // (e.g. "Shift+↑", "Shift+:up-arrow:", "Hello <icon arrow-up />"), and optional
    // custom background / foreground color overrides with automatic 3D bevel derivation.
    inline IMGUI_API void Kbd(const char* key_label, const ImVec4* bg_col, const ImVec4* fg_col = nullptr) {
        if (!key_label || !*key_label) return;

        ImGuiWindow* window = GetCurrentWindow();
        if (window->SkipItems) return;

        const char* text_end = FindRenderedTextEnd(key_label);
        if (text_end <= key_label) return;

        const float font_size = GetFontSize();
        const float inner_font_sz = ImMax(8.0f, std::round(font_size * 0.84f));
        const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
        ImFont* font = GetFont();

        std::vector<Detail::CapsuleSegment> segments;
        Detail::TokenizeCapsuleLabel(key_label, text_end, segments, true);

        const float icon_sz = std::round(inner_font_sz * 0.92f);
        const float content_w = Detail::CalcCapsuleContentWidth(segments, font, inner_font_sz, icon_sz, false);

        // Compact, line-contained keycap bounds fitting cleanly within font_size.
        // Use a uniform total_h derived from inner_font_sz for both text and icon keycaps
        // so arrow keycaps ([↑]) align identically with neighboring text keycaps ([Alt]/[Esc]).
        const float pad_x = ImMax(4.5f * scale, 4.0f);
        const float pad_y = ImMax(1.0f * scale, 1.0f);
        const float bevel = std::round(ImMax(1.0f * scale, 1.0f));

        const float total_w = std::round(content_w + pad_x * 2.0f);
        const float total_h = std::floor(ImMin(font_size, inner_font_sz + pad_y * 2.0f + bevel));
        const float face_h  = ImMax(1.0f, total_h - bevel);
        const float effective_line_h = ImMax(font_size, window->DC.CurrLineSize.y - window->DC.CurrLineTextBaseOffset * 2.0f);

        // Optical baseline alignment: align the bright key face (not the dark 3D bevel)
        // to the line center, allowing the bottom bevel to sit ~0.5*bevel into the descender margin.
        const ImVec2 pos = window->DC.CursorPos;
        const float bx     = std::floor(pos.x);
        const float text_y = pos.y + window->DC.CurrLineTextBaseOffset;
        float box_y        = text_y + (effective_line_h - face_h) * 0.5f;
        const float max_y  = text_y + effective_line_h + bevel * 0.5f - total_h;
        if (box_y > max_y) box_y = max_y;
        if (box_y < text_y) box_y = text_y;
        box_y = std::floor(box_y);

        const ImRect bb(ImVec2(bx, box_y), ImVec2(bx + total_w, box_y + total_h));

        ItemSize(ImVec2(total_w, font_size), 0.0f);
        const ImGuiID id = window->GetID(key_label);
        if (!ItemAdd(bb, id)) return;
        Detail::RegisterItemTooltipToggle(true);

        ImU32 bg_col_u32, border_col, bottom_shadow, text_col_u32;
        if (bg_col) {
            const ImVec4 bg = *bg_col;
            const float lum = bg.x * 0.299f + bg.y * 0.587f + bg.z * 0.114f;
            bg_col_u32 = GetColorU32(bg);
            if (lum > 0.55f) {
                border_col    = GetColorU32(ImVec4(bg.x * 0.72f, bg.y * 0.72f, bg.z * 0.74f, bg.w));
                bottom_shadow = GetColorU32(ImVec4(bg.x * 0.58f, bg.y * 0.58f, bg.z * 0.62f, bg.w));
            } else {
                border_col    = GetColorU32(ImVec4(
                    ImMin(1.0f, bg.x + (1.0f - bg.x) * 0.28f),
                    ImMin(1.0f, bg.y + (1.0f - bg.y) * 0.28f),
                    ImMin(1.0f, bg.z + (1.0f - bg.z) * 0.28f),
                    bg.w * 0.90f));
                bottom_shadow = GetColorU32(ImVec4(bg.x * 0.52f, bg.y * 0.52f, bg.z * 0.56f, bg.w));
            }
            if (fg_col) {
                text_col_u32 = GetColorU32(*fg_col);
            } else {
                text_col_u32 = (lum > 0.60f)
                    ? GetColorU32(ImVec4(0.10f, 0.12f, 0.15f, 1.0f))
                    : GetColorU32(ImVec4(0.96f, 0.97f, 0.99f, 1.0f));
            }
        } else {
            const ImVec4 win_bg = GetStyle().Colors[ImGuiCol_WindowBg];
            const bool light_theme = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
            if (light_theme) {
                bg_col_u32    = GetColorU32(ImVec4(0.92f, 0.93f, 0.95f, 1.0f));
                border_col    = GetColorU32(ImVec4(0.72f, 0.76f, 0.82f, 0.9f));
                bottom_shadow = GetColorU32(ImVec4(0.62f, 0.66f, 0.72f, 1.0f));
                text_col_u32  = fg_col ? GetColorU32(*fg_col) : GetColorU32(ImVec4(0.12f, 0.15f, 0.19f, 1.0f));
            } else {
                bg_col_u32    = GetColorU32(ImVec4(0.18f, 0.18f, 0.22f, 1.0f));
                border_col    = GetColorU32(ImVec4(0.40f, 0.40f, 0.45f, 0.8f));
                bottom_shadow = GetColorU32(ImVec4(0.10f, 0.10f, 0.12f, 1.0f));
                text_col_u32  = fg_col ? GetColorU32(*fg_col) : GetColorU32(ImVec4(0.92f, 0.94f, 0.96f, 1.0f));
            }
        }

        const float rounding = 3.0f * scale;
        ImDrawList* dl = GetWindowDrawList();

        // 3D bottom bevel / shadow for keycap effect
        dl->AddRectFilled(ImVec2(bx, bb.Min.y + bevel), bb.Max, bottom_shadow, rounding);
        dl->AddRectFilled(bb.Min, ImVec2(bb.Max.x, bb.Max.y - bevel), bg_col_u32, rounding);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddRect(bb.Min, ImVec2(bb.Max.x, bb.Max.y - bevel), border_col, rounding, 1.0f * scale, 0);
#else
        dl->AddRect(bb.Min, ImVec2(bb.Max.x, bb.Max.y - bevel), border_col, rounding, 0, 1.0f * scale);
#endif

        const float start_x = bx + (total_w - content_w) * 0.5f;
        Detail::DrawCapsuleRuns(dl, segments, start_x, bb.Min.y, face_h, font, inner_font_sz, icon_sz, text_col_u32, false);
    }

    inline IMGUI_API void Kbd(const char* key_label) {
        Kbd(key_label, static_cast<const ImVec4*>(nullptr), nullptr);
    }

    inline IMGUI_API void Kbd(const char* key_label, const ImVec4& bg_col, const ImVec4* fg_col = nullptr) {
        Kbd(key_label, &bg_col, fg_col);
    }

    inline IMGUI_API void Kbd(const char* key_label, ImU32 bg_col, ImU32 fg_col = 0) {
        const bool has_bg = (bg_col != 0);
        const bool has_fg = (fg_col != 0);
        ImVec4 bg = has_bg ? ColorConvertU32ToFloat4(bg_col) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        ImVec4 fg = has_fg ? ColorConvertU32ToFloat4(fg_col) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        Kbd(key_label, has_bg ? &bg : nullptr, has_fg ? &fg : nullptr);
    }

    inline IMGUI_API void Kbd(const char* key_label, ImGuiBadgeVariant variant) {
        if (variant == ImGuiBadgeVariant_Default) {
            Kbd(key_label, static_cast<const ImVec4*>(nullptr), nullptr);
            return;
        }
        ImVec4 bg, fg;
        Detail::GetBadgeColors(variant, bg, fg);
        Kbd(key_label, &bg, &fg);
    }

    // Friendly C++ aliases matching Markdown tags (<tag>, <key>, <keycap>):
    inline IMGUI_API void Tag(const char* text, ImGuiBadgeVariant variant = ImGuiBadgeVariant_Default, float custom_rounding = -1.0f) {
        Badge(text, variant, custom_rounding);
    }
    inline IMGUI_API void Tag(const char* text, const ImVec4& bg_col, const ImVec4* fg_col = nullptr, float custom_rounding = -1.0f) {
        Badge(text, bg_col, fg_col, custom_rounding);
    }
    inline IMGUI_API void Tag(const char* text, ImU32 bg_col, ImU32 fg_col = 0, float custom_rounding = -1.0f) {
        Badge(text, bg_col, fg_col, custom_rounding);
    }
    inline IMGUI_API void Key(const char* key_label) {
        Kbd(key_label);
    }
    inline IMGUI_API void Key(const char* key_label, const ImVec4* bg_col, const ImVec4* fg_col = nullptr) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void Key(const char* key_label, const ImVec4& bg_col, const ImVec4* fg_col = nullptr) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void Key(const char* key_label, ImU32 bg_col, ImU32 fg_col = 0) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void Key(const char* key_label, ImGuiBadgeVariant variant) {
        Kbd(key_label, variant);
    }
    inline IMGUI_API void KeyCap(const char* key_label) {
        Kbd(key_label);
    }
    inline IMGUI_API void KeyCap(const char* key_label, const ImVec4* bg_col, const ImVec4* fg_col = nullptr) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void KeyCap(const char* key_label, const ImVec4& bg_col, const ImVec4* fg_col = nullptr) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void KeyCap(const char* key_label, ImU32 bg_col, ImU32 fg_col = 0) {
        Kbd(key_label, bg_col, fg_col);
    }
    inline IMGUI_API void KeyCap(const char* key_label, ImGuiBadgeVariant variant) {
        Kbd(key_label, variant);
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_BADGES_H
#endif // Collision guards
