// ============================================================================
// ImGee Widgets: Turnkey "Made with ImGee" Attribution Stamp & Badge
//                (widgets/imgui_imgee_badge.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Lightweight, zero-asset-bundling attribution widgets for adopting plugins:
//   - ImGui::ImGeeStamp() -- subtle muted inline footer link ("UI powered by
//                            ImGee") with hover underline, external-link mark,
//                            delayed TimedTooltip, and OpenURL / on_click.
//   - ImGui::ImGeeBadge() -- subtle clickable pill ("[mark Made with ImGee]")
//                            that toggles a self-managed per-(context, ID)
//                            "About ImGee" InfoBox (zero static bool needed),
//                            or invokes a custom on_click callback.
//   - ImGui::SetImGeeHostAttribution() / GetImGeeHostAttribution() -- zero-
//                            coupling host version bridge (auto-wired by
//                            ImgWindow/contrib/imgee.h or Python/Lua hosts).
//   - ImGui::SetImGeeUserGuideLauncher() / GetImGeeUserGuideLauncher() --
//                            zero-coupling launcher hook so host layers (such
//                            as ImgWindow/contrib/ImgDocWindow.h) open the
//                            built-in searchable ImGee User Guide in-app.
//   - ImGui::GetAboutImGeeMarkdown() & GetImGeeUserGuideMarkdown() -- embedded
//                            domain-neutral Markdown copy with zero file I/O.
//
// Dependencies:
//   - Public imgui.h ONLY (zero imgui_internal.h, zero XPLM/ImgWindow coupling).
//   - Seamlessly integrates with ImGee's unified icon engine, TimedTooltip,
//     InfoBox, MarkdownExt, and OpenURL when included, with clean compile-time
//     fallbacks if any sibling is omitted or disabled.
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_IMGEE_BADGE          // Exclude ImGeeStamp & ImGeeBadge
//   #define IMGEE_DISABLE_EMBEDDED_USER_GUIDE  // Omit full embedded User Guide text
//   #define IMGEE_DISABLE_WIDGETS              // Exclude all ImGee widgets
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_IMGEE_BADGE) && \
    !defined(CONTRIB_DISABLE_IMGEE_BADGE) && \
    !defined(IMGUI_CONTRIB_DISABLE_IMGEE_BADGE) && \
    !defined(IMGUI_DISABLE_IMGEE_BADGE) && \
    !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGUI_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_EXTRA_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS)

#ifndef IMGUI_IMGEE_BADGE_H
#define IMGUI_IMGEE_BADGE_H
#define IMGEE_ATTRIBUTION_BADGE_DEFINED   1
#define IMGEE_USER_GUIDE_LAUNCHER_DEFINED 1
#define IMGEE_USER_GUIDE_BRANDING_DEFINED 1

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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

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
// 1. Public Configuration, Host Attribution & User Guide Launcher Bridge
// ============================================================================

typedef void (*ImGeeOpenGuideCallback)(const char* markdown_text, const char* title, void* user_data);

struct ImGeeUserGuideBranding {
    const char* display_brand     = nullptr; // e.g. "LuiGee" (defaults to "ImGee") for UI-facing prose
    const char* product_name      = nullptr; // e.g. "FlyWithLua", "BetterPushback", "X-RAAS2"
    const char* custom_section_md = nullptr; // Optional host-owned Markdown section injected cleanly
    const char* guide_title       = nullptr; // Window/button title override (e.g. "LuiGee User Guide")
};

struct ImGeeAttributionConfig {
    const char*            label            = nullptr;       // Default: "UI powered by ImGee" (Stamp) / "Made with ImGee" (Badge)
    const char*            url              = "https://slgoldberg.github.io/ImGee/";
    const char*            icon_name        = "imgee_logo";  // Named texture -> procedural "imgee" mark fallback
    bool                   show_icon        = true;          // Leading logo mark (Badge) / trailing external-link icon (Stamp)
    bool                   muted            = true;          // Subtle styling so host branding stays primary
    bool                   show_version     = true;          // Include IMGEE_VERSION (+ registered host version) in tooltip & card
    float                  font_scale       = 0.88f;         // Compact footer scale (<= 0.0f inherits 1.0x)
    bool                   interactive_card = true;          // Default Badge InfoBox is interactive (clickable links, [X], Esc)
    void                 (*on_click)(void* user_data) = nullptr; // Optional pill/stamp click override
    void*                  user_data        = nullptr;
    ImGeeOpenGuideCallback on_open_guide    = nullptr;       // Optional per-badge User Guide launcher override (takes precedence over global launcher)
};

namespace ImGeeBadgeDetail {

    struct HostAttributionStorage {
        std::string name;
        std::string version;
    };

    inline HostAttributionStorage& GetHostAttributionStorage() {
        static HostAttributionStorage s_Host;
        return s_Host;
    }

    struct UserGuideLauncherStorage {
        ImGeeOpenGuideCallback fn        = nullptr;
        void*                  user_data = nullptr;
    };

    inline UserGuideLauncherStorage& GetUserGuideLauncherStorage() {
        static UserGuideLauncherStorage s_Launcher;
        return s_Launcher;
    }

    struct UserGuideBrandingStorage {
        std::string display_brand;
        std::string product_name;
        std::string custom_section_md;
        std::string guide_title;
        bool        dirty           = true;
        bool        cached_is_macos = false;
        std::string cached_title;
        std::string cached_button_label;
        std::string cached_tooltip;
        std::string cached_markdown;
    };

    inline bool IsMacOsModifierStyle() {
        if (ImGui::GetCurrentContext() != nullptr) {
            return ImGui::GetIO().ConfigMacOSXBehaviors;
        }
#if defined(__APPLE__)
        return true;
#else
        return false;
#endif
    }

    inline UserGuideBrandingStorage& GetUserGuideBrandingStorage() {
        static UserGuideBrandingStorage s_Branding;
        return s_Branding;
    }

