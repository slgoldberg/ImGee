// ============================================================================
// ImGee Extension: Passive HUD Overlay Canvas (imgui_overlay_canvas.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone, domain-neutral Layer-2 passive HUD overlay engine for arbitrary
// screen-grid callout bubbles, anti-aliased HUD labels, and rounded glass
// badges. Designed for single-pass rendering onto an overlay window's
// ImDrawList with zero ImGui widget, focus, hover, or input capture:
//
//   - Per-instance ImGui::OverlayCanvas (zero global singletons; multiple
//     plugins or subsystems stay 100% isolated).
//   - Double-buffered immediate frame API (BeginImmediateFrame -> Add* ->
//     CommitImmediateFrame) so async draw-submission callbacks never flicker
//     against overlay render passes.
//   - Retained / wall-clock TTL API (Post* / RemoveRetained / PruneExpired)
//     for event- or loop-driven callers.
//   - Synchronous off-frame-safe MeasureOverlayBubble() using direct
//     ImFont::CalcTextSizeA() (never ImGui::CalcTextSize()) so callers outside
//     ImGui::NewFrame() / ImGui::Begin() get exact layout parity for vertical
//     stacking.
//   - Dual coordinate origins (TopLeft +Y down, BottomLeft +Y up), automatic
//     canvas-bounds clamping, theme dark/light polarity, and opt-in pure
//     ImDrawList inline styled spans.
//
// Zero XPLM / ImgWindow / imgui_internal.h dependencies -- compiles standalone
// against pure upstream Dear ImGui (v1.84.2 through v1.92+).
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_OVERLAY
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_OVERLAY) && \
    !defined(CONTRIB_DISABLE_OVERLAY) && \
    !defined(IMGUI_DISABLE_OVERLAY)

#ifndef IMGUI_OVERLAY_CANVAS_H
#define IMGUI_OVERLAY_CANVAS_H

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
#if defined(__has_include)
    #if __has_include("../Typography/imgui_font_roles.h")
        #include "../Typography/imgui_font_roles.h"
    #endif
#else
    #include "../Typography/imgui_font_roles.h"
#endif

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ImGui {

// ============================================================================
// 1. Public Enums, Item Descriptors & Measurement Metrics
// ============================================================================

enum class OverlayCoordOrigin : int {
    TopLeft    = 0, // Standard ImGui coordinates (+Y downward from canvas top)
    BottomLeft = 1  // Bottom-left screen coordinates (+Y upward from canvas bottom)
};

enum class OverlayBubbleTier : int {
    Compact  = 0, // Compact callout bubble  (title ~13px bold, body ~11.5px regular)
    Standard = 1, // Standard callout bubble (title ~15px bold, body ~13.5px regular)
    Large    = 2  // Large callout bubble    (title ~18px bold, body ~16.0px regular)
};

struct OverlayBubbleItem {
    float                    x                  = 0.0f;
    float                    y                  = 0.0f;
    OverlayCoordOrigin       origin             = OverlayCoordOrigin::TopLeft;
    OverlayBubbleTier        tier               = OverlayBubbleTier::Compact;
    std::string              title;
    std::vector<std::string> lines;
    std::string              body;                        // Optional convenience string split on '\n' if non-empty
    bool                     show_pointer_notch = true;   // Classic speech-bubble pointer notch at bottom-left (x, y)
    bool                     clamp_to_canvas    = true;   // Keep bubble fully inside [margin, canvas_size - margin]
    bool                     use_styled_text    = false;  // Plain text default; opt-in pure-DrawList inline styled spans
    float                    max_width          = 0.0f;   // <= 0 auto-fits longest line up to tier/canvas cap
    float                    bg_alpha           = 0.86f;  // Translucent glass card alpha (honors active theme polarity)
    ImVec4                   accent_color       = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w > 0 draws accent stripe & border tint
    float                    ttl_sec            = 0.0f;   // For retained items; <= 0 = persistent until removed
};

struct OverlayTextItem {
    float              x               = 0.0f;
    float              y               = 0.0f;
    OverlayCoordOrigin origin          = OverlayCoordOrigin::TopLeft;
    std::string        text;
#if defined(IMGUI_FONT_ROLES_H)
    ImFontRole         font_role       = ImFontRole::Regular;
#else
    int                font_role       = 0;
#endif
    float              font_scale      = 1.0f;   // Multiplier applied to resolved font size (<= 0 treated as 1.0)
    ImVec4             color           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w <= 0 uses active theme text color
    bool               drop_shadow     = true;   // Subtle contrasting drop shadow for daylight legibility
    bool               pill_bg         = false;  // Optional translucent glass pill backdrop behind text
    bool               use_styled_text = false;  // Plain text default; opt-in pure-DrawList inline styled spans
    bool               clamp_to_canvas = true;
    float              ttl_sec         = 0.0f;   // For retained items; <= 0 = persistent until removed
};

struct OverlayBadgeItem {
    float              x               = 0.0f;
    float              y               = 0.0f;
    OverlayCoordOrigin origin          = OverlayCoordOrigin::TopLeft;
    float              anchor_x        = 0.0f;   // [0..1]: 0 = left at x, 0.5 = centered on x, 1 = right at x
    float              anchor_y        = 0.0f;   // [0..1]: 0 = top at y (TopLeft) or bottom at y (BottomLeft), 0.5 = centered
    std::string        text;
#if defined(IMGUI_FONT_ROLES_H)
    ImFontRole         font_role       = ImFontRole::Bold;
#else
    int                font_role       = 3;
#endif
    float              font_scale      = 0.92f;  // Compact pill typography multiplier (<= 0 treated as 1.0)
    ImVec4             bg_color        = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w <= 0 uses theme-polarized glass fill
    ImVec4             border_color    = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w <= 0 uses theme-polarized 1px border
    ImVec4             text_color      = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w <= 0 uses active theme text color
    ImVec4             dot_color       = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // w > 0 draws leading status dot
    float              rounding        = -1.0f;  // < 0 = full pill (height * 0.5f); >= 0 = explicit radius
    ImVec2             padding         = ImVec2(10.0f, 4.0f);
    bool               clamp_to_canvas = true;
    float              ttl_sec         = 0.0f;   // For retained items; <= 0 = persistent until removed
};

struct OverlayBubbleMetrics {
    float width        = 0.0f; // Outer card width
    float height       = 0.0f; // Outer card height (excluding pointer notch)
    float notch_height = 0.0f; // Pointer notch height (0 when show_pointer_notch == false)
    float total_height = 0.0f; // height + notch_height (full vertical footprint for stacking)
};

// ============================================================================
// 2. Internal Layout, Off-Frame Font Resolution & Pure-DrawList Helpers
// ============================================================================

namespace OverlayCanvasDetail {

    static constexpr float kClampMargin = 6.0f;

    inline float ClampFloat(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    inline float Clamp01(float v) {
        return ClampFloat(v, 0.0f, 1.0f);
    }

    inline double ResolveTime(double now_sec) {
        if (now_sec >= 0.0) return now_sec;
        if (ImGui::GetCurrentContext() != nullptr) return ImGui::GetTime();
        return 0.0;
    }

    // Cross-version ImDrawList stroke helpers (ImGui v1.80 .. v1.92.8+)
    inline void StrokeRectCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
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

    inline void PathStrokeCompat(ImDrawList* dl, ImU32 col, float thickness, bool closed) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, thickness, closed ? ImDrawFlags_Closed : ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->PathStroke(col, closed ? ImDrawFlags_Closed : ImDrawFlags_None, thickness);
#else
        dl->PathStroke(col, closed, thickness);
#endif
    }

    // Off-frame-safe readiness check before calling ImFont::CalcTextSizeA()
    inline bool IsFontReady(ImFont* font) {
        if (!font || !font->IsLoaded()) return false;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        return (font->LastBaked != nullptr) || (font->OwnerAtlas != nullptr && font->OwnerAtlas->Builder != nullptr);
#else
        return font->Glyphs.Size > 0;
#endif
    }

    // Base natural size of a resolved ImFont (safe off-frame across v1.84.2 .. v1.92+)
    inline float GetFontNaturalSize(const ImFont* font) {
        if (font) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            if (font->LegacySize > 0.0f) return font->LegacySize;
#else
            if (font->FontSize > 0.0f) return font->FontSize;
#endif
        }
        return 14.0f;
    }

    // Off-frame-safe font resolution (never requires CurrentWindow != nullptr)
    inline ImFont* ResolveFontByRoleIndex(int role_idx) {
#if defined(IMGUI_FONT_ROLES_H)
        if (role_idx >= 0 && role_idx < static_cast<int>(ImFontRole::Count)) {
            ImFont* role_font = ImGui::GetFont(static_cast<ImFontRole>(role_idx));
            if (role_font) return role_font;
        }
#else
        (void)role_idx;
#endif
        if (ImGui::GetCurrentContext() == nullptr) {
            return nullptr;
        }
        ImFont* active = ImGui::GetFont();
        if (active) return active;
        ImGuiIO& io = ImGui::GetIO();
        if (io.FontDefault) return io.FontDefault;
        if (io.Fonts && io.Fonts->Fonts.Size > 0) {
            return io.Fonts->Fonts[0];
        }
        return nullptr;
    }

#if defined(IMGUI_FONT_ROLES_H)
    inline int RoleToIndex(ImFontRole role) { return static_cast<int>(role); }
#else
    inline int RoleToIndex(int role) { return role; }
#endif

    struct BubbleTierSpec {
        float title_size    = 13.0f;
        float body_size     = 11.5f;
        float pad_x         = 9.0f;
        float pad_y         = 6.0f;
        float title_gap     = 3.0f;
        float line_gap      = 2.0f;
        float rounding      = 6.0f;
        float notch_w       = 10.0f;
        float notch_h       = 6.0f;
        float default_max_w = 460.0f;
    };

    inline BubbleTierSpec GetTierSpec(OverlayBubbleTier tier) {
        BubbleTierSpec s;
        switch (tier) {
            case OverlayBubbleTier::Large:
                s.title_size    = 18.0f;
                s.body_size     = 16.0f;
                s.pad_x         = 14.0f;
                s.pad_y         = 10.0f;
                s.title_gap     = 5.0f;
                s.line_gap      = 3.0f;
                s.rounding      = 8.0f;
                s.notch_w       = 14.0f;
                s.notch_h       = 8.0f;
                s.default_max_w = 680.0f;
                break;
            case OverlayBubbleTier::Standard:
                s.title_size    = 15.0f;
                s.body_size     = 13.5f;
                s.pad_x         = 11.0f;
                s.pad_y         = 8.0f;
                s.title_gap     = 4.0f;
                s.line_gap      = 2.5f;
                s.rounding      = 7.0f;
                s.notch_w       = 12.0f;
                s.notch_h       = 7.0f;
                s.default_max_w = 560.0f;
                break;
            case OverlayBubbleTier::Compact:
            default:
                s.title_size    = 13.0f;
                s.body_size     = 11.5f;
                s.pad_x         = 9.0f;
                s.pad_y         = 6.0f;
                s.title_gap     = 3.0f;
                s.line_gap      = 2.0f;
                s.rounding      = 6.0f;
                s.notch_w       = 10.0f;
                s.notch_h       = 6.0f;
                s.default_max_w = 460.0f;
                break;
        }
        return s;
    }

    inline ImFont* ResolveBubbleTitleFont(OverlayBubbleTier tier) {
#if defined(IMGUI_FONT_ROLES_H)
    #if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        (void)tier;
        return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Bold));
    #else
        if (tier == OverlayBubbleTier::Large) {
            return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::BoldLarge));
        }
        return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Bold));
    #endif
