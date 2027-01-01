// ============================================================================
// ImGee Extension: Markdown (extensions/Markdown/imgui_markdown_ext.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// Original Upstream: Juliette Foucaut (@juliettef) & Doug Binks (@dougbinks)
// License: BSD 3-Clause (see LICENSE)
//
// Contributors:
//   - Steven L. Goldberg: Lookahead line-wrapping, typographic delimiter
//     protection, hanging indents, dynamic font scaling, pre-calculation,
//     and parameterized styling tags.
// ============================================================================

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_MARKDOWN) && \
    !defined(CONTRIB_DISABLE_MARKDOWN) && \
    !defined(IMGUI_CONTRIB_DISABLE_MARKDOWN) && \
    !defined(IMGUI_DISABLE_CONTRIB_MARKDOWN) && \
    !defined(IMGUI_DISABLE_MARKDOWN) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_MARKDOWN)
#ifndef IMGUI_MARKDOWN_EXT_H
#define IMGUI_MARKDOWN_EXT_H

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
    #endif
#else
    #include "imgui_internal.h"
#endif
#include <string>
#include <functional>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>

#ifndef IMGUI_PRINTFARGS
#if defined(__clang__) || defined(__GNUC__)
#define IMGUI_PRINTFARGS(FMT, X) __attribute__((format(printf, FMT, X)))
#else
#define IMGUI_PRINTFARGS(FMT, X)
#endif
#endif
#include "imgui_markdown.h"
#include "imgui_markdown_image_service.h"
#if !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && \
    !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && \
    !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
#if defined(__has_include)
    #if __has_include("../Viewport/imgui_zoomable_viewport.h")
        #include "../Viewport/imgui_zoomable_viewport.h"
    #endif
#else
    #include "../Viewport/imgui_zoomable_viewport.h"
#endif
#endif
#if !defined(IMGEE_DISABLE_BADGES) && \
    !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_BADGES) && \
    !defined(CONTRIB_DISABLE_BADGE) && \
    !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_CONTRIB_DISABLE_BADGES) && \
    !defined(IMGUI_DISABLE_CONTRIB_BADGES) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB)
#if defined(__has_include)
    #if __has_include("../../widgets/imgui_badges.h")
        #include "../../widgets/imgui_badges.h"
        #define CONTRIB_HAS_BADGES 1
    #endif
#else
    #include "../../widgets/imgui_badges.h"
    #define CONTRIB_HAS_BADGES 1
#endif
#endif

#if defined(CONTRIB_ICONS_AVAILABLE)
    #ifndef CONTRIB_HAS_ICONS
        #define CONTRIB_HAS_ICONS 1
    #endif
#elif !defined(IMGEE_DISABLE_ICONS) && \
    !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_ICONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_ICONS) && \
    !defined(IMGUI_DISABLE_ICONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_ICONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB)
#if defined(__has_include)
    #if __has_include("../../widgets/imgui_icons.h")
        #include "../../widgets/imgui_icons.h"
    #elif __has_include("imgui_icons.h")
        #include "imgui_icons.h"
    #endif
#else
    #include "../../widgets/imgui_icons.h"
#endif
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(CONTRIB_HAS_ICONS)
    #define CONTRIB_HAS_ICONS 1
#endif
#endif

#if !defined(IMGEE_DISABLE_TYPOGRAPHY) && \
    !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_DISABLE_CONTRIB_TYPOGRAPHY) && \
    !defined(IMGUI_DISABLE_TYPOGRAPHY) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_TYPOGRAPHY) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB)
#if defined(__has_include)
    #if __has_include("../Typography/imgui_font_roles.h")
        #include "../Typography/imgui_font_roles.h"
        #define CONTRIB_HAS_TYPOGRAPHY 1
    #endif
#else
    #include "../Typography/imgui_font_roles.h"
    #define CONTRIB_HAS_TYPOGRAPHY 1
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

namespace ImGui {

    // -------------------------------------------------------------------------
    // ImGui Markdown Extensions (Tags & Styling Widgets)
    // -------------------------------------------------------------------------
    
    // 1. Config Registry (shared with imgui_markdown.h)
#ifndef IMGUI_MARKDOWN_CONFIG_REGISTRY_DEFINED
#define IMGUI_MARKDOWN_CONFIG_REGISTRY_DEFINED
    inline const MarkdownConfig*& GetDefaultMarkdownConfig() {
        static const MarkdownConfig* s_DefaultConfig = nullptr;
        return s_DefaultConfig;
    }

    inline void SetDefaultMarkdownConfig(const MarkdownConfig* config) {
        GetDefaultMarkdownConfig() = config;
    }

    inline const MarkdownConfig*& GetActiveMarkdownConfig() {
        static const MarkdownConfig* s_ActiveConfig = nullptr;
        return s_ActiveConfig;
    }
#endif

    // 2. Color Helper for Built-in Styling Tags
    // (ParseMarkdownColor is defined in imgui_markdown.h in namespace ImGui)

    // 3. Custom Markdown Styling Tags Pre-Processor
    struct MarkdownTagStyle {
        std::string clean_text;
        std::string color_param; // Legacy single-color parameter
        std::string bg_color;    // Background color override or primary color
        std::string fg_color;    // Foreground / text color override
        std::string icon_name;   // Named texture icon identifier (e.g. "avionics_beacon")
        bool is_bold = false;
        bool is_italic = false;
        bool is_mono = false;
        bool is_strike = false;
        bool is_underline = false;
    };

    inline MarkdownTagStyle ParseMarkdownTagStyle(const std::string& inner_text, const std::string& param, bool is_capsule_tag = false, bool strip_inner_markdown = true, bool extract_inline_icon = false) {
        MarkdownTagStyle style;
        style.clean_text = inner_text;

        auto strip_quotes = [](std::string s) -> std::string {
            if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
                return s.substr(1, s.size() - 2);
            }
            return s;
        };

        // 1. Tokenize param (case-insensitive keys, quoted or unquoted values, any order,
        //    supporting leading '=' shorthand like <key=white> as well as space/comma/semicolon lists).
        std::string p = param;
        size_t p_trim = 0;
        while (p_trim < p.length() && (p[p_trim] == ' ' || p[p_trim] == '\t')) ++p_trim;
        if (p_trim < p.length() && p[p_trim] == '=') {
            p.erase(0, p_trim + 1);
        }

        size_t pos = 0;
        bool found_explicit_style = false;
        bool bg_from_bare = false;
        while (pos < p.length()) {
            while (pos < p.length() && (p[pos] == ' ' || p[pos] == '\t' || p[pos] == ',' || p[pos] == ';')) ++pos;
            if (pos >= p.length()) break;
            size_t end = pos;
            char in_quote = 0;
            while (end < p.length()) {
                const char ch = p[end];
                if (in_quote) {
                    if (ch == in_quote) in_quote = 0;
                    ++end;
                } else {
                    if (ch == '"' || ch == '\'') {
                        in_quote = ch;
                        ++end;
                    } else if (ch == ' ' || ch == '\t' || ch == ',' || ch == ';') {
                        break;
                    } else {
                        ++end;
                    }
                }
            }
            std::string token = p.substr(pos, end - pos);
            std::string t = token;
            for (char& c : t) c = (char)tolower((unsigned char)c);
            if (t == "bolditalic" || t == "bi" || t == "bold-italic" || t == "style=bolditalic" || t == "font=bolditalic") {
                style.is_bold = true;
                style.is_italic = true;
                found_explicit_style = true;
            } else if (t == "bold" || t == "b" || t == "font=bold" || t == "style=bold") {
                style.is_bold = true;
                found_explicit_style = true;
            } else if (t == "italic" || t == "italics" || t == "i" || t == "font=italic" || t == "style=italic") {
                style.is_italic = true;
                found_explicit_style = true;
            } else if (t == "mono" || t == "monospace" || t == "code" || t == "m" || t == "font=mono" || t == "style=mono") {
                style.is_mono = true;
                found_explicit_style = true;
            } else if (t == "strike" || t == "strikethrough" || t == "del" || t == "s") {
                style.is_strike = true;
                found_explicit_style = true;
            } else if (t == "underline" || t == "u" || t == "ins") {
                style.is_underline = true;
                found_explicit_style = true;
            } else if (t.rfind("icon=", 0) == 0) {
                style.icon_name = strip_quotes(token.substr(5));
                found_explicit_style = true;
            } else if (t.rfind("img=", 0) == 0) {
                style.icon_name = strip_quotes(token.substr(4));
                found_explicit_style = true;
            } else if (t.rfind("image=", 0) == 0) {
                style.icon_name = strip_quotes(token.substr(6));
                found_explicit_style = true;
            } else if (t.rfind("fgcolor=", 0) == 0 || t.rfind("fgcol=", 0) == 0 || t.rfind("fg=", 0) == 0 ||
                       t.rfind("textcolor=", 0) == 0 || t.rfind("textcol=", 0) == 0 || t.rfind("text=", 0) == 0) {
                size_t eq = token.find('=');
                style.fg_color = strip_quotes(token.substr(eq + 1));
            } else if (t.rfind("background=", 0) == 0 || t.rfind("bgcolor=", 0) == 0 ||
                       t.rfind("bgcol=", 0) == 0 || t.rfind("bg=", 0) == 0 || t.rfind("fill=", 0) == 0) {
                size_t eq = token.find('=');
                std::string val = strip_quotes(token.substr(eq + 1));
                if (bg_from_bare && !style.bg_color.empty() && style.fg_color.empty()) {
                    // Shift previously assigned bare color to foreground text
                    style.fg_color = style.bg_color;
                }
                style.bg_color = val;
                bg_from_bare = false;
            } else if (t.rfind("color=", 0) == 0 || t.rfind("col=", 0) == 0) {
                size_t eq = token.find('=');
                std::string val = strip_quotes(token.substr(eq + 1));
                if (is_capsule_tag) {
                    if (style.bg_color.empty()) {
                        style.bg_color = val;
                        bg_from_bare = false;
                    } else {
                        style.fg_color = val;
                    }
                } else {
                    if (style.fg_color.empty()) style.fg_color = val;
                    else style.bg_color = val;
                }
            } else {
                // Positional bare token (e.g. "white", "#ff0000", "danger")
                std::string val = strip_quotes(token);
                if (!val.empty()) {
                    if (is_capsule_tag) {
                        if (style.bg_color.empty()) {
                            style.bg_color = val;
                            bg_from_bare = true;
                        } else if (style.fg_color.empty()) {
                            style.fg_color = val;
                        }
                    } else {
                        if (style.fg_color.empty()) {
                            style.fg_color = val;
                        } else if (style.bg_color.empty()) {
                            style.bg_color = val;
                        }
                    }
                }
            }
            pos = end;
        }
        if (is_capsule_tag) {
            // Never copy fg_color into color_param / bg_color so fg-only overrides
            // (e.g. <key fg=gold>) preserve default capsule background.
            if (!style.bg_color.empty()) {
                style.color_param = style.bg_color;
            } else if (style.fg_color.empty() && !found_explicit_style && !p.empty()) {
                style.color_param = strip_quotes(p);
                style.bg_color = style.color_param;
            }
        } else {
            if (!style.fg_color.empty()) {
                style.color_param = style.fg_color;
            } else if (!style.bg_color.empty()) {
                style.color_param = style.bg_color;
            } else if (!found_explicit_style && !p.empty()) {
                style.color_param = strip_quotes(p);
                style.fg_color = style.color_param;
            }
        }

        // 2. Normalize any UTF-8 non-breaking spaces (\xC2\xA0, e.g. macOS Option+Space)
        // to standard ASCII ' ' (0x20) so fonts baking only 7-bit ASCII (0x20..0x7E)
        // still measure and render the exact advance width of a space glyph:
        for (size_t i = 0; i + 1 < style.clean_text.length(); ++i) {
            if ((unsigned char)style.clean_text[i] == 0xC2 &&
                (unsigned char)style.clean_text[i + 1] == 0xA0) {
                style.clean_text.replace(i, 2, " ");
            }
        }

        // 2b. Optional extraction of an embedded <icon ... /> tag (only when explicitly requested;
        // unified capsules preserve inline <icon ... /> tokens in-order for mixed text+icon rendering).
        if (extract_inline_icon) {
            size_t icon_tag = style.clean_text.find("<icon ");
            if (icon_tag != std::string::npos) {
                size_t tag_end = style.clean_text.find(">", icon_tag);
                if (tag_end != std::string::npos) {
                    std::string inside = style.clean_text.substr(icon_tag + 6, tag_end - (icon_tag + 6));
                    while (!inside.empty() && (inside.back() == '/' || inside.back() == ' ' || inside.back() == '\t')) inside.pop_back();
                    while (!inside.empty() && (inside.front() == ' ' || inside.front() == '\t')) inside.erase(0, 1);
                    if (style.icon_name.empty() && !inside.empty()) {
#if defined(CONTRIB_HAS_ICONS)
                        style.icon_name = NormalizeIconName(inside.c_str());
#else
                        style.icon_name = inside;
#endif
                    }
                    style.clean_text.erase(icon_tag, tag_end - icon_tag + 1);
                    while (!style.clean_text.empty() && (style.clean_text.front() == ' ' || style.clean_text.front() == '\t')) style.clean_text.erase(0, 1);
                    while (!style.clean_text.empty() && (style.clean_text.back() == ' ' || style.clean_text.back() == '\t')) style.clean_text.pop_back();
                }
            }
        }

        // 3. Locate non-whitespace core to check for markdown bold/italic/code syntax
        // (**text**, __text__, *text*, _text_, `text`) WITHOUT discarding intentional
        // leading/trailing padding spaces (e.g., "<pill> " ICON_FA_RETWEET " </pill>"):
        if (strip_inner_markdown) {
            size_t start_idx = 0;
            while (start_idx < style.clean_text.length() && style.clean_text[start_idx] == ' ') ++start_idx;
            size_t end_idx = style.clean_text.length();
            while (end_idx > start_idx && style.clean_text[end_idx - 1] == ' ') --end_idx;

            std::string lead_spaces = style.clean_text.substr(0, start_idx);
            std::string core = style.clean_text.substr(start_idx, end_idx - start_idx);
            std::string trail_spaces = style.clean_text.substr(end_idx);

            if ((core.length() >= 6 && core.rfind("***", 0) == 0 && core.compare(core.length() - 3, 3, "***") == 0) ||
                (core.length() >= 6 && core.rfind("___", 0) == 0 && core.compare(core.length() - 3, 3, "___") == 0))
            {
                style.is_bold = true;
                style.is_italic = true;
                core = core.substr(3, core.length() - 6);
            }
            else if ((core.length() >= 4 && core.rfind("**", 0) == 0 && core.compare(core.length() - 2, 2, "**") == 0) ||
                (core.length() >= 4 && core.rfind("__", 0) == 0 && core.compare(core.length() - 2, 2, "__") == 0))
            {
                style.is_bold = true;
                core = core.substr(2, core.length() - 4);
            }
            else if ((core.length() >= 2 && core.front() == '*' && core.back() == '*') ||
                     (core.length() >= 2 && core.front() == '_' && core.back() == '_'))
            {
                style.is_italic = true;
                core = core.substr(1, core.length() - 2);
            }
            else if (core.length() >= 2 && core.front() == '`' && core.back() == '`')
            {
                style.is_mono = true;
                core = core.substr(1, core.length() - 2);
            }
            else if (core.length() >= 4 && core.rfind("~~", 0) == 0 && core.compare(core.length() - 2, 2, "~~") == 0)
            {
                style.is_strike = true;
                core = core.substr(2, core.length() - 4);
            }
            else if (core.length() >= 4 && core.rfind("$$", 0) == 0 && core.compare(core.length() - 2, 2, "$$") == 0)
            {
                style.is_strike = true;
                core = core.substr(2, core.length() - 4);
            }
            else if (core.length() >= 4 && core.rfind("++", 0) == 0 && core.compare(core.length() - 2, 2, "++") == 0)
            {
                style.is_underline = true;
                core = core.substr(2, core.length() - 4);
            }
            style.clean_text = lead_spaces + core + trail_spaces;
        }

        return style;
    }

    inline void PushMarkdownTagFont(const MarkdownConfig* config, const MarkdownTagStyle& style) {
        if (!config) config = GetActiveMarkdownConfig();
        if (!config) config = GetDefaultMarkdownConfig();
        if (style.is_mono) {
            ImFont* mono = (config && config->monoFont) ? config->monoFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!mono) {
                if (style.is_bold) mono = ImGui::GetFont(ImFontRole::MonospaceMedium);
                if (!mono) mono = ImGui::GetFont(ImFontRole::Monospace);
            }
#endif
            if (mono) {
                MarkdownDetail::PushMarkdownFont(mono);
                return;
            }
        }

        ImFont* fontToPush = nullptr;
        if (style.is_bold && style.is_italic) {
            fontToPush = (config && config->boldItalicFont) ? config->boldItalicFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPush) fontToPush = ImGui::GetFont(ImFontRole::BoldItalic);
#endif
        } else if (style.is_bold) {
            fontToPush = (config && config->boldFont) ? config->boldFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPush) fontToPush = ImGui::GetFont(ImFontRole::Bold);
#endif
        } else if (style.is_italic) {
            fontToPush = (config && config->italicFont) ? config->italicFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPush) fontToPush = ImGui::GetFont(ImFontRole::Italic);
#endif
        }
        if (fontToPush) {
            MarkdownDetail::PushMarkdownFont(fontToPush);
            return;
        }

        if (!config || !config->formatCallback) {
            return;
        }
        if (style.is_bold && style.is_italic) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 3; // Bold-Italic
            config->formatCallback(info, true);
        } else if (style.is_bold) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 2; // Bold
            config->formatCallback(info, true);
        } else if (style.is_italic) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 1; // Italic
            config->formatCallback(info, true);
        }
    }

    inline void PopMarkdownTagFont(const MarkdownConfig* config, const MarkdownTagStyle& style) {
        if (!config) config = GetActiveMarkdownConfig();
        if (!config) config = GetDefaultMarkdownConfig();
        if (style.is_mono) {
            ImFont* mono = (config && config->monoFont) ? config->monoFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!mono) {
                if (style.is_bold) mono = ImGui::GetFont(ImFontRole::MonospaceMedium);
                if (!mono) mono = ImGui::GetFont(ImFontRole::Monospace);
            }
#endif
            if (mono) {
                ImGui::PopFont();
                return;
            }
        }

        ImFont* fontToPop = nullptr;
        if (style.is_bold && style.is_italic) {
            fontToPop = (config && config->boldItalicFont) ? config->boldItalicFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPop) fontToPop = ImGui::GetFont(ImFontRole::BoldItalic);
#endif
        } else if (style.is_bold) {
            fontToPop = (config && config->boldFont) ? config->boldFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPop) fontToPop = ImGui::GetFont(ImFontRole::Bold);
