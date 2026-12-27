// ============================================================================
// ImGee Typography: Inline Styled Text Engine (extensions/Typography/imgui_styled_text.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Provides lightweight, inline rich text rendering without requiring full
// Markdown document overhead. Supports bold, italic, monospace, headings,
// colors, badges, pills, keyboard keys, and named images with continuous
// baseline alignment.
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
#ifndef IMGUI_STYLED_TEXT_H
#define IMGUI_STYLED_TEXT_H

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
        #define IMGUI_STYLED_TEXT_HAS_INTERNAL 1
    #endif
#else
    #include "imgui_internal.h"
    #define IMGUI_STYLED_TEXT_HAS_INTERNAL 1
#endif
#include "imgui_font_roles.h"
#include <algorithm>
#include <string>
#include <vector>
#include <sstream>
#include <cstdarg>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <cmath>

#if defined(__has_include)
    #if __has_include("../../imgee_host_backend.h")
        #include "../../imgee_host_backend.h"
    #elif __has_include("imgee_host_backend.h")
        #include "imgee_host_backend.h"
    #endif
#else
    #include "../../imgee_host_backend.h"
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
        #define IMGUI_STYLED_TEXT_HAS_BADGES 1
    #endif
#else
    #include "../../widgets/imgui_badges.h"
    #define IMGUI_STYLED_TEXT_HAS_BADGES 1
#endif
#endif

#if !defined(IMGEE_DISABLE_ICONS) && \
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
        #define IMGUI_STYLED_TEXT_HAS_ICONS 1
    #endif
#else
    #include "../../widgets/imgui_icons.h"
    #define IMGUI_STYLED_TEXT_HAS_ICONS 1
#endif
#endif

namespace ImGui {

#ifndef IMGUI_IMAGE_NAMED_DECLARED
#define IMGUI_IMAGE_NAMED_DECLARED
#if !defined(IMGEE_NO_IMGWINDOW_BRIDGE) && (defined(IMGWINDOW_H) || (defined(__has_include) && __has_include("ImgWindow.h")))
    // Forward declare ImageNamed (implemented in ImgWindow.cpp when bridged to ImgWindow)
    IMGUI_API void ImageNamed(const char* name, const ImVec2& size = ImVec2(0.0f, 0.0f), const ImVec2& uv0 = ImVec2(0.0f, 0.0f), const ImVec2& uv1 = ImVec2(1.0f, 1.0f), const ImVec4& tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f), const ImVec4& border_col = ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
#else
    // Standalone header-only ImageNamed backed by ImGee::HostBackend and ImGui::SetNamedTextureResolver
    inline void ImageNamed(const char* name, const ImVec2& size = ImVec2(0.0f, 0.0f), const ImVec2& uv0 = ImVec2(0.0f, 0.0f), const ImVec2& uv1 = ImVec2(1.0f, 1.0f), const ImVec4& tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f), const ImVec4& border_col = ImVec4(0.0f, 0.0f, 0.0f, 0.0f)) {
        if (!name || !*name) return;
        ImVec2 nativeSize(0.0f, 0.0f);
        ImTextureID tex = (ImTextureID)0;
#if defined(IMGEE_HOST_BACKEND_H)
        const ImGee::HostBackend& backend = ImGee::GetHostBackend();
        if (backend.ResolveNamedTexture) {
            tex = backend.ResolveNamedTexture(name, &nativeSize, backend.UserData);
        }
        if (!tex && Detail::GetNamedTextureResolver()) {
            tex = Detail::GetNamedTextureResolver()(name, &nativeSize);
        }
#endif
        if (!tex) return;

        ImVec2 renderSize = size;
        if (renderSize.x <= 0.0f && renderSize.y <= 0.0f) {
            renderSize = nativeSize;
        } else if (renderSize.x <= 0.0f && nativeSize.y > 0.0f) {
            renderSize.x = std::round(renderSize.y * (nativeSize.x / nativeSize.y));
        } else if (renderSize.y <= 0.0f && nativeSize.x > 0.0f) {
            renderSize.y = std::round(renderSize.x * (nativeSize.y / nativeSize.x));
        }
        if (renderSize.x <= 0.0f || renderSize.y <= 0.0f) return;

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
        if (border_col.w > 0.0f) {
            const float border_size = ImGui::GetStyle().ImageBorderSize;
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, border_size > 1.0f ? border_size : 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Border, border_col);
            ImGui::ImageWithBg(tex, renderSize, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, 0.0f);
            ImGui::ImageWithBg(tex, renderSize, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleVar();
        }
#else
        ImGui::Image(tex, renderSize, uv0, uv1, tint_col, border_col);
#endif
    }
#endif
#endif