    inline std::string TrimBlankLines(const std::string& s) {
        size_t start = 0;
        while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
            ++start;
        }
        size_t end = s.size();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
            --end;
        }
        return s.substr(start, end - start);
    }

    inline std::string ReplaceAllCopy(const std::string& input,
                                      const char* needle,
                                      const std::string& replacement) {
        if (!needle || !needle[0]) return input;
        const size_t nlen = std::strlen(needle);
        std::string out;
        out.reserve(input.size() + 64);
        size_t pos = 0;
        for (;;) {
            const size_t hit = input.find(needle, pos);
            if (hit == std::string::npos) {
                out.append(input, pos, std::string::npos);
                break;
            }
            out.append(input, pos, hit - pos);
            out.append(replacement);
            pos = hit + nlen;
        }
        return out;
    }

    inline void EnsureUserGuideBrandingCache() {
        UserGuideBrandingStorage& b = GetUserGuideBrandingStorage();
        if (!b.dirty) return;

        const std::string eff_brand = b.display_brand.empty() ? std::string("ImGee") : b.display_brand;
        const std::string eff_title = !b.guide_title.empty()
            ? b.guide_title
            : (eff_brand + " User Guide");

        b.cached_title        = eff_title;
        b.cached_button_label = std::string("Open ") + eff_title;
        b.cached_tooltip      = std::string("Open the built-in searchable **") + eff_title +
                                "** inside this window (no browser required).";
        b.cached_markdown.clear();
        b.dirty = false;
    }

    inline const std::string& GetResolvedUserGuideTitle() {
        EnsureUserGuideBrandingCache();
        return GetUserGuideBrandingStorage().cached_title;
    }

    inline const std::string& GetResolvedUserGuideButtonLabel() {
        EnsureUserGuideBrandingCache();
        return GetUserGuideBrandingStorage().cached_button_label;
    }

    inline const std::string& GetResolvedUserGuideTooltip() {
        EnsureUserGuideBrandingCache();
        return GetUserGuideBrandingStorage().cached_tooltip;
    }

    struct BadgeStateKey {
        ImGuiContext* ctx = nullptr;
        ImGuiID       id  = 0;

        bool operator<(const BadgeStateKey& rhs) const {
            if (ctx != rhs.ctx) return ctx < rhs.ctx;
            return id < rhs.id;
        }
    };

    inline std::map<BadgeStateKey, bool>& GetBadgeOpenStateMap() {
        static std::map<BadgeStateKey, bool> s_Map;
        return s_Map;
    }

    inline const char* GetImGeeVersionString() {
#if defined(IMGEE_VERSION)
        return IMGEE_VERSION;
#else
        return "1.8.0";
#endif
    }

    inline std::string FormatHostAttribution() {
        const HostAttributionStorage& h = GetHostAttributionStorage();
        if (h.name.empty()) return std::string();
        if (h.version.empty()) return h.name;
        const bool has_v = (h.version[0] == 'v' || h.version[0] == 'V');
        return h.name + (has_v ? " " : " v") + h.version;
    }

    inline float ClampF(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    inline bool IsLightThemeActive() {
        const ImGuiStyle& st = ImGui::GetStyle();
        const ImVec4& txt = st.Colors[ImGuiCol_Text];
        const float txt_lum = 0.2126f * txt.x + 0.7152f * txt.y + 0.0722f * txt.z;
        if (txt_lum < 0.45f) {
            return true;
        }
        const ImVec4& bg = st.Colors[ImGuiCol_WindowBg];
        const float bg_lum = 0.2126f * bg.x + 0.7152f * bg.y + 0.0722f * bg.z;
        return (bg_lum > 0.60f && bg.w > 0.10f);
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

    inline void StrokeLineCompat(ImDrawList* dl, const ImVec2& p0, const ImVec2& p1, ImU32 col, float thickness) {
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

    inline void DrawFallbackImGeeMark(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col) {
        if (!dl || size <= 2.0f) return;
        const float inset = size * 0.10f;
        const float sw_f  = (std::max)(1.10f, size * 0.085f);
        dl->PathClear();
        dl->PathRect(ImVec2(pos.x + inset, pos.y + inset),
                     ImVec2(pos.x + size - inset, pos.y + size - inset),
                     size * 0.22f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, sw_f, ImDrawFlags_Closed);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
        dl->PathStroke(col, ImDrawFlags_Closed, sw_f);
#else
        dl->PathStroke(col, true, sw_f);
#endif
        const ImVec2 center(pos.x + size * 0.5f, pos.y + size * 0.5f);
        const float gr   = size * 0.255f;
        const float sw_g = (std::max)(1.25f, size * 0.105f);
        dl->PathClear();
        dl->PathArcTo(center, gr, 0.0f, 1.76f * 3.14159265f, 20);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->PathStroke(col, sw_g, 0);
#else
        dl->PathStroke(col, 0, sw_g);
#endif
        StrokeLineCompat(dl,
                         ImVec2(center.x - size * 0.01f, center.y),
                         ImVec2(center.x + gr + sw_g * 0.35f, center.y),
                         col, sw_g);
    }

    inline void DrawFallbackExternalLinkMark(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col) {
        if (!dl || size <= 2.0f) return;
        const float sw = (std::max)(1.10f, size * 0.105f);
        const float x0 = pos.x + size * 0.15f;
        const float y0 = pos.y + size * 0.15f;
        const float x1 = pos.x + size * 0.85f;
        const float y1 = pos.y + size * 0.85f;
        const float xm = pos.x + size * 0.48f;
        const float ym = pos.y + size * 0.52f;
        // Open lower-left frame
        StrokeLineCompat(dl, ImVec2(xm, y0), ImVec2(x0, y0), col, sw);
        StrokeLineCompat(dl, ImVec2(x0, y0), ImVec2(x0, y1), col, sw);
        StrokeLineCompat(dl, ImVec2(x0, y1), ImVec2(x1, y1), col, sw);
        StrokeLineCompat(dl, ImVec2(x1, y1), ImVec2(x1, ym), col, sw);
        // Diagonal arrow to top-right
        StrokeLineCompat(dl, ImVec2(xm - size * 0.05f, ym + size * 0.05f), ImVec2(x1, y0), col, sw);
        StrokeLineCompat(dl, ImVec2(x1 - size * 0.28f, y0), ImVec2(x1, y0), col, sw);
        StrokeLineCompat(dl, ImVec2(x1, y0), ImVec2(x1, y0 + size * 0.28f), col, sw);
    }

    inline void DrawLogoIcon(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col, const char* icon_name) {
        if (!dl || size <= 2.0f) return;
        const char* eff_name = (icon_name && icon_name[0]) ? icon_name : "imgee_logo";
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        if (ImGui::DrawIconUnified(dl, pos, size, col, eff_name, nullptr, true, nullptr)) {
            return;
        }
#else
        (void)eff_name;
#endif
        DrawFallbackImGeeMark(dl, pos, size, col);
    }

    inline void DrawExternalLinkIcon(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col) {
        if (!dl || size <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        if (ImGui::DrawIconUnified(dl, pos, size, col, "external-link", nullptr, true, nullptr)) {
            return;
        }
#endif
        DrawFallbackExternalLinkMark(dl, pos, size, col);
    }

    inline void DrawFallbackBookOpenMark(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col) {
        if (!dl || size <= 2.0f) return;
        const float sw = (std::max)(1.10f, size * 0.095f);
        const float x0 = pos.x + size * 0.10f;
        const float xm = pos.x + size * 0.50f;
        const float x1 = pos.x + size * 0.90f;
        const float yt = pos.y + size * 0.22f;
        const float ym = pos.y + size * 0.30f;
        const float yb = pos.y + size * 0.78f;
        const float ymb = pos.y + size * 0.84f;
        // Center spine
        StrokeLineCompat(dl, ImVec2(xm, ym), ImVec2(xm, ymb), col, sw);
        // Left open page
        StrokeLineCompat(dl, ImVec2(x0, yt), ImVec2(xm, ym), col, sw);
        StrokeLineCompat(dl, ImVec2(x0, yt), ImVec2(x0, yb), col, sw);
        StrokeLineCompat(dl, ImVec2(x0, yb), ImVec2(xm, ymb), col, sw);
        // Right open page
        StrokeLineCompat(dl, ImVec2(x1, yt), ImVec2(xm, ym), col, sw);
        StrokeLineCompat(dl, ImVec2(x1, yt), ImVec2(x1, yb), col, sw);
        StrokeLineCompat(dl, ImVec2(x1, yb), ImVec2(xm, ymb), col, sw);
    }

    inline void DrawBookOpenIcon(ImDrawList* dl, const ImVec2& pos, float size, ImU32 col) {
        if (!dl || size <= 2.0f) return;
#if defined(IMGUI_ICONS_H) && defined(CONTRIB_ICONS_AVAILABLE)
        if (ImGui::DrawIconUnified(dl, pos, size, col, "book-open", nullptr, true, nullptr)) {
            return;
        }
#endif
        DrawFallbackBookOpenMark(dl, pos, size, col);
    }

    inline void OpenAttributionUrl(const char* url) {
        if (!url || !url[0]) return;
#if defined(__EMSCRIPTEN__)
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19110)
        if (ImGui::GetCurrentContext() != nullptr && ImGui::GetPlatformIO().Platform_OpenInShellFn != nullptr) {
            ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), url);
            return;
        }
#endif
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        if (ImGui::MarkdownLinkCallback* cb = ImGui::GetDefaultMarkdownLinkCallback()) {
            ImGui::MarkdownLinkCallbackData data;
            data.text       = url;
            data.textLength = static_cast<int>(std::strlen(url));
            data.link       = url;
            data.linkLength = data.textLength;
            data.userData   = nullptr;
            data.isImage    = false;
            cb(data);
            return;
        }
#endif
#elif defined(IMGUI_CLICKABLE_LINKS_H)
        ImGui::OpenURL(url);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19110)
        if (ImGui::GetCurrentContext() != nullptr && ImGui::GetPlatformIO().Platform_OpenInShellFn != nullptr) {
            ImGui::GetPlatformIO().Platform_OpenInShellFn(ImGui::GetCurrentContext(), url);
        }
#else
        (void)url;
#endif
    }

    inline ImFont* ResolveAttributionRegularFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* explicit_reg = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Regular)) {
            return explicit_reg;
        }