#endif
        } else if (style.is_italic) {
            fontToPop = (config && config->italicFont) ? config->italicFont : nullptr;
#ifndef CONTRIB_DISABLE_TYPOGRAPHY
            if (!fontToPop) fontToPop = ImGui::GetFont(ImFontRole::Italic);
#endif
        }
        if (fontToPop) {
            ImGui::PopFont();
            return;
        }

        if (!config || !config->formatCallback) {
            return;
        }
        if (style.is_bold && style.is_italic) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 3; // Bold-Italic
            config->formatCallback(info, false);
        } else if (style.is_bold) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 2; // Bold
            config->formatCallback(info, false);
        } else if (style.is_italic) {
            MarkdownFormatInfo info;
            info.config = config;
            info.type = MarkdownFormatType::EMPHASIS;
            info.level = 1; // Italic
            config->formatCallback(info, false);
        }
    }

    using CustomTagCallback = std::function<void(const std::string& inner_text, const std::string& param)>;

    inline void EnsureTagFitsOnLine(float required_width) {
        const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
        if (config && config->wrapWidth < 0.0f) return;
        float lineStartX = 0.0f;
        float avail = 0.0f;
        MarkdownDetail::ResolveLineFloatGeometry(config ? config->wrapWidth : 0.0f, lineStartX, avail);
        float cursorX = ImGui::GetCursorScreenPos().x;
        float scale = (ImGui::GetFontSize() > 0.0f) ? (ImGui::GetFontSize() / 14.0f) : 1.0f;
        // Only wrap down if we are mid-line (cursor is not at the start) and the tag doesn't fit on this line:
        if ((cursorX - lineStartX) > (10.0f * scale) && required_width > avail) {
            ImGui::NewLine();
            MarkdownDetail::PrepareLineStartForFloats();
        }
    }

    // Pre-processes Markdown text to convert procedural vector icon shortcuts:
    // 1. Single-glyph backtick rescue: `↺` -> <icon undo />, `▲` -> <icon caret-up />
    // 2. Steven's raw-fallback link macro: #[label](ICON_NAME) -> <icon ICON_NAME />
    // 3. Emoji shortcodes: :icon_name: -> <icon icon_name />
    // 4. Raw 3-byte Unicode glyphs: ↺ -> <icon undo />, ▲ -> <icon caret-up />, etc.
    // Preserves fenced code blocks (``` or ~~~).
    inline bool PreprocessMarkdownIconsAndShortcodes(const char* text, size_t len, std::string& out) {
        if (!text || len == 0) return false;
#if !defined(CONTRIB_HAS_ICONS)
        (void)out;
        return false;
#else
        auto matchRescuedGlyph = [](const char* s, size_t pos, size_t end, size_t& out_glyph_len) -> const char* {
            if (pos + 2 < end && (unsigned char)s[pos] == 0xE2) {
                unsigned char c1 = (unsigned char)s[pos + 1];
                unsigned char c2 = (unsigned char)s[pos + 2];
                const char* icon_name = nullptr;
                if (c1 == 0x86 && c2 == 0xBA) icon_name = "undo";
                else if (c1 == 0x86 && c2 == 0xBB) icon_name = "redo";
                else if (c1 == 0x86 && c2 == 0x90) icon_name = "arrow-left";
                else if (c1 == 0x86 && c2 == 0x91) icon_name = "arrow-up";
                else if (c1 == 0x86 && c2 == 0x92) icon_name = "arrow-right";
                else if (c1 == 0x86 && c2 == 0x93) icon_name = "arrow-down";
                else if (c1 == 0x96 && c2 == 0xB2) icon_name = "caret-up";
                else if (c1 == 0x96 && (c2 == 0xBC || c2 == 0xBE)) icon_name = "caret-down";
                else if (c1 == 0x97 && c2 == 0x80) icon_name = "caret-left";
                else if (c1 == 0x96 && c2 == 0xB6) icon_name = "caret-right";
                else if (c1 == 0x9C && (c2 == 0x93 || c2 == 0x94)) icon_name = "check";
                else if (c1 == 0x9C && (c2 == 0x97 || c2 == 0x98)) icon_name = "cross";
                else if (c1 == 0x9A && c2 == 0x99) icon_name = "gear";
                else if (c1 == 0x84 && c2 == 0xB9) icon_name = "info";
                else if (c1 == 0x9A && c2 == 0xA0) icon_name = "warning";
                else if (c1 == 0x98 && c2 == 0x85) icon_name = "star";
                else if (c1 == 0x9C && c2 == 0x88) icon_name = "plane";
                if (icon_name) {
                    out_glyph_len = 3;
                    return icon_name;
                }
            }
            if (pos + 3 < end && (unsigned char)s[pos] == 0xF0 &&
                (unsigned char)s[pos + 1] == 0x9F && (unsigned char)s[pos + 2] == 0x90) {
                unsigned char c3 = (unsigned char)s[pos + 3];
                const char* dragon_icon = (c3 == 0x89) ? "ouroboros" : ((c3 == 0xB2) ? "ouroboros-alt" : nullptr);
                if (dragon_icon) {
                    out_glyph_len = 4;
                    return dragon_icon;
                }
            }
            return nullptr;
        };

        out.reserve(len + 128);
        bool any_replaced = false;
        bool in_fence = false;
        char fence_char = '\0';
        size_t fence_len = 0;

        size_t i = 0;
        while (i < len) {
            // Check for start/end of fenced code blocks (``` or ~~~), including inside '>' blockquotes:
            if (i == 0 || text[i-1] == '\n' || text[i-1] == '\r') {
                size_t fscan = i;
                while (fscan < len && (text[fscan] == ' ' || text[fscan] == '\t' || text[fscan] == '>')) ++fscan;
                if (fscan < len && (text[fscan] == '`' || text[fscan] == '~')) {
                    char fc = text[fscan];
                    size_t fl = 0;
                    while (fscan + fl < len && text[fscan + fl] == fc) ++fl;
                    if (fl >= 3) {
                        if (!in_fence) {
                            in_fence = true;
                            fence_char = fc;
                            fence_len = fl;
                        } else if (fc == fence_char && fl >= fence_len) {
                            in_fence = false;
                            fence_char = '\0';
                            fence_len = 0;
                        }
                        while (i < fscan + (size_t)fl) {
                            out.push_back(text[i++]);
                        }
                        continue;
                    }
                }
            }

            if (in_fence) {
                out.push_back(text[i++]);
                continue;
            }

            // 1. Backtick handling:
            //    - If single-glyph or bracketed single-glyph backtick rescue
            //      (e.g. `↺`, `[↺]`, `▲`, `▼`, `^`, `[^]`, `v`, `[v]`):
            //      convert to `<icon ... />` (preserving `[` / `]` if bracketed).
            //    - Otherwise (inline code span like `:plane:`, `<icon ... />`, `#[^](ICON)`):
            //      PRESERVE VERBATIM! Do NOT expand shortcodes or macros inside code spans.
            if (text[i] == '`') {
                size_t backtick_count = 0;
                while (i + backtick_count < len && text[i + backtick_count] == '`') {
                    ++backtick_count;
                }
                if (backtick_count <= 2) {
                    size_t k = i + backtick_count;
                    size_t close_pos = std::string::npos;
                    while (k < len && text[k] != '\n' && text[k] != '\r') {
                        if (text[k] == '`') {
                            size_t match_len = 0;
                            while (k + match_len < len && text[k + match_len] == '`') ++match_len;
                            if (match_len == backtick_count) {
                                close_pos = k;
                                break;
                            }
                            k += match_len;
                        } else {
                            ++k;
                        }
                    }

                    if (close_pos != std::string::npos) {
                        if (backtick_count == 1) {
                            std::string inner(text + i + 1, close_pos - (i + 1));
                            bool has_brackets = (inner.length() >= 3 && inner.front() == '[' && inner.back() == ']');
                            std::string query = has_brackets ? inner.substr(1, inner.length() - 2) : inner;
                            if (has_brackets) {
                                while (!query.empty() && (query.front() == ' ' || query.front() == '\t')) query.erase(query.begin());
                                while (!query.empty() && (query.back() == ' ' || query.back() == '\t')) query.pop_back();
                            }
                            std::string norm = NormalizeIconName(query.c_str());
                            if (IsVectorIcon(norm.c_str())) {
                                bool is_raw_glyph = (query.length() == 3 && (unsigned char)query[0] == 0xE2) ||
                                                    (query.length() == 4 && (unsigned char)query[0] == 0xF0 &&
                                                     (unsigned char)query[1] == 0x9F && (unsigned char)query[2] == 0x90 &&
                                                     ((unsigned char)query[3] == 0x89 || (unsigned char)query[3] == 0xB2));
                                if (is_raw_glyph || query == "^" || query == "v") {
                                    if (has_brackets) out.push_back('[');
                                    out.append("<icon ");
                                    out.append(norm);
                                    out.append(" />");
                                    if (has_brackets) out.push_back(']');
                                    any_replaced = true;
                                    i = close_pos + 1;
                                    continue;
                                }
                            }

                            // Multi-character inline code Unicode rescue:
                            // Split single-backtick spans around embedded rescued vector glyphs
                            // (e.g. `ImGui::Key("↑")` -> `ImGui::Key("`<icon arrow-up />`")`)
                            // while leaving ASCII shortcodes like `:arrow-up:` verbatim.
                            bool has_embedded_glyph = false;
                            for (size_t gi = 0; gi < inner.size(); ) {
                                size_t glen = 0;
                                if (matchRescuedGlyph(inner.c_str(), gi, inner.size(), glen)) {
                                    has_embedded_glyph = true;
                                    break;
                                }
                                ++gi;
                            }
                            if (has_embedded_glyph) {
                                size_t seg_start = 0;
                                size_t gi = 0;
                                while (gi < inner.size()) {
                                    size_t glen = 0;
                                    const char* gicon = matchRescuedGlyph(inner.c_str(), gi, inner.size(), glen);
                                    if (gicon) {
                                        if (gi > seg_start) {
                                            out.push_back('`');
                                            out.append(inner, seg_start, gi - seg_start);
                                            out.push_back('`');
                                        }
                                        out.append("<icon ");
                                        out.append(gicon);
                                        out.append(" />");
                                        gi += glen;
                                        seg_start = gi;
                                    } else {
                                        ++gi;
                                    }
                                }
                                if (seg_start < inner.size()) {
                                    out.push_back('`');
                                    out.append(inner, seg_start, inner.size() - seg_start);
                                    out.push_back('`');
                                }
                                any_replaced = true;
                                i = close_pos + 1;
                                continue;
                            }
                        }

                        // Preserving inline code verbatim
                        size_t span_len = (close_pos + backtick_count) - i;
                        out.append(text + i, span_len);
                        i += span_len;
                        continue;
                    }
                }
            }

            // 2. Steven's raw-fallback link macro: #[label](ICON_NAME)
            //    e.g. #[^](ICON_CARET_UP) or #[↺](ICON_UNDO)
            if (text[i] == '#' && i + 1 < len && text[i + 1] == '[') {
                size_t close_bracket = std::string::npos;
                for (size_t k = i + 2; k < len && text[k] != '\n' && text[k] != '\r'; ++k) {
                    if (text[k] == ']') { close_bracket = k; break; }
                }
                if (close_bracket != std::string::npos && close_bracket + 1 < len && text[close_bracket + 1] == '(') {
                    size_t close_paren = std::string::npos;
                    for (size_t k = close_bracket + 2; k < len && text[k] != '\n' && text[k] != '\r'; ++k) {
                        if (text[k] == ')') { close_paren = k; break; }
                    }
                    if (close_paren != std::string::npos) {
                        std::string target(text + close_bracket + 2, close_paren - (close_bracket + 2));
                        std::string target_icon = target;
                        std::string target_extra = "";
                        size_t sp = target.find(' ');
                        if (sp != std::string::npos) {
                            std::string w1 = target.substr(0, sp);
                            std::string w2 = target.substr(sp + 1);
                            if (ImGui::ResolveNamedIconTexture(w1.c_str(), nullptr) != (ImTextureID)0) {
                                target_icon = w1;
                                target_extra = w2;
                            } else if (ImGui::ResolveNamedIconTexture(w2.c_str(), nullptr) != (ImTextureID)0) {
                                target_icon = w2;
                                target_extra = w1;
                            } else if (IsVectorIcon(NormalizeIconName(w1.c_str()).c_str())) {
                                target_icon = NormalizeIconName(w1.c_str());
                                target_extra = w2;
                            } else if (IsVectorIcon(NormalizeIconName(w2.c_str()).c_str())) {
                                target_icon = NormalizeIconName(w2.c_str());
                                target_extra = w1;
                            }
                        } else {
                            if (ImGui::ResolveNamedIconTexture(target.c_str(), nullptr) != (ImTextureID)0) {
                                target_icon = target;
                            } else {
                                target_icon = NormalizeIconName(target.c_str());
                            }
                        }

                        if (ImGui::IsResolvableIcon(target_icon.c_str())) {
                            out.append("<icon ");
                            out.append(target_icon);
                            if (!target_extra.empty()) {
                                out.push_back(' ');
                                out.append(target_extra);
                            }
                            out.append(" />");
                            any_replaced = true;
                            i = close_paren + 1;
                            continue;
                        }
                    }
                }
            }

            // 3. Emoji shortcodes: :icon_name:
            //    e.g. :undo:, :reset:, :caret_up:, :gear:, :check:
            if (text[i] == ':') {
                bool is_boundary = (i == 0 || (!isalnum((unsigned char)text[i-1]) && text[i-1] != ':' && text[i-1] != '\\'));
                if (is_boundary) {
                    size_t next_colon = std::string::npos;
                    for (size_t k = i + 1; k < len && text[k] != '\n' && text[k] != '\r' && text[k] != ' ' && text[k] != '\t' && (k - i) < 32; ++k) {
                        if (text[k] == ':') { next_colon = k; break; }
                    }
                    if (next_colon != std::string::npos && next_colon > i + 1) {
                        std::string candidate(text + i + 1, next_colon - (i + 1));
                        const bool has_named_tex = (ImGui::ResolveNamedIconTexture(candidate.c_str(), nullptr) != (ImTextureID)0);
                        std::string resolved_icon = has_named_tex ? candidate : NormalizeIconName(candidate.c_str());
                        if (has_named_tex || IsVectorIcon(resolved_icon.c_str())) {
                            out.append("<icon ");
                            out.append(resolved_icon);
                            out.append(" />");
                            any_replaced = true;
                            i = next_colon + 1;
                            continue;
                        }
                    }
                }
            }

            // 4. Raw 3-byte & 4-byte UTF-8 Unicode glyphs outside code blocks:
            {
                size_t glen = 0;
                const char* icon_name = matchRescuedGlyph(text, i, len, glen);
                if (icon_name) {
                    out.append("<icon ");
                    out.append(icon_name);
                    out.append(" />");
                    any_replaced = true;
                    i += glen;
                    continue;
                }
            }

            out.push_back(text[i++]);
        }

        return any_replaced;
#endif
    }

    // Internal recursive implementation for MeasureMarkdownLineWidth().
    // Tracks dynamic v1.92+ size-tag scaling (size_scale), inherited bold/italic state across
    // nested wrapper tags (<b>, <color>, <big>, etc.), and pre-1.92 baked font role overrides.
    inline float MeasureMarkdownLineWidthImpl(const char* text,
                                              size_t len,
                                              const MarkdownConfig* config,
                                              float size_scale,
                                              bool force_bold,
                                              bool force_italic,
                                              int depth,
                                              ImFont* override_base_font) {
        if (!text || len == 0 || depth > 6) return 0.0f;
        if (size_scale <= 0.0f) size_scale = 1.0f;
        if (!config) config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();

#if defined(CONTRIB_HAS_ICONS)
        std::string processed_icons;
        if (depth == 0 && PreprocessMarkdownIconsAndShortcodes(text, len, processed_icons)) {
            text = processed_icons.c_str();
            len = processed_icons.length();
        }
#endif

        // Check for leading header (#, ##, ###) at top level only
        int heading_level = 0;
        size_t i = 0;
        if (depth == 0) {
            while (i < len && text[i] == ' ') ++i;
            size_t h_start = i;
            while (i < len && text[i] == '#') {
                ++heading_level;
                ++i;
            }
            if (heading_level > 0 && i < len && (text[i] == ' ' || text[i] == '\t')) {
                ++i; // skip space after '#'
                // CommonMark 4.2: Strip optional trailing closing '#' sequence
                const char* h_end = text + len;
                TrimTrailingHeadingHashes(text + i, h_end);
                len = (size_t)(h_end - text);
            } else {
                heading_level = 0;
                i = h_start;
            }
        }

        ImFont* ambient_font = ImGui::GetFont();
        const float ambient_size = ImGui::GetFontSize();
        const float ambient_native = MarkdownDetail::GetNativeFontPixelSize(ambient_font);
        const float zoom_ratio = (ambient_size > 0.0f && ambient_native > 0.0f)
                                     ? (ambient_size / ambient_native)
                                     : ImGui::MarkdownDetail::GetActiveContentZoom();

        ImFont* base_font = override_base_font
                                ? override_base_font
                                : ((config && config->regularFont) ? config->regularFont : ambient_font);
        if (heading_level == 1 && config) {
            if (config->h1Font) base_font = config->h1Font;
            else if (config->headingFormats[0].font) base_font = config->headingFormats[0].font;
        } else if (heading_level == 2 && config) {
            if (config->h2Font) base_font = config->h2Font;
            else if (config->headingFormats[1].font) base_font = config->headingFormats[1].font;
        } else if (heading_level >= 3 && config) {
            if (config->h3Font) base_font = config->h3Font;
            else if (heading_level == 3 && config->headingFormats[2].font) base_font = config->headingFormats[2].font;
            else if (heading_level >= 4 && config->headingFormats[3].font) base_font = config->headingFormats[3].font;
        }

        ImFont* heading_italic = nullptr;
        if (heading_level == 1 && config && config->h1ItalicFont) heading_italic = config->h1ItalicFont;
        else if (heading_level == 2 && config && config->h2ItalicFont) heading_italic = config->h2ItalicFont;
        else if (heading_level >= 3 && config && config->h3ItalicFont) heading_italic = config->h3ItalicFont;
        if (!heading_italic && config) heading_italic = config->headingItalicFont;

        float body_italic_size = 0.0f;
        if (config && config->italicFont) {
            const float italic_native = MarkdownDetail::GetNativeFontPixelSize(config->italicFont);
            if (italic_native > 0.0f) body_italic_size = italic_native * zoom_ratio * size_scale;
        }

        float font_size = ambient_size;
        if (base_font && base_font != ambient_font) {
            const float base_native = MarkdownDetail::GetNativeFontPixelSize(base_font);
            if (base_native > 0.0f) font_size = base_native * zoom_ratio;
        }
        if (font_size <= 0.0f) font_size = 14.0f * zoom_ratio;
        font_size *= size_scale;
        const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
        const float line_avail_w = MarkdownDetail::ResolveFullLineAvailWidth(config);

        struct ScopedMeasureConfig {
            const MarkdownConfig* prev;
            explicit ScopedMeasureConfig(const MarkdownConfig* cur) : prev(GetActiveMarkdownConfig()) {
                if (cur) GetActiveMarkdownConfig() = cur;
            }
            ~ScopedMeasureConfig() {
                GetActiveMarkdownConfig() = prev;
            }
        } measure_cfg_scope(config);

        auto resolveStyledFont = [&](bool want_mono, bool want_bold, bool want_italic, ImFont* fallback) -> ImFont* {
            if (want_mono) {
                ImFont* mono = (config && config->monoFont) ? config->monoFont : nullptr;
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                if (!mono) {
                    if (want_bold) mono = ImGui::GetFont(ImFontRole::MonospaceMedium);
                    if (!mono) mono = ImGui::GetFont(ImFontRole::Monospace);
                }
#endif
                if (mono) return mono;
            }
            if (want_bold && want_italic) {
                ImFont* bi = (config && config->boldItalicFont) ? config->boldItalicFont : nullptr;
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                if (!bi) bi = ImGui::GetFont(ImFontRole::BoldItalic);
#endif
                if (bi) return bi;
            }
            if (want_bold) {
                ImFont* b = (config && config->boldFont) ? config->boldFont : nullptr;
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                if (!b) b = ImGui::GetFont(ImFontRole::Bold);
#endif
                if (b) return b;
            }
            if (want_italic) {
                ImFont* it = (config && config->italicFont) ? config->italicFont : nullptr;
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                if (!it) it = ImGui::GetFont(ImFontRole::Italic);
#endif
                if (it) return it;
            }
            return fallback;
        };

        float total_w = 0.0f;
        float max_line_w = 0.0f;
        std::string seg;

        const float clamp_ovr = MarkdownDetail::GetActiveCaptionFontSizeOverride();
        auto flush_seg = [&](ImFont* seg_font) {
            if (!seg.empty()) {
                ImFont* f = seg_font ? seg_font : base_font;
                if (!f) f = ImGui::GetFont();
                float seg_sz = font_size;
                if (f != base_font) {
                    const float f_native = (clamp_ovr > 0.0f) ? clamp_ovr : MarkdownDetail::GetNativeFontPixelSize(f);
                    if (f_native > 0.0f) seg_sz = f_native * zoom_ratio * size_scale;
                }
                ImVec2 sz = f->CalcTextSizeA(seg_sz, FLT_MAX, 0.0f, seg.c_str(), seg.c_str() + seg.size());
                total_w += sz.x;
                seg.clear();
            }
        };

        bool in_code_span = false;
        bool in_md_bold = false;
        bool in_md_italic = false;
        char active_double_delim = '\0';
        char active_single_delim = '\0';

        auto computeCurrentFont = [&]() -> ImFont* {
            if (in_code_span) {
                return resolveStyledFont(true, false, false, base_font);
            }
            if (heading_level > 0) {
                if (force_italic || in_md_italic) {
                    if (heading_italic) return heading_italic;
                    if (body_italic_size > 0.0f && body_italic_size >= (font_size - 0.5f) && config && config->italicFont) {
                        return config->italicFont;
                    }
                }
                return base_font;
            }
            return resolveStyledFont(false, force_bold || in_md_bold, force_italic || in_md_italic, base_font);
        };

        ImFont* cur_font = computeCurrentFont();

        while (i < len) {
            char c = text[i];

            if (c == '`') {
                if (in_code_span) {
                    flush_seg(cur_font);
                    in_code_span = false;
                    cur_font = computeCurrentFont();
                    ++i;
                    continue;
                } else {
                    bool has_close_bt = false;
                    for (size_t k = i + 1; k < len; ++k) {
                        if (text[k] == '`') { has_close_bt = true; break; }
                    }
                    if (has_close_bt) {
                        flush_seg(cur_font);
                        in_code_span = true;
                        cur_font = computeCurrentFont();
                        ++i;
                        continue;
                    }
                }
            }

            if (in_code_span) {
                seg.push_back(c);
                ++i;
                continue;
            }

            if (c == '\n') {
                flush_seg(cur_font);
                if (total_w > max_line_w) max_line_w = total_w;
                total_w = 0.0f;
                ++i;
                continue;
            }

            // Markdown bold/italic/strikethrough/underline delimiters (require matching closing delimiter
            // and never strip intraword underscores like lua_rudder_control or literal C++)
            if (c == '*' || c == '_' || c == '~' || c == '+') {
                if (i + 1 < len && text[i + 1] == c) {
                    const bool is_bold_delim = (c == '*') || (c == '_' && !(config && config->underlineWithUnderscores));
                    if (active_double_delim == c) {
                        flush_seg(cur_font);
                        active_double_delim = '\0';
                        if (is_bold_delim) in_md_bold = false;
                        cur_font = computeCurrentFont();
                        i += 2;
                        continue;
                    } else if (active_double_delim == '\0') {
                        bool has_close_dbl = false;
                        for (size_t k = i + 2; k + 1 < len; ++k) {
                            if (text[k] == c && text[k + 1] == c) { has_close_dbl = true; break; }
                        }
                        if (has_close_dbl) {
                            flush_seg(cur_font);
                            active_double_delim = c;
                            if (is_bold_delim) in_md_bold = true;
                            cur_font = computeCurrentFont();
                            i += 2;
                            continue;
                        }
                    }
                } else if (c == '*' || c == '_') {
                    const bool is_intraword_u = (c == '_' && i > 0 && i + 1 < len &&
                                                 isalnum((unsigned char)text[i - 1]) &&
                                                 isalnum((unsigned char)text[i + 1]));
                    if (!is_intraword_u) {
                        if (active_single_delim == c) {
                            flush_seg(cur_font);
                            active_single_delim = '\0';
                            in_md_italic = false;
                            cur_font = computeCurrentFont();
                            ++i;
                            continue;
                        } else if (active_single_delim == '\0') {
                            bool has_close_sgl = false;
                            for (size_t k = i + 1; k < len; ++k) {
                                if (text[k] == c && !(c == '_' && k > 0 && k + 1 < len &&
                                                      isalnum((unsigned char)text[k - 1]) &&
                                                      isalnum((unsigned char)text[k + 1]))) {
                                    has_close_sgl = true;
                                    break;
                                }
                            }
                            if (has_close_sgl) {
                                flush_seg(cur_font);
                                active_single_delim = c;
                                in_md_italic = true;
                                cur_font = computeCurrentFont();
                                ++i;
                                continue;
                            }
                        }
                    }
                }
            }

            // Inline images ![alt](url){attrs} and links [label](url):
            const bool is_img_start = (c == '!' && i + 1 < len &&
#if defined(IMGUI_MARKDOWN_DELIMITER_CURLY_ONLY) || defined(CONTRIB_MARKDOWN_CURLY_ONLY)
                                       text[i + 1] == '{'
#else
                                       (text[i + 1] == '[' || text[i + 1] == '{')
#endif
                                       );
            const bool is_link_start = (!is_img_start && !heading_level &&
#if defined(IMGUI_MARKDOWN_DELIMITER_CURLY_ONLY) || defined(CONTRIB_MARKDOWN_CURLY_ONLY)
                                        c == '{'
#else
                                        (c == '[' || c == '{')
#endif
                                        );
            if (is_img_start || is_link_start) {
                const size_t open_brk = is_img_start ? (i + 1) : i;
                const char brk_close = (text[open_brk] == '{') ? '}' : ']';
                size_t close_brk = std::string::npos;
                for (size_t k = open_brk + 1; k < len; ++k) {
                    if (text[k] == '\n' || text[k] == '\r') break;
                    if (text[k] == brk_close) { close_brk = k; break; }
                }
                if (close_brk != std::string::npos && close_brk + 1 < len && text[close_brk + 1] == '(') {
                    int paren_depth = 1;
                    size_t close_paren = std::string::npos;
                    for (size_t k = close_brk + 2; k < len; ++k) {
                        if (text[k] == '\n' || text[k] == '\r') break;
                        if (text[k] == '(') ++paren_depth;
                        else if (text[k] == ')') {
                            --paren_depth;
                            if (paren_depth == 0) { close_paren = k; break; }
                        }
                    }
                    if (close_paren != std::string::npos) {
                        flush_seg(cur_font);
                        const char* label_ptr = text + open_brk + 1;
                        const size_t label_len = close_brk - (open_brk + 1);
                        const char* url_ptr = text + close_brk + 2;
                        const size_t url_len = close_paren - (close_brk + 2);
                        size_t next_idx = close_paren + 1;

                        if (is_img_start) {
                            size_t p_attr = next_idx;
                            while (p_attr < len && (text[p_attr] == ' ' || text[p_attr] == '\t')) ++p_attr;
                            std::string combined_url(url_ptr, url_len);
                            if (p_attr < len && text[p_attr] == '{') {
                                char aq = '\0';
                                size_t close_brace = std::string::npos;
                                for (size_t k = p_attr + 1; k < len; ++k) {
                                    if (text[k] == '\n' || text[k] == '\r') break;
                                    if (aq != '\0') {
                                        if (text[k] == aq && text[k - 1] != '\\') aq = '\0';
                                        continue;
                                    }
                                    if (text[k] == '"' || text[k] == '\'') { aq = text[k]; continue; }
                                    if (text[k] == '}') { close_brace = k; break; }
                                }
                                if (close_brace != std::string::npos) {
                                    combined_url += ' ';
                                    combined_url.append(text + p_attr + 1, close_brace - (p_attr + 1));
                                    next_idx = close_brace + 1;
                                }
                            }

                            MarkdownImageCallback* imageCb = (config && config->imageCallback) ? config->imageCallback : GetDefaultMarkdownImageCallback();
                            MarkdownImageData imgData;
                            if (imageCb) {
                                imgData = imageCb({ label_ptr, (int)label_len, combined_url.c_str(), (int)combined_url.size(), config ? config->userData : nullptr, true });
                            }
                            if (imgData.isValid) {
                                float img_w = imgData.size.x;
                                if (line_avail_w > 1.0f && img_w > line_avail_w) img_w = line_avail_w;
                                total_w += img_w;
                            } else {
                                std::string disp = MarkdownDetail::CleanDisplayImageUrl(url_ptr, (int)url_len);
                                std::string ph = imgData.isLoading
                                                     ? ("( Loading " + disp + "... )")
                                                     : ("( Image " + disp + " not loaded )");
                                ImFont* pf = base_font ? base_font : ImGui::GetFont();
                                total_w += pf->CalcTextSizeA(font_size, FLT_MAX, 0.0f, ph.c_str(), ph.c_str() + ph.size()).x;
                            }
                        } else {
                            total_w += MeasureMarkdownLineWidthImpl(label_ptr, label_len, config,
                                                                    size_scale,
                                                                    force_bold || in_md_bold,
                                                                    force_italic || in_md_italic,
                                                                    depth + 1,
                                                                    override_base_font);
                        }

                        i = next_idx;
                        continue;
                    }
                }
            }

            // Inline tags: <pill...>, <badge...>, <kbd...>, <backdrop...>, etc.
            if (c == '<') {
                size_t tag_close = std::string::npos;
                for (size_t k = i + 1; k < len; ++k) {
                    if (text[k] == '>') { tag_close = k; break; }
                    if (text[k] == '\n' || text[k] == '<') break;
                }
                if (tag_close != std::string::npos) {
                    size_t name_start = i + 1;
                    size_t name_end = tag_close;
                    for (size_t k = name_start; k < tag_close; ++k) {
                        if (text[k] == '=' || text[k] == ' ' || text[k] == '\t' || text[k] == ':' || text[k] == '/') {
                            name_end = k;
                            break;
                        }
                    }
                    std::string tag_name = std::string(text + name_start, name_end - name_start);
                    for (char& ch : tag_name) ch = (char)tolower((unsigned char)ch);

                    // Void line-break tag (<br>, <br/>, <br />, <br></br>): split and measure max single-line width
                    if (tag_name == "br") {
                        flush_seg(cur_font);
                        if (total_w > max_line_w) max_line_w = total_w;
                        total_w = 0.0f;
                        size_t next_i = tag_close + 1;
                        if (next_i + 5 <= len && text[next_i] == '<' && text[next_i + 1] == '/' &&
                            (text[next_i + 2] == 'b' || text[next_i + 2] == 'B') &&
                            (text[next_i + 3] == 'r' || text[next_i + 3] == 'R') &&
                            text[next_i + 4] == '>') {
                            next_i += 5;
                        }
                        while (next_i < len && (text[next_i] == ' ' || text[next_i] == '\t')) ++next_i;
                        i = next_i;
                        continue;
                    }

                    std::string close_tag = "</" + tag_name + ">";
                    size_t close_pos = std::string::npos;
                    for (size_t k = tag_close + 1; k + close_tag.size() <= len; ++k) {
                        if (text[k] == '<') {
                            std::string candidate(text + k, close_tag.size());
                            for (char& ch : candidate) ch = (char)tolower((unsigned char)ch);
                            if (candidate == close_tag) {
                                close_pos = k;
                                break;
                            }
                        }
                    }

                    if (close_pos != std::string::npos) {
                        flush_seg(cur_font);
                        if (tag_name == "icon") {
                            total_w += font_size * 0.90f + 2.0f * scale;
                            i = close_pos + close_tag.size();
                            continue;
                        }
                        std::string inner(text + tag_close + 1, close_pos - (tag_close + 1));
                        std::string params = (name_end < tag_close) ? std::string(text + name_end, tag_close - name_end) : "";
                        const bool is_literal_code_tag = (tag_name == "mono" || tag_name == "code");
                        const bool is_capsule_measure = (tag_name == "pill" || tag_name == "badge" || tag_name == "tag" ||
                                                         tag_name == "kbd" || tag_name == "key" || tag_name == "kdb" || tag_name == "keycap" ||
                                                         tag_name == "btn");
                        const bool is_size_tag = (tag_name == "tiny" || tag_name == "small" ||
                                                  tag_name == "big"  || tag_name == "large" ||
                                                  tag_name == "huge" ||
                                                  tag_name == "regular" || tag_name == "prop" || tag_name == "sans");
                        const bool is_wrapper_tag = is_size_tag ||
                                                    tag_name == "b" || tag_name == "strong" ||
                                                    tag_name == "i" || tag_name == "em" || tag_name == "bi" ||
                                                    tag_name == "color" || tag_name == "col" ||
                                                    tag_name == "u" || tag_name == "ins" ||
                                                    tag_name == "s" || tag_name == "del" || tag_name == "strike" ||
                                                    tag_name == "center" || tag_name == "right";

                        float child_scale = size_scale;
                        ImFont* next_override_font = override_base_font;
                        if (is_size_tag) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                            if (tag_name == "tiny")                                          child_scale = 0.72f;
                            else if (tag_name == "small")                                    child_scale = 0.85f;
                            else if (tag_name == "big" || tag_name == "large")               child_scale = 1.25f;
                            else if (tag_name == "huge")                                     child_scale = 1.50f;
                            else                                                             child_scale = 1.00f;
                            if (tag_name == "regular" || tag_name == "prop" || tag_name == "sans") {
                                next_override_font = (config && config->regularFont) ? config->regularFont : nullptr;
                            }
#else
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                            if (tag_name == "small")                                         next_override_font = ImGui::GetFont(ImFontRole::Small);
                            else if (tag_name == "tiny")                                     next_override_font = ImGui::GetFont(ImFontRole::Tiny);
                            else if (tag_name == "big" || tag_name == "large")               next_override_font = ImGui::GetFont(ImFontRole::Title);
                            else if (tag_name == "huge")                                     next_override_font = ImGui::GetFont(ImFontRole::BoldLarge);
                            else if (tag_name == "regular" || tag_name == "prop" || tag_name == "sans") next_override_font = ImGui::GetFont(ImFontRole::Regular);
#endif
#endif
                        }

                        const bool has_nested_markup =
                            (inner.find('<') != std::string::npos) ||
                            (inner.find('*') != std::string::npos) ||
                            (inner.find('`') != std::string::npos) ||
                            (inner.find('[') != std::string::npos) ||
                            (inner.find('{') != std::string::npos) ||
                            (inner.find("__") != std::string::npos) ||
                            (inner.find("~~") != std::string::npos) ||
                            (inner.find("++") != std::string::npos);

                        if (is_wrapper_tag && has_nested_markup && depth < 6) {
                            MarkdownTagStyle wrap_style = ParseMarkdownTagStyle("", params, false, false);
                            const bool next_bold   = force_bold || in_md_bold || wrap_style.is_bold ||
                                                     (tag_name == "b" || tag_name == "strong" || tag_name == "bi");
                            const bool next_italic = force_italic || in_md_italic || wrap_style.is_italic ||
                                                     (tag_name == "i" || tag_name == "em" || tag_name == "bi");
                            if (wrap_style.is_mono) {
                                ImFont* mono = resolveStyledFont(true, next_bold, false, nullptr);
                                if (mono) next_override_font = mono;
                            }
                            total_w += MeasureMarkdownLineWidthImpl(inner.data(), inner.size(), config,
                                                                    child_scale, next_bold, next_italic,
                                                                    depth + 1, next_override_font);
                            i = close_pos + close_tag.size();
                            continue;
                        }

                        MarkdownTagStyle style = ParseMarkdownTagStyle(inner, params, is_capsule_measure, !is_literal_code_tag);
                        if (is_literal_code_tag) style.is_mono = true;
                        const bool want_bold   = force_bold || in_md_bold || style.is_bold ||
                                                 (tag_name == "b" || tag_name == "strong" || tag_name == "bi");
                        const bool want_italic = force_italic || in_md_italic || style.is_italic ||
                                                 (tag_name == "i" || tag_name == "em" || tag_name == "bi");
                        ImFont* tag_base = (is_size_tag && next_override_font) ? next_override_font : (cur_font ? cur_font : base_font);
                        ImFont* tf = resolveStyledFont(style.is_mono, want_bold, want_italic, tag_base);
                        if (!tf) tf = ImGui::GetFont();

                        float tf_size = font_size * ((size_scale > 0.0f) ? (child_scale / size_scale) : child_scale);
                        if (tf != base_font || child_scale != size_scale) {
                            const float tf_native = (clamp_ovr > 0.0f) ? clamp_ovr : MarkdownDetail::GetNativeFontPixelSize(tf);
                            if (tf_native > 0.0f) tf_size = tf_native * zoom_ratio * child_scale;
                        }
                        const float eff_scale = (tf_size > 0.0f) ? (tf_size / 14.0f) : scale;
                        const bool is_key_capsule = (tag_name == "kbd" || tag_name == "key" || tag_name == "kdb" || tag_name == "keycap");
                        const bool is_compact_capsule = (tag_name == "pill" || tag_name == "badge" || tag_name == "tag" || is_key_capsule);
                        const float measure_font_sz = is_key_capsule
                            ? ImMax(8.0f, std::round(tf_size * 0.84f))
                            : (is_compact_capsule ? ImMax(8.0f, std::round(tf_size * 0.82f)) : tf_size);
                        float inner_w = 0.0f;
#if defined(CONTRIB_HAS_BADGES)
                        if (is_compact_capsule) {
                            std::vector<ImGui::Detail::CapsuleSegment> m_segs;
                            const char* ct_beg = style.clean_text.c_str();
                            const char* ct_end = ImGui::FindRenderedTextEnd(ct_beg, ct_beg + style.clean_text.size());
                            ImGui::Detail::TokenizeCapsuleLabel(ct_beg, ct_end, m_segs, is_key_capsule);
                            const float m_icon_sz = std::round(measure_font_sz * 0.92f);
                            inner_w = ImGui::Detail::CalcCapsuleContentWidth(m_segs, tf, measure_font_sz, m_icon_sz, !style.icon_name.empty());
                        } else
#endif
                        {
                            inner_w = tf->CalcTextSizeA(measure_font_sz, FLT_MAX, 0.0f, style.clean_text.c_str(), style.clean_text.c_str() + style.clean_text.size()).x;
                        }
                        float icon_w = 0.0f;
                        float gap_x = 0.0f;
                        if (!style.icon_name.empty()) {
                            ImVec2 isz(0.0f, 0.0f);
#if defined(CONTRIB_HAS_ICONS)
                            ImGui::ResolveNamedIconTexture(style.icon_name.c_str(), &isz);
#else
                            if (Detail::GetNamedTextureResolver()) {
                                Detail::GetNamedTextureResolver()(style.icon_name.c_str(), &isz);
                            }
#endif
                            const float base_icon_h = is_compact_capsule ? std::round(measure_font_sz * 0.92f) : tf_size;
                            if (isz.y > 0.0f) {
                                float aspect = (isz.x > 0.0f) ? (isz.x / isz.y) : 1.0f;
                                icon_w = base_icon_h * aspect;
                            } else {
                                icon_w = base_icon_h;
                            }
                            if (!style.clean_text.empty()) gap_x = is_compact_capsule ? ImMax(3.5f * eff_scale, 2.5f) : ImMax(4.0f * eff_scale, 3.0f);
                        }
                        float pad_x = 0.0f;
                        if (tag_name == "pill") {
                            pad_x = !style.clean_text.empty() ? ImMax(6.0f * eff_scale, 5.0f) : ImMax(4.5f * eff_scale, 3.5f);
                        } else if (tag_name == "badge" || tag_name == "tag") {
                            pad_x = !style.clean_text.empty() ? ImMax(4.5f * eff_scale, 3.5f) : ImMax(3.5f * eff_scale, 3.0f);
                        } else if (tag_name == "kbd" || tag_name == "key" || tag_name == "kdb" || tag_name == "keycap") {
                            pad_x = ImMax(4.5f * eff_scale, 4.0f);
                        } else if (tag_name == "btn") {
                            pad_x = ImMax(ImGui::GetStyle().FramePadding.x, 8.0f * eff_scale);
                        } else if (tag_name == "mono" || tag_name == "code" || tag_name == "backdrop" || tag_name == "bg" || tag_name == "highlight") {
                            pad_x = 3.0f * eff_scale;
                        }
                        const float item_total = icon_w + gap_x + inner_w + pad_x * 2.0f;
                        total_w += is_compact_capsule ? std::round(item_total) : item_total;
                        i = close_pos + close_tag.size();
                        continue;
                    } else {
                        // Check if self-closing: e.g. <pill icon=foo /> or <img ... /> or <icon ... />
                        bool is_self_closing = (tag_close > name_start && text[tag_close - 1] == '/');
                        if (is_self_closing || tag_name == "img" || tag_name == "icon") {
                            flush_seg(cur_font);
                            if (tag_name == "icon") {
                                float icon_h = font_size * 0.90f;
                                float icon_w = icon_h;
#if defined(CONTRIB_HAS_ICONS)
                                size_t p_end_ic = is_self_closing ? (tag_close - 1) : tag_close;
                                std::string ic_params = (name_end < p_end_ic) ? std::string(text + name_end, p_end_ic - name_end) : "";
                                std::istringstream iss_ic(ic_params);
                                std::string tok_ic, ic_name;
                                while (iss_ic >> tok_ic) {
                                    if (tok_ic.find("size=") == 0) {
                                        float csz = (float)atof(tok_ic.substr(5).c_str());
                                        if (csz > 0.0f) icon_h = csz;
                                    } else if (tok_ic.find("name=") == 0 || tok_ic.find("icon=") == 0) {
                                        ic_name = tok_ic.substr(tok_ic.find('=') + 1);
                                    } else if (tok_ic.find("color=") != 0 && tok_ic.find("col=") != 0 && tok_ic != "/") {
                                        if (ic_name.empty()) ic_name = tok_ic;
                                    }
                                }
                                icon_w = icon_h;
                                if (!ic_name.empty()) {
                                    ImVec2 tsz(0.0f, 0.0f);
                                    if (ImGui::ResolveNamedIconTexture(ic_name.c_str(), &tsz) != (ImTextureID)0 &&
                                        tsz.x > 0.0f && tsz.y > 0.0f) {
                                        icon_w = std::round(icon_h * (tsz.x / tsz.y));
                                    }
                                }
#endif
                                total_w += icon_w + 2.0f * scale;
                                i = tag_close + 1;
                                continue;
                            }
                            size_t p_end = is_self_closing ? (tag_close - 1) : tag_close;
                            std::string params = (name_end < p_end) ? std::string(text + name_end, p_end - name_end) : "";
                            if (tag_name == "img") {
                                MarkdownImageCallback* imageCb = (config && config->imageCallback) ? config->imageCallback : GetDefaultMarkdownImageCallback();
                                MarkdownImageData imgData;
                                if (imageCb) {
                                    imgData = imageCb({ "", 0, params.c_str(), (int)params.size(), config ? config->userData : nullptr, true });
                                }
                                if (imgData.isValid) {
                                    float img_w = imgData.size.x;
                                    if (line_avail_w > 1.0f && img_w > line_avail_w) img_w = line_avail_w;
                                    total_w += img_w;
                                } else {
                                    std::string disp = MarkdownDetail::CleanDisplayImageUrl(params.c_str(), (int)params.size());
                                    std::string ph = imgData.isLoading
                                                         ? ("( Loading " + disp + "... )")
                                                         : ("( Image " + disp + " not loaded )");
                                    ImFont* pf = base_font ? base_font : ImGui::GetFont();
                                    total_w += pf->CalcTextSizeA(font_size, FLT_MAX, 0.0f, ph.c_str(), ph.c_str() + ph.size()).x;
                                }
                                i = tag_close + 1;
                                continue;
                            }
                            MarkdownTagStyle style = ParseMarkdownTagStyle("", params);
                            float item_w = 0.0f;
                            if (!style.icon_name.empty()) {
                                ImVec2 isz(0.0f, 0.0f);
#if defined(CONTRIB_HAS_ICONS)
                                ImGui::ResolveNamedIconTexture(style.icon_name.c_str(), &isz);
#else
                                if (Detail::GetNamedTextureResolver()) {
                                    Detail::GetNamedTextureResolver()(style.icon_name.c_str(), &isz);
                                }
#endif
                                if (isz.y > 0.0f) {
                                    float aspect = (isz.x > 0.0f) ? (isz.x / isz.y) : 1.0f;
                                    item_w = font_size * aspect;
                                } else {
                                    item_w = font_size;
                                }
                            }
                            float pad_x = 0.0f;
                            if (tag_name == "pill") {
                                pad_x = ImMax(5.0f * scale, 4.0f);
                            } else if (tag_name == "badge" || tag_name == "tag") {
                                pad_x = ImMax(4.0f * scale, 3.0f);
                            }
                            total_w += item_w + pad_x * 2.0f;
                            i = tag_close + 1;
                            continue;
                        }
                    }
                }
            }

            seg.push_back(c);
            ++i;
        }
        flush_seg(cur_font);
        return (total_w > max_line_w) ? total_w : max_line_w;
    }

    // Pre-measures the total rendered horizontal advance width of an inline Markdown line,
    // accounting for font headers (#, ##, ###), dynamic size tags (<tiny>..<huge>), bold/italic/code spans,
    // and inline or nested capsules (<pill>, <badge>, <kbd>).
    inline float MeasureMarkdownLineWidth(const char* text, size_t len, const MarkdownConfig* config = nullptr) {
        return MeasureMarkdownLineWidthImpl(text, len, config, 1.0f, false, false, 0, nullptr);
    }

    namespace Detail {
        enum class CalloutKind {
            Note = 0,
            Tip,
            Important,
            Warning,
            Caution
        };

        // Reuse canonical nesting-safe underlay helper from ImGui::MarkdownDetail:
        using ImDrawListUnderlayScope = ImGui::MarkdownDetail::ImDrawListUnderlayScope;

        // Standalone procedural glyph fallback when widgets/imgui_icons.h is disabled or absent:
        inline void DrawMinimalCalloutGlyph(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col, CalloutKind kind) {
            if (!dl || size <= 0.0f) return;
            ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
            float r = size * 0.38f;
            float thickness = ImMax(1.2f, size * 0.095f);

            if (kind == CalloutKind::Warning) {
                float h = size * 0.40f;
                ImVec2 a(center.x, center.y - h);
                ImVec2 b(center.x - h * 1.05f, center.y + h * 0.85f);
                ImVec2 c(center.x + h * 1.05f, center.y + h * 0.85f);
                dl->AddTriangle(a, b, c, col, thickness);
                ImGui::MarkdownDetail::StrokeLineCompat(dl, ImVec2(center.x, center.y - h * 0.28f), ImVec2(center.x, center.y + h * 0.24f), col, thickness);
                dl->AddCircleFilled(ImVec2(center.x, center.y + h * 0.54f), ImMax(1.0f, size * 0.065f), col, 8);
                return;
            }

            dl->AddCircle(center, r, col, 16, thickness);
            if (kind == CalloutKind::Note) {
                dl->AddCircleFilled(ImVec2(center.x, center.y - r * 0.42f), thickness * 0.95f, col, 8);
                ImGui::MarkdownDetail::StrokeLineCompat(dl, ImVec2(center.x, center.y - r * 0.10f), ImVec2(center.x, center.y + r * 0.50f), col, thickness * 1.25f);
            } else if (kind == CalloutKind::Tip) {
                float s = size * 0.46f;
                const ImVec2 pts[3] = {
                    ImVec2(center.x - s * 0.38f, center.y + s * 0.04f),
                    ImVec2(center.x - s * 0.06f, center.y + s * 0.36f),
                    ImVec2(center.x + s * 0.42f, center.y - s * 0.32f)
                };
                ImGui::MarkdownDetail::StrokePolylineCompat(dl, pts, 3, col, thickness, 0);
            } else if (kind == CalloutKind::Caution) {
                float x_r = r * 0.46f;
                ImGui::MarkdownDetail::StrokeLineCompat(dl, ImVec2(center.x - x_r, center.y - x_r), ImVec2(center.x + x_r, center.y + x_r), col, thickness);
                ImGui::MarkdownDetail::StrokeLineCompat(dl, ImVec2(center.x + x_r, center.y - x_r), ImVec2(center.x - x_r, center.y + x_r), col, thickness);
            } else {
                // Important: circle with exclamation mark
                ImGui::MarkdownDetail::StrokeLineCompat(dl, ImVec2(center.x, center.y - r * 0.48f), ImVec2(center.x, center.y + r * 0.12f), col, thickness * 1.25f);
                dl->AddCircleFilled(ImVec2(center.x, center.y + r * 0.46f), ImMax(1.0f, size * 0.065f), col, 8);
            }
        }

        inline bool TryMatchCalloutTypeToken(const std::string& raw_tok, CalloutKind& out_kind, std::string& out_canonical_name) {
            std::string t = raw_tok;
            for (char& c : t) c = (char)tolower((unsigned char)c);
            if (t == "note" || t == "info") {
                out_kind = CalloutKind::Note;
                out_canonical_name = "note";
                return true;
            }
            if (t == "tip" || t == "hint") {
                out_kind = CalloutKind::Tip;
                out_canonical_name = "tip";
                return true;
            }
            if (t == "important") {
                out_kind = CalloutKind::Important;
                out_canonical_name = "important";
                return true;
            }
            if (t == "warning" || t == "warn") {
                out_kind = CalloutKind::Warning;
                out_canonical_name = "warning";
                return true;
            }
            if (t == "caution" || t == "danger" || t == "error") {
                out_kind = CalloutKind::Caution;
                out_canonical_name = "caution";
                return true;
            }
            return false;
        }

        inline bool TryParseGfmAlertMarker(const std::string& stripped_line, std::string& out_canonical_type, std::string& out_inline_body) {
            size_t pos = 0;
            int lead_cols = 0;
            while (pos < stripped_line.size() && (stripped_line[pos] == ' ' || stripped_line[pos] == '\t')) {
                lead_cols += (stripped_line[pos] == '\t') ? 4 : 1;
                if (lead_cols > 3) return false;
                ++pos;
            }
            if (pos + 4 > stripped_line.size() || stripped_line[pos] != '[' || stripped_line[pos + 1] != '!') {
                return false;
            }
            size_t close_b = stripped_line.find(']', pos + 2);
            if (close_b == std::string::npos || close_b == pos + 2) {
                return false;
            }
            std::string raw_type = stripped_line.substr(pos + 2, close_b - (pos + 2));
            while (!raw_type.empty() && (raw_type.front() == ' ' || raw_type.front() == '\t')) raw_type.erase(0, 1);
            while (!raw_type.empty() && (raw_type.back() == ' ' || raw_type.back() == '\t')) raw_type.pop_back();
            for (char& c : raw_type) c = (char)tolower((unsigned char)c);

            // Strictly match the five GFM callout types (+ [!INFO] alias) so arbitrary '[!...]' text stays quoted prose
            if (raw_type != "note" && raw_type != "info" && raw_type != "tip" &&
                raw_type != "important" && raw_type != "warning" && raw_type != "caution") {
                return false;
            }
            out_canonical_type = (raw_type == "info") ? "note" : raw_type;

            size_t rem = close_b + 1;
            while (rem < stripped_line.size() && (stripped_line[rem] == ' ' || stripped_line[rem] == '\t')) {
                ++rem;
            }
            out_inline_body = (rem < stripped_line.size()) ? stripped_line.substr(rem) : std::string();
            while (!out_inline_body.empty() && (out_inline_body.back() == ' ' || out_inline_body.back() == '\t')) {
                out_inline_body.pop_back();
            }
            return true;
        }

        inline void ParseCalloutTagParams(const std::string& param, CalloutKind& out_kind, bool& out_has_custom_title, std::string& out_custom_title) {
            out_kind = CalloutKind::Note;
            out_has_custom_title = false;
            out_custom_title.clear();

            size_t i = 0;
            size_t n = param.size();
            while (i < n) {
                while (i < n && (param[i] == ' ' || param[i] == '\t' || param[i] == ',' || param[i] == ';')) ++i;
                if (i >= n) break;

                size_t k_start = i;
                while (i < n && param[i] != ' ' && param[i] != '\t' && param[i] != '=' && param[i] != ',' && param[i] != ';') ++i;
                std::string key = param.substr(k_start, i - k_start);
                std::string key_lower = key;
                for (char& c : key_lower) c = (char)tolower((unsigned char)c);

                if (i < n && param[i] == '=') {
                    ++i; // skip '='
                    while (i < n && (param[i] == ' ' || param[i] == '\t')) ++i;
                    std::string val;
                    if (i < n && (param[i] == '"' || param[i] == '\'')) {
                        char q = param[i++];
                        size_t v_start = i;
                        while (i < n && param[i] != q) ++i;
                        val = param.substr(v_start, i - v_start);
                        if (i < n && param[i] == q) ++i;
                    } else {
                        size_t v_start = i;
                        while (i < n && param[i] != ' ' && param[i] != '\t' && param[i] != ',' && param[i] != ';') ++i;
                        val = param.substr(v_start, i - v_start);
                    }

                    if (key_lower == "type" || key_lower == "kind" || key_lower == "variant") {
                        std::string dummy;
                        TryMatchCalloutTypeToken(val, out_kind, dummy);
                    } else if (key_lower == "title" || key_lower == "header" || key_lower == "label") {
                        out_has_custom_title = true;
                        out_custom_title = val;
                    }
                } else {
                    // Bare token: e.g. <callout warning> or <callout="tip"> (where outer '=' was stripped by Markdown::Render)
                    std::string stripped_key = key;
                    if (stripped_key.size() >= 2 &&
                        ((stripped_key.front() == '"' && stripped_key.back() == '"') ||
                         (stripped_key.front() == '\'' && stripped_key.back() == '\''))) {
                        stripped_key = stripped_key.substr(1, stripped_key.size() - 2);
                    }
                    std::string dummy;
                    TryMatchCalloutTypeToken(stripped_key, out_kind, dummy);
                }
            }
        }
    } // namespace Detail

    // Fence-aware and indented-code-aware preprocessor converting standard Markdown blockquotes
    // ('> ...', bare '>', tight '>text', and nested '> > ...') and GitHub-Flavored Markdown
    // callout blocks ('> [!NOTE]', '[!INFO]', '[!TIP]', '[!IMPORTANT]', '[!WARNING]', '[!CAUTION]',
    // with either multi-line or same-line inline bodies) into <blockquote> / <callout> blocks.
    // Peels exactly one '>' level per MarkdownExt pass so nested quotes & callouts compose cleanly.
    inline bool PreprocessMarkdownBlockquotesAndAlerts(const char* text, size_t len, std::string& out, const MarkdownConfig* config = nullptr) {
        if (!text || len == 0 || memchr(text, '>', len) == nullptr) {
            return false;
        }

        const bool gt_is_emphasis = (config && config->emphasisChars && std::strchr(config->emphasisChars, '>') != nullptr);

        out.reserve(len + 128);
        bool any_replaced = false;
        bool in_fence = false;
        char fence_char = '\0';
        int fence_len = 0;

        bool in_raw_container = false;
        std::string raw_container_tag;
        int raw_container_depth = 0;

        bool prev_blank_or_doc_start = true;
        bool in_indented_code_block = false;

        bool in_quote = false;
        bool quote_is_callout = false;
        std::string callout_type = "note";
        std::vector<std::string> quote_lines;
        bool quote_in_fence = false;
        char quote_fence_char = '\0';
        int quote_fence_len = 0;

        auto flushQuoteOrCallout = [&]() {
            if (!in_quote) return;
            if (quote_is_callout) {
                out.append("<callout type=");
                out.append(callout_type);
                out.append(">\n");
                for (const std::string& ql : quote_lines) {
                    out.append(ql);
                    out.push_back('\n');
                }
                out.append("</callout>\n");
            } else {
                out.append("<blockquote>\n");
                for (const std::string& ql : quote_lines) {
                    out.append(ql);
                    out.push_back('\n');
                }
                out.append("</blockquote>\n");
            }
            in_quote = false;
            quote_is_callout = false;
            callout_type = "note";
            quote_lines.clear();
            quote_in_fence = false;
            quote_fence_char = '\0';
            quote_fence_len = 0;
        };

        auto matchRawContainerName = [](const char* p, size_t rem_len, std::string& out_name) -> bool {
            static const char* const kNames[] = { "blockquote", "callout", "alert", "notice" };
            for (int idx = 0; idx < 4; ++idx) {
                const char* nm = kNames[idx];
                size_t nl = std::strlen(nm);
                if (rem_len > nl && TableDetail::StrCaseEqualN(p, nm, nl)) {
                    char after = p[nl];
                    if (after == '>' || after == ' ' || after == '\t' || after == '=' || after == ':' || after == '/') {
                        out_name = nm;
                        return true;
                    }
                }
            }
            return false;
        };

        auto scanRawContainerLine = [&matchRawContainerName](const char* lptr, size_t start_k, size_t line_len,
                                                             const std::string& tag_name, int& io_depth) {
            const std::string close_pat = "</" + tag_name + ">";
            int inline_backticks = 0;
            size_t k = start_k;
            while (k < line_len) {
                if (lptr[k] == '`') {
                    int bc = 0;
                    while (k + (size_t)bc < line_len && lptr[k + (size_t)bc] == '`') ++bc;
                    if (inline_backticks == 0) {
                        // CommonMark: only enter an inline code span if a matching run of 'bc' backticks closes on this line
                        size_t probe = k + (size_t)bc;
                        bool has_closing_run = false;
                        while (probe < line_len) {
                            if (lptr[probe] == '`') {
                                int pbc = 0;
                                while (probe + (size_t)pbc < line_len && lptr[probe + (size_t)pbc] == '`') ++pbc;
                                if (pbc == bc) {
                                    has_closing_run = true;
                                    break;
                                }
                                probe += (size_t)pbc;
                            } else {
                                ++probe;
                            }
                        }
                        if (has_closing_run) {
                            inline_backticks = bc;
                        }
                    } else if (bc == inline_backticks) {
                        inline_backticks = 0;
                    }
                    k += (size_t)bc;
                    continue;
                }

                if (inline_backticks > 0) {
                    ++k;
                    continue;
                }

                if (lptr[k] == '<') {
                    if (k + close_pat.size() <= line_len &&
                        TableDetail::StrCaseEqualN(lptr + k, close_pat.c_str(), close_pat.size())) {
                        --io_depth;
                        if (io_depth <= 0) {
                            io_depth = 0;
                            return;
                        }
                        k += close_pat.size();
                        continue;
                    }

                    std::string nested_nm;
                    if (matchRawContainerName(lptr + k + 1, line_len - (k + 1), nested_nm) && nested_nm == tag_name) {
                        size_t nk = k + 1 + nested_nm.size();
                        size_t nested_gt = std::string::npos;
                        while (nk < line_len) {
                            if (lptr[nk] == '>') { nested_gt = nk; break; }
                            if (lptr[nk] == '<') break;
                            ++nk;
                        }
                        if (nested_gt != std::string::npos) {
                            size_t ns = nested_gt;
                            while (ns > k + 1 && (lptr[ns - 1] == ' ' || lptr[ns - 1] == '\t')) --ns;
                            if (lptr[ns - 1] != '/') {
                                ++io_depth;
                            }
                            k = nested_gt + 1;
                            continue;
                        }
                    }
                }
                ++k;
            }
        };

        size_t i = 0;
        while (i < len) {
            size_t line_start = i;
            while (i < len && text[i] != '\n' && text[i] != '\r') ++i;
            size_t line_end = i;
            if (i < len && text[i] == '\r') ++i;
            if (i < len && text[i] == '\n') ++i;
            size_t next_line = i;

            const char* lptr = text + line_start;
            size_t line_len = line_end - line_start;

            size_t lead_idx = 0;
            int lead_cols = 0;
            while (lead_idx < line_len && (lptr[lead_idx] == ' ' || lptr[lead_idx] == '\t')) {
                lead_cols += (lptr[lead_idx] == '\t') ? 4 : 1;
                ++lead_idx;
            }
            bool is_blank_line = (lead_idx >= line_len);

            // 1. Track fenced code blocks (``` or ~~~ with 0..3 leading spaces), even inside
            //    explicit raw <blockquote/callout/alert/notice> containers so literal closing
            //    tags or '>' lines inside code fences never close the container or turn into quotes:
            if (!in_indented_code_block && lead_cols <= 3 && lead_idx < line_len &&
                (lptr[lead_idx] == '`' || lptr[lead_idx] == '~')) {
                char fc = lptr[lead_idx];
                int fl = 0;
                while (lead_idx + (size_t)fl < line_len && lptr[lead_idx + (size_t)fl] == fc) ++fl;
                if (fl >= 3) {
                    if (!in_fence) {
                        if (!in_raw_container) {
                            flushQuoteOrCallout();
                        }
                        in_fence = true;
                        fence_char = fc;
                        fence_len = fl;
                    } else if (fc == fence_char && fl >= fence_len) {
                        in_fence = false;
                        fence_char = '\0';
                        fence_len = 0;
                    }
                    out.append(lptr, next_line - line_start);
                    prev_blank_or_doc_start = false;
                    continue;
                }
            }

            if (in_fence) {
                out.append(lptr, next_line - line_start);
                continue;
            }

            // 2. Track explicit raw <blockquote/callout/alert/notice> blocks (skipping inline
            //    backtick spans) so their inner '>' lines are handled on the tag's own recursive
            //    MarkdownExt pass rather than prematurely split:
            if (in_raw_container) {
                scanRawContainerLine(lptr, 0, line_len, raw_container_tag, raw_container_depth);
                if (raw_container_depth <= 0) {
                    in_raw_container = false;
                    raw_container_depth = 0;
                }
                out.append(lptr, next_line - line_start);
                prev_blank_or_doc_start = false;
                continue;
            }

            // 3. Track CommonMark 4-space indented code blocks outside blockquotes:
            if (!in_quote) {
                if (in_indented_code_block) {
                    if (is_blank_line || lead_cols >= 4) {
                        out.append(lptr, next_line - line_start);
                        continue;
                    }
                    in_indented_code_block = false;
                } else if (prev_blank_or_doc_start && !is_blank_line && lead_cols >= 4) {
                    in_indented_code_block = true;
                    out.append(lptr, next_line - line_start);
                    prev_blank_or_doc_start = false;
                    continue;
                }
            }

            // 4. Detect start of raw explicit <blockquote/callout/alert/notice> container on this line:
            if (lead_cols <= 3 && lead_idx < line_len && lptr[lead_idx] == '<') {
                std::string matched_tag;
                if (matchRawContainerName(lptr + lead_idx + 1, line_len - (lead_idx + 1), matched_tag)) {
                    flushQuoteOrCallout();
                    size_t nk = lead_idx + 1 + matched_tag.size();
                    size_t open_gt = std::string::npos;
                    while (nk < line_len) {
                        if (lptr[nk] == '>') { open_gt = nk; break; }
                        if (lptr[nk] == '<') break;
                        ++nk;
                    }
                    if (open_gt != std::string::npos) {
                        size_t ns = open_gt;
                        while (ns > lead_idx + 1 && (lptr[ns - 1] == ' ' || lptr[ns - 1] == '\t')) --ns;
                        if (lptr[ns - 1] != '/') {
                            int depth = 1;
                            scanRawContainerLine(lptr, open_gt + 1, line_len, matched_tag, depth);
                            if (depth > 0) {
                                in_raw_container = true;
                                raw_container_tag = matched_tag;
                                raw_container_depth = depth;
                            }
                        }
                    }
                    out.append(lptr, next_line - line_start);
                    prev_blank_or_doc_start = false;
                    continue;
                }
            }

            // 5. Blockquote / GFM Alert line ('>' with 0..3 leading spaces):
            //    When host config registers '>' in emphasisChars (e.g. ">>Important:>>"),
            //    require '>' to be followed by EOL, ' ', or '\t' so tight ">>text" / ">text"
            //    remains inline emphasis while "> text", bare ">", and "> [!NOTE]" still work.
            if (lead_cols <= 3 && lead_idx < line_len && lptr[lead_idx] == '>' &&
                (!gt_is_emphasis || lead_idx + 1 >= line_len || lptr[lead_idx + 1] == ' ' || lptr[lead_idx + 1] == '\t')) {
                size_t content_p = lead_idx + 1;
                if (content_p < line_len && (lptr[content_p] == ' ' || lptr[content_p] == '\t')) {
                    ++content_p;
                }
                std::string stripped(lptr + content_p, line_len - content_p);

                bool is_quote_fence_line = false;
                {
                    size_t q_lead_cols = 0;
                    size_t q_lead_idx = 0;
                    while (q_lead_idx < stripped.size() && (stripped[q_lead_idx] == ' ' || stripped[q_lead_idx] == '\t')) {
                        q_lead_cols += (stripped[q_lead_idx] == '\t') ? 4u : 1u;
                        ++q_lead_idx;
                    }
                    if (q_lead_cols <= 3 && q_lead_idx < stripped.size() && (stripped[q_lead_idx] == '`' || stripped[q_lead_idx] == '~')) {
                        char qfc = stripped[q_lead_idx];
                        int qfl = 0;
                        while (q_lead_idx + (size_t)qfl < stripped.size() && stripped[q_lead_idx + (size_t)qfl] == qfc) ++qfl;
                        if (qfl >= 3) {
                            if (!quote_in_fence) {
                                bool valid_open = true;
                                if (qfc == '`') {
                                    for (size_t qk = q_lead_idx + (size_t)qfl; qk < stripped.size(); ++qk) {
                                        if (stripped[qk] == '`') { valid_open = false; break; }
                                    }
                                }
                                if (valid_open) {
                                    quote_in_fence = true;
                                    quote_fence_char = qfc;
                                    quote_fence_len = qfl;
                                    is_quote_fence_line = true;
                                }
                            } else if (qfc == quote_fence_char && qfl >= quote_fence_len) {
                                size_t q_trail = q_lead_idx + (size_t)qfl;
                                while (q_trail < stripped.size() && (stripped[q_trail] == ' ' || stripped[q_trail] == '\t')) ++q_trail;
                                if (q_trail == stripped.size()) {
                                    quote_in_fence = false;
                                    quote_fence_char = '\0';
                                    quote_fence_len = 0;
                                    is_quote_fence_line = true;
                                }
                            }
                        }
                    }
                }

                std::string detected_alert_type;
                std::string inline_alert_body;
                if (!quote_in_fence && !is_quote_fence_line &&
                    Detail::TryParseGfmAlertMarker(stripped, detected_alert_type, inline_alert_body)) {
                    flushQuoteOrCallout();
                    in_quote = true;
                    quote_is_callout = true;
                    callout_type = detected_alert_type;
                    if (!inline_alert_body.empty()) {
                        quote_lines.push_back(inline_alert_body);
                    }
                } else {
                    if (!in_quote) {
                        in_quote = true;
                        quote_is_callout = false;
                    }
                    quote_lines.push_back(stripped);
                }
                any_replaced = true;
                prev_blank_or_doc_start = false;
                continue;
            }

            // Non-quote line ends any open quote/callout block:
            if (in_quote) {
                flushQuoteOrCallout();
            }
            out.append(lptr, next_line - line_start);
            prev_blank_or_doc_start = is_blank_line;
        }

        if (in_quote) {
            flushQuoteOrCallout();
        }
        return any_replaced;
    }

    // Pre-processes Markdown text to convert block-level centering markers (-> text <- or =text=)
    // into canonical <center>text</center> tags outside of fenced code blocks.
    inline bool PreprocessMarkdownCenteredBlocks(const char* text, size_t len, std::string& out) {
        if (!text || len == 0) return false;
        bool has_candidates = false;
        for (size_t i = 0; i + 1 < len; ++i) {
            if ((text[i] == '-' && text[i + 1] == '>') || (text[i] == '=' && (i == 0 || text[i-1] == '\n' || text[i-1] == '\r'))) {
                has_candidates = true;
                break;
            }
        }
        if (!has_candidates) {
            return false;
        }

        out.reserve(len + 64);
        bool any_replaced = false;
        bool in_fence = false;
        char fence_char = '\0';
        size_t fence_len = 0;

        size_t i = 0;
        while (i < len) {
            size_t line_start = i;
            while (i < len && text[i] != '\n' && text[i] != '\r') {
                ++i;
            }
            size_t line_end = i;
            if (i < len && text[i] == '\r') ++i;
            if (i < len && text[i] == '\n') ++i;
            size_t next_line = i;

            size_t line_len = line_end - line_start;
            const char* lptr = text + line_start;

            size_t lead = 0;
            while (lead < line_len && (lptr[lead] == ' ' || lptr[lead] == '\t')) ++lead;

            if (lead < line_len && (lptr[lead] == '`' || lptr[lead] == '~')) {
                char fc = lptr[lead];
                size_t fl = 0;
                while (lead + fl < line_len && lptr[lead + fl] == fc) ++fl;
                if (fl >= 3) {
                    if (!in_fence) {
                        in_fence = true;
                        fence_char = fc;
                        fence_len = fl;
                    } else if (fc == fence_char && fl >= fence_len) {
                        in_fence = false;
                        fence_char = '\0';
                        fence_len = 0;
                    }
                }
            }

            if (!in_fence && line_len >= 5) {
                size_t start_idx = lead;
                // 1. Check for "-> " ... " <-"
                if (start_idx + 2 < line_len && lptr[start_idx] == '-' && lptr[start_idx + 1] == '>' &&
                    (lptr[start_idx + 2] == ' ' || lptr[start_idx + 2] == '\t')) {
                    size_t trail = line_len;
                    while (trail > start_idx + 3 && (lptr[trail - 1] == ' ' || lptr[trail - 1] == '\t')) {
                        --trail;
                    }
                    if (trail >= start_idx + 5 && lptr[trail - 2] == '<' && lptr[trail - 1] == '-' &&
                        (lptr[trail - 3] == ' ' || lptr[trail - 3] == '\t')) {
                        size_t content_start = start_idx + 3;
                        while (content_start < trail - 2 && (lptr[content_start] == ' ' || lptr[content_start] == '\t')) {
                            ++content_start;
                        }
                        size_t content_end = trail - 2;
                        while (content_end > content_start && (lptr[content_end - 1] == ' ' || lptr[content_end - 1] == '\t')) {
                            --content_end;
                        }
                        if (content_end > content_start) {
                            out.append(lptr, lead);
                            out.append("<center>");
                            out.append(lptr + content_start, content_end - content_start);
                            out.append("</center>\n");
                            any_replaced = true;
                            continue;
                        }
                    }
                }
                // 2. Check for "= " ... " =" or "=Text="
                else if (start_idx + 1 < line_len && lptr[start_idx] == '=') {
                    size_t trail = line_len;
                    while (trail > start_idx + 1 && (lptr[trail - 1] == ' ' || lptr[trail - 1] == '\t')) {
                        --trail;
                    }
                    if (trail >= start_idx + 3 && lptr[trail - 1] == '=') {
                        bool all_equals = true;
                        for (size_t k = start_idx; k < trail; ++k) {
                            if (lptr[k] != '=') { all_equals = false; break; }
                        }
                        if (!all_equals) {
                            size_t content_start = start_idx + 1;
                            while (content_start < trail - 1 && (lptr[content_start] == ' ' || lptr[content_start] == '\t')) {
                                ++content_start;
                            }
                            size_t content_end = trail - 1;
                            while (content_end > content_start && (lptr[content_end - 1] == ' ' || lptr[content_end - 1] == '\t')) {
                                --content_end;
                            }
                            if (content_end > content_start) {
                                out.append(lptr, lead);
                                out.append("<center>");
                                out.append(lptr + content_start, content_end - content_start);
                                out.append("</center>\n");
                                any_replaced = true;
                                continue;
                            }
                        }
                    }
                }
            }

            out.append(lptr, next_line - line_start);
        }

        return any_replaced;
    }

    // Forward declarations
    inline void ResolveMarkdownConfigFonts(MarkdownConfig& cfg);
    inline bool PreprocessMarkdownExt(const char* src, size_t len, const MarkdownConfig& cfg, std::string& out);
    inline void RenderPreprocessedMarkdownExt(const char* text, size_t len, const MarkdownConfig* config_override = nullptr, bool create_float_scope = true);
    inline void MarkdownExt(const char* markdown_text, size_t markdown_len, const MarkdownConfig* config_override = nullptr, bool create_float_scope = true);
    inline void MarkdownExt(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr, bool create_float_scope = true);
    inline void RenderInlineTaggedText(const std::string& text, const MarkdownConfig* config);

    inline std::unordered_map<std::string, CustomTagCallback>& GetCustomMarkdownTags() {
        static std::unordered_map<std::string, CustomTagCallback> s_CustomTags;
        static bool s_InitializedDefaults = false;
        if (!s_InitializedDefaults) {
            s_InitializedDefaults = true;
#ifndef IMGUI_DISABLE_MARKDOWN_DEFAULT_TAGS
            // Shared multi-line block helpers for wrapper tags (<color>/<col>/<style>,
            // <bg>/<backdrop>/<highlight>, and <tiny>/<small>/<regular>/<big>/<large>/<huge>):
            auto trimSingleOuterNewlines = [](const std::string& s) -> std::string {
                size_t start = 0;
                size_t end   = s.size();
                if (start < end && s[start] == '\r') {
                    ++start;
                    if (start < end && s[start] == '\n') ++start;
                } else if (start < end && s[start] == '\n') {
                    ++start;
                }
                size_t scan_end = end;
                while (scan_end > start && (s[scan_end - 1] == ' ' || s[scan_end - 1] == '\t')) --scan_end;
                if (scan_end > start && s[scan_end - 1] == '\n') {
                    --scan_end;
                    if (scan_end > start && s[scan_end - 1] == '\r') --scan_end;
                    end = scan_end;
                } else if (scan_end > start && s[scan_end - 1] == '\r') {
                    --scan_end;
                    end = scan_end;
                }
                return (end > start) ? s.substr(start, end - start) : std::string();
            };

            auto compositeOverWindowBg = [](const ImVec4& bg_col) -> ImVec4 {
                const ImVec4 cur_win_bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                return ImVec4(
                    bg_col.x * bg_col.w + cur_win_bg.x * (1.0f - bg_col.w),
                    bg_col.y * bg_col.w + cur_win_bg.y * (1.0f - bg_col.w),
                    bg_col.z * bg_col.w + cur_win_bg.z * (1.0f - bg_col.w),
                    1.0f);
            };

            auto renderUnderlayBackdropBlock = [trimSingleOuterNewlines, compositeOverWindowBg](
                                                   const std::string& raw_body,
                                                   const MarkdownConfig* active_cfg,
                                                   const ImVec4& bg_col,
                                                   bool has_explicit_fg,
                                                   const ImVec4& explicit_fg,
                                                   ImFont* scoped_font) {
                ImGuiWindow* win = ImGui::GetCurrentWindow();
                if (!win) return;

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                if (win->DC.IsSameLine) {
                    ImGui::NewLine();
                }
#endif
                MarkdownConfig inner_cfg = active_cfg ? *active_cfg : MarkdownConfig{};
                if (scoped_font) {
                    inner_cfg.regularFont = scoped_font;
                }

                float scale = ImGui::GetVisualScale();
                if (scale <= 0.0f) scale = 1.0f;

                const ImVec4 eff_bg = compositeOverWindowBg(bg_col);
                const float eff_lum = eff_bg.x * 0.299f + eff_bg.y * 0.587f + eff_bg.z * 0.114f;

                ImVec4 eff_fg = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool push_fg = false;
                if (has_explicit_fg) {
                    eff_fg = explicit_fg;
                    push_fg = true;
                } else if (eff_lum > 0.60f) {
                    eff_fg = ImVec4(0.10f, 0.12f, 0.15f, 1.0f);
                    push_fg = true;
                } else if (eff_lum < 0.35f) {
                    eff_fg = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    push_fg = true;
                }

                auto lerpCol = [](const ImVec4& a, const ImVec4& b, float t, float alpha) -> ImVec4 {
                    auto clamp01 = [](float v) { return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v); };
                    return ImVec4(
                        clamp01(a.x + (b.x - a.x) * t),
                        clamp01(a.y + (b.y - a.y) * t),
                        clamp01(a.z + (b.z - a.z) * t),
                        alpha);
                };

                const ImU32 border_u32 = (eff_lum > 0.55f)
                    ? ImGui::GetColorU32(ImVec4(eff_bg.x * 0.72f, eff_bg.y * 0.72f, eff_bg.z * 0.70f, 0.65f))
                    : ImGui::GetColorU32(lerpCol(eff_bg, eff_fg, 0.24f, 0.48f));

                const float pad_x    = std::round(10.0f * scale);
                const float pad_y    = std::round(7.0f * scale);
                const float inset_x  = std::round(1.0f * scale);
                const float rounding = std::round(5.0f * scale);

                float raw_avail_w = (active_cfg && active_cfg->wrapWidth > 0.0f)
                                        ? active_cfg->wrapWidth
                                        : MarkdownDetail::ResolveFullLineAvailWidth(active_cfg);
                {
                    MarkdownDetail::FloatLayoutScope* fl_scope = MarkdownDetail::GetActiveFloatScope();
                    const float cur_y = ImGui::GetCursorScreenPos().y;
                    if (fl_scope && !fl_scope->boxes.empty() && fl_scope->deepestMaxY > cur_y + 0.5f) {
                        const float remaining_span = ImMax(ImGui::GetTextLineHeight() * 2.0f, fl_scope->deepestMaxY - cur_y);
                        float fl_left = 0.0f, fl_right = 0.0f;
                        if (MarkdownDetail::QueryFloatBandAtY(cur_y, remaining_span, fl_left, fl_right)) {
                            if ((raw_avail_w - fl_left - fl_right) < 220.0f * scale) {
                                MarkdownDetail::ClearActiveFloats();
                            } else {
                                fl_scope->justPlacedFloat = false;
                                const float natural_start_x = MarkdownDetail::GetWindowNaturalLineStartX(win);
                                const float semantic_indent = ImMax(0.0f, natural_start_x - fl_scope->containerLeftX);
                                const float target_start_x = fl_scope->containerLeftX + fl_left + semantic_indent;
                                if (ImGui::GetCursorScreenPos().x < target_start_x - 0.5f) {
                                    ImGui::SetCursorScreenPos(ImVec2(target_start_x, cur_y));
                                }
                                raw_avail_w -= (fl_left + fl_right);
                            }
                        }
                    }
                }
                const bool shrink_to_content = (active_cfg && active_cfg->wrapWidth < 0.0f && ImGui::GetContentRegionAvail().x > 16384.0f);
                const float outer_w = ImMax(60.0f * scale, raw_avail_w - inset_x * 2.0f);
                const float inner_avail_w = ImMax(40.0f * scale, outer_w - pad_x * 2.0f);
                inner_cfg.wrapWidth = shrink_to_content ? -1.0f : inner_avail_w;

                const std::string clean_body = trimSingleOuterNewlines(raw_body);

                ImGui::BeginGroup();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                Detail::ImDrawListUnderlayScope underlay(dl);

                ImVec2 box_start = ImGui::GetCursorScreenPos();
                box_start.x += inset_x;

                ImGui::SetCursorScreenPos(ImVec2(box_start.x + pad_x, box_start.y + pad_y));
                ImGui::BeginGroup();

                int pushed_cols = 0;
                ImGui::PushStyleColor(ImGuiCol_WindowBg, eff_bg); ++pushed_cols;
                if (push_fg) {
                    ImGui::PushStyleColor(ImGuiCol_Text, eff_fg); ++pushed_cols;
                }
                ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImVec4(eff_fg.x, eff_fg.y, eff_fg.z, eff_fg.w * 0.62f)); ++pushed_cols;
                ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(eff_fg.x, eff_fg.y, eff_fg.z, eff_fg.w * 0.45f)); ++pushed_cols;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18000)
                ImGui::PushStyleColor(ImGuiCol_TableHeaderBg,     lerpCol(eff_bg, eff_fg, 0.14f, 1.0f)); ++pushed_cols;
                ImGui::PushStyleColor(ImGuiCol_TableRowBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f)); ++pushed_cols;
                ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt,     ImVec4(eff_fg.x, eff_fg.y, eff_fg.z, 0.05f)); ++pushed_cols;
                ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, ImVec4(eff_fg.x, eff_fg.y, eff_fg.z, 0.38f)); ++pushed_cols;
                ImGui::PushStyleColor(ImGuiCol_TableBorderLight,  ImVec4(eff_fg.x, eff_fg.y, eff_fg.z, 0.20f)); ++pushed_cols;