#else
        (void)tier;
        return ResolveFontByRoleIndex(3);
#endif
    }

    inline ImFont* ResolveBubbleBodyFont(OverlayBubbleTier tier) {
#if defined(IMGUI_FONT_ROLES_H)
    #if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        (void)tier;
        return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Regular));
    #else
        if (tier == OverlayBubbleTier::Compact) {
            return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Small));
        }
        if (tier == OverlayBubbleTier::Large) {
            return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Title));
        }
        return ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Regular));
    #endif
#else
        (void)tier;
        return ResolveFontByRoleIndex(0);
#endif
    }

    // Analytic fallback text measurement when GImGui == nullptr or font atlas is not yet built
    inline ImVec2 AnalyticMeasureText(float font_size, float wrap_w, const char* begin, const char* end) {
        const float eff_size = (font_size > 1.0f) ? font_size : 13.0f;
        if (!begin || begin >= end) {
            return ImVec2(0.0f, eff_size);
        }
        const float avg_char_w = eff_size * 0.56f;
        float max_line_w = 0.0f;
        int line_count = 0;
        const char* p = begin;
        while (p <= end) {
            const char* nl = p;
            while (nl < end && *nl != '\n') ++nl;
            size_t chars = 0;
            for (const char* q = p; q < nl; ++q) {
                const unsigned char b = static_cast<unsigned char>(*q);
                if (b == '\r') continue;
                // Count UTF-8 leading bytes
                if ((b & 0xC0u) != 0x80u) ++chars;
            }
            const float raw_w = static_cast<float>(chars) * avg_char_w;
            if (wrap_w > 0.0f && raw_w > wrap_w) {
                const int wrapped_lines = static_cast<int>(std::ceil(raw_w / wrap_w));
                line_count += (wrapped_lines > 0) ? wrapped_lines : 1;
                max_line_w = (std::max)(max_line_w, wrap_w);
            } else {
                line_count += 1;
                max_line_w = (std::max)(max_line_w, raw_w);
            }
            if (nl >= end) break;
            p = nl + 1;
        }
        if (line_count < 1) line_count = 1;
        return ImVec2(max_line_w, static_cast<float>(line_count) * eff_size);
    }

    // Off-frame-safe exact text measurement via ImFont::CalcTextSizeA()
    inline ImVec2 MeasurePlainText(ImFont* font, float font_size, float wrap_w,
                                   const char* begin, const char* end) {
        const float eff_size = (font_size > 1.0f) ? font_size : 13.0f;
        if (!begin || begin >= end) {
            return ImVec2(0.0f, eff_size);
        }
        if (IsFontReady(font)) {
            return font->CalcTextSizeA(eff_size, FLT_MAX, wrap_w, begin, end);
        }
        return AnalyticMeasureText(eff_size, wrap_w, begin, end);
    }

    inline ImVec2 MeasurePlainTextStr(ImFont* font, float font_size, float wrap_w, const std::string& s) {
        if (s.empty()) return ImVec2(0.0f, (font_size > 1.0f) ? font_size : 13.0f);
        return MeasurePlainText(font, font_size, wrap_w, s.data(), s.data() + s.size());
    }

    // Split text on '\n' (stripping trailing '\r') and append to out_lines
    inline void AppendSplitLines(const std::string& text, std::vector<std::string>& out_lines) {
        if (text.empty()) return;
        size_t pos = 0;
        while (pos <= text.size()) {
            size_t nl = text.find('\n', pos);
            size_t seg_end = (nl == std::string::npos) ? text.size() : nl;
            if (seg_end > pos && text[seg_end - 1] == '\r') {
                --seg_end;
            }
            // Do not fabricate a trailing blank line from a single terminal '\n'
            if (nl == std::string::npos && pos == text.size()) {
                break;
            }
            out_lines.push_back(text.substr(pos, seg_end - pos));
            if (nl == std::string::npos) break;
            pos = nl + 1;
        }
    }

    // ========================================================================
    // Lightweight Pure-ImDrawList Inline Styled Spans (opt-in use_styled_text)
    // Supports: <b>, <i>, <code>, <dim>, <color=...>, <badge>, <pill>, <kbd>
    // ========================================================================

    enum class InlineChipKind : int {
        None  = 0,
        Code  = 1,
        Badge = 2,
        Pill  = 3,
        Kbd   = 4
    };

    struct InlineSpan {
        std::string    text;
        bool           bold      = false;
        bool           italic    = false;
        bool           mono      = false;
        bool           dim       = false;
        bool           has_color = false;
        ImVec4         color     = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        InlineChipKind chip      = InlineChipKind::None;
    };

    inline bool ParseColorToken(const std::string& tok, ImVec4& out_col) {
        if (tok.empty()) return false;
        if (tok[0] == '#' && (tok.size() == 7 || tok.size() == 9)) {
            char* endp = nullptr;
            unsigned long val = std::strtoul(tok.c_str() + 1, &endp, 16);
            if (!endp || *endp != '\0') return false;
            if (tok.size() == 7) {
                const float r = static_cast<float>((val >> 16) & 0xFFu) / 255.0f;
                const float g = static_cast<float>((val >> 8) & 0xFFu) / 255.0f;
                const float b = static_cast<float>(val & 0xFFu) / 255.0f;
                out_col = ImVec4(r, g, b, 1.0f);
                return true;
            }
            const float r = static_cast<float>((val >> 24) & 0xFFu) / 255.0f;
            const float g = static_cast<float>((val >> 16) & 0xFFu) / 255.0f;
            const float b = static_cast<float>((val >> 8) & 0xFFu) / 255.0f;
            const float a = static_cast<float>(val & 0xFFu) / 255.0f;
            out_col = ImVec4(r, g, b, a);
            return true;
        }
        std::string lower;
        lower.reserve(tok.size());
        for (char ch : tok) {
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        }
        if (lower == "red" || lower == "error")    { out_col = ImVec4(0.95f, 0.36f, 0.36f, 1.0f); return true; }
        if (lower == "green" || lower == "ok" || lower == "success") { out_col = ImVec4(0.35f, 0.85f, 0.48f, 1.0f); return true; }
        if (lower == "amber" || lower == "warning" || lower == "orange") { out_col = ImVec4(0.96f, 0.70f, 0.25f, 1.0f); return true; }
        if (lower == "yellow")                     { out_col = ImVec4(0.97f, 0.86f, 0.34f, 1.0f); return true; }
        if (lower == "blue" || lower == "info")    { out_col = ImVec4(0.42f, 0.72f, 0.98f, 1.0f); return true; }
        if (lower == "cyan")                       { out_col = ImVec4(0.32f, 0.86f, 0.92f, 1.0f); return true; }
        if (lower == "white")                      { out_col = ImVec4(0.98f, 0.99f, 1.00f, 1.0f); return true; }
        if (lower == "muted" || lower == "gray" || lower == "grey") { out_col = ImVec4(0.65f, 0.69f, 0.75f, 0.92f); return true; }
        return false;
    }

    inline void ParseInlineStyledSpans(const std::string& input, std::vector<InlineSpan>& out_spans) {
        out_spans.clear();
        if (input.empty()) return;

        bool bold = false;
        bool italic = false;
        bool mono = false;
        bool dim = false;
        InlineChipKind chip = InlineChipKind::None;
        std::vector<ImVec4> color_stack;

        auto flush_text = [&](const std::string& buf) {
            if (buf.empty()) return;
            InlineSpan sp;
            sp.text      = buf;
            sp.bold      = bold;
            sp.italic    = italic;
            sp.mono      = mono;
            sp.dim       = dim;
            sp.has_color = !color_stack.empty();
            sp.color     = color_stack.empty() ? ImVec4(1, 1, 1, 1) : color_stack.back();
            sp.chip      = chip;
            out_spans.push_back(std::move(sp));
        };

        std::string cur;
        size_t i = 0;
        const size_t n = input.size();
        while (i < n) {
            if (input[i] == '<') {
                size_t close_pos = input.find('>', i + 1);
                if (close_pos != std::string::npos && close_pos > i + 1) {
                    const std::string raw_tag = input.substr(i + 1, close_pos - (i + 1));
                    std::string tag_lower;
                    tag_lower.reserve(raw_tag.size());
                    for (char ch : raw_tag) {
                        tag_lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                    }
                    bool recognized = true;
                    if (tag_lower == "b" || tag_lower == "strong") {
                        flush_text(cur); cur.clear(); bold = true;
                    } else if (tag_lower == "/b" || tag_lower == "/strong") {
                        flush_text(cur); cur.clear(); bold = false;
                    } else if (tag_lower == "i" || tag_lower == "em") {
                        flush_text(cur); cur.clear(); italic = true;
                    } else if (tag_lower == "/i" || tag_lower == "/em") {
                        flush_text(cur); cur.clear(); italic = false;
                    } else if (tag_lower == "code") {
                        flush_text(cur); cur.clear(); mono = true; chip = InlineChipKind::Code;
                    } else if (tag_lower == "/code") {
                        flush_text(cur); cur.clear(); mono = false; if (chip == InlineChipKind::Code) chip = InlineChipKind::None;
                    } else if (tag_lower == "dim" || tag_lower == "muted") {
                        flush_text(cur); cur.clear(); dim = true;
                    } else if (tag_lower == "/dim" || tag_lower == "/muted") {
                        flush_text(cur); cur.clear(); dim = false;
                    } else if (tag_lower == "badge") {
                        flush_text(cur); cur.clear(); chip = InlineChipKind::Badge;
                    } else if (tag_lower == "/badge") {
                        flush_text(cur); cur.clear(); if (chip == InlineChipKind::Badge) chip = InlineChipKind::None;
                    } else if (tag_lower == "pill") {
                        flush_text(cur); cur.clear(); chip = InlineChipKind::Pill;
                    } else if (tag_lower == "/pill") {
                        flush_text(cur); cur.clear(); if (chip == InlineChipKind::Pill) chip = InlineChipKind::None;
                    } else if (tag_lower == "kbd") {
                        flush_text(cur); cur.clear(); mono = true; chip = InlineChipKind::Kbd;
                    } else if (tag_lower == "/kbd") {
                        flush_text(cur); cur.clear(); mono = false; if (chip == InlineChipKind::Kbd) chip = InlineChipKind::None;
                    } else if (tag_lower.rfind("color=", 0) == 0) {
                        ImVec4 parsed;
                        if (ParseColorToken(raw_tag.substr(6), parsed)) {
                            flush_text(cur); cur.clear(); color_stack.push_back(parsed);
                        } else {
                            recognized = false;
                        }
                    } else if (tag_lower == "/color") {
                        flush_text(cur); cur.clear();
                        if (!color_stack.empty()) color_stack.pop_back();
                    } else {
                        recognized = false;
                    }

                    if (recognized) {
                        i = close_pos + 1;
                        continue;
                    }
                }
            }
            cur.push_back(input[i]);
            ++i;
        }
        flush_text(cur);
    }

    inline ImFont* ResolveSpanFont(const InlineSpan& sp, ImFont* base_font) {
#if defined(IMGUI_FONT_ROLES_H)
        if (sp.mono) {
            ImFont* f = ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Monospace));
            if (f) return f;
        }
        if (sp.bold && sp.italic) {
            ImFont* f = ResolveFontByRoleIndex(static_cast<int>(ImFontRole::BoldItalic));
            if (f) return f;
        }
        if (sp.bold) {
            ImFont* f = ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Bold));
            if (f) return f;
        }
        if (sp.italic) {
            ImFont* f = ResolveFontByRoleIndex(static_cast<int>(ImFontRole::Italic));
            if (f) return f;
        }