#endif
        return nullptr;
    }

    struct ScopedAttributionFontScale {
        bool  pushed_font    = false;
        bool  changed_scale  = false;
        float prev_win_scale = 1.0f;

        explicit ScopedAttributionFontScale(float font_scale) {
            const float eff_scale = (font_scale > 0.0f) ? ClampF(font_scale, 0.50f, 2.0f) : 1.0f;
            ImFont* cur_font = ImGui::GetFont();
            ImFont* reg_font = ResolveAttributionRegularFont();
            ImFont* target   = reg_font ? reg_font : cur_font;
            if (!target) return;

            const bool need_font_switch = (reg_font != nullptr && reg_font != cur_font);
            const bool need_scale       = (std::fabs(eff_scale - 1.0f) > 0.005f);
            if (!need_font_switch && !need_scale) {
                return;
            }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            // On ImGui v1.92+, PushFont(font, font_size_base) expects the PRE-SCALING base size
            // (LegacySize / Style.FontSizeBase), NOT ImGui::GetFontSize() which already includes
            // FontScaleMain * FontScaleDpi * Window->FontWindowScale (avoids zoom^2 double-scaling!).
            const ImGuiStyle& st = ImGui::GetStyle();
            const float base_sz = (reg_font && reg_font->LegacySize > 0.0f)
                ? reg_font->LegacySize
                : ((st.FontSizeBase > 0.0f)
                    ? st.FontSizeBase
                    : ((target->LegacySize > 0.0f) ? target->LegacySize : 15.0f));
            ImGui::PushFont(target, base_sz * eff_scale);
            pushed_font = true;
#else
            if (need_scale) {
                const float global_scale = (ImGui::GetIO().FontGlobalScale > 0.05f) ? ImGui::GetIO().FontGlobalScale : 1.0f;
                if (cur_font && cur_font->FontSize > 0.0f && ImGui::GetFontSize() > 0.0f) {
                    const float observed = ImGui::GetFontSize() / (cur_font->FontSize * global_scale);
                    if (observed > 0.05f) {
                        prev_win_scale = observed;
                        ImGui::SetWindowFontScale(observed * eff_scale);
                        changed_scale = true;
                    }
                }
            }
            if (need_font_switch) {
                ImGui::PushFont(target);
                pushed_font = true;
            }
#endif
        }

        ~ScopedAttributionFontScale() {
            if (pushed_font) {
                ImGui::PopFont();
            }
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 19200)
            if (changed_scale) {
                ImGui::SetWindowFontScale(prev_win_scale);
            }
#endif
        }
    };

    inline void AttachAttributionTooltipMD(const std::string& tip_md) {
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::TextMD("%s", tip_md.c_str());
#elif defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::Text("%s", tip_md.c_str());
#else
        (void)tip_md;
#endif
    }

    struct LastCardGeometry {
        ImVec2 guide_btn_min = ImVec2(0.0f, 0.0f);
        ImVec2 guide_btn_max = ImVec2(0.0f, 0.0f);
        ImVec2 footer_min    = ImVec2(0.0f, 0.0f);
        ImVec2 footer_max    = ImVec2(0.0f, 0.0f);
    };

    inline LastCardGeometry& GetLastCardGeometry() {
        static LastCardGeometry s_geom;
        return s_geom;
    }

#define IMGEE_ABOUT_BODY_MD_LITERAL \
    "This interface uses **ImGee**, a shared UI toolkit (built on Dear ImGui) that gives " \
    "applications and plugins smooth zooming, effortless mouse-wheel controls, crisp readable " \
    "typography, and consistent themes, Glass mode, and VR ergonomics.\n\n" \
    "- **Zoom & Fit** -- Scale windows smoothly with the zoom bar or <icon gear /> menu, " \
    "and click **Fit** anytime to snap a window back to its natural size.\n" \
    "- **Themes & Glass** -- Switch between dark and light palettes or toggle translucent " \
    "**Glass** mode with adjustable opacity and tint.\n" \
    "- **Mouse-Wheel & Click Ergonomics** -- Scroll the mouse-wheel over sliders, toggles, knobs, " \
    "and menus instead of tedious click-and-drag; click labels to toggle controls or pin tooltips.\n" \
    "- **High-DPI, Pop-Out & VR** -- Windows, tooltips, and alerts adapt cleanly across " \
    "high-DPI displays, popped-out OS windows, and VR."

#define IMGEE_ABOUT_WEB_LINKS_MD_LITERAL \
    "**On the web:** " \
    "[Dashboard](https://slgoldberg.github.io/ImGee/) | " \
    "[Playground](https://slgoldberg.github.io/ImGee/playground/) | " \
    "[GitHub](https://github.com/slgoldberg/ImGee)"

    inline const char* GetAboutImGeeBodyMarkdown() {
        return IMGEE_ABOUT_BODY_MD_LITERAL;
    }

    inline const char* GetAboutImGeeWebLinksMarkdown() {
        return IMGEE_ABOUT_WEB_LINKS_MD_LITERAL;
    }

    inline bool DrawOpenUserGuideButton(bool is_light, bool center_horizontally = true, float min_center_width = 0.0f) {
        const std::string& btn_label_str = GetResolvedUserGuideButtonLabel();
        const char* btn_label = btn_label_str.c_str();
        const ImGuiStyle& st  = ImGui::GetStyle();
        const ImVec2 txt_sz   = ImGui::CalcTextSize(btn_label, nullptr, true);
        const float pad_x     = std::round((std::max)(14.0f, st.FramePadding.x * 2.4f));
        const float pad_y     = std::round((std::max)(5.0f,  st.FramePadding.y * 1.6f));
        const float icon_sz   = std::round((std::max)(12.0f, txt_sz.y * 1.00f));
        const float icon_gap  = std::round((std::max)(7.0f,  txt_sz.y * 0.45f));
        const float btn_w     = std::ceil(pad_x * 2.0f + icon_sz + icon_gap + txt_sz.x);
        const float btn_h     = std::ceil(pad_y * 2.0f + (std::max)(txt_sz.y, icon_sz));
        const float rounding  = std::round((std::max)(5.0f, st.FrameRounding));

        if (center_horizontally) {
            const float avail_w = (std::max)(ImGui::GetContentRegionAvail().x, min_center_width);
            if (avail_w > btn_w + 1.0f) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::floor((avail_w - btn_w) * 0.5f));
            }
        }

        const bool clicked = ImGui::InvisibleButton("##imgee_open_guide_btn", ImVec2(btn_w, btn_h));
        const ImVec2 btn_min = ImGui::GetItemRectMin();
        const ImVec2 btn_max = ImGui::GetItemRectMax();
        LastCardGeometry& geom = GetLastCardGeometry();
        geom.guide_btn_min = btn_min;
        geom.guide_btn_max = btn_max;
        const bool hovered = ImGui::IsItemHovered();
        const bool held    = ImGui::IsItemActive();
        if (hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            const ImVec2 r_min = btn_min;
            const ImVec2 r_max = btn_max;
            const ImVec4 acc   = is_light
                ? ImVec4(0.14f, 0.43f, 0.84f, 1.0f)
                : ImVec4(0.32f, 0.64f, 0.98f, 1.0f);
            ImVec4 bg_col(acc.x, acc.y, acc.z,
                is_light ? (held ? 0.28f : (hovered ? 0.21f : 0.14f))
                         : (held ? 0.38f : (hovered ? 0.29f : 0.21f)));
            ImVec4 bd_col(acc.x, acc.y, acc.z, hovered ? 0.95f : 0.72f);
            ImVec4 tx_col = st.Colors[ImGuiCol_Text];
            bg_col.w *= st.Alpha;
            bd_col.w *= st.Alpha;
            tx_col.w *= st.Alpha;
            ImVec4 ic_col = acc;
            ic_col.w *= st.Alpha;

            dl->AddRectFilled(r_min, r_max, ImGui::GetColorU32(bg_col), rounding);
            AddRectCompat(dl, r_min, r_max, ImGui::GetColorU32(bd_col), rounding, 1.25f);

            const ImVec2 ic_pos(
                r_min.x + pad_x,
                r_min.y + ((r_max.y - r_min.y) - icon_sz) * 0.5f);
            DrawBookOpenIcon(dl, ic_pos, icon_sz, ImGui::GetColorU32(ic_col));

            const ImVec2 tx_pos(
                std::floor(r_min.x + pad_x + icon_sz + icon_gap),
                std::floor(r_min.y + ((r_max.y - r_min.y) - txt_sz.y) * 0.5f));
            dl->AddText(tx_pos, ImGui::GetColorU32(tx_col), btn_label);
        }

        AttachAttributionTooltipMD(GetResolvedUserGuideTooltip());
        return clicked;
    }

} // namespace ImGeeBadgeDetail

// ============================================================================
// 2. Host Attribution, User Guide Launcher & Embedded Markdown Copy
// ============================================================================

inline IMGUI_API void SetImGeeHostAttribution(const char* host_name, const char* host_version = nullptr) {
    ImGeeBadgeDetail::HostAttributionStorage& h = ImGeeBadgeDetail::GetHostAttributionStorage();
    if (!host_name || !host_name[0]) {
        h.name.clear();
        h.version.clear();
        return;
    }
    h.name    = host_name;
    h.version = (host_version && host_version[0]) ? host_version : "";
}

inline IMGUI_API bool GetImGeeHostAttribution(const char** out_name, const char** out_version) {
    const ImGeeBadgeDetail::HostAttributionStorage& h = ImGeeBadgeDetail::GetHostAttributionStorage();
    const bool has_host = !h.name.empty();
    if (out_name) {
        *out_name = has_host ? h.name.c_str() : nullptr;
    }
    if (out_version) {
        *out_version = (!h.version.empty() && has_host) ? h.version.c_str() : nullptr;
    }
    return has_host;
}

inline IMGUI_API void SetImGeeUserGuideLauncher(ImGeeOpenGuideCallback fn, void* user_data = nullptr) {
    ImGeeBadgeDetail::UserGuideLauncherStorage& s = ImGeeBadgeDetail::GetUserGuideLauncherStorage();
    s.fn        = fn;
    s.user_data = (fn != nullptr) ? user_data : nullptr;
}