#endif

                if (!clean_body.empty()) {
                    MarkdownExt(clean_body.c_str(), clean_body.size(), &inner_cfg, false);
                } else {
                    ImGui::Dummy(ImVec2(1.0f, ImMax(8.0f, ImGui::GetTextLineHeight() * 0.6f)));
                }

                ImGui::PopStyleColor(pushed_cols);
                ImGui::EndGroup();
                ImVec2 inner_max = ImGui::GetItemRectMax();

                const float content_w = (inner_max.x - box_start.x) + pad_x;
                const float final_w = shrink_to_content ? ImMax(content_w, 60.0f * scale) : outer_w;
                const ImVec2 box_min = box_start;
                const ImVec2 box_max(box_start.x + final_w, inner_max.y + pad_y);

                ImGui::SetCursorScreenPos(ImVec2(box_start.x - inset_x, inner_max.y));
                ImGui::Dummy(ImVec2(final_w + inset_x, pad_y));

                underlay.BeginBackground();
                dl->AddRectFilled(box_min, box_max, ImGui::GetColorU32(bg_col), rounding);
                ImGui::MarkdownDetail::AddRectCompat(dl, box_min, box_max, border_u32, rounding, 0, ImMax(1.0f, std::round(1.0f * scale)));
                underlay.EndUnderlay();

                ImGui::EndGroup();
            };

            // Built-in Tag 1: <color=...>, <col=...>, <style=...>
            auto colorHandler = [trimSingleOuterNewlines, compositeOverWindowBg, renderUnderlayBackdropBlock](const std::string& inner_text, const std::string& param) {
                const bool is_multiline = (inner_text.find('\n') != std::string::npos);
                auto style = ParseMarkdownTagStyle(inner_text, param, false, !is_multiline);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);

                bool has_bg = false;
                ImVec4 bg_col(0.0f, 0.0f, 0.0f, 1.0f);
                if (!style.bg_color.empty() && ParseMarkdownColor(style.bg_color, bg_col)) {
                    has_bg = true;
                }

                ImVec4 col(1.0f, 1.0f, 1.0f, 1.0f);
                bool has_col = false;
                if (!style.fg_color.empty()) {
                    has_col = ParseMarkdownColor(style.fg_color, col);
                } else if (!has_bg && !style.color_param.empty()) {
                    has_col = ParseMarkdownColor(style.color_param, col);
                }

                if (is_multiline) {
                    ImFont* scoped_font = (style.is_bold || style.is_italic || style.is_mono) ? ImGui::GetFont() : nullptr;
                    if (has_bg) {
                        renderUnderlayBackdropBlock(style.clean_text, config, bg_col, has_col, col, scoped_font);
                    } else {
                        ImGuiWindow* win = ImGui::GetCurrentWindow();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        if (win && win->DC.IsSameLine) {
                            ImGui::NewLine();
                        }
#else
                        (void)win;
#endif
                        MarkdownConfig inner_cfg = config ? *config : MarkdownConfig{};
                        if (scoped_font) {
                            inner_cfg.regularFont = scoped_font;
                        }
                        if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                        const std::string trimmed = trimSingleOuterNewlines(style.clean_text);
                        if (!trimmed.empty()) {
                            MarkdownExt(trimmed.c_str(), trimmed.size(), &inner_cfg, false);
                        }
                        if (has_col) ImGui::PopStyleColor();
                    }
                    PopMarkdownTagFont(config, style);
                    return;
                }

                ImVec2 text_size = ImGui::CalcTextSize(style.clean_text.c_str());
                const float rendered_w = MeasureMarkdownLineWidth(style.clean_text.c_str(), style.clean_text.length(), config);
                const float font_size = ImGui::GetFontSize();
                const float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
                const float pad_x = has_bg ? (3.0f * scale) : 0.0f;

                const float req_w = (std::max)(text_size.x, rendered_w) + (has_bg ? pad_x * 2.0f : 0.0f);
                EnsureTagFitsOnLine(req_w);

                if (has_bg) {
                    const ImVec2 text_pos = ImGui::GetCursorScreenPos();
                    const float pad_y = 1.0f * scale;
                    const float rounding = 3.0f * scale;
                    const ImU32 u_bg = ImGui::GetColorU32(bg_col);
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    dl->AddRectFilled(
                        ImVec2(text_pos.x - pad_x, text_pos.y - pad_y),
                        ImVec2(text_pos.x + rendered_w + pad_x, text_pos.y + font_size + pad_y),
                        u_bg, rounding);
                    if (!has_col) {
                        const ImVec4 eff_bg = compositeOverWindowBg(bg_col);
                        const float eff_lum = eff_bg.x * 0.299f + eff_bg.y * 0.587f + eff_bg.z * 0.114f;
                        if (eff_lum > 0.60f) {
                            col = ImVec4(0.10f, 0.12f, 0.15f, 1.0f);
                            has_col = true;
                        } else if (eff_lum < 0.35f) {
                            col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                            has_col = true;
                        }
                    }
                    ImGui::PushStyleColor(ImGuiCol_WindowBg, compositeOverWindowBg(bg_col));
                }
                if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);

                MarkdownDetail::ScopedTextDecorations decorations(ImGui::GetColorU32(has_col ? col : ImGui::GetStyle().Colors[ImGuiCol_Text]), style.is_underline, style.is_strike);
                bool no_wrap = (config && config->wrapWidth < 0.0f);
                float avail_w = (config && config->wrapWidth > 0.0f) ? config->wrapWidth : ImGui::GetContentRegionAvail().x;
                if (no_wrap || text_size.x <= avail_w) {
                    RenderInlineTaggedText(style.clean_text, config);
                } else {
                    float wrap_pos = (config && config->wrapWidth > 0.0f) ? (ImGui::GetCursorPos().x + config->wrapWidth) : 0.0f;
                    ImGui::PushTextWrapPos(wrap_pos);
                    RenderInlineTaggedText(style.clean_text, config);
                    ImGui::PopTextWrapPos();
                }

                if (has_col) ImGui::PopStyleColor();
                if (has_bg) ImGui::PopStyleColor();

                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["color"] = colorHandler;
            s_CustomTags["col"]   = colorHandler;
            s_CustomTags["style"] = colorHandler;

            // Built-in Tag 2: <backdrop=...>, <bg=...>, <highlight=...>
            // Single-line: inline rounded pill with composited WindowBg inheritance + auto-contrast.
            // Multi-line: nesting-safe Underlay block card supporting nested tables, lists, headings, and keycaps.
            auto backdropHandler = [compositeOverWindowBg, renderUnderlayBackdropBlock](const std::string& inner_text, const std::string& param) {
                const bool is_multiline = (inner_text.find('\n') != std::string::npos);
                auto style = ParseMarkdownTagStyle(inner_text, param, true, !is_multiline);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);

                ImVec4 bg_col(1.0f, 0.90f, 0.20f, 0.65f); // default soft yellow highlight
                std::string bg_str = !style.bg_color.empty() ? style.bg_color : style.color_param;
                ParseMarkdownColor(bg_str, bg_col);

                ImVec4 fg_col(1.0f, 1.0f, 1.0f, 1.0f);
                const bool has_explicit_fg = !style.fg_color.empty() && ParseMarkdownColor(style.fg_color, fg_col);

                if (is_multiline) {
                    ImFont* scoped_font = (style.is_bold || style.is_italic || style.is_mono) ? ImGui::GetFont() : nullptr;
                    renderUnderlayBackdropBlock(style.clean_text, config, bg_col, has_explicit_fg, fg_col, scoped_font);
                    PopMarkdownTagFont(config, style);
                    return;
                }

                float rendered_w = MeasureMarkdownLineWidth(style.clean_text.c_str(), style.clean_text.length(), config);
                float font_size = ImGui::GetFontSize();
                ImVec2 text_size(rendered_w, font_size);
                float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
                float pad_x = 3.0f * scale;
                float pad_y = 1.0f * scale;
                float rounding = 3.0f * scale;

                EnsureTagFitsOnLine(text_size.x + pad_x * 2.0f);

                ImVec2 pos = ImGui::GetCursorScreenPos();
                ImDrawList* draw_list = ImGui::GetWindowDrawList();
                ImU32 col_u32 = ImGui::GetColorU32(bg_col);
                // Optically balanced rounded rectangle framing the text:
                draw_list->AddRectFilled(
                    ImVec2(pos.x - pad_x, pos.y - pad_y),
                    ImVec2(pos.x + text_size.x + pad_x, pos.y + text_size.y + pad_y),
                    col_u32, rounding
                );

                const ImVec4 eff_bg = compositeOverWindowBg(bg_col);
                const float eff_lum = eff_bg.x * 0.299f + eff_bg.y * 0.587f + eff_bg.z * 0.114f;

                ImGui::PushStyleColor(ImGuiCol_WindowBg, eff_bg);
                bool pushed_fg = false;
                if (has_explicit_fg) {
                    ImGui::PushStyleColor(ImGuiCol_Text, fg_col);
                    pushed_fg = true;
                } else if (eff_lum > 0.60f) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.10f, 0.12f, 0.15f, 1.0f));
                    pushed_fg = true;
                } else if (eff_lum < 0.35f) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                    pushed_fg = true;
                }

                RenderInlineTaggedText(style.clean_text, config);

                if (pushed_fg) ImGui::PopStyleColor();
                ImGui::PopStyleColor(); // WindowBg

                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["backdrop"]  = backdropHandler;
            s_CustomTags["bg"]        = backdropHandler;
            s_CustomTags["highlight"] = backdropHandler;

            // Built-in Tag 3: Unified Inline Capsule Handler (<badge>/<tag>, <pill>, <key>/<kbd>/<kdb>/<keycap>)
            // Single shared parser, semantic/color resolver, named-texture lookup, line-wrap measurer,
            // and renderer across all three capsule families so attributes and mixed text+icons behave identically.
            enum class MarkdownCapsuleKind { Badge, Pill, Key };

            auto resolveCapsuleColor = [](const std::string& raw, ImVec4& out_col, bool& out_is_default) -> bool {
                out_is_default = false;
                if (raw.empty()) return false;
                std::string s = raw;
                for (char& c : s) c = (char)tolower((unsigned char)c);
                if (s == "default" || s == "neutral") {
                    out_is_default = true;
                    out_col = ImVec4(0.25f, 0.25f, 0.30f, 1.0f);
                    return true;
                }
                if (s == "primary") {
                    out_col = ImVec4(0.20f, 0.50f, 0.95f, 1.0f);
                    return true;
                }
                if (s == "success" || s == "ok" || s == "green") {
                    out_col = ImVec4(0.15f, 0.70f, 0.25f, 1.0f);
                    return true;
                }
                if (s == "warning" || s == "warn" || s == "yellow") {
                    out_col = ImVec4(0.95f, 0.75f, 0.10f, 1.0f);
                    return true;
                }
                if (s == "danger" || s == "error" || s == "critical" || s == "red") {
                    out_col = ImVec4(0.85f, 0.15f, 0.15f, 1.0f);
                    return true;
                }
                if (s == "info" || s == "blue") {
                    out_col = ImVec4(0.20f, 0.55f, 0.90f, 1.0f);
                    return true;
                }
                return ParseMarkdownColor(raw, out_col);
            };

            auto renderMarkdownCapsule = [resolveCapsuleColor](MarkdownCapsuleKind kind,
                                                               const std::string& inner_text,
                                                               const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param, true, true, false);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);

                ImVec4 bg_col(0.25f, 0.25f, 0.30f, 1.0f);
                bool bg_is_default = false;
                const std::string& bg_str = !style.bg_color.empty() ? style.bg_color : style.color_param;
                const bool has_custom_bg = resolveCapsuleColor(bg_str, bg_col, bg_is_default) && !bg_is_default;

                ImVec4 fg_col(1.0f, 1.0f, 1.0f, 1.0f);
                bool fg_is_default = false;
                const bool has_explicit_fg = !style.fg_color.empty() && resolveCapsuleColor(style.fg_color, fg_col, fg_is_default) && !fg_is_default;

                auto lookupNamedTexture = [](const std::string& name, ImVec2& out_sz) -> ImTextureID {
                    ImTextureID tex = (ImTextureID)0;
                    if (name.empty()) return tex;
#if defined(CONTRIB_HAS_ICONS)
                    tex = ImGui::ResolveNamedIconTexture(name.c_str(), &out_sz);
#else
                    if (Detail::GetNamedTextureResolver()) {
                        tex = Detail::GetNamedTextureResolver()(name.c_str(), &out_sz);
                    }
#endif
                    if (!tex) {
                        auto imageCb = GetActiveMarkdownConfig() && GetActiveMarkdownConfig()->imageCallback
                                       ? GetActiveMarkdownConfig()->imageCallback
                                       : GetDefaultMarkdownImageCallback();
                        if (imageCb) {
                            MarkdownImageData imgData = imageCb({ "", 0, name.c_str(), (int)name.length(), nullptr, true });
                            if (imgData.isValid) {
                                tex = imgData.user_texture_id;
                                out_sz = imgData.size;
                            }
                        }
                    }
                    return tex;
                };

                // Resolve explicit icon=/img=/image= attribute (named texture FIRST -> procedural vector fallback).
                // Also support a leading inline <icon name /> tag when it resolves to a registered named texture
                // (including overrides of built-in vector icon names!); unmatched vector icons stay in-order in clean_text.
                ImTextureID icon_tex = (ImTextureID)0;
                ImVec2 icon_size(0.0f, 0.0f);
                std::string leading_vec_icon;
                if (!style.icon_name.empty()) {
                    icon_tex = lookupNamedTexture(style.icon_name, icon_size);
#if defined(CONTRIB_HAS_ICONS)
                    if (!icon_tex) {
                        std::string norm = NormalizeIconName(style.icon_name.c_str());
                        if (IsVectorIcon(norm.c_str())) {
                            leading_vec_icon = norm;
                        }
                    }
#endif
                } else if (kind != MarkdownCapsuleKind::Key) {
                    size_t icon_tag = style.clean_text.find("<icon ");
                    if (icon_tag != std::string::npos) {
                        size_t tag_end = style.clean_text.find('>', icon_tag);
                        if (tag_end != std::string::npos) {
                            std::string inside = style.clean_text.substr(icon_tag + 6, tag_end - (icon_tag + 6));
                            while (!inside.empty() && (inside.back() == '/' || inside.back() == ' ' || inside.back() == '\t')) inside.pop_back();
                            while (!inside.empty() && (inside.front() == ' ' || inside.front() == '\t')) inside.erase(0, 1);
                            if (!inside.empty()) {
                                ImTextureID found_tex = lookupNamedTexture(inside, icon_size);
                                if (found_tex) {
                                    icon_tex = found_tex;
                                    style.clean_text.erase(icon_tag, tag_end - icon_tag + 1);
                                    while (!style.clean_text.empty() && (style.clean_text.front() == ' ' || style.clean_text.front() == '\t')) style.clean_text.erase(0, 1);
                                }
                            }
                        }
                    }
                }

                if (kind == MarkdownCapsuleKind::Key) {
                    std::string kbd_arg;
                    if (!leading_vec_icon.empty() && !style.clean_text.empty()) {
                        kbd_arg = "<icon " + leading_vec_icon + " /> " + style.clean_text;
                    } else if (!style.clean_text.empty()) {
                        kbd_arg = style.clean_text;
                    } else if (!leading_vec_icon.empty()) {
                        kbd_arg = leading_vec_icon;
                    } else {
                        kbd_arg = style.icon_name;
                    }

#if defined(CONTRIB_HAS_BADGES)
                    const float required_w = ImGui::Detail::CalcKbdWidth(kbd_arg.c_str());
                    EnsureTagFitsOnLine(required_w);
                    ImGui::Key(kbd_arg.c_str(),
                               has_custom_bg ? &bg_col : nullptr,
                               has_explicit_fg ? &fg_col : nullptr);
                    std::string search_plain = ImGui::Detail::StripCapsuleIconTags(kbd_arg.c_str(), true);
#else
                    (void)has_custom_bg;
                    (void)icon_tex;
                    (void)icon_size;
                    float font_size = ImGui::GetFontSize();
                    float inner_font_sz = ImMax(8.0f, std::round(font_size * 0.84f));
                    ImFont* cur_font = ImGui::GetFont();
                    float rendered_w = cur_font
                        ? cur_font->CalcTextSizeA(inner_font_sz, FLT_MAX, 0.0f, kbd_arg.c_str(), kbd_arg.c_str() + kbd_arg.size()).x
                        : ImGui::CalcTextSize(kbd_arg.c_str(), kbd_arg.c_str() + kbd_arg.size(), false).x;
                    float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
                    float pad_x = ImMax(4.5f * scale, 4.0f);
                    EnsureTagFitsOnLine(std::round(rendered_w + pad_x * 2.0f));
                    ImGui::Text("[%s]", kbd_arg.c_str());
                    std::string search_plain = kbd_arg;
#endif
                    if (!search_plain.empty()) {
                        MarkdownDetail::HighlightSearchMatchesInCapsule(
                            search_plain.c_str(), search_plain.size(),
                            ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                    }
                } else {
                    const bool is_pill = (kind == MarkdownCapsuleKind::Pill);
#if defined(CONTRIB_HAS_BADGES)
                    const char* text_arg = style.clean_text.empty() ? nullptr : style.clean_text.c_str();
                    const char* icon_arg = leading_vec_icon.empty() ? nullptr : leading_vec_icon.c_str();
                    const float required_w = ImGui::Detail::CalcCapsuleWidth(text_arg, is_pill, icon_tex, icon_size, icon_arg);
                    EnsureTagFitsOnLine(required_w);
                    if (is_pill) {
                        ImGui::Pill(text_arg, bg_col, has_explicit_fg ? &fg_col : nullptr, icon_tex, icon_size, icon_arg);
                    } else {
                        ImGui::Badge(text_arg, bg_col, has_explicit_fg ? &fg_col : nullptr, -1.0f, icon_tex, icon_size, icon_arg);
                    }
                    std::string search_plain = ImGui::Detail::StripCapsuleIconTags(text_arg, false);
#else
                    (void)has_custom_bg;
                    (void)icon_tex;
                    (void)icon_size;
                    ImVec4 fallback_fg = has_explicit_fg ? fg_col : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                    ImGui::PushStyleColor(ImGuiCol_Text, fallback_fg);
                    ImGui::Text(is_pill ? "(%s)" : "[%s]", style.clean_text.c_str());
                    ImGui::PopStyleColor();
                    std::string search_plain = style.clean_text;
#endif
                    if (!search_plain.empty()) {
                        MarkdownDetail::HighlightSearchMatchesInCapsule(
                            search_plain.c_str(), search_plain.size(),
                            ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                    }
                }

                PopMarkdownTagFont(config, style);
            };

            auto badgeHandler = [renderMarkdownCapsule](const std::string& inner_text, const std::string& param) {
                renderMarkdownCapsule(MarkdownCapsuleKind::Badge, inner_text, param);
            };
            auto pillHandler = [renderMarkdownCapsule](const std::string& inner_text, const std::string& param) {
                renderMarkdownCapsule(MarkdownCapsuleKind::Pill, inner_text, param);
            };
            auto kbdHandler = [renderMarkdownCapsule](const std::string& inner_text, const std::string& param) {
                renderMarkdownCapsule(MarkdownCapsuleKind::Key, inner_text, param);
            };

            s_CustomTags["badge"]  = badgeHandler;
            s_CustomTags["tag"]    = badgeHandler;
            s_CustomTags["pill"]   = pillHandler;
            s_CustomTags["key"]    = kbdHandler;
            s_CustomTags["kbd"]    = kbdHandler;
            s_CustomTags["kdb"]    = kbdHandler;    // Common typo alias for <kbd>
            s_CustomTags["keycap"] = kbdHandler;

            // Built-in Tag 4: <btn=...>
            s_CustomTags["btn"] = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param, true);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);
                float rendered_w = ImGui::CalcTextSize(style.clean_text.c_str(), nullptr, true).x;
                float font_size = ImGui::GetFontSize();
                ImVec2 text_size(rendered_w, font_size);
                float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
                float pad_x = ImMax(ImGui::GetStyle().FramePadding.x, 8.0f * scale);
                float pad_y = ImMax(ImGui::GetStyle().FramePadding.y, 2.0f * scale);
                EnsureTagFitsOnLine(text_size.x + pad_x * 2.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(pad_x, pad_y));
                ImGui::SmallButton(style.clean_text.c_str());
                ImGui::PopStyleVar();
                PopMarkdownTagFont(config, style);
            };

            // Built-in Tag 5: <mono>, <code>
            // Renders monospace code span with subtle rounded background pill
            auto monoCodeHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param, true, false);
                style.is_mono = true;
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();

                ImFont* mono_font = (config && config->monoFont) ? config->monoFont : nullptr;
                if (mono_font) {
                    MarkdownDetail::PushMarkdownFont(mono_font);
                } else {
                    PushMarkdownTagFont(config, style);
                }

                // Default: subtle translucent gray rounded pill behind code
                ImVec4 bg_col(0.5f, 0.5f, 0.5f, 0.24f);
                std::string bg_str = !style.bg_color.empty() ? style.bg_color : style.color_param;
                if (!bg_str.empty()) {
                    ParseMarkdownColor(bg_str, bg_col);
                }

                float rendered_w = ImGui::CalcTextSize(style.clean_text.c_str(), style.clean_text.c_str() + style.clean_text.size(), false).x;
                float font_size = ImGui::GetFontSize();
                ImVec2 text_size(rendered_w, font_size);
                float scale = (font_size > 0.0f) ? (font_size / 14.0f) : 1.0f;
                float pad_x = 3.0f * scale;
                float pad_y = 1.0f * scale;
                float rounding = 3.0f * scale;

                ImVec4 fg_col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_explicit_fg = false;
                if (!style.fg_color.empty()) {
                    has_explicit_fg = ParseMarkdownColor(style.fg_color, fg_col);
                } else if (!bg_str.empty()) {
                    float lum = bg_col.x * 0.299f + bg_col.y * 0.587f + bg_col.z * 0.114f;
                    if (lum < 0.35f) {
                        fg_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                        has_explicit_fg = true;
                    } else if (lum > 0.75f) {
                        fg_col = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
                        has_explicit_fg = true;
                    }
                }

                ImTextureID code_icon_tex = (ImTextureID)0;
                ImVec2 code_icon_tex_sz(0.0f, 0.0f);
                bool has_icon = false;
                if (!style.icon_name.empty()) {
#if defined(CONTRIB_HAS_ICONS)
                    code_icon_tex = ImGui::ResolveNamedIconTexture(style.icon_name.c_str(), &code_icon_tex_sz);
                    has_icon = (code_icon_tex != (ImTextureID)0) || IsVectorIcon(style.icon_name.c_str());
#else
                    if (Detail::GetNamedTextureResolver()) {
                        code_icon_tex = Detail::GetNamedTextureResolver()(style.icon_name.c_str(), &code_icon_tex_sz);
                    }
                    has_icon = (code_icon_tex != (ImTextureID)0);
#endif
                }
                float icon_sz = font_size * 0.90f;
                float icon_w  = (code_icon_tex != (ImTextureID)0 && code_icon_tex_sz.x > 0.0f && code_icon_tex_sz.y > 0.0f)
                    ? std::round(icon_sz * (code_icon_tex_sz.x / code_icon_tex_sz.y))
                    : icon_sz;
                bool has_text = !style.clean_text.empty();
                float gap = (has_icon && has_text) ? (4.0f * scale) : 0.0f;
                float content_w = (has_icon ? icon_w : 0.0f) + gap + text_size.x;

                EnsureTagFitsOnLine(content_w + pad_x * 2.0f);

                ImVec2 pos = ImGui::GetCursorScreenPos();
                ImDrawList* draw_list = ImGui::GetWindowDrawList();
                ImU32 col_u32 = ImGui::GetColorU32(bg_col);
                ImU32 fg_u32 = ImGui::GetColorU32(fg_col);
                (void)fg_u32;

                draw_list->AddRectFilled(
                    ImVec2(pos.x - pad_x, pos.y - pad_y),
                    ImVec2(pos.x + content_w + pad_x, pos.y + font_size + pad_y),
                    col_u32, rounding
                );

                float cur_x = pos.x;
                if (has_icon) {
                    ImVec2 icon_pos(cur_x, pos.y + (font_size - icon_sz) * 0.5f);
                    if (code_icon_tex != (ImTextureID)0) {
                        ImU32 tint_u32 = ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                        draw_list->AddImage(code_icon_tex, icon_pos, ImVec2(icon_pos.x + icon_w, icon_pos.y + icon_sz),
                                            ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint_u32);
                    }
#if defined(CONTRIB_HAS_ICONS)
                    else {
                        ImGui::DrawVectorIcon(draw_list, icon_pos, icon_sz, fg_u32, style.icon_name.c_str());
                    }
#endif
                    cur_x += icon_w + gap;
                }

                if (has_text) {
                    ImGui::SetCursorScreenPos(ImVec2(cur_x, pos.y));
                    if (has_explicit_fg) {
                        ImGui::PushStyleColor(ImGuiCol_Text, fg_col);
                        MarkdownDetail::RenderTextWithSearchHighlight(style.clean_text.c_str(), style.clean_text.c_str() + style.clean_text.size());
                        ImGui::PopStyleColor();
                    } else {
                        MarkdownDetail::RenderTextWithSearchHighlight(style.clean_text.c_str(), style.clean_text.c_str() + style.clean_text.size());
                    }
                    if (has_icon) {
                        ImGui::SetCursorScreenPos(ImVec2(pos.x + content_w, pos.y));
                    }
                } else if (has_icon) {
                    ImGui::Dummy(ImVec2(content_w, font_size));
                }

                if (mono_font) {
                    ImGui::PopFont();
                } else {
                    PopMarkdownTagFont(config, style);
                }
            };
            s_CustomTags["mono"] = monoCodeHandler;
            s_CustomTags["code"] = monoCodeHandler;

            // Built-in Tag 6: <u>, <ins> (Underline)
            auto underlineHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);

                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : style.color_param;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }

                // Only force a pre-wrap break for a single unbreakable token (no spaces / nested tags);
                // multi-word or mixed inline-capsule runs wrap cleanly word-by-word inside RenderInlineTaggedText.
                const bool is_unbreakable = (style.clean_text.find(' ') == std::string::npos &&
                                             style.clean_text.find('\t') == std::string::npos &&
                                             style.clean_text.find('<') == std::string::npos &&
                                             style.clean_text.find('`') == std::string::npos);
                if (is_unbreakable) {
                    ImVec2 text_size = ImGui::CalcTextSize(style.clean_text.c_str());
                    EnsureTagFitsOnLine(text_size.x);
                }

                MarkdownDetail::ScopedTextDecorations decorations(ImGui::GetColorU32(has_col ? col : ImGui::GetStyle().Colors[ImGuiCol_Text]), true, false);
                RenderInlineTaggedText(style.clean_text, config);

                if (has_col) ImGui::PopStyleColor();
                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["u"]   = underlineHandler;
            s_CustomTags["ins"] = underlineHandler;

            // Built-in Tag 7: <s>, <del>, <strike> (Strikethrough)
            auto strikeHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);

                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : style.color_param;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }

                // Only force a pre-wrap break for a single unbreakable token (no spaces / nested tags);
                // multi-word or mixed inline-capsule runs wrap cleanly word-by-word inside RenderInlineTaggedText.
                const bool is_unbreakable = (style.clean_text.find(' ') == std::string::npos &&
                                             style.clean_text.find('\t') == std::string::npos &&
                                             style.clean_text.find('<') == std::string::npos &&
                                             style.clean_text.find('`') == std::string::npos);
                if (is_unbreakable) {
                    ImVec2 text_size = ImGui::CalcTextSize(style.clean_text.c_str());
                    EnsureTagFitsOnLine(text_size.x);
                }

                MarkdownDetail::ScopedTextDecorations decorations(ImGui::GetColorU32(has_col ? col : ImGui::GetStyle().Colors[ImGuiCol_Text]), false, true);
                RenderInlineTaggedText(style.clean_text, config);

                if (has_col) ImGui::PopStyleColor();
                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["s"]      = strikeHandler;
            s_CustomTags["del"]    = strikeHandler;
            s_CustomTags["strike"] = strikeHandler;

            // Built-in Tag 8: <center>, <centre>
            auto centerHandler = [](const std::string& inner_text, const std::string& /*param*/) {
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                const float avail_w = MarkdownDetail::ResolveFullLineAvailWidth(config);

                std::istringstream stream(inner_text);
                std::string line;
                bool first = true;
                while (std::getline(stream, line)) {
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    size_t first_non = line.find_first_not_of(" \t");
                    if (first_non == std::string::npos) {
                        if (!first) ImGui::NewLine();
                        first = false;
                        continue;
                    }
                    std::string trimmed = line.substr(first_non);
                    size_t last_non = trimmed.find_last_not_of(" \t");
                    if (last_non != std::string::npos) {
                        trimmed = trimmed.substr(0, last_non + 1);
                    }

                    float line_avail_w = avail_w;
                    float left_in = 0.0f, right_in = 0.0f;
                    if (MarkdownDetail::QueryFloatBandAtY(ImGui::GetCursorScreenPos().y, ImGui::GetTextLineHeight(), left_in, right_in)) {
                        MarkdownDetail::PrepareLineStartForFloats();
                        line_avail_w = ImMax(10.0f, avail_w - left_in - right_in);
                    }

                    MarkdownDetail::ScopedFullLineWidth center_full_w_scope(line_avail_w, true);
                    float line_w = MeasureMarkdownLineWidth(trimmed.c_str(), trimmed.size(), config);
                    float offset_x = (line_avail_w - line_w) * 0.5f;
                    if (offset_x > 0.0f) {
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset_x);
                    }

                    MarkdownExt(trimmed.c_str(), trimmed.size(), config, false);
                    first = false;
                }
            };
            s_CustomTags["center"] = centerHandler;
            s_CustomTags["centre"] = centerHandler;

            // Built-in Tag 8b: <blockquote>, <callout>, <alert>, <notice>
            // Nesting-safe GFM Callout Cards & Standard Blockquotes (zero ImDrawListSplitter!)
            auto renderBlockquoteOrCallout = [](const std::string& inner_text, const std::string& param, bool is_callout) {
                ImGuiWindow* win = ImGui::GetCurrentWindow();
                if (!win) return;

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                if (win->DC.IsSameLine) {
                    ImGui::NewLine();
                }
#endif
                const MarkdownConfig* active_cfg = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                MarkdownConfig inner_cfg = active_cfg ? *active_cfg : MarkdownConfig{};

                float scale = ImGui::GetVisualScale();
                if (scale <= 0.0f) scale = 1.0f;

                const ImVec4 win_bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                const bool light_theme = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;

                Detail::CalloutKind kind = Detail::CalloutKind::Note;
                bool has_custom_title = false;
                std::string custom_title;
                if (is_callout) {
                    Detail::ParseCalloutTagParams(param, kind, has_custom_title, custom_title);
                }

                ImU32 accent_col = 0;
                ImU32 bg_col     = 0;
                ImU32 border_col = 0;
                const char* icon_name = "info";
                std::string header_label = "NOTE";

                if (is_callout) {
                    switch (kind) {
                        case Detail::CalloutKind::Tip:
                            accent_col   = light_theme ? IM_COL32(22, 138, 72, 255)  : IM_COL32(56, 204, 118, 255);
                            bg_col       = light_theme ? IM_COL32(22, 163, 74, 24)   : IM_COL32(24, 98, 56, 48);
                            border_col   = light_theme ? IM_COL32(22, 138, 72, 68)   : IM_COL32(56, 204, 118, 64);
                            icon_name    = "lightbulb";
                            header_label = "TIP";
                            break;
                        case Detail::CalloutKind::Important:
                            accent_col   = light_theme ? IM_COL32(126, 58, 212, 255) : IM_COL32(178, 108, 255, 255);
                            bg_col       = light_theme ? IM_COL32(139, 92, 246, 24)  : IM_COL32(88, 38, 145, 48);
                            border_col   = light_theme ? IM_COL32(126, 58, 212, 68)  : IM_COL32(178, 108, 255, 64);
                            icon_name    = "important";
                            header_label = "IMPORTANT";
                            break;
                        case Detail::CalloutKind::Warning:
                            accent_col   = light_theme ? IM_COL32(180, 105, 8, 255)  : IM_COL32(245, 166, 35, 255);
                            bg_col       = light_theme ? IM_COL32(234, 150, 12, 28)  : IM_COL32(125, 72, 16, 52);
                            border_col   = light_theme ? IM_COL32(180, 105, 8, 72)   : IM_COL32(245, 166, 35, 68);
                            icon_name    = "warning";
                            header_label = "WARNING";
                            break;
                        case Detail::CalloutKind::Caution:
                            accent_col   = light_theme ? IM_COL32(198, 38, 38, 255)  : IM_COL32(244, 78, 78, 255);
                            bg_col       = light_theme ? IM_COL32(220, 38, 38, 24)   : IM_COL32(130, 30, 30, 52);
                            border_col   = light_theme ? IM_COL32(198, 38, 38, 72)   : IM_COL32(244, 78, 78, 68);
                            icon_name    = "caution";
                            header_label = "CAUTION";
                            break;
                        case Detail::CalloutKind::Note:
                        default:
                            accent_col   = light_theme ? IM_COL32(37, 99, 215, 255)  : IM_COL32(96, 148, 255, 255);
                            bg_col       = light_theme ? IM_COL32(59, 130, 246, 24)  : IM_COL32(42, 72, 150, 48);
                            border_col   = light_theme ? IM_COL32(37, 99, 215, 68)   : IM_COL32(96, 148, 255, 64);
                            icon_name    = "info";
                            header_label = "NOTE";
                            break;
                    }
                    if (has_custom_title) {
                        header_label = custom_title;
                    }
                } else {
                    // Standard '> ...' blockquote: quieter neutral slate bar & whisper background tint
                    accent_col = light_theme ? IM_COL32(120, 132, 152, 195) : IM_COL32(135, 146, 168, 185);
                    bg_col     = light_theme ? IM_COL32(100, 116, 139, 18)  : IM_COL32(145, 158, 182, 22);
                    border_col = 0;
                }

                const float bar_w    = is_callout ? ImMax(3.0f, std::round(4.0f * scale)) : ImMax(2.5f, std::round(3.5f * scale));
                const float pad_x    = is_callout ? std::round(12.0f * scale) : std::round(11.0f * scale);
                const float pad_y    = std::round(6.0f * scale);
                const float inset_x  = std::round(1.0f * scale);
                const float rounding = is_callout ? std::round(4.0f * scale)  : std::round(3.0f * scale);

                float raw_avail_w = (active_cfg && active_cfg->wrapWidth > 0.0f)
                                        ? active_cfg->wrapWidth
                                        : MarkdownDetail::ResolveFullLineAvailWidth(active_cfg);
                {
                    MarkdownDetail::FloatLayoutScope* fl_scope = MarkdownDetail::GetActiveFloatScope();
                    const float cur_y = ImGui::GetCursorScreenPos().y;
                    if (fl_scope && !fl_scope->boxes.empty() && fl_scope->deepestMaxY > cur_y + 0.5f) {
                        const float remaining_span = ImMax(ImGui::GetTextLineHeight() * 2.0f, fl_scope->deepestMaxY - cur_y);
                        float fl_left = 0.0f, fl_right = 0.0f;
                        if (MarkdownDetail::QueryFloatBandAtY(cur_y, remaining_span, fl_left, fl_right)) {
                            if ((raw_avail_w - fl_left - fl_right) < 220.0f * scale) {
                                MarkdownDetail::ClearActiveFloats();
                            } else {
                                fl_scope->justPlacedFloat = false;
                                const float natural_start_x = MarkdownDetail::GetWindowNaturalLineStartX(win);
                                const float semantic_indent = ImMax(0.0f, natural_start_x - fl_scope->containerLeftX);
                                const float target_start_x = fl_scope->containerLeftX + fl_left + semantic_indent;
                                if (ImGui::GetCursorScreenPos().x < target_start_x - 0.5f) {
                                    ImGui::SetCursorScreenPos(ImVec2(target_start_x, cur_y));
                                }
                                raw_avail_w -= (fl_left + fl_right);
                            }
                        }
                    }
                }
                const bool shrink_to_content = (active_cfg && active_cfg->wrapWidth < 0.0f && ImGui::GetContentRegionAvail().x > 16384.0f);
                const float outer_w = ImMax(60.0f * scale, raw_avail_w - inset_x * 2.0f);
                const float inner_avail_w = ImMax(40.0f * scale, outer_w - (bar_w + pad_x * 2.0f));
                inner_cfg.wrapWidth = shrink_to_content ? -1.0f : inner_avail_w;

                // Strip only leading/trailing blank lines (preserving column indentation on content lines!)
                size_t b_start = 0;
                while (b_start < inner_text.size() && (inner_text[b_start] == '\r' || inner_text[b_start] == '\n')) {
                    ++b_start;
                }
                size_t b_end = inner_text.size();
                while (b_end > b_start && (inner_text[b_end - 1] == '\r' || inner_text[b_end - 1] == '\n' || inner_text[b_end - 1] == ' ' || inner_text[b_end - 1] == '\t')) {
                    --b_end;
                }
                std::string clean_body = (b_end > b_start) ? inner_text.substr(b_start, b_end - b_start) : std::string();

                ImGui::BeginGroup();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                Detail::ImDrawListUnderlayScope underlay(dl);

                ImVec2 box_start = ImGui::GetCursorScreenPos();
                box_start.x += inset_x;

                ImGui::SetCursorScreenPos(ImVec2(box_start.x + bar_w + pad_x, box_start.y + pad_y));
                ImGui::BeginGroup();

                const bool show_header = is_callout && (!has_custom_title || !header_label.empty());
                if (show_header) {
                    ImFont* hdr_bold = inner_cfg.boldFont;
#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
                    if (!hdr_bold) hdr_bold = ImGui::GetFont(ImFontRole::Bold);
#endif
                    if (hdr_bold) MarkdownDetail::PushMarkdownFont(hdr_bold);

                    float hdr_font_sz = ImGui::GetFontSize();
                    if (hdr_font_sz <= 0.0f) hdr_font_sz = 14.0f * scale;
                    float icon_sz = std::round(hdr_font_sz * 0.95f);
                    ImVec2 hdr_pos = ImGui::GetCursorScreenPos();
                    float icon_y = hdr_pos.y + std::round((hdr_font_sz - icon_sz) * 0.5f);

#if defined(CONTRIB_HAS_ICONS) || defined(CONTRIB_ICONS_AVAILABLE)
                    if (!ImGui::DrawIconUnified(dl, ImVec2(hdr_pos.x, icon_y), icon_sz, accent_col, icon_name)) {
                        Detail::DrawMinimalCalloutGlyph(dl, ImVec2(hdr_pos.x, icon_y), icon_sz, accent_col, kind);
                    }
#else
                    (void)icon_name;
                    Detail::DrawMinimalCalloutGlyph(dl, ImVec2(hdr_pos.x, icon_y), icon_sz, accent_col, kind);
#endif
                    ImGui::Dummy(ImVec2(icon_sz, hdr_font_sz));
                    ImGui::SameLine(0.0f, std::round(6.0f * scale));

                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(accent_col));
                    RenderInlineTaggedText(header_label, &inner_cfg);
                    ImGui::PopStyleColor();

                    if (hdr_bold) ImGui::PopFont();

                    if (!clean_body.empty()) {
                        ImGui::Dummy(ImVec2(0.0f, std::round(3.0f * scale)));
                    }
                }

                if (!clean_body.empty()) {
                    bool pushed_quote_tint = false;
                    if (!is_callout) {
                        ImVec4 base_txt = ImGui::GetStyle().Colors[ImGuiCol_Text];
                        ImVec4 muted_txt(base_txt.x, base_txt.y, base_txt.z, base_txt.w * 0.90f);
                        ImGui::PushStyleColor(ImGuiCol_Text, muted_txt);
                        pushed_quote_tint = true;
                    }
                    MarkdownExt(clean_body.c_str(), clean_body.size(), &inner_cfg);
                    if (pushed_quote_tint) {
                        ImGui::PopStyleColor();
                    }
                } else if (!show_header) {
                    // Empty blockquote ('>'): preserve one minimal line height
                    ImGui::Dummy(ImVec2(1.0f, ImMax(8.0f, ImGui::GetTextLineHeight() * 0.6f)));
                }

                ImGui::EndGroup();
                ImVec2 inner_max = ImGui::GetItemRectMax();

                const float content_w = (inner_max.x - box_start.x) + pad_x;
                const float final_w = shrink_to_content ? ImMax(content_w, 60.0f * scale) : outer_w;
                const ImVec2 box_min = box_start;
                const ImVec2 box_max(box_start.x + final_w, inner_max.y + pad_y);

                // Extend outer group cleanly to box_max using a real Dummy item (zero IsSetPos warning!)
                ImGui::SetCursorScreenPos(ImVec2(box_start.x - inset_x, inner_max.y));
                ImGui::Dummy(ImVec2(final_w + inset_x, pad_y));

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
                const ImDrawFlags round_left_flags = ImDrawFlags_RoundCornersLeft;