#else
        (void)sp;
#endif
        return base_font;
    }

    inline ImVec2 MeasureStyledLine(const std::string& line, ImFont* base_font, float font_size) {
        const float eff_size = (font_size > 1.0f) ? font_size : 13.0f;
        if (line.empty()) return ImVec2(0.0f, eff_size);
        std::vector<InlineSpan> spans;
        ParseInlineStyledSpans(line, spans);
        float total_w = 0.0f;
        float max_h = eff_size;
        for (const InlineSpan& sp : spans) {
            ImFont* f = ResolveSpanFont(sp, base_font);
            const ImVec2 sz = MeasurePlainTextStr(f, eff_size, 0.0f, sp.text);
            float pad_x = 0.0f;
            float pad_y = 0.0f;
            if (sp.chip == InlineChipKind::Code || sp.chip == InlineChipKind::Kbd) {
                pad_x = 4.0f;
                pad_y = 1.0f;
            } else if (sp.chip == InlineChipKind::Badge || sp.chip == InlineChipKind::Pill) {
                pad_x = 5.0f;
                pad_y = 1.0f;
            }
            total_w += sz.x + 2.0f * pad_x;
            max_h = (std::max)(max_h, sz.y + 2.0f * pad_y);
        }
        return ImVec2(total_w, max_h);
    }

    inline void DrawStyledLine(ImDrawList* dl, const ImVec2& pos, ImFont* base_font, float font_size,
                               const ImVec4& default_col, bool is_light_theme, const std::string& line,
                               bool drop_shadow) {
        if (!dl || line.empty()) return;
        const float eff_size = (font_size > 1.0f) ? font_size : 13.0f;
        std::vector<InlineSpan> spans;
        ParseInlineStyledSpans(line, spans);
        float cur_x = pos.x;
        for (const InlineSpan& sp : spans) {
            ImFont* f = ResolveSpanFont(sp, base_font);
            const ImVec2 sz = MeasurePlainTextStr(f, eff_size, 0.0f, sp.text);
            ImVec4 col = sp.has_color ? sp.color : default_col;
            if (sp.dim) col.w *= 0.68f;

            float pad_x = 0.0f;
            float pad_y = 0.0f;
            if (sp.chip != InlineChipKind::None) {
                pad_x = (sp.chip == InlineChipKind::Code || sp.chip == InlineChipKind::Kbd) ? 4.0f : 5.0f;
                pad_y = 1.0f;
                const ImVec2 r_min(cur_x, pos.y - pad_y);
                const ImVec2 r_max(cur_x + sz.x + 2.0f * pad_x, pos.y + sz.y + pad_y);
                const float r_rad = (sp.chip == InlineChipKind::Pill) ? ((r_max.y - r_min.y) * 0.5f) : 3.5f;
                ImVec4 chip_bg = is_light_theme
                    ? ImVec4(0.10f, 0.14f, 0.22f, 0.10f)
                    : ImVec4(1.00f, 1.00f, 1.00f, 0.12f);
                ImVec4 chip_bd = is_light_theme
                    ? ImVec4(0.10f, 0.14f, 0.22f, 0.24f)
                    : ImVec4(1.00f, 1.00f, 1.00f, 0.24f);
                if (sp.has_color && (sp.chip == InlineChipKind::Badge || sp.chip == InlineChipKind::Pill)) {
                    chip_bg = ImVec4(sp.color.x, sp.color.y, sp.color.z, is_light_theme ? 0.18f : 0.24f);
                    chip_bd = ImVec4(sp.color.x, sp.color.y, sp.color.z, 0.60f);
                }
                dl->AddRectFilled(r_min, r_max, ImGui::ColorConvertFloat4ToU32(chip_bg), r_rad);
                StrokeRectCompat(dl, r_min, r_max, ImGui::ColorConvertFloat4ToU32(chip_bd), r_rad, 1.0f);
            }

            const ImVec2 txt_pos(cur_x + pad_x, pos.y);
            if (drop_shadow && sp.chip == InlineChipKind::None) {
                const float lum = 0.2126f * col.x + 0.7152f * col.y + 0.0722f * col.z;
                const ImU32 sh_col = (lum > 0.45f)
                    ? ImGui::ColorConvertFloat4ToU32(ImVec4(0.0f, 0.0f, 0.0f, 0.72f * col.w))
                    : ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, 0.55f * col.w));
                dl->AddText(f, eff_size, ImVec2(txt_pos.x + 1.0f, txt_pos.y + 1.0f), sh_col,
                            sp.text.data(), sp.text.data() + sp.text.size(), 0.0f);
            }
            dl->AddText(f, eff_size, txt_pos, ImGui::ColorConvertFloat4ToU32(col),
                        sp.text.data(), sp.text.data() + sp.text.size(), 0.0f);
            cur_x += sz.x + 2.0f * pad_x;
        }
    }

    // ========================================================================
    // Shared Bubble Layout Computation (100% identical for Measure & Render)
    // ========================================================================

    struct BubbleLayout {
        OverlayBubbleMetrics     metrics;
        BubbleTierSpec           spec;
        ImFont*                  title_font = nullptr;
        ImFont*                  body_font  = nullptr;
        float                    wrap_w     = 0.0f;
        float                    title_h    = 0.0f;
        std::vector<std::string> body_lines;
        std::vector<float>       body_line_heights;
    };

    inline BubbleLayout ComputeBubbleLayout(const OverlayBubbleItem& item, float max_canvas_w) {
        BubbleLayout out;
        out.spec       = GetTierSpec(item.tier);
        out.title_font = ResolveBubbleTitleFont(item.tier);
        out.body_font  = ResolveBubbleBodyFont(item.tier);

        // Combine explicit lines + optional '\n'-delimited body
        out.body_lines.reserve(item.lines.size() + 4);
        for (const std::string& ln : item.lines) {
            if (ln.find('\n') != std::string::npos) {
                AppendSplitLines(ln, out.body_lines);
            } else {
                out.body_lines.push_back(ln);
            }
        }
        if (!item.body.empty()) {
            AppendSplitLines(item.body, out.body_lines);
        }

        float outer_cap = (item.max_width > 0.0f) ? item.max_width : out.spec.default_max_w;
        if (max_canvas_w > 0.0f) {
            const float canvas_cap = (std::max)(80.0f, max_canvas_w - 2.0f * kClampMargin);
            outer_cap = (std::min)(outer_cap, canvas_cap);
        }
        const float max_inner_w = (std::max)(32.0f, outer_cap - 2.0f * out.spec.pad_x);

        const bool has_title = !item.title.empty();
        float natural_max_w = 0.0f;
        if (has_title) {
            const ImVec2 tsz = item.use_styled_text
                ? MeasureStyledLine(item.title, out.title_font, out.spec.title_size)
                : MeasurePlainTextStr(out.title_font, out.spec.title_size, 0.0f, item.title);
            natural_max_w = (std::max)(natural_max_w, tsz.x);
        }
        for (const std::string& ln : out.body_lines) {
            if (ln.empty()) continue;
            const ImVec2 lsz = item.use_styled_text
                ? MeasureStyledLine(ln, out.body_font, out.spec.body_size)
                : MeasurePlainTextStr(out.body_font, out.spec.body_size, 0.0f, ln);
            natural_max_w = (std::max)(natural_max_w, lsz.x);
        }

        // Plain-text bubbles wrap cleanly when natural width exceeds max_inner_w
        if (!item.use_styled_text && natural_max_w > max_inner_w) {
            out.wrap_w = max_inner_w;
        } else {
            out.wrap_w = 0.0f;
        }

        float measured_inner_w = 0.0f;
        if (has_title) {
            const ImVec2 tsz = item.use_styled_text
                ? MeasureStyledLine(item.title, out.title_font, out.spec.title_size)
                : MeasurePlainTextStr(out.title_font, out.spec.title_size, out.wrap_w, item.title);
            out.title_h = (std::max)(out.spec.title_size, tsz.y);
            measured_inner_w = (std::max)(measured_inner_w, tsz.x);
        }

        out.body_line_heights.reserve(out.body_lines.size());
        for (const std::string& ln : out.body_lines) {
            if (ln.empty()) {
                out.body_line_heights.push_back(out.spec.body_size);
                continue;
            }
            const ImVec2 lsz = item.use_styled_text
                ? MeasureStyledLine(ln, out.body_font, out.spec.body_size)
                : MeasurePlainTextStr(out.body_font, out.spec.body_size, out.wrap_w, ln);
            out.body_line_heights.push_back((std::max)(out.spec.body_size, lsz.y));
            measured_inner_w = (std::max)(measured_inner_w, lsz.x);
        }

        float content_h = 0.0f;
        if (has_title) {
            content_h += out.title_h;
        }
        if (has_title && !out.body_lines.empty()) {
            content_h += out.spec.title_gap;
        }
        for (size_t i = 0; i < out.body_line_heights.size(); ++i) {
            content_h += out.body_line_heights[i];
            if (i + 1 < out.body_line_heights.size()) {
                content_h += out.spec.line_gap;
            }
        }
        if (!has_title && out.body_lines.empty()) {
            content_h = out.spec.body_size;
        }

        const float eff_inner_w = (out.wrap_w > 0.0f)
            ? (std::min)(max_inner_w, (std::max)(measured_inner_w, 24.0f))
            : (std::max)(measured_inner_w, 24.0f);

        out.metrics.width        = std::ceil(eff_inner_w + 2.0f * out.spec.pad_x);
        out.metrics.height       = std::ceil(content_h + 2.0f * out.spec.pad_y);
        out.metrics.notch_height = item.show_pointer_notch ? out.spec.notch_h : 0.0f;
        out.metrics.total_height = out.metrics.height + out.metrics.notch_height;
        return out;
    }

    // Active theme polarity detection (dark vs. light)
    inline bool IsActiveThemeLight() {
        if (ImGui::GetCurrentContext() == nullptr) return false;
        const ImVec4& bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        const float lum = 0.2126f * bg.x + 0.7152f * bg.y + 0.0722f * bg.z;
        return lum > 0.50f;
    }

    struct CardPalette {
        bool   is_light = false;
        ImVec4 bg;
        ImVec4 border;
        ImVec4 title_text;
        ImVec4 body_text;
        ImVec4 shadow;
    };

    inline CardPalette ResolveCardPalette(float bg_alpha, const ImVec4& accent_color) {
        CardPalette p;
        p.is_light = IsActiveThemeLight();
        const float a = Clamp01(bg_alpha);

        ImVec4 style_bg = p.is_light
            ? ImVec4(0.96f, 0.96f, 0.97f, 1.0f)
            : ImVec4(0.11f, 0.12f, 0.15f, 1.0f);
        ImVec4 style_text = p.is_light
            ? ImVec4(0.08f, 0.10f, 0.14f, 1.0f)
            : ImVec4(0.96f, 0.97f, 0.99f, 1.0f);
        if (ImGui::GetCurrentContext() != nullptr) {
            const ImGuiStyle& st = ImGui::GetStyle();
            style_bg   = st.Colors[ImGuiCol_WindowBg];
            style_text = st.Colors[ImGuiCol_Text];
        }

        if (p.is_light) {
            p.bg         = ImVec4(style_bg.x, style_bg.y, style_bg.z, a);
            p.border     = ImVec4(0.12f, 0.16f, 0.24f, 0.28f);
            p.title_text = ImVec4(style_text.x, style_text.y, style_text.z, 1.0f);
            p.body_text  = ImVec4(
                Clamp01(style_text.x + 0.12f),
                Clamp01(style_text.y + 0.12f),
                Clamp01(style_text.z + 0.14f),
                0.96f);
            p.shadow     = ImVec4(0.0f, 0.0f, 0.0f, 0.18f * a);
        } else {
            // Harmonize with active dark theme while keeping strong cockpit readability
            p.bg = ImVec4(
                style_bg.x * 0.65f + 0.08f * 0.35f,
                style_bg.y * 0.65f + 0.09f * 0.35f,
                style_bg.z * 0.65f + 0.12f * 0.35f,
                a);
            p.border     = ImVec4(0.84f, 0.88f, 0.95f, 0.26f);
            p.title_text = ImVec4(style_text.x, style_text.y, style_text.z, 1.0f);
            p.body_text  = ImVec4(
                style_text.x * 0.90f,
                style_text.y * 0.92f,
                style_text.z * 0.95f,
                0.96f);
            p.shadow     = ImVec4(0.0f, 0.0f, 0.0f, 0.36f * a);
        }

        if (accent_color.w > 0.001f) {
            p.border = ImVec4(
                accent_color.x,
                accent_color.y,
                accent_color.z,
                Clamp01(accent_color.w * (p.is_light ? 0.85f : 0.78f)));
        }
        return p;
    }

    inline ImVec2 ToCanvasTopLeft(float x, float y, OverlayCoordOrigin origin, const ImVec2& canvas_size) {
        if (origin == OverlayCoordOrigin::BottomLeft) {
            return ImVec2(x, canvas_size.y - y);
        }
        return ImVec2(x, y);
    }

    // Draw seamless 1px outline around rounded card + optional bottom-left speech notch
    inline void StrokeBubbleContour(ImDrawList* dl, const ImVec2& card_min, const ImVec2& card_max,
                                    float rounding, bool has_notch,
                                    float base_x0, float base_x1, const ImVec2& tip,
                                    ImU32 border_col) {
        if (!dl) return;
        if (!has_notch) {
            StrokeRectCompat(dl, card_min, card_max, border_col, rounding, 1.0f);
            return;
        }
        const float half_w = (card_max.x - card_min.x) * 0.5f;
        const float half_h = (card_max.y - card_min.y) * 0.5f;
        const float r = ClampFloat(rounding, 0.0f, (std::min)(half_w, half_h));

        dl->PathClear();
        if (r > 0.5f) {
            // Clockwise: Top-Left -> Top-Right -> Bottom-Right -> Notch -> Bottom-Left
            dl->PathArcToFast(ImVec2(card_min.x + r, card_min.y + r), r, 6, 9);
            dl->PathArcToFast(ImVec2(card_max.x - r, card_min.y + r), r, 9, 12);
            dl->PathArcToFast(ImVec2(card_max.x - r, card_max.y - r), r, 0, 3);
            dl->PathLineTo(ImVec2(base_x1, card_max.y));
            dl->PathLineTo(tip);
            dl->PathLineTo(ImVec2(base_x0, card_max.y));
            dl->PathArcToFast(ImVec2(card_min.x + r, card_max.y - r), r, 3, 6);
        } else {
            dl->PathLineTo(card_min);
            dl->PathLineTo(ImVec2(card_max.x, card_min.y));
            dl->PathLineTo(card_max);
            dl->PathLineTo(ImVec2(base_x1, card_max.y));
            dl->PathLineTo(tip);
            dl->PathLineTo(ImVec2(base_x0, card_max.y));
            dl->PathLineTo(ImVec2(card_min.x, card_max.y));
        }
        PathStrokeCompat(dl, border_col, 1.0f, true);
    }

    inline void RenderBubble(ImDrawList* dl, const ImVec2& canvas_origin, const ImVec2& canvas_size,
                             const OverlayBubbleItem& item, float top_clamp_margin = kClampMargin) {
        if (!dl) return;
        const BubbleLayout layout = ComputeBubbleLayout(item, canvas_size.x);
        const OverlayBubbleMetrics& m = layout.metrics;
        const BubbleTierSpec& spec = layout.spec;

        const ImVec2 pt = ToCanvasTopLeft(item.x, item.y, item.origin, canvas_size);
        float local_left = pt.x;
        float local_top  = (item.origin == OverlayCoordOrigin::BottomLeft)
            ? (pt.y - m.total_height)
            : pt.y;

        if (item.clamp_to_canvas) {
            const float mx     = (std::min)(kClampMargin, canvas_size.x * 0.25f);
            const float top_my = (std::min)(top_clamp_margin, canvas_size.y * 0.25f);
            const float bot_my = (std::min)(kClampMargin, canvas_size.y * 0.25f);
            const float max_left = (std::max)(mx, canvas_size.x - mx - m.width);
            const float max_top  = (std::max)(top_my, canvas_size.y - bot_my - m.total_height);
            local_left = ClampFloat(local_left, mx, max_left);
            local_top  = ClampFloat(local_top,  top_my, max_top);
        }

        const ImVec2 card_min(std::floor(canvas_origin.x + local_left),
                              std::floor(canvas_origin.y + local_top));
        const ImVec2 card_max(card_min.x + m.width, card_min.y + m.height);

        const CardPalette pal = ResolveCardPalette(item.bg_alpha, item.accent_color);
        const ImU32 bg_u32     = ImGui::ColorConvertFloat4ToU32(pal.bg);
        const ImU32 border_u32 = ImGui::ColorConvertFloat4ToU32(pal.border);
        const ImU32 shadow_u32 = ImGui::ColorConvertFloat4ToU32(pal.shadow);

        const float r = ClampFloat(spec.rounding, 0.0f, (std::min)(m.width, m.height) * 0.5f);
        const bool draw_notch = item.show_pointer_notch && (m.notch_height > 0.5f) && (m.width > 2.0f * r + 6.0f);

        float base_x0 = card_min.x + r + 2.0f;
        float base_x1 = base_x0 + spec.notch_w;
        ImVec2 tip(card_min.x + (std::max)(r * 0.35f, 3.0f), card_max.y + m.notch_height);
        if (draw_notch) {
            const float inner_lo = card_min.x + r + 2.0f;
            const float inner_hi = card_max.x - r - 2.0f;
            base_x0 = ClampFloat(card_min.x + (std::max)(r + 2.0f, 8.0f), inner_lo, inner_hi);
            base_x1 = ClampFloat(base_x0 + spec.notch_w, base_x0 + 4.0f, inner_hi);
            if (base_x1 <= base_x0 + 2.0f) {
                base_x0 = inner_lo;
                base_x1 = inner_hi;
            }
            tip.x = ClampFloat(card_min.x + (std::max)(r * 0.35f, 3.0f), card_min.x + 1.0f, base_x1 - 1.0f);
            tip.y = card_max.y + m.notch_height;
        }

        // 1. Soft drop shadow
        dl->AddRectFilled(ImVec2(card_min.x - 1.0f, card_min.y + 1.0f),
                          ImVec2(card_max.x + 1.0f, card_max.y + 3.0f),
                          shadow_u32, r + 1.0f);
        if (draw_notch) {
            dl->AddTriangleFilled(ImVec2(base_x0, card_max.y + 2.0f),
                                  ImVec2(base_x1, card_max.y + 2.0f),
                                  ImVec2(tip.x, tip.y + 2.0f),
                                  shadow_u32);
        }

        // 2. Translucent glass card fill + seamless non-overlapping pointer notch fill
        dl->AddRectFilled(card_min, card_max, bg_u32, r);
        if (draw_notch) {
            dl->AddTriangleFilled(ImVec2(base_x0, card_max.y),
                                  ImVec2(base_x1, card_max.y),
                                  tip,
                                  bg_u32);
        }

        // 3. Optional left accent stripe when accent_color.w > 0
        if (item.accent_color.w > 0.001f) {
            const float bar_inset_y = (std::max)(r * 0.65f, 4.0f);
            if (card_max.y - card_min.y > 2.0f * bar_inset_y + 2.0f) {
                const ImU32 acc_u32 = ImGui::ColorConvertFloat4ToU32(item.accent_color);
                dl->AddRectFilled(ImVec2(card_min.x + 2.5f, card_min.y + bar_inset_y),
                                  ImVec2(card_min.x + 5.0f, card_max.y - bar_inset_y),
                                  acc_u32, 1.25f);
            }
        }

        // 4. Crisp 1px continuous contour around card + notch
        StrokeBubbleContour(dl, card_min, card_max, r, draw_notch, base_x0, base_x1, tip, border_u32);

        // 5. Title + body text
        const float text_x = card_min.x + spec.pad_x;
        float cur_y = card_min.y + spec.pad_y;

        if (!item.title.empty()) {
            if (item.use_styled_text) {
                DrawStyledLine(dl, ImVec2(text_x, cur_y), layout.title_font, spec.title_size,
                               pal.title_text, pal.is_light, item.title, false);
            } else {
                const ImU32 title_u32 = ImGui::ColorConvertFloat4ToU32(pal.title_text);
                dl->AddText(layout.title_font, spec.title_size, ImVec2(text_x, cur_y), title_u32,
                            item.title.data(), item.title.data() + item.title.size(), layout.wrap_w);
            }
            cur_y += layout.title_h;
            if (!layout.body_lines.empty()) {
                cur_y += spec.title_gap;
            }
        }

        const ImU32 body_u32 = ImGui::ColorConvertFloat4ToU32(pal.body_text);
        for (size_t i = 0; i < layout.body_lines.size(); ++i) {
            const std::string& ln = layout.body_lines[i];
            if (!ln.empty()) {
                if (item.use_styled_text) {
                    DrawStyledLine(dl, ImVec2(text_x, cur_y), layout.body_font, spec.body_size,
                                   pal.body_text, pal.is_light, ln, false);
                } else {
                    dl->AddText(layout.body_font, spec.body_size, ImVec2(text_x, cur_y), body_u32,
                                ln.data(), ln.data() + ln.size(), layout.wrap_w);
                }
            }
            cur_y += layout.body_line_heights[i];
            if (i + 1 < layout.body_lines.size()) {
                cur_y += spec.line_gap;
            }
        }
    }

    inline void RenderText(ImDrawList* dl, const ImVec2& canvas_origin, const ImVec2& canvas_size,
                           const OverlayTextItem& item, float top_clamp_margin = kClampMargin) {
        if (!dl || item.text.empty()) return;

        ImFont* font = ResolveFontByRoleIndex(RoleToIndex(item.font_role));
        const float base_size = GetFontNaturalSize(font);
        const float scale = (item.font_scale > 0.0f) ? item.font_scale : 1.0f;
        const float font_size = ClampFloat(base_size * scale, 6.0f, 96.0f);

        std::vector<std::string> lines;
        if (item.text.find('\n') != std::string::npos) {
            AppendSplitLines(item.text, lines);
        } else {
            lines.push_back(item.text);
        }
        if (lines.empty()) return;

        const float line_gap = 2.0f;
        float max_w = 0.0f;
        float total_h = 0.0f;
        std::vector<float> line_hs;
        line_hs.reserve(lines.size());
        for (size_t i = 0; i < lines.size(); ++i) {
            const ImVec2 sz = item.use_styled_text
                ? MeasureStyledLine(lines[i], font, font_size)
                : MeasurePlainTextStr(font, font_size, 0.0f, lines[i]);
            max_w = (std::max)(max_w, sz.x);
            const float lh = (std::max)(font_size, sz.y);
            line_hs.push_back(lh);
            total_h += lh;
            if (i + 1 < lines.size()) total_h += line_gap;
        }

        const float pad_x = item.pill_bg ? 8.0f : 0.0f;
        const float pad_y = item.pill_bg ? 4.0f : 0.0f;
        const float box_w = std::ceil(max_w + 2.0f * pad_x);
        const float box_h = std::ceil(total_h + 2.0f * pad_y);

        const ImVec2 pt = ToCanvasTopLeft(item.x, item.y, item.origin, canvas_size);
        float local_left = pt.x;
        float local_top  = (item.origin == OverlayCoordOrigin::BottomLeft)
            ? (pt.y - box_h)
            : pt.y;

        if (item.clamp_to_canvas) {
            const float mx     = (std::min)(kClampMargin, canvas_size.x * 0.25f);
            const float top_my = (std::min)(top_clamp_margin, canvas_size.y * 0.25f);
            const float bot_my = (std::min)(kClampMargin, canvas_size.y * 0.25f);
            local_left = ClampFloat(local_left, mx, (std::max)(mx, canvas_size.x - mx - box_w));
            local_top  = ClampFloat(local_top,  top_my, (std::max)(top_my, canvas_size.y - bot_my - box_h));
        }

        const ImVec2 box_min(std::floor(canvas_origin.x + local_left),
                             std::floor(canvas_origin.y + local_top));
        const ImVec2 box_max(box_min.x + box_w, box_min.y + box_h);

        const bool is_light = IsActiveThemeLight();
        ImVec4 text_col = item.color;
        if (text_col.w <= 0.001f) {
            if (ImGui::GetCurrentContext() != nullptr) {
                text_col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                text_col.w = 1.0f;
            } else {
                text_col = ImVec4(0.96f, 0.97f, 0.99f, 1.0f);
            }
        }

        if (item.pill_bg) {
            const CardPalette pal = ResolveCardPalette(0.82f, ImVec4(0, 0, 0, 0));
            const float r = (lines.size() == 1) ? (box_h * 0.5f) : 6.0f;
            dl->AddRectFilled(box_min, box_max, ImGui::ColorConvertFloat4ToU32(pal.bg), r);
            StrokeRectCompat(dl, box_min, box_max, ImGui::ColorConvertFloat4ToU32(pal.border), r, 1.0f);
        }

        const float lum = 0.2126f * text_col.x + 0.7152f * text_col.y + 0.0722f * text_col.z;
        const ImU32 txt_u32 = ImGui::ColorConvertFloat4ToU32(text_col);
        const ImU32 sh_u32  = (lum > 0.45f)
            ? ImGui::ColorConvertFloat4ToU32(ImVec4(0.0f, 0.0f, 0.0f, 0.75f * text_col.w))
            : ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, 0.55f * text_col.w));

        float cur_y = box_min.y + pad_y;
        const float text_x = box_min.x + pad_x;
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string& ln = lines[i];
            if (!ln.empty()) {
                if (item.use_styled_text) {
                    DrawStyledLine(dl, ImVec2(text_x, cur_y), font, font_size, text_col,
                                   is_light, ln, item.drop_shadow && !item.pill_bg);
                } else {
                    if (item.drop_shadow && !item.pill_bg) {
                        dl->AddText(font, font_size, ImVec2(text_x + 1.0f, cur_y + 1.0f), sh_u32,
                                    ln.data(), ln.data() + ln.size(), 0.0f);
                    }
                    dl->AddText(font, font_size, ImVec2(text_x, cur_y), txt_u32,
                                ln.data(), ln.data() + ln.size(), 0.0f);
                }
            }
            cur_y += line_hs[i] + line_gap;
        }
    }

    inline void RenderBadge(ImDrawList* dl, const ImVec2& canvas_origin, const ImVec2& canvas_size,
                            const OverlayBadgeItem& item, float top_clamp_margin = kClampMargin) {
        if (!dl) return;
        const bool has_dot  = (item.dot_color.w > 0.001f);
        const bool has_text = !item.text.empty();
        if (!has_dot && !has_text) return;

        ImFont* font = ResolveFontByRoleIndex(RoleToIndex(item.font_role));
        const float base_size = GetFontNaturalSize(font);
        const float scale = (item.font_scale > 0.0f) ? item.font_scale : 1.0f;
        const float font_size = ClampFloat(base_size * scale, 6.0f, 72.0f);

        const ImVec2 tsz = has_text
            ? MeasurePlainTextStr(font, font_size, 0.0f, item.text)
            : ImVec2(0.0f, font_size);
        const float dot_r   = (std::max)(3.0f, font_size * 0.26f);
        const float dot_gap = (has_dot && has_text) ? 6.0f : 0.0f;
        const float dot_w   = has_dot ? (dot_r * 2.0f + dot_gap) : 0.0f;

        const float pad_x = (item.padding.x >= 0.0f) ? item.padding.x : 10.0f;
        const float pad_y = (item.padding.y >= 0.0f) ? item.padding.y : 4.0f;
        const float box_w = std::ceil(dot_w + tsz.x + 2.0f * pad_x);
        const float box_h = std::ceil((std::max)(tsz.y, dot_r * 2.0f) + 2.0f * pad_y);

        const ImVec2 pt = ToCanvasTopLeft(item.x, item.y, item.origin, canvas_size);
        const float ax = Clamp01(item.anchor_x);
        const float ay = Clamp01(item.anchor_y);
        float local_left = pt.x - box_w * ax;
        float local_top  = (item.origin == OverlayCoordOrigin::BottomLeft)
            ? (pt.y - box_h * (1.0f - ay))
            : (pt.y - box_h * ay);

        if (item.clamp_to_canvas) {
            const float mx     = (std::min)(kClampMargin, canvas_size.x * 0.25f);
            const float top_my = (std::min)(top_clamp_margin, canvas_size.y * 0.25f);
            const float bot_my = (std::min)(kClampMargin, canvas_size.y * 0.25f);
            local_left = ClampFloat(local_left, mx, (std::max)(mx, canvas_size.x - mx - box_w));
            local_top  = ClampFloat(local_top,  top_my, (std::max)(top_my, canvas_size.y - bot_my - box_h));
        }

        const ImVec2 box_min(std::floor(canvas_origin.x + local_left),
                             std::floor(canvas_origin.y + local_top));
        const ImVec2 box_max(box_min.x + box_w, box_min.y + box_h);

        const CardPalette pal = ResolveCardPalette(0.86f, ImVec4(0, 0, 0, 0));
        const ImVec4 bg_col     = (item.bg_color.w > 0.001f)     ? item.bg_color     : pal.bg;
        const ImVec4 border_col = (item.border_color.w > 0.001f) ? item.border_color : pal.border;
        const ImVec4 text_col   = (item.text_color.w > 0.001f)   ? item.text_color   : pal.title_text;
        const float rounding    = (item.rounding >= 0.0f)
            ? (std::min)(item.rounding, box_h * 0.5f)
            : (box_h * 0.5f);

        // Subtle shadow + glass pill + 1px border
        dl->AddRectFilled(ImVec2(box_min.x, box_min.y + 1.0f),
                          ImVec2(box_max.x, box_max.y + 2.0f),
                          ImGui::ColorConvertFloat4ToU32(pal.shadow), rounding);
        dl->AddRectFilled(box_min, box_max, ImGui::ColorConvertFloat4ToU32(bg_col), rounding);
        StrokeRectCompat(dl, box_min, box_max, ImGui::ColorConvertFloat4ToU32(border_col), rounding, 1.0f);

        float cur_x = box_min.x + pad_x;
        const float mid_y = (box_min.y + box_max.y) * 0.5f;
        if (has_dot) {
            dl->AddCircleFilled(ImVec2(cur_x + dot_r, mid_y), dot_r,
                                ImGui::ColorConvertFloat4ToU32(item.dot_color), 16);
            cur_x += dot_r * 2.0f + dot_gap;
        }
        if (has_text) {
            const float text_y = mid_y - tsz.y * 0.5f;
            dl->AddText(font, font_size, ImVec2(cur_x, text_y),
                        ImGui::ColorConvertFloat4ToU32(text_col),
                        item.text.data(), item.text.data() + item.text.size(), 0.0f);
        }
    }

} // namespace OverlayCanvasDetail