inline IMGUI_API ImGeeOpenGuideCallback GetImGeeUserGuideLauncher(void** out_user_data = nullptr) {
    const ImGeeBadgeDetail::UserGuideLauncherStorage& s = ImGeeBadgeDetail::GetUserGuideLauncherStorage();
    if (out_user_data) {
        *out_user_data = (s.fn != nullptr) ? s.user_data : nullptr;
    }
    return s.fn;
}

inline IMGUI_API void SetImGeeUserGuideBranding(const ImGeeUserGuideBranding& branding) {
    ImGeeBadgeDetail::UserGuideBrandingStorage& b = ImGeeBadgeDetail::GetUserGuideBrandingStorage();
    b.display_brand     = (branding.display_brand     && branding.display_brand[0])     ? branding.display_brand     : "";
    b.product_name      = (branding.product_name      && branding.product_name[0])      ? branding.product_name      : "";
    b.custom_section_md = (branding.custom_section_md && branding.custom_section_md[0]) ? branding.custom_section_md : "";
    b.guide_title       = (branding.guide_title       && branding.guide_title[0])       ? branding.guide_title       : "";
    b.dirty             = true;
    b.cached_markdown.clear();
}

inline IMGUI_API void ClearImGeeUserGuideBranding() {
    ImGeeBadgeDetail::UserGuideBrandingStorage& b = ImGeeBadgeDetail::GetUserGuideBrandingStorage();
    b.display_brand.clear();
    b.product_name.clear();
    b.custom_section_md.clear();
    b.guide_title.clear();
    b.dirty = true;
    b.cached_markdown.clear();
}

inline IMGUI_API const char* GetAboutImGeeMarkdown() {
    return IMGEE_ABOUT_BODY_MD_LITERAL "\n\n" IMGEE_ABOUT_WEB_LINKS_MD_LITERAL;
}

#undef IMGEE_ABOUT_BODY_MD_LITERAL
#undef IMGEE_ABOUT_WEB_LINKS_MD_LITERAL

