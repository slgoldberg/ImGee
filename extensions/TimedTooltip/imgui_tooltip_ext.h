// ============================================================================
// ImGee Extension: TimedTooltip (extensions/TimedTooltip/imgui_tooltip_ext.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Contributors:
//   - Steven L. Goldberg: Stationary positioning, edge-docking, wiggle-latch,
//     hermetic style isolation, auto-wrapping, and Markdown synergy.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && \
    !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && \
    !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP) && \
    !defined(IMGUI_DISABLE_CONTRIB_TIMED_TOOLTIP) && \
    !defined(IMGUI_DISABLE_TIMED_TOOLTIP) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_TIMED_TOOLTIP)
#ifndef IMGUI_TOOLTIP_EXT_H
#define IMGUI_TOOLTIP_EXT_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#ifndef IMGUI_CONTRIB_INTERNAL_INCLUDED
#if defined(__has_include)
    #if __has_include("imgui_internal.h")
        #include "imgui_internal.h"
        #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
    #endif
#else
    #include "imgui_internal.h"
    #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif
#endif
#if !defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) && (defined(IMGUI_WINDOW_HARD_MIN_SIZE) || defined(IMGUI_INTERNAL_H))
    #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif
#include <map>
#include <unordered_map>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

#ifndef IMGUI_PRINTFARGS
#if defined(__clang__) || defined(__GNUC__)
#define IMGUI_PRINTFARGS(FMT, X) __attribute__((format(printf, FMT, X)))
#else
#define IMGUI_PRINTFARGS(FMT, X)
#endif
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

#ifndef IMGEE_INTERNAL_COMPAT_DEFINED
#define IMGEE_INTERNAL_COMPAT_DEFINED
namespace ImGui {
namespace ImGeeCompat {
    inline void PushFont(ImFont* font) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        ImGui::PushFont(font, font ? font->LegacySize : 0.0f);
#else
        ImGui::PushFont(font);
#endif
    }
    inline void Image(ImTextureID user_texture_id, const ImVec2& image_size, const ImVec2& uv0 = ImVec2(0, 0), const ImVec2& uv1 = ImVec2(1, 1), const ImVec4& tint_col = ImVec4(1, 1, 1, 1), const ImVec4& border_col = ImVec4(0, 0, 0, 0)) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
        if (border_col.w > 0.0f) {
            const float border_size = ImGui::GetStyle().ImageBorderSize;
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, border_size > 1.0f ? border_size : 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Border, border_col);
            ImGui::ImageWithBg(user_texture_id, image_size, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, 0.0f);
            ImGui::ImageWithBg(user_texture_id, image_size, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleVar();
        }
#else
        ImGui::Image(user_texture_id, image_size, uv0, uv1, tint_col, border_col);
#endif
    }
    inline void SetWindowFontScale(float scale) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200) && defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window) {
            window->FontWindowScale = scale;
            ImGui::UpdateCurrentFontSize(0.0f);
        }
#else
        ImGui::SetWindowFontScale(scale);
#endif
    }
} // namespace ImGeeCompat
} // namespace ImGui
#endif

#define IMGEE_INFOCARD_DEFINED 1
#define IMGEE_INFOBOX_DEFINED  1

namespace ImGui {

// ============================================================================
// Shared 3-Preset Card Palettes & Optional Filleted Folder-Tab Header
// (Used across ImGui::InfoCard, ImGui::TimedTooltip, and ImGui::InfoBox)
// ============================================================================

enum class InfoCardPreset : int {
    StickyNote   = 0, // Classic warm yellow (#FFF299, warm border, crisp black ink)
    InfoNote     = 1, // Cool ice-slate light card (#E8F2FD, steel-blue border #6B9BD2, deep ink #0F172A)
    IdeInspector = 2, // Deep navy-slate dark card (#1B2432, slate-blue border #4A6A94, off-white ink #E8EEF6)
    Custom       = 3  // Leaves caller-supplied colors untouched
};

struct InfoCardHeader {
    std::string title;                                  // Top-left protruding filleted folder-tab title
    std::string icon_name;                              // Optional leading icon (unified texture-or-vector)
    std::string badge_text;                             // Optional leading square/pill tag inside tab (e.g. "S", "A")
    ImVec4      badge_bg          = ImVec4(0, 0, 0, 0); // w <= 0 auto-derives crisp accent blue
    ImVec4      badge_fg          = ImVec4(0, 0, 0, 0); // w <= 0 defaults to pure white
    std::string right_status_badge;                     // Optional top-right card status pill (e.g. "WINDOW HIDDEN")
    ImVec4      right_status_bg   = ImVec4(0, 0, 0, 0); // w <= 0 auto-derives slate/emerald pill color
    ImVec4      right_status_fg   = ImVec4(0, 0, 0, 0); // w <= 0 defaults to crisp off-white
    std::string right_status_subtext;                   // Optional compact italic caption tucked beneath status pill
    ImVec4      tab_bg_color      = ImVec4(0, 0, 0, 0); // w <= 0 auto-derives from active card bg & border
    ImVec4      tab_border_color  = ImVec4(0, 0, 0, 0); // w <= 0 inherits card border

    bool HasContent() const {
        return !title.empty() || !icon_name.empty() || !badge_text.empty() || !right_status_badge.empty();
    }
};

struct InfoCardStyle {
    ImVec4         bg_color       = ImVec4(1.0f, 0.95f, 0.6f, 1.0f);
    ImVec4         border_color   = ImVec4(0.8f, 0.75f, 0.4f, 1.0f);
    ImVec4         text_color     = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
    ImVec2         padding        = ImVec2(8.0f, 6.0f);
    ImVec2         item_spacing   = ImVec2(4.0f, 0.0f);
    ImVec2         frame_padding  = ImVec2(2.0f, 1.0f);
    float          indent_spacing = 20.0f;
    ImFont*        font           = nullptr;
    float          font_scale     = 1.0f;
    InfoCardHeader header;

    inline void ApplyPreset(InfoCardPreset preset);
    static inline InfoCardStyle FromPreset(InfoCardPreset preset);
};

struct InfoCardState {
    ImVec2  last_size             = ImVec2(0.0f, 0.0f);
    ImVec2  perfect_size          = ImVec2(0.0f, 0.0f);
    float   cached_wrap_width     = 0.0f;
    float   last_scale            = 1.0f;
    ImGuiID last_content_hash     = 0;
    bool    did_offscreen_measure     = false;
    bool    is_offscreen_frame        = false;
    bool    offscreen_clip_pushed     = false;
    bool    brought_to_front_onscreen = false;
    bool    font_pushed               = false;
    int     pushed_colors_inner   = 0;
    ImVec2  last_window_pos       = ImVec2(0.0f, 0.0f);
    ImVec2  last_window_size      = ImVec2(0.0f, 0.0f);
    bool    close_button_clicked  = false;
};

namespace InfoCardDetail {

    typedef ImFont* (*RoleFontResolverFn)();
    typedef bool    (*IconDrawFn)(ImDrawList* dl, ImVec2 pos, float size, ImU32 col, const char* name, const ImVec4* explicit_tint);
    typedef float   (*IconMeasureWidthFn)(const char* name, float size);
    typedef void    (*InfoBoxMarkdownRenderFn)(const char* md_text, float wrap_w, float scale, bool allow_copy_button);
    typedef ImVec2  (*InfoBoxMarkdownMeasureFn)(ImGuiID id, const char* md_text, float default_wrap_w, float min_wrap_w, float max_wrap_w, float scale, float* out_resolved_wrap_w);

    inline RoleFontResolverFn& GetBaseFontResolver() {
        static RoleFontResolverFn s_fn = nullptr;
        return s_fn;
    }
    inline RoleFontResolverFn& GetBoldFontResolver() {
        static RoleFontResolverFn s_fn = nullptr;
        return s_fn;
    }
    inline RoleFontResolverFn& GetItalicFontResolver() {
        static RoleFontResolverFn s_fn = nullptr;
        return s_fn;
    }
    inline RoleFontResolverFn& GetMediumFontResolver() {
        static RoleFontResolverFn s_fn = nullptr;
        return s_fn;
    }
    inline IconDrawFn& GetIconDrawFn() {
        static IconDrawFn s_fn = nullptr;
        return s_fn;
    }
    inline IconMeasureWidthFn& GetIconMeasureWidthFn() {
        static IconMeasureWidthFn s_fn = nullptr;
        return s_fn;
    }
    inline InfoBoxMarkdownRenderFn& GetInfoBoxMarkdownRenderer() {
        static InfoBoxMarkdownRenderFn s_fn = nullptr;
        return s_fn;
    }
    inline InfoBoxMarkdownMeasureFn& GetInfoBoxMarkdownMeasurer() {
        static InfoBoxMarkdownMeasureFn s_fn = nullptr;
        return s_fn;
    }

    inline ImFont* ResolveBaseCardFont(ImFont* explicit_font = nullptr, bool prefer_medium_for_light = false) {
        if (explicit_font) return explicit_font;
        if (prefer_medium_for_light) {
            if (RoleFontResolverFn med_resolver = GetMediumFontResolver()) {
                if (ImFont* med_font = med_resolver()) {
                    return med_font;
                }
            }
        }
        if (RoleFontResolverFn resolver = GetBaseFontResolver()) {
            if (ImFont* role_font = resolver()) {
                return role_font;
            }
        }
        if (ImGui::GetCurrentContext()) {
            ImGuiIO& io = ImGui::GetIO();
            if (io.FontDefault) return io.FontDefault;
            if (io.Fonts && io.Fonts->Fonts.Size > 0) return io.Fonts->Fonts[0];
        }
        return nullptr;
    }

    inline float Clamp01(float v) {
        return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
    }

    inline ImVec4 LerpColor(const ImVec4& a, const ImVec4& b, float t, float alpha = 1.0f) {
        return ImVec4(
            Clamp01(a.x + (b.x - a.x) * t),
            Clamp01(a.y + (b.y - a.y) * t),
            Clamp01(a.z + (b.z - a.z) * t),
            alpha);
    }

    inline bool IsColorLight(const ImVec4& c) {
        return (0.299f * c.x + 0.587f * c.y + 0.114f * c.z) > 0.55f;
    }

    inline bool IsHostThemeLight() {
        const ImVec4& bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        return IsColorLight(bg);
    }

    inline void ResolvePresetColors(InfoCardPreset preset,
                                    ImVec4& bg_color,
                                    ImVec4& border_color,
                                    ImVec4& text_color) {
        switch (preset) {
            case InfoCardPreset::StickyNote:
                bg_color     = ImVec4(1.000f, 0.950f, 0.600f, 1.0f); // Classic warm yellow (#FFF299)
                border_color = ImVec4(0.800f, 0.750f, 0.400f, 1.0f); // Warm amber border
                text_color   = ImVec4(0.000f, 0.000f, 0.000f, 1.0f); // Crisp black ink
                break;
            case InfoCardPreset::InfoNote:
                bg_color     = ImVec4(0.910f, 0.949f, 0.992f, 1.0f); // Cool ice-slate paper (#E8F2FD)
                border_color = ImVec4(0.420f, 0.608f, 0.824f, 1.0f); // Steel-blue border (#6B9BD2)
                text_color   = ImVec4(0.059f, 0.090f, 0.165f, 1.0f); // Deep slate ink (#0F172A)
                break;
            case InfoCardPreset::IdeInspector:
                bg_color     = ImVec4(0.106f, 0.141f, 0.196f, 1.0f); // Deep navy-slate (#1B2432)
                border_color = ImVec4(0.290f, 0.416f, 0.580f, 1.0f); // Steel-blue border (#4A6A94)
                text_color   = ImVec4(0.910f, 0.933f, 0.965f, 1.0f); // Crisp off-white (#E8EEF6)
                break;
            case InfoCardPreset::Custom:
            default:
                break;
        }
    }

    inline bool IsEscapePressedCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
        return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
#else
        const int idx = ImGui::GetIO().KeyMap[ImGuiKey_Escape];
        return (idx >= 0) ? ImGui::IsKeyPressed(idx, false) : false;
#endif
    }

    inline void AddRectFilledTabCornersCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                              ImU32 col, float rounding) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->AddRectFilled(p_min, p_max, col, rounding,
                          ImDrawFlags_RoundCornersTopLeft | ImDrawFlags_RoundCornersBottomRight);
#else
        dl->AddRectFilled(p_min, p_max, col, rounding,
                          ImDrawCornerFlags_TopLeft | ImDrawCornerFlags_BotRight);
#endif
    }

    inline void PathStrokeCompat(ImDrawList* dl, ImU32 col, float thickness) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, thickness, 0);
#else
        dl->PathStroke(col, 0, thickness);