// ============================================================================
// 3. Synchronous Off-Frame-Safe Measurement Helper
// ============================================================================

inline OverlayBubbleMetrics MeasureOverlayBubble(const OverlayBubbleItem& item, float max_canvas_w = 0.0f) {
    return OverlayCanvasDetail::ComputeBubbleLayout(item, max_canvas_w).metrics;
}

// ============================================================================
// 4. Per-Plugin Instance Passive Overlay Canvas
// ============================================================================

class OverlayCanvas {
public:
    OverlayCanvas() = default;

    // --- Double-Buffered Immediate Frame API ---
    // Clears staging buffer only; leaves committed buffer untouched so Render()
    // always draws the last complete frame snapshot with zero 1-frame flicker.
    void BeginImmediateFrame() {
        m_staging.clear();
    }

    void AddBubble(const OverlayBubbleItem& item) {
        Entry e;
        e.kind   = EntryKind::Bubble;
        e.bubble = item;
        m_staging.push_back(std::move(e));
    }

    void AddText(const OverlayTextItem& item) {
        Entry e;
        e.kind = EntryKind::Text;
        e.text = item;
        m_staging.push_back(std::move(e));
    }

    void AddBadge(const OverlayBadgeItem& item) {
        Entry e;
        e.kind  = EntryKind::Badge;
        e.badge = item;
        m_staging.push_back(std::move(e));
    }