#ifndef IMGEE_NAMED_COLOR_PARSER_DEFINED
#define IMGEE_NAMED_COLOR_PARSER_DEFINED
    namespace Detail {
        // Unified ImGee named & hex color table shared identically across Markdown and StyledText.
        // Standardizes on Markdown's canonical RGB values for overlapping names and unions all aliases.
        inline bool ParseNamedOrHexColor(const char* raw, size_t len, ImVec4& out_col) {
            if (!raw || len == 0) return false;

            std::string str(raw, len);
            size_t t0 = 0;
            while (t0 < str.size() && (str[t0] == ' ' || str[t0] == '\t' || str[t0] == '\r' || str[t0] == '\n')) ++t0;
            size_t t1 = str.size();
            while (t1 > t0 && (str[t1 - 1] == ' ' || str[t1 - 1] == '\t' || str[t1 - 1] == '\r' || str[t1 - 1] == '\n')) --t1;
            if (t0 >= t1) return false;
            if (t0 > 0 || t1 < str.size()) str = str.substr(t0, t1 - t0);

            for (char& c : str) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

            // Strip optional key= prefix
            if (str.rfind("bgcolor=", 0) == 0)      str.erase(0, 8);
            else if (str.rfind("bgcol=", 0) == 0)   str.erase(0, 6);
            else if (str.rfind("bg=", 0) == 0)      str.erase(0, 3);
            else if (str.rfind("fgcolor=", 0) == 0) str.erase(0, 8);
            else if (str.rfind("fgcol=", 0) == 0)   str.erase(0, 6);
            else if (str.rfind("fg=", 0) == 0)      str.erase(0, 3);
            else if (str.rfind("color=", 0) == 0)   str.erase(0, 6);
            else if (str.rfind("col=", 0) == 0)     str.erase(0, 4);
            else if (str.rfind("text=", 0) == 0)    str.erase(0, 5);
            else if (str.rfind("border=", 0) == 0)  str.erase(0, 7);
            else if (str.rfind("bcolor=", 0) == 0)  str.erase(0, 7);
            else if (str.rfind("bcol=", 0) == 0)    str.erase(0, 5);

            if (str.size() >= 2 && ((str.front() == '"' && str.back() == '"') || (str.front() == '\'' && str.back() == '\''))) {
                str = str.substr(1, str.size() - 2);
            }
            if (str.empty()) return false;

            // Canonical named UI colors (Markdown palette + union of all StyledText aliases)
            if (str == "red")                                             { out_col = ImVec4(0.95f, 0.25f, 0.25f, 1.0f); return true; }
            if (str == "green")                                           { out_col = ImVec4(0.25f, 0.85f, 0.35f, 1.0f); return true; }
            if (str == "blue")                                            { out_col = ImVec4(0.30f, 0.65f, 1.00f, 1.0f); return true; }
            if (str == "yellow")                                          { out_col = ImVec4(1.00f, 0.85f, 0.20f, 1.0f); return true; }
            if (str == "orange")                                          { out_col = ImVec4(1.00f, 0.647f, 0.00f, 1.0f); return true; }
            if (str == "amber")                                           { out_col = ImVec4(245.0f / 255.0f, 158.0f / 255.0f, 11.0f / 255.0f, 1.0f); return true; }
            if (str == "gold")                                            { out_col = ImVec4(1.00f, 0.84f, 0.00f, 1.0f); return true; }
            if (str == "cyan")                                            { out_col = ImVec4(0.20f, 0.85f, 0.95f, 1.0f); return true; }
            if (str == "magenta")                                         { out_col = ImVec4(0.90f, 0.30f, 0.90f, 1.0f); return true; }
            if (str == "purple" || str == "violet")                       { out_col = ImVec4(0.60f, 0.25f, 0.90f, 1.0f); return true; }
            if (str == "white")                                           { out_col = ImVec4(1.00f, 1.00f, 1.00f, 1.0f); return true; }
            if (str == "black")                                           { out_col = ImVec4(0.00f, 0.00f, 0.00f, 1.0f); return true; }
            if (str == "gray" || str == "grey")                           { out_col = ImVec4(0.60f, 0.60f, 0.60f, 1.0f); return true; }
            if (str == "dim" || str == "dimmed")                          { out_col = ImVec4(127.0f / 255.0f, 140.0f / 255.0f, 141.0f / 255.0f, 1.0f); return true; }
            if (str == "dark")                                            { out_col = ImVec4(0.18f, 0.18f, 0.22f, 1.0f); return true; }
            if (str == "light")                                           { out_col = ImVec4(0.90f, 0.90f, 0.92f, 1.0f); return true; }
            if (str == "danger" || str == "error" || str == "critical")   { out_col = ImVec4(0.85f, 0.15f, 0.15f, 1.0f); return true; }
            if (str == "warning" || str == "warn")                        { out_col = ImVec4(0.95f, 0.75f, 0.10f, 1.0f); return true; }
            if (str == "success" || str == "ok")                          { out_col = ImVec4(0.15f, 0.70f, 0.25f, 1.0f); return true; }
            if (str == "info" || str == "primary")                        { out_col = ImVec4(0.20f, 0.55f, 0.90f, 1.0f); return true; }

            // Hex formats: #RGB, #RGBA, #RRGGBB, #RRGGBBAA, 0xRRGGBB, 0xRRGGBBAA, bare hex
            size_t start = 0;
            if (str[0] == '#') {
                start = 1;
            } else if (str.size() >= 2 && str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) {
                start = 2;
            } else if (std::isxdigit(static_cast<unsigned char>(str[0]))) {
                start = 0;
            } else {
                return false;
            }

            const size_t hexLen = str.size() - start;
            if (hexLen != 3 && hexLen != 4 && hexLen != 6 && hexLen != 8) return false;

            unsigned long long val = 0;
            for (size_t i = start; i < str.size(); ++i) {
                const unsigned char uc = static_cast<unsigned char>(str[i]);
                unsigned long long digit = 0;
                if (uc >= '0' && uc <= '9')      digit = static_cast<unsigned long long>(uc - '0');
                else if (uc >= 'a' && uc <= 'f') digit = static_cast<unsigned long long>(10 + (uc - 'a'));
                else if (uc >= 'A' && uc <= 'F') digit = static_cast<unsigned long long>(10 + (uc - 'A'));
                else return false;
                val = (val << 4) | digit;
            }

            if (hexLen == 3) {
                const unsigned int r = static_cast<unsigned int>((val >> 8) & 0xF);
                const unsigned int g = static_cast<unsigned int>((val >> 4) & 0xF);
                const unsigned int b = static_cast<unsigned int>(val & 0xF);
                out_col = ImVec4(((r << 4) | r) / 255.0f, ((g << 4) | g) / 255.0f, ((b << 4) | b) / 255.0f, 1.0f);
                return true;
            }
            if (hexLen == 4) {
                const unsigned int r = static_cast<unsigned int>((val >> 12) & 0xF);
                const unsigned int g = static_cast<unsigned int>((val >> 8) & 0xF);
                const unsigned int b = static_cast<unsigned int>((val >> 4) & 0xF);
                const unsigned int a = static_cast<unsigned int>(val & 0xF);
                out_col = ImVec4(((r << 4) | r) / 255.0f, ((g << 4) | g) / 255.0f, ((b << 4) | b) / 255.0f, ((a << 4) | a) / 255.0f);
                return true;
            }
            if (hexLen == 6) {
                out_col = ImVec4(
                    static_cast<float>((val >> 16) & 0xFF) / 255.0f,
                    static_cast<float>((val >> 8) & 0xFF) / 255.0f,
                    static_cast<float>(val & 0xFF) / 255.0f,
                    1.0f);
                return true;
            }
            out_col = ImVec4(
                static_cast<float>((val >> 24) & 0xFF) / 255.0f,
                static_cast<float>((val >> 16) & 0xFF) / 255.0f,
                static_cast<float>((val >> 8) & 0xFF) / 255.0f,
                static_cast<float>(val & 0xFF) / 255.0f);
            return true;
        }
    } // namespace Detail