#endif
    }

    inline void DrawCloseXGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col) {
        if (!dl || sz <= 2.0f) return;
        const float r = sz * 0.28f;
        const float t = (std::max)(1.4f, sz * 0.11f);
        dl->AddLine(ImVec2(center.x - r, center.y - r), ImVec2(center.x + r, center.y + r), col, t);
        dl->AddLine(ImVec2(center.x + r, center.y - r), ImVec2(center.x - r, center.y + r), col, t);
    }

    inline float GetGlobalFontScaleCompat() {
        float global_scale = 1.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        if (GImGui) {
            global_scale = GImGui->Style.FontScaleMain * GImGui->Style.FontScaleDpi;
        }
#else
        if (ImGui::GetIO().FontGlobalScale > 0.0f) {
            global_scale = ImGui::GetIO().FontGlobalScale;
        }
#endif
        return (global_scale > 0.0f) ? global_scale : 1.0f;
    }

    inline float GetFontNativeSizeCompat(const ImFont* font) {
        if (!font) return 0.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
        if (font->LegacySize > 0.0f) return font->LegacySize;
#else
        if (font->FontSize > 0.0f) return font->FontSize;
#endif
        return 0.0f;
    }

    inline ImVec2 MeasureTextAtScale(ImFont* font, float eff_px, const std::string& text) {
        if (text.empty()) return ImVec2(0.0f, 0.0f);
        if (!font) font = ImGui::GetFont();
        if (!font || eff_px <= 0.0f) return ImVec2(0.0f, 0.0f);
        return font->CalcTextSizeA(eff_px, FLT_MAX, -1.0f, text.c_str(), text.c_str() + text.size());
    }

    struct HeaderMetrics {
        bool   has_tab            = false;
        bool   has_status         = false;
        bool   has_close          = false;
        float  badge_w            = 0.0f;
        float  badge_h            = 0.0f;
        float  icon_w             = 0.0f;
        float  icon_sz            = 0.0f;
        ImVec2 title_sz           = ImVec2(0.0f, 0.0f);
        float  tab_inner_w        = 0.0f; // From contentOrigin.x to tabRightX
        float  tab_h              = 0.0f; // From contentOrigin.y to tabBotY
        float  status_pill_w      = 0.0f;
        float  status_pill_h      = 0.0f;
        ImVec2 subtext_sz         = ImVec2(0.0f, 0.0f);
        float  status_block_w     = 0.0f;
        float  status_block_h     = 0.0f;
        float  close_btn_sz       = 0.0f;
        float  header_min_inner_w = 0.0f;
        float  advance_y          = 0.0f; // Vertical offset from contentOrigin.y to body top
    };

    inline HeaderMetrics MeasureInfoCardHeader(const InfoCardHeader& hdr,
                                               ImFont* base_font,
                                               float scale,
                                               bool show_close_button) {
        HeaderMetrics m;
        const bool has_hdr = hdr.HasContent();
        m.has_close = show_close_button;
        if (!has_hdr && !show_close_button) {
            return m;
        }

        const float safe_scale = (scale > 0.0f) ? scale : 1.0f;
        if (!base_font) base_font = ImGui::GetFont();
        ImFont* bold_font = (GetBoldFontResolver() != nullptr) ? GetBoldFontResolver()() : nullptr;
        if (!bold_font) bold_font = base_font;
        ImFont* italic_font = (GetItalicFontResolver() != nullptr) ? GetItalicFontResolver()() : nullptr;
        if (!italic_font) italic_font = base_font;

        const float global_scale = GetGlobalFontScaleCompat();
        float base_px = GetFontNativeSizeCompat(base_font);
        if (base_px <= 0.0f) base_px = 14.0f;
        const float eff_px = base_px * global_scale * safe_scale;
        float bold_px = GetFontNativeSizeCompat(bold_font);
        if (bold_px <= 0.0f) bold_px = base_px;
        const float eff_bold_px = bold_px * global_scale * safe_scale;
        const float eff_sub_px  = (std::max)(9.5f, eff_px * 0.78f);

        if (show_close_button) {
            m.close_btn_sz = std::round((std::max)(16.0f * safe_scale, eff_px * 1.10f));
        }

        if (!has_hdr) {
            m.header_min_inner_w = m.close_btn_sz + 8.0f * safe_scale;
            return m;
        }

        m.has_tab    = !hdr.title.empty() || !hdr.icon_name.empty() || !hdr.badge_text.empty();
        m.has_status = !hdr.right_status_badge.empty();

        const float pad_h_badge = std::round(5.0f * safe_scale);
        const float pad_v_badge = std::round(1.5f * safe_scale);
        const float gap_inline  = std::round(6.0f * safe_scale);

        if (m.has_tab) {
            float cur_x = 0.0f;
            float max_h = eff_bold_px;

            if (!hdr.badge_text.empty()) {
                const ImVec2 bsz = MeasureTextAtScale(bold_font, eff_bold_px * 0.90f, hdr.badge_text);
                m.badge_w = std::ceil(bsz.x + pad_h_badge * 2.0f);
                m.badge_h = std::ceil(bsz.y + pad_v_badge * 2.0f);
                if (m.badge_w < m.badge_h) m.badge_w = m.badge_h;
                cur_x += m.badge_w;
                if (m.badge_h > max_h) max_h = m.badge_h;
            }

            if (!hdr.icon_name.empty()) {
                m.icon_sz = std::round(eff_bold_px * 0.92f);
                if (IconMeasureWidthFn mfn = GetIconMeasureWidthFn()) {
                    m.icon_w = mfn(hdr.icon_name.c_str(), m.icon_sz);
                }
                if (m.icon_w > 0.0f) {
                    if (cur_x > 0.0f) cur_x += gap_inline;
                    cur_x += m.icon_w;
                    if (m.icon_sz > max_h) max_h = m.icon_sz;
                }
            }

            if (!hdr.title.empty()) {
                m.title_sz = MeasureTextAtScale(bold_font, eff_bold_px, hdr.title);
                if (cur_x > 0.0f) cur_x += gap_inline;
                cur_x += std::ceil(m.title_sz.x);
                if (m.title_sz.y > max_h) max_h = m.title_sz.y;
            }

            const float tab_pad_r = std::round(12.0f * safe_scale);
            const float tab_pad_b = std::round(5.0f * safe_scale);
            m.tab_inner_w = cur_x + tab_pad_r;
            m.tab_h       = std::ceil(max_h + tab_pad_b);
        }

        if (m.has_status) {
            const float pill_px = std::round(7.0f * safe_scale);
            const float pill_py = std::round(2.0f * safe_scale);
            const ImVec2 psz = MeasureTextAtScale(bold_font, eff_bold_px * 0.85f, hdr.right_status_badge);
            m.status_pill_w = std::ceil(psz.x + pill_px * 2.0f);
            m.status_pill_h = std::ceil(psz.y + pill_py * 2.0f);
            m.status_block_w = m.status_pill_w;
            m.status_block_h = m.status_pill_h;
            if (!hdr.right_status_subtext.empty()) {
                m.subtext_sz = MeasureTextAtScale(italic_font, eff_sub_px, hdr.right_status_subtext);
                if (std::ceil(m.subtext_sz.x) > m.status_block_w) {
                    m.status_block_w = std::ceil(m.subtext_sz.x);
                }
                m.status_block_h += std::ceil(1.5f * safe_scale + m.subtext_sz.y);
            }
        }

        const float header_gap = std::round(14.0f * safe_scale);
        float right_total_w = 0.0f;
        if (m.has_status) right_total_w += m.status_block_w;
        if (m.has_close) {
            if (right_total_w > 0.0f) right_total_w += std::round(8.0f * safe_scale);
            right_total_w += m.close_btn_sz;
        }

        if (m.has_tab && right_total_w > 0.0f) {
            m.header_min_inner_w = m.tab_inner_w + header_gap + right_total_w;
        } else if (m.has_tab) {
            m.header_min_inner_w = m.tab_inner_w;
        } else {
            m.header_min_inner_w = right_total_w;
        }

        const float tab_adv    = m.has_tab    ? (m.tab_h + std::round(8.5f * safe_scale))          : 0.0f;
        const float status_adv = m.has_status ? (m.status_block_h + std::round(6.0f * safe_scale)) : 0.0f;
        const float close_adv  = m.has_close  ? (m.close_btn_sz + std::round(6.0f * safe_scale))   : 0.0f;
        m.advance_y = (std::max)(tab_adv, (std::max)(status_adv, close_adv));
        return m;
    }

    inline bool DrawInfoCardHeader(const InfoCardStyle& style,
                                   const HeaderMetrics& m,
                                   float card_inner_w,
                                   float scale) {
        bool close_clicked = false;
        if (!m.has_tab && !m.has_status && !m.has_close) {
            return false;
        }

        const float safe_scale = (scale > 0.0f) ? scale : 1.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 win_min = ImGui::GetWindowPos();
        const ImVec2 content_origin = ImGui::GetCursorScreenPos();
        // Honor live card_inner_w directly when positive so right-aligned status pill, subtext,
        // and [X] stay strictly inside the actual window border even when viewport-clamped.
        // Intrinsic header_min_inner_w is still reserved via Dummy() and DC.CursorMaxPos.x below.
        const float eff_inner_w = (card_inner_w > 0.0f) ? card_inner_w : m.header_min_inner_w;
        const float right_edge_x = content_origin.x + eff_inner_w;
        const bool is_light_card = IsColorLight(style.bg_color);

        // Close-only interactive card (no folder-tab header): tuck [X] cleanly in top-right corner
        if (!m.has_tab && !m.has_status && m.has_close) {
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            ImGuiWindow* cur_win = ImGui::GetCurrentWindow();
            const float saved_max_x = cur_win ? cur_win->DC.CursorMaxPos.x : 0.0f;
#endif
            const ImVec2 btn_pos(std::floor(right_edge_x - m.close_btn_sz), std::floor(content_origin.y));
            ImGui::SetCursorScreenPos(btn_pos);
            close_clicked = ImGui::InvisibleButton("##imgee_ic_close", ImVec2(m.close_btn_sz, m.close_btn_sz));
            const bool hov  = ImGui::IsItemHovered();
            const bool held = ImGui::IsItemActive();
            if (hov) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            if (dl) {
                const ImVec2 b_min = ImGui::GetItemRectMin();
                const ImVec2 b_max = ImGui::GetItemRectMax();
                if (hov || held) {
                    const ImVec4 hcol = is_light_card
                        ? ImVec4(0.0f, 0.0f, 0.0f, held ? 0.18f : 0.10f)
                        : ImVec4(1.0f, 1.0f, 1.0f, held ? 0.22f : 0.12f);
                    dl->AddRectFilled(b_min, b_max, ImGui::GetColorU32(hcol), std::round(3.0f * safe_scale));
                }
                ImVec4 xcol = style.text_color;
                xcol.w *= hov ? 0.98f : 0.70f;
                DrawCloseXGlyph(dl, ImVec2((b_min.x + b_max.x) * 0.5f, (b_min.y + b_max.y) * 0.5f),
                                m.close_btn_sz, ImGui::GetColorU32(xcol));
            }
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            // Keep right-aligned [X] from feeding previous frame's window width back into AlwaysAutoResize
            if (cur_win) {
                cur_win->DC.CursorMaxPos.x = (std::max)(saved_max_x, content_origin.x + m.header_min_inner_w);
            }
#endif
            ImGui::SetCursorScreenPos(content_origin);
            return close_clicked;
        }

        const InfoCardHeader& hdr = style.header;
        ImFont* base_font   = ImGui::GetFont();
        ImFont* bold_font   = (GetBoldFontResolver() != nullptr) ? GetBoldFontResolver()() : nullptr;
        if (!bold_font) bold_font = base_font;
        ImFont* italic_font = (GetItalicFontResolver() != nullptr) ? GetItalicFontResolver()() : nullptr;
        if (!italic_font) italic_font = base_font;

        const float eff_px      = ImGui::GetFontSize();
        const float eff_bold_px = eff_px;
        const float eff_sub_px  = (std::max)(9.5f, eff_px * 0.78f);

        // 1. Filleted folder-tab background + continuous curved shoulder border
        if (m.has_tab && dl) {
            const float tab_right_x = content_origin.x + m.tab_inner_w;
            const float tab_bot_y   = content_origin.y + m.tab_h;
            const float win_r       = ImGui::GetStyle().WindowRounding;
            float fillet_r          = (win_r > 1.0f) ? win_r : (6.0f * safe_scale);
            fillet_r = (std::min)(fillet_r, (std::min)((tab_right_x - win_min.x) * 0.45f,
                                                       (tab_bot_y - win_min.y) * 0.45f));

            const ImVec4 tab_bd = (hdr.tab_border_color.w > 0.0f) ? hdr.tab_border_color : style.border_color;
            const ImVec4 tab_bg = (hdr.tab_bg_color.w > 0.0f)
                ? hdr.tab_bg_color
                : LerpColor(style.bg_color, tab_bd, is_light_card ? 0.17f : 0.24f, 1.0f);

            AddRectFilledTabCornersCompat(
                dl,
                ImVec2(win_min.x + 0.5f, win_min.y + 0.5f),
                ImVec2(tab_right_x, tab_bot_y),
                ImGui::GetColorU32(tab_bg),
                fillet_r);

            dl->PathClear();
            dl->PathLineTo(ImVec2(win_min.x + 0.5f, tab_bot_y));
            dl->PathArcTo(ImVec2(tab_right_x - fillet_r, tab_bot_y - fillet_r),
                          fillet_r, 3.14159265f * 0.5f, 0.0f, 12);
            dl->PathLineTo(ImVec2(tab_right_x, win_min.y + 0.5f));
            PathStrokeCompat(dl, ImGui::GetColorU32(tab_bd), (std::max)(1.0f, 1.5f * safe_scale));

            // Render tab contents: [badge_text] [icon_name] [title]
            const float gap_inline = std::round(6.0f * safe_scale);
            const float row_mid_y  = content_origin.y + (m.tab_h - std::round(5.0f * safe_scale)) * 0.5f;
            float cx = content_origin.x;

            if (!hdr.badge_text.empty() && m.badge_w > 0.0f) {
                const ImVec4 b_bg = (hdr.badge_bg.w > 0.0f) ? hdr.badge_bg : ImVec4(0.145f, 0.388f, 0.922f, 1.0f);
                const ImVec4 b_fg = (hdr.badge_fg.w > 0.0f) ? hdr.badge_fg : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                const float by0 = std::floor(row_mid_y - m.badge_h * 0.5f);
                dl->AddRectFilled(ImVec2(cx, by0), ImVec2(cx + m.badge_w, by0 + m.badge_h),
                                  ImGui::GetColorU32(b_bg), std::round(3.0f * safe_scale));
                const float b_font_px = eff_bold_px * 0.90f;
                const ImVec2 tsz = bold_font->CalcTextSizeA(b_font_px, FLT_MAX, -1.0f,
                                                            hdr.badge_text.c_str(),
                                                            hdr.badge_text.c_str() + hdr.badge_text.size());
                dl->AddText(bold_font, b_font_px,
                            ImVec2(std::floor(cx + (m.badge_w - tsz.x) * 0.5f),
                                   std::floor(by0 + (m.badge_h - tsz.y) * 0.5f)),
                            ImGui::GetColorU32(b_fg),
                            hdr.badge_text.c_str(), hdr.badge_text.c_str() + hdr.badge_text.size());
                cx += m.badge_w;
            }

            if (!hdr.icon_name.empty() && m.icon_w > 0.0f) {
                if (cx > content_origin.x) cx += gap_inline;
                if (IconDrawFn dfn = GetIconDrawFn()) {
                    const float iy0 = std::floor(row_mid_y - m.icon_sz * 0.5f);
                    dfn(dl, ImVec2(cx, iy0), m.icon_sz, ImGui::GetColorU32(style.text_color),
                        hdr.icon_name.c_str(), nullptr);
                }
                cx += m.icon_w;
            }

            if (!hdr.title.empty()) {
                if (cx > content_origin.x) cx += gap_inline;
                const float ty0 = std::floor(row_mid_y - m.title_sz.y * 0.5f);
                dl->AddText(bold_font, eff_bold_px, ImVec2(cx, ty0),
                            ImGui::GetColorU32(style.text_color),
                            hdr.title.c_str(), hdr.title.c_str() + hdr.title.size());
            }
        }

        // 2. Top-right close button (if InfoBox) + status pill & subtext
        float right_cursor_x = right_edge_x;
        if (m.has_close) {
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            ImGuiWindow* cur_win = ImGui::GetCurrentWindow();
            const float saved_max_x = cur_win ? cur_win->DC.CursorMaxPos.x : 0.0f;
#endif
            const ImVec2 btn_pos(std::floor(right_cursor_x - m.close_btn_sz), std::floor(content_origin.y));
            ImGui::SetCursorScreenPos(btn_pos);
            close_clicked = ImGui::InvisibleButton("##imgee_ic_close", ImVec2(m.close_btn_sz, m.close_btn_sz));
            const bool hov  = ImGui::IsItemHovered();
            const bool held = ImGui::IsItemActive();
            if (hov) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            if (dl) {
                const ImVec2 b_min = ImGui::GetItemRectMin();
                const ImVec2 b_max = ImGui::GetItemRectMax();
                if (hov || held) {
                    const ImVec4 hcol = is_light_card
                        ? ImVec4(0.0f, 0.0f, 0.0f, held ? 0.18f : 0.10f)
                        : ImVec4(1.0f, 1.0f, 1.0f, held ? 0.22f : 0.12f);
                    dl->AddRectFilled(b_min, b_max, ImGui::GetColorU32(hcol), std::round(3.0f * safe_scale));
                }
                ImVec4 xcol = style.text_color;
                xcol.w *= hov ? 0.98f : 0.70f;
                DrawCloseXGlyph(dl, ImVec2((b_min.x + b_max.x) * 0.5f, (b_min.y + b_max.y) * 0.5f),
                                m.close_btn_sz, ImGui::GetColorU32(xcol));
            }
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            // Keep right-aligned [X] from feeding previous frame's window width back into AlwaysAutoResize
            if (cur_win) {
                cur_win->DC.CursorMaxPos.x = (std::max)(saved_max_x, content_origin.x + m.header_min_inner_w);
            }
#endif
            right_cursor_x -= (m.close_btn_sz + std::round(8.0f * safe_scale));
        }

        if (m.has_status && dl) {
            const ImVec4 s_bg = (hdr.right_status_bg.w > 0.0f)
                ? hdr.right_status_bg
                : (is_light_card ? ImVec4(0.28f, 0.36f, 0.46f, 1.0f) : ImVec4(0.24f, 0.34f, 0.46f, 1.0f));
            const ImVec4 s_fg = (hdr.right_status_fg.w > 0.0f)
                ? hdr.right_status_fg
                : ImVec4(0.96f, 0.98f, 1.00f, 1.0f);
            const float px0 = std::floor(right_cursor_x - m.status_pill_w);
            const float py0 = std::floor(content_origin.y - 1.0f * safe_scale);
            dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + m.status_pill_w, py0 + m.status_pill_h),
                              ImGui::GetColorU32(s_bg), m.status_pill_h * 0.5f);
            const float p_font_px = eff_bold_px * 0.85f;
            const ImVec2 psz = bold_font->CalcTextSizeA(p_font_px, FLT_MAX, -1.0f,
                                                        hdr.right_status_badge.c_str(),
                                                        hdr.right_status_badge.c_str() + hdr.right_status_badge.size());
            dl->AddText(bold_font, p_font_px,
                        ImVec2(std::floor(px0 + (m.status_pill_w - psz.x) * 0.5f),
                               std::floor(py0 + (m.status_pill_h - psz.y) * 0.5f)),
                        ImGui::GetColorU32(s_fg),
                        hdr.right_status_badge.c_str(),
                        hdr.right_status_badge.c_str() + hdr.right_status_badge.size());

            if (!hdr.right_status_subtext.empty()) {
                ImVec4 sub_col = style.text_color;
                sub_col.w *= 0.65f;
                const float sx0 = std::floor(right_cursor_x - m.subtext_sz.x);
                const float sy0 = std::floor(py0 + m.status_pill_h + 1.5f * safe_scale);
                dl->AddText(italic_font, eff_sub_px, ImVec2(sx0, sy0),
                            ImGui::GetColorU32(sub_col),
                            hdr.right_status_subtext.c_str(),
                            hdr.right_status_subtext.c_str() + hdr.right_status_subtext.size());
            }
        }

        // 3. Reserve only intrinsic header minimum width & vertical breathing room below header
        //    (never eff_inner_w, which would feed prior window width back into AlwaysAutoResize)
        const float next_y = content_origin.y + m.advance_y;
        ImGui::SetCursorScreenPos(ImVec2(content_origin.x, next_y));
        ImGui::Dummy(ImVec2(m.header_min_inner_w, 0.0f));
        ImGui::SetCursorScreenPos(ImVec2(content_origin.x, next_y));
        return close_clicked;
    }

    inline void ComputeSmartCardPlacement(const ImVec2& anchor_min,
                                          const ImVec2& anchor_max,
                                          float expected_w,
                                          float expected_h,
                                          float scale,
                                          bool prefer_cursor_offset,
                                          InfoCardState& state,
                                          ImVec2& out_pos,
                                          ImVec2& out_pivot) {
        const ImVec2 display_size = ImGui::GetIO().DisplaySize;
        const float kEdgePad = 10.0f;
        if (display_size.x > 60.0f && expected_w > display_size.x - 25.0f) {
            expected_w = (std::max)(35.0f, display_size.x - 25.0f);
        }
        if (display_size.y > 45.0f && expected_h > display_size.y - 25.0f) {
            expected_h = (std::max)(20.0f, display_size.y - 25.0f);
        }

        auto clampAxis = [](float preferred_min, float card_span, float disp_span, float pad) -> float {
            const float max_min = (std::max)(pad, disp_span - card_span - pad);
            if (preferred_min < pad) return pad;
            if (preferred_min > max_min) return max_min;
            return preferred_min;
        };

        out_pivot = ImVec2(0.0f, 0.0f);

        if (prefer_cursor_offset) {
            const float gap_pos = 15.0f * scale;
            const float gap_neg = 6.0f * scale;
            const float y_below_top  = anchor_min.y + gap_pos;
            const float y_above_bot  = anchor_min.y - gap_neg;
            const float x_right_left = anchor_min.x + gap_pos;
            const float x_left_right = anchor_min.x - gap_neg;

            if (expected_w <= 0.0f || expected_h <= 0.0f) {
                out_pos = ImVec2(x_right_left, y_below_top);
            } else {
                const float space_below = display_size.y - kEdgePad - y_below_top;
                const float space_above = y_above_bot - kEdgePad;
                const float space_right = display_size.x - kEdgePad - x_right_left;
                const float space_left  = x_left_right - kEdgePad;

                const bool fits_below = (space_below >= expected_h);
                const bool fits_above = (space_above >= expected_h);
                const bool fits_right = (space_right >= expected_w);
                const bool fits_left  = (space_left  >= expected_w);
                const bool y_clear    = fits_below || fits_above;
                const bool x_clear    = fits_right || fits_left;

                if (x_clear && y_clear) {
                    if (fits_below) {
                        out_pos.y   = y_below_top;
                        out_pivot.y = 0.0f;
                    } else {
                        out_pos.y   = y_above_bot;
                        out_pivot.y = 1.0f;
                    }
                    if (fits_right) {
                        out_pos.x   = x_right_left;
                        out_pivot.x = 0.0f;
                    } else {
                        out_pos.x   = x_left_right;
                        out_pivot.x = 1.0f;
                    }
                } else if (x_clear && !y_clear) {
                    // Tall card: stay cleanly beside cursor on X and clamp Y onscreen near cursor
                    if (fits_right) {
                        out_pos.x   = x_right_left;
                        out_pivot.x = 0.0f;
                    } else {
                        out_pos.x   = x_left_right;
                        out_pivot.x = 1.0f;
                    }
                    out_pos.y   = clampAxis(anchor_min.y - expected_h * 0.25f, expected_h, display_size.y, kEdgePad);
                    out_pivot.y = 0.0f;
                } else if (y_clear && !x_clear) {
                    // Wide card: stay cleanly above/below cursor on Y and clamp X onscreen near cursor
                    if (fits_below) {
                        out_pos.y   = y_below_top;
                        out_pivot.y = 0.0f;
                    } else {
                        out_pos.y   = y_above_bot;
                        out_pivot.y = 1.0f;
                    }
                    out_pos.x   = clampAxis(anchor_min.x - expected_w * 0.25f, expected_w, display_size.x, kEdgePad);
                    out_pivot.x = 0.0f;
                } else {
                    // Neither axis fits completely clear of cursor: pick the side with least overflow
                    // while anchoring its near edge strictly clear of the cursor (never (10, 10) over cursor).
                    const float ov_below = expected_h - space_below;
                    const float ov_above = expected_h - space_above;
                    const float ov_right = expected_w - space_right;
                    const float ov_left  = expected_w - space_left;

                    int best_side = 0; // 0=below, 1=above, 2=right, 3=left
                    float best_ov = ov_below;
                    if (ov_above < best_ov) { best_ov = ov_above; best_side = 1; }
                    if (ov_right < best_ov) { best_ov = ov_right; best_side = 2; }
                    if (ov_left  < best_ov) { best_ov = ov_left;  best_side = 3; }

                    if (best_side == 0) {
                        out_pos.y   = y_below_top;
                        out_pivot.y = 0.0f;
                        out_pos.x   = clampAxis(anchor_min.x - expected_w * 0.25f, expected_w, display_size.x, kEdgePad);
                        out_pivot.x = 0.0f;
                    } else if (best_side == 1) {
                        out_pos.y   = y_above_bot;
                        out_pivot.y = 1.0f;
                        out_pos.x   = clampAxis(anchor_min.x - expected_w * 0.25f, expected_w, display_size.x, kEdgePad);
                        out_pivot.x = 0.0f;
                    } else if (best_side == 2) {
                        out_pos.x   = x_right_left;
                        out_pivot.x = 0.0f;
                        out_pos.y   = clampAxis(anchor_min.y - expected_h * 0.25f, expected_h, display_size.y, kEdgePad);
                        out_pivot.y = 0.0f;
                    } else {
                        out_pos.x   = x_left_right;
                        out_pivot.x = 1.0f;
                        out_pos.y   = clampAxis(anchor_min.y - expected_h * 0.25f, expected_h, display_size.y, kEdgePad);
                        out_pivot.y = 0.0f;
                    }
                }
            }
        } else {
            // Widget-anchored [anchor_min, anchor_max]: prefer below, then above, then beside
            // (right/left), and finally the larger vertical side strictly clear of the anchor row.
            const float gap         = 4.0f * scale;
            const float y_below_top = anchor_max.y + gap;
            const float y_above_bot = anchor_min.y - gap;
            const float space_below = display_size.y - kEdgePad - y_below_top;
            const float space_above = y_above_bot - kEdgePad;
            const bool  fits_below  = (expected_h <= 0.0f) || (space_below >= expected_h);
            const bool  fits_above  = (expected_h > 0.0f)  && (space_above >= expected_h);

            if (fits_below) {
                out_pos.y   = y_below_top;
                out_pivot.y = 0.0f;
                out_pos.x   = (expected_w > 0.0f)
                    ? clampAxis(anchor_min.x, expected_w, display_size.x, kEdgePad)
                    : (std::max)(kEdgePad, anchor_min.x);
            } else if (fits_above) {
                out_pos.y   = y_above_bot;
                out_pivot.y = 1.0f;
                out_pos.x   = (expected_w > 0.0f)
                    ? clampAxis(anchor_min.x, expected_w, display_size.x, kEdgePad)
                    : (std::max)(kEdgePad, anchor_min.x);
            } else {
                const float x_right_left = anchor_max.x + gap;
                const float x_left_right = anchor_min.x - gap;
                const float space_right  = display_size.x - kEdgePad - x_right_left;
                const float space_left   = x_left_right - kEdgePad;
                const bool  fits_right   = (expected_w > 0.0f) && (space_right >= expected_w);
                const bool  fits_left    = (expected_w > 0.0f) && (space_left  >= expected_w);

                if (fits_right) {
                    out_pos.x   = x_right_left;
                    out_pivot.x = 0.0f;
                    out_pos.y   = clampAxis(anchor_min.y, expected_h, display_size.y, kEdgePad);
                    out_pivot.y = 0.0f;
                } else if (fits_left) {
                    out_pos.x   = x_left_right;
                    out_pivot.x = 1.0f;
                    out_pos.y   = clampAxis(anchor_min.y, expected_h, display_size.y, kEdgePad);
                    out_pivot.y = 0.0f;
                } else {
                    // Neither vertical nor horizontal clears the anchor completely (e.g. full-width row):
                    // keep near edge strictly clear of [anchor_min.y, anchor_max.y] on the roomier vertical side.
                    if (space_below >= space_above) {
                        out_pos.y   = y_below_top;
                        out_pivot.y = 0.0f;
                    } else {
                        out_pos.y   = y_above_bot;
                        out_pivot.y = 1.0f;
                    }
                    out_pos.x = (expected_w > 0.0f)
                        ? clampAxis(anchor_min.x, expected_w, display_size.x, kEdgePad)
                        : (std::max)(kEdgePad, anchor_min.x);
                }
            }
        }

        // One-shot offscreen measurement frame for unmeasured custom cards (zero 1-frame jump!)
        if ((expected_w <= 0.0f || expected_h <= 0.0f) && !state.did_offscreen_measure) {
            out_pos   = ImVec2(-10000.0f, -10000.0f);
            out_pivot = ImVec2(0.0f, 0.0f);
            state.did_offscreen_measure = true;
            state.is_offscreen_frame    = true;
        } else {
            state.is_offscreen_frame = false;
            if (expected_w >= 35.0f && expected_h >= 20.0f) {
                state.did_offscreen_measure = false;
            }
        }
    }

} // namespace InfoCardDetail