inline IMGUI_API const char* GetImGeeUserGuideMarkdown() {
#if defined(IMGEE_DISABLE_EMBEDDED_USER_GUIDE) || defined(CONTRIB_DISABLE_EMBEDDED_USER_GUIDE)
    return GetAboutImGeeMarkdown();
#else
    ImGeeBadgeDetail::EnsureUserGuideBrandingCache();
    ImGeeBadgeDetail::UserGuideBrandingStorage& b = ImGeeBadgeDetail::GetUserGuideBrandingStorage();
    const bool is_macos = ImGeeBadgeDetail::IsMacOsModifierStyle();
    if (!b.cached_markdown.empty() && b.cached_is_macos == is_macos) {
        return b.cached_markdown.c_str();
    }

    const std::string eff_brand = b.display_brand.empty() ? std::string("ImGee") : b.display_brand;
    const bool custom_brand     = (!b.display_brand.empty() && b.display_brand != "ImGee");

    std::string welcome_lead;
    if (custom_brand) {
        welcome_lead = "**" + eff_brand + "** is powered by the open-source **ImGee** toolkit (built on Dear ImGui). ";
    } else {
        welcome_lead = "**ImGee** is a shared UI toolkit (built on Dear ImGui) that gives windows smooth zooming, "
                       "effortless mouse-wheel controls, crisp readable typography, and consistent themes, Glass "
                       "mode, and VR ergonomics. ";
    }
    if (!b.product_name.empty()) {
        welcome_lead += "Inside **" + b.product_name + "**, **" + eff_brand + "** ";
    } else {
        welcome_lead += "Instead of every tool or plugin inventing its own sliders, zoom controls, tooltips, and themes, **" + eff_brand + "** ";
    }
    welcome_lead += "gives windows a familiar set of controls that look clean and respond the same way everywhere you see them.\n\n";

    // Chunked into <= 3.5 KB string literals to stay well below MSVC's 16,380-byte C2026 limit.
    std::string raw_guide;
    raw_guide.reserve(16000);
    raw_guide += "# {{GUIDE_TITLE}}\n\n";
    raw_guide += "## Welcome to {{BRAND}}\n\n";
    raw_guide += welcome_lead;
    raw_guide +=
        "Once you pick up a habit in one {{BRAND}} window -- rolling your mouse-wheel over a slider, clicking a "
        "label to flip a switch, or adjusting zoom and Glass translucency -- those exact same habits work in every "
        "other window built on the platform.\n\n"
        "> [!TIP]\n"
        "> Click the **<icon search /> Find** button in the top bar of this viewer to search the text, or use the "
        "**Contents** jump menu in the top bar to jump straight to any section below.\n\n"
        "**Building plugins or UIs?** Jump to [For Developers](#for-developers) -- this window is running on "
        "open-source **ImGee** + **ImgWindow** with native X-Plane 12.4.4+ **Panel Graphics** support.\n\n"
        "### One Familiar UI Across C++, Lua & Python\n\n"
        "You may encounter this same look and feel across different tools and add-ons: native C++ plugins using "
        "**ImGee**, Lua scripts using **LuiGee** (in FlyWithLua), and Python plugins using **ImGee in XPPython3** "
        "(the `imgee` module). The controls and gestures work the same way across all three.\n\n"
        "## Window Top Bar & <icon gear /> Menu\n\n"
        "{{BRAND}} windows keep the top chrome slim and out of your way with a unified single-row <icon gear /> "
        "model across three layouts:\n\n"
        "- **Standard Panel** *(1-Row <icon gear /> Overlay Drawer):* A sleek single-row title bar with "
        "<icon cross />, <icon gear />, drag track, and <icon external-link /> pop-out (or <icon magnet /> in VR). "
        "Clicking <icon gear /> highlights the button and drops down a 100% solid floating settings drawer directly "
        "beneath the top bar -- adapting smoothly from a **1-line ribbon** on wide windows, to a **2-line ribbon** "
        "on medium windows, to a **compact stacked panel** on narrow windows without resizing the window or "
        "reflowing your content. Click <icon gear /> again or click anywhere outside the drawer to close it. "
        "*(Windows that explicitly opt in can still keep a permanent inline control row.)*\n"
        "- **Compact Widget** *(Widget):* Shares the same slim single-row <icon gear /> bar, opening settings in "
        "a compact floating popover.\n"
        "- **Slim Tool Strip** *(Strip):* A minimal one-line bar whose <icon gear /> button flips the strip "
        "in-place into an inline settings bar, then flips right back when you click **Done**.\n"
        "- **Instant Row-1 HUD readout:** When you adjust Zoom (<kbd>{{MOD_PRIMARY}} + Wheel</kbd>) or Glass "
        "Opacity / Backdrop Tint (<kbd>{{MOD_ALT}} + Wheel</kbd>) while the <icon gear /> drawer is closed, a "
        "brief status pill such as <badge>Zoom 115%</badge> or <badge>Opacity 85%</badge> appears inside the top "
        "bar and fades smoothly away.\n\n"
        "### What You Control Per Window vs. What the App Controls\n\n"
        "- **Your per-window preferences:** Every window lets you set its own **Zoom** & **Fit**, **Theme**, "
        "**Glass** mode & opacity/tint, **Dynamic Cursors**, and (in VR) **<icon magnet /> Follow on Teleport**. "
        "Most hosts remember these choices automatically between sessions.\n"
        "- **App or plugin choices:** Each application or plugin decides which windows are resizable, whether "
        "pop-out desktop windows or monitor-edge docking are offered, and where Pop-Up Alerts or Live Status Strips "
        "sit by default.\n\n";

    raw_guide +=
        "### Zoom & Fit\n\n"
        "- **Scale smoothly:** Click <kbd>-</kbd> / <kbd>+</kbd>, drag or roll the mouse-wheel over the zoom slider, or hold "
        "<kbd>{{MOD_PRIMARY}} + Wheel</kbd> anywhere over the window (not directly over a slider or knob) to step "
        "zoom by `5%`.\n"
        "- **Snap back to `100%`:** Click the <icon undo /> reset icon beside the zoom readout (or double-click a resettable zoom "
        "control) to return to `100%` right away; click <icon undo /> again to jump back to your custom zoom.\n"
        "- **Fit / Undo button:** After resizing a window by hand, click **Fit** to snap it back to "
        "its clean natural proportions -- the button highlights as **Undo**, so you can click **Undo** "
        "right away to restore your previous size.\n\n"
        "### Dark & Light Themes\n\n"
        "Pick whichever palette fits your lighting from the top bar or <icon gear /> menu:\n\n"
        "| Theme | Look & Best Use |\n"
        "| :--- | :--- |\n"
        "| <big><badge bg=#292B33 fg=#F5F5F5> Charcoal </badge></big> | Low-glare dark slate default for dim rooms and cockpits |\n"
        "| <big><badge bg=#422E24 fg=#FAF5ED> Rusty </badge></big> | Warm bronze-accented dark palette |\n"
        "| <big><badge bg=#1A1A20 fg=#FFFFFF> ImGui Dark </badge></big> | Classic high-contrast dark ImGui palette |\n"
        "| <big><badge bg=#2B3354 fg=#E6ECFF> ImGui Classic </badge></big> | Traditional cool blue-slate styling |\n"
        "| <big><badge bg=#F5F7FA fg=#1F2630> Paper Light </badge></big> | Crisp high-contrast light surface for bright daytime lighting |\n\n"
        "### Translucent Glass Mode (Opacity & Tint)\n\n"
        "- **Glass switch:** Toggles between translucent **Glass** (so you can still see what is behind the window) "
        "and a solid **Opaque** background.\n"
        "- **Opacity slider (Glass ON):** Fine-tunes translucency in `2%` steps -- or hold "
        "<kbd>{{MOD_ALT}} + Wheel</kbd> anywhere over the window (not over a mouse-wheel control) to step opacity by `5%`.\n"
        "- **Tint slider (Glass OFF or Popped-Out):** Blends more or less of your chosen theme color into the solid "
        "backdrop -- and <kbd>{{MOD_ALT}} + Wheel</kbd> steps backdrop tint / saturation by `5%` too when Glass is OFF "
        "or in a popped-out OS window.\n"
        "- **Always readable overlays:** Dropdown menus, tooltips, Quick Info Cards, and confirmation prompts "
        "automatically stay 100% solid even when opened over a translucent Glass window.\n\n";

    raw_guide +=
        "### Dynamic Cursors, Pop-Out & Edge Docking\n\n"
        "- **Dynamic Cursors:** Hovering interactive controls changes your pointer to show what you can do -- a "
        "**Hand** on clickable buttons, links, and toggles; a horizontal arrow on sliders; a vertical arrow on "
        "mouse-wheel menus; and a four-way move arrow on drag bars. Prefer your OS pointer (or notice cursor lag "
        "under heavy GPU load)? Turn Dynamic Cursors off anytime in the top bar or <icon gear /> menu.\n"
        "- **Pop-Out / Pop-In:** On hosts that support multi-monitor desktop mode, click the top-right "
        "<icon external-link /> pop-out button to move a window into its own OS window on any monitor, and click "
        "**Pop-In** to bring it back.\n"
        "- **Monitor-Edge Docking:** Windows that opt into edge docking show a dock/unpin button (or snap gently "
        "when dragged to an outer monitor edge), tucking away into a slim edge tab or hover-to-peek drawer so they "
        "stay one click away without blocking your view.\n\n"
        "## Mouse-Wheel & Click Ergonomics\n\n"
        "{{BRAND}} controls are intentionally mouse- and mouse-wheel-first so browsing or adjusting a window never "
        "hijacks keyboard shortcuts in the host application unless you click into a text field, and you rarely have "
        "to fight tiny drag handles or cramped scrollbars. Mouse-wheel input follows a predictable three-tier "
        "priority: scrolling panels first (when vertically scrollable), the hovered mouse-wheel control second, and "
        "window-level zoom or opacity/tint third when your pointer is not over a control.\n\n"
        "### Mouse-Wheel Control Stepping\n\n"
        "Rest your pointer over any slider, number drag box, toggle switch, checkbox, rotary knob, or dropdown menu "
        "and roll the mouse-wheel to adjust it directly:\n\n"
        "- **Fine steps (`0.25x`) over a slider or knob:** Hold <kbd>{{MOD_ALT}} + Wheel</kbd>{{FINE_STEP_ALIAS}} while hovering the slider or knob.\n"
        "- **Coarse steps (`4x`) over a slider or knob:** Hold <kbd>{{MOD_PRIMARY}} + Wheel</kbd> while hovering the slider or knob.\n"
        "- **Window-level fallback (anywhere not over a mouse-wheel control):** Elsewhere over the window, "
        "<kbd>{{MOD_PRIMARY}} + Wheel</kbd> steps window Zoom (`5%`) and <kbd>{{MOD_ALT}} + Wheel</kbd> steps "
        "**Glass Opacity** (when Glass is ON) or **Backdrop Tint / Saturation** (`5%`, when Glass is OFF or popped out).\n"
        "- **Safe inside scrolling pages:** Whenever a window or panel can scroll vertically, bare mouse-wheel ticks "
        "scroll the page instead of bumping sliders as they pass under your pointer. Closed dropdowns also pass "
        "mouse-wheel ticks straight through to the panel behind them.\n"
        "- **Natural list direction:** Rolling the mouse-wheel downward always steps forward down a list or menu.\n"
        "- **One-click Reset & Undo:** Controls with an attached <icon undo /> reset icon return to their default in one click -- "
        "and clicking <icon undo /> a second time restores the value you just had.\n\n"
        "### Labels, Tooltips & Quick Info Cards\n\n"
        "- **Click labels directly:** Clicking the text label beside a checkbox or toggle switch flips it too -- "
        "no need to aim strictly at a tiny box.\n"
        "- **Quiet, delayed tooltips:** Tooltips pause briefly before appearing so sweeping across a busy panel "
        "never causes distracting flicker. As soon as you click, drag, scroll, or type in a control, its tooltip "
        "stays out of your way.\n"
        "- **Pin passive tips & Quick Info Cards:** Click a read-only readout or info label to toggle its tooltip "
        "open right away. Larger **Quick Info Cards** *(InfoBoxes)* stay open so you can read tables or click links, "
        "then click <icon cross /> (or click outside) when finished.\n"
        "- **Moving windows:** Drag along the top title bar to move a window. When supported by the host, you can "
        "also right-drag anywhere inside the window body.\n\n";

    raw_guide +=
        "## Pop-Up Alerts & Live Status Strips\n\n"
        "Tools and plugins can show brief non-blocking notices without interrupting what you are doing.\n\n"
        "### Pop-Up Alerts *(Toasts)*\n\n"
        "- **Hover to pause:** Moving your pointer over a Pop-Up Alert pauses its countdown timer and fade-out "
        "(and holds the whole stack when several alerts are stacked) so nothing disappears mid-read.\n"
        "- **Dismiss vs. Action vs. Move:** Click <icon cross /> in the top-right corner to dismiss an alert quietly. "
        "Click the alert body to run its action (when clickable). Dragging anywhere on the alert (more than `6px`) "
        "repositions it cleanly without accidentally firing its click action.\n"
        "- **Quick-Config bar:** Click <icon gear /> beside <icon cross /> in the top-right corner -- or right-click "
        "anywhere on an alert in 2D -- to adjust alert size, options, or placement. Active timers pause automatically "
        "while Quick-Config is open.\n"
        "- **Quick zoom:** Hold <kbd>{{MOD_PRIMARY}} + Wheel</kbd> while hovering to scale alert size.\n\n"
        "### Live Status Strips *(Tickers & Captions)*\n\n"
        "A Live Status Strip shows short real-time callouts, command feedback, or spoken captions in four styles:\n\n"
        "| Style | How It Looks |\n"
        "| :--- | :--- |\n"
        "| <badge bg=#0369A1 fg=#FFFFFF>Chip Shift</badge> | Compact horizontal chips flowing oldest-left to newest-right |\n"
        "| <badge bg=#B45309 fg=#FFFFFF>Smooth Sweep</badge> | Continuous right-to-left scrolling marquee (pauses on hover) |\n"
        "| <badge bg=#15803D fg=#FFFFFF>Caption Roll</badge> | Static wrapped caption lines (`1` to `N` lines) rolling gently upward |\n"
        "| <badge bg=#7E22CE fg=#FFFFFF>Vertical Stack</badge> | Compact stacked rows anchored cleanly to top or bottom |\n\n"
        "- **Repeated events fold cleanly:** Rapid repeats collapse into a compact counter (<badge>x 3</badge>) or hold timer "
        "(<badge>1.4s</badge>) instead of flooding the strip.\n"
        "- **Pause / Resume & <badge>+N</badge> counter:** Click <icon pause /> between <icon cross /> and <icon gear /> to freeze the "
        "live strip while you read -- it switches to a highlighted <icon play /> button and shows a compact <badge>+N</badge> "
        "counter pill as new events keep logging safely to **History**. Click <icon play /> to resume live updates.\n"
        "- **Clear & History log:** Clicking <icon cross /> clears the live strip right away while keeping every item "
        "in the scrollable **History** log (with category filters and **Copy All**).\n"
        "- **Quick-Config:** Click <icon gear /> beside <icon pause /> (or right-click the strip in 2D) to adjust size, "
        "reset position, open **History**, or clear; timers and marquee motion pause while open.\n\n"
        "## Built-In Document Viewer\n\n"
        "Guides and manuals -- including this one -- open in {{BRAND}}'s searchable **Document Viewer**:\n\n"
        "- **Live Find:** Click the **<icon search /> Find** button in the viewer's top bar to highlight matches "
        "across the whole document, step with **Prev** / **Next**, and toggle case sensitivity (**Aa**). Once you "
        "click into the Find text box to type, <kbd>Enter</kbd> / <kbd>Shift + Enter</kbd> step through matches and <kbd>Esc</kbd> exits Find.\n"
        "- **Contents jump menu:** Use the **Contents** jump menu in the top bar to jump straight to any heading, "
        "or click `#section` links inside the text.\n"
        "- **Steady reading spot:** Zooming or resizing keeps you on the same heading and paragraph instead of "
        "losing your place.\n"
        "- **Helpful tables & code cards:** Sortable tables, callout boxes, and one-click **Copy** buttons.\n\n";

    raw_guide +=
        "## High-DPI, Pop-Out & VR\n\n"
        "{{BRAND}} adapts icons, sizing, and input timing automatically across displays and headsets:\n\n"
        "- **High-DPI & Retina displays:** Vector icons, crisp borders, and scaled fonts stay sharp at every zoom "
        "level (`75%` to `200%+`).\n"
        "- **Popped-out OS windows:** When a window pops out into a native OS window where see-through Glass "
        "blending is unavailable, the opacity slider switches cleanly to solid backdrop tint.\n"
        "- **VR <icon magnet /> Follow on Teleport:** In VR, the top-right corner of the title bar shows a compact "
        "<icon magnet /> button. Turn it **ON** to have that window travel with you across VR seat-hops and "
        "external walkarounds, or leave it **OFF** to keep the window parked in 3D space.\n"
        "- **VR laser-wand ergonomics:** In hoverless VR wand mode, Pop-Up Alerts and Live Status Strips stay "
        "visible longer for comfortable reading, Pop-Up Alerts show a <icon pause /> Hold button beside <icon cross />, "
        "click-pinned tooltips stay open across pointer release (with a safety timeout), and dropdown pickers "
        "apply a steady mouse-wheel ratchet so thumbsticks never overshoot.\n\n"
        "## Quick-Reference Gesture Glossary\n\n"
        "| Goal | Gesture |\n"
        "| :--- | :--- |\n"
        "| Adjust slider, knob, toggle, or menu | Hover + <kbd>Wheel</kbd> |\n"
        "| Fine / Coarse slider or knob stepping | **Fine (`0.25x`):** Hover + <kbd>{{MOD_ALT}} + Wheel</kbd>{{FINE_STEP_ALIAS}}<br>**Coarse (`4x`):** Hover + <kbd>{{MOD_PRIMARY}} + Wheel</kbd> |\n"
        "| Zoom window, Pop-Up Alert, or Status Strip | <kbd>{{MOD_PRIMARY}} + Wheel</kbd> *(over window, not over a control)* |\n"
        "| Adjust Glass Opacity or Backdrop Tint | <kbd>{{MOD_ALT}} + Wheel</kbd> *(over window, not over a control -- Opacity when Glass ON, Tint when OFF or popped out)* |\n"
        "| Toggle checkbox / switch or pin passive tip | **Click the text label** directly |\n"
        "| Move a floating window | Drag top **title bar** (or **right-drag** body when supported) |\n"
        "| Freeze / resume a Live Status Strip | Click <icon pause /> / <icon play /> between <icon cross /> and <icon gear /> *(shows <badge>+N</badge> while paused)* |\n"
        "| Open Alert / Status Strip Quick-Config | Click <icon gear /> (or **right-click** in 2D) |\n"
        "| Reposition alert without firing click action | Drag anywhere on the alert more than `6px` |\n"
        "| Follow / park a window in VR | Click top-right <icon magnet /> (**Follow on Teleport**) |\n"
        "| Hold a VR Pop-Up Alert open indefinitely | Click <icon pause /> beside <icon cross /> *(VR laser-wand mode)* |\n"
        "| Search inside this User Guide | Click **<icon search /> Find** in the top bar<br>*While typing:* <kbd>Enter</kbd> / <kbd>Shift + Enter</kbd>, <kbd>Esc</kbd> to exit |\n"
        "| Dismiss open popup, strip settings, or card | Click <icon cross />, **Done**, or outside the popup/card |\n\n";

    if (!b.custom_section_md.empty()) {
        const std::string trimmed_custom = ImGeeBadgeDetail::TrimBlankLines(b.custom_section_md);
        if (!trimmed_custom.empty()) {
            if (trimmed_custom.rfind("##", 0) != 0 && trimmed_custom.rfind("# ", 0) != 0) {
                raw_guide += "---\n\n";
            }
            raw_guide += trimmed_custom;
            raw_guide += "\n\n";
        }
    }

    raw_guide +=
        "## For Developers\n\n"
        "**ImGee** is a modular, BSD 3-Clause open-source UI toolkit on top of "
        "[Dear ImGui](https://github.com/ocornut/imgui) with zero platform lock-in. The same shared design powers "
        "C++ (**ImGee**), Lua (**LuiGee** in FlyWithLua), and Python (**ImGee in XPPython3**, `imgee` module), "
        "paired optionally with **ImgWindow** (2D/Pop-Out/VR windowing, typography packs, and edge docking) and "
        "**DynaXPLM** (version-safe X-Plane SDK loading).\n\n"
        "```cpp\n"
        "ImGui::MouseWheelSlider(\"Gain\", &gain, 0.0f, 1.0f, \"%.2f\");\n"
        "ImGui::TimedTooltip::TextMD(\"Scroll the mouse-wheel to adjust **Gain** (click label to pin).\");\n"
        "ImGui::ToggleButton(\"Live Preview\", &preview_on);\n"
        "ImGui::ImGeeBadge();\n"
        "```\n\n"
        "**Online (opens in browser):** "
        "[Visual Dashboard](https://slgoldberg.github.io/ImGee/) | "
        "[WASM Playground](https://slgoldberg.github.io/ImGee/playground/) | "
        "[GitHub Repository](https://github.com/slgoldberg/ImGee)\n";

    raw_guide = ImGeeBadgeDetail::ReplaceAllCopy(raw_guide, "{{GUIDE_TITLE}}", b.cached_title);
    raw_guide = ImGeeBadgeDetail::ReplaceAllCopy(raw_guide, "{{BRAND}}", eff_brand);
    raw_guide = ImGeeBadgeDetail::ReplaceAllCopy(raw_guide, "{{MOD_PRIMARY}}", is_macos ? std::string("Cmd") : std::string("Ctrl"));
    raw_guide = ImGeeBadgeDetail::ReplaceAllCopy(raw_guide, "{{MOD_ALT}}", is_macos ? std::string("Option") : std::string("Alt"));
    raw_guide = ImGeeBadgeDetail::ReplaceAllCopy(raw_guide, "{{FINE_STEP_ALIAS}}", is_macos ? std::string() : std::string(" (or <kbd>Shift + Wheel</kbd>)"));
    b.cached_is_macos = is_macos;
    b.cached_markdown.swap(raw_guide);
    return b.cached_markdown.c_str();
#endif
}