#endif // IMGEE_NAMED_COLOR_PARSER_DEFINED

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

    namespace Detail {

        // Helper to parse hex colors: #RGB, #RGBA, #RRGGBB, #RRGGBBAA
        inline bool ParseHexColor(const char* s, size_t len, ImU32& outColor) {
            if (len == 0) return false;
            if (s[0] == '#') { s++; len--; }
            if (len != 3 && len != 4 && len != 6 && len != 8) return false;

            char buf[9] = { 0 };
            std::memcpy(buf, s, len);
            char* end = nullptr;
            unsigned long val = std::strtoul(buf, &end, 16);
            if (end != buf + len) return false;

            unsigned int r = 255, g = 255, b = 255, a = 255;
            if (len == 3) {
                r = ((val >> 8) & 0xF) * 17;
                g = ((val >> 4) & 0xF) * 17;
                b = (val & 0xF) * 17;
            } else if (len == 4) {
                r = ((val >> 12) & 0xF) * 17;
                g = ((val >> 8) & 0xF) * 17;
                b = ((val >> 4) & 0xF) * 17;
                a = (val & 0xF) * 17;
            } else if (len == 6) {
                r = (val >> 16) & 0xFF;
                g = (val >> 8) & 0xFF;
                b = val & 0xFF;
            } else if (len == 8) {
                r = (val >> 24) & 0xFF;
                g = (val >> 16) & 0xFF;
                b = (val >> 8) & 0xFF;
                a = val & 0xFF;
            }
            outColor = IM_COL32(r, g, b, a);
            return true;
        }

        // Helper to parse color names or hex strings via the shared canonical table
        inline bool ParseColor(const char* s, size_t len, ImU32& outColor) {
            ImVec4 col;
            if (!ParseNamedOrHexColor(s, len, col)) return false;
            outColor = ImGui::ColorConvertFloat4ToU32(col);
            return true;
        }

        // Inline style attributes shared across <style>, <color>, <u>, <s>, size tags, and registered style tags
        struct StyledTagAttrs {
            bool  has_fg       = false;
            ImU32 fg_col       = 0;
            bool  has_bg       = false;
            ImU32 bg_col       = 0;
            bool  is_bold      = false;
            bool  is_italic    = false;
            bool  is_mono      = false;
            bool  is_underline = false;
            bool  is_strike    = false;
        };

        inline void ParseStyledTagAttrs(const std::string& attrStr, StyledTagAttrs& out, bool bare_color_is_bg = false) {
            if (attrStr.empty()) return;

            auto stripQuotes = [](std::string s) -> std::string {
                if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
                    return s.substr(1, s.size() - 2);
                }
                return s;
            };

            std::string p = attrStr;
            size_t p_trim = 0;
            while (p_trim < p.size() && (p[p_trim] == ' ' || p[p_trim] == '\t')) ++p_trim;
            if (p_trim < p.size() && p[p_trim] == '=') {
                p.erase(0, p_trim + 1);
            }

            size_t pos = 0;
            while (pos < p.size()) {
                while (pos < p.size() && (p[pos] == ' ' || p[pos] == '\t' || p[pos] == ',' || p[pos] == ';')) ++pos;
                if (pos >= p.size()) break;
                size_t end = pos;
                char in_quote = 0;
                while (end < p.size()) {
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
                pos = end;
                while (!token.empty() && (token.back() == '/' || token.back() == '>')) token.pop_back();
                if (token.empty()) continue;

                std::string t = token;
                for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

                if (t == "bolditalic" || t == "bi" || t == "bold-italic" || t == "style=bolditalic" || t == "font=bolditalic") {
                    out.is_bold = true;
                    out.is_italic = true;
                } else if (t == "bold" || t == "b" || t == "font=bold" || t == "style=bold") {
                    out.is_bold = true;
                } else if (t == "italic" || t == "italics" || t == "i" || t == "font=italic" || t == "style=italic") {
                    out.is_italic = true;
                } else if (t == "mono" || t == "monospace" || t == "code" || t == "m" || t == "font=mono" || t == "style=mono") {
                    out.is_mono = true;
                } else if (t == "strike" || t == "strikethrough" || t == "del" || t == "s") {
                    out.is_strike = true;
                } else if (t == "underline" || t == "u" || t == "ins") {
                    out.is_underline = true;
                } else if (t.rfind("fgcolor=", 0) == 0 || t.rfind("fgcol=", 0) == 0 || t.rfind("fg=", 0) == 0 ||
                           t.rfind("textcolor=", 0) == 0 || t.rfind("textcol=", 0) == 0 || t.rfind("text=", 0) == 0 ||
                           t.rfind("color=", 0) == 0 || t.rfind("col=", 0) == 0 || t.rfind("style=", 0) == 0 ||
                           t.rfind("color:", 0) == 0 || t.rfind("col:", 0) == 0 || t.rfind("fg:", 0) == 0) {
                    const size_t sep = token.find_first_of("=:");
                    const std::string val = stripQuotes(token.substr(sep + 1));
                    ImU32 ucol = 0;
                    if (!val.empty() && ParseColor(val.c_str(), val.size(), ucol)) {
                        out.has_fg = true;
                        out.fg_col = ucol;
                    }
                } else if (t.rfind("background=", 0) == 0 || t.rfind("bgcolor=", 0) == 0 ||
                           t.rfind("bgcol=", 0) == 0 || t.rfind("bg=", 0) == 0 || t.rfind("fill=", 0) == 0 ||
                           t.rfind("bg:", 0) == 0 || t.rfind("bgcolor:", 0) == 0) {
                    const size_t sep = token.find_first_of("=:");
                    const std::string val = stripQuotes(token.substr(sep + 1));
                    ImU32 ucol = 0;
                    if (!val.empty() && ParseColor(val.c_str(), val.size(), ucol)) {
                        out.has_bg = true;
                        out.bg_col = ucol;
                    }
                } else {
                    const std::string val = stripQuotes(token);
                    ImU32 ucol = 0;
                    if (!val.empty() && ParseColor(val.c_str(), val.size(), ucol)) {
                        if (bare_color_is_bg && !out.has_bg) {
                            out.has_bg = true;
                            out.bg_col = ucol;
                        } else {
                            out.has_fg = true;
                            out.fg_col = ucol;
                        }
                    }
                }
            }
        }

        // Helper to extract attribute values e.g. color=#hex or width=120
        inline bool ExtractAttribute(const std::string& tag, const std::string& attrName, std::string& outVal) {
            size_t pos = tag.find(attrName + "=");
            if (pos == std::string::npos) {
                pos = tag.find(attrName + ":");
                if (pos == std::string::npos) return false;
            }
            pos += attrName.length() + 1;
            if (pos >= tag.length()) return false;

            char quote = 0;
            if (tag[pos] == '"' || tag[pos] == '\'') {
                quote = tag[pos++];
            }
            size_t end = pos;
            if (quote) {
                end = tag.find(quote, pos);
                if (end == std::string::npos) end = tag.length();
            } else {
                while (end < tag.length() && !std::isspace(tag[end]) && tag[end] != '>' && tag[end] != '/') {
                    end++;
                }
            }
            outVal = tag.substr(pos, end - pos);
            return !outVal.empty();
        }

        // Unified capsule attribute spec (shared by <badge>/<tag>, <pill>, and <key>/<kbd>/<kdb>/<keycap>)
        // matching Markdown's capsule attribute grammar 1:1.
        struct StyledCapsuleSpec {
            bool        is_self_closing = false;
            bool        has_bg          = false;
            bool        bg_is_default   = false;
            bool        has_fg          = false;
            bool        is_bold         = false;
            bool        is_italic       = false;
            bool        is_mono         = false;
            ImVec4      bg_col          = ImVec4(0.25f, 0.25f, 0.30f, 1.0f);
            ImVec4      fg_col          = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
            std::string icon_name;
        };

        inline bool ParseStyledCapsuleColor(const std::string& raw, ImVec4& out_col, bool& out_is_default) {
            out_is_default = false;
            if (raw.empty()) return false;
            std::string s = raw;
            for (char& c : s) c = (char)std::tolower(static_cast<unsigned char>(c));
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
            ImU32 ucol = 0;
            if (ParseColor(raw.c_str(), raw.size(), ucol)) {
                out_col = ImGui::ColorConvertU32ToFloat4(ucol);
                return true;
            }
            return false;
        }

        inline void ParseStyledCapsuleTag(const std::string& tagStr, StyledCapsuleSpec& out) {
            out = StyledCapsuleSpec();
            if (tagStr.empty()) return;

            std::string work = tagStr;
            size_t end_trim = work.find_last_not_of(" \t\r\n");
            if (end_trim == std::string::npos) return;
            work.erase(end_trim + 1);
            if (!work.empty() && work.back() == '/') {
                out.is_self_closing = true;
                work.pop_back();
                end_trim = work.find_last_not_of(" \t\r\n");
                if (end_trim == std::string::npos) return;
                work.erase(end_trim + 1);
            }

            // Skip tag name (up to whitespace or '=' shorthand like <key=white>)
            size_t pos = work.find_first_of(" \t=");
            if (pos == std::string::npos) return;

            auto stripQuotes = [](std::string s) -> std::string {
                if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
                    return s.substr(1, s.size() - 2);
                }
                return s;
            };

            if (work[pos] == '=') {
                ++pos; // Advance past shorthand '=' so first token becomes bg shorthand
            }

            bool bg_from_bare = false;
            while (pos < work.size()) {
                while (pos < work.size() && (work[pos] == ' ' || work[pos] == '\t' || work[pos] == ',' || work[pos] == ';')) ++pos;
                if (pos >= work.size()) break;
                size_t tok_end = pos;
                char in_quote = 0;
                while (tok_end < work.size()) {
                    const char ch = work[tok_end];
                    if (in_quote) {
                        if (ch == in_quote) in_quote = 0;
                        ++tok_end;
                    } else {
                        if (ch == '"' || ch == '\'') {
                            in_quote = ch;
                            ++tok_end;
                        } else if (ch == ' ' || ch == '\t' || ch == ',' || ch == ';') {
                            break;
                        } else {
                            ++tok_end;
                        }
                    }
                }
                std::string token = work.substr(pos, tok_end - pos);
                pos = tok_end;
                if (token.empty() || token == "/") continue;

                std::string t = token;
                for (char& c : t) c = (char)std::tolower(static_cast<unsigned char>(c));

                if (t == "bolditalic" || t == "bi" || t == "bold-italic" || t == "style=bolditalic" || t == "font=bolditalic") {
                    out.is_bold = true;
                    out.is_italic = true;
                } else if (t == "bold" || t == "b" || t == "font=bold" || t == "style=bold") {
                    out.is_bold = true;
                } else if (t == "italic" || t == "italics" || t == "i" || t == "font=italic" || t == "style=italic") {
                    out.is_italic = true;
                } else if (t == "mono" || t == "monospace" || t == "code" || t == "m" || t == "font=mono" || t == "style=mono") {
                    out.is_mono = true;
                } else if (t.rfind("icon=", 0) == 0) {
                    out.icon_name = stripQuotes(token.substr(5));
                } else if (t.rfind("img=", 0) == 0) {
                    out.icon_name = stripQuotes(token.substr(4));
                } else if (t.rfind("image=", 0) == 0) {
                    out.icon_name = stripQuotes(token.substr(6));
                } else if (t.rfind("fgcolor=", 0) == 0 || t.rfind("fgcol=", 0) == 0 || t.rfind("fg=", 0) == 0 ||
                           t.rfind("textcolor=", 0) == 0 || t.rfind("textcol=", 0) == 0 || t.rfind("text=", 0) == 0) {
                    size_t eq = token.find('=');
                    std::string val = stripQuotes(token.substr(eq + 1));
                    ImVec4 col;
                    bool is_def = false;
                    if (ParseStyledCapsuleColor(val, col, is_def) && !is_def) {
                        out.fg_col = col;
                        out.has_fg = true;
                    }
                } else if (t.rfind("background=", 0) == 0 || t.rfind("bgcolor=", 0) == 0 ||
                           t.rfind("bgcol=", 0) == 0 || t.rfind("bg=", 0) == 0 || t.rfind("fill=", 0) == 0) {
                    size_t eq = token.find('=');
                    std::string val = stripQuotes(token.substr(eq + 1));
                    ImVec4 col;
                    bool is_def = false;
                    if (ParseStyledCapsuleColor(val, col, is_def)) {
                        if (bg_from_bare && out.has_bg && !out.bg_is_default && !out.has_fg) {
                            out.fg_col = out.bg_col;
                            out.has_fg = true;
                        }
                        out.bg_col = col;
                        out.bg_is_default = is_def;
                        out.has_bg = true;
                        bg_from_bare = false;
                    }
                } else if (t.rfind("color=", 0) == 0 || t.rfind("col=", 0) == 0) {
                    size_t eq = token.find('=');
                    std::string val = stripQuotes(token.substr(eq + 1));
                    ImVec4 col;
                    bool is_def = false;
                    if (ParseStyledCapsuleColor(val, col, is_def)) {
                        if (!out.has_bg) {
                            out.bg_col = col;
                            out.bg_is_default = is_def;
                            out.has_bg = true;
                            bg_from_bare = false;
                        } else if (!is_def) {
                            out.fg_col = col;
                            out.has_fg = true;
                        }
                    }
                } else {
                    std::string val = stripQuotes(token);
                    ImVec4 col;
                    bool is_def = false;
                    if (ParseStyledCapsuleColor(val, col, is_def)) {
                        if (!out.has_bg) {
                            out.bg_col = col;
                            out.bg_is_default = is_def;
                            out.has_bg = true;
                            bg_from_bare = true;
                        } else if (!out.has_fg && !is_def) {
                            out.fg_col = col;
                            out.has_fg = true;
                        }
                    }
                }
            }
        }

    } // namespace Detail