inline void InfoCardStyle::ApplyPreset(InfoCardPreset preset) {
    InfoCardDetail::ResolvePresetColors(preset, bg_color, border_color, text_color);
}

inline InfoCardStyle InfoCardStyle::FromPreset(InfoCardPreset preset) {
    InfoCardStyle s;
    s.ApplyPreset(preset);
    return s;
}

// ============================================================================
// Layer A: ImGui::InfoCard (Hermetic Auto-Positioned Card Engine)
// Zero knowledge of hover timers, wiggle latches, or dismissal cooldowns.
// ============================================================================

inline bool BeginInfoCard(const char* window_name,
                          const ImVec2& anchor_min,
                          const ImVec2& anchor_max,
                          const InfoCardStyle& style,
                          InfoCardState& state,
                          ImGuiWindowFlags extra_flags = 0,
                          bool interactive = false,
                          bool prefer_cursor_offset = false,
                          bool show_close_button = false,
                          float seed_inner_width = 0.0f) {
    if (!window_name || !window_name[0]) return false;

    const float scale = (style.font_scale > 0.0f) ? style.font_scale : 1.0f;
    // Integer-snap scaled padding/spacing to eliminate fractional-WindowPadding ImTrunc64 drift at non-100% zoom
    const ImVec2 scaled_padding(
        (std::max)(0.0f, std::round(style.padding.x * scale)),
        (std::max)(0.0f, std::round(style.padding.y * scale)));
    const ImVec2 scaled_item_spacing(
        (std::max)(0.0f, std::round(style.item_spacing.x * scale)),
        (std::max)(0.0f, std::round(style.item_spacing.y * scale)));
    const ImVec2 scaled_frame_padding(
        (std::max)(0.0f, std::round(style.frame_padding.x * scale)),
        (std::max)(0.0f, std::round(style.frame_padding.y * scale)));
    const float scaled_indent_spacing = (std::max)(0.0f, std::round(style.indent_spacing * scale));
    const bool is_dark_on_light = InfoCardDetail::IsColorLight(style.bg_color) &&
                                  !InfoCardDetail::IsColorLight(style.text_color);
    ImFont* target_font = InfoCardDetail::ResolveBaseCardFont(style.font, is_dark_on_light);

    const InfoCardDetail::HeaderMetrics hdr_metrics =
        InfoCardDetail::MeasureInfoCardHeader(style.header, target_font, scale, show_close_button);

    float expected_w = 0.0f;
    float expected_h = 0.0f;
    if (state.perfect_size.x > 0.0f && state.perfect_size.y > 0.0f) {
        float inner_w = state.perfect_size.x;
        if (!style.header.HasContent() && show_close_button) {
            inner_w += hdr_metrics.header_min_inner_w;
        } else {
            inner_w = (std::max)(inner_w, hdr_metrics.header_min_inner_w);
        }
        expected_w = inner_w + scaled_padding.x * 2.0f;
        expected_h = state.perfect_size.y + hdr_metrics.advance_y + scaled_padding.y * 2.0f;
    } else {
        expected_w = (state.last_size.x >= 35.0f) ? state.last_size.x : 0.0f;
        expected_h = (state.last_size.y >= 20.0f) ? state.last_size.y : 0.0f;
    }

    const ImVec2 disp_sz = ImGui::GetIO().DisplaySize;
    if (disp_sz.x > 60.0f && expected_w > disp_sz.x - 25.0f) {
        expected_w = (std::max)(35.0f, disp_sz.x - 25.0f);
    }
    if (disp_sz.y > 45.0f && expected_h > disp_sz.y - 25.0f) {
        expected_h = (std::max)(20.0f, disp_sz.y - 25.0f);
    }

    ImVec2 render_pos(0.0f, 0.0f);
    ImVec2 pivot(0.0f, 0.0f);
    InfoCardDetail::ComputeSmartCardPlacement(
        anchor_min, anchor_max, expected_w, expected_h, scale,
        prefer_cursor_offset, state, render_pos, pivot);

    ImGui::SetNextWindowPos(render_pos, ImGuiCond_Always, pivot);
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
    if (ImGuiWindow* cached_win = ImGui::FindWindowByName(window_name)) {
        cached_win->FontWindowScale = scale;
    }
#endif
    float seed_w = 0.0f;
    if (state.is_offscreen_frame && seed_inner_width > 0.0f) {
        const float eff_seed_inner_w = (!style.header.HasContent() && show_close_button)
            ? (seed_inner_width + hdr_metrics.header_min_inner_w)
            : (std::max)(seed_inner_width, hdr_metrics.header_min_inner_w);
        const float max_disp_w = (std::max)(35.0f, ImGui::GetIO().DisplaySize.x - 25.0f);
        seed_w = (std::min)(max_disp_w, eff_seed_inner_w + scaled_padding.x * 2.0f);
        ImGui::SetNextWindowSize(ImVec2(seed_w, 0.0f), ImGuiCond_Always);
    } else if (expected_w >= 35.0f && expected_h >= 20.0f) {
        ImGui::SetNextWindowSize(ImVec2(expected_w, expected_h), ImGuiCond_Appearing);
    }

    // 100% opaque backdrop even over translucent Glass windows
    ImVec4 card_bg = style.bg_color;
    card_bg.w = 1.0f;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, card_bg);
    ImGui::PushStyleColor(ImGuiCol_PopupBg,  card_bg);
    ImGui::PushStyleColor(ImGuiCol_Border,   style.border_color);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, scaled_padding);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,   scaled_item_spacing);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,  scaled_frame_padding);
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, scaled_indent_spacing);

    ImGuiWindowFlags win_flags =
        ImGuiWindowFlags_Tooltip |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse |
        extra_flags;
    if (!interactive) {
        win_flags |= ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav;
    } else {
        win_flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
        if (state.is_offscreen_frame) {
            win_flags |= ImGuiWindowFlags_NoFocusOnAppearing;
        }
    }

    const bool opened = ImGui::Begin(window_name, nullptr, win_flags);
    (void)opened;
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
    // Z-order layering:
    // - Interactive cards (InfoBox) use ImGuiWindowFlags_Tooltip (Display Layer 1), but
    //   FindHoveredWindowEx() hit-tests g->Windows in reverse order regardless of display layer.
    //   Promote display order when first appearing onscreen, when directly clicked, OR when a
    //   persistent InfoBox (dismiss_on_outside_click = false) was buried under a Layer-0 window
    //   (provided no active popup/modal sits above it). Only promote focus order on initial open
    //   or direct card click so typing in a parent window (e.g. SearchFilterBar) never loses focus.
    // - Non-interactive TimedTooltip popups promote to display front every frame so tooltips
    //   always render on the absolute topmost layer above InfoBoxes and modals.
    if (!state.is_offscreen_frame) {
        if (ImGuiWindow* cur_win = ImGui::GetCurrentWindowRead()) {
            if (cur_win == cur_win->RootWindow) {
                if (interactive) {
                    const bool clicked_card =
                        ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByPopup) &&
                        (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2));
                    bool buried_under_layer0 = false;
                    bool blocked_by_popup    = false;
                    if (ImGuiContext* g = ImGui::GetCurrentContext()) {
                        int my_idx = -1;
                        for (int wi = 0; wi < g->Windows.Size; ++wi) {
                            if (g->Windows[wi] == cur_win) {
                                my_idx = wi;
                                break;
                            }
                        }
                        if (my_idx >= 0) {
                            for (int wi = my_idx + 1; wi < g->Windows.Size; ++wi) {
                                ImGuiWindow* w = g->Windows[wi];
                                if (!w || !(w->Active || w->WasActive) || w != w->RootWindow) {
                                    continue;
                                }
                                if ((w->Flags & ImGuiWindowFlags_Popup) != 0) {
                                    blocked_by_popup = true;
                                } else if ((w->Flags & ImGuiWindowFlags_Tooltip) == 0) {
                                    buried_under_layer0 = true;
                                }
                            }
                        }
                    }
                    if (!state.brought_to_front_onscreen || (buried_under_layer0 && !blocked_by_popup) || clicked_card) {
                        ImGui::BringWindowToDisplayFront(cur_win);
                        if (!state.brought_to_front_onscreen || clicked_card) {
                            ImGui::BringWindowToFocusFront(cur_win);
                        }
                        state.brought_to_front_onscreen = true;
                    }
                } else {
                    ImGui::BringWindowToDisplayFront(cur_win);
                }
            }
        }
    }
#endif
    state.offscreen_clip_pushed = false;
    if (state.is_offscreen_frame) {
        const ImVec2 wpos = ImGui::GetWindowPos();
        const float clip_w = (std::max)(seed_w, 2000.0f);
        ImGui::PushClipRect(wpos, ImVec2(wpos.x + clip_w, wpos.y + 8000.0f), false);
        state.offscreen_clip_pushed = true;
    }
    ImGui::ImGeeCompat::SetWindowFontScale(scale);

    const ImVec4& fg = style.text_color;
    int inner_cols = 0;
    ImGui::PushStyleColor(ImGuiCol_Text,         fg);                                                  ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImVec4(fg.x, fg.y, fg.z, fg.w * 0.62f));              ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_Separator,    fg);                                                  ++inner_cols;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18000)
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg,     InfoCardDetail::LerpColor(card_bg, fg, 0.14f));  ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_TableRowBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));                 ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt,     ImVec4(fg.x, fg.y, fg.z, 0.05f));                ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, ImVec4(fg.x, fg.y, fg.z, 0.38f));                ++inner_cols;
    ImGui::PushStyleColor(ImGuiCol_TableBorderLight,  ImVec4(fg.x, fg.y, fg.z, 0.20f));                ++inner_cols;
#endif
    if (interactive) {
        ImGui::PushStyleColor(ImGuiCol_Button,         InfoCardDetail::LerpColor(card_bg, fg, 0.12f)); ++inner_cols;
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  InfoCardDetail::LerpColor(card_bg, fg, 0.22f)); ++inner_cols;
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   InfoCardDetail::LerpColor(card_bg, fg, 0.30f)); ++inner_cols;
        ImGui::PushStyleColor(ImGuiCol_FrameBg,        InfoCardDetail::LerpColor(card_bg, fg, 0.10f)); ++inner_cols;
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, InfoCardDetail::LerpColor(card_bg, fg, 0.18f)); ++inner_cols;
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  InfoCardDetail::LerpColor(card_bg, fg, 0.26f)); ++inner_cols;
    }
    state.pushed_colors_inner = inner_cols;

    if (target_font) {
        ImGui::ImGeeCompat::PushFont(target_font);
        state.font_pushed = true;
    } else {
        state.font_pushed = false;
    }

    // Use current frame's live window width on all onscreen frames so right-aligned status pills,
    // subtext, and [X] stay strictly inside the actual rendered border (even when settled narrower
    // than pre-measured expected_w or viewport-clamped) with zero 2-frame AlwaysAutoResize ping-pong.
    const float live_win_w = ImGui::GetWindowSize().x;
    float card_inner_w = hdr_metrics.header_min_inner_w;
    if (!state.is_offscreen_frame && live_win_w > scaled_padding.x * 2.0f) {
        card_inner_w = live_win_w - scaled_padding.x * 2.0f;
    } else if (expected_w > scaled_padding.x * 2.0f) {
        card_inner_w = expected_w - scaled_padding.x * 2.0f;
    }
    state.close_button_clicked =
        InfoCardDetail::DrawInfoCardHeader(style, hdr_metrics, card_inner_w, scale);
    return true;
}