#else
                const ImDrawFlags round_left_flags = static_cast<ImDrawFlags>(1 | 4);
#endif
                underlay.BeginBackground();
                dl->AddRectFilled(box_min, box_max, bg_col, rounding);
                dl->AddRectFilled(box_min, ImVec2(box_min.x + bar_w, box_max.y), accent_col, rounding, round_left_flags);
                if (border_col != 0) {
                    ImGui::MarkdownDetail::AddRectCompat(dl, box_min, box_max, border_col, rounding, 0, ImMax(1.0f, std::round(1.0f * scale)));
                }
                underlay.EndUnderlay();

                ImGui::EndGroup();
            };

            auto blockquoteHandler = [renderBlockquoteOrCallout](const std::string& inner_text, const std::string& param) {
                renderBlockquoteOrCallout(inner_text, param, false);
            };
            auto calloutHandler = [renderBlockquoteOrCallout](const std::string& inner_text, const std::string& param) {
                renderBlockquoteOrCallout(inner_text, param, true);
            };
            s_CustomTags["blockquote"] = blockquoteHandler;
            s_CustomTags["callout"]    = calloutHandler;
            s_CustomTags["alert"]      = calloutHandler;
            s_CustomTags["notice"]     = calloutHandler;

            // Built-in Tag 9: <img ... /> or <img ...>
            auto imgHandler = [](const std::string& inner_text, const std::string& param) {
                (void)inner_text;
                const MarkdownConfig* active_cfg = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                MarkdownConfig fallback_cfg;
                const MarkdownConfig& cfg_ref = active_cfg ? *active_cfg : fallback_cfg;

                auto imageCb = cfg_ref.imageCallback
                               ? cfg_ref.imageCallback
                               : GetDefaultMarkdownImageCallback();
                if (!imageCb) {
                    ImGui::TextDisabled("( Image service disabled )");
                    return;
                }

                MarkdownLinkCallbackData cbData;
                cbData.text = "";
                cbData.textLength = 0;
                cbData.link = param.c_str();
                cbData.linkLength = (int)param.length();
                cbData.userData = cfg_ref.userData;
                cbData.isImage = true;

                MarkdownImageData imgData = imageCb(cbData);
                MarkdownDetail::RenderMarkdownImageElement(cfg_ref, imgData, "", 0, param.c_str(), (int)param.length(), false);
            };
            s_CustomTags["img"] = imgHandler;
            s_CustomTags["clear"] = [](const std::string&, const std::string& param) {
                const MarkdownImageFloat mode = MarkdownDetail::ParseClearFloatMode(param.c_str(), param.size(), false);
                MarkdownDetail::ClearActiveFloats(mode);
            };
            s_CustomTags["br"] = [](const std::string&, const std::string& param) {
                const MarkdownImageFloat mode = MarkdownDetail::ParseClearFloatMode(param.c_str(), param.size(), true);
                if (static_cast<unsigned char>(mode) != 255) {
                    if (!MarkdownDetail::ClearActiveFloats(mode)) ImGui::NewLine();
                } else {
                    ImGui::NewLine();
                }
            };