// ============================================================================
// 3. ImGui::ImGeeStamp -- Subtle Inline Footer Attribution Link
// ============================================================================

inline IMGUI_API bool ImGeeStamp(const char* str_id = "##imgee_stamp",
                                 const ImGeeAttributionConfig& cfg = ImGeeAttributionConfig()) {
    const char* safe_id = (str_id && str_id[0]) ? str_id : "##imgee_stamp";
    const char* label   = (cfg.label && cfg.label[0]) ? cfg.label : "UI powered by ImGee";

    bool clicked = false;
    {
        ImGeeBadgeDetail::ScopedAttributionFontScale font_scope(cfg.font_scale);

        const ImGuiStyle& st      = ImGui::GetStyle();
        const bool is_light       = ImGeeBadgeDetail::IsLightThemeActive();
        const ImVec2 text_sz      = ImGui::CalcTextSize(label, nullptr, true);
        const float icon_sz       = cfg.show_icon ? std::round((std::max)(9.0f, text_sz.y * 0.80f)) : 0.0f;
        const float icon_gap      = cfg.show_icon ? std::round((std::max)(3.0f, text_sz.y * 0.28f)) : 0.0f;
        const ImVec2 hit_sz((std::max)(1.0f, std::ceil(text_sz.x + (cfg.show_icon ? (icon_gap + icon_sz) : 0.0f))),
                            (std::max)(1.0f, std::ceil(text_sz.y)));

        clicked = ImGui::InvisibleButton(safe_id, hit_sz);
        const bool hovered = ImGui::IsItemHovered();
        const bool held    = ImGui::IsItemActive();
        if (hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            const ImVec2 r_min = ImGui::GetItemRectMin();
            const ImVec2 r_max = ImGui::GetItemRectMax();

            ImVec4 ink = st.Colors[ImGuiCol_Text];
            if (cfg.muted) {
                if (hovered || held) {
                    ink.w *= held ? 0.92f : 0.96f;
                } else {
                    const ImVec4 dis = st.Colors[ImGuiCol_TextDisabled];
                    if (dis.w >= 0.55f) {
                        ink = dis;
                    } else {
                        ink.w *= 0.68f;
                    }
                }
            } else {
                const ImVec4 acc = is_light
                    ? ImVec4(0.12f, 0.42f, 0.82f, 1.0f)
                    : ImVec4(0.45f, 0.74f, 1.00f, 1.0f);
                ink = acc;
                if (hovered || held) {
                    ink.x = ImGeeBadgeDetail::ClampF(ink.x + (is_light ? -0.06f : 0.12f), 0.0f, 1.0f);
                    ink.y = ImGeeBadgeDetail::ClampF(ink.y + (is_light ? -0.06f : 0.10f), 0.0f, 1.0f);
                    ink.z = ImGeeBadgeDetail::ClampF(ink.z + (is_light ? -0.04f : 0.06f), 0.0f, 1.0f);
                }
            }
            ink.w *= st.Alpha;
            const ImU32 ink_u32 = ImGui::GetColorU32(ink);

            const float text_y = std::floor(r_min.y + ((r_max.y - r_min.y) - text_sz.y) * 0.5f);
            dl->AddText(ImVec2(std::floor(r_min.x), text_y), ink_u32, label);

            if (hovered || held) {
                const float ul_y = std::floor(r_max.y) - 0.5f;
                ImGeeBadgeDetail::StrokeLineCompat(
                    dl, ImVec2(r_min.x, ul_y), ImVec2(r_min.x + text_sz.x, ul_y), ink_u32, 1.0f);
            }

            if (cfg.show_icon && icon_sz > 2.0f) {
                const ImVec2 icon_pos(
                    std::floor(r_min.x + text_sz.x + icon_gap),
                    std::floor(r_min.y + ((r_max.y - r_min.y) - icon_sz) * 0.5f));
                ImGeeBadgeDetail::DrawExternalLinkIcon(dl, icon_pos, icon_sz, ink_u32);
            }
        }

        // Delayed TimedTooltip on hover (strictly silent when TimedTooltip is disabled)
        std::string tip;
        if (cfg.show_version) {
            tip = std::string("**ImGee v") + ImGeeBadgeDetail::GetImGeeVersionString() + "**";
            const std::string host_str = ImGeeBadgeDetail::FormatHostAttribution();
            if (!host_str.empty()) {
                tip += " -- " + host_str;
            }
        } else {
            tip = "**ImGee UI Toolkit**";
        }
        tip += "\nShared controls: Zoom, Themes, Glass, mouse-wheel stepping, and High-DPI / Pop-Out / VR.";
        if (cfg.on_click != nullptr) {
            tip += "\nClick for details.";
        } else {
            const char* disp_url = (cfg.url && cfg.url[0]) ? cfg.url : "https://slgoldberg.github.io/ImGee/";
            if (std::strncmp(disp_url, "https://", 8) == 0) {
                disp_url += 8;
            } else if (std::strncmp(disp_url, "http://", 7) == 0) {
                disp_url += 7;
            }
            std::string host_disp(disp_url);
            while (!host_disp.empty() && host_disp.back() == '/') {
                host_disp.pop_back();
            }
            tip += "\n*Opens external website in your browser (" + host_disp + ").*";
        }
        ImGeeBadgeDetail::AttachAttributionTooltipMD(tip);
    }

    if (clicked) {
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::MarkItemInteracted();
#endif
        if (cfg.on_click != nullptr) {
            cfg.on_click(cfg.user_data);
        } else {
            ImGeeBadgeDetail::OpenAttributionUrl(cfg.url);
        }
    }
    return clicked;
}