inline void EndInfoCard(InfoCardState& state) {
    state.last_window_pos  = ImGui::GetWindowPos();
    state.last_window_size = ImGui::GetWindowSize();

    // Capture true auto-fit size on Frame 0/1 via translation-invariant DC.CursorMaxPos
    // so Frame 1 opens onscreen directly at 100% final width/height with zero jump or flash.
    ImVec2 cur_size = state.last_window_size;
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
    if (state.is_offscreen_frame || cur_size.x < 35.0f || cur_size.y < 20.0f || state.last_size.x <= 0.0f || state.last_size.y <= 0.0f) {
        if (ImGuiWindow* cur_win = ImGui::GetCurrentWindowRead()) {
            const ImVec2 measured(
                std::ceil((cur_win->DC.CursorMaxPos.x - cur_win->Pos.x) + cur_win->WindowPadding.x),
                std::ceil((cur_win->DC.CursorMaxPos.y - cur_win->Pos.y) + cur_win->WindowPadding.y));
            if (measured.x >= 35.0f && measured.y >= 20.0f) {
                cur_size = measured;
            }
        }
    }
#endif
    if (cur_size.x >= 35.0f && cur_size.y >= 20.0f) {
        state.last_size = cur_size;
    }
    if (state.font_pushed) {
        ImGui::PopFont();
        state.font_pushed = false;
    }
    if (state.pushed_colors_inner > 0) {
        ImGui::PopStyleColor(state.pushed_colors_inner);
        state.pushed_colors_inner = 0;
    }
    if (state.offscreen_clip_pushed) {
        ImGui::PopClipRect();
        state.offscreen_clip_pushed = false;
    }
    state.is_offscreen_frame = false;
    ImGui::End();
    ImGui::PopStyleVar(4);   // WindowPadding, ItemSpacing, FramePadding, IndentSpacing
    ImGui::PopStyleColor(3); // WindowBg, PopupBg, Border
}

namespace TimedTooltip {

    enum TooltipFontScalePolicy {
        TooltipFontScale_Damped = 0,    // Default: Open-sky 1.0x floor + upper dampening curve
        TooltipFontScale_FixedChrome,   // Strategy A: Strictly 1.0x baseline (monitor DPI only)
        TooltipFontScale_LinearInherit  // Legacy 1:1 coupling (SetWindowFontScale(S_win))
    };

    inline TooltipFontScalePolicy& GetDefaultFontScalePolicy() {
        static TooltipFontScalePolicy s_DefaultPolicy = TooltipFontScale_Damped;
        return s_DefaultPolicy;
    }
    inline void SetDefaultFontScalePolicy(TooltipFontScalePolicy policy) {
        GetDefaultFontScalePolicy() = policy;
    }
    inline void SetFontScalePolicy(TooltipFontScalePolicy policy) {
        SetDefaultFontScalePolicy(policy);
    }

    struct TooltipFontScaleConfig {
        TooltipFontScalePolicy Policy = TooltipFontScale_Damped;
        float RelativeMultiplier = 1.0f; // Multiplies policy scale; floored at 0.75x
        float AbsoluteOverride = 0.0f;   // 0.0f = auto; >0.0f = bypasses curve, clamped to [0.75f, 2.25f]
    };

    inline float CalculateEffectiveTooltipFontScale(float window_scale, const TooltipFontScaleConfig& cfg) {
        // Channel 2: Emphatic Absolute Override (CSS !important)
        if (cfg.AbsoluteOverride > 0.0f) {
            return ImClamp(cfg.AbsoluteOverride, 0.75f, 2.25f);
        }

        // Channel 1: Policy Resolution
        float base_scale = 1.0f;
        switch (cfg.Policy) {
            case TooltipFontScale_FixedChrome:
                base_scale = 1.0f;
                break;
            case TooltipFontScale_LinearInherit:
                base_scale = window_scale;
                break;
            case TooltipFontScale_Damped:
            default:
                if (window_scale <= 1.0f) {
                    // Gentle downscale ease (slope 0.18) with a protective 0.90x floor so small text never becomes microprint:
                    base_scale = ImClamp(1.0f + 0.18f * (window_scale - 1.0f), 0.90f, 1.0f);
                } else {
                    // Sub-linear upper ramp (slope 0.55) with responsive mid-range punch and extended 1.65x ceiling:
                    base_scale = ImClamp(1.0f + 0.55f * (window_scale - 1.0f), 1.0f, 1.65f);
                }
                break;
        }

        // Apply Relative Multiplier with legibility protection
        float final_scale = base_scale * cfg.RelativeMultiplier;
        return ImMax(final_scale, 0.75f); // Guard against accidental microprint
    }

    struct TooltipConfig {
        int hover_delay_cycles = 25;      // Low Watermark: Cycles before appearing (~0.4s at 60fps; < 0 disables hover trigger for click-only tooltips; 0..5 defensively clamps to 6)
        int max_display_cycles = 504;     // High Watermark: Cycles before auto-hiding (< 0 disables auto-hide)
        int grace_period_cycles = 12;     // Forgiveness cycles for slipping off the widget
        float size_skew_multiplier = 0.5f;// Add extra cycles per pixel of height for massive manuals
        bool enable_wiggle_latch = true;  // Keep alive if mouse wiggles
        bool suppress_after_interaction = true; // Suppress hover re-trigger after click/drag/wheel/typing until unhover + cooldown
        float dismiss_cooldown_sec = 5.0f;      // Per-widget seconds (ImGui::GetTime()) after last active interaction/release before passive hover re-arms (<= 0.0f re-arms immediately on unhover)
        bool pin_click_toggled_tooltips = true; // Apply click_pin_timeout_multiplier to click-toggled tooltips (still bounded by adaptive timeout & 60s wall-clock cap)
        float click_pin_timeout_multiplier = 2.0f; // Multiplier on adaptive max_display_cycles for click-toggled tooltips when pin_click_toggled_tooltips is true (clamped >= 1.0f)
        
        float default_wrap_width = 360.0f;// Target comfortable sticky-note width (360.0f; short text shrink-wraps)
        float min_wrap_width = 240.0f;    // Minimum constraint before forced truncation/overflow
        float max_wrap_width = 600.0f;    // Upper ceiling for wide manuals/tables
        ImVec2 padding = ImVec2(8.0f, 6.0f);                     // Compact internal padding around tooltip text
        ImVec2 item_spacing = ImVec2(4.0f, 0.0f);                // Tight vertical line pitch (matches native font leading)
        ImVec2 frame_padding = ImVec2(2.0f, 1.0f);               // Compact frame padding
        float indent_spacing = 20.0f;                            // Isolated standard indent spacing
        float bullet_spacing = 4.0f;                             // Gap between bullet glyph and text (default 4.0f)
        
        // Font scaling channels (v2.4 RFC):
        TooltipFontScalePolicy font_scale_policy = TooltipFontScale_Damped; // Policy: Damped (default), FixedChrome, or LinearInherit
        float font_scale_multiplier = 1.0f;                                // Channel 1: Relative multiplier (floored at 0.90x safety floor)
        float font_scale = 0.0f;                                           // Channel 2: 0.0f = auto / damped; >0.0f = AbsoluteOverride [0.75f, 2.25f]
        ImFont* font = nullptr;                                            // Custom font for tooltip overlay window (if nullptr, resolves base Regular/Default UI font)
        
        ImVec4 bg_color = ImVec4(1.0f, 0.95f, 0.6f, 1.0f);      // Yellow Sticky Note (100% opaque)
        ImVec4 border_color = ImVec4(0.8f, 0.75f, 0.4f, 1.0f);   // Slightly darker border
        ImVec4 text_color = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);      // Black text
        InfoCardHeader header;                                   // Optional filleted folder-tab card header

        void SetBgColor(ImU32 col) { bg_color = ColorConvertU32ToFloat4(col); }
        void SetBorderColor(ImU32 col) { border_color = ColorConvertU32ToFloat4(col); }
        void SetTextColor(ImU32 col) { text_color = ColorConvertU32ToFloat4(col); }

        void ApplyPreset(InfoCardPreset preset) {
            InfoCardDetail::ResolvePresetColors(preset, bg_color, border_color, text_color);
        }
        static TooltipConfig FromPreset(InfoCardPreset preset) {
            TooltipConfig cfg;
            cfg.ApplyPreset(preset);
            return cfg;
        }

        TooltipFontScaleConfig GetFontScaleConfig() const {
            TooltipFontScaleConfig cfg;
            cfg.Policy = font_scale_policy;
            cfg.RelativeMultiplier = font_scale_multiplier;
            cfg.AbsoluteOverride = font_scale;
            return cfg;
        }
        void SetFontScaleConfig(const TooltipFontScaleConfig& cfg) {
            font_scale_policy = cfg.Policy;
            font_scale_multiplier = cfg.RelativeMultiplier;
            font_scale = cfg.AbsoluteOverride;
        }
    };

    inline const TooltipConfig*& GetDefaultTooltipConfig() {
        static const TooltipConfig* s_DefaultConfig = nullptr;
        return s_DefaultConfig;
    }
    inline void SetDefaultTooltipConfig(const TooltipConfig* config) {
        GetDefaultTooltipConfig() = config;
    }

    // Returns a reference to the active TooltipConfig:
    // If a global config was set via SetDefaultTooltipConfig(), returns that.
    // Otherwise, returns the built-in default configuration.
    inline const TooltipConfig& GetCurrentTooltipConfig() {
        const TooltipConfig* config = GetDefaultTooltipConfig();
        if (config) return *config;
        static const TooltipConfig s_BuiltinDefaultConfig;
        return s_BuiltinDefaultConfig;
    }

    // Direct convenience helper to get an editable copy of the current configuration:
    // e.g. TooltipConfig wideConfig = ImGui::TimedTooltip::GetConfig();
    inline TooltipConfig GetConfig() {
        return GetCurrentTooltipConfig();
    }

    namespace Detail {
        typedef ImFont* (*BaseFontResolverFn)();

        inline bool IsActiveItemTypingText(ImGuiID target_id = 0) {
            if (!GImGui || GImGui->ActiveId == 0) return false;
            if (target_id != 0 && GImGui->ActiveId != target_id) return false;
            return ImGui::GetIO().WantTextInput || (GImGui->InputTextState.ID == GImGui->ActiveId);
        }

        // Queries implicit hover on the preceding item while preserving hover continuity across
        // multi-frame clicks on non-ButtonBehavior items (such as Badge / Kbd) where Dear ImGui
        // assigns ActiveId = CurrentWindow->MoveId at end-of-frame on mouse-down.
        inline bool IsTooltipTargetItemHovered() {
            if (ImGui::IsItemActive() && IsActiveItemTypingText(ImGui::GetItemID())) {
                return false;
            }
            ImGuiHoveredFlags flags = ImGuiHoveredFlags_None;
            if (GImGui && GImGui->CurrentWindow && GImGui->ActiveId != 0 && GImGui->ActiveId == GImGui->CurrentWindow->MoveId) {
                flags |= ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
            }
            return ImGui::IsItemHovered(flags);
        }

        inline BaseFontResolverFn& GetBaseFontResolver() {
            return InfoCardDetail::GetBaseFontResolver();
        }

        // Resolves the isolated base font for tooltips so transient caller PushFont(...) scopes
        // (such as compact toolbar footers) never shrink tooltip body text relative to inline roles.
        // Auto-selects registered ImFontRole::Medium on light surfaces with dark ink (StickyNote / InfoNote).
        inline ImFont* ResolveBaseTooltipFont(const TooltipConfig* config = nullptr) {
            if (config && config->font) {
                return config->font;
            }
            const bool is_dark_on_light = config
                ? (InfoCardDetail::IsColorLight(config->bg_color) && !InfoCardDetail::IsColorLight(config->text_color))
                : true; // Default TooltipConfig is StickyNote (dark ink on warm yellow)
            return InfoCardDetail::ResolveBaseCardFont(nullptr, is_dark_on_light);
        }

        // Converts ImGui::GetIO().DeltaTime into 60-Hz reference cycles, clamping huge
        // pause/loading spikes to 0.10s (6 reference cycles) so hover delays, grace windows,
        // display timeouts, and click-pin durations stay identical at 20, 60, and 144 FPS.
        inline float GetClampedFrameCycles(const ImGuiIO& io) {
            constexpr float kRefFps     = 60.0f;
            constexpr float kMaxFrameDt = 0.1f;
            const float raw_dt = io.DeltaTime;
            const float clamped_dt = (raw_dt > 0.0f)
                ? ((raw_dt > kMaxFrameDt) ? kMaxFrameDt : raw_dt)
                : (1.0f / kRefFps);
            return clamped_dt * kRefFps;
        }

        inline float GetFontNativePixelSize(const ImFont* font) {
            if (!font) return 0.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
            if (font->LegacySize > 0.0f) return font->LegacySize;
#else
            if (font->FontSize > 0.0f) return font->FontSize;
#endif
            return 0.0f;
        }
        inline std::map<ImGuiContext*, std::vector<ImGuiID>>& GetActiveTooltipIdStackMap() {
            static std::map<ImGuiContext*, std::vector<ImGuiID>> s_ActiveIdStacks;
            return s_ActiveIdStacks;
        }

        // Internal default-priority scope so built-in widget tooltips (e.g. CopyButton,
        // ResetButton) yield automatically whenever a caller attaches a trailing TimedTooltip
        // to the same item ID -- zero public signature changes required.
        inline bool& IsDefaultTooltipScopeActive() {
            static bool s_Active = false;
            return s_Active;
        }

        struct ScopedDefaultTooltip {
            bool prev;
            explicit ScopedDefaultTooltip(bool enable = true) : prev(IsDefaultTooltipScopeActive()) {
                if (enable) IsDefaultTooltipScopeActive() = true;
            }
            ~ScopedDefaultTooltip() {
                IsDefaultTooltipScopeActive() = prev;
            }
        };
    } // namespace Detail

    // Resolves the active font scale using the v2.4 Open-Sky Damped Curve & Two-Channel Override system:
    inline float GetActiveFontScale(const TooltipConfig* config = nullptr) {
        float global_font_scale = 1.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        if (GImGui) {
            global_font_scale = GImGui->Style.FontScaleMain * GImGui->Style.FontScaleDpi;
        }
#else
        if (ImGui::GetIO().FontGlobalScale > 0.0f) {
            global_font_scale = ImGui::GetIO().FontGlobalScale;
        }
#endif
        if (global_font_scale <= 0.0f) global_font_scale = 1.0f;

        // Compute pure local window zoom (dividing out global_font_scale and ambient native pixel size)
        // so SetWindowFontScale(scale) on the tooltip window never double-counts global DPI/UI scaling
        // or inflates 16px+ base fonts against a hardcoded 14px denominator.
        float window_scale = 1.0f;
        if (GImGui && GImGui->Font) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            float ambient_native = (GImGui->FontSizeBase > 0.0f) ? GImGui->FontSizeBase : Detail::GetFontNativePixelSize(GImGui->Font);
#else
            float ambient_native = Detail::GetFontNativePixelSize(GImGui->Font);
#endif
            float cur_font_size = ImGui::GetFontSize();
            if (ambient_native > 0.0f && cur_font_size > 0.0f) {
                window_scale = cur_font_size / (ambient_native * global_font_scale);
            }
        }
        if (window_scale <= 0.0f) window_scale = 1.0f;

        TooltipFontScaleConfig cfg;
        cfg.Policy = GetDefaultFontScalePolicy();
        if (config) {
            cfg.Policy = config->font_scale_policy;
            cfg.RelativeMultiplier = config->font_scale_multiplier;
            cfg.AbsoluteOverride = config->font_scale;
        }
        return CalculateEffectiveTooltipFontScale(window_scale, cfg);
    }

    struct TooltipState {
        int hover_cycles = 0;
        int unhover_grace_cycles = 0;
        int display_cycles = 0;
        float hover_elapsed_cycles = 0.0f;         // Framerate-independent 60-Hz equivalent hover dwell
        float unhover_grace_elapsed_cycles = 0.0f; // Framerate-independent 60-Hz equivalent unhover grace
        float display_elapsed_cycles = 0.0f;       // Framerate-independent 60-Hz equivalent display duration

        inline void ResetHoverCycles() {
            hover_cycles = 0;
            hover_elapsed_cycles = 0.0f;
        }
        inline void ResetGraceCycles() {
            unhover_grace_cycles = 0;
            unhover_grace_elapsed_cycles = 0.0f;
        }
        inline void ResetDisplayCycles() {
            display_cycles = 0;
            display_elapsed_cycles = 0.0f;
        }
        inline void SetHoverCyclesExact(int cycles) {
            hover_cycles = cycles;
            hover_elapsed_cycles = static_cast<float>(cycles);
        }
        ImVec2 last_mouse_pos = ImVec2(-1, -1);
        ImVec2 locked_mouse_pos = ImVec2(-1, -1);
        ImVec2 locked_pos = ImVec2(-1, -1);
        ImVec2 last_size = ImVec2(0, 0);
        ImVec2 perfect_size = ImVec2(0, 0);
        float cached_wrap_width = 0.0f; // Resolved effective wrap width cached per text/scale for Frame 2+ parity
        float last_scale = 1.0f;
        ImGuiID last_text_hash = 0;
        bool is_displayed = false;
        bool is_cooldown = false; // Prevents reappearing if they remain perfectly still after auto-hide
        bool manual_trigger = false; // Set by click-to-toggle so hover_delay_cycles < 0 (click-only) opens cleanly
        bool pinned_by_click = false; // True when opened via click-to-toggle; survives unhover / (-FLT_MAX) cursor clear
        bool opening_click_held = false; // True while LMB remains held from the opening click; guards against VR trigger-release tremor
        int opened_frame = -1;        // Frame count when displayed, so same-frame click never self-dismisses
        double opened_time = -1e9;    // ImGui::GetTime() when displayed, for framerate-independent wall-clock safety cap
        bool dismissed_until_unhover = false; // Latched on widget interaction / click-dismiss until pointer leaves widget
        double last_interaction_time = -1e9;  // ImGui::GetTime() of most recent active interaction / click-dismiss
        int last_interacted_frame = -1;       // Frame count of most recent MarkItemInteracted / click / interaction latch
        ImGuiID suppressed_text_hash = 0;     // Text hash latched at interaction/dismiss; changing text bypasses dismiss_cooldown_sec
        ImGuiID last_input_active_id = 0;     // Tracks focused InputText ID for typing-dismissal detection
        float last_input_cursor_anim = 0.0f;  // Tracks InputTextState.CursorAnim to detect CursorAnimReset() after InputText consumes chars
        bool font_pushed = false;
        int card_pushed_colors_inner = 0;
        bool did_offscreen_measure = false; // One-shot guard for Frame-1 offscreen sizing of custom BeginStationaryTooltip cards
        bool card_is_offscreen_frame = false;
        bool card_offscreen_clip_pushed = false;
        int last_frame_updated = 0;
        ImGuiContext* last_context_updated = nullptr;
        int last_ticked_frame = -1;
        int last_rendered_frame = -1;
        int caller_override_frame = -1;
        bool last_call_was_default = false;
    };

    inline ImGuiID& GetActiveTooltipID() {
        // Use ImGui's global state storage to guarantee a single mutex across all Translation Units!
        // We use a hardcoded integer key (0x71701337) because ImGui::GetID() hashes based on the UI stack!
        // If we used GetID(), tooltips inside groups would generate different Mutex keys!
        static ImGuiID s_FallbackID = 0;
        ImGuiContext* ctx = ImGui::GetCurrentContext();
        if (!ctx || !ctx->CurrentWindow) return s_FallbackID;
        return *(ImGuiID*)ImGui::GetStateStorage()->GetIntRef(0x71701337, 0);
    }

    inline std::unordered_map<ImGuiID, TooltipState>& GetTooltipStateMap() {
        static std::unordered_map<ImGuiContext*, std::unordered_map<ImGuiID, TooltipState>> s_PerContextTooltipStates;
        return s_PerContextTooltipStates[ImGui::GetCurrentContext()];
    }

    // Forcefully dismisses the currently active tooltip (useful for UI state changes/loading screens)
    inline void ClearActiveTooltip() {
        ImGuiID active_id = GetActiveTooltipID();
        auto& state_map = GetTooltipStateMap();
        if (active_id != 0) {
            TooltipState& state = state_map[active_id];
            state.is_displayed = false;
            state.did_offscreen_measure = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            state.ResetHoverCycles();
            state.ResetGraceCycles();
            state.ResetDisplayCycles();
            state.is_cooldown = false;
            state.manual_trigger = false;
            GetActiveTooltipID() = 0;
        }
        for (auto& kv : state_map) {
            if (kv.second.is_displayed || kv.second.hover_cycles > 0 || kv.second.pinned_by_click || kv.second.opening_click_held || kv.second.manual_trigger) {
                kv.second.is_displayed = false;
                kv.second.did_offscreen_measure = false;
                kv.second.pinned_by_click = false;
                kv.second.opening_click_held = false;
                kv.second.opened_frame = -1;
                kv.second.opened_time = -1e9;
                kv.second.ResetHoverCycles();
                kv.second.ResetGraceCycles();
                kv.second.ResetDisplayCycles();
                kv.second.is_cooldown = false;
                kv.second.manual_trigger = false;
            }
        }
    }

    namespace Detail {
        struct PendingInteractedRect {
            ImGuiContext* context = nullptr;
            int           frame   = -1;
            ImVec2        rmin    = ImVec2(0.0f, 0.0f);
            ImVec2        rmax    = ImVec2(0.0f, 0.0f);
        };

        inline PendingInteractedRect& GetPendingInteractedRect() {
            static PendingInteractedRect s_Rect;
            return s_Rect;
        }
    } // namespace Detail

    // Marks a specific widget (or the preceding item when hash_id == 0) as interacted with
    // (wheel-scrolled, dragged, clicked, or reset), dismissing any displayed tooltip for that
    // item and latching its per-widget interaction suppression & release-timed cooldown.
    inline void MarkItemInteracted(ImGuiID hash_id = 0, const TooltipConfig* config_override = nullptr) {
        ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
        if (!cur_ctx) return;
        const int cur_frame = ImGui::GetFrameCount();
        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;

        if (hash_id == 0) {
            hash_id = ImGui::GetItemID();
            // Also stamp last item rect for 1 frame so composite EndGroup() widgets (whose
            // trailing GetItemID() is 0 and whose trailing TimedTooltip falls back to text/coord ID)
            // still latch cleanly onto their resolved tooltip state!
            if (cur_ctx->CurrentWindow) {
                Detail::PendingInteractedRect& pr = Detail::GetPendingInteractedRect();
                pr.context = cur_ctx;
                pr.frame   = cur_frame;
                pr.rmin    = ImGui::GetItemRectMin();
                pr.rmax    = ImGui::GetItemRectMax();
            }
        }
        if (hash_id == 0) return;

        TooltipState& state = GetTooltipStateMap()[hash_id];
        if (state.is_displayed) {
            state.is_displayed = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
        }
        state.did_offscreen_measure = false;
        state.ResetHoverCycles();
        state.ResetGraceCycles();
        state.ResetDisplayCycles();
        state.is_cooldown = false;
        state.manual_trigger = false;
        if (config->suppress_after_interaction) {
            state.dismissed_until_unhover = true;
            state.last_interaction_time = ImGui::GetTime();
            state.last_interacted_frame = cur_frame;
            state.suppressed_text_hash = state.last_text_hash;
        }
    }

    namespace Detail {
        inline void ApplyPendingInteractedRect(ImGuiID resolved_id, const TooltipConfig* config_override = nullptr) {
            if (resolved_id == 0) return;
            ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
            if (!cur_ctx || !cur_ctx->CurrentWindow) return;
            const PendingInteractedRect& pr = GetPendingInteractedRect();
            if (pr.context == cur_ctx && pr.frame == ImGui::GetFrameCount()) {
                const ImVec2 rmin = ImGui::GetItemRectMin();
                const ImVec2 rmax = ImGui::GetItemRectMax();
                if (rmin.x == pr.rmin.x && rmin.y == pr.rmin.y &&
                    rmax.x == pr.rmax.x && rmax.y == pr.rmax.y) {
                    MarkItemInteracted(resolved_id, config_override);
                }
            }
        }
    } // namespace Detail

