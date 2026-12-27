// ============================================================================
// ImGee Typography: Font Role Registry (extensions/Typography/imgui_font_roles.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Provides a unified, semantic typography registry (ImFontRole) mapping logical
// design roles (Regular, Bold, Italic, Monospace, Headings) to rasterized
// Dear ImGui fonts. Compatible with Dear ImGui v1.78 through v1.92+.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && \
    !defined(CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_DISABLE_CONTRIB_TYPOGRAPHY) && \
    !defined(IMGUI_DISABLE_TYPOGRAPHY) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_TYPOGRAPHY)
#ifndef IMGUI_FONT_ROLES_H
#define IMGUI_FONT_ROLES_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#include <cstddef>
#include <string>
#include <cstdarg>

namespace ImGui {

#define IMGEE_FONT_ROLE_MEDIUM_DEFINED 1

    /** Semantic typography roles for application and plugin UI */
    enum class ImFontRole {
        Regular = 0,        // Slot 0: Primary interface font (e.g. Roboto Regular 14px)
        Title,              // Slot 1: Dialog titles, card headers (e.g. Roboto Medium 16px)
        Small,              // Slot 2: Captions, annotations, secondary subtext (e.g. Roboto 12px)
        Bold,               // Slot 3: Strong emphasis, column headers (e.g. Roboto Bold 14px)
        BoldLarge,          // Slot 4: Hero titles, prominent badges (e.g. Roboto Bold 16px)
        Monospace,          // Slot 5: Code, callsigns, datarefs, frequencies (e.g. RobotoMono Regular 14px)
        Italic,             // Slot 6: Soft emphasis, citations, hints (e.g. Roboto Italic 14px)
        MonospaceMedium,    // Slot 7: Numeric avionics readouts, dials (e.g. RobotoMono Medium 15px)
        BoldItalic,         // Slot 8: Strong soft emphasis (e.g. Roboto Bold-Italic 14px)
        Heading1,           // Markdown H1 banner title
        Heading2,           // Markdown H2 section header
        Heading3,           // Markdown H3 subsection header
        Tiny,               // Micro subtext, footnotes, annunciator labels (e.g. Roboto 10px / fallback to Small)
        Medium,             // Medium weight (e.g. Roboto Medium 500) for crisp dark-on-light stems; falls back to Regular
        Count
    };

    namespace Detail {
        inline ImFont*& GetFontRoleSlot(ImFontRole role) {
            static ImFont* s_FontRoles[(size_t)ImFontRole::Count] = { nullptr };
            size_t idx = (size_t)role;
            if (idx >= (size_t)ImFontRole::Count) idx = 0;
            return s_FontRoles[idx];
        }
    } // namespace Detail

    /** Explicitly assigns an ImFont pointer to a semantic font role */
    inline void SetFontRole(ImFontRole role, ImFont* font) {
        Detail::GetFontRoleSlot(role) = font;
    }

    /** Clears all registered font roles back to default fallbacks */
    inline void ClearFontRoles() {
        for (size_t i = 0; i < (size_t)ImFontRole::Count; ++i) {
            Detail::GetFontRoleSlot((ImFontRole)i) = nullptr;
        }
    }

    /** Resolves the active ImFont for a given role with multi-tier fallback */
    inline ImFont* GetFont(ImFontRole role) {
        // Tier 1: Explicitly registered font role
        ImFont* f = Detail::GetFontRoleSlot(role);
        if (f) return f;

        // Tier 2: Automatic canonical 9-slot font atlas mapping (Slots 0..8)
        if ((size_t)role < 9) {
            if (ImGui::GetCurrentContext()) {
                ImGuiIO& io = ImGui::GetIO();
                if (io.Fonts && (int)role < io.Fonts->Fonts.Size) {
                    ImFont* slotFont = io.Fonts->Fonts[(int)role];
                    if (slotFont) return slotFont;
                }
            }
        }

        // Tier 3: Hierarchical semantic fallbacks
        switch (role) {
            case ImFontRole::BoldItalic:
                f = GetFont(ImFontRole::Bold);
                if (f) return f;
                f = GetFont(ImFontRole::Italic);
                if (f) return f;
                break;
            case ImFontRole::Heading1:
                f = GetFont(ImFontRole::BoldLarge);
                if (f) return f;
                f = GetFont(ImFontRole::Title);
                if (f) return f;
                break;
            case ImFontRole::Heading2:
                f = GetFont(ImFontRole::Title);
                if (f) return f;
                f = GetFont(ImFontRole::Bold);
                if (f) return f;
                break;
            case ImFontRole::Heading3:
                f = GetFont(ImFontRole::Bold);
                if (f) return f;
                break;
            case ImFontRole::BoldLarge:
                f = GetFont(ImFontRole::Bold);
                if (f) return f;
                break;
            case ImFontRole::MonospaceMedium:
                f = GetFont(ImFontRole::Monospace);
                if (f) return f;
                break;
            case ImFontRole::Tiny:
                f = GetFont(ImFontRole::Small);
                if (f) return f;
                break;
            case ImFontRole::Medium:
                f = GetFont(ImFontRole::Regular);
                if (f) return f;
                break;
            default:
                break;
        }

        // Tier 4: Fallback to ambient window font
        if (ImGui::GetCurrentContext()) {
            return ImGui::GetFont();
        }
        return nullptr;
    }

    /** Pushes the font corresponding to the given role onto Dear ImGui's font stack */
    inline void PushFontRole(ImFontRole role) {
        ImFont* f = GetFont(role);
        if (!f && ImGui::GetCurrentContext()) {
            f = ImGui::GetFont();
        }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        ImGui::PushFont(f, f ? f->LegacySize : 0.0f);
#else
        ImGui::PushFont(f);
#endif
    }