#if defined(CONTRIB_HAS_ICONS)
            // Built-in Tag 10: <icon ... /> or <icon>...</icon>
            // Renders zero-dependency, zero-font procedural vector icons
            auto iconHandler = [](const std::string& inner_text, const std::string& param) {
                std::string raw = !inner_text.empty() ? inner_text : param;
                std::string icon_name = "";
                std::string col_str = "";
                float custom_size = 0.0f;

                if (!inner_text.empty() && !param.empty()) {
                    col_str = param;
                    icon_name = inner_text;
                } else {
                    std::istringstream iss(raw);
                    std::string token;
                    while (iss >> token) {
                        if (token.find("color=") == 0 || token.find("col=") == 0) {
                            size_t eq = token.find('=');
                            col_str = token.substr(eq + 1);
                        } else if (token.find("name=") == 0 || token.find("icon=") == 0) {
                            size_t eq = token.find('=');
                            icon_name = token.substr(eq + 1);
                        } else if (token.find("size=") == 0) {
                            size_t eq = token.find('=');
                            custom_size = (float)atof(token.substr(eq + 1).c_str());
                        } else {
                            if (icon_name.empty() && ImGui::ResolveNamedIconTexture(token.c_str(), nullptr) != (ImTextureID)0) {
                                icon_name = token;
                            } else {
                                std::string norm = NormalizeIconName(token.c_str());
                                if (IsVectorIcon(norm.c_str()) && icon_name.empty()) {
                                    icon_name = norm;
                                } else {
                                    ImVec4 test_c;
                                    if (ParseMarkdownColor(token, test_c) && col_str.empty()) {
                                        col_str = token;
                                    } else if (icon_name.empty()) {
                                        icon_name = token;
                                    }
                                }
                            }
                        }
                    }
                }

                if (icon_name.empty()) return;

                const float font_size = ImGui::GetFontSize();
                const float icon_sz = (custom_size > 0.0f) ? custom_size : (font_size * 0.90f);
                float est_icon_w = icon_sz;
                ImVec2 tex_sz(0.0f, 0.0f);
                if (ImGui::ResolveNamedIconTexture(icon_name.c_str(), &tex_sz) != (ImTextureID)0 &&
                    tex_sz.x > 0.0f && tex_sz.y > 0.0f) {
                    est_icon_w = std::round(icon_sz * (tex_sz.x / tex_sz.y));
                }

                EnsureTagFitsOnLine(est_icon_w + 2.0f);

                ImVec4 c(1.0f, 1.0f, 1.0f, 1.0f);
                bool has_col = false;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, c);
                }

                ImGui::Icon(icon_name.c_str(), icon_sz, has_col ? &c : nullptr);
            };
            s_CustomTags["icon"] = iconHandler;
#endif
#endif

#if defined(CONTRIB_HAS_TYPOGRAPHY) || defined(IMGUI_FONT_ROLES_H)
            auto sizedTextHandler = [trimSingleOuterNewlines](const std::string& inner_text, const std::string& param, ImFontRole role) {
                const bool is_multiline = (inner_text.find('\n') != std::string::npos);
                // Keep inner Markdown emphasis intact for both multi-line MarkdownExt and single-line
                // RenderInlineTaggedText (which runs ExpandInlineMarkdownEmphasisToTags properly per span
                // without stripping outer '*' across mixed "**bold** *italic*" runs).
                auto style = ParseMarkdownTagStyle(inner_text, param, false, false);
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                float scale_factor = 1.0f;
                switch (role) {
                    case ImFontRole::Tiny:      scale_factor = 0.72f; break;
                    case ImFontRole::Small:     scale_factor = 0.85f; break;
                    case ImFontRole::Title:     scale_factor = 1.25f; break;
                    case ImFontRole::BoldLarge: scale_factor = 1.50f; break;
                    default:                    scale_factor = 1.00f; break;
                }
                MarkdownDetail::ScopedMarkdownFontScale font_scale_scope(scale_factor);
                ImFont* base_font = (role == ImFontRole::Regular && config && config->regularFont)
                    ? config->regularFont
                    : ImGui::GetFont();
                const float cur_base_sz = (base_font && base_font->LegacySize > 0.0f)
                    ? base_font->LegacySize
                    : ImGui::GetStyle().FontSizeBase;
                ImGui::PushFont(base_font, cur_base_sz * scale_factor);
#else
                ImGui::PushFontRole(role);
#endif

                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : (!style.color_param.empty() ? style.color_param : style.bg_color);
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }

                if (is_multiline) {
                    ImGuiWindow* win = ImGui::GetCurrentWindow();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                    if (win && win->DC.IsSameLine) {
                        ImGui::NewLine();
                    }
#else
                    (void)win;
#endif
                    MarkdownConfig inner_cfg = config ? *config : MarkdownConfig{};
                    ResolveMarkdownConfigFonts(inner_cfg);
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 19200)
                    ImFont* pushed_font = ImGui::GetFont();
                    if (pushed_font) {
                        inner_cfg.regularFont = pushed_font;
                        if (role != ImFontRole::Regular) {
                            const float target_sz = MarkdownDetail::GetNativeFontPixelSize(pushed_font);
                            auto alignVariantFont = [&](ImFont*& slot) {
                                if (!slot) {
                                    slot = pushed_font;
                                    return;
                                }
                                const float slot_sz = MarkdownDetail::GetNativeFontPixelSize(slot);
                                if (target_sz > 0.0f && slot_sz > 0.0f && std::fabs(slot_sz - target_sz) > 1.5f) {
                                    slot = pushed_font;
                                }
                            };
                            alignVariantFont(inner_cfg.boldFont);
                            alignVariantFont(inner_cfg.italicFont);
                            alignVariantFont(inner_cfg.boldItalicFont);

                            // Clamp headings inside <huge>/<large> so ## Heading never renders smaller than body text
                            if (role == ImFontRole::BoldLarge || role == ImFontRole::Title) {
                                auto clampHeadingFloor = [&](ImFont*& slot) {
                                    if (!slot) {
                                        slot = pushed_font;
                                        return;
                                    }
                                    const float slot_sz = MarkdownDetail::GetNativeFontPixelSize(slot);
                                    if (target_sz > 0.0f && slot_sz > 0.0f && slot_sz < target_sz - 0.5f) {
                                        slot = pushed_font;
                                    }
                                };
                                for (int hi = 0; hi < MarkdownConfig::NUMHEADINGS; ++hi) {
                                    clampHeadingFloor(inner_cfg.headingFormats[hi].font);
                                }
                                clampHeadingFloor(inner_cfg.h1Font);
                                clampHeadingFloor(inner_cfg.h2Font);
                                clampHeadingFloor(inner_cfg.h3Font);
                            }
                        }
                    }
#endif

                    const std::string trimmed = trimSingleOuterNewlines(style.clean_text);
                    if (!trimmed.empty()) {
                        MarkdownExt(trimmed.c_str(), trimmed.size(), &inner_cfg, false);
                    }
                } else {
                    // Single-line inline path:
                    // Only force a pre-wrap break for a single unbreakable token (no spaces / nested tags);
                    // multi-word or mixed inline-capsule runs wrap cleanly word-by-word inside RenderInlineTaggedText.
                    const bool is_unbreakable = (style.clean_text.find(' ') == std::string::npos &&
                                                 style.clean_text.find('\t') == std::string::npos &&
                                                 style.clean_text.find('<') == std::string::npos &&
                                                 style.clean_text.find('`') == std::string::npos);
                    if (is_unbreakable) {
                        ImVec2 text_size = ImGui::CalcTextSize(style.clean_text.c_str());
                        EnsureTagFitsOnLine(text_size.x);
                    }

                    MarkdownDetail::ScopedTextDecorations decorations(ImGui::GetColorU32(has_col ? col : ImGui::GetStyle().Colors[ImGuiCol_Text]), style.is_underline, style.is_strike);
                    RenderInlineTaggedText(style.clean_text, config);
                }

                if (has_col) ImGui::PopStyleColor();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                ImGui::PopFont();
#else
                ImGui::PopFontRole();
#endif
            };

            s_CustomTags["small"]   = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Small); };
            s_CustomTags["tiny"]    = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Tiny); };
            s_CustomTags["big"]     = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Title); };
            s_CustomTags["large"]   = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Title); };
            s_CustomTags["huge"]    = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::BoldLarge); };
            s_CustomTags["regular"] = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Regular); };
            s_CustomTags["prop"]    = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Regular); };
            s_CustomTags["sans"]    = [sizedTextHandler](const std::string& inner, const std::string& param) { sizedTextHandler(inner, param, ImFontRole::Regular); };