    // Swaps staging buffer into committed buffer and clears staging for next cycle.
    void CommitImmediateFrame() {
        m_committed.swap(m_staging);
        m_staging.clear();
    }

    // Clears both staging and committed immediate buffers.
    void ClearImmediate() {
        m_staging.clear();
        m_committed.clear();
    }

    // --- Retained / TTL API ---
    void PostBubble(const std::string& id, const OverlayBubbleItem& item, double now_sec = -1.0) {
        Entry e;
        e.kind   = EntryKind::Bubble;
        e.bubble = item;
        UpsertRetained(id, std::move(e), item.ttl_sec, now_sec);
    }

    void PostText(const std::string& id, const OverlayTextItem& item, double now_sec = -1.0) {
        Entry e;
        e.kind = EntryKind::Text;
        e.text = item;
        UpsertRetained(id, std::move(e), item.ttl_sec, now_sec);
    }

    void PostBadge(const std::string& id, const OverlayBadgeItem& item, double now_sec = -1.0) {
        Entry e;
        e.kind  = EntryKind::Badge;
        e.badge = item;
        UpsertRetained(id, std::move(e), item.ttl_sec, now_sec);
    }

    bool RemoveRetained(const std::string& id) {
        for (auto it = m_retained.begin(); it != m_retained.end(); ++it) {
            if (it->id == id) {
                m_retained.erase(it);
                return true;
            }
        }
        return false;
    }