#ifndef IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED
#define IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED
#endif

    // Optional host-window moving/resizing query hook (e.g. ImgWindow::IsWindowMoving() -> (bool)dragWhat).
    // When registered and returning true, TimedTooltip immediately dismisses any active tooltip and keeps
    // all hover dwell timers slammed to 0 -- even during right-drag or custom drag-bar moves where
    // window-local io.MousePos has zero delta. Zero ImgWindow/XPLM coupling in standalone ImGee.
    typedef bool (*HostWindowMovingFn)();

    inline HostWindowMovingFn& GetHostWindowMovingCallbackRef() {
        static HostWindowMovingFn s_fn = nullptr;
        return s_fn;
    }

    inline void SetHostWindowMovingCallback(HostWindowMovingFn fn) {
        GetHostWindowMovingCallbackRef() = fn;
    }

    inline HostWindowMovingFn GetHostWindowMovingCallback() {
        return GetHostWindowMovingCallbackRef();
    }

    inline bool IsHostWindowMoving() {
        const HostWindowMovingFn fn = GetHostWindowMovingCallbackRef();
        return (fn != nullptr && fn());
    }

#ifndef IMGEE_TIMED_TOOLTIP_HOVERLESS_CALLBACK_DEFINED
#define IMGEE_TIMED_TOOLTIP_HOVERLESS_CALLBACK_DEFINED
#endif

    // Optional hoverless-pointer query hook (e.g. ImgWindow::IsHoverlessPointer() -> VR laser-wand mode).
    // When registered and returning true, click-pinned (*Link) tooltips survive (-FLT_MAX) post-click cursor
    // clears. When registered and returning false (2D desktop / VR mouse), moving off the item or leaving
    // the window dismisses normally. Zero ImgWindow/XPLM coupling in standalone ImGee.
    typedef bool (*HostHoverlessPointerFn)();

    inline HostHoverlessPointerFn& GetHostHoverlessPointerCallbackRef() {
        static HostHoverlessPointerFn s_fn = nullptr;
        return s_fn;
    }

    inline void SetHostHoverlessPointerCallback(HostHoverlessPointerFn fn) {
        GetHostHoverlessPointerCallbackRef() = fn;
    }

    inline HostHoverlessPointerFn GetHostHoverlessPointerCallback() {
        return GetHostHoverlessPointerCallbackRef();
    }

    inline bool IsHostHoverlessPointer() {
        const HostHoverlessPointerFn fn = GetHostHoverlessPointerCallbackRef();
        return (fn != nullptr && fn());
    }


    namespace Detail {
        // Early gate shared by TextProxyV, TextMDProxyV, and BeginStationaryTooltipProxy.
        // Returns false when a built-in default tooltip should yield to a caller override,
        // when a same-frame regular duplicate arrives for the same hash_id, or when a
        // frame-1 handoff arrives after the default already opened ImGui::Begin() this frame.
        inline bool PreCheckTooltipEntry(TooltipState& state, ImGuiContext* cur_ctx, int cur_frame, bool is_default) {
            const bool same_ctx = (state.last_context_updated == cur_ctx);
            if (is_default) {
                if (same_ctx && state.caller_override_frame >= cur_frame - 1) {
                    return false;
                }
                if (same_ctx && state.last_ticked_frame == cur_frame) {
                    return false;
                }
                return true;
            }
            if (same_ctx && state.last_ticked_frame == cur_frame) {
                if (state.last_call_was_default) {
                    // Frame-1 handoff: claim override so built-in default yields next frame onward.
                    state.caller_override_frame = cur_frame;
                    state.last_call_was_default = false;
                    // Never open ImGui::Begin("##TT_...") a second time in the same frame.
                    if (state.last_rendered_frame == cur_frame) {
                        return false;
                    }
                    return true;
                }
                // Duplicate regular tooltip call for the same hash_id in the same frame.
                return false;
            }
            return true;
        }

        inline int ComputeAdaptiveMaxTimeout(int base_max_display_cycles,
                                             float inner_w,
                                             float inner_h,
                                             float line_h,
                                             float scale,
                                             float size_skew_multiplier) {
            if (base_max_display_cycles < 0 || inner_h <= 0.0f) {
                return base_max_display_cycles;
            }
            const float safe_scale = (scale > 0.0f) ? scale : 1.0f;
            const float safe_line_h = (std::max)(14.0f * safe_scale, line_h);
            const float ssMult = (std::min)((std::max)(0.125f, size_skew_multiplier), 0.875f);
            const float base_f = static_cast<float>(base_max_display_cycles);
            const float width_chunks = (inner_w > 0.0f) ? (inner_w / safe_line_h) : 0.0f;
            const int min_floor = (std::min)((std::max)(1, base_max_display_cycles / 4), 90);

            if (inner_h <= 1.35f * safe_line_h) {
                // 1-line tip: aggressively scale down so short stationary tips dismiss crisply
                const int raw = static_cast<int>(ssMult * (0.50f * base_f + width_chunks));
                const int cap = (std::max)(min_floor, static_cast<int>(base_f * 0.65f));
                return (std::max)(min_floor, (std::min)(cap, raw));
            }
            if (inner_h <= 2.45f * safe_line_h) {
                // 2-line tip: shorten cleanly below baseline
                const int raw = static_cast<int>(ssMult * (0.67f * base_f + width_chunks));
                const int cap = (std::max)(min_floor, static_cast<int>(base_f * 0.85f));
                return (std::max)(min_floor, (std::min)(cap, raw));
            }
            if (inner_h <= 4.5f * safe_line_h) {
                // Medium (3-4 lines): stay at baseline max_display_cycles
                return base_max_display_cycles;
            }
            // Tall multi-paragraph / table manuals: add reading time proportional to height above 4.5 lines
            const float extra_h = inner_h - 4.5f * safe_line_h;
            return base_max_display_cycles + (std::max)(1, static_cast<int>(extra_h * ssMult));
        }

        inline bool BeginStationaryTooltipProxyImpl(ImGuiID hash_id, bool is_hovered, const TooltipConfig* config_override, bool prechecked) {
            ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
            int cur_frame = ImGui::GetFrameCount();
            const bool is_default = IsDefaultTooltipScopeActive();

            TooltipState& state = GetTooltipStateMap()[hash_id];
            if (!prechecked && !PreCheckTooltipEntry(state, cur_ctx, cur_frame, is_default)) {
                return false;
            }

            // Foreground-Widget Hover Priority:
            // In Dear ImGui, ImGui::IsItemHovered() only tests bounding-box overlap (HoveredRect),
            // so a later full-width background Selectable(SpanAllColumns) on the same line will also
            // report IsItemHovered() == true even when the mouse is over an earlier Button on that line!
            // The first widget in a given (ImGuiContext*, frame_count) that passes is_hovered == true
            // claims tooltip hover for the frame; any later overlapping widget yields automatically.
            static ImGuiContext* s_ClaimedHoverCtx   = nullptr;
            static int           s_ClaimedHoverFrame = -1;
            static ImGuiID       s_ClaimedHoverID    = 0;
            bool preempted_by_other_widget = false;
            if (is_hovered) {
                if (s_ClaimedHoverCtx != cur_ctx || s_ClaimedHoverFrame != cur_frame) {
                    s_ClaimedHoverCtx   = cur_ctx;
                    s_ClaimedHoverFrame = cur_frame;
                    s_ClaimedHoverID    = hash_id;
                } else if (s_ClaimedHoverID != hash_id) {
                    is_hovered = false;
                    preempted_by_other_widget = true;
                }
            } else if (s_ClaimedHoverCtx == cur_ctx && s_ClaimedHoverFrame == cur_frame && s_ClaimedHoverID != hash_id) {
                preempted_by_other_widget = true;
            }

            const int prev_frame_updated = state.last_frame_updated;
            const ImGuiContext* prev_ctx_updated = state.last_context_updated;
            if (prev_frame_updated > 0 && (prev_ctx_updated != cur_ctx || (cur_frame - prev_frame_updated) > 1)) {
                if (GetActiveTooltipID() == hash_id) {
                    GetActiveTooltipID() = 0;
                }
                state.is_displayed = false;
                state.did_offscreen_measure = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.ResetHoverCycles();
                state.ResetGraceCycles();
                state.ResetDisplayCycles();
                state.is_cooldown = false;
                state.last_ticked_frame = -1;
                state.last_rendered_frame = -1;
                state.caller_override_frame = -1;
                state.last_call_was_default = false;
                if (prev_ctx_updated != cur_ctx) {
                    state.dismissed_until_unhover = false;
                    state.last_interaction_time = -1e9;
                    state.last_interacted_frame = -1;
                    state.suppressed_text_hash = 0;
                } else if (state.last_interacted_frame != cur_frame) {
                    // Same context, widget was not hovered/rendered for >1 frame -> unhovered,
                    // while preserving state.last_interaction_time for the release cooldown.
                    state.dismissed_until_unhover = false;
                    state.suppressed_text_hash = 0;
                }
            }
            const bool already_ticked_this_frame   = (prev_ctx_updated == cur_ctx && state.last_ticked_frame == cur_frame);
            const bool already_rendered_this_frame = (prev_ctx_updated == cur_ctx && state.last_rendered_frame == cur_frame);
            state.last_frame_updated = cur_frame; // Mark as alive this frame!
            state.last_context_updated = cur_ctx;
            state.last_ticked_frame = cur_frame;
            state.last_call_was_default = is_default;
            if (!is_default) {
                state.caller_override_frame = cur_frame;
            }
        
            // Garbage Collection & Immediate Preemption:
            // If another widget is now the foreground hovered/clicked widget, or if the active tooltip was
            // abandoned (e.g. its ImGuiID changed due to a label toggle), release the active tooltip immediately.
            ImGuiID active_id = GetActiveTooltipID();
            if (active_id != 0 && active_id != hash_id) {
                TooltipState& active_state = GetTooltipStateMap()[active_id];
                bool abandoned_in_same_ctx = (active_state.last_context_updated == cur_ctx &&
                                              active_state.last_frame_updated < cur_frame - 1);
                if (is_hovered || state.manual_trigger || abandoned_in_same_ctx || !active_state.is_displayed) {
                    active_state.is_displayed = false;
                    active_state.did_offscreen_measure = false;
                    active_state.pinned_by_click = false;
                    active_state.opening_click_held = false;
                    active_state.opened_frame = -1;
                    active_state.opened_time = -1e9;
                    active_state.ResetHoverCycles();
                    active_state.ResetGraceCycles();
                    active_state.ResetDisplayCycles();
                    active_state.is_cooldown = false;
                    active_state.manual_trigger = false;
                    GetActiveTooltipID() = 0;
                }
            }
        
            const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
            static const TooltipConfig fallback_config;
            if (!config) config = &fallback_config;

            // Enforce minimum 6-frame active dwell floor (< 0 stays click-only; 0..5 clamps to 6)
            const int effective_delay = (config->hover_delay_cycles < 0)
                ? -1
                : (std::max)(6, config->hover_delay_cycles);

            ImGuiIO& io = GetIO();
            const float dt_cycles = Detail::GetClampedFrameCycles(io);
            if (state.opening_click_held && !io.MouseDown[0]) {
                state.opening_click_held = false;
            }
            const bool ignore_opening_lmb_drag = state.is_displayed && state.pinned_by_click && state.opening_click_held;
            const bool is_mouse_wheel_active   = (io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f);
            const bool is_mouse_dragging       = (!ignore_opening_lmb_drag && ImGui::IsMouseDragging(0)) ||
                                                 ImGui::IsMouseDragging(1) || ImGui::IsMouseDragging(2) ||
                                                 io.MouseDown[1] || io.MouseDown[2];
            const bool is_host_window_moving   = IsHostWindowMoving();
            const bool is_typing_in_target     = Detail::IsActiveItemTypingText(hash_id);
            const bool is_active_widget        = (hash_id != 0 && cur_ctx && cur_ctx->ActiveId == hash_id &&
                                                  !state.manual_trigger && !ignore_opening_lmb_drag);
            const bool has_other_input_state   = (cur_ctx != nullptr && cur_ctx->ActiveId != 0 &&
                                                  cur_ctx->ActiveId != hash_id &&
                                                  cur_ctx->InputTextState.ID == cur_ctx->ActiveId);
            const float cur_input_cursor_anim  = has_other_input_state ? cur_ctx->InputTextState.CursorAnim : 0.0f;
            const bool other_input_typed       = (io.WantTextInput && io.InputQueueCharacters.Size > 0) ||
                                                 (has_other_input_state &&
                                                  state.last_input_active_id == cur_ctx->ActiveId &&
                                                  cur_input_cursor_anim < state.last_input_cursor_anim - 0.01f);
            if (!already_ticked_this_frame) {
                state.last_input_active_id   = has_other_input_state ? cur_ctx->ActiveId : 0;
                state.last_input_cursor_anim = cur_input_cursor_anim;
            }
            const bool other_widget_active     = state.is_displayed &&
                                                 (cur_frame > state.opened_frame) &&
                                                 !state.opening_click_held &&
                                                 cur_ctx &&
                                                 (cur_ctx->ActiveId != 0) &&
                                                 (cur_ctx->ActiveId != hash_id) &&
                                                 (!cur_ctx->ActiveIdAllowOverlap || other_input_typed);
            const bool is_widget_interacting   = is_typing_in_target || is_active_widget ||
                                                 (is_hovered && (is_mouse_wheel_active || is_mouse_dragging));
            const bool is_input_suppressing    = is_mouse_wheel_active || is_mouse_dragging ||
                                                 is_host_window_moving || is_typing_in_target || is_active_widget;

            if (is_host_window_moving) {
                // Moving the host window is not interacting with this specific widget:
                // dismiss active tooltips cleanly WITHOUT latching dismissed_until_unhover or cooldown.
                state.ResetHoverCycles();
                state.ResetGraceCycles();
                state.ResetDisplayCycles();
                state.manual_trigger = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.did_offscreen_measure = false;
                if (state.is_displayed) {
                    state.is_displayed = false;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                    state.is_cooldown = false;
                }
                if (GetActiveTooltipID() != 0) {
                    ClearActiveTooltip();
                }
                return false;
            }

            if (other_input_typed && is_hovered && config->suppress_after_interaction) {
                state.dismissed_until_unhover = true;
            }

            const double now = ImGui::GetTime();
            if (is_widget_interacting && config->suppress_after_interaction) {
                // Refresh on EVERY active interaction frame so cooldown counts from release / end of interaction.
                // Never overwrite an earlier suppressed_text_hash once the tooltip text has already flipped to
                // a new, unseen string during this interaction.
                if (!(state.last_text_hash != 0 && state.suppressed_text_hash != 0 &&
                      state.last_text_hash != state.suppressed_text_hash)) {
                    state.suppressed_text_hash = state.last_text_hash;
                }
                state.dismissed_until_unhover = true;
                state.last_interaction_time = now;
                state.last_interacted_frame = cur_frame;
            }

            if (is_typing_in_target) {
                state.ResetHoverCycles();
                state.ResetGraceCycles();
                state.ResetDisplayCycles();
                state.manual_trigger = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.did_offscreen_measure = false;
                if (state.is_displayed) {
                    state.is_displayed = false;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                    state.is_cooldown = false;
                }
                return false;
            }

            if (!is_hovered && !is_active_widget && state.last_interacted_frame != cur_frame) {
                state.dismissed_until_unhover = false;
            }

            const bool same_suppressed_text =
                (state.suppressed_text_hash == 0 || state.last_text_hash == 0 ||
                 state.last_text_hash == state.suppressed_text_hash);
            const bool in_dismiss_cooldown =
                same_suppressed_text &&
                config->suppress_after_interaction &&
                config->dismiss_cooldown_sec > 0.0f &&
                (now >= state.last_interaction_time) &&
                ((now - state.last_interaction_time) < static_cast<double>(config->dismiss_cooldown_sec));
            const bool hover_suppressed =
                config->suppress_after_interaction &&
                (state.dismissed_until_unhover || in_dismiss_cooldown);

            // 1. Hover Latch (Low Watermark & Grace Period; tick at most once per frame per hash_id)
            if (!already_ticked_this_frame) {
                if (is_input_suppressing || other_widget_active) {
                    // User input active (wheel, drag, active widget, or another widget taking active focus)
                    // -> dismiss immediately with zero grace and slam low-water timer back to 0!
                    state.ResetHoverCycles();
                    state.ResetGraceCycles();
                    state.ResetDisplayCycles();
                    state.manual_trigger = false;
                    state.pinned_by_click = false;
                    state.opening_click_held = false;
                    state.opened_frame = -1;
                    state.opened_time = -1e9;
                    state.did_offscreen_measure = false;
                    if (state.is_displayed) {
                        state.is_displayed = false;
                        if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                        state.is_cooldown = false;
                    }
                } else if (is_hovered) {
                    state.ResetGraceCycles();
                    if (hover_suppressed) {
                        // Post-interaction latch or release cooldown active -> keep hover timer at 0
                        // and block the is_cooldown mouse-wiggle shortcut from re-opening.
                        state.ResetHoverCycles();
                    } else if (!state.is_cooldown) {
                        if (effective_delay >= 0) {
                            state.hover_elapsed_cycles += dt_cycles;
                            state.hover_cycles = (state.hover_elapsed_cycles > 0.0f)
                                ? (std::max)(1, static_cast<int>(std::floor(state.hover_elapsed_cycles + 1e-4f)))
                                : 0;
                        }
                    } else if (effective_delay >= 0) {
                        // If in cooldown, wiggling the mouse wakes it back up instantly (skip in click-only mode)
                        ImVec2 current_mouse = ImGui::GetMousePos();
                        if (current_mouse.x > -FLT_MAX * 0.5f && current_mouse.y > -FLT_MAX * 0.5f &&
                            (std::abs(current_mouse.x - state.last_mouse_pos.x) > 1.0f || std::abs(current_mouse.y - state.last_mouse_pos.y) > 1.0f)) {
                            state.is_cooldown = false;
                            state.SetHoverCyclesExact(effective_delay); // Instant pop!
                        }
                    }
                } else {
                    if (state.is_displayed) {
                        const bool cursor_invalidated = (io.MousePos.x <= -FLT_MAX * 0.5f || io.MousePos.y <= -FLT_MAX * 0.5f);
                        const bool keep_pinned_on_invalidated_cursor =
                            state.pinned_by_click &&
                            cursor_invalidated &&
                            (GetHostHoverlessPointerCallback() == nullptr || IsHostHoverlessPointer());
                        const bool outside_click = (cur_frame > state.opened_frame) &&
                                                   (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2));
                        if (keep_pinned_on_invalidated_cursor) {
                            // VR laser-wand mode (or standalone host without hoverless callback on -FLT_MAX clear):
                            // keep click-pinned tooltip alive until preemption, click, active widget, or timeout.
                            if (preempted_by_other_widget || outside_click) {
                                state.is_displayed = false;
                                state.did_offscreen_measure = false;
                                state.pinned_by_click = false;
                                state.opening_click_held = false;
                                state.opened_frame = -1;
                                state.opened_time = -1e9;
                                if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                                state.ResetHoverCycles();
                                state.ResetGraceCycles();
                                state.ResetDisplayCycles();
                                state.is_cooldown = false;
                                state.manual_trigger = false;
                            }
                        } else {
                            // Hover-capable pointer moved off item (grace period) or exited window (-FLT_MAX -> immediate),
                            // or another widget preempted / user clicked outside (immediate, zero grace).
                            state.unhover_grace_elapsed_cycles += dt_cycles;
                            state.unhover_grace_cycles = static_cast<int>(std::floor(state.unhover_grace_elapsed_cycles + 1e-4f));
                            if (preempted_by_other_widget || outside_click || cursor_invalidated ||
                                state.unhover_grace_elapsed_cycles > static_cast<float>(config->grace_period_cycles) + 1e-4f) {
                                state.is_displayed = false;
                                state.did_offscreen_measure = false;
                                state.pinned_by_click = false;
                                state.opening_click_held = false;
                                state.opened_frame = -1;
                                state.opened_time = -1e9;
                                if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                                state.ResetHoverCycles();
                                state.ResetGraceCycles();
                                state.ResetDisplayCycles();
                                state.is_cooldown = false;
                                state.manual_trigger = false;
                            }
                        }
                    } else {
                        state.ResetHoverCycles();
                        state.is_cooldown = false;
                        state.pinned_by_click = false;
                        state.opening_click_held = false;
                        state.opened_frame = -1;
                        state.opened_time = -1e9;
                        state.did_offscreen_measure = false;
                        // Preserve state.manual_trigger so click-to-toggle arriving on an unhovered frame opens below!
                    }
                }
            }

            float scale = GetActiveFontScale(config);
            if (scale <= 0.0f) scale = 1.0f;

            // Invalidate cached dimensions if ambient font scale changed across hovers:
            if (std::abs(scale - state.last_scale) > 0.001f) {
                state.last_scale = scale;
                // Only invalidate if this was cached from an earlier frame, NEVER if perfect_size was calculated this frame!
                if (prev_frame_updated < cur_frame) {
                    state.perfect_size = ImVec2(0.0f, 0.0f);
                    state.last_size = ImVec2(0.0f, 0.0f);
                    state.cached_wrap_width = 0.0f;
                }
            }

            // Trigger Display (With Global Mutex; effective_delay < 0 disables hover auto-trigger for click-only tooltips)
            const bool hover_ready = is_hovered &&
                                     !hover_suppressed &&
                                     !state.is_cooldown &&
                                     !is_input_suppressing &&
                                     (effective_delay >= 0) &&
                                     (state.hover_elapsed_cycles >= static_cast<float>(effective_delay) - 1e-4f);
            if (!state.is_displayed && !is_input_suppressing && (state.manual_trigger || hover_ready)) {
                if (GetActiveTooltipID() == 0 || GetActiveTooltipID() == hash_id) {
                    const bool opened_via_click = state.manual_trigger;
                    GetActiveTooltipID() = hash_id; // CLAIM THE MUTEX!
                    state.is_displayed = true;
                    state.did_offscreen_measure = false;
                    state.pinned_by_click = opened_via_click;
                    state.opening_click_held = opened_via_click && io.MouseDown[0];
                    state.opened_frame = cur_frame;
                    state.opened_time = now;
                    state.manual_trigger = false;
                    state.ResetDisplayCycles();
                    state.suppressed_text_hash = 0;
                    state.last_interaction_time = -1e9;
                    // Lock anchor position (offset slightly so the cursor doesn't cover the text).
                    // If MousePos is invalidated (-FLT_MAX, e.g. VR post-click clear), anchor from ItemRectMax.
                    ImVec2 anchor = ImGui::GetMousePos();
                    if (anchor.x <= -FLT_MAX * 0.5f || anchor.y <= -FLT_MAX * 0.5f) {
                        anchor = ImGui::GetItemRectMax();
                    }
                    state.locked_pos = ImVec2(anchor.x + 15.0f * scale, anchor.y + 15.0f * scale);
                    state.locked_mouse_pos = anchor;
                    state.last_mouse_pos = anchor;
                }
            }

            // 2. Display Latch & Wiggle Safety
            if (state.is_displayed) {
                if (already_rendered_this_frame) {
                    return false;
                }
                ImVec2 current_mouse = ImGui::GetMousePos();
            
                if (config->enable_wiggle_latch && is_hovered &&
                    current_mouse.x > -FLT_MAX * 0.5f && current_mouse.y > -FLT_MAX * 0.5f) {
                    // If they move the mouse more than a micro-pixel while hovering the target, reset the auto-hide timer!
                    if (std::abs(current_mouse.x - state.last_mouse_pos.x) > 1.0f || 
                        std::abs(current_mouse.y - state.last_mouse_pos.y) > 1.0f) {
                        state.ResetDisplayCycles();
                        state.opened_time = now;
                        state.last_mouse_pos = current_mouse;
                    }
                }
            
                if (!already_ticked_this_frame) {
                    state.display_elapsed_cycles += dt_cycles;
                    state.display_cycles = static_cast<int>(std::floor(state.display_elapsed_cycles + 1e-4f));
                }
            
                // Calculate size-skewed High Watermark using true inner content height (excluding window padding),
                // scaling click-toggled tooltips by click_pin_timeout_multiplier (2.0x default) and always
                // enforcing a framerate-independent 60.0s wall-clock safety cap so no tooltip is ever orphaned.
                const ImVec2 scaled_padding = ImVec2(config->padding.x * scale, config->padding.y * scale);
                constexpr double kMaxSafetyDisplaySec = 60.0;
                bool high_water_expired = (state.opened_time > -1e8) && (now >= state.opened_time) &&
                                          ((now - state.opened_time) >= kMaxSafetyDisplaySec);
                if (!high_water_expired && config->max_display_cycles >= 0) {
                    const float inner_h = (state.perfect_size.y > 0.0f)
                        ? state.perfect_size.y
                        : ((state.last_size.y > 0.0f) ? (std::max)(0.0f, state.last_size.y - scaled_padding.y * 2.0f) : 0.0f);
                    const float inner_w = (state.perfect_size.x > 0.0f)
                        ? state.perfect_size.x
                        : ((state.last_size.x > 0.0f) ? (std::max)(0.0f, state.last_size.x - scaled_padding.x * 2.0f) : 0.0f);
                    const float line_h = (std::max)(14.0f * scale, ImGui::GetTextLineHeightWithSpacing());
                    int max_timeout = ComputeAdaptiveMaxTimeout(
                        config->max_display_cycles, inner_w, inner_h, line_h, scale, config->size_skew_multiplier);
                    if (config->pin_click_toggled_tooltips && state.pinned_by_click) {
                        const float mult = (std::max)(1.0f, config->click_pin_timeout_multiplier);
                        max_timeout = static_cast<int>(std::ceil(static_cast<float>(max_timeout) * mult));
                    }

                    if (state.display_elapsed_cycles > static_cast<float>(max_timeout) + 1e-4f) {
                        high_water_expired = true;
                    }
                }

                // High Watermark or wall-clock safety cap: Auto-hide triggered
                if (high_water_expired) {
                    state.is_displayed = false;
                    state.did_offscreen_measure = false;
                    state.pinned_by_click = false;
                    state.opening_click_held = false;
                    state.opened_frame = -1;
                    state.opened_time = -1e9;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0; // RELEASE MUTEX
                    state.is_cooldown = true; // Prevent it from instantly popping back up!
                    state.ResetHoverCycles();
                    state.ResetDisplayCycles();
                    return false;
                }

                // 3. Render Stationary Window via Layer-A InfoCard engine (automatic screen-edge clamping/flipping,
                //    hermetic opaque style isolation, optional filleted folder-tab header, and Frame-1 zero-jump measure!)
                char window_name[32];
                snprintf(window_name, sizeof(window_name), "##TT_%08X", hash_id);

                InfoCardStyle card_style;
                card_style.bg_color       = config->bg_color;
                card_style.border_color   = config->border_color;
                card_style.text_color     = config->text_color;
                card_style.padding        = config->padding;
                card_style.item_spacing   = config->item_spacing;
                card_style.frame_padding  = config->frame_padding;
                card_style.indent_spacing = config->indent_spacing;
                card_style.font           = config->font;
                card_style.font_scale     = scale;
                card_style.header         = config->header;

                InfoCardState card_state;
                card_state.last_size             = state.last_size;
                card_state.perfect_size          = state.perfect_size;
                card_state.did_offscreen_measure = state.did_offscreen_measure;
                card_state.is_offscreen_frame    = false;
                card_state.offscreen_clip_pushed = false;
                card_state.font_pushed           = false;
                card_state.pushed_colors_inner   = 0;

                BeginInfoCard(window_name, state.locked_mouse_pos, state.locked_mouse_pos,
                              card_style, card_state, 0, false, true, false);
                state.last_rendered_frame        = cur_frame;
                state.did_offscreen_measure      = card_state.did_offscreen_measure;
                state.card_is_offscreen_frame    = card_state.is_offscreen_frame;
                state.card_offscreen_clip_pushed = card_state.offscreen_clip_pushed;
                state.font_pushed                = card_state.font_pushed;
                state.card_pushed_colors_inner   = card_state.pushed_colors_inner;

                // Once Begin() is called, always return true so caller invokes EndStationaryTooltip()
                // to properly close the window and pop styles, avoiding 1-frame titlebar blips on appearance.
                Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()].push_back(hash_id);
                return true;
            }
        
            return false;
        }
    } // namespace Detail

    inline bool BeginStationaryTooltipProxy(ImGuiID hash_id, bool is_hovered, const TooltipConfig* config_override = nullptr) {
        return Detail::BeginStationaryTooltipProxyImpl(hash_id, is_hovered, config_override, false);
    }

    inline bool BeginStationaryTooltipProxy(const char* str_id, bool is_hovered, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltipProxy(ImGui::GetID(str_id), is_hovered, config_override);
    }

    inline bool BeginStationaryTooltip(ImGuiID hash_id, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltipProxy(hash_id, Detail::IsTooltipTargetItemHovered(), config_override);
    }

    inline bool BeginStationaryTooltip(const char* str_id, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltip(ImGui::GetID(str_id), config_override);
    }

    inline void EndStationaryTooltip(ImGuiID hash_id) {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty() && active_stack.back() == hash_id) {
            active_stack.pop_back();
        }
        TooltipState& state = GetTooltipStateMap()[hash_id];

        InfoCardState card_state;
        card_state.last_size             = state.last_size;
        card_state.perfect_size          = state.perfect_size;
        card_state.did_offscreen_measure = state.did_offscreen_measure;
        card_state.is_offscreen_frame    = state.card_is_offscreen_frame;
        card_state.offscreen_clip_pushed = state.card_offscreen_clip_pushed;
        card_state.font_pushed           = state.font_pushed;
        card_state.pushed_colors_inner   = state.card_pushed_colors_inner;

        EndInfoCard(card_state);

        state.last_size                  = card_state.last_size;
        state.card_is_offscreen_frame    = false;
        state.card_offscreen_clip_pushed = false;
        state.font_pushed                = false;
        state.card_pushed_colors_inner   = 0;
    }

    inline void EndStationaryTooltip(const char* str_id) {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty()) {
            EndStationaryTooltip(active_stack.back());
            return;
        }
        EndStationaryTooltip(ImGui::GetID(str_id));
    }

    inline void EndStationaryTooltip() {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty()) {
            EndStationaryTooltip(active_stack.back());
        }
    }

    using Config = TooltipConfig;
    using State = TooltipState;

} // namespace TimedTooltip
} // namespace ImGui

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
        ImGuiID cur_id = GetItemID();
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
        st.item_id             = GetItemID();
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

    // Return-value proxy for *Link widgets (ButtonLink, SmallButtonLink, TextLink, MD::TextLink):
    // Implicitly converts to bool when tested in `if (...)` or assigned to a bool, marking the
    // click as handled by the caller. When called as a standalone statement without testing
    // the return value, `operator bool()` is not called, allowing a trailing TimedTooltip
    // to automatically toggle ON/OFF when the widget is clicked!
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
namespace TimedTooltip {