#endif

            // Inline formatting tags: <b>, <strong>, <i>, <em>, <bi>
            // (<u>/<ins> and <s>/<del>/<strike> are already registered above with color/font-aware underlineHandler & strikeHandler)
            auto bHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param);
                style.is_bold = true;
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);
                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : style.color_param;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }
                RenderInlineTaggedText(style.clean_text, config);
                if (has_col) ImGui::PopStyleColor();
                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["b"]      = bHandler;
            s_CustomTags["strong"] = bHandler;

            auto iHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param);
                style.is_italic = true;
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);
                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : style.color_param;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }
                RenderInlineTaggedText(style.clean_text, config);
                if (has_col) ImGui::PopStyleColor();
                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["i"]  = iHandler;
            s_CustomTags["em"] = iHandler;

            auto biHandler = [](const std::string& inner_text, const std::string& param) {
                auto style = ParseMarkdownTagStyle(inner_text, param);
                style.is_bold = true;
                style.is_italic = true;
                const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
                PushMarkdownTagFont(config, style);
                ImVec4 col = ImGui::GetStyle().Colors[ImGuiCol_Text];
                bool has_col = false;
                std::string col_str = !style.fg_color.empty() ? style.fg_color : style.color_param;
                if (!col_str.empty()) {
                    has_col = ParseMarkdownColor(col_str, col);
                    if (has_col) ImGui::PushStyleColor(ImGuiCol_Text, col);
                }
                RenderInlineTaggedText(style.clean_text, config);
                if (has_col) ImGui::PopStyleColor();
                PopMarkdownTagFont(config, style);
            };
            s_CustomTags["bi"] = biHandler;
        }
        return s_CustomTags;
    }

    // Transforms inline markdown emphasis (*, **, ***, _, __, ___, ~~, ++, `)
    // outside of XML tags (and outside literal/capsule tag bodies such as <badge>, <pill>, <key>, <code>, <mono>, <btn>)
    // into corresponding tags (`<i>`, `<b>`, `<bi>`, `<s>`, `<u>`, `<code>`), honoring CommonMark 6.2
    // intraword underscore rules, backslash escapes, whitespace boundaries, C++ preservation, and tag boundaries.
    inline std::string ExpandInlineMarkdownEmphasisToTags(const std::string& input) {
        if (input.empty()) return "";

        std::string out;
        out.reserve(input.length() + 32);

        auto isAlnumChar = [](char c) -> bool {
            return std::isalnum(static_cast<unsigned char>(c)) != 0;
        };
        auto isWsChar = [](char c) -> bool {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        };
        auto isXmlTagStart = [&](size_t pos) -> bool {
            const size_t n = input.length();
            if (pos + 1 >= n || input[pos] != '<') return false;
            const char c1 = input[pos + 1];
            if (std::isalpha(static_cast<unsigned char>(c1)) != 0) return true;
            if (c1 == '/' && pos + 2 < n && std::isalpha(static_cast<unsigned char>(input[pos + 2])) != 0) return true;
            if (c1 == '!' && pos + 3 < n && input[pos + 2] == '-' && input[pos + 3] == '-') return true;
            return false;
        };
        auto isVerbatimBodyTag = [](const std::string& name) -> bool {
            return name == "code" || name == "mono" ||
                   name == "badge" || name == "tag" || name == "pill" ||
                   name == "kbd" || name == "key" || name == "kdb" || name == "keycap" ||
                   name == "btn";
        };
        auto findMatchingVerbatimClose = [&](const std::string& tag_name, size_t search_start) -> size_t {
            const size_t n = input.length();
            const std::string close_pat = "</" + tag_name;
            for (size_t k = search_start; k + close_pat.size() < n; ++k) {
                if (input[k] == '<' && input[k + 1] == '/') {
                    bool matched = true;
                    for (size_t m = 2; m < close_pat.size(); ++m) {
                        if (static_cast<char>(std::tolower(static_cast<unsigned char>(input[k + m]))) != close_pat[m]) {
                            matched = false;
                            break;
                        }
                    }
                    if (matched) {
                        size_t ce = k + close_pat.size();
                        while (ce < n && isWsChar(input[ce])) ++ce;
                        if (ce < n && input[ce] == '>') {
                            return ce;
                        }
                    }
                }
            }
            return std::string::npos;
        };
        auto findClosingDelim = [&](char delim, size_t dlen, size_t content_start, bool reject_following_alnum) -> size_t {
            const size_t n = input.length();
            if (content_start >= n || isWsChar(input[content_start])) {
                return std::string::npos;
            }
            int tag_depth = 0;
            for (size_t k = content_start; k + dlen <= n; ) {
                if (input[k] == '\\' && k + 1 < n) {
                    k += 2;
                    continue;
                }
                if (isXmlTagStart(k)) {
                    size_t tag_end = input.find('>', k);
                    if (tag_end != std::string::npos) {
                        size_t ns = k + 1;
                        while (ns < tag_end && isWsChar(input[ns])) ++ns;
                        const bool is_comment = (ns + 2 < tag_end && input[ns] == '!' && input[ns + 1] == '-' && input[ns + 2] == '-');
                        if (is_comment) {
                            const size_t comment_end = input.find("-->", ns + 3);
                            k = (comment_end != std::string::npos) ? (comment_end + 3) : (tag_end + 1);
                            continue;
                        }
                        const bool is_closing = (ns < tag_end && input[ns] == '/');
                        size_t te = tag_end;
                        while (te > ns && isWsChar(input[te - 1])) --te;
                        const bool is_self_closing = (!is_closing && te > ns && input[te - 1] == '/');

                        if (is_closing) {
                            if (tag_depth <= 0) {
                                return std::string::npos; // Never cross an enclosing outer closing tag
                            }
                            --tag_depth;
                            k = tag_end + 1;
                            continue;
                        }
                        if (is_self_closing) {
                            k = tag_end + 1;
                            continue;
                        }
                        if (ns < te) {
                            size_t ne = ns;
                            while (ne < te && !isWsChar(input[ne]) && input[ne] != '=' && input[ne] != ':' && input[ne] != '/') {
                                ++ne;
                            }
                            std::string inner_name(input, ns, ne - ns);
                            for (char& ch : inner_name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                            if (isVerbatimBodyTag(inner_name)) {
                                const size_t close_end = findMatchingVerbatimClose(inner_name, tag_end + 1);
                                if (close_end != std::string::npos) {
                                    k = close_end + 1;
                                    continue;
                                }
                            }
                        }
                        ++tag_depth;
                        k = tag_end + 1;
                        continue;
                    }
                }
                if (tag_depth == 0 && input[k] == delim) {
                    bool all_match = true;
                    for (size_t d = 1; d < dlen; ++d) {
                        if (input[k + d] != delim) {
                            all_match = false;
                            break;
                        }
                    }
                    if (all_match) {
                        const bool exact_run =
                            !(k > content_start && input[k - 1] == delim) &&
                            !(k + dlen < n && input[k + dlen] == delim);
                        const bool prev_ok = (k > content_start) && !isWsChar(input[k - 1]);
                        const bool next_ok = !reject_following_alnum || !(k + dlen < n && isAlnumChar(input[k + dlen]));
                        if (exact_run && prev_ok && next_ok) {
                            return k;
                        }
                    }
                }
                ++k;
            }
            return std::string::npos;
        };

        size_t i = 0;
        const size_t len = input.length();

        while (i < len) {
            // Preserve backslash-escaped emphasis/backtick characters without opening emphasis:
            if (input[i] == '\\' && i + 1 < len) {
                const char nxt = input[i + 1];
                if (nxt == '_' || nxt == '*' || nxt == '~' || nxt == '+' || nxt == '`' || nxt == '\\') {
                    out.push_back(input[i]);
                    out.push_back(input[i + 1]);
                    i += 2;
                    continue;
                }
            }

            // Skip existing XML tags verbatim -- and for literal/capsule tags, copy their entire
            // <name ...>...</name> span verbatim so underscores/symbols inside badges or code are never rewritten:
            if (isXmlTagStart(i)) {
                size_t tag_end = input.find('>', i);
                if (tag_end != std::string::npos) {
                    size_t ns = i + 1;
                    while (ns < tag_end && isWsChar(input[ns])) ++ns;
                    const bool is_comment = (ns + 2 < tag_end && input[ns] == '!' && input[ns + 1] == '-' && input[ns + 2] == '-');
                    if (is_comment) {
                        const size_t comment_end = input.find("-->", ns + 3);
                        const size_t end_pos = (comment_end != std::string::npos) ? (comment_end + 3) : (tag_end + 1);
                        out.append(input, i, end_pos - i);
                        i = end_pos;
                        continue;
                    }
                    const bool is_closing = (ns < tag_end && input[ns] == '/');
                    size_t te = tag_end;
                    while (te > ns && isWsChar(input[te - 1])) --te;
                    const bool is_self_closing = (!is_closing && te > ns && input[te - 1] == '/');

                    if (!is_closing && !is_self_closing && ns < te) {
                        size_t ne = ns;
                        while (ne < te && !isWsChar(input[ne]) && input[ne] != '=' && input[ne] != ':' && input[ne] != '/') {
                            ++ne;
                        }
                        std::string tag_name(input, ns, ne - ns);
                        for (char& ch : tag_name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

                        if (isVerbatimBodyTag(tag_name)) {
                            const size_t close_end = findMatchingVerbatimClose(tag_name, tag_end + 1);
                            if (close_end != std::string::npos) {
                                out.append(input, i, close_end - i + 1);
                                i = close_end + 1;
                                continue;
                            }
                        }
                    }

                    out.append(input, i, tag_end - i + 1);
                    i = tag_end + 1;
                    continue;
                }
            }

            // Inline code span `...` (cannot cross XML/HTML tag boundaries or match escaped \`)
            if (input[i] == '`') {
                size_t close_pos = std::string::npos;
                for (size_t k = i + 1; k < len; ) {
                    if (input[k] == '\\' && k + 1 < len) {
                        k += 2;
                        continue;
                    }
                    if (isXmlTagStart(k)) {
                        break;
                    }
                    if (input[k] == '`') {
                        if (k > i + 1) close_pos = k;
                        break;
                    }
                    ++k;
                }
                if (close_pos != std::string::npos) {
                    out.append("<code>");
                    out.append(input, i + 1, close_pos - (i + 1));
                    out.append("</code>");
                    i = close_pos + 1;
                    continue;
                }
            }

            // Reject entire intraword underscore runs (CommonMark 6.2) and alnum-preceded '+' runs (e.g. C++ / C++17)
            if ((input[i] == '_' || input[i] == '+') && i > 0 && isAlnumChar(input[i - 1])) {
                const char run_ch = input[i];
                while (i < len && input[i] == run_ch) {
                    out.push_back(input[i++]);
                }
                continue;
            }

            // Strikethrough ~~...~~
            if (input[i] == '~' && i + 1 < len && input[i + 1] == '~') {
                const size_t close_pos = findClosingDelim('~', 2, i + 2, false);
                if (close_pos != std::string::npos) {
                    out.append("<s>");
                    out.append(input, i + 2, close_pos - (i + 2));
                    out.append("</s>");
                    i = close_pos + 2;
                    continue;
                }
                while (i < len && input[i] == '~') out.push_back(input[i++]);
                continue;
            }

            // Underline ++...++
            if (input[i] == '+' && i + 1 < len && input[i + 1] == '+') {
                const size_t close_pos = findClosingDelim('+', 2, i + 2, true);
                if (close_pos != std::string::npos) {
                    out.append("<u>");
                    out.append(input, i + 2, close_pos - (i + 2));
                    out.append("</u>");
                    i = close_pos + 2;
                    continue;
                }
                while (i < len && input[i] == '+') out.push_back(input[i++]);
                continue;
            }

            // Triple delimiter: ***...*** or ___...___ (Bold-Italic)
            if ((input[i] == '*' && i + 2 < len && input[i + 1] == '*' && input[i + 2] == '*') ||
                (input[i] == '_' && i + 2 < len && input[i + 1] == '_' && input[i + 2] == '_')) {
                const char delim = input[i];
                const size_t close_pos = findClosingDelim(delim, 3, i + 3, delim == '_');
                if (close_pos != std::string::npos) {
                    out.append("<bi>");
                    out.append(input, i + 3, close_pos - (i + 3));
                    out.append("</bi>");
                    i = close_pos + 3;
                    continue;
                }
                while (i < len && input[i] == delim) out.push_back(input[i++]);
                continue;
            }

            // Double delimiter: **...** or __...__ (Bold)
            if ((input[i] == '*' && i + 1 < len && input[i + 1] == '*') ||
                (input[i] == '_' && i + 1 < len && input[i + 1] == '_')) {
                const char delim = input[i];
                const size_t close_pos = findClosingDelim(delim, 2, i + 2, delim == '_');
                if (close_pos != std::string::npos) {
                    out.append("<b>");
                    out.append(input, i + 2, close_pos - (i + 2));
                    out.append("</b>");
                    i = close_pos + 2;
                    continue;
                }
                while (i < len && input[i] == delim) out.push_back(input[i++]);
                continue;
            }

            // Single delimiter: *...* or _..._ (Italic)
            if (input[i] == '*' || input[i] == '_') {
                const char delim = input[i];
                const size_t close_pos = findClosingDelim(delim, 1, i + 1, delim == '_');
                if (close_pos != std::string::npos) {
                    out.append("<i>");
                    out.append(input, i + 1, close_pos - (i + 1));
                    out.append("</i>");
                    i = close_pos + 1;
                    continue;
                }
            }

            out.push_back(input[i++]);
        }

        return out;
    }

    /** Recursively renders text containing embedded inline XML/HTML tags with full nested styling */
    inline void RenderInlineTaggedText(const std::string& input_text, const MarkdownConfig* config) {
        const MarkdownConfig* eff_cfg = config ? config : (GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig());
        const bool allow_wrap = !(eff_cfg && eff_cfg->wrapWidth < 0.0f);
        const float cfg_wrap_w = eff_cfg ? eff_cfg->wrapWidth : 0.0f;

        std::string preprocessed_icons;
        const std::string& icon_ready = PreprocessMarkdownIconsAndShortcodes(input_text.c_str(), input_text.length(), preprocessed_icons)
                                            ? preprocessed_icons
                                            : input_text;
        std::string text = (icon_ready.find('*') != std::string::npos || icon_ready.find('_') != std::string::npos ||
                            icon_ready.find('~') != std::string::npos || icon_ready.find('+') != std::string::npos ||
                            icon_ready.find('`') != std::string::npos)
                           ? ExpandInlineMarkdownEmphasisToTags(icon_ready)
                           : icon_ready;

        // Word-by-word inline plain text emitter: ensures plain text following inline capsules
        // (<code>, <key>, <badge>, <pill>, etc.) breaks cleanly back to the paragraph's left margin
        // instead of collapsing into a narrow vertical column at the post-SameLine() X position.
        auto emitPlainSegment = [&](const std::string& seg, bool& first) {
            if (seg.empty()) return;
            if (!allow_wrap) {
                if (!first) ImGui::SameLine(0.0f, 0.0f);
                MarkdownDetail::RenderTextWithSearchHighlight(seg.c_str(), seg.c_str() + seg.size());
                first = false;
                return;
            }

            size_t i = 0;
            const size_t n = seg.size();
            while (i < n) {
                if (seg[i] == '\n') {
                    ImGui::NewLine();
                    MarkdownDetail::PrepareLineStartForFloats();
                    first = true;
                    ++i;
                    continue;
                }
                if (seg[i] == '\r') {
                    ++i;
                    continue;
                }

                // Emit whitespace runs inline without ever forcing a blank wrapped line
                if (seg[i] == ' ' || seg[i] == '\t') {
                    size_t ws_start = i;
                    while (i < n && (seg[i] == ' ' || seg[i] == '\t')) ++i;
                    if (!first) {
                        ImGui::SameLine(0.0f, 0.0f);
                        float lineStartX = 0.0f, avail = 0.0f;
                        MarkdownDetail::ResolveLineFloatGeometry(cfg_wrap_w, lineStartX, avail);
                        const float ws_w = ImGui::CalcTextSize(seg.c_str() + ws_start, seg.c_str() + i).x;
                        if ((ImGui::GetCursorScreenPos().x - lineStartX) > 1.0f && ws_w <= avail + 0.5f) {
                            ImGui::PushTextWrapPos(-1.0f);
                            MarkdownDetail::RenderTextWithSearchHighlight(seg.c_str() + ws_start, seg.c_str() + i);
                            ImGui::PopTextWrapPos();
                        }
                    } else {
                        ImGui::PushTextWrapPos(-1.0f);
                        MarkdownDetail::RenderTextWithSearchHighlight(seg.c_str() + ws_start, seg.c_str() + i);
                        ImGui::PopTextWrapPos();
                        first = false;
                    }
                    continue;
                }

                // Emit non-whitespace word token, wrapping cleanly to paragraph left margin if it overflows
                size_t w_start = i;
                while (i < n && seg[i] != ' ' && seg[i] != '\t' && seg[i] != '\n' && seg[i] != '\r') ++i;
                const float tok_w = ImGui::CalcTextSize(seg.c_str() + w_start, seg.c_str() + i).x;
                if (!first) {
                    ImGui::SameLine(0.0f, 0.0f);
                }
                float lineStartX = 0.0f, avail = 0.0f;
                MarkdownDetail::ResolveLineFloatGeometry(cfg_wrap_w, lineStartX, avail);
                const float cursorX = ImGui::GetCursorScreenPos().x;
                if ((cursorX - lineStartX) > 2.0f && tok_w > avail + 0.5f) {
                    ImGui::NewLine();
                    MarkdownDetail::PrepareLineStartForFloats();
                }
                ImGui::PushTextWrapPos(-1.0f);
                MarkdownDetail::RenderTextWithSearchHighlight(seg.c_str() + w_start, seg.c_str() + i);
                ImGui::PopTextWrapPos();
                first = false;
            }
        };

        if (text.find('<') == std::string::npos) {
            bool first = true;
            emitPlainSegment(text, first);
            return;
        }

        size_t pos = 0;
        size_t len = text.length();
        auto& tags = GetCustomMarkdownTags();
        bool first = true;

        while (pos < len) {
            size_t open = text.find('<', pos);
            if (open == std::string::npos) {
                std::string rem = text.substr(pos);
                emitPlainSegment(rem, first);
                break;
            }

            if (open > pos) {
                std::string pre = text.substr(pos, open - pos);
                emitPlainSegment(pre, first);
            }

            size_t close_header = text.find('>', open + 1);
            if (close_header == std::string::npos) {
                std::string rem = text.substr(open);
                emitPlainSegment(rem, first);
                break;
            }

            std::string header = text.substr(open + 1, close_header - (open + 1));
            bool isSelfClosing = (!header.empty() && header.back() == '/');
            if (isSelfClosing) {
                header.pop_back();
                while (!header.empty() && (header.back() == ' ' || header.back() == '\t')) header.pop_back();
            }

            size_t sp = header.find_first_of(" \t=");
            std::string tag_name = (sp != std::string::npos) ? header.substr(0, sp) : header;
            std::string tag_param = (sp != std::string::npos) ? header.substr(sp + 1) : "";
            for (char& c : tag_name) c = (char)tolower((unsigned char)c);

            if (isSelfClosing) {
                auto it = tags.find(tag_name);
                if (it != tags.end()) {
                    if (!first) ImGui::SameLine(0.0f, 0.0f);
                    it->second("", tag_param);
                    first = false;
                }
                pos = close_header + 1;
                continue;
            }

            std::string close_tag = "</" + tag_name + ">";
            size_t close_pos = std::string::npos;
            for (size_t k = close_header + 1; k + close_tag.length() <= len; ++k) {
                if (text[k] == '<' && text[k + 1] == '/') {
                    bool match = true;
                    for (size_t m = 0; m < tag_name.length(); ++m) {
                        if (tolower((unsigned char)text[k + 2 + m]) != tag_name[m]) {
                            match = false;
                            break;
                        }
                    }
                    if (match && text[k + 2 + tag_name.length()] == '>') {
                        close_pos = k;
                        break;
                    }
                }
            }

            if (close_pos == std::string::npos) {
                std::string chunk = text.substr(open, close_header + 1 - open);
                emitPlainSegment(chunk, first);
                pos = close_header + 1;
                continue;
            }

            std::string inner = text.substr(close_header + 1, close_pos - (close_header + 1));
            auto it = tags.find(tag_name);
            if (it != tags.end()) {
                if (!first) ImGui::SameLine(0.0f, 0.0f);
                it->second(inner, tag_param);
                first = false;
            } else {
                emitPlainSegment(inner, first);
            }
            pos = close_pos + tag_name.length() + 3;
        }
    }

#ifndef IMGEE_REGISTERED_STYLE_TAG_LOOKUP_DEFINED
#define IMGEE_REGISTERED_STYLE_TAG_LOOKUP_DEFINED
    namespace Detail {
        typedef bool (*LookupRegisteredStyleTagFn)(const char* tag_name, std::string& out_default_params);
        inline LookupRegisteredStyleTagFn& GetRegisteredStyleTagLookupHook() {
            static LookupRegisteredStyleTagFn s_Fn = nullptr;
            return s_Fn;
        }
    } // namespace Detail
#endif // IMGEE_REGISTERED_STYLE_TAG_LOOKUP_DEFINED

    inline std::unordered_map<std::string, std::string>& GetRegisteredStyleTagParams() {
        static std::unordered_map<std::string, std::string> s_StyleTagParams;
        return s_StyleTagParams;
    }

    inline bool LookupRegisteredStyleTagParamsImpl(const char* tag_name, std::string& out_default_params) {
        if (!tag_name || !*tag_name) return false;
        std::string norm_name(tag_name);
        for (char& c : norm_name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto& map = GetRegisteredStyleTagParams();
        auto it = map.find(norm_name);
        if (it == map.end()) return false;
        out_default_params = it->second;
        return true;
    }

    // Registration APIs (supporting both 2-arg parameterized and 1-arg simple callbacks):
    // Explicit host registrations always overwrite built-in default tags (such as "callout" or "blockquote").
    inline void RegisterMarkdownTag(const std::string& tag_name, std::function<void(const std::string& inner_text, const std::string& param)> callback) {
        std::string norm_name = tag_name;
        for (char& c : norm_name) c = (char)tolower((unsigned char)c);
        GetCustomMarkdownTags()[norm_name] = callback;
        GetRegisteredStyleTagParams().erase(norm_name);
    }

    inline void RegisterMarkdownTag(const std::string& tag_name, std::function<void(const std::string& inner_text)> callback) {
        RegisterMarkdownTag(tag_name, [callback](const std::string& text, const std::string&) {
            callback(text);
        });
    }

    // Backward-compatibility aliases
    inline void RegisterMarkdownWidget(const std::string& tag_name, std::function<void(const std::string& inner_text, const std::string& param)> callback) {
        RegisterMarkdownTag(tag_name, callback);
    }
    inline void RegisterMarkdownWidget(const std::string& tag_name, std::function<void(const std::string& inner_text)> callback) {
        RegisterMarkdownTag(tag_name, callback);
    }

    // Declarative style tag registration: combines colors, fonts, emphasis, and backgrounds into a reusable semantic tag.
    // Registered style tags are also exposed to ImGui::StyledText / StyledTextWrapped via an order-independent hook.
    // Examples:
    //   RegisterMarkdownStyleTag("cam", "green bold mono");
    //   RegisterMarkdownStyleTag("opt", "gold mono bg=#332a00");
    inline void RegisterMarkdownStyleTag(const std::string& tag_name, const std::string& default_style_params) {
        RegisterMarkdownTag(tag_name, [default_style_params](const std::string& inner_text, const std::string& param) {
            std::string combined = default_style_params;
            if (!param.empty()) {
                combined += " " + param;
            }
            auto& tags = GetCustomMarkdownTags();
            auto it = tags.find("style");
            if (it != tags.end()) {
                it->second(inner_text, combined);
            }
        });
        std::string norm_name = tag_name;
        for (char& c : norm_name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        GetRegisteredStyleTagParams()[norm_name] = default_style_params;
        Detail::GetRegisteredStyleTagLookupHook() = &LookupRegisteredStyleTagParamsImpl;
    }

    // Declarative markdown template/alias tag registration: expands any arbitrary markdown or XML string template.
    // %s is replaced by the inner text anywhere in the template (can appear multiple times).
    // Examples:
    //   RegisterMarkdownTagAlias("cam", "<style green bold mono>%s</style>");
    //   RegisterMarkdownTagAlias("axis", "**Axis: <style green bold>%s</style>**");
    inline void RegisterMarkdownTagAlias(const std::string& tag_name, const std::string& format_template) {
        RegisterMarkdownTag(tag_name, [format_template](const std::string& inner_text, const std::string& /*param*/) {
            std::string expanded = format_template;
            size_t pos = 0;
            while ((pos = expanded.find("%s", pos)) != std::string::npos) {
                expanded.replace(pos, 2, inner_text);
                pos += inner_text.length();
            }
            const MarkdownConfig* config = GetActiveMarkdownConfig() ? GetActiveMarkdownConfig() : GetDefaultMarkdownConfig();
            RenderInlineTaggedText(expanded, config);
        });
    }

    // 4. Core Markdown Extension Engine (Unified Single-Pass Pipeline)
    inline void ResolveMarkdownConfigFonts(MarkdownConfig& cfg) {
        // 1. Inherit any unset font slots from GetDefaultMarkdownConfig()
        const MarkdownConfig* def = GetDefaultMarkdownConfig();
        if (def && def != &cfg) {
            if (!cfg.regularFont)    cfg.regularFont    = def->regularFont;
            if (!cfg.boldFont)       cfg.boldFont       = def->boldFont;
            if (!cfg.italicFont)     cfg.italicFont     = def->italicFont;
            if (!cfg.boldItalicFont) cfg.boldItalicFont = def->boldItalicFont;
            if (!cfg.monoFont)       cfg.monoFont       = def->monoFont;
            if (!cfg.h1Font)         cfg.h1Font         = def->h1Font;
            if (!cfg.h2Font)         cfg.h2Font         = def->h2Font;
            if (!cfg.h3Font)         cfg.h3Font         = def->h3Font;
            for (int hi = 0; hi < MarkdownConfig::NUMHEADINGS; ++hi) {
                if (!cfg.headingFormats[hi].font) {
                    cfg.headingFormats[hi].font = def->headingFormats[hi].font;
                }
                if (cfg.headingFormats[hi].scale <= 0.0f && def->headingFormats[hi].scale > 0.0f) {
                    cfg.headingFormats[hi].scale = def->headingFormats[hi].scale;
                }
                if (cfg.headingFormats[hi].spaceBefore < 0.0f && def->headingFormats[hi].spaceBefore >= 0.0f) {
                    cfg.headingFormats[hi].spaceBefore = def->headingFormats[hi].spaceBefore;
                }
            }
        }
        // 2. Auto-wire remaining unset font slots from ImFontRole when Typography is enabled
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        ImFont* ambient = ImGui::GetCurrentContext() ? ImGui::GetFont() : nullptr;
        auto resolveRole = [&](ImFontRole role) -> ImFont* {
            ImFont* explicit_slot = Detail::GetFontRoleSlot(role);
            if (explicit_slot) return explicit_slot;
            ImFont* resolved = ImGui::GetFont(role);
            if (role == ImFontRole::Regular) return resolved;
            return (resolved && resolved != ambient) ? resolved : nullptr;
        };
        if (!cfg.regularFont)    cfg.regularFont    = resolveRole(ImFontRole::Regular);
        if (!cfg.boldFont)       cfg.boldFont       = resolveRole(ImFontRole::Bold);
        if (!cfg.italicFont)     cfg.italicFont     = resolveRole(ImFontRole::Italic);
        if (!cfg.boldItalicFont) cfg.boldItalicFont = resolveRole(ImFontRole::BoldItalic);
        if (!cfg.monoFont)       cfg.monoFont       = resolveRole(ImFontRole::Monospace);
        if (!cfg.h1Font && cfg.headingFormats[0].scale <= 0.0f) cfg.h1Font = resolveRole(ImFontRole::Heading1);
        if (!cfg.h2Font && cfg.headingFormats[1].scale <= 0.0f) cfg.h2Font = resolveRole(ImFontRole::Heading2);
        if (!cfg.h3Font && cfg.headingFormats[2].scale <= 0.0f) cfg.h3Font = resolveRole(ImFontRole::Heading3);
        if (!cfg.headingFormats[0].font && cfg.h1Font) cfg.headingFormats[0].font = cfg.h1Font;
        if (!cfg.headingFormats[1].font && cfg.h2Font) cfg.headingFormats[1].font = cfg.h2Font;
        if (!cfg.headingFormats[2].font && cfg.h3Font) cfg.headingFormats[2].font = cfg.h3Font;
#endif
    }

    namespace MarkdownExtDetail {
        inline void HashPreprocessInput(const char* data, size_t len, uint64_t& out_h1, uint64_t& out_h2) {
            uint64_t h1 = 14695981039346656037ull;
            uint64_t h2 = 0x9e3779b97f4a7c15ull ^ static_cast<uint64_t>(len);
            if (data) {
                for (size_t i = 0; i < len; ++i) {
                    const uint64_t b = static_cast<uint64_t>(static_cast<unsigned char>(data[i]));
                    h1 ^= b;
                    h1 *= 1099511628211ull;
                    h2 = (h2 * 1315423911ull) ^ (b + (h2 >> 17));
                }
            }
            out_h1 = h1;
            out_h2 = h2;
        }

        inline uint32_t ComputePreprocessFlags(const MarkdownConfig* cfg) {
            uint32_t flags = 0u;
            if (cfg && cfg->emphasisChars && std::strchr(cfg->emphasisChars, '>') != nullptr) {
                flags |= 1u;
            }
#if defined(CONTRIB_HAS_ICONS)
            flags |= 2u;
#endif
#if defined(IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED)
            flags ^= (Detail::GetNamedTextureResolverEpoch() << 4);
#endif
            return flags;
        }

        inline bool RunPreprocessPasses(const char* src, size_t len, const MarkdownConfig* cfg, std::string& out) {
            out.clear();
            if (!src || len == 0) return false;

            std::string processed_quotes;
            const bool has_quotes = PreprocessMarkdownBlockquotesAndAlerts(src, len, processed_quotes, cfg);
            const char* text_q = has_quotes ? processed_quotes.c_str() : src;
            const size_t len_q = has_quotes ? processed_quotes.length() : len;

            std::string processed_center;
            const bool has_blocks = PreprocessMarkdownCenteredBlocks(text_q, len_q, processed_center);
            const char* text_mid = has_blocks ? processed_center.c_str() : text_q;
            const size_t len_mid = has_blocks ? processed_center.length() : len_q;

            std::string processed_icons;
            const bool has_icons = PreprocessMarkdownIconsAndShortcodes(text_mid, len_mid, processed_icons);
            if (has_icons) {
                out = std::move(processed_icons);
                return true;
            }
            if (has_blocks) {
                out = std::move(processed_center);
                return true;
            }
            if (has_quotes) {
                out = std::move(processed_quotes);
                return true;
            }
            return false;
        }

        struct PreprocessCacheEntry {
            uint64_t    hash1     = 0;
            uint64_t    hash2     = 0;
            size_t      len       = 0;
            uint32_t    flags     = 0;
            uint64_t    stamp     = 0;
            int         pin_count = 0;
            bool        valid     = false;
            bool        modified  = false;
            std::string output;
        };

        struct PreprocessCache {
            static constexpr size_t CAPACITY        = 8;
            static constexpr size_t MAX_CACHE_BYTES = 2u * 1024u * 1024u;
            PreprocessCacheEntry entries[CAPACITY];
            uint64_t             clock = 0;
        };

        inline PreprocessCache& GetPreprocessCache() {
            static PreprocessCache s_Cache;
            return s_Cache;
        }

        struct ScopedCacheEntryPin {
            PreprocessCacheEntry* entry = nullptr;
            explicit ScopedCacheEntryPin(PreprocessCacheEntry* e) : entry(e) {
                if (entry) ++entry->pin_count;
            }
            ~ScopedCacheEntryPin() {
                if (entry && entry->pin_count > 0) --entry->pin_count;
            }
        };
    } // namespace MarkdownExtDetail

    inline bool PreprocessMarkdownExt(const char* src, size_t len, const MarkdownConfig& cfg, std::string& out) {
        if (!src || len == 0) {
            out.clear();
            return false;
        }
        const bool modified = MarkdownExtDetail::RunPreprocessPasses(src, len, &cfg, out);
        if (!modified) {
            out.assign(src, len);
        }
        return modified;
    }

    inline void RenderPreprocessedMarkdownExt(const char* text, size_t len, const MarkdownConfig* config_override, bool create_float_scope) {
        if (!text) return;
        const MarkdownConfig* config = config_override ? config_override : GetDefaultMarkdownConfig();
        static const MarkdownConfig s_FallbackConfig;
        if (!config) {
            config = &s_FallbackConfig;
        }

        MarkdownConfig local_config = *config;
        ResolveMarkdownConfigFonts(local_config);

        const MarkdownConfig* prev_active = GetActiveMarkdownConfig();
        GetActiveMarkdownConfig() = &local_config;

        local_config.tagCallback = [](const MarkdownTagData& data) {
            std::string tag_name(data.tagName, data.tagNameLength);
            for (char& c : tag_name) c = (char)tolower((unsigned char)c);
            std::string tag_param(data.tagParam ? data.tagParam : "", data.tagParamLength);
            std::string inner_text(data.innerText, data.innerTextLength);

            const MarkdownConfig* prev = GetActiveMarkdownConfig();
            if (data.config) GetActiveMarkdownConfig() = data.config;

            auto& tags = GetCustomMarkdownTags();
            auto it = tags.find(tag_name);
            if (it != tags.end()) {
                it->second(inner_text, tag_param);
            } else {
                MarkdownDetail::RenderTextWithSearchHighlight(inner_text.c_str(), inner_text.c_str() + inner_text.size());
            }

            GetActiveMarkdownConfig() = prev;
        };

        MarkdownDetail::RenderInternal(text, len, local_config, create_float_scope);

        GetActiveMarkdownConfig() = prev_active;
    }

    inline void MarkdownExt(const char* markdown_text, size_t markdown_len, const MarkdownConfig* config_override, bool create_float_scope) {
        if (!markdown_text) return;
        const MarkdownConfig* config = config_override ? config_override : GetDefaultMarkdownConfig();
        static const MarkdownConfig s_FallbackConfig;
        if (!config) {
            config = &s_FallbackConfig;
        }

        if (markdown_len <= MarkdownExtDetail::PreprocessCache::MAX_CACHE_BYTES) {
            uint64_t h1 = 0, h2 = 0;
            MarkdownExtDetail::HashPreprocessInput(markdown_text, markdown_len, h1, h2);
            const uint32_t flags = MarkdownExtDetail::ComputePreprocessFlags(config);

            auto& cache = MarkdownExtDetail::GetPreprocessCache();
            MarkdownExtDetail::PreprocessCacheEntry* hit = nullptr;
            for (size_t i = 0; i < MarkdownExtDetail::PreprocessCache::CAPACITY; ++i) {
                auto& e = cache.entries[i];
                if (e.valid && e.len == markdown_len && e.flags == flags && e.hash1 == h1 && e.hash2 == h2) {
                    e.stamp = ++cache.clock;
                    hit = &e;
                    break;
                }
            }

            if (!hit) {
                MarkdownExtDetail::PreprocessCacheEntry* victim = nullptr;
                for (size_t i = 0; i < MarkdownExtDetail::PreprocessCache::CAPACITY; ++i) {
                    auto& e = cache.entries[i];
                    if (e.pin_count > 0) continue;
                    if (!e.valid) {
                        victim = &e;
                        break;
                    }
                    if (!victim || e.stamp < victim->stamp) {
                        victim = &e;
                    }
                }
                if (victim) {
                    victim->valid    = false;
                    victim->modified = MarkdownExtDetail::RunPreprocessPasses(markdown_text, markdown_len, config, victim->output);
                    victim->hash1    = h1;
                    victim->hash2    = h2;
                    victim->len      = markdown_len;
                    victim->flags    = flags;
                    victim->stamp    = ++cache.clock;
                    victim->valid    = true;
                    hit = victim;
                }
            }

            if (hit) {
                MarkdownExtDetail::ScopedCacheEntryPin pin(hit);
                const char* actual_text = hit->modified ? hit->output.c_str() : markdown_text;
                const size_t actual_len = hit->modified ? hit->output.size()  : markdown_len;
                RenderPreprocessedMarkdownExt(actual_text, actual_len, config, create_float_scope);
                return;
            }
        }

        std::string processed_fallback;
        const bool modified = MarkdownExtDetail::RunPreprocessPasses(markdown_text, markdown_len, config, processed_fallback);
        const char* actual_text = modified ? processed_fallback.c_str() : markdown_text;
        const size_t actual_len = modified ? processed_fallback.size()  : markdown_len;
        RenderPreprocessedMarkdownExt(actual_text, actual_len, config, create_float_scope);
    }

    inline void MarkdownExt(const std::string& markdown_text, const MarkdownConfig* config_override, bool create_float_scope) {
        MarkdownExt(markdown_text.c_str(), markdown_text.length(), config_override, create_float_scope);
    }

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

    namespace Markdown {

        using Config = MarkdownConfig;

        // Tag registration convenience aliases
        inline void RegisterTag(const std::string& tag_name, std::function<void(const std::string& inner_text, const std::string& param)> callback) {
            RegisterMarkdownTag(tag_name, callback);
        }
        inline void RegisterTag(const std::string& tag_name, std::function<void(const std::string& inner_text)> callback) {
            RegisterMarkdownTag(tag_name, callback);
        }
        inline void RegisterStyleTag(const std::string& tag_name, const std::string& default_style_params) {
            RegisterMarkdownStyleTag(tag_name, default_style_params);
        }
        inline void RegisterTagAlias(const std::string& tag_name, const std::string& format_template) {
            RegisterMarkdownTagAlias(tag_name, format_template);
        }

        namespace Detail {
            inline void RenderWithWrapMode(const char* text, size_t len, float default_wrap_width, const MarkdownConfig* config_override) {
                if (!text) return;
                const MarkdownConfig* base = config_override ? config_override : GetDefaultMarkdownConfig();
                static const MarkdownConfig s_FallbackConfig;
                if (!base) {
                    base = &s_FallbackConfig;
                }
                MarkdownConfig local_cfg = *base;
                // If config_override explicitly specifies a positive wrapWidth, honor it unless default_wrap_width > 0.0f:
                if (default_wrap_width > 0.0f) {
                    local_cfg.wrapWidth = default_wrap_width;
                } else if (!config_override || config_override->wrapWidth == 0.0f) {
                    if (ImGui::GetCurrentWindow() && ImGui::GetCurrentWindow()->DC.TextWrapPos >= 0.0f) {
                        // Honor active ImGui::PushTextWrapPos() stack for both MD::Text and MD::TextWrapped
                        // (falling back to default_wrap_width whenever no wrap pos is pushed):
                        float wp = ImGui::GetCurrentWindow()->DC.TextWrapPos;
                        local_cfg.wrapWidth = (wp == 0.0f) ? 0.0f : ImMax(10.0f, wp - ImGui::GetCursorPos().x);
                    } else {
                        local_cfg.wrapWidth = default_wrap_width;
                    }
                }
                ImGui::BeginGroup();
                MarkdownExt(text, len, &local_cfg);
                ImGui::EndGroup();
            }
        } // namespace Detail

        // -------------------------------------------------------------------------
        // Standard Widget API (mirroring standard ImGui vocabulary)
        // -------------------------------------------------------------------------
        // - MD::TextUnformatted / MD::Text: Do NOT auto-wrap by default (wrapWidth = -1.0f,
        //   single line per '\n') unless an explicit wrap_width > 0.0f, wrap_size.x > 0.0f,
        //   or config_override->wrapWidth > 0.0f is supplied.
        // - MD::TextWrapped: Automatically wraps to GetContentRegionAvail().x (wrapWidth = 0.0f),
        //   or to an explicit wrap_width / wrap_size.x if supplied.

        inline void TextUnformatted(const char* text, const char* text_end = nullptr, const MarkdownConfig* config_override = nullptr) {
            if (!text) return;
            size_t len = text_end ? (size_t)(text_end - text) : std::strlen(text);
            Detail::RenderWithWrapMode(text, len, -1.0f, config_override);
        }

        inline void TextUnformatted(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), -1.0f, config_override);
        }

        inline void Text(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), -1.0f, config_override);
        }

        inline void Text(const std::string& markdown_text, float wrap_width, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), (wrap_width > 0.0f) ? wrap_width : -1.0f, config_override);
        }

        inline void Text(const std::string& markdown_text, const ImVec2& wrap_size, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), (wrap_size.x > 0.0f) ? wrap_size.x : -1.0f, config_override);
        }

        inline void TextWrapped(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), 0.0f, config_override);
        }

        inline void TextWrapped(const std::string& markdown_text, float wrap_width, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), (wrap_width > 0.0f) ? wrap_width : 0.0f, config_override);
        }

        inline void TextWrapped(const std::string& markdown_text, const ImVec2& wrap_size, const MarkdownConfig* config_override = nullptr) {
            Detail::RenderWithWrapMode(markdown_text.c_str(), markdown_text.length(), (wrap_size.x > 0.0f) ? wrap_size.x : 0.0f, config_override);
        }

        // Clickable Markdown Text Links (shows Hand cursor on hover; toggles TimedTooltip on click
        // unless the return value is tested in an `if (...)` block):
        inline LinkClickResult TextUnformattedLink(const char* text, const char* text_end = nullptr, const MarkdownConfig* config_override = nullptr) {
            TextUnformatted(text, text_end, config_override);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            bool clicked = ImGui::IsItemClicked();
            ImGui::Detail::RegisterItemTooltipToggle(true);
            return LinkClickResult(clicked);
        }

        inline LinkClickResult TextUnformattedLink(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            return TextUnformattedLink(markdown_text.c_str(), markdown_text.c_str() + markdown_text.length(), config_override);
        }

#pragma push_macro("TextLink")
#undef TextLink
        inline LinkClickResult TextLink(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            Text(markdown_text, config_override);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            bool clicked = ImGui::IsItemClicked();
            ImGui::Detail::RegisterItemTooltipToggle(true);
            return LinkClickResult(clicked);
        }

        inline LinkClickResult TextLink(const std::string& markdown_text, float wrap_width, const MarkdownConfig* config_override = nullptr) {
            Text(markdown_text, wrap_width, config_override);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            bool clicked = ImGui::IsItemClicked();
            ImGui::Detail::RegisterItemTooltipToggle(true);
            return LinkClickResult(clicked);
        }

        inline LinkClickResult TextLink(const std::string& markdown_text, const ImVec2& wrap_size, const MarkdownConfig* config_override = nullptr) {
            return TextLink(markdown_text, wrap_size.x, config_override);
        }

        inline LinkClickResult TextLinkContrib(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            return TextLink(markdown_text, config_override);
        }

        inline LinkClickResult TextLinkContrib(const std::string& markdown_text, float wrap_width, const MarkdownConfig* config_override = nullptr) {
            return TextLink(markdown_text, wrap_width, config_override);
        }

        inline LinkClickResult TextLinkContrib(const std::string& markdown_text, const ImVec2& wrap_size, const MarkdownConfig* config_override = nullptr) {
            return TextLink(markdown_text, wrap_size.x, config_override);
        }
#pragma pop_macro("TextLink")

        inline LinkClickResult TextWrappedLink(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            TextWrapped(markdown_text, config_override);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            bool clicked = ImGui::IsItemClicked();
            ImGui::Detail::RegisterItemTooltipToggle(true);
            return LinkClickResult(clicked);
        }

        inline LinkClickResult TextWrappedLink(const std::string& markdown_text, float wrap_width, const MarkdownConfig* config_override = nullptr) {
            TextWrapped(markdown_text, wrap_width, config_override);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
            bool clicked = ImGui::IsItemClicked();
            ImGui::Detail::RegisterItemTooltipToggle(true);
            return LinkClickResult(clicked);
        }

        inline LinkClickResult TextWrappedLink(const std::string& markdown_text, const ImVec2& wrap_size, const MarkdownConfig* config_override = nullptr) {
            return TextWrappedLink(markdown_text, wrap_size.x, config_override);
        }

        // Backward-compatibility and convenience aliases
        inline void TextMD(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            Text(markdown_text, config_override);
        }