    void ClearRetained() {
        m_retained.clear();
    }

    void PruneExpired(double now_sec = -1.0) {
        if (m_retained.empty()) return;
        const double now = OverlayCanvasDetail::ResolveTime(now_sec);
        m_retained.erase(
            std::remove_if(m_retained.begin(), m_retained.end(),
                [now](const RetainedEntry& r) {
                    return r.has_ttl && now >= r.expires_sec;
                }),
            m_retained.end());
    }

    void ClearAll() {
        ClearImmediate();
        ClearRetained();
    }

    // --- Canvas Clamp Margin Policy ---
    // Sets the top-edge clamp margin in canvas pixels (<= 0 resets to default 6.0f).
    // Useful for clearing auto-hide top menu bars without shrinking canvas coordinates.
    void SetTopClampMargin(float margin_px) {
        m_top_clamp_margin = (margin_px > 0.0f) ? margin_px : OverlayCanvasDetail::kClampMargin;
    }

    float GetTopClampMargin() const {
        return m_top_clamp_margin;
    }

    // --- Query & Pure-DrawList Render ---
    bool IsEmpty(double now_sec = -1.0) const {
        if (!m_committed.empty()) return false;
        if (m_retained.empty()) return true;
        const double now = OverlayCanvasDetail::ResolveTime(now_sec);
        for (const RetainedEntry& r : m_retained) {
            if (!r.has_ttl || now < r.expires_sec) {
                return false;
            }
        }
        return true;
    }