// ============================================================================
// 4. ImGui::ImGeeBadge -- Subtle Pill With Self-Managed "About ImGee" InfoBox
// ============================================================================

inline IMGUI_API bool ImGeeBadge(const char* str_id = "##imgee_badge",
                                 const ImGeeAttributionConfig& cfg = ImGeeAttributionConfig()) {
    const char* safe_id = (str_id && str_id[0]) ? str_id : "##imgee_badge";
    const char* label   = (cfg.label && cfg.label[0]) ? cfg.label : "Made with ImGee";

    const ImGuiID badge_id = ImGui::GetID(safe_id);
    const ImGeeBadgeDetail::BadgeStateKey state_key = { ImGui::GetCurrentContext(), badge_id };
    bool& card_open = ImGeeBadgeDetail::GetBadgeOpenStateMap()[state_key];
    const bool is_light = ImGeeBadgeDetail::IsLightThemeActive();

    bool clicked = false;
    ImVec2 badge_min(0.0f, 0.0f);
    ImVec2 badge_max(0.0f, 0.0f);

    {
        ImGeeBadgeDetail::ScopedAttributionFontScale font_scope(cfg.font_scale);

        const ImGuiStyle& st  = ImGui::GetStyle();
        const ImVec2 text_sz  = ImGui::CalcTextSize(label, nullptr, true);
        const float pad_x     = std::round((std::max)(6.0f, text_sz.y * 0.55f));
        const float pad_y     = std::round((std::max)(2.0f, text_sz.y * 0.24f));
        const float icon_sz   = cfg.show_icon ? std::round((std::max)(10.0f, text_sz.y * 0.96f)) : 0.0f;
        const float icon_gap  = cfg.show_icon ? std::round((std::max)(4.0f, text_sz.y * 0.36f)) : 0.0f;
        const float inner_w   = text_sz.x + (cfg.show_icon ? (icon_sz + icon_gap) : 0.0f);
        const float pill_w    = std::ceil(pad_x * 2.0f + inner_w);
        const float pill_h    = std::ceil(pad_y * 2.0f + (std::max)(text_sz.y, icon_sz));
        const float rounding  = std::round(pill_h * 0.5f);

        clicked = ImGui::InvisibleButton(safe_id, ImVec2(pill_w, pill_h));
        badge_min = ImGui::GetItemRectMin();
        badge_max = ImGui::GetItemRectMax();
        const bool hovered = ImGui::IsItemHovered();
        const bool held    = ImGui::IsItemActive();
        if (hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            const bool active_visual = (cfg.on_click == nullptr && card_open);
            ImVec4 bg_col, bd_col, txt_col, ic_col;
            if (cfg.muted) {
                if (is_light) {
                    const float bg_a = held ? 0.14f : ((hovered || active_visual) ? 0.09f : 0.045f);
                    bg_col  = ImVec4(0.10f, 0.16f, 0.26f, bg_a);
                    bd_col  = ImVec4(0.22f, 0.34f, 0.50f, (hovered || active_visual) ? 0.52f : 0.28f);
                    txt_col = st.Colors[ImGuiCol_Text];
                    txt_col.w *= (hovered || active_visual) ? 0.94f : 0.70f;
                    ic_col  = active_visual
                        ? ImVec4(0.15f, 0.43f, 0.84f, 0.95f)
                        : ImVec4(txt_col.x, txt_col.y, txt_col.z, (hovered ? 0.90f : 0.72f));
                } else {
                    const float bg_a = held ? 0.17f : ((hovered || active_visual) ? 0.11f : 0.055f);
                    bg_col  = ImVec4(0.82f, 0.90f, 1.00f, bg_a);
                    bd_col  = ImVec4(0.62f, 0.74f, 0.92f, (hovered || active_visual) ? 0.52f : 0.28f);
                    txt_col = st.Colors[ImGuiCol_Text];
                    txt_col.w *= (hovered || active_visual) ? 0.95f : 0.72f;
                    ic_col  = active_visual
                        ? ImVec4(0.45f, 0.74f, 1.00f, 0.96f)
                        : ImVec4(txt_col.x, txt_col.y, txt_col.z, (hovered ? 0.92f : 0.76f));
                }
            } else {
                const ImVec4 acc = is_light
                    ? ImVec4(0.14f, 0.43f, 0.84f, 1.0f)
                    : ImVec4(0.32f, 0.64f, 0.98f, 1.0f);
                const float bg_a = held ? 0.30f : ((hovered || active_visual) ? 0.24f : 0.15f);
                bg_col  = ImVec4(acc.x, acc.y, acc.z, bg_a);
                bd_col  = ImVec4(acc.x, acc.y, acc.z, (hovered || active_visual) ? 0.88f : 0.58f);
                txt_col = st.Colors[ImGuiCol_Text];
                ic_col  = acc;
            }

            bg_col.w  *= st.Alpha;
            bd_col.w  *= st.Alpha;
            txt_col.w *= st.Alpha;
            ic_col.w  *= st.Alpha;

            dl->AddRectFilled(badge_min, badge_max, ImGui::GetColorU32(bg_col), rounding);
            ImGeeBadgeDetail::AddRectCompat(dl, badge_min, badge_max, ImGui::GetColorU32(bd_col), rounding, 1.0f);

            float cur_x = badge_min.x + pad_x;
            if (cfg.show_icon && icon_sz > 2.0f) {
                const ImVec2 icon_pos(
                    std::floor(cur_x),
                    std::floor(badge_min.y + (pill_h - icon_sz) * 0.5f));
                ImGeeBadgeDetail::DrawLogoIcon(dl, icon_pos, icon_sz, ImGui::GetColorU32(ic_col), cfg.icon_name);
                cur_x += icon_sz + icon_gap;
            }
            const float text_y = std::floor(badge_min.y + (pill_h - text_sz.y) * 0.5f);
            dl->AddText(ImVec2(std::floor(cur_x), text_y), ImGui::GetColorU32(txt_col), label);
        }

        // Suppress hover tooltip while the InfoBox card is open so the two never overlap
        if (!card_open || cfg.on_click != nullptr) {
            std::string tip = "Click to explore shared ImGee UI features.";
            if (cfg.show_version) {
                tip += std::string("\n**ImGee v") + ImGeeBadgeDetail::GetImGeeVersionString() + "**";
                const std::string host_str = ImGeeBadgeDetail::FormatHostAttribution();
                if (!host_str.empty()) {
                    tip += " -- " + host_str;
                }
            }
            ImGeeBadgeDetail::AttachAttributionTooltipMD(tip);
        }
    }

    if (clicked) {
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::MarkItemInteracted();
        ImGui::TimedTooltip::ClearActiveTooltip();
#endif
        if (cfg.on_click != nullptr) {
            cfg.on_click(cfg.user_data);
            return true;
        }
        card_open = !card_open;
    }

    if (cfg.on_click == nullptr) {
        void* global_guide_ud = nullptr;
        const ImGeeOpenGuideCallback global_guide_fn = ImGui::GetImGeeUserGuideLauncher(&global_guide_ud);
        const ImGeeOpenGuideCallback active_guide_fn = (cfg.on_open_guide != nullptr) ? cfg.on_open_guide : global_guide_fn;
        void* const active_guide_ud = (cfg.on_open_guide != nullptr) ? cfg.user_data : global_guide_ud;
        bool launch_guide = false;

        char box_id[48];
        std::snprintf(box_id, sizeof(box_id), "##imgee_about_%08X", static_cast<unsigned int>(badge_id));
#if defined(IMGEE_INFOBOX_DEFINED) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::InfoBoxConfig ib_cfg = ImGui::InfoBoxConfig::FromPreset(
            is_light ? ImGui::InfoCardPreset::InfoNote : ImGui::InfoCardPreset::IdeInspector);
        ib_cfg.interactive        = cfg.interactive_card;
        ib_cfg.default_wrap_width = 410.0f;
        ib_cfg.min_wrap_width     = 280.0f;
        ib_cfg.max_wrap_width     = 520.0f;
        ib_cfg.header.badge_text  = "ImGee";
        ib_cfg.header.icon_name   = (cfg.show_icon && cfg.icon_name && cfg.icon_name[0]) ? cfg.icon_name : "";
        ib_cfg.header.title       = "Shared UI Toolkit";
        if (cfg.show_version) {
            ib_cfg.header.right_status_badge = std::string("v") + ImGeeBadgeDetail::GetImGeeVersionString();
            const std::string host_str = ImGeeBadgeDetail::FormatHostAttribution();
            if (!host_str.empty()) {
                ib_cfg.header.right_status_subtext = host_str;
            }
        }
        if (ImGui::BeginInfoBox(box_id, &card_open, badge_min, badge_max, ib_cfg)) {
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
            ImGui::MarkdownConfig md_cfg;
            if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
                md_cfg = *def_md;
            }
            md_cfg.wrapWidth          = 0.0f; // Honor BeginInfoBox's active PushTextWrapPos stack cleanly
            md_cfg.showCodeCopyButton = false;
            ImGui::Markdown::TextWrapped(ImGeeBadgeDetail::GetAboutImGeeBodyMarkdown(), &md_cfg);
#else
            ImGui::TextWrapped("%s", ImGeeBadgeDetail::GetAboutImGeeBodyMarkdown());
#endif
            ImGeeBadgeDetail::LastCardGeometry& geom = ImGeeBadgeDetail::GetLastCardGeometry();
            geom.guide_btn_min = ImVec2(0.0f, 0.0f);
            geom.guide_btn_max = ImVec2(0.0f, 0.0f);
            if (active_guide_fn != nullptr) {
                ImGui::Spacing();
                ImGui::Dummy(ImVec2(0.0f, 2.0f));
                if (ImGeeBadgeDetail::DrawOpenUserGuideButton(is_light, true)) {
                    card_open    = false;
                    launch_guide = true;
                    ImGui::TimedTooltip::MarkItemInteracted();
                    ImGui::TimedTooltip::ClearActiveTooltip();
                }
                ImGui::Dummy(ImVec2(0.0f, 2.0f));
            }
            ImGui::Spacing();
            {
                ImVec4 sep_col = ib_cfg.border_color;
                sep_col.w *= 0.45f;
                ImGui::PushStyleColor(ImGuiCol_Separator, sep_col);
                ImGui::Separator();
                ImGui::PopStyleColor();
            }
            ImGui::Spacing();
            {
                ImVec4 muted_tx = ImGui::GetStyle().Colors[ImGuiCol_Text];
                muted_tx.w *= 0.72f;
                ImGui::PushStyleColor(ImGuiCol_Text, muted_tx);
                ImGui::BeginGroup();
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
                ImGui::Markdown::TextWrapped(ImGeeBadgeDetail::GetAboutImGeeWebLinksMarkdown(), &md_cfg);
#else
                ImGui::TextWrapped("%s", ImGeeBadgeDetail::GetAboutImGeeWebLinksMarkdown());
#endif
                ImGui::EndGroup();
                geom.footer_min = ImGui::GetItemRectMin();
                geom.footer_max = ImGui::GetItemRectMax();
                ImGui::PopStyleColor();
            }
            ImGui::EndInfoBox();
        }