#ifndef IMGEE_TEXT_SEARCH_HOOK_DEFINED
#define IMGEE_TEXT_SEARCH_HOOK_DEFINED
    namespace Detail {
        typedef void (*TextSearchHighlightHookFn)(const char* text, const char* text_end);
        inline TextSearchHighlightHookFn& GetTextSearchHighlightHook() {
            static TextSearchHighlightHookFn s_Fn = nullptr;
            return s_Fn;
        }
    } // namespace Detail
#endif

    namespace Detail {

        // Core inline XML-tag styled text renderer.
        // Never parses Markdown syntax (*, _, #, >, backticks, etc.) in either
        // single-line (wrap = false) or word/capsule-wrapped (wrap = true) mode.
        inline void StyledTextImpl(const char* text, const char* text_end, bool wrap) {
            if (!text) return;
            if (!text_end) text_end = text + std::strlen(text);
            if (text >= text_end) return;

            const float line_start_x = ImGui::GetCursorScreenPos().x;
            float wrap_max_x = line_start_x + ImGui::GetContentRegionAvail().x;
            if (wrap) {
#if defined(IMGUI_STYLED_TEXT_HAS_INTERNAL) || defined(IMGUI_INTERNAL_H)
                if (ImGuiWindow* win = ImGui::GetCurrentWindow()) {
                    const float twp = win->DC.TextWrapPos;
                    const float wrap_w = ImGui::CalcWrapWidthForPos(ImGui::GetCursorScreenPos(), (twp >= 0.0f) ? twp : 0.0f);
                    if (wrap_w > 0.0f && wrap_w < 1.0e8f) {
                        wrap_max_x = line_start_x + wrap_w;
                    }
                }
#endif
                if (wrap_max_x < line_start_x + 1.0f) {
                    wrap_max_x = line_start_x + 1.0f;
                }
            }

            bool needSameLine = false;
            bool softWrapped  = false;

            struct StyledTagFrame {
                std::string close_name;
                bool        pushed_font     = false;
                float       prev_scale_mult = 1.0f;
                bool        pushed_fg_color = false;
                bool        has_bg          = false;
                ImU32       bg_col          = 0;
                bool        is_underline    = false;
                bool        is_strike       = false;
                bool        decor_has_col   = false;
                ImU32       decor_col       = 0;
            };
            std::vector<StyledTagFrame> tagStack;
            float curScaleMult = 1.0f;

            auto emitRawRun = [&](const char* start, const char* end) {
                if (start >= end) return;
                if (needSameLine) ImGui::SameLine(0.0f, 0.0f);
                ImU32 activeBg = 0;
                bool  hasActiveBg = false;
                for (size_t bi = tagStack.size(); bi > 0; --bi) {
                    if (tagStack[bi - 1].has_bg) {
                        activeBg = tagStack[bi - 1].bg_col;
                        hasActiveBg = true;
                        break;
                    }
                }
                if (hasActiveBg) {
                    const ImVec2 runPos = ImGui::GetCursorScreenPos();
                    const ImVec2 runSz  = ImGui::CalcTextSize(start, end, false);
                    const float fontSz  = ImGui::GetFontSize();
                    const float sc      = (fontSz > 0.0f) ? (fontSz / 14.0f) : 1.0f;
                    const float padX    = 2.0f * sc;
                    const float padY    = 1.0f * sc;
                    if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
                        dl->AddRectFilled(
                            ImVec2(runPos.x - padX, runPos.y - padY),
                            ImVec2(runPos.x + runSz.x + padX, runPos.y + fontSz + padY),
                            activeBg,
                            3.0f * sc);
                    }
                }
                if (Detail::TextSearchHighlightHookFn hook = Detail::GetTextSearchHighlightHook()) {
                    hook(start, end);
                }
                ImGui::TextUnformatted(start, end);
                if (!tagStack.empty()) {
                    const ImVec2 r_min = ImGui::GetItemRectMin();
                    const ImVec2 r_max = ImGui::GetItemRectMax();
                    if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
                        if (r_max.x > r_min.x) {
                            for (const StyledTagFrame& fr : tagStack) {
                                if (!fr.is_underline && !fr.is_strike) continue;
                                const ImU32 lineCol = fr.decor_has_col ? fr.decor_col : ImGui::GetColorU32(ImGuiCol_Text);
                                if (fr.is_strike) {
                                    const float midY = std::floor((r_min.y + r_max.y) * 0.5f);
                                    dl->AddLine(ImVec2(r_min.x, midY), ImVec2(r_max.x, midY), lineCol, 1.0f);
                                }
                                if (fr.is_underline) {
                                    const float underY = std::floor(r_max.y - 1.0f);
                                    dl->AddLine(ImVec2(r_min.x, underY), ImVec2(r_max.x, underY), lineCol, 1.0f);
                                }
                            }
                        }
                    }
                }
                needSameLine = true;
                softWrapped  = false;
            };

            auto placeInlineItem = [&](float item_w) {
                if (wrap && needSameLine) {
                    const float next_x = ImGui::GetItemRectMax().x;
                    if (next_x + item_w > wrap_max_x + 0.5f) {
                        needSameLine = false;
                        softWrapped  = true;
                    }
                }
                if (needSameLine) ImGui::SameLine(0.0f, 0.0f);
            };

            auto emitTextRun = [&](const char* start, const char* end) {
                if (start >= end) return;
                if (!wrap) {
                    emitRawRun(start, end);
                    return;
                }
                const char* p = start;
                while (p < end) {
                    if (softWrapped && !needSameLine) {
                        while (p < end && (*p == ' ' || *p == '\t')) {
                            ++p;
                        }
                        softWrapped = false;
                        if (p >= end) break;
                    }

                    const float cur_x = needSameLine ? ImGui::GetItemRectMax().x : line_start_x;
                    const char* chunk_start = p;
                    const char* chunk_end   = p;
                    const char* scan        = p;

                    while (scan < end) {
                        const char* ws_end = scan;
                        while (ws_end < end && (*ws_end == ' ' || *ws_end == '\t')) {
                            ++ws_end;
                        }
                        const char* word_end = ws_end;
                        while (word_end < end && *word_end != ' ' && *word_end != '\t') {
                            ++word_end;
                        }
                        const float cand_w = ImGui::CalcTextSize(chunk_start, word_end, false).x;
                        if (cur_x + cand_w <= wrap_max_x + 0.5f) {
                            chunk_end = word_end;
                            scan = word_end;
                        } else {
                            if (chunk_end > chunk_start) {
                                break;
                            }
                            if (needSameLine) {
                                needSameLine = false;
                                softWrapped  = true;
                                break;
                            }
                            // Single word wider than the full line width: emit intact to guarantee progress
                            chunk_end = word_end;
                            scan = word_end;
                            break;
                        }
                    }

                    if (chunk_end > chunk_start) {
                        emitRawRun(chunk_start, chunk_end);
                        p = chunk_end;
                        if (p < end) {
                            needSameLine = false;
                            softWrapped  = true;
                        }
                    }
                }
            };

            auto calcCapsuleWidth = [](const char* labelText, const std::string& iconNameStr, bool isPill) -> float {
#if defined(IMGUI_STYLED_TEXT_HAS_BADGES)
                return ImGui::Detail::CalcCapsuleWidth(
                    (labelText && *labelText) ? labelText : nullptr,
                    isPill,
                    (ImTextureID)0,
                    ImVec2(0.0f, 0.0f),
                    iconNameStr.empty() ? nullptr : iconNameStr.c_str());
#else
                (void)iconNameStr;
                (void)isPill;
                if (!labelText || !*labelText) return 0.0f;
                std::string fallback = std::string("[") + labelText + "]";
                return ImGui::CalcTextSize(fallback.c_str(), nullptr, false).x;
#endif
            };

            auto calcKbdWidth = [](const char* keyLabel) -> float {
#if defined(IMGUI_STYLED_TEXT_HAS_BADGES)
                return ImGui::Detail::CalcKbdWidth(keyLabel);
#else
                if (!keyLabel || !*keyLabel) return 0.0f;
                std::string fallback = std::string("[") + keyLabel + "]";
                return ImGui::CalcTextSize(fallback.c_str(), nullptr, false).x;
#endif
            };

            const char* cur = text;

            auto pushScaledRole = [&](ImFontRole role) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                ImFont* f = ImGui::GetFont(role);
                if (!f && ImGui::GetCurrentContext()) {
                    f = ImGui::GetFont();
                }
                const float base_sz = (f && f->LegacySize > 0.0f) ? f->LegacySize : ImGui::GetStyle().FontSizeBase;
                ImGui::PushFont(f, base_sz * curScaleMult);