    // Renders committed immediate items + live retained items directly onto
    // ImGui::GetWindowDrawList() using ImGui::GetWindowPos() as canvas origin.
    // Emits zero draw calls when empty and performs zero ImGui widget/input capture.
    void Render(const ImVec2& canvas_size, double now_sec = -1.0) {
        const double now = OverlayCanvasDetail::ResolveTime(now_sec);
        PruneExpired(now);
        if (m_committed.empty() && m_retained.empty()) return;
        if (canvas_size.x <= 0.0f || canvas_size.y <= 0.0f) return;

        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (!dl) return;
        const ImVec2 origin = ImGui::GetWindowPos();

        for (const Entry& e : m_committed) {
            RenderEntry(dl, origin, canvas_size, e, m_top_clamp_margin);
        }
        for (const RetainedEntry& r : m_retained) {
            RenderEntry(dl, origin, canvas_size, r.entry, m_top_clamp_margin);
        }
    }

private:
    enum class EntryKind : int {
        Bubble = 0,
        Text   = 1,
        Badge  = 2
    };

    struct Entry {
        EntryKind         kind = EntryKind::Bubble;
        OverlayBubbleItem bubble;
        OverlayTextItem   text;
        OverlayBadgeItem  badge;
    };

    struct RetainedEntry {
        std::string id;
        Entry       entry;
        bool        has_ttl     = false;
        double      expires_sec = 0.0;
    };