    /** Pops the font pushed by PushFontRole() */
    inline void PopFontRole() {
        ImGui::PopFont();
    }

    /** RAII Scoped Guard for Font Roles */
    struct ScopedFontRole {
        ScopedFontRole(ImFontRole role) {
            PushFontRole(role);
        }
        ~ScopedFontRole() {
            PopFontRole();
        }
    };

    // ========================================================================
    // Semantic Font Role Direct Text Helpers
    // ========================================================================

    /** Renders unformatted text using ImFontRole::Small (Slot 2, typically 12px) */
    inline void SmallTextUnformatted(const char* text, const char* text_end = nullptr) {
        PushFontRole(ImFontRole::Small);
        ImGui::TextUnformatted(text, text_end);
        PopFontRole();
    }

    /** Renders formatted text using ImFontRole::Small (Slot 2, typically 12px) */
    inline void SmallText(const char* fmt, ...) IM_FMTARGS(1);
    inline void SmallText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        PushFontRole(ImFontRole::Small);
        ImGui::TextV(fmt, args);
        PopFontRole();
        va_end(args);
    }

    /** Renders unformatted text using ImFontRole::Tiny (Slot 2 fallback or dedicated 10px) */
    inline void TinyTextUnformatted(const char* text, const char* text_end = nullptr) {
        PushFontRole(ImFontRole::Tiny);
        ImGui::TextUnformatted(text, text_end);
        PopFontRole();
    }

    /** Renders formatted text using ImFontRole::Tiny (Slot 2 fallback or dedicated 10px) */
    inline void TinyText(const char* fmt, ...) IM_FMTARGS(1);
    inline void TinyText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        PushFontRole(ImFontRole::Tiny);
        ImGui::TextV(fmt, args);
        PopFontRole();
        va_end(args);
    }

    /** Renders unformatted text using ImFontRole::Title (Slot 1, typically 16px) */
    inline void TitleTextUnformatted(const char* text, const char* text_end = nullptr) {
        PushFontRole(ImFontRole::Title);
        ImGui::TextUnformatted(text, text_end);
        PopFontRole();
    }

    /** Renders formatted text using ImFontRole::Title (Slot 1, typically 16px) */
    inline void TitleText(const char* fmt, ...) IM_FMTARGS(1);
    inline void TitleText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        PushFontRole(ImFontRole::Title);
        ImGui::TextV(fmt, args);
        PopFontRole();
        va_end(args);
    }

    /** Renders unformatted text using ImFontRole::Monospace (Slot 5, code / datarefs) */
    inline void MonoTextUnformatted(const char* text, const char* text_end = nullptr) {
        PushFontRole(ImFontRole::Monospace);
        ImGui::TextUnformatted(text, text_end);
        PopFontRole();
    }

    /** Renders formatted text using ImFontRole::Monospace (Slot 5, code / datarefs) */
    inline void MonoText(const char* fmt, ...) IM_FMTARGS(1);
    inline void MonoText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        PushFontRole(ImFontRole::Monospace);
        ImGui::TextV(fmt, args);
        PopFontRole();
        va_end(args);
    }

    /** Renders unformatted text using ImFontRole::BoldItalic (Slot 8, strong soft emphasis) */
    inline void BoldItalicTextUnformatted(const char* text, const char* text_end = nullptr) {
        PushFontRole(ImFontRole::BoldItalic);
        ImGui::TextUnformatted(text, text_end);
        PopFontRole();
    }

    /** Renders formatted text using ImFontRole::BoldItalic (Slot 8, strong soft emphasis) */
    inline void BoldItalicText(const char* fmt, ...) IM_FMTARGS(1);
    inline void BoldItalicText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        PushFontRole(ImFontRole::BoldItalic);
        ImGui::TextV(fmt, args);
        PopFontRole();
        va_end(args);
    }

} // namespace ImGui

// Export to global scope for convenient unqualified usage (e.g. ImFontRole::Bold):
using ImFontRole = ImGui::ImFontRole;

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_FONT_ROLES_READY 1

#if defined(IMGUI_MARKDOWN_READY) && !defined(IMGUI_MARKDOWN_CAPTION_FONT_BRIDGE_DEFINED)
#define IMGUI_MARKDOWN_CAPTION_FONT_BRIDGE_DEFINED
namespace ImGui {
namespace MarkdownDetail {
    inline ImFont* ResolveCaptionFontViaTypographyRole() {
        if (ImFont* explicit_small = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Small)) {
            return explicit_small;
        }
        if (ImGui::GetCurrentContext()) {
            ImGuiIO& io = ImGui::GetIO();
            if (io.Fonts && (int)ImGui::ImFontRole::Small < io.Fonts->Fonts.Size) {
                return io.Fonts->Fonts[(int)ImGui::ImFontRole::Small];
            }
        }
        return nullptr;
    }
    struct MarkdownCaptionFontBridgeRunner {
        MarkdownCaptionFontBridgeRunner() {
            GetCaptionFontResolver() = &ResolveCaptionFontViaTypographyRole;
        }
    };
    static MarkdownCaptionFontBridgeRunner s_MarkdownCaptionFontBridgeRunner;
} // namespace MarkdownDetail
} // namespace ImGui
#endif

#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED)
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

#endif // IMGUI_FONT_ROLES_H
#endif // !IMGEE_DISABLE_TYPOGRAPHY