#if !defined(CONTRIB_DISABLE_TEXT_WRAPPED_MD) && !defined(IMGUI_DISABLE_TEXT_WRAPPED_MD) && !defined(CONTRIB_DISABLE_TEXTWRAPPEDMD)
        inline void TextWrappedMD(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
            TextWrapped(markdown_text, config_override);
        }
#endif

        // -------------------------------------------------------------------------
        // Layout Calculation API
        // -------------------------------------------------------------------------

        // Mathematically calculates the exact ImVec2 dimensions of a parsed markdown string 
        // WITHOUT rendering it to the screen. Perfect for pre-calculating X-Plane OS window boundaries!
        inline ImVec2 CalcMarkdownSize(ImGuiID hash_id, int pass, const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            (void)hash_id;
            ImVec2 calculated_size(0, 0);

            // Save ambient context font metrics and tooltip click-toggle state so dry-run measurement cannot leak side effects
            float saved_font_size = GImGui ? GImGui->FontSize : 14.0f;
            float saved_drawlist_size = GImGui ? GImGui->DrawListSharedData.FontSize : 14.0f;
            float saved_win_scale = (GImGui && GImGui->CurrentWindow) ? GImGui->CurrentWindow->FontWindowScale : 1.0f;
            float caller_scale = ImGui::GetFontScale(false);
            ImFont* saved_font = GImGui ? GImGui->Font : nullptr;
            const ImGui::Detail::LinkClickToggleState saved_toggle_state = ImGui::Detail::GetLinkClickToggleState();
            
            // Use static measurement window IDs so we NEVER create zombie windows or leak into g.WindowsFocusOrder!
            static const char* s_measure_windows[4] = {
                "##md_measure_0", "##md_measure_1", "##md_measure_2", "##md_measure_3"
            };
            const char* measure_name = s_measure_windows[pass & 3];
            
            float effective_scale = (font_scale > 0.0f)
                                        ? font_scale
                                        : ((caller_scale > 0.0f) ? caller_scale : ((saved_win_scale > 0.0f) ? saved_win_scale : 1.0f));
            float s = effective_scale;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * s, 0.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f * s, 1.0f * s));
            ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 20.0f * s);
            
            ImGui::SetNextWindowPos(ImVec2(-10000.0f, -10000.0f));
            ImGui::Begin(measure_name, nullptr, ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground);
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            if (ImGuiWindow* m_win = ImGui::GetCurrentWindow()) {
                m_win->HiddenFramesCannotSkipItems = 2;
                m_win->SkipItems = false;
            }
#endif
            ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
            // Keep outer measurement window at 1.0x so child window scale never compounds
            // (Dear ImGui multiplies child FontWindowScale by parent FontWindowScale).
            ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        
            const MarkdownConfig* default_cfg = GetDefaultMarkdownConfig();
            MarkdownConfig measure_cfg = md_config ? *md_config : (default_cfg ? *default_cfg : MarkdownConfig{});
            if (wrap_width > 0.0f) {
                measure_cfg.wrapWidth = wrap_width;
            } else if (wrap_width < 0.0f) {
                measure_cfg.wrapWidth = -1.0f;
            } else if (!md_config) {
                measure_cfg.wrapWidth = 0.0f;
            }

            // Feed it a massive constraint if 0.0f so it doesn't word-wrap infinitely to 1 char.
            // For wrap_width > 0, make child_width generous so the measurement harness never clips text!
            float child_width = (wrap_width > 0.0f) ? (wrap_width + 100.0f * s) : 99999.0f;
            // Pass 10000.0f Y to ensure we never clip vertically during the dry run.
            // We MUST NOT pass AlwaysAutoResize, or it will infinitely expand X and never word-wrap!