    // Explicitly marks the preceding widget as a click-to-toggle tooltip target for this frame:
    inline void ToggleOnClick(bool enable = true) {
        ImGui::Detail::RegisterItemTooltipToggle(enable);
    }

    // Handles item click: dismisses if currently displayed; otherwise, if 'toggle_on_click'
    // is true (e.g. passive text, slider/drag/combo label, or unconsumed *Link widget),
    // immediately triggers tooltip display on click!
    inline void HandleTooltipClick(ImGuiID hash_id, bool is_clicked, bool toggle_on_click = false, const TooltipConfig* config_override = nullptr) {
        if (IsHostWindowMoving()) {
            ClearActiveTooltip();
            return;
        }
        if (!is_clicked || hash_id == 0) return;
        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;

        TooltipState& state = GetTooltipStateMap()[hash_id];
        if (state.is_displayed) {
            state.is_displayed = false;
            state.did_offscreen_measure = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
            state.ResetHoverCycles();
            state.ResetGraceCycles();
            state.ResetDisplayCycles();
            state.is_cooldown = false;
            state.manual_trigger = false;
            if (config->suppress_after_interaction) {
                state.dismissed_until_unhover = true;
                state.last_interaction_time = ImGui::GetTime();
                state.last_interacted_frame = ImGui::GetFrameCount();
                state.suppressed_text_hash = state.last_text_hash;
            }
        } else if (toggle_on_click) {
            if (GetActiveTooltipID() != 0 && GetActiveTooltipID() != hash_id) {
                ClearActiveTooltip();
            }
            // Explicit click-to-toggle always bypasses interaction latch and release cooldown
            state.dismissed_until_unhover = false;
            state.last_interaction_time = -1e9;
            state.last_interacted_frame = -1;
            state.suppressed_text_hash = 0;
            state.did_offscreen_measure = false;
            state.is_cooldown = false;
            state.ResetGraceCycles();
            state.manual_trigger = true;
            state.SetHoverCyclesExact(1000000); // Satisfies hover_delay_cycles immediately in BeginStationaryTooltipProxy!
        } else {
            state.ResetHoverCycles();
            state.ResetGraceCycles();
            state.ResetDisplayCycles();
            state.is_cooldown = false;
            state.manual_trigger = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            state.did_offscreen_measure = false;
            if (config->suppress_after_interaction) {
                state.dismissed_until_unhover = true;
                state.last_interaction_time = ImGui::GetTime();
                state.last_interacted_frame = ImGui::GetFrameCount();
                state.suppressed_text_hash = state.last_text_hash;
            }
        }
    }