    void UpsertRetained(const std::string& id, Entry&& entry, float ttl_sec, double now_sec) {
        const double now = OverlayCanvasDetail::ResolveTime(now_sec);
        const bool has_ttl = (ttl_sec > 0.0f);
        const double expires = has_ttl ? (now + static_cast<double>(ttl_sec)) : 0.0;
        for (RetainedEntry& r : m_retained) {
            if (r.id == id) {
                r.entry       = std::move(entry);
                r.has_ttl     = has_ttl;
                r.expires_sec = expires;
                return;
            }
        }
        RetainedEntry next;
        next.id          = id;
        next.entry       = std::move(entry);
        next.has_ttl     = has_ttl;
        next.expires_sec = expires;
        m_retained.push_back(std::move(next));
    }

    static void RenderEntry(ImDrawList* dl, const ImVec2& origin, const ImVec2& canvas_size,
                            const Entry& e, float top_clamp_margin) {
        switch (e.kind) {
            case EntryKind::Bubble:
                OverlayCanvasDetail::RenderBubble(dl, origin, canvas_size, e.bubble, top_clamp_margin);
                break;
            case EntryKind::Text:
                OverlayCanvasDetail::RenderText(dl, origin, canvas_size, e.text, top_clamp_margin);
                break;
            case EntryKind::Badge:
                OverlayCanvasDetail::RenderBadge(dl, origin, canvas_size, e.badge, top_clamp_margin);
                break;
        }
    }

    std::vector<Entry>         m_staging;
    std::vector<Entry>         m_committed;
    std::vector<RetainedEntry> m_retained;
    float                      m_top_clamp_margin = OverlayCanvasDetail::kClampMargin;
};

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_OVERLAY_CANVAS_H
#endif // !IMGEE_DISABLE_OVERLAY