#if IMGUI_VERSION_NUM >= 18989
            ImGui::BeginChild("##md_measure_child", ImVec2(child_width, 10000.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
#else
            ImGui::BeginChild("##md_measure_child", ImVec2(child_width, 10000.0f), false, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
#endif
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
            if (ImGuiWindow* m_child = ImGui::GetCurrentWindow()) {
                m_child->HiddenFramesCannotSkipItems = 2;
                m_child->SkipItems = false;
            }
#endif
            ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
            ImGui::ImGeeCompat::SetWindowFontScale(effective_scale);

            // Prevent pre-1.89 ImGui (e.g. v1.84.2 / v1.87WIP) from intersecting the offscreen
            // (-10000, -10000) measurement child's ClipRect with the visible viewport, which
            // otherwise marks table columns IsVisibleX=false and skips cell measurement on Pass 2+.
            const ImVec2 mc_pos = ImGui::GetWindowPos();
            ImGui::PushClipRect(mc_pos, ImVec2(mc_pos.x + child_width, mc_pos.y + 10000.0f), false);

            ImGui::BeginGroup();
            if (hash_id != 0) {
                ImGui::PushID(static_cast<int>(hash_id));
            }
            MarkdownExt(markdown_text, &measure_cfg);
            if (hash_id != 0) {
                ImGui::PopID();
            }
            ImGui::EndGroup();

            ImGui::PopClipRect();

            calculated_size = ImGui::GetItemRectSize();
        
            ImGui::EndChild();
            ImGui::End();
            ImGui::PopStyleVar(3);

            // Restore ambient context font metrics completely
            if (GImGui) {
                GImGui->FontSize = saved_font_size;
                GImGui->DrawListSharedData.FontSize = saved_drawlist_size;
                if (GImGui->CurrentWindow) {
                    GImGui->CurrentWindow->FontWindowScale = saved_win_scale;
                }
                if (saved_font && saved_font != GImGui->Font) {
                    GImGui->Font = saved_font;
                }
            }
            ImGui::Detail::GetLinkClickToggleState() = saved_toggle_state;
        
            return calculated_size;
        }

        inline ImVec2 CalcSize(ImGuiID hash_id, int pass, const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(hash_id, pass, markdown_text, wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcTextSize(ImGuiID hash_id, int pass, const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(hash_id, pass, markdown_text, wrap_width, font_scale, md_config);
        }

        // Convenient Dear ImGui-style overloads without internal hash_id / pass arguments:
        inline ImVec2 CalcMarkdownSize(const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, markdown_text, wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcMarkdownSize(const char* markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, std::string(markdown_text ? markdown_text : ""), wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcSize(const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, markdown_text, wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcSize(const char* markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, std::string(markdown_text ? markdown_text : ""), wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcTextSize(const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, markdown_text, wrap_width, font_scale, md_config);
        }

        inline ImVec2 CalcTextSize(const char* markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
            return CalcMarkdownSize(0, 0, std::string(markdown_text ? markdown_text : ""), wrap_width, font_scale, md_config);
        }

        namespace Detail {
            inline void RenderMarkdownOverlayPreservingDC(const ImVec2& screen_pos, const std::string& md_text) {
                if (md_text.empty()) return;
                ImGuiWindow* window = ImGui::GetCurrentWindow();
                if (!window) return;

                const ImVec2 saved_cursor_pos            = window->DC.CursorPos;
                const ImVec2 saved_cursor_pos_prev_line  = window->DC.CursorPosPrevLine;
                const ImVec2 saved_cursor_max_pos        = window->DC.CursorMaxPos;
                const ImVec2 saved_curr_line_size        = window->DC.CurrLineSize;
                const ImVec2 saved_prev_line_size        = window->DC.PrevLineSize;
                const float  saved_curr_line_base_offset = window->DC.CurrLineTextBaseOffset;
                const float  saved_prev_line_base_offset = window->DC.PrevLineTextBaseOffset;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                const bool   saved_is_same_line          = window->DC.IsSameLine;
                const bool   saved_is_set_pos            = window->DC.IsSetPos;
#endif
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM >= 18400)
                const ImGuiLastItemData saved_last_item  = GImGui->LastItemData;
#else
                const ImGuiID              saved_last_id   = window->DC.LastItemId;
                const ImGuiItemStatusFlags saved_last_st   = window->DC.LastItemStatusFlags;
                const ImRect               saved_last_rect = window->DC.LastItemRect;
#endif
                const ImGui::Detail::LinkClickToggleState saved_toggle_state = ImGui::Detail::GetLinkClickToggleState();

                const MarkdownConfig* base_cfg = GetDefaultMarkdownConfig();
                MarkdownConfig nowrap_cfg = base_cfg ? *base_cfg : MarkdownConfig{};
                nowrap_cfg.wrapWidth = -1.0f;

                ImGui::SetCursorScreenPos(screen_pos);
                Markdown::TextUnformatted(md_text, &nowrap_cfg);

                window->DC.CursorPos              = saved_cursor_pos;
                window->DC.CursorPosPrevLine      = saved_cursor_pos_prev_line;
                window->DC.CursorMaxPos           = saved_cursor_max_pos;
                window->DC.CurrLineSize           = saved_curr_line_size;
                window->DC.PrevLineSize           = saved_prev_line_size;
                window->DC.CurrLineTextBaseOffset = saved_curr_line_base_offset;
                window->DC.PrevLineTextBaseOffset = saved_prev_line_base_offset;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                window->DC.IsSameLine             = saved_is_same_line;
                window->DC.IsSetPos               = saved_is_set_pos;
#endif
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM >= 18400)
                GImGui->LastItemData              = saved_last_item;
#else
                window->DC.LastItemId             = saved_last_id;
                window->DC.LastItemStatusFlags    = saved_last_st;
                window->DC.LastItemRect           = saved_last_rect;
#endif
                ImGui::Detail::GetLinkClickToggleState() = saved_toggle_state;
            }
        } // namespace Detail

        /// Renders an interactive Dear ImGui push button supporting procedural vector icons,
        /// pills, badges, rich Markdown formatting, Unicode glyphs, hand cursor on hover,
        /// and optional rich Markdown tooltips.
        ///
        /// Supported syntaxes in label:
        /// - Standalone Pills/Badges: "<pill orange> :retweet: </pill>", "<badge green> OK </badge>"
        /// - Rich Markdown text: "**Bold** Label", "<col red>Warning</col>", "<code>Code</code>"
        /// - XML tags: "<icon caret-up />", "<icon undo color=#ffaa00 />", "<icon gear size=16 />"
        /// - Shortcodes: ":undo:", ":gear: Settings", ":check: OK"
        /// - Unicode glyphs: "▲##up", "↺##reset", "⚙ Settings"
        /// - Steven's macros: "#[^](ICON_CARET_UP)"
        /// - Bare icon names: "ICON_FA_UNDO", "caret-up", "undo"
        inline bool Button(const std::string& label,
                           const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                           const std::string& tooltip_markdown = "",
                           float tooltip_wrap_width = 400.0f,
                           bool tooltip_allowed = true) {
            // Separate display part and ID part
            std::string display_part = label;
            std::string id_part = label;
            size_t id_pos_triple = label.find("###");
            if (id_pos_triple != std::string::npos) {
                display_part = label.substr(0, id_pos_triple);
                id_part = label.substr(id_pos_triple + 3);
            } else {
                size_t id_pos_double = label.find("##");
                if (id_pos_double != std::string::npos) {
                    display_part = label.substr(0, id_pos_double);
                    id_part = label.substr(id_pos_double + 2);
                }
            }

            std::string trimmed_display = display_part;
            while (!trimmed_display.empty() && (trimmed_display.front() == ' ' || trimmed_display.front() == '\t')) trimmed_display.erase(0, 1);
            while (!trimmed_display.empty() && (trimmed_display.back() == ' ' || trimmed_display.back() == '\t')) trimmed_display.pop_back();

            bool is_standalone_pill = (trimmed_display.rfind("<pill", 0) == 0 || trimmed_display.rfind("<badge", 0) == 0);
            bool clicked = false;
            ImGuiID btn_id = 0;
            bool btn_hovered = false;
            bool is_handled = false;

            if (is_standalone_pill) {
                ImGui::AlignTextToFramePadding();
                ImGuiWindow* window = ImGui::GetCurrentWindow();
                const ImVec2 orig_screen_pos      = ImGui::GetCursorScreenPos();
                const ImVec2 saved_curr_line_size = window ? window->DC.CurrLineSize : ImVec2(0.0f, 0.0f);
                const float  saved_curr_base_off  = window ? window->DC.CurrLineTextBaseOffset : 0.0f;
                const ImGui::Detail::LinkClickToggleState saved_toggle_state = ImGui::Detail::GetLinkClickToggleState();

                const MarkdownConfig* base_cfg = GetDefaultMarkdownConfig();
                MarkdownConfig nowrap_cfg = base_cfg ? *base_cfg : MarkdownConfig{};
                nowrap_cfg.wrapWidth = -1.0f;
                Markdown::TextUnformatted(display_part, &nowrap_cfg);
                ImGui::Detail::GetLinkClickToggleState() = saved_toggle_state;

                ImVec2 item_sz = ImGui::GetItemRectSize();
                ImVec2 final_sz = size_arg;
                if (final_sz.x <= 0.0f) final_sz.x = item_sz.x;
                if (final_sz.y <= 0.0f) final_sz.y = ImMax(item_sz.y, ImGui::GetFrameHeight());

                ImGui::SetCursorScreenPos(orig_screen_pos);
                if (window) {
                    window->DC.CurrLineSize           = saved_curr_line_size;
                    window->DC.CurrLineTextBaseOffset = saved_curr_base_off;
                }
                std::string inv_id = "##" + (id_part.empty() ? "btn_md_pill" : id_part);
                clicked = ImGui::InvisibleButton(inv_id.c_str(), final_sz);
                btn_id = ImGui::GetItemID();
                btn_hovered = ImGui::IsItemHovered();
                if (btn_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
                is_handled = true;
            }

#if defined(CONTRIB_HAS_ICONS)
            if (!is_handled) {
                std::string preprocessed;
                bool had_preprocessing = PreprocessMarkdownIconsAndShortcodes(display_part.c_str(), display_part.length(), preprocessed);
                std::string target_display = had_preprocessing ? preprocessed : display_part;

                bool has_icon = false;
                std::string icon_name = "";
                float custom_icon_size = 0.0f;
                ImVec4 icon_color(0, 0, 0, 0);
                bool has_custom_color = false;
                std::string prefix_text = "";
                std::string suffix_text = "";

                size_t tag_start = target_display.find("<icon");
                if (tag_start != std::string::npos) {
                    size_t tag_end = target_display.find(">", tag_start);
                    if (tag_end != std::string::npos) {
                        prefix_text = target_display.substr(0, tag_start);
                        suffix_text = target_display.substr(tag_end + 1);

                        // Trim whitespace
                        while (!prefix_text.empty() && (prefix_text.front() == ' ' || prefix_text.front() == '\t')) prefix_text.erase(0, 1);
                        while (!prefix_text.empty() && (prefix_text.back() == ' ' || prefix_text.back() == '\t')) prefix_text.pop_back();
                        while (!suffix_text.empty() && (suffix_text.front() == ' ' || suffix_text.front() == '\t')) suffix_text.erase(0, 1);
                        while (!suffix_text.empty() && (suffix_text.back() == ' ' || suffix_text.back() == '\t')) suffix_text.pop_back();

                        // Use dedicated single-icon + label layout only when the icon is strictly leading or trailing
                        // and there is no second <icon> tag; otherwise fall through to full Markdown button layout.
                        if ((prefix_text.empty() || suffix_text.empty()) && suffix_text.find("<icon") == std::string::npos) {
                            has_icon = true;
                            std::string tag_body = target_display.substr(tag_start + 5, tag_end - (tag_start + 5));
                            if (!tag_body.empty() && tag_body.back() == '/') tag_body.pop_back();

                            std::istringstream iss(tag_body);
                            std::string token;
                            while (iss >> token) {
                                if (token.find("color=") == 0 || token.find("col=") == 0) {
                                    size_t eq = token.find('=');
                                    has_custom_color = ParseMarkdownColor(token.substr(eq + 1), icon_color);
                                } else if (token.find("name=") == 0 || token.find("icon=") == 0) {
                                    size_t eq = token.find('=');
                                    std::string raw_nm = token.substr(eq + 1);
                                    icon_name = (ImGui::ResolveNamedIconTexture(raw_nm.c_str(), nullptr) != (ImTextureID)0)
                                        ? raw_nm
                                        : NormalizeIconName(raw_nm.c_str());
                                } else if (token.find("size=") == 0) {
                                    size_t eq = token.find('=');
                                    custom_icon_size = (float)atof(token.substr(eq + 1).c_str());
                                } else {
                                    if (icon_name.empty() && ImGui::ResolveNamedIconTexture(token.c_str(), nullptr) != (ImTextureID)0) {
                                        icon_name = token;
                                    } else {
                                        std::string norm = NormalizeIconName(token.c_str());
                                        if (IsVectorIcon(norm.c_str()) && icon_name.empty()) {
                                            icon_name = norm;
                                        } else {
                                            ImVec4 test_c;
                                            if (ParseMarkdownColor(token, test_c) && !has_custom_color) {
                                                icon_color = test_c;
                                                has_custom_color = true;
                                            } else if (icon_name.empty()) {
                                                icon_name = token;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                } else {
                    if (ImGui::ResolveNamedIconTexture(display_part.c_str(), nullptr) != (ImTextureID)0) {
                        has_icon = true;
                        icon_name = display_part;
                    } else {
                        std::string norm = NormalizeIconName(display_part.c_str());
                        if (IsVectorIcon(norm.c_str())) {
                            has_icon = true;
                            icon_name = norm;
                        }
                    }
                }

                if (has_icon && !icon_name.empty()) {
                    ImGuiStyle& style = ImGui::GetStyle();
                    float frame_h = ImGui::GetFrameHeight();
                    float font_size = ImGui::GetFontSize();
                    float icon_sz = (custom_icon_size > 0.0f) ? custom_icon_size : std::round(font_size * 0.90f);
                    ImVec2 native_btn_tex_sz(0.0f, 0.0f);
                    const ImTextureID btn_icon_tex = ImGui::ResolveNamedIconTexture(icon_name.c_str(), &native_btn_tex_sz);
                    float icon_w = (btn_icon_tex != (ImTextureID)0 && native_btn_tex_sz.x > 0.0f && native_btn_tex_sz.y > 0.0f)
                        ? std::round(icon_sz * (native_btn_tex_sz.x / native_btn_tex_sz.y))
                        : icon_sz;

                    std::string label_text = prefix_text.empty() ? suffix_text : prefix_text;
                    bool has_text = !label_text.empty();
                    bool label_has_md = has_text && (label_text.find('<') != std::string::npos ||
                                                     label_text.find('*') != std::string::npos ||
                                                     label_text.find('_') != std::string::npos ||
                                                     label_text.find('`') != std::string::npos ||
                                                     label_text.find('~') != std::string::npos ||
                                                     label_text.find('+') != std::string::npos ||
                                                     label_text.find(':') != std::string::npos);
                    ImVec2 text_sz = !has_text ? ImVec2(0.0f, 0.0f)
                                               : (label_has_md ? CalcMarkdownSize(0, 0, label_text)
                                                               : ImGui::CalcTextSize(label_text.c_str()));
                    float spacing = has_text ? style.ItemInnerSpacing.x : 0.0f;
                    float content_w = has_text ? (icon_w + spacing + text_sz.x) : icon_w;

                    ImVec2 btn_sz = size_arg;
                    if (btn_sz.x <= 0.0f) {
                        btn_sz.x = has_text ? (content_w + style.FramePadding.x * 2.0f) : ImMax((btn_sz.y > 0.0f) ? btn_sz.y : frame_h, icon_w + style.FramePadding.x * 2.0f);
                    }
                    if (btn_sz.y <= 0.0f) {
                        btn_sz.y = (has_text && text_sz.y > ImGui::GetTextLineHeightWithSpacing() + 1.0f)
                                       ? ImMax(text_sz.y + style.FramePadding.y * 2.0f, frame_h)
                                       : ImMax(text_sz.y, frame_h);
                    }

                    std::string invisible_label = "###" + id_part;
                    clicked = ImGui::Button(invisible_label.c_str(), btn_sz);
                    btn_id = ImGui::GetItemID();
                    btn_hovered = ImGui::IsItemHovered();
                    if (btn_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }

                    ImVec2 p_min = ImGui::GetItemRectMin();
                    ImVec2 p_max = ImGui::GetItemRectMax();
                    ImDrawList* draw_list = ImGui::GetWindowDrawList();
                    ImU32 text_col = ImGui::GetColorU32(ImGuiCol_Text);
                    ImU32 icol = has_custom_color ? ImGui::GetColorU32(icon_color) : text_col;

                    auto drawMdBtnIcon = [&](const ImVec2& ipos) {
                        if (btn_icon_tex != (ImTextureID)0) {
                            const ImU32 tint_u32 = has_custom_color
                                ? ImGui::GetColorU32(icon_color)
                                : ImGui::GetColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                            draw_list->AddImage(btn_icon_tex, ipos, ImVec2(ipos.x + icon_w, ipos.y + icon_sz),
                                                ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint_u32);
                        } else {
                            ImGui::DrawVectorIcon(draw_list, ipos, icon_sz, icol, icon_name.c_str());
                        }
                    };

                    float start_x = std::round((p_min.x + p_max.x - content_w) * 0.5f);
                    if (!has_text) {
                        ImVec2 icon_pos(start_x, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
                        drawMdBtnIcon(icon_pos);
                    } else if (prefix_text.empty()) {
                        ImVec2 icon_pos(start_x, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
                        drawMdBtnIcon(icon_pos);
                        ImVec2 text_pos(start_x + icon_w + spacing, std::round((p_min.y + p_max.y - text_sz.y) * 0.5f));
                        if (label_has_md) {
                            Detail::RenderMarkdownOverlayPreservingDC(text_pos, label_text);
                        } else {
                            draw_list->AddText(text_pos, text_col, label_text.c_str());
                        }
                    } else {
                        ImVec2 text_pos(start_x, std::round((p_min.y + p_max.y - text_sz.y) * 0.5f));
                        if (label_has_md) {
                            Detail::RenderMarkdownOverlayPreservingDC(text_pos, label_text);
                        } else {
                            draw_list->AddText(text_pos, text_col, label_text.c_str());
                        }
                        ImVec2 icon_pos(start_x + text_sz.x + spacing, std::round((p_min.y + p_max.y - icon_sz) * 0.5f));
                        drawMdBtnIcon(icon_pos);
                    }
                    is_handled = true;
                }
            }
#endif // CONTRIB_HAS_ICONS

            if (!is_handled) {
                bool has_markdown_formatting = (display_part.find('<') != std::string::npos ||
                                                display_part.find('*') != std::string::npos ||
                                                display_part.find('_') != std::string::npos ||
                                                display_part.find('`') != std::string::npos ||
                                                display_part.find('~') != std::string::npos ||
                                                display_part.find('+') != std::string::npos ||
                                                display_part.find(':') != std::string::npos);

                if (has_markdown_formatting) {
                    ImGuiStyle& style = ImGui::GetStyle();
                    float frame_h = ImGui::GetFrameHeight();
                    ImVec2 measured = CalcMarkdownSize(0, 0, display_part);

                    ImVec2 btn_sz = size_arg;
                    if (btn_sz.x <= 0.0f) {
                        btn_sz.x = measured.x + style.FramePadding.x * 2.0f;
                    }
                    if (btn_sz.y <= 0.0f) {
                        btn_sz.y = (measured.y > ImGui::GetTextLineHeightWithSpacing() + 1.0f)
                                       ? ImMax(measured.y + style.FramePadding.y * 2.0f, frame_h)
                                       : ImMax(measured.y, frame_h);
                    }

                    std::string invisible_label = "###" + (id_part.empty() ? "btn_md" : id_part);
                    clicked = ImGui::Button(invisible_label.c_str(), btn_sz);
                    btn_id = ImGui::GetItemID();
                    btn_hovered = ImGui::IsItemHovered();
                    if (btn_hovered) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }

                    ImVec2 p_min = ImGui::GetItemRectMin();
                    float offset_x = std::round(ImMax(0.0f, (btn_sz.x - measured.x) * 0.5f));
                    float offset_y = std::round(ImMax(0.0f, (btn_sz.y - measured.y) * 0.5f));

                    Detail::RenderMarkdownOverlayPreservingDC(ImVec2(p_min.x + offset_x, p_min.y + offset_y), display_part);
                    is_handled = true;
                }
            }

            if (!is_handled) {
                clicked = ImGui::Button(label.c_str(), size_arg);
                btn_id = ImGui::GetItemID();
                btn_hovered = ImGui::IsItemHovered();
                if (btn_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
            }

            if (!tooltip_markdown.empty()) {
                MarkdownDetail::ShowMarkdownTooltip(btn_id, tooltip_allowed && btn_hovered, tooltip_markdown.c_str(), tooltip_wrap_width, -1, clicked);
            }
            
            return clicked;
        }

        inline bool Button(const std::string& label,
                           const std::string& tooltip_markdown,
                           float tooltip_wrap_width = 400.0f,
                           bool tooltip_allowed = true,
                           const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
            return Button(label, size_arg, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
        }

        inline bool Button(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
            return Button(std::string(label ? label : ""), size);
        }

        inline bool Button(const char* label,
                           const char* tooltip_markdown,
                           float tooltip_wrap_width = 400.0f,
                           bool tooltip_allowed = true,
                           const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
            return Button(std::string(label ? label : ""),
                          size_arg,
                          std::string(tooltip_markdown ? tooltip_markdown : ""),
                          tooltip_wrap_width,
                          tooltip_allowed);
        }

        // Backward-compatibility and convenience aliases inside Markdown namespace:
        inline bool ButtonMD(const std::string& label,
                             const ImVec2& size = ImVec2(0.0f, 0.0f),
                             const std::string& tooltip_markdown = "",
                             float tooltip_wrap_width = 400.0f,
                             bool tooltip_allowed = true) {
            return Button(label, size, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
        }

        inline bool ButtonMD(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
            return Button(std::string(label ? label : ""), size);
        }

        inline bool ButtonMD(const char* label,
                             const char* tooltip_markdown,
                             float tooltip_wrap_width = 400.0f,
                             bool tooltip_allowed = true,
                             const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
            return Button(label, tooltip_markdown, tooltip_wrap_width, tooltip_allowed, size_arg);
        }

        inline bool ButtonMD(const std::string& label,
                             const std::string& tooltip_markdown,
                             float tooltip_wrap_width = 400.0f,
                             bool tooltip_allowed = true,
                             const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
            return Button(label, size_arg, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
        }

        inline bool DelayedTooltipMD(const std::string& markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
            if (!is_allowed || markdown_text.empty()) {
                return false;
            }
            ImGuiID raw_id = ImGui::GetItemID();
            ImGuiHoveredFlags hov_flags = ImGuiHoveredFlags_None;
            if (GImGui && GImGui->CurrentWindow && GImGui->ActiveId != 0 && GImGui->ActiveId == GImGui->CurrentWindow->MoveId) {
                hov_flags |= ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
            }
            bool hovered = ImGui::IsItemHovered(hov_flags);
            return MarkdownDetail::ShowMarkdownTooltip(raw_id, hovered, markdown_text.c_str(), wrap_width, delay_frames, ImGui::IsItemClicked());
        }

        inline bool DelayedTooltipMD(const char* markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
            if (!is_allowed || !markdown_text || markdown_text[0] == '\0') {
                return false;
            }
            ImGuiID raw_id = ImGui::GetItemID();
            ImGuiHoveredFlags hov_flags = ImGuiHoveredFlags_None;
            if (GImGui && GImGui->CurrentWindow && GImGui->ActiveId != 0 && GImGui->ActiveId == GImGui->CurrentWindow->MoveId) {
                hov_flags |= ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
            }
            bool hovered = ImGui::IsItemHovered(hov_flags);
            return MarkdownDetail::ShowMarkdownTooltip(raw_id, hovered, markdown_text, wrap_width, delay_frames, ImGui::IsItemClicked());
        }

        inline bool DelayedTooltipMD(ImGuiID id, const char* markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
            if (!is_allowed || !markdown_text || markdown_text[0] == '\0') {
                return false;
            }
            ImGuiHoveredFlags hov_flags = ImGuiHoveredFlags_None;
            if (GImGui && GImGui->CurrentWindow && GImGui->ActiveId != 0 && GImGui->ActiveId == GImGui->CurrentWindow->MoveId) {
                hov_flags |= ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
            }
            bool hovered = ImGui::IsItemHovered(hov_flags);
            return MarkdownDetail::ShowMarkdownTooltip(id, hovered, markdown_text, wrap_width, delay_frames, ImGui::IsItemClicked());
        }

    } // namespace Markdown

    // Canonical namespace alias: ImGui::MD is identical to ImGui::Markdown
    namespace MD = Markdown;

#if !defined(CONTRIB_DISABLE_TEXT_MD) && !defined(IMGUI_DISABLE_TEXT_MD) && !defined(CONTRIB_DISABLE_MARKDOWN_ROOT_ALIASES)
    // Top-level convenience aliases (matching ImGui::Text and ImGui::TextWrapped):
    inline void TextMD(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::Text(markdown_text, config_override);
    }

    inline void TextMD(const char* markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextUnformatted(markdown_text, nullptr, config_override);
    }

#if !defined(CONTRIB_DISABLE_TEXT_WRAPPED_MD) && !defined(IMGUI_DISABLE_TEXT_WRAPPED_MD) && !defined(CONTRIB_DISABLE_TEXTWRAPPEDMD)
    inline void TextWrappedMD(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextWrapped(markdown_text, config_override);
    }

    inline void TextWrappedMD(const char* markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextWrapped(std::string(markdown_text ? markdown_text : ""), config_override);
    }
#endif

    // Top-level convenience alias for clickable Markdown text links:
    inline LinkClickResult TextMDLink(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        return Markdown::TextLink(markdown_text, config_override);
    }

    // Full-name root convenience aliases:
    inline void TextMarkdown(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::Text(markdown_text, config_override);
    }

    inline void TextMarkdown(const char* markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextUnformatted(markdown_text, nullptr, config_override);
    }

    inline void TextWrappedMarkdown(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextWrapped(markdown_text, config_override);
    }

    inline void TextWrappedMarkdown(const char* markdown_text, const MarkdownConfig* config_override = nullptr) {
        Markdown::TextWrapped(std::string(markdown_text ? markdown_text : ""), config_override);
    }

    inline LinkClickResult TextMarkdownLink(const std::string& markdown_text, const MarkdownConfig* config_override = nullptr) {
        return Markdown::TextLink(markdown_text, config_override);
    }

    // Top-level convenience aliases for layout calculation:
    inline ImVec2 CalcMarkdownSize(const std::string& markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
        return Markdown::CalcMarkdownSize(markdown_text, wrap_width, font_scale, md_config);
    }

    inline ImVec2 CalcMarkdownSize(const char* markdown_text, float wrap_width = 0.0f, float font_scale = 0.0f, const MarkdownConfig* md_config = nullptr) {
        return Markdown::CalcMarkdownSize(markdown_text, wrap_width, font_scale, md_config);
    }
#endif // !CONTRIB_DISABLE_TEXT_MD

#if !defined(CONTRIB_DISABLE_BUTTON_MD) && !defined(IMGUI_DISABLE_BUTTON_MD) && !defined(CONTRIB_DISABLE_MARKDOWN_ROOT_ALIASES)
    // Top-level convenience aliases for interactive Markdown buttons:
    inline bool ButtonMD(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, size);
    }

    inline bool ButtonMD(const char* label,
                         const char* tooltip_markdown,
                         float tooltip_wrap_width = 400.0f,
                         bool tooltip_allowed = true,
                         const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, tooltip_markdown, tooltip_wrap_width, tooltip_allowed, size_arg);
    }

    inline bool ButtonMD(const std::string& label,
                         const ImVec2& size = ImVec2(0.0f, 0.0f),
                         const std::string& tooltip_markdown = "",
                         float tooltip_wrap_width = 400.0f,
                         bool tooltip_allowed = true) {
        return Markdown::Button(label, size, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
    }

    inline bool ButtonMD(const std::string& label,
                         const std::string& tooltip_markdown,
                         float tooltip_wrap_width = 400.0f,
                         bool tooltip_allowed = true,
                         const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, size_arg, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
    }

    inline bool ButtonMarkdown(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, size);
    }

    inline bool ButtonMarkdown(const char* label,
                               const char* tooltip_markdown,
                               float tooltip_wrap_width = 400.0f,
                               bool tooltip_allowed = true,
                               const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, tooltip_markdown, tooltip_wrap_width, tooltip_allowed, size_arg);
    }

    inline bool ButtonMarkdown(const std::string& label,
                               const ImVec2& size = ImVec2(0.0f, 0.0f),
                               const std::string& tooltip_markdown = "",
                               float tooltip_wrap_width = 400.0f,
                               bool tooltip_allowed = true) {
        return Markdown::Button(label, size, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
    }

    inline bool ButtonMarkdown(const std::string& label,
                               const std::string& tooltip_markdown,
                               float tooltip_wrap_width = 400.0f,
                               bool tooltip_allowed = true,
                               const ImVec2& size_arg = ImVec2(0.0f, 0.0f)) {
        return Markdown::Button(label, size_arg, tooltip_markdown, tooltip_wrap_width, tooltip_allowed);
    }
#endif // !CONTRIB_DISABLE_BUTTON_MD

#if !defined(CONTRIB_DISABLE_DELAYED_TOOLTIP_MD) && !defined(IMGUI_DISABLE_DELAYED_TOOLTIP_MD) && !defined(CONTRIB_DISABLE_MARKDOWN_ROOT_ALIASES)
    inline bool DelayedTooltipMD(const std::string& markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
        return Markdown::DelayedTooltipMD(markdown_text, wrap_width, delay_frames, is_allowed);
    }

    inline bool DelayedTooltipMD(const char* markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
        return Markdown::DelayedTooltipMD(markdown_text, wrap_width, delay_frames, is_allowed);
    }

    inline bool DelayedTooltipMD(ImGuiID id, const char* markdown_text, float wrap_width = 400.0f, int delay_frames = 30, bool is_allowed = true) {
        return Markdown::DelayedTooltipMD(id, markdown_text, wrap_width, delay_frames, is_allowed);
    }
#endif

    namespace MarkdownDetail {
        struct InlineCaptionMarkdownBridgeRunner {
            InlineCaptionMarkdownBridgeRunner() {
                GetMeasureInlineWidthFn() = &MeasureMarkdownLineWidth;
                GetRenderInlineCaptionFn() = [](const char* text, size_t len, const MarkdownConfig* cfg) {
                    MarkdownExt(text, len, cfg, false);
                };
            }
        };
        static InlineCaptionMarkdownBridgeRunner s_InlineCaptionMarkdownBridgeRunner;
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_MARKDOWN_EXT_READY 1

#endif // IMGUI_MARKDOWN_EXT_H

// Order-independent TimedTooltip <-> Markdown bridge:
// Activated automatically regardless of whether imgui_tooltip_ext.h or
// imgui_markdown_ext.h was #included first!
#if defined(IMGUI_MARKDOWN_EXT_READY) && defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
#define IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

namespace ImGui {
namespace TimedTooltip {

    namespace Detail {
        inline float MeasureMarkdownSpanWidth(const char* start, const char* end, ImFont* font, float scale) {
            if (!start || !end || end <= start) return 0.0f;
            ImFont* f = font ? font : ImGui::GetFont();
            if (!f) return 0.0f;
            float base_sz = TimedTooltip::Detail::GetFontNativePixelSize(f);
            if (base_sz <= 0.0f) {
                base_sz = (ImGui::GetFontSize() > 0.0f) ? ImGui::GetFontSize() : 14.0f;
            }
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
            if (global_scale <= 0.0f) global_scale = 1.0f;
            return f->CalcTextSizeA(base_sz * global_scale * scale, FLT_MAX, -1.0f, start, end).x;
        }

        // Single-pass O(N) Markdown unbreakable-token width estimator (called only during the
        // one-time measurement pass). Measures inline `code` spans with monoFont (+4px padding),
        // **bold** spans with boldFont, strips emphasis delimiters, skips raw <tag ...> markup
        // and hidden [label](url) targets, and returns the widest non-whitespace token.
        inline float MeasureMaxUnbreakableMarkdownTokenWidth(const char* text,
                                                             ImFont* base_font,
                                                             const MarkdownConfig& md_cfg,
                                                             float scale) {
            if (!text || !text[0]) return 0.0f;
            ImFont* reg_font  = md_cfg.regularFont ? md_cfg.regularFont : (base_font ? base_font : ImGui::GetFont());
            ImFont* bold_font = md_cfg.boldFont    ? md_cfg.boldFont    : reg_font;
            ImFont* mono_font = md_cfg.monoFont    ? md_cfg.monoFont    : reg_font;

            float max_w = 0.0f;
            float cur_w = 0.0f;
            bool in_bold = false;
            bool in_mono_tag = false;
            bool in_fence = false;
            bool at_line_start = true;

            auto flush_token = [&]() {
                if (cur_w > max_w) max_w = cur_w;
                cur_w = 0.0f;
            };

            const char* p = text;
            while (*p) {
                const char c = *p;
                if (c == '\n' || c == '\r') {
                    flush_token();
                    in_bold = false;
                    at_line_start = true;
                    ++p;
                    continue;
                }
                if (c == ' ' || c == '\t') {
                    flush_token();
                    ++p;
                    continue;
                }

                // Fenced code block delimiter ``` or ~~~ at line start
                if (at_line_start && ((p[0] == '`' && p[1] == '`' && p[2] == '`') ||
                                      (p[0] == '~' && p[1] == '~' && p[2] == '~'))) {
                    in_fence = !in_fence;
                    while (*p && *p != '\n' && *p != '\r') ++p;
                    continue;
                }
                at_line_start = false;

                if (in_fence) {
                    const char* start = p;
                    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') ++p;
                    cur_w += MeasureMarkdownSpanWidth(start, p, mono_font, scale);
                    continue;
                }

                // Inline backtick code span `...`
                if (c == '`') {
                    const char* close = p + 1;
                    while (*close && *close != '`' && *close != '\n' && *close != '\r') ++close;
                    if (*close == '`') {
                        const char* inner = p + 1;
                        bool has_space = false;
                        for (const char* q = inner; q < close; ++q) {
                            if (*q == ' ' || *q == '\t') { has_space = true; break; }
                        }
                        if (!has_space) {
                            cur_w += MeasureMarkdownSpanWidth(inner, close, mono_font, scale) + 4.0f * scale;
                        } else {
                            const char* q = inner;
                            while (q < close) {
                                while (q < close && (*q == ' ' || *q == '\t')) { flush_token(); ++q; }
                                const char* t0 = q;
                                while (q < close && *q != ' ' && *q != '\t') ++q;
                                if (q > t0) {
                                    cur_w += MeasureMarkdownSpanWidth(t0, q, mono_font, scale) + 4.0f * scale;
                                }
                            }
                        }
                        p = close + 1;
                        continue;
                    }
                    ++p;
                    continue;
                }

                // Skip Markdown link URL target in ](url) so hidden URLs never bloat tooltip width
                if (c == ']' && p[1] == '(') {
                    const char* close = p + 2;
                    while (*close && *close != ')' && *close != '\n' && *close != '\r') ++close;
                    if (*close == ')') {
                        p = close + 1;
                        continue;
                    }
                }
                if (c == '[') {
                    ++p;
                    continue;
                }

                // Skip HTML comments <!-- ... --> and inline tags <icon .../>, <color=...>, <b>, <mono>, etc.
                if (c == '<') {
                    if (p[1] == '!' && p[2] == '-' && p[3] == '-') {
                        const char* end_c = std::strstr(p + 4, "-->");
                        if (end_c) { p = end_c + 3; continue; }
                    }
                    if (p[1] == '/' || (p[1] >= 'a' && p[1] <= 'z') || (p[1] >= 'A' && p[1] <= 'Z')) {
                        const char* gt = p + 1;
                        while (*gt && *gt != '>' && *gt != '\n' && *gt != '\r') ++gt;
                        if (*gt == '>') {
                            const size_t tlen = static_cast<size_t>(gt - (p + 1));
                            if (tlen >= 4 && std::strncmp(p + 1, "icon", 4) == 0) {
                                cur_w += 14.0f * scale;
                            } else if ((tlen == 1 && (p[1] == 'b' || p[1] == 'B')) ||
                                       (tlen == 6 && std::strncmp(p + 1, "strong", 6) == 0)) {
                                in_bold = true;
                            } else if ((tlen == 2 && (p[1] == '/' && (p[2] == 'b' || p[2] == 'B'))) ||
                                       (tlen == 7 && std::strncmp(p + 1, "/strong", 7) == 0)) {
                                in_bold = false;
                            } else if ((tlen == 4 && (std::strncmp(p + 1, "mono", 4) == 0 || std::strncmp(p + 1, "code", 4) == 0))) {
                                in_mono_tag = true;
                            } else if ((tlen == 5 && (std::strncmp(p + 1, "/mono", 5) == 0 || std::strncmp(p + 1, "/code", 5) == 0))) {
                                in_mono_tag = false;
                            }
                            p = gt + 1;
                            continue;
                        }
                    }
                }

                // Strip Markdown emphasis delimiters (** / __ / ~~ / *)
                if ((c == '*' && p[1] == '*') || (c == '_' && p[1] == '_')) {
                    in_bold = !in_bold;
                    p += 2;
                    continue;
                }
                if (c == '~' && p[1] == '~') {
                    p += 2;
                    continue;
                }
                if (c == '*') {
                    ++p;
                    continue;
                }

                // Plain character run up to next whitespace or markup delimiter
                const char* start = p;
                ++p;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' &&
                       *p != '`' && *p != '*' && *p != '~' && *p != '<' && *p != '[' && *p != ']') {
                    if (*p == '_' && p[1] == '_') break;
                    ++p;
                }
                ImFont* active_font = in_mono_tag ? mono_font : (in_bold ? bold_font : reg_font);
                cur_w += MeasureMarkdownSpanWidth(start, p, active_font, scale);
            }
            flush_token();
            return max_w;
        }
    } // namespace Detail

    inline bool TextMDProxyV(ImGuiID id, bool is_hovered, const TooltipConfig* config_override, const char* fmt, va_list args, bool is_clicked = false, bool toggle_on_click = false) {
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
                id = ImGui::GetID(coord_key != 0 ? &coord_key : (const void*)(fmt ? fmt : "##timed_tt_anon_md"));
            }
        }

        TooltipState& state = GetTooltipStateMap()[id];
        if (!Detail::PreCheckTooltipEntry(state, ImGui::GetCurrentContext(), ImGui::GetFrameCount(), Detail::IsDefaultTooltipScopeActive())) {
            return false;
        }

        ImGuiMouseCursor previous_cursor = ImGui::GetMouseCursor();
        
        // BRUTE FORCE CURSOR: If the widget is hovered but the cursor is still Arrow, it means the widget's 
        // internal IsItemHovered() check failed or ran out of order. Since this is an interactive tooltippable 
        // widget, we violently force the Hand cursor!
        if (is_hovered && !IsHostWindowMoving() && previous_cursor == ImGuiMouseCursor_Arrow) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            previous_cursor = ImGuiMouseCursor_Hand;
        }

        Detail::ApplyPendingInteractedRect(id, config_override);
        HandleTooltipClick(id, is_clicked, toggle_on_click, config_override);
        
        char buffer[4096];
        vsnprintf(buffer, sizeof(buffer), fmt, args);

        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;
        
        float scale = TimedTooltip::GetActiveFontScale(config);
        if (scale <= 0.0f) scale = 1.0f;
        
        // 1. Audit and sanitize wrap constraints against screen boundaries
        float max_screen_w = ImMax(100.0f, ImGui::GetIO().DisplaySize.x - 40.0f);
        bool no_wrap = (config->default_wrap_width < 0.0f);
        float max_w = max_screen_w;
        float wrap_limit = max_screen_w;
        if (!no_wrap) {
            float min_w = config->min_wrap_width * scale;
            max_w = config->max_wrap_width * scale;
            if (min_w < 50.0f * scale) min_w = 50.0f * scale;
            if (max_w < min_w) max_w = min_w;
            if (max_w > max_screen_w) max_w = max_screen_w;
            if (min_w > max_w) min_w = max_w;

            float target_w = (config->default_wrap_width > 0.0f) ? (config->default_wrap_width * scale) : (360.0f * scale);
            // Give tooltips containing a GFM Markdown table comfortable horizontal breathing room
            // so compact 2-column Gesture / Action tables avoid premature line wraps.
            const bool has_md_table = (std::strstr(buffer, "\n|") != nullptr) &&
                                      (std::strstr(buffer, "---") != nullptr ||
                                       std::strstr(buffer, ":--") != nullptr ||
                                       std::strstr(buffer, "--:") != nullptr);
            if (has_md_table && target_w < 440.0f * scale) {
                target_w = 440.0f * scale;
            }
            wrap_limit = ImClamp(target_w, min_w, max_w);
            if (wrap_limit > max_screen_w) wrap_limit = max_screen_w;
        }

        // Prepare MarkdownConfig with custom bullet_spacing
        MarkdownConfig local_md;
        const MarkdownConfig* base_md = GetDefaultMarkdownConfig();
        if (base_md) local_md = *base_md;
        local_md.showCodeCopyButton = false; // Tooltips are non-interactive; never draw an unclickable [Copy] button
        if (config->bullet_spacing > 0.0f) local_md.bulletSpacing = config->bullet_spacing * scale;
        if (no_wrap) local_md.wrapWidth = -1.0f;
        if (!config->font &&
            InfoCardDetail::IsColorLight(config->bg_color) &&
            !InfoCardDetail::IsColorLight(config->text_color)) {
            if (InfoCardDetail::RoleFontResolverFn med_fn = InfoCardDetail::GetMediumFontResolver()) {
                if (ImFont* med_font = med_fn()) {
                    local_md.regularFont = med_font;
                }
            }
        }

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

        const bool active_or_hovered = (is_hovered || state.is_displayed || state.hover_cycles > 0);
        if (active_or_hovered) {
            ImGuiID cur_text_hash = ImHashStr(buffer);
            if (cur_text_hash != state.last_text_hash || scale_changed) {
                state.last_text_hash = cur_text_hash;
                state.perfect_size = ImVec2(0.0f, 0.0f);
                state.last_size = ImVec2(0.0f, 0.0f);
                state.cached_wrap_width = 0.0f;
            }
        }

        if (state.perfect_size.x == 0.0f && active_or_hovered) {
            ImFont* isolated_font = TimedTooltip::Detail::ResolveBaseTooltipFont(config);
            if (isolated_font) {
                ImGui::ImGeeCompat::PushFont(isolated_font);
            }

            // Expand wrap_limit up to max_w only when an unbreakable token (path, dataref, URL)
            // exceeds default_wrap_width, preventing mid-word slicing without bloating normal prose.
            if (!no_wrap) {
                MarkdownConfig resolved_md = local_md;
                ResolveMarkdownConfigFonts(resolved_md);
                const float max_tok_w = Detail::MeasureMaxUnbreakableMarkdownTokenWidth(
                    buffer, isolated_font ? isolated_font : ImGui::GetFont(), resolved_md, scale);
                if (max_tok_w > wrap_limit) {
                    wrap_limit = ImMin(ceilf(max_tok_w) + 6.0f * scale, max_w);
                }
            }

            // Pass 1: Dry-run unwrapped to measure the natural single-line width
            MarkdownConfig measure_md = local_md;
            measure_md.wrapWidth = -1.0f; // Force unconstrained single-line layout
            ImVec2 raw_size = MD::CalcMarkdownSize(id, 1, std::string(buffer), 0.0f, scale, &measure_md);
            if (raw_size.x <= 0.0f || raw_size.y <= 0.0f) {
                ImVec2 fb = ImGui::CalcTextSize(buffer);
                raw_size.x = fb.x * scale;
                raw_size.y = fb.y * scale;
            }

            // Allow tight 12% orphan tolerance so near-fit 1-line tips stay on 1 line
            // while longer multi-sentence paragraphs still wrap strictly at wrap_limit.
            const float orphan_limit = ImMin(wrap_limit * 1.12f, max_w);
            if (no_wrap || raw_size.x <= orphan_limit) {
                // Short or non-wrapping content: Shrink-wrap perfectly with extra clearance so rightmost glyphs never clip!
                state.perfect_size.x = ceilf(raw_size.x) + 4.0f * scale;
                if (state.perfect_size.x > max_screen_w) state.perfect_size.x = max_screen_w;
                float line_h = raw_size.y;
                if (strstr(buffer, "<pill") || strstr(buffer, "<badge")) {
                    float pill_base_sz = TimedTooltip::Detail::GetFontNativePixelSize(isolated_font);
                    if (pill_base_sz <= 0.0f) pill_base_sz = (ImGui::GetFontSize() > 0.0f ? ImGui::GetFontSize() : 14.0f);
                    line_h = ImMax(line_h, pill_base_sz * scale + 4.0f * scale);
                }
                state.perfect_size.y = line_h + 2.0f * scale; // Symmetric 1px top + 1px bottom headroom
                const float eff_wrap = no_wrap ? -1.0f : ImMin(ImMax(wrap_limit, state.perfect_size.x), max_w);
                local_md.wrapWidth = eff_wrap;
                state.cached_wrap_width = eff_wrap;
            } else {
                // Content exceeds orphan_limit: Do Pass 2 wrapped at the resolved wrap_limit!
                local_md.wrapWidth = wrap_limit;
                state.cached_wrap_width = wrap_limit;
                ImVec2 wrapped_size = MD::CalcMarkdownSize(id, 2, std::string(buffer), wrap_limit, scale, &local_md);
                if (wrapped_size.y <= 0.0f) {
                    ImVec2 fb = ImGui::CalcTextSize(buffer, nullptr, false, wrap_limit);
                    wrapped_size.x = fb.x * scale;
                    wrapped_size.y = fb.y * scale;
                }
                float content_w = ceilf(wrapped_size.x) + 4.0f * scale;
                if (content_w < wrap_limit + 4.0f * scale) {
                    content_w = wrap_limit + 4.0f * scale;
                }
                if (content_w > max_screen_w) content_w = max_screen_w;
                state.perfect_size.x = content_w;
                state.perfect_size.y = wrapped_size.y + 2.0f * scale; // Symmetric 1px top + 1px bottom headroom
            }

            if (isolated_font) {
                ImGui::PopFont();
            }
        } else {
            float resolved_wrap = wrap_limit;
            if (!no_wrap && state.cached_wrap_width > 0.0f) {
                resolved_wrap = ImMin(state.cached_wrap_width, max_w);
            }
            local_md.wrapWidth = no_wrap ? -1.0f : resolved_wrap;
        }

        bool displayed = false;
        if (Detail::BeginStationaryTooltipProxyImpl(id, is_hovered, config_override, true)) {
            displayed = true;

            ImGui::ImGeeCompat::SetWindowFontScale(scale);
            if (no_wrap) {
                MD::Text(std::string(buffer), &local_md);
            } else {
                MD::TextWrapped(std::string(buffer), &local_md);
            }
            EndStationaryTooltip(id);
        }
        
        // Violently restore the underlying widget's cursor if ImGui's Tooltip engine tried to defeat it!
        if (previous_cursor != ImGui::GetMouseCursor()) {
            ImGui::Detail::SetActiveMouseCursor(previous_cursor);
        }
        return displayed;
    }

    inline bool TextMDV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool toggle = ImGui::Detail::ShouldToggleTooltipOnClick(raw_id, ImGui::IsItemActive());
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextMDProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), toggle);
    }

    inline bool TextMDLinkV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextMDProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), true);
    }

    // Proxy Timed Tooltips with Markdown (accept explicit ID and explicit is_hovered state):
    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(4, 5);
    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDProxyV(id, is_hovered, config, fmt, args, ImGui::IsItemClicked());
        va_end(args);
        return res;
    }

    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDProxyV(id, is_hovered, nullptr, fmt, args, ImGui::IsItemClicked());
        va_end(args);
        return res;
    }

    inline bool TextMDProxy(const char* str_id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextMDProxy(const char* str_id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDProxyV(ImGui::GetID(str_id), is_hovered, nullptr, fmt, args, ImGui::IsItemClicked());
        va_end(args);
        return res;
    }

    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const std::string& markdown_text, const TooltipConfig* config = nullptr) {
        return TextMDProxy(id, is_hovered, config, "%s", markdown_text.c_str());
    }

    inline bool TextMDProxy(const char* str_id, bool is_hovered, const std::string& markdown_text, const TooltipConfig* config = nullptr) {
        return TextMDProxy(ImGui::GetID(str_id), is_hovered, config, "%s", markdown_text.c_str());
    }

    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, bool is_clicked, bool toggle_on_click, const char* fmt, ...) IMGUI_PRINTFARGS(6, 7);
    inline bool TextMDProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, bool is_clicked, bool toggle_on_click, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDProxyV(id, is_hovered, config, fmt, args, is_clicked, toggle_on_click);
        va_end(args);
        return res;
    }

    // Markdown-enabled Timed Tooltip with per-call config override
    inline bool TextMD(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextMD(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDV(config, fmt, args);
        va_end(args);
        return res;
    }

    // Markdown-enabled Timed Tooltip: mirrors standard ImGui vocabulary (ImGui::TimedTooltip::TextMD)
    // Automatically binds to the last drawn widget using ImGui::GetItemID()
    // Defers string formatting until the tooltip actually appears to save CPU!
    inline bool TextMD(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextMD(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextMD(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
        return TextMD(config, "%s", markdown_text.c_str());
    }

    // Non-wrapping Unformatted Markdown Timed Tooltip (never auto-wraps; single line per '\n'):
    inline bool TextMDUnformatted(const char* markdown_text, const TooltipConfig* config = nullptr) {
        if (!markdown_text) return false;
        TooltipConfig local_cfg = config ? *config : GetCurrentTooltipConfig();
        local_cfg.default_wrap_width = -1.0f;
        return TextMD(&local_cfg, "%s", markdown_text);
    }

    inline bool TextMDUnformatted(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
        return TextMDUnformatted(markdown_text.c_str(), config);
    }

    // Explicit click-to-toggle Markdown Timed Tooltip chasers (ImGui::TimedTooltip::TextMDLink):
    inline bool TextMDLink(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextMDLink(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDLinkV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextMDLink(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextMDLink(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDLinkV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextMDLink(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
        return TextMDLink(config, "%s", markdown_text.c_str());
    }

    // Direct aliases for backward-compatibility
    inline bool TimedTooltipMD(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TimedTooltipMD(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TimedTooltipMD(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TimedTooltipMD(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextMDV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    // Bidirectional Channel A: ImGui::TimedTooltip::Markdown:: & ImGui::TimedTooltip::MD::
    namespace Markdown {
        inline bool Text(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool Text(const TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool Text(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool Text(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool Text(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
            return TextMD(config, "%s", markdown_text.c_str());
        }

        inline bool TextUnformatted(const char* markdown_text, const TooltipConfig* config = nullptr) {
            return TextMDUnformatted(markdown_text, config);
        }

        inline bool TextUnformatted(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
            return TextMDUnformatted(markdown_text, config);
        }

#pragma push_macro("TextLink")
#undef TextLink
        inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDLinkV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLink(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool TextLink(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDLinkV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLink(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
            return TextMDLink(config, "%s", markdown_text.c_str());
        }

        inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDLinkV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLinkContrib(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool TextLinkContrib(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = TextMDLinkV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLinkContrib(const std::string& markdown_text, const TooltipConfig* config = nullptr) {
            return TextMDLink(config, "%s", markdown_text.c_str());
        }
#pragma pop_macro("TextLink")
    } // namespace Markdown

    namespace MD = Markdown;

} // namespace TimedTooltip

namespace Markdown {
    // Bidirectional Channel B: ImGui::Markdown::TimedTooltip:: & ImGui::MD::TimedTooltip::
    namespace TimedTooltip {
        inline bool Text(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool Text(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool Text(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool Text(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool Text(const std::string& markdown_text, const ImGui::TimedTooltip::TooltipConfig* config = nullptr) {
            return ImGui::TimedTooltip::TextMD(config, "%s", markdown_text.c_str());
        }

        inline bool TextUnformatted(const char* markdown_text, const ImGui::TimedTooltip::TooltipConfig* config = nullptr) {
            return ImGui::TimedTooltip::TextMDUnformatted(markdown_text, config);
        }

        inline bool TextUnformatted(const std::string& markdown_text, const ImGui::TimedTooltip::TooltipConfig* config = nullptr) {
            return ImGui::TimedTooltip::TextMDUnformatted(markdown_text, config);
        }

#pragma push_macro("TextLink")
#undef TextLink
        inline bool TextLink(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool TextLink(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDLinkV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLink(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool TextLink(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDLinkV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLink(const std::string& markdown_text, const ImGui::TimedTooltip::TooltipConfig* config = nullptr) {
            return ImGui::TimedTooltip::TextMDLink(config, "%s", markdown_text.c_str());
        }

        inline bool TextLinkContrib(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
        inline bool TextLinkContrib(const ImGui::TimedTooltip::TooltipConfig* config, const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDLinkV(config, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLinkContrib(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
        inline bool TextLinkContrib(const char* fmt, ...) {
            va_list args;
            va_start(args, fmt);
            bool res = ImGui::TimedTooltip::TextMDLinkV(nullptr, fmt, args);
            va_end(args);
            return res;
        }

        inline bool TextLinkContrib(const std::string& markdown_text, const ImGui::TimedTooltip::TooltipConfig* config = nullptr) {
            return ImGui::TimedTooltip::TextMDLink(config, "%s", markdown_text.c_str());
        }
#pragma pop_macro("TextLink")
    } // namespace TimedTooltip
} // namespace Markdown

namespace MarkdownDetail {
    inline void InitializeCodeBlockTooltipBridge() {
        GetCodeBlockTooltipFn() = []( ImGuiID id, bool hovered, const char* text, bool toggle_on_click ) {
            if (toggle_on_click) {
                ImGui::Detail::RegisterItemTooltipToggle( true );
            }
            ImGui::TimedTooltip::TextProxyToggle( id, hovered, toggle_on_click, "%s", text );
        };
        GetClearTooltipFn() = []() {
            ImGui::TimedTooltip::ClearActiveTooltip();
        };
        GetDisabledCopyTooltipFn() = []( ImGuiID id, bool hovered ) {
#if (defined(APL) && APL) || defined(__APPLE__)
            ImGui::TimedTooltip::TextProxyToggle( id, hovered, false, "macOS system clipboard integration is disabled.\n\nTo enable:\n* Add #define IMGUI_ENABLE_OSX_DEFAULT_CLIPBOARD_FUNCTIONS to imconfig.h\n* Link -framework ApplicationServices in your build flags\n* Or provide MarkdownConfig::setClipboardTextFn" );
#elif (defined(LIN) && LIN) || defined(__linux__)
            ImGui::TimedTooltip::TextProxyToggle( id, hovered, false, "Linux system clipboard integration requires a handler.\n\nTo enable:\n* Provide MarkdownConfig::setClipboardTextFn callback\n* Or assign ImGui::GetPlatformIO().Platform_SetClipboardTextFn" );
#else
            ImGui::TimedTooltip::TextProxyToggle( id, hovered, false, "System clipboard integration is not enabled on this platform build." );
#endif
        };
        GetMarkdownTooltipFn() = []( ImGuiID id, bool hovered, const char* text, float wrap_width, int delay_frames, bool is_clicked ) -> bool {
            if (!text || text[0] == '\0') return false;
            TimedTooltip::TooltipConfig cfg = TimedTooltip::GetCurrentTooltipConfig();
            if (wrap_width > 0.0f) {
                cfg.default_wrap_width = wrap_width;
            } else if (wrap_width < 0.0f) {
                cfg.default_wrap_width = -1.0f;
            }
            if (delay_frames >= 0) {
                cfg.hover_delay_cycles = delay_frames;
            }
            bool toggle = ImGui::Detail::ShouldToggleTooltipOnClick(id, ImGui::IsItemActive());
            bool resolved_hovered = ImGui::Detail::ResolveItemTooltipHover(id, hovered);
            return TimedTooltip::TextMDProxy(id, resolved_hovered, &cfg, is_clicked, toggle, "%s", text);
        };
        GetTableTooltipFn() = []( ImGuiID id, bool hovered, const char* markdownText, bool is_clicked ) {
            if (!markdownText || markdownText[0] == '\0') return;
            TimedTooltip::TextMDProxy( id, hovered, nullptr, is_clicked, false, "%s", markdownText );
        };
        ImGui::InfoCardDetail::GetInfoBoxMarkdownMeasurer() = []( ImGuiID id, const char* md_text, float default_wrap_w, float min_wrap_w, float max_wrap_w, float scale, float* out_resolved_wrap_w ) -> ImVec2 {
            if (!md_text || !md_text[0]) return ImVec2(0.0f, 0.0f);
            const bool no_wrap = (default_wrap_w < 0.0f);
            MarkdownConfig local_md;
            if (const MarkdownConfig* base_md = GetDefaultMarkdownConfig()) {
                local_md = *base_md;
            }
            local_md.showCodeCopyButton = true;
            ImFont* isolated_font = TimedTooltip::Detail::ResolveBaseTooltipFont(nullptr);
            if (isolated_font) {
                ImGui::ImGeeCompat::PushFont(isolated_font);
            }

            float wrap_limit = default_wrap_w;
            if (!no_wrap) {
                const bool has_md_table = (std::strstr(md_text, "\n|") != nullptr) &&
                                          (std::strstr(md_text, "---") != nullptr ||
                                           std::strstr(md_text, ":--") != nullptr ||
                                           std::strstr(md_text, "--:") != nullptr);
                if (has_md_table && wrap_limit < 440.0f * scale) {
                    wrap_limit = (std::min)(440.0f * scale, max_wrap_w);
                }
                if (wrap_limit < min_wrap_w) wrap_limit = min_wrap_w;
                if (wrap_limit > max_wrap_w) wrap_limit = max_wrap_w;

                MarkdownConfig resolved_md = local_md;
                ResolveMarkdownConfigFonts(resolved_md);
                const float max_tok_w = TimedTooltip::Detail::MeasureMaxUnbreakableMarkdownTokenWidth(
                    md_text, isolated_font ? isolated_font : ImGui::GetFont(), resolved_md, scale);
                if (max_tok_w > wrap_limit) {
                    wrap_limit = (std::min)(std::ceil(max_tok_w) + 6.0f * scale, max_wrap_w);
                }
            }

            MarkdownConfig measure_md = local_md;
            measure_md.wrapWidth = -1.0f;
            ImVec2 raw_size = MD::CalcMarkdownSize(id, 1, std::string(md_text), 0.0f, scale, &measure_md);
            ImVec2 final_sz(0.0f, 0.0f);
            const float orphan_limit = no_wrap ? FLT_MAX : (std::min)(wrap_limit * 1.12f, max_wrap_w);
            if (no_wrap || raw_size.x <= orphan_limit) {
                final_sz.x = std::ceil(raw_size.x) + 4.0f * scale;
                final_sz.y = std::ceil(raw_size.y) + 2.0f * scale;
                if (out_resolved_wrap_w) {
                    *out_resolved_wrap_w = no_wrap ? -1.0f : (std::min)((std::max)(wrap_limit, final_sz.x), max_wrap_w);
                }
            } else {
                local_md.wrapWidth = wrap_limit;
                ImVec2 wrapped_size = MD::CalcMarkdownSize(id, 2, std::string(md_text), wrap_limit, scale, &local_md);
                final_sz.x = (std::max)(wrap_limit, std::ceil(wrapped_size.x)) + 4.0f * scale;
                final_sz.y = std::ceil(wrapped_size.y) + 2.0f * scale;
                if (out_resolved_wrap_w) {
                    *out_resolved_wrap_w = wrap_limit;
                }
            }

            if (isolated_font) {
                ImGui::PopFont();
            }
            return final_sz;
        };
        ImGui::InfoCardDetail::GetInfoBoxMarkdownRenderer() = []( const char* md_text, float wrap_w, float scale, bool allow_copy_button ) {
            if (!md_text || !md_text[0]) return;
            MarkdownConfig local_md;
            if (const MarkdownConfig* base_md = GetDefaultMarkdownConfig()) {
                local_md = *base_md;
            }
            local_md.showCodeCopyButton = allow_copy_button;
            local_md.wrapWidth          = wrap_w;
            if (ImGui::InfoCardDetail::RoleFontResolverFn med_fn = ImGui::InfoCardDetail::GetMediumFontResolver()) {
                if (ImFont* med_font = med_fn()) {
                    if (ImGui::GetFont() == med_font) {
                        local_md.regularFont = med_font;
                    }
                }
            }
            ImGui::ImGeeCompat::SetWindowFontScale(scale);
            if (wrap_w < 0.0f) {
                MD::Text(std::string(md_text), &local_md);
            } else {
                MD::TextWrapped(std::string(md_text), &local_md);
            }
        };
    }
    struct CodeBlockTooltipBridgeRunner {
        CodeBlockTooltipBridgeRunner() {
            InitializeCodeBlockTooltipBridge();
#if defined(CONTRIB_ICONS_AVAILABLE)
            ImGui::Detail::GetIconTooltipHandler() = [](const char* tooltip) {
                if (tooltip && *tooltip) {
                    ImGui::TimedTooltip::TextMD("%s", tooltip);
                }
            };
#endif
        }
    };
    static CodeBlockTooltipBridgeRunner s_CodeBlockTooltipBridgeRunner;
} // namespace MarkdownDetail

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_MARKDOWN_EXT_READY && IMGUI_TOOLTIP_EXT_H

#endif // !IMGUI_DISABLE_MARKDOWN