#else
        // Pure-imgui.h fallback when TimedTooltip / InfoBox is disabled
        if (clicked && card_open) {
            ImGui::OpenPopup(box_id);
        }
        if (ImGui::BeginPopup(box_id)) {
            const float wrap_w = 380.0f;
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap_w);
            ImGui::TextUnformatted(ImGeeBadgeDetail::GetAboutImGeeBodyMarkdown());
            ImGui::PopTextWrapPos();
            ImGeeBadgeDetail::LastCardGeometry& geom = ImGeeBadgeDetail::GetLastCardGeometry();
            geom.guide_btn_min = ImVec2(0.0f, 0.0f);
            geom.guide_btn_max = ImVec2(0.0f, 0.0f);
            if (active_guide_fn != nullptr) {
                ImGui::Spacing();
                ImGui::Dummy(ImVec2(0.0f, 2.0f));
                if (ImGeeBadgeDetail::DrawOpenUserGuideButton(is_light, true, wrap_w)) {
                    card_open    = false;
                    launch_guide = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::Dummy(ImVec2(0.0f, 2.0f));
            }
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            {
                ImVec4 muted_tx = ImGui::GetStyle().Colors[ImGuiCol_Text];
                muted_tx.w *= 0.72f;
                ImGui::PushStyleColor(ImGuiCol_Text, muted_tx);
                ImGui::BeginGroup();
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap_w);
                ImGui::TextUnformatted(ImGeeBadgeDetail::GetAboutImGeeWebLinksMarkdown());
                ImGui::PopTextWrapPos();
                ImGui::EndGroup();
                geom.footer_min = ImGui::GetItemRectMin();
                geom.footer_max = ImGui::GetItemRectMax();
                ImGui::PopStyleColor();
            }
            ImGui::Spacing();
            if (ImGui::Button("Close")) {
                card_open = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        } else if (!clicked) {
            card_open = false;
        }
#endif
        if (launch_guide && active_guide_fn != nullptr) {
            active_guide_fn(ImGui::GetImGeeUserGuideMarkdown(),
                            ImGeeBadgeDetail::GetResolvedUserGuideTitle().c_str(),
                            active_guide_ud);
        }
    }

    return clicked;
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_IMGEE_BADGE_H
#endif // !IMGEE_DISABLE_IMGEE_BADGE && !IMGEE_DISABLE_WIDGETS