    namespace Detail {
        // Single-pass O(N) helper: measures the widest whitespace-delimited unbreakable token
        // (e.g. long file path, dataref, URL) in plain text using the exact tooltip font & size.
        inline float MeasureMaxUnbreakableTokenWidth(const char* text, ImFont* font, float effective_font_size) {
            if (!text || !text[0] || !font || effective_font_size <= 0.0f) return 0.0f;
            float max_w = 0.0f;
            const char* p = text;
            while (*p) {
                while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
                if (!*p) break;
                const char* start = p;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') ++p;
                if (p > start) {
                    const float w = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, start, p).x;
                    if (w > max_w) max_w = w;
                }
            }
            return max_w;
        }
    } // namespace Detail

    inline bool TextProxyV(ImGuiID id, bool is_hovered, const TooltipConfig* config_override, const char* fmt, va_list args, bool is_clicked = false, bool toggle_on_click = false) {
        if (id == 0) {
            // When id == 0 (e.g. after EndGroup() or custom layout), derive a unique ID
            // so multiple rows in loops calling DelayedTooltip("%s", text) do not collide!
            if (fmt && args) {
                va_list args_id;
                va_copy(args_id, args);
                char id_buf[256];
                vsnprintf(id_buf, sizeof(id_buf), fmt, args_id);
                va_end(args_id);
                if (id_buf[0] != '\0') {
                    id = ImGui::GetID(id_buf);
                }
            }
            if (id == 0) {
                // Secondary fallback: use screen position of current/last item
                ImVec2 item_min = ImGui::GetItemRectMin();
                int coord_key = (int)item_min.x ^ ((int)item_min.y << 16);
                id = ImGui::GetID(coord_key != 0 ? &coord_key : (const void*)(fmt ? fmt : "##timed_tt_anon"));
            }
        }

        TooltipState& state = GetTooltipStateMap()[id];
        if (!Detail::PreCheckTooltipEntry(state, ImGui::GetCurrentContext(), ImGui::GetFrameCount(), Detail::IsDefaultTooltipScopeActive())) {
            return false;
        }

        ImGuiMouseCursor previous_cursor = ImGui::GetMouseCursor();

        if (is_hovered && !IsHostWindowMoving() && previous_cursor == ImGuiMouseCursor_Arrow) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            previous_cursor = ImGuiMouseCursor_Hand;
        }

        if (!toggle_on_click) {
            toggle_on_click = ImGui::Detail::ShouldToggleTooltipOnClick(id, ImGui::IsItemActive());
        }

        Detail::ApplyPendingInteractedRect(id, config_override);
        HandleTooltipClick(id, is_clicked, toggle_on_click, config_override);

        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;
        
        float scale = GetActiveFontScale(config);
        if (scale <= 0.0f) scale = 1.0f;

        const bool scale_changed = (std::abs(scale - state.last_scale) > 0.001f);
        if (scale_changed) {
            state.perfect_size = ImVec2(0.0f, 0.0f);
            state.last_size = ImVec2(0.0f, 0.0f);
            state.cached_wrap_width = 0.0f;
            state.last_scale = scale;
        }

        const ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
        const int cur_frame = ImGui::GetFrameCount();
        if (state.last_frame_updated > 0 && (state.last_context_updated != cur_ctx || (cur_frame - state.last_frame_updated) > 1)) {
            state.perfect_size = ImVec2(0.0f, 0.0f);
            state.last_size = ImVec2(0.0f, 0.0f);
            state.cached_wrap_width = 0.0f;
        }

        const bool no_wrap = (config->default_wrap_width < 0.0f);
        float max_screen_w = (std::max)(100.0f, ImGui::GetIO().DisplaySize.x - 40.0f);
        float min_w = config->min_wrap_width * scale;
        float max_w = config->max_wrap_width * scale;
        if (min_w < 50.0f * scale) min_w = 50.0f * scale;
        if (max_w < min_w) max_w = min_w;
        if (max_w > max_screen_w) max_w = max_screen_w;
        if (min_w > max_w) min_w = max_w;

        float target_w = (config->default_wrap_width > 0.0f) ? (config->default_wrap_width * scale) : (360.0f * scale);
        float wrap_limit = (target_w < min_w) ? min_w : (target_w > max_w) ? max_w : target_w;
        if (wrap_limit > max_screen_w) wrap_limit = max_screen_w;
        if (fmt && (state.perfect_size.x <= 0.0f || scale_changed || is_hovered || state.is_displayed || state.hover_cycles > 0)) {
            va_list args_sz;
            va_copy(args_sz, args);
            char sz_buf[4096];
            vsnprintf(sz_buf, sizeof(sz_buf), fmt, args_sz);
            va_end(args_sz);

            ImGuiID cur_text_hash = ImHashStr(sz_buf);
            if (cur_text_hash != state.last_text_hash || scale_changed) {
                state.last_text_hash = cur_text_hash;
                state.perfect_size = ImVec2(0.0f, 0.0f);
                state.last_size = ImVec2(0.0f, 0.0f);
                state.cached_wrap_width = 0.0f;
            }

            if (state.perfect_size.x <= 0.0f) {
                ImFont* font = Detail::ResolveBaseTooltipFont(config);
                if (!font) font = ImGui::GetFont();
                float base_font_size = Detail::GetFontNativePixelSize(font);
                if (base_font_size <= 0.0f) {
                    float parent_scale = (GImGui && GImGui->CurrentWindow && GImGui->CurrentWindow->FontWindowScale > 0.0f) 
                        ? GImGui->CurrentWindow->FontWindowScale : 1.0f;
                    base_font_size = ImGui::GetFontSize() / parent_scale;
                }
                if (base_font_size <= 0.0f) base_font_size = 14.0f;
                float global_font_scale = 1.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                if (GImGui) {
                    global_font_scale = GImGui->Style.FontScaleMain * GImGui->Style.FontScaleDpi;
                }
#else
                if (ImGui::GetIO().FontGlobalScale > 0.0f) {
                    global_font_scale = ImGui::GetIO().FontGlobalScale;
                }
#endif
                if (global_font_scale <= 0.0f) global_font_scale = 1.0f;
                float effective_font_size = base_font_size * global_font_scale * scale;

                if (no_wrap) {
                    state.perfect_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, sz_buf);
                    state.cached_wrap_width = -1.0f;
                } else {
                    float eff_wrap_limit = wrap_limit;
                    const float max_tok_w = Detail::MeasureMaxUnbreakableTokenWidth(sz_buf, font, effective_font_size);
                    if (max_tok_w > eff_wrap_limit) {
                        eff_wrap_limit = (std::min)(ceilf(max_tok_w) + 6.0f * scale, max_w);
                    }
                    const ImVec2 raw_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, sz_buf);
                    const float orphan_limit = (std::min)(eff_wrap_limit * 1.12f, max_w);
                    if (raw_size.x <= orphan_limit) {
                        eff_wrap_limit = (std::min)((std::max)(eff_wrap_limit, ceilf(raw_size.x) + 4.0f * scale), max_w);
                        state.perfect_size = raw_size;
                    } else {
                        state.perfect_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, eff_wrap_limit, sz_buf);
                    }
                    state.cached_wrap_width = eff_wrap_limit;
                }
                state.perfect_size.x = ceilf(state.perfect_size.x);
                state.perfect_size.y = ceilf(state.perfect_size.y);
            }
        }

        float render_wrap_limit = wrap_limit;
        if (!no_wrap && state.cached_wrap_width > 0.0f) {
            render_wrap_limit = (std::min)(state.cached_wrap_width, max_w);
        }

        bool displayed = false;
        if (Detail::BeginStationaryTooltipProxyImpl(id, is_hovered, config_override, true)) {
            displayed = true;

            // 1. Audit and sanitize wrap constraints against screen boundaries
            if (no_wrap) {
                // Explicit non-wrapping mode (single line per '\n'):
                ImGui::TextV(fmt, args);
            } else {
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + render_wrap_limit);
                ImGui::TextV(fmt, args);
                ImGui::PopTextWrapPos();
            }

            EndStationaryTooltip(id);
        }

        if (previous_cursor != ImGui::GetMouseCursor()) {
            ImGui::Detail::SetActiveMouseCursor(previous_cursor);
        }
        return displayed;
    }

    inline bool TextV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool toggle = ImGui::Detail::ShouldToggleTooltipOnClick(raw_id, ImGui::IsItemActive());
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), toggle);
    }

    inline bool TextLinkV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), true);
    }

    // Proxy Timed Tooltips (accept explicit ID and explicit is_hovered state):
    inline bool TextProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(4, 5);
    inline bool TextProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, config, fmt, args, ImGui::IsItemClicked(), ImGui::Detail::ShouldToggleTooltipOnClick(id, false));
        va_end(args);
        return res;
    }

    inline bool TextProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, nullptr, fmt, args, ImGui::IsItemClicked(), ImGui::Detail::ShouldToggleTooltipOnClick(id, false));
        va_end(args);
        return res;
    }

    inline bool TextProxyToggle(ImGuiID id, bool is_hovered, bool toggle_on_click, const char* fmt, ...) IMGUI_PRINTFARGS(4, 5);
    inline bool TextProxyToggle(ImGuiID id, bool is_hovered, bool toggle_on_click, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, nullptr, fmt, args, ImGui::IsItemClicked(), toggle_on_click);
        va_end(args);
        return res;
    }

    inline bool TextProxy(const char* str_id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextProxy(const char* str_id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(ImGui::GetID(str_id), is_hovered, nullptr, fmt, args, ImGui::IsItemClicked());
        va_end(args);
        return res;
    }

    inline bool TextProxy(ImGuiID id, bool is_hovered, const std::string& text, const TooltipConfig* config = nullptr) {
        return TextProxy(id, is_hovered, config, "%s", text.c_str());
    }

    inline bool TextProxy(const char* str_id, bool is_hovered, const std::string& text, const TooltipConfig* config = nullptr) {
        return TextProxy(ImGui::GetID(str_id), is_hovered, config, "%s", text.c_str());
    }

    // Plain-text Timed Tooltip with per-call config override
    inline bool Text(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool Text(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextV(config, fmt, args);
        va_end(args);
        return res;
    }

    // Plain-text Timed Tooltip: mirrors standard ImGui vocabulary (ImGui::TimedTooltip::Text)
    inline bool Text(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool Text(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool Text(const std::string& text, const TooltipConfig* config = nullptr) {
        return Text(config, "%s", text.c_str());
    }

    // Non-wrapping Unformatted Timed Tooltip (never auto-wraps; single line per '\n'):
    inline bool TextUnformatted(const char* text, const TooltipConfig* config = nullptr) {
        if (!text) return false;
        TooltipConfig local_cfg = config ? *config : GetCurrentTooltipConfig();
        local_cfg.default_wrap_width = -1.0f;
        return Text(&local_cfg, "%s", text);
    }

    inline bool TextUnformatted(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextUnformatted(text.c_str(), config);
    }

    // Explicit click-to-toggle Timed Tooltip chasers (ImGui::TimedTooltip::TextLink):
#pragma push_macro("TextLink")
#undef TextLink
    inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLink(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextLink(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLink(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextLink(config, "%s", text.c_str());
    }

    inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLinkContrib(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextLinkContrib(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLinkContrib(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextLinkContrib(config, "%s", text.c_str());
    }
#pragma pop_macro("TextLink")

} // namespace TimedTooltip

// Free helper for applying a shared InfoCardPreset palette to a TimedTooltip::TooltipConfig
inline void ApplyInfoCardPreset(TimedTooltip::TooltipConfig& cfg, InfoCardPreset preset) {
    cfg.ApplyPreset(preset);
}

// ============================================================================
// Layer B: ImGui::InfoBox (Explicit-Lifecycle Interactive Card Widget)
// Built directly on Layer-A InfoCard (zero hover timers or wiggle latches).
// ============================================================================

struct InfoBoxConfig {
    InfoCardPreset                       preset                   = InfoCardPreset::Custom; // Custom w/ zero bg auto-picks InfoNote (light) or IdeInspector (dark)
    ImVec4                               bg_color                 = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    ImVec4                               border_color             = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    ImVec4                               text_color               = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    InfoCardHeader                       header;

    float                                default_wrap_width       = 380.0f;
    float                                min_wrap_width           = 240.0f;
    float                                max_wrap_width           = 600.0f;
    ImVec2                               padding                  = ImVec2(10.0f, 8.0f);
    ImVec2                               item_spacing             = ImVec2(4.0f, 2.0f);
    ImVec2                               frame_padding            = ImVec2(4.0f, 2.0f);
    float                                indent_spacing           = 20.0f;

    TimedTooltip::TooltipFontScalePolicy font_scale_policy        = TimedTooltip::TooltipFontScale_Damped;
    float                                font_scale_multiplier    = 1.0f;
    float                                font_scale               = 0.0f;
    ImFont*                              font                     = nullptr;

    bool                                 show_close_button        = true;
    bool                                 dismiss_on_outside_click = true;
    bool                                 dismiss_on_escape        = true;
    bool                                 interactive              = true;

    void ApplyPreset(InfoCardPreset p) {
        preset = p;
        if (p != InfoCardPreset::Custom) {
            InfoCardDetail::ResolvePresetColors(p, bg_color, border_color, text_color);
        }
    }

    static InfoBoxConfig FromPreset(InfoCardPreset p) {
        InfoBoxConfig c;
        c.ApplyPreset(p);
        return c;
    }
};

namespace InfoBoxDetail {

    struct InfoBoxRuntimeState {
        InfoCardState card;
        bool          was_open     = false;
        int           opened_frame = -1;
    };

    struct ActiveInfoBoxFrame {
        ImGuiID id                       = 0;
        bool*   p_open                   = nullptr;
        bool    dismiss_on_outside_click = true;
        bool    dismiss_on_escape        = true;
        bool    wrap_pos_pushed          = false;
        ImVec2  anchor_min               = ImVec2(0.0f, 0.0f);
        ImVec2  anchor_max               = ImVec2(0.0f, 0.0f);
    };

    inline std::unordered_map<ImGuiID, InfoBoxRuntimeState>& GetInfoBoxStateMap() {
        static std::unordered_map<ImGuiContext*, std::unordered_map<ImGuiID, InfoBoxRuntimeState>> s_Map;
        return s_Map[ImGui::GetCurrentContext()];
    }

    inline std::vector<ActiveInfoBoxFrame>& GetActiveInfoBoxStack() {
        static std::map<ImGuiContext*, std::vector<ActiveInfoBoxFrame>> s_Stack;
        return s_Stack[ImGui::GetCurrentContext()];
    }

    inline float ResolveInfoBoxScale(const InfoBoxConfig& cfg) {
        TimedTooltip::TooltipConfig tmp;
        tmp.font_scale_policy     = cfg.font_scale_policy;
        tmp.font_scale_multiplier = cfg.font_scale_multiplier;
        tmp.font_scale            = cfg.font_scale;
        tmp.font                  = cfg.font;
        const float s = TimedTooltip::GetActiveFontScale(&tmp);
        return (s > 0.0f) ? s : 1.0f;
    }

    inline InfoCardStyle BuildCardStyleFromInfoBox(const InfoBoxConfig& cfg, float scale) {
        InfoCardStyle s;
        if (cfg.preset != InfoCardPreset::Custom) {
            InfoCardDetail::ResolvePresetColors(cfg.preset, s.bg_color, s.border_color, s.text_color);
        } else if (cfg.bg_color.w > 0.0f) {
            s.bg_color     = cfg.bg_color;
            s.border_color = (cfg.border_color.w > 0.0f) ? cfg.border_color : InfoCardDetail::LerpColor(cfg.bg_color, ImVec4(0.5f, 0.5f, 0.5f, 1.0f), 0.35f);
            s.text_color   = (cfg.text_color.w > 0.0f)
                ? cfg.text_color
                : (InfoCardDetail::IsColorLight(cfg.bg_color) ? ImVec4(0.06f, 0.09f, 0.16f, 1.0f) : ImVec4(0.92f, 0.94f, 0.97f, 1.0f));
        } else {
            // Theme-aware default: InfoNote on light host themes, IdeInspector on dark host themes
            const InfoCardPreset auto_preset = InfoCardDetail::IsHostThemeLight()
                ? InfoCardPreset::InfoNote
                : InfoCardPreset::IdeInspector;
            InfoCardDetail::ResolvePresetColors(auto_preset, s.bg_color, s.border_color, s.text_color);
        }
        s.padding        = cfg.padding;
        s.item_spacing   = cfg.item_spacing;
        s.frame_padding  = cfg.frame_padding;
        s.indent_spacing = cfg.indent_spacing;
        s.font           = cfg.font;
        s.font_scale     = scale;
        s.header         = cfg.header;
        return s;
    }

    inline bool BeginInfoBoxImpl(const char* id,
                                 bool* p_open,
                                 const ImVec2& anchor_min,
                                 const ImVec2& anchor_max,
                                 const InfoBoxConfig& cfg,
                                 const ImVec2* premeasured_body_size) {
        if (!id || !id[0]) return false;
        const ImGuiID box_id = ImGui::GetID(id);
        InfoBoxRuntimeState& rt = GetInfoBoxStateMap()[box_id];

        if (!p_open || !(*p_open)) {
            rt.was_open                   = false;
            rt.card.did_offscreen_measure = false;
            rt.card.is_offscreen_frame    = false;
            rt.card.offscreen_clip_pushed = false;
            rt.card.last_size             = ImVec2(0.0f, 0.0f);
            rt.card.perfect_size          = ImVec2(0.0f, 0.0f);
            rt.card.close_button_clicked  = false;
            return false;
        }

        const int cur_frame = ImGui::GetFrameCount();
        const bool just_opened = !rt.was_open;
        if (just_opened) {
            rt.was_open                   = true;
            rt.opened_frame               = cur_frame;
            rt.card.did_offscreen_measure = false;
            rt.card.is_offscreen_frame    = false;
            rt.card.offscreen_clip_pushed     = false;
            rt.card.brought_to_front_onscreen = false;
            rt.card.last_size                 = ImVec2(0.0f, 0.0f);
            rt.card.close_button_clicked      = false;
        }

        if (premeasured_body_size && premeasured_body_size->x > 0.0f && premeasured_body_size->y > 0.0f) {
            rt.card.perfect_size = *premeasured_body_size;
        } else if (just_opened) {
            rt.card.perfect_size = ImVec2(0.0f, 0.0f);
        }

        // Escape dismissal (skip only if Escape happened on the exact opening frame)
        if (cfg.dismiss_on_escape && cur_frame > rt.opened_frame && InfoCardDetail::IsEscapePressedCompat()) {
            *p_open                           = false;
            rt.was_open                       = false;
            rt.card.did_offscreen_measure     = false;
            rt.card.is_offscreen_frame        = false;
            rt.card.offscreen_clip_pushed     = false;
            rt.card.brought_to_front_onscreen = false;
            return false;
        }

        const float scale = ResolveInfoBoxScale(cfg);
        if (std::abs(scale - rt.card.last_scale) > 0.001f) {
            rt.card.last_scale = scale;
            if (!premeasured_body_size) {
                rt.card.last_size             = ImVec2(0.0f, 0.0f);
                rt.card.did_offscreen_measure = false;
                rt.card.is_offscreen_frame    = false;
                rt.card.offscreen_clip_pushed = false;
            }
        }

        float target_wrap_w = 0.0f;
        bool  should_push_wrap = false;
        if (!premeasured_body_size && cfg.default_wrap_width > 0.0f) {
            const float max_screen_w = (std::max)(100.0f, ImGui::GetIO().DisplaySize.x - 40.0f);
            float min_w = cfg.min_wrap_width * scale;
            float max_w = cfg.max_wrap_width * scale;
            if (min_w < 50.0f * scale) min_w = 50.0f * scale;
            if (max_w < min_w) max_w = min_w;
            if (max_w > max_screen_w) max_w = max_screen_w;
            if (min_w > max_w) min_w = max_w;
            target_wrap_w = cfg.default_wrap_width * scale;
            if (target_wrap_w < min_w) target_wrap_w = min_w;
            if (target_wrap_w > max_w) target_wrap_w = max_w;
            should_push_wrap = true;
        }

        const InfoCardStyle card_style = BuildCardStyleFromInfoBox(cfg, scale);
        char win_name[36];
        snprintf(win_name, sizeof(win_name), "##IB_%08X", static_cast<unsigned int>(box_id));

        BeginInfoCard(win_name, anchor_min, anchor_max, card_style, rt.card,
                      0, cfg.interactive, false, cfg.show_close_button, target_wrap_w);

        if (should_push_wrap) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + target_wrap_w);
        }

        ActiveInfoBoxFrame frame;
        frame.id                       = box_id;
        frame.p_open                   = p_open;
        frame.dismiss_on_outside_click = cfg.dismiss_on_outside_click;
        frame.dismiss_on_escape        = cfg.dismiss_on_escape;
        frame.wrap_pos_pushed          = should_push_wrap;
        frame.anchor_min               = anchor_min;
        frame.anchor_max               = anchor_max;
        GetActiveInfoBoxStack().push_back(frame);
        return true;
    }

} // namespace InfoBoxDetail

inline bool BeginInfoBox(const char* id,
                         bool* p_open,
                         const ImVec2& anchor_min,
                         const ImVec2& anchor_max,
                         const InfoBoxConfig& cfg = InfoBoxConfig()) {
    return InfoBoxDetail::BeginInfoBoxImpl(id, p_open, anchor_min, anchor_max, cfg, nullptr);
}

inline void EndInfoBox() {
    auto& stack = InfoBoxDetail::GetActiveInfoBoxStack();
    if (stack.empty()) return;
    const InfoBoxDetail::ActiveInfoBoxFrame frame = stack.back();
    stack.pop_back();

    InfoBoxDetail::InfoBoxRuntimeState& rt = InfoBoxDetail::GetInfoBoxStateMap()[frame.id];
    const bool was_offscreen_measure = rt.card.is_offscreen_frame;

    if (frame.wrap_pos_pushed) {
        ImGui::PopTextWrapPos();
    }
    EndInfoCard(rt.card);

    if (!frame.p_open || !(*frame.p_open)) {
        rt.was_open = false;
        return;
    }

    const int cur_frame = ImGui::GetFrameCount();
    bool should_close = rt.card.close_button_clicked;

    if (!should_close && frame.dismiss_on_outside_click && !was_offscreen_measure && cur_frame > rt.opened_frame) {
        const bool any_click = ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2);
        if (any_click) {
            const ImVec2 mp   = ImGui::GetMousePos();
            const ImVec2 wpos = rt.card.last_window_pos;
            const ImVec2 wsz  = rt.card.last_window_size;
            const bool inside_card = (wsz.x > 0.0f && wsz.y > 0.0f &&
                                      mp.x >= wpos.x && mp.x <= wpos.x + wsz.x &&
                                      mp.y >= wpos.y && mp.y <= wpos.y + wsz.y);
            // Skip outside-click dismissal when the user clicks the anchor trigger itself so
            // toggle buttons (`if (Button(...)) open = !open;`) close cleanly on MouseUp
            // instead of closing on MouseDown and immediately re-opening on MouseUp.
            const bool inside_anchor = (frame.anchor_max.x > frame.anchor_min.x &&
                                        frame.anchor_max.y > frame.anchor_min.y &&
                                        mp.x >= frame.anchor_min.x && mp.x <= frame.anchor_max.x &&
                                        mp.y >= frame.anchor_min.y && mp.y <= frame.anchor_max.y);
            if (!inside_card && !inside_anchor) {
                should_close = true;
            }
        }
    }

    if (should_close) {
        *frame.p_open                     = false;
        rt.was_open                       = false;
        rt.card.did_offscreen_measure     = false;
        rt.card.is_offscreen_frame        = false;
        rt.card.offscreen_clip_pushed     = false;
        rt.card.brought_to_front_onscreen = false;
        rt.card.close_button_clicked      = false;
    }
}

inline bool ShowInfoBoxMD(const char* id,
                          bool* p_open,
                          const ImVec2& anchor_min,
                          const ImVec2& anchor_max,
                          const char* markdown_text,
                          const InfoBoxConfig& cfg = InfoBoxConfig()) {
    if (!id || !id[0] || !p_open || !(*p_open)) {
        // Still allow cleanup when closed
        if (id && id[0]) {
            InfoBoxDetail::BeginInfoBoxImpl(id, p_open, anchor_min, anchor_max, cfg, nullptr);
        }
        return false;
    }

    const char* safe_md = markdown_text ? markdown_text : "";
    const ImGuiID box_id = ImGui::GetID(id);
    InfoBoxDetail::InfoBoxRuntimeState& rt = InfoBoxDetail::GetInfoBoxStateMap()[box_id];
    const float scale = InfoBoxDetail::ResolveInfoBoxScale(cfg);
    const ImGuiID content_hash = ImHashStr(safe_md);

    const bool scale_changed = (std::abs(scale - rt.card.last_scale) > 0.001f);
    if (content_hash != rt.card.last_content_hash || scale_changed || rt.card.perfect_size.x <= 0.0f) {
        rt.card.last_content_hash = content_hash;
        rt.card.last_scale        = scale;
        rt.card.perfect_size      = ImVec2(0.0f, 0.0f);
        rt.card.cached_wrap_width = 0.0f;

        const float max_screen_w = (std::max)(100.0f, ImGui::GetIO().DisplaySize.x - 40.0f);
        const bool  no_wrap      = (cfg.default_wrap_width < 0.0f);
        float min_w = cfg.min_wrap_width * scale;
        float max_w = cfg.max_wrap_width * scale;
        if (min_w < 50.0f * scale) min_w = 50.0f * scale;
        if (max_w < min_w) max_w = min_w;
        if (max_w > max_screen_w) max_w = max_screen_w;
        if (min_w > max_w) min_w = max_w;
        float def_w = (cfg.default_wrap_width > 0.0f) ? (cfg.default_wrap_width * scale) : (380.0f * scale);
        def_w = (def_w < min_w) ? min_w : ((def_w > max_w) ? max_w : def_w);

        if (InfoCardDetail::InfoBoxMarkdownMeasureFn mfn = InfoCardDetail::GetInfoBoxMarkdownMeasurer()) {
            float resolved_wrap = no_wrap ? -1.0f : def_w;
            const ImVec2 msz = mfn(box_id, safe_md, no_wrap ? -1.0f : def_w, min_w, max_w, scale, &resolved_wrap);
            if (msz.x > 0.0f && msz.y > 0.0f) {
                rt.card.perfect_size      = msz;
                rt.card.cached_wrap_width = resolved_wrap;
            }
        } else {
            // Standalone plain-text fallback measurement when Markdown extension is not included
            ImFont* f = InfoCardDetail::ResolveBaseCardFont(cfg.font);
            if (!f) f = ImGui::GetFont();
            float base_px = InfoCardDetail::GetFontNativeSizeCompat(f);
            if (base_px <= 0.0f) base_px = 14.0f;
            const float eff_px = base_px * InfoCardDetail::GetGlobalFontScaleCompat() * scale;
            if (no_wrap) {
                rt.card.perfect_size      = f->CalcTextSizeA(eff_px, FLT_MAX, -1.0f, safe_md);
                rt.card.cached_wrap_width = -1.0f;
            } else {
                float eff_wrap = def_w;
                const float max_tok_w = TimedTooltip::Detail::MeasureMaxUnbreakableTokenWidth(safe_md, f, eff_px);
                if (max_tok_w > eff_wrap) {
                    eff_wrap = (std::min)(std::ceil(max_tok_w) + 6.0f * scale, max_w);
                }
                const ImVec2 raw_sz = f->CalcTextSizeA(eff_px, FLT_MAX, -1.0f, safe_md);
                const float orphan_lim = (std::min)(eff_wrap * 1.12f, max_w);
                if (raw_sz.x <= orphan_lim) {
                    eff_wrap = (std::min)((std::max)(eff_wrap, std::ceil(raw_sz.x) + 4.0f * scale), max_w);
                    rt.card.perfect_size = raw_sz;
                } else {
                    rt.card.perfect_size = f->CalcTextSizeA(eff_px, FLT_MAX, eff_wrap, safe_md);
                }
                rt.card.cached_wrap_width = eff_wrap;
            }
            rt.card.perfect_size.x = std::ceil(rt.card.perfect_size.x);
            rt.card.perfect_size.y = std::ceil(rt.card.perfect_size.y);
        }
    }

    const ImVec2 pre_sz = rt.card.perfect_size;
    if (!InfoBoxDetail::BeginInfoBoxImpl(id, p_open, anchor_min, anchor_max, cfg,
                                         (pre_sz.x > 0.0f && pre_sz.y > 0.0f) ? &pre_sz : nullptr)) {
        return false;
    }

    const float render_wrap = (cfg.default_wrap_width < 0.0f)
        ? -1.0f
        : ((rt.card.cached_wrap_width > 0.0f) ? rt.card.cached_wrap_width : (cfg.default_wrap_width * scale));

    if (InfoCardDetail::InfoBoxMarkdownRenderFn rfn = InfoCardDetail::GetInfoBoxMarkdownRenderer()) {
        rfn(safe_md, render_wrap, scale, cfg.interactive);
    } else if (render_wrap < 0.0f) {
        ImGui::TextUnformatted(safe_md);
    } else {
        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + render_wrap);
        ImGui::TextUnformatted(safe_md);
        ImGui::PopTextWrapPos();
    }

    EndInfoBox();
    return true;
}

inline bool ShowInfoBoxMD(const char* id,
                          bool* p_open,
                          const char* markdown_text,
                          const InfoBoxConfig& cfg = InfoBoxConfig()) {
    return ShowInfoBoxMD(id, p_open, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), markdown_text, cfg);
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_TOOLTIP_EXT_READY 1

#if defined(IMGUI_FONT_ROLES_READY) && !defined(IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED)
#define IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED
namespace ImGui {
namespace TimedTooltip {
namespace Detail {
    inline ImFont* ResolveBaseFontViaTypographyRole() {
        if (ImFont* explicit_role = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Regular)) {
            return explicit_role;
        }
        if (ImGui::GetCurrentContext()) {
            ImGuiIO& io = ImGui::GetIO();
            if (io.FontDefault) {
                return io.FontDefault;
            }
            if (io.Fonts && io.Fonts->Fonts.Size > 0) {
                return ImGui::GetFont(ImGui::ImFontRole::Regular);
            }
        }
        return nullptr;
    }
    inline ImFont* ResolveBoldFontViaTypographyRole() {
        return ImGui::GetFont(ImGui::ImFontRole::Bold);
    }
    inline ImFont* ResolveItalicFontViaTypographyRole() {
        return ImGui::GetFont(ImGui::ImFontRole::Italic);
    }
    inline ImFont* ResolveMediumFontViaTypographyRole() {
        return ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Medium);
    }
    struct TimedTooltipTypographyBridgeRunner {
        TimedTooltipTypographyBridgeRunner() {
            GetBaseFontResolver() = &ResolveBaseFontViaTypographyRole;
            ImGui::InfoCardDetail::GetBoldFontResolver()   = &ResolveBoldFontViaTypographyRole;
            ImGui::InfoCardDetail::GetItalicFontResolver() = &ResolveItalicFontViaTypographyRole;
            ImGui::InfoCardDetail::GetMediumFontResolver() = &ResolveMediumFontViaTypographyRole;
        }
    };
    static TimedTooltipTypographyBridgeRunner s_TimedTooltipTypographyBridgeRunner;
} // namespace Detail
} // namespace TimedTooltip
} // namespace ImGui
#endif

#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGUI_INFOCARD_ICONS_BRIDGE_DEFINED)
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

#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
#if defined(__has_include)
#if __has_include("../Markdown/imgui_markdown_ext.h")
#include "../Markdown/imgui_markdown_ext.h"
#elif __has_include("imgui_markdown_ext.h")
#include "imgui_markdown_ext.h"
#endif
#endif
#endif

#endif // IMGUI_TOOLTIP_EXT_H
#endif // !IMGUI_DISABLE_TIMED_TOOLTIP