#else
                ImGui::PushFontRole(role);
#endif
            };

            auto pushSizeTag = [&](float factor, ImFontRole legacyRole, bool resetRegularFamily = false) {
                const float prevScale = curScaleMult;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                (void)legacyRole;
                ImFont* f = resetRegularFamily ? ImGui::GetFont(ImFontRole::Regular) : ImGui::GetFont();
                if (!f && ImGui::GetCurrentContext()) {
                    f = ImGui::GetFont();
                }
                const float base_sz = (f && f->LegacySize > 0.0f) ? f->LegacySize : ImGui::GetStyle().FontSizeBase;
                curScaleMult = factor;
                ImGui::PushFont(f, base_sz * curScaleMult);
#else
                (void)factor;
                (void)resetRegularFamily;
                ImGui::PushFontRole(legacyRole);
#endif
                return prevScale;
            };

            auto pushTagAttrs = [&](const std::string& closeName, const Detail::StyledTagAttrs& attrs,
                                    bool alreadyPushedFont, float prevScale) {
                StyledTagFrame frame;
                frame.close_name      = closeName;
                frame.pushed_font     = alreadyPushedFont;
                frame.prev_scale_mult = prevScale;

                if (!alreadyPushedFont) {
                    if (attrs.is_mono) {
                        pushScaledRole(ImFontRole::Monospace);
                        frame.pushed_font = true;
                    } else if (attrs.is_bold && attrs.is_italic) {
                        pushScaledRole(ImFontRole::BoldItalic);
                        frame.pushed_font = true;
                    } else if (attrs.is_bold) {
                        pushScaledRole(ImFontRole::Bold);
                        frame.pushed_font = true;
                    } else if (attrs.is_italic) {
                        pushScaledRole(ImFontRole::Italic);
                        frame.pushed_font = true;
                    }
                }

                bool effectiveHasFg = attrs.has_fg;
                ImU32 effectiveFg   = attrs.fg_col;
                if (attrs.has_bg) {
                    frame.has_bg = true;
                    frame.bg_col = attrs.bg_col;
                    if (!effectiveHasFg) {
                        const ImVec4 bgF  = ImGui::ColorConvertU32ToFloat4(attrs.bg_col);
                        const ImVec4 winB = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                        const float a = bgF.w;
                        const ImVec4 eff(bgF.x * a + winB.x * (1.0f - a),
                                         bgF.y * a + winB.y * (1.0f - a),
                                         bgF.z * a + winB.z * (1.0f - a), 1.0f);
                        const float lum = eff.x * 0.299f + eff.y * 0.587f + eff.z * 0.114f;
                        if (lum > 0.60f) {
                            effectiveFg    = IM_COL32(26, 31, 38, 255);
                            effectiveHasFg = true;
                        } else if (lum < 0.35f) {
                            effectiveFg    = IM_COL32(255, 255, 255, 255);
                            effectiveHasFg = true;
                        }
                    }
                }
                if (effectiveHasFg) {
                    ImGui::PushStyleColor(ImGuiCol_Text, effectiveFg);
                    frame.pushed_fg_color = true;
                }
                frame.is_strike     = attrs.is_strike;
                frame.is_underline  = attrs.is_underline;
                frame.decor_has_col = effectiveHasFg;
                frame.decor_col     = effectiveFg;
                tagStack.push_back(frame);
            };

            auto popTagFrameAt = [&](size_t idx) {
                const StyledTagFrame frame = tagStack[idx];
                if (frame.pushed_font) {
                    curScaleMult = frame.prev_scale_mult;
                    ImGui::PopFontRole();
                }
                if (frame.pushed_fg_color) {
                    ImGui::PopStyleColor();
                }
                tagStack.erase(tagStack.begin() + static_cast<std::ptrdiff_t>(idx));
            };

            auto canonicalTagGroup = [](const std::string& n) -> const char* {
                if (n == "b" || n == "strong") return "b";
                if (n == "i" || n == "em") return "i";
                if (n == "mono" || n == "code") return "mono";
                if (n == "u" || n == "ins") return "u";
                if (n == "s" || n == "del" || n == "strike") return "s";
                if (n == "color" || n == "col" || n == "style") return "style";
                if (n == "bg" || n == "highlight" || n == "backdrop") return "bg";
                if (n == "h1" || n == "h2" || n == "h3" ||
                    n == "small" || n == "tiny" || n == "big" || n == "large" ||
                    n == "huge" || n == "regular" || n == "prop" || n == "sans") return "font";
                return nullptr;
            };

            while (cur < text_end) {
                // 1. Literal escape: "\<" or "\>"
                if (*cur == '\\' && cur + 1 < text_end && (cur[1] == '<' || cur[1] == '>')) {
                    emitTextRun(cur + 1, cur + 2);
                    cur += 2;
                    continue;
                }

                // 2. Newline: "\n"
                if (*cur == '\n') {
                    if (!needSameLine) {
                        ImGui::NewLine();
                    }
                    needSameLine = false;
                    softWrapped  = false;
                    cur++;
                    continue;
                }

                // 3. Normal plain text segment before next tag or escape
                if (*cur != '<') {
#if defined(IMGUI_STYLED_TEXT_HAS_ICONS)
                    // 3a. Unified :shortcode: icon lookup (named texture first -> procedural vector fallback)
                    if (*cur == ':') {
                        const bool is_boundary = (cur == text ||
                            (!std::isalnum(static_cast<unsigned char>(cur[-1])) && cur[-1] != ':' && cur[-1] != '\\'));
                        if (is_boundary) {
                            const char* next_colon = nullptr;
                            for (const char* k = cur + 1; k < text_end && (k - cur) < 48 &&
                                                          *k != '\n' && *k != '\r' && *k != ' ' && *k != '\t' && *k != '<'; ++k) {
                                if (*k == ':') { next_colon = k; break; }
                            }
                            if (next_colon && next_colon > cur + 1) {
                                std::string candidate(cur + 1, static_cast<size_t>(next_colon - (cur + 1)));
                                ImVec2 tex_sz(0.0f, 0.0f);
                                const bool has_named = (ImGui::ResolveNamedIconTexture(candidate.c_str(), &tex_sz) != (ImTextureID)0);
                                std::string resolved_name = has_named ? candidate : NormalizeIconName(candidate.c_str());
                                if (has_named || IsVectorIcon(resolved_name.c_str())) {
                                    const float icon_sz = ImGui::GetFontSize() * 0.90f;
                                    const float est_w = (has_named && tex_sz.x > 0.0f && tex_sz.y > 0.0f)
                                        ? std::round(icon_sz * (tex_sz.x / tex_sz.y))
                                        : icon_sz;
                                    placeInlineItem(est_w);
                                    ImGui::Icon(resolved_name.c_str());
                                    needSameLine = true;
                                    softWrapped  = false;
                                    cur = next_colon + 1;
                                    continue;
                                }
                            }
                        }
                    }
                    if (cur + 2 < text_end &&
                        (unsigned char)cur[0] == 0xE2 &&
                        (unsigned char)cur[1] == 0x86 &&
                        ((unsigned char)cur[2] >= 0x90 && (unsigned char)cur[2] <= 0x93)) {
                        static const char* const kArrNames[4] = { "arrow-left", "arrow-up", "arrow-right", "arrow-down" };
                        placeInlineItem(ImGui::GetFontSize() * 0.90f);
                        ImGui::Icon(kArrNames[(unsigned char)cur[2] - 0x90]);
                        needSameLine = true;
                        softWrapped  = false;
                        cur += 3;
                        continue;
                    }
                    if (cur + 3 < text_end &&
                        (unsigned char)cur[0] == 0xF0 &&
                        (unsigned char)cur[1] == 0x9F &&
                        (unsigned char)cur[2] == 0x90 &&
                        ((unsigned char)cur[3] == 0x89 || (unsigned char)cur[3] == 0xB2)) {
                        placeInlineItem(ImGui::GetFontSize() * 0.90f);
                        ImGui::Icon(((unsigned char)cur[3] == 0x89) ? "ouroboros" : "ouroboros-alt");
                        needSameLine = true;
                        softWrapped  = false;
                        cur += 4;
                        continue;
                    }
#endif
                    const char* seg_start = cur;
                    while (cur < text_end && *cur != '<' && *cur != '\n' && *cur != '\\') {
#if defined(IMGUI_STYLED_TEXT_HAS_ICONS)
                        if (*cur == ':' && cur > seg_start &&
                            !std::isalnum(static_cast<unsigned char>(cur[-1])) && cur[-1] != ':' && cur[-1] != '\\') {
                            const char* next_colon = nullptr;
                            for (const char* k = cur + 1; k < text_end && (k - cur) < 48 &&
                                                          *k != '\n' && *k != '\r' && *k != ' ' && *k != '\t' && *k != '<'; ++k) {
                                if (*k == ':') { next_colon = k; break; }
                            }
                            if (next_colon && next_colon > cur + 1) {
                                std::string candidate(cur + 1, static_cast<size_t>(next_colon - (cur + 1)));
                                if (ImGui::IsResolvableIcon(candidate.c_str())) {
                                    break;
                                }
                            }
                        }
                        if ((unsigned char)*cur == 0xE2 && cur + 2 < text_end &&
                            (unsigned char)cur[1] == 0x86 &&
                            ((unsigned char)cur[2] >= 0x90 && (unsigned char)cur[2] <= 0x93)) {
                            break;
                        }
                        if ((unsigned char)*cur == 0xF0 && cur + 3 < text_end &&
                            (unsigned char)cur[1] == 0x9F && (unsigned char)cur[2] == 0x90 &&
                            ((unsigned char)cur[3] == 0x89 || (unsigned char)cur[3] == 0xB2)) {
                            break;
                        }
#endif
                        cur++;
                    }
                    if (cur > seg_start) {
                        emitTextRun(seg_start, cur);
                    }
                    continue;
                }

                // 4. We found '<', parse tag
                const char* tag_start = cur;
                const char* tag_end = cur;
                while (tag_end < text_end && *tag_end != '>') {
                    tag_end++;
                }
                if (tag_end >= text_end) {
                    // Unterminated tag, print as bare text
                    emitTextRun(cur, text_end);
                    break;
                }
                tag_end++; // include '>'

                std::string tagStr(tag_start + 1, tag_end - 1);
                // Trim whitespace
                size_t first = tagStr.find_first_not_of(" \t\r\n");
                size_t last = tagStr.find_last_not_of(" \t\r\n");
                if (first != std::string::npos && last != std::string::npos) {
                    tagStr = tagStr.substr(first, last - first + 1);
                }

                // A. Closing tags
                if (tagStr.rfind("/", 0) == 0) {
                    std::string closeName = tagStr.substr(1);
                    size_t cnEnd = closeName.find_first_of(" \t\r\n/");
                    if (cnEnd != std::string::npos) closeName.erase(cnEnd);
                    for (auto& c : closeName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

                    const char* closeGrp = canonicalTagGroup(closeName);
                    bool isKnownRegistered = false;
                    if (!closeGrp && Detail::GetRegisteredStyleTagLookupHook()) {
                        std::string dummyParams;
                        isKnownRegistered = Detail::GetRegisteredStyleTagLookupHook()(closeName.c_str(), dummyParams);
                    }

                    bool matchedOpen = false;
                    for (size_t fi = tagStack.size(); fi > 0; --fi) {
                        const StyledTagFrame& fr = tagStack[fi - 1];
                        const bool exact = (fr.close_name == closeName);
                        const char* frGrp = canonicalTagGroup(fr.close_name);
                        const bool sameGrp = (closeGrp && frGrp && std::strcmp(closeGrp, frGrp) == 0);
                        if (exact || sameGrp) {
                            popTagFrameAt(fi - 1);
                            matchedOpen = true;
                            break;
                        }
                    }

                    if (matchedOpen || closeGrp != nullptr || isKnownRegistered) {
                        cur = tag_end;
                        continue;
                    }
                    // Unrecognized closing tag: fall through to output literally
                }

                // B. Opening tags
                std::string tagName;
                size_t spacePos = tagStr.find_first_of(" \t>/=");
                if (spacePos != std::string::npos) tagName = tagStr.substr(0, spacePos);
                else tagName = tagStr;
                for (auto& c : tagName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

                std::string tagAttrStr;
                if (spacePos != std::string::npos) {
                    tagAttrStr = tagStr.substr(spacePos);
                }

                // <small> / <tiny>
                if (tagName == "small" || tagName == "tiny") {
                    const float prevScale = pushSizeTag((tagName == "tiny") ? 0.72f : 0.85f,
                                                        (tagName == "tiny") ? ImFontRole::Tiny : ImFontRole::Small);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, prevScale);
                    cur = tag_end;
                    continue;
                }

                // <big> / <large>
                if (tagName == "big" || tagName == "large") {
                    const float prevScale = pushSizeTag(1.25f, ImFontRole::Title);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, prevScale);
                    cur = tag_end;
                    continue;
                }

                // <huge>
                if (tagName == "huge") {
                    const float prevScale = pushSizeTag(1.50f, ImFontRole::BoldLarge);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, prevScale);
                    cur = tag_end;
                    continue;
                }

                // <regular> / <prop> / <sans>
                if (tagName == "regular" || tagName == "prop" || tagName == "sans") {
                    const float prevScale = pushSizeTag(1.00f, ImFontRole::Regular, true);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, prevScale);
                    cur = tag_end;
                    continue;
                }

                // <b> / <strong>
                if (tagName == "b" || tagName == "strong") {
                    pushScaledRole(ImFontRole::Bold);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <i> / <em>
                if (tagName == "i" || tagName == "em") {
                    pushScaledRole(ImFontRole::Italic);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <mono> / <code>
                if (tagName == "mono" || tagName == "code") {
                    pushScaledRole(ImFontRole::Monospace);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <h1..h3>
                if (tagName == "h1" || tagName == "h2" || tagName == "h3") {
                    ImFontRole role = (tagName == "h1") ? ImFontRole::Heading1 :
                                      ((tagName == "h2") ? ImFontRole::Heading2 : ImFontRole::Heading3);
                    pushScaledRole(role);
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    pushTagAttrs(tagName, attrs, true, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <u> / <ins> (underline across wrapped runs)
                if (tagName == "u" || tagName == "ins") {
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    attrs.is_underline = true;
                    pushTagAttrs(tagName, attrs, false, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <s> / <del> / <strike> (strikethrough across wrapped runs)
                if (tagName == "s" || tagName == "del" || tagName == "strike") {
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs);
                    attrs.is_strike = true;
                    pushTagAttrs(tagName, attrs, false, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <color=#hex>, <color=name>, <col ...>, <style ...>
                if (tagName == "color" || tagName == "col" || tagName == "style") {
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs, false);
                    pushTagAttrs(tagName, attrs, false, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // <bg=...>, <highlight=...>, <backdrop=...>
                if (tagName == "bg" || tagName == "highlight" || tagName == "backdrop") {
                    Detail::StyledTagAttrs attrs;
                    Detail::ParseStyledTagAttrs(tagAttrStr, attrs, true);
                    pushTagAttrs(tagName, attrs, false, curScaleMult);
                    cur = tag_end;
                    continue;
                }

                // Unified inline capsule tags: <badge>/<tag>, <pill>, <key>/<kbd>/<kdb>/<keycap>
                // Supports identical attribute grammar, semantic colors, positional colors, inline icons,
                // and self-closing forms as Markdown's unified capsule handler.
                if (tagName == "badge" || tagName == "tag" || tagName == "pill" ||
                    tagName == "key" || tagName == "kbd" || tagName == "kdb" || tagName == "keycap") {
                    Detail::StyledCapsuleSpec spec;
                    Detail::ParseStyledCapsuleTag(tagStr, spec);

                    const bool isKey  = (tagName == "key" || tagName == "kbd" || tagName == "kdb" || tagName == "keycap");
                    const bool isPill = (tagName == "pill");

                    std::string innerText;
                    const char* nextCur = nullptr;
                    if (spec.is_self_closing) {
                        nextCur = tag_end;
                    } else {
                        std::string closeTag = "</" + tagName + ">";
                        const char* closePos = std::strstr(tag_end, closeTag.c_str());
                        if (closePos && closePos < text_end) {
                            innerText.assign(tag_end, static_cast<size_t>(closePos - tag_end));
                            nextCur = closePos + closeTag.length();
                        }
                    }

                    if (nextCur) {
                        bool pushedRole = false;
                        if (spec.is_mono) {
                            pushScaledRole(ImFontRole::Monospace);
                            pushedRole = true;
                        } else if (spec.is_bold && spec.is_italic) {
                            pushScaledRole(ImFontRole::BoldItalic);
                            pushedRole = true;
                        } else if (spec.is_bold) {
                            pushScaledRole(ImFontRole::Bold);
                            pushedRole = true;
                        } else if (spec.is_italic) {
                            pushScaledRole(ImFontRole::Italic);
                            pushedRole = true;
                        }

                        if (isKey) {
                            std::string kbdArg;
                            if (!spec.icon_name.empty() && !innerText.empty()) {
                                kbdArg = "<icon " + spec.icon_name + " /> " + innerText;
                            } else if (!innerText.empty()) {
                                kbdArg = innerText;
                            } else {
                                kbdArg = spec.icon_name;
                            }
                            placeInlineItem(calcKbdWidth(kbdArg.c_str()));
#if defined(IMGUI_STYLED_TEXT_HAS_BADGES)
                            ImGui::Key(kbdArg.c_str(),
                                       (spec.has_bg && !spec.bg_is_default) ? &spec.bg_col : nullptr,
                                       spec.has_fg ? &spec.fg_col : nullptr);
#else
                            ImGui::Text("[%s]", kbdArg.c_str());
#endif
                        } else {
                            placeInlineItem(calcCapsuleWidth(innerText.c_str(), spec.icon_name, isPill));
#if defined(IMGUI_STYLED_TEXT_HAS_BADGES)
                            const ImVec4 defaultBg = isPill ? ImVec4(0.20f, 0.50f, 0.95f, 1.0f) : ImVec4(0.25f, 0.25f, 0.30f, 1.0f);
                            const ImVec4 bgCol = (spec.has_bg && !spec.bg_is_default) ? spec.bg_col : defaultBg;
                            const ImVec4* fgPtr = spec.has_fg ? &spec.fg_col : nullptr;
                            const char* textPtr = innerText.empty() ? nullptr : innerText.c_str();
                            if (isPill) {
                                if (!spec.icon_name.empty()) {
                                    ImGui::PillNamed(spec.icon_name.c_str(), textPtr, bgCol, fgPtr);
                                } else {
                                    ImGui::Pill(textPtr, bgCol, fgPtr);
                                }
                            } else {
                                if (!spec.icon_name.empty()) {
                                    ImGui::BadgeNamed(spec.icon_name.c_str(), textPtr, bgCol, fgPtr);
                                } else {
                                    ImGui::Badge(textPtr, bgCol, fgPtr);
                                }
                            }
#else
                            if (!innerText.empty()) {
                                ImGui::Text(isPill ? "(%s)" : "[%s]", innerText.c_str());
                            }
#endif
                        }

                        if (pushedRole) ImGui::PopFontRole();
                        needSameLine = true;
                        softWrapped  = false;
                        cur = nextCur;
                        continue;
                    }
                }

                // <img name=...> or <image name=...>
                if (tagName == "img" || tagName == "image") {
                    std::string imgTag = tagStr;
                    size_t imgEnd = imgTag.find_last_not_of(" \t\r\n");
                    if (imgEnd != std::string::npos) {
                        imgTag.erase(imgEnd + 1);
                        if (!imgTag.empty() && imgTag.back() == '/') {
                            imgTag.pop_back();
                        }
                    }
                    std::string imgName;
                    Detail::ExtractAttribute(imgTag, "name", imgName);
                    if (imgName.empty()) Detail::ExtractAttribute(imgTag, "src", imgName);

                    if (!imgName.empty()) {
                        std::string wStr, hStr;
                        float w = 0.0f, h = 0.0f;
                        if (Detail::ExtractAttribute(imgTag, "width", wStr)) w = (float)std::atof(wStr.c_str());
                        if (Detail::ExtractAttribute(imgTag, "height", hStr)) h = (float)std::atof(hStr.c_str());

                        const float est_w = (w > 0.0f) ? w : ((h > 0.0f) ? h : ImGui::GetFontSize());
                        placeInlineItem(est_w);
                        ImGui::ImageNamed(imgName.c_str(), ImVec2(w, h));
                        needSameLine = true;
                        softWrapped  = false;
                    }
                    cur = tag_end;
                    continue;
                }

                // <icon name=...> or <icon caret-up /> or <icon orange undo />
#if defined(IMGUI_STYLED_TEXT_HAS_ICONS)
                if (tagName == "icon") {
                    std::string iconTag = tagStr;
                    bool isSelfClosing = false;
                    size_t slashPos = iconTag.find_last_not_of(" \t\r\n");
                    if (slashPos != std::string::npos && iconTag[slashPos] == '/') {
                        isSelfClosing = true;
                        iconTag.erase(slashPos);
                    }
                    std::string iconName;
                    if (!Detail::ExtractAttribute(iconTag, "name", iconName)) {
                        if (!Detail::ExtractAttribute(iconTag, "icon", iconName)) {
                            std::istringstream iss(iconTag);
                            std::string token;
                            iss >> token; // skip "icon"
                            while (iss >> token) {
                                if (token == "/" || token.rfind("color=", 0) == 0 || token.rfind("col=", 0) == 0 || token.rfind("size=", 0) == 0) continue;
                                // Unified priority: registered named texture FIRST (preserving exact case),
                                // then procedural vector icon fallback.
                                if (ImGui::ResolveNamedIconTexture(token.c_str(), nullptr) != (ImTextureID)0) {
                                    iconName = token;
                                    break;
                                }
                                std::string norm = NormalizeIconName(token.c_str());
                                if (IsVectorIcon(norm.c_str())) {
                                    iconName = norm;
                                    break;
                                }
                            }
                        }
                    }
                    std::string colVal;
                    ImU32 iconCol = 0;
                    if (Detail::ExtractAttribute(iconTag, "color", colVal) || Detail::ExtractAttribute(iconTag, "col", colVal)) {
                        Detail::ParseColor(colVal.c_str(), colVal.length(), iconCol);
                    } else {
                        std::istringstream iss(iconTag);
                        std::string token;
                        iss >> token; // skip "icon"
                        while (iss >> token) {
                            if (token == "/" || token == iconName) continue;
                            ImU32 c = 0;
                            if (Detail::ParseColor(token.c_str(), token.length(), c)) {
                                iconCol = c;
                                break;
                            }
                        }
                    }
                    std::string szVal;
                    float customSz = 0.0f;
                    if (Detail::ExtractAttribute(iconTag, "size", szVal)) customSz = (float)std::atof(szVal.c_str());

                    auto calcIconEstWidth = [&](const std::string& nm) -> float {
                        const float icon_sz = (customSz > 0.0f) ? customSz : (ImGui::GetFontSize() * 0.90f);
                        ImVec2 tex_sz(0.0f, 0.0f);
                        if (ImGui::ResolveNamedIconTexture(nm.c_str(), &tex_sz) != (ImTextureID)0 &&
                            tex_sz.x > 0.0f && tex_sz.y > 0.0f) {
                            return std::round(icon_sz * (tex_sz.x / tex_sz.y));
                        }
                        return icon_sz;
                    };

                    if (isSelfClosing) {
                        if (!iconName.empty()) {
                            placeInlineItem(calcIconEstWidth(iconName));
                            ImVec4 c;
                            if (iconCol != 0) c = ColorConvertU32ToFloat4(iconCol);
                            ImGui::Icon(iconName.c_str(), customSz, iconCol != 0 ? &c : nullptr);
                            needSameLine = true;
                            softWrapped  = false;
                        }
                        cur = tag_end;
                        continue;
                    } else {
                        std::string closeTag = "</icon>";
                        const char* closePos = std::strstr(tag_end, closeTag.c_str());
                        if (closePos && closePos < text_end) {
                            std::string inner(tag_end, static_cast<size_t>(closePos - tag_end));
                            if (iconName.empty()) {
                                size_t i0 = inner.find_first_not_of(" \t\r\n");
                                size_t i1 = inner.find_last_not_of(" \t\r\n");
                                std::string trimmed = (i0 != std::string::npos) ? inner.substr(i0, i1 - i0 + 1) : std::string();
                                iconName = (ImGui::ResolveNamedIconTexture(trimmed.c_str(), nullptr) != (ImTextureID)0)
                                    ? trimmed
                                    : NormalizeIconName(trimmed.c_str());
                            }
                            if (!iconName.empty()) {
                                placeInlineItem(calcIconEstWidth(iconName));
                                ImVec4 c;
                                if (iconCol != 0) c = ColorConvertU32ToFloat4(iconCol);
                                ImGui::Icon(iconName.c_str(), customSz, iconCol != 0 ? &c : nullptr);
                                needSameLine = true;
                                softWrapped  = false;
                            }
                            cur = closePos + closeTag.length();
                            continue;
                        }
                    }
                }
#endif

                // Registered declarative style tags (bridged from ImGui::MD::RegisterStyleTag() when present)
                if (!tagName.empty() && Detail::GetRegisteredStyleTagLookupHook()) {
                    std::string defaultParams;
                    if (Detail::GetRegisteredStyleTagLookupHook()(tagName.c_str(), defaultParams)) {
                        std::string combined = defaultParams;
                        if (!tagAttrStr.empty()) {
                            combined += " " + tagAttrStr;
                        }
                        Detail::StyledTagAttrs attrs;
                        Detail::ParseStyledTagAttrs(combined, attrs, false);
                        pushTagAttrs(tagName, attrs, false, curScaleMult);
                        cur = tag_end;
                        continue;
                    }
                }

                // Unrecognized tag: output literally
                emitTextRun(tag_start, tag_end);
                cur = tag_end;
            }

            // Clean up unclosed tags on exit (guarantees balanced Font/Color stacks even on malformed markup)
            while (!tagStack.empty()) {
                popTagFrameAt(tagStack.size() - 1);
            }
        }

    } // namespace Detail

    // Renders inline styled text supporting HTML-like tags:
    //   `<b>bold</b>`, `<i>italic</i>`, `<mono>code</mono>`, `<h1>..<h3>headers</h3>`,
    //   `<color="#hex">tinted text</color>`, `<pill color="#hex">capsule</pill>`,
    //   `<badge color="#hex">badge</badge>`, `<kbd>key</kbd>`, `<img name="logo">`
    inline void StyledTextUnformatted(const char* text, const char* text_end = nullptr) {
        Detail::StyledTextImpl(text, text_end, false);
    }

    /** Formatted inline styled text */
    inline void StyledText(const char* fmt, ...) IM_FMTARGS(1);
    inline void StyledText(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        char buf[2048];
        int len = std::vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);

        if (len > 0) {
            const size_t clamped = (static_cast<size_t>(len) < sizeof(buf)) ? static_cast<size_t>(len) : (sizeof(buf) - 1);
            StyledTextUnformatted(buf, buf + clamped);
        }
    }

    /** Unformatted inline styled text wrapped natively to current window/column/TextWrapPos width (pure XML-tag mode, never parses Markdown) */
    inline void StyledTextWrappedUnformatted(const char* text, const char* text_end = nullptr) {
        Detail::StyledTextImpl(text, text_end, true);
    }

    /** Formatted inline styled text wrapped natively to current window/column/TextWrapPos width (pure XML-tag mode, never parses Markdown) */
    inline void StyledTextWrapped(const char* fmt, ...) IM_FMTARGS(1);
    inline void StyledTextWrapped(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        char buf[2048];
        int len = std::vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);

        if (len > 0) {
            const size_t clamped = (static_cast<size_t>(len) < sizeof(buf)) ? static_cast<size_t>(len) : (sizeof(buf) - 1);
            StyledTextWrappedUnformatted(buf, buf + clamped);
        }
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_STYLED_TEXT_READY 1

#endif // IMGUI_STYLED_TEXT_H
#endif // !IMGEE_DISABLE_TYPOGRAPHY