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

    struct ScopedAttributionFontScale {
        bool  pushed_font    = false;
        bool  changed_scale  = false;
        float prev_win_scale = 1.0f;

        explicit ScopedAttributionFontScale(float font_scale) {
            const float eff_scale = (font_scale > 0.0f) ? ClampF(font_scale, 0.50f, 2.0f) : 1.0f;
            if (std::fabs(eff_scale - 1.0f) <= 0.005f) {
                return;
            }
            ImFont* cur_font = ImGui::GetFont();
            if (!cur_font) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            const float cur_sz = (std::max)(8.0f, ImGui::GetFontSize());
            ImGui::PushFont(cur_font, cur_sz * eff_scale);
            pushed_font = true;
#else
            const float global_scale = (ImGui::GetIO().FontGlobalScale > 0.05f) ? ImGui::GetIO().FontGlobalScale : 1.0f;
            if (cur_font->FontSize > 0.0f && ImGui::GetFontSize() > 0.0f) {
                const float observed = ImGui::GetFontSize() / (cur_font->FontSize * global_scale);
                if (observed > 0.05f) {
                    prev_win_scale = observed;
                    ImGui::SetWindowFontScale(observed * eff_scale);
                    changed_scale = true;
                }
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

    inline bool DrawOpenUserGuideButton(bool is_light) {
        const char* btn_label = "Open ImGee User Guide";
        const ImGuiStyle& st  = ImGui::GetStyle();
        const ImVec2 txt_sz   = ImGui::CalcTextSize(btn_label, nullptr, true);
        const float pad_x     = std::round((std::max)(10.0f, st.FramePadding.x * 2.0f));
        const float pad_y     = std::round((std::max)(4.0f,  st.FramePadding.y * 1.4f));
        const float icon_sz   = std::round((std::max)(11.0f, txt_sz.y * 0.96f));
        const float icon_gap  = std::round((std::max)(6.0f,  txt_sz.y * 0.42f));
        const float btn_w     = std::ceil(pad_x * 2.0f + icon_sz + icon_gap + txt_sz.x);
        const float btn_h     = std::ceil(pad_y * 2.0f + (std::max)(txt_sz.y, icon_sz));
        const float rounding  = std::round((std::max)(4.0f, st.FrameRounding));

        const bool clicked = ImGui::InvisibleButton("##imgee_open_guide_btn", ImVec2(btn_w, btn_h));
        const bool hovered = ImGui::IsItemHovered();
        const bool held    = ImGui::IsItemActive();
        if (hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
            const ImVec2 r_min = ImGui::GetItemRectMin();
            const ImVec2 r_max = ImGui::GetItemRectMax();
            const ImVec4 acc   = is_light
                ? ImVec4(0.14f, 0.43f, 0.84f, 1.0f)
                : ImVec4(0.32f, 0.64f, 0.98f, 1.0f);
            ImVec4 bg_col(acc.x, acc.y, acc.z, held ? 0.34f : (hovered ? 0.25f : 0.16f));
            ImVec4 bd_col(acc.x, acc.y, acc.z, hovered ? 0.90f : 0.60f);
            ImVec4 tx_col = st.Colors[ImGuiCol_Text];
            bg_col.w *= st.Alpha;
            bd_col.w *= st.Alpha;
            tx_col.w *= st.Alpha;
            ImVec4 ic_col = acc;
            ic_col.w *= st.Alpha;

            dl->AddRectFilled(r_min, r_max, ImGui::GetColorU32(bg_col), rounding);
            AddRectCompat(dl, r_min, r_max, ImGui::GetColorU32(bd_col), rounding, 1.0f);

            const ImVec2 ic_pos(
                std::floor(r_min.x + pad_x),
                std::floor(r_min.y + ((r_max.y - r_min.y) - icon_sz) * 0.5f));
            DrawBookOpenIcon(dl, ic_pos, icon_sz, ImGui::GetColorU32(ic_col));

            const ImVec2 tx_pos(
                std::floor(r_min.x + pad_x + icon_sz + icon_gap),
                std::floor(r_min.y + ((r_max.y - r_min.y) - txt_sz.y) * 0.5f));
            dl->AddText(tx_pos, ImGui::GetColorU32(tx_col), btn_label);
        }

        AttachAttributionTooltipMD(
            "Open the built-in searchable **ImGee User Guide** inside this window (no browser required).");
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

inline IMGUI_API const char* GetAboutImGeeMarkdown() {
    return
        "This interface is built with **ImGee**, a shared open-source toolkit on top of "
        "[Dear ImGui](https://github.com/ocornut/imgui) that gives applications and plugins "
        "a consistent, intuitive desktop-like experience.\n\n"
        "- **Zoom & `[Fit]`** -- Scale windows smoothly with the zoom bar or <icon gear /> menu, "
        "and click **`[Fit]`** anytime to snap a window back to its natural size.\n"
        "- **Themes & Glass** -- Switch between dark and light palettes or toggle translucent "
        "**Glass** mode with adjustable opacity and tint.\n"
        "- **Mouse-Wheel & Click Ergonomics** -- Scroll the wheel over sliders, toggles, knobs, "
        "and menus instead of tedious click-and-drag; click labels to toggle controls or pin tooltips.\n"
        "- **High-DPI, Pop-Out & VR** -- Windows, tooltips, and alerts adapt cleanly across "
        "high-DPI displays, popped-out OS windows, and VR.\n\n"
        "**Online (opens in browser):** "
        "[Visual Dashboard](https://slgoldberg.github.io/ImGee/) | "
        "[WASM Playground](https://slgoldberg.github.io/ImGee/playground/) | "
        "[GitHub](https://github.com/slgoldberg/ImGee)";
}

inline IMGUI_API const char* GetImGeeUserGuideMarkdown() {
#if defined(IMGEE_DISABLE_EMBEDDED_USER_GUIDE) || defined(CONTRIB_DISABLE_EMBEDDED_USER_GUIDE)
    return GetAboutImGeeMarkdown();
#else
    // Chunked into <= 3.5 KB string literals to stay well below MSVC's 16,380-byte C2026 limit.
    static const std::string s_guide =
        std::string(
            "# ImGee User Guide\n\n"
            "## Welcome to ImGee\n\n"
            "This window is powered by **ImGee**, a shared open-source user-interface toolkit built on top of "
            "[Dear ImGui](https://github.com/ocornut/imgui). Instead of every application, tool, or plugin inventing "
            "its own sliders, zoom shortcuts, tooltips, and themes, ImGee gives them a common set of controls that "
            "look familiar and respond consistently everywhere you encounter them.\n\n"
            "Once you learn a gesture in one ImGee window -- scrolling a wheel over a slider, clicking a label to "
            "toggle a setting, or adjusting window zoom and Glass transparency -- those same habits carry straight "
            "over to every other ImGee-powered window.\n\n"
            "> [!TIP]\n"
            "> Use the **Find** bar at the top of this viewer (`Ctrl+F` / `Cmd+F`) or open the collapsible "
            "**Contents** panel to jump straight to any topic below.\n\n"
            "---\n\n"
            "## Window Bar & <icon gear /> Menu\n\n"
            "Most ImGee windows include a unified top bar -- either a full two-row **Panel** bar or a compact "
            "single-row **Widget** bar with a <icon gear /> settings button. Compact **Strip** toolbars tuck those "
            "same controls onto an inline flipside panel so your workspace stays uncluttered.\n\n"
            "### Zoom & `[Fit]`\n\n"
            "- **Scale smoothly:** Use the `-` / `+` buttons, drag or scroll over the zoom slider, or press "
            "**`Ctrl + Wheel`** (**`Cmd + Wheel`** on macOS) anywhere inside the window to step zoom by `5%`.\n"
            "- **Reset Zoom:** Click the reset icon beside the zoom readout (or double-click a resettable zoom "
            "control) to snap back to `100%` immediately.\n"
            "- **`[Fit]` button:** If you resize a window manually and later want its clean default proportions "
            "back, click **`[Fit]`**. Click **`[Fit]`** a second time right away to undo back to your previous size.\n\n"
            "### Dark & Light Themes\n\n"
            "Switch themes anytime from the theme selector in the window bar or <icon gear /> menu:\n\n"
            "| Theme | Look & Best Use |\n"
            "| :--- | :--- |\n"
            "| **Charcoal** | Low-glare dark slate studio default for dim environments |\n"
            "| **Rusty** | Warm bronze-accented dark palette |\n"
            "| **ImGui Dark** | Classic high-contrast dark ImGui palette |\n"
            "| **ImGui Classic** | Traditional cool blue-slate ImGui styling |\n"
            "| **Paper Light** | Crisp high-contrast light surface for bright daytime lighting |\n\n"
            "### Translucent Glass Mode (Opacity & Tint)\n\n"
            "- **Glass toggle:** Switches the window backdrop between translucent **Glass** (letting the scene "
            "behind the window stay visible) and solid **Opaque** mode.\n"
            "- **Opacity slider (Glass ON):** Adjusts translucency in `2%` steps -- or hold **`Alt + Wheel`** "
            "(**`Option + Wheel`** on macOS) anywhere over the window while Glass is enabled.\n"
            "- **Tint / Saturation slider (Glass OFF):** Controls how much of the active theme's color blends into "
            "the solid opaque backdrop.\n"
            "- **Always legible popups:** Menus, tooltips, info cards, and dialogs automatically stay 100% opaque "
            "even when opened over a translucent Glass window.\n\n"
        ) +
        std::string(
            "### Dynamic Cursors, Pop-Out & Monitor-Edge Docking\n\n"
            "- **Dynamic Cursors:** Interactive controls change the pointer automatically -- a **Hand** cursor on "
            "clickable buttons, links, and toggles; a horizontal resize arrow on sliders; a vertical resize arrow "
            "on scroll-wheel dropdowns; and a four-way move arrow on drag bars. If you prefer your OS default "
            "pointer (or notice cursor lag under heavy GPU load), toggle Dynamic Cursors off in the window bar "
            "or <icon gear /> menu.\n"
            "- **Pop-Out / Pop-In:** On hosts that support multi-window desktop mode, click the pop-out button "
            "in the top-right corner to move a floating window into a native OS window on any monitor, and click "
            "Pop-In to bring it back.\n"
            "- **Monitor-Edge Docking:** Windows that opt into edge docking show a dock/pin control (or snap when "
            "dragged to an outer monitor edge), collapsing into a slim edge tab or hover-to-peek drawer so they "
            "stay one click away without blocking your main view.\n\n"
            "---\n\n"
            "## Mouse-Wheel, Keyboard & Click Ergonomics\n\n"
            "ImGee is designed so you rarely have to fight tiny drag handles or cramped scrollbars.\n\n"
            "### Mouse-Wheel Control Stepping\n\n"
            "Hover any ImGee slider, drag box, toggle switch, checkbox, rotary knob, or pulldown menu and roll the "
            "mouse wheel to change its value directly:\n\n"
            "- **Fine adjustment (`0.25x` step):** Hold **`Shift`** or **`Alt`** (**`Option`**) while scrolling.\n"
            "- **Coarse adjustment (`4x` step):** Hold **`Ctrl`** (**`Cmd`**) while scrolling.\n"
            "- **Scroll-safe inside long panels:** Whenever a window or pane is vertically scrollable, bare mouse "
            "wheel events scroll the page instead of accidentally bumping controls as they pass under your cursor. "
            "Closed pulldown menus also pass scroll events safely through to their parent panel.\n"
            "- **Natural list direction:** Rolling the wheel downward always steps forward down a list or menu.\n"
            "- **Reset button:** Many sliders, drags, knobs, and dropdowns include an attached reset button to "
            "restore their default value -- click it again to undo and restore your previous value.\n\n"
            "### Labels, Tooltips & Window Movement\n\n"
            "- **Click labels directly:** You do not have to aim exclusively for a tiny checkbox box or toggle "
            "pill -- clicking the text label next to a toggle or checkbox activates it too.\n"
            "- **Delayed, non-distracting tooltips:** Tooltips wait for a brief hover pause before appearing so "
            "sweeping your pointer across a busy panel never triggers distracting pop-up flicker. Once you click, "
            "drag, wheel-scroll, or type into a control, its tooltip stays quietly out of your way.\n"
            "- **Click to pin passive tips:** Clicking a read-only readout or info label toggles its tooltip open "
            "immediately so you can read longer descriptions comfortably.\n"
            "- **Moving windows:** Left-drag along the top title drag bar to reposition a window. In hosts that "
            "enable right-drag movement, you can also right-drag anywhere inside the window body.\n"
            "- **Keyboard dismissal:** Press **`Esc`** to close open popups, menus, confirmation modals, or "
            "info cards without losing your place.\n\n"
            "---\n\n"
        ) +
        std::string(
            "## Toast Alerts & Ephemeral Tickers\n\n"
            "Applications and plugins can surface non-blocking notifications and live activity feeds using ImGee's "
            "**Toast** and **Ticker** overlays.\n\n"
            "### Toast Alerts (\"Growl\" Notifications)\n\n"
            "- **Hover to pause:** Resting your pointer over an alert pauses its countdown timer and fade-out "
            "(and pauses the whole visible stack when multiple alerts are stacked) so an important message never "
            "disappears mid-read.\n"
            "- **Dismiss vs. Action vs. Drag:** Click **`[X]`** on the left to dismiss an alert silently without "
            "running its action. Click the alert body to trigger its action (when clickable). Dragging more than "
            "`6px` moves the alert without accidentally firing its click action.\n"
            "- **Quick-Config strip:** Click the <icon gear /> icon beside **`[X]`** -- or right-click anywhere on "
            "a floating toast in 2D -- to open the inline Quick-Config strip (size/zoom, options, and placement). "
            "All active alert timers freeze automatically while Quick-Config is open.\n"
            "- **Quick zoom:** Hold **`Ctrl + Wheel`** (**`Cmd + Wheel`**) while hovering to scale alert size.\n\n"
            "### Ephemeral Tickers & Closed Captions\n\n"
            "Tickers display brief real-time events, command echoes, or spoken captions in four layouts:\n\n"
            "| Mode | Behavior |\n"
            "| :--- | :--- |\n"
            "| **Chip Shift** | Discrete horizontal chips flowing oldest-left to newest-right |\n"
            "| **Smooth Sweep** | Continuous right-to-left marquee stream (pauses on hover) |\n"
            "| **Caption Roll** | Static wrapped caption lines (`1` to `N` lines) rolling smoothly upward |\n"
            "| **Vertical Stack** | Compact stacked event rows anchored cleanly to top or bottom |\n\n"
            "- **Consecutive repeat coalescing:** Rapid repeated events fold cleanly into a compact count (`x 3`) "
            "or hold-duration badge (`1.4s`) without cluttering the strip.\n"
            "- **Early dismiss & History log:** Clicking **`[X]`** clears the live strip immediately while keeping "
            "every entry in the scrollable **History** log, where you can filter by category or click **Copy All**.\n"
            "- **Quick-Config:** Click <icon gear /> beside **`[X]`** (or right-click the strip in 2D) to switch "
            "modes or adjust zoom; live ticker timers and marquee motion pause automatically while open.\n\n"
            "---\n\n"
            "## Built-In Document Viewer\n\n"
            "Long manuals and guides -- including the one you are reading right now -- run inside ImGee's "
            "virtualized **Document Viewer**:\n\n"
            "- **Live Search (`Ctrl+F` / `Cmd+F`):** Highlight matches across the entire document, jump between "
            "hits with **Prev** / **Next** (`Shift+Enter` / `Enter`), and toggle case sensitivity (**`Aa`**).\n"
            "- **Collapsible Table of Contents:** Jump directly to any heading, or click `#section` cross-reference "
            "links inside the prose.\n"
            "- **Reading-spot anchoring:** Changing zoom level or resizing the window keeps you anchored to the "
            "heading and paragraph you were reading instead of jumping pages away.\n"
            "- **Interactive code blocks & tables:** Sortable tables, formatted GFM callouts, and one-click "
            "**Copy** buttons on code snippets.\n\n"
            "---\n\n"
        ) +
        std::string(
            "## High-DPI, Pop-Out & VR\n\n"
            "ImGee automatically adapts typography, icons, and input timing across display environments:\n\n"
            "- **High-DPI & Retina displays:** Procedural vector icons, crisp borders, and scaled font sizes "
            "remain razor-sharp at any zoom factor (`75%` to `200%+`).\n"
            "- **Popped-out OS windows:** When a window pops out into a native OS frame where per-pixel window "
            "transparency is unavailable, Glass controls automatically switch cleanly to solid backdrop saturation "
            "so settings stay meaningful and legible.\n"
            "- **VR 3D mouse & laser-wand mode:** In hoverless VR laser-wand mode, alert and ticker display "
            "durations automatically stretch for comfortable reading, Toast alerts add a compact **`[||]`** "
            "Hold/Pin button beside **`[X]`**, click-pinned tooltips stay open across pointer release (with a "
            "bounded safety timeout), and discrete pickers apply a smooth wheel cadence ratchet so triggers and "
            "thumbsticks never skip multiple items at once.\n\n"
            "---\n\n"
            "## For Developers\n\n"
            "ImGee is part of a modular, BSD 3-Clause open-source ecosystem designed to stay lean, standalone, and "
            "zero-bloat:\n\n"
            "- **ImGee (C++17 header-only):** Pure-ImGui widgets, extensions, themes, Markdown, Document Viewer, "
            "WindowChrome, OverlayCanvas, ToastManager, TickerFeed, InfoBox, and ConfirmDialog -- zero XPLM or "
            "platform coupling. Also available for Lua scripting via **LuiGee** (in FlyWithLua) and as a native "
            "Python port via **`imgee` for Python / XPPython3**.\n"
            "- **ImgWindow:** Optional X-Plane host layer handling 2D/Pop-Out/VR windows, Panel Graphics, "
            "turnkey standard typography packs with merged FontAwesome icons, monitor-edge docking, and atomic "
            "window-state persistence.\n"
            "- **DynaXPLM:** Optional header-only dynamic XPLM symbol loader so plugins target older and newer "
            "X-Plane SDKs cleanly from a single binary.\n\n"
            "A few lines of idiomatic ImGee C++ give you mouse-wheel stepping, delayed Markdown tooltips, active "
            "cursors, and this attribution badge out of the box:\n\n"
            "```cpp\n"
            "ImGui::MouseWheelSliderFloat(\"Gain\", &gain, 0.0f, 1.0f, \"%.2f\");\n"
            "ImGui::TimedTooltip::TextMD(\"Scroll the wheel to adjust **Gain** (hold `Shift` for fine steps).\");\n"
            "ImGui::ToggleButton(\"Live Preview\", &preview_on);\n"
            "ImGui::ImGeeBadge();\n"
            "```\n\n"
            "**Online (opens in browser):** "
            "[Visual Dashboard](https://slgoldberg.github.io/ImGee/) | "
            "[WASM Playground](https://slgoldberg.github.io/ImGee/playground/) | "
            "[GitHub Repository](https://github.com/slgoldberg/ImGee)\n"
        );
    return s_guide.c_str();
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
            ImGui::Markdown::TextWrapped(ImGui::GetAboutImGeeMarkdown(), &md_cfg);
#else
            ImGui::TextWrapped("%s", ImGui::GetAboutImGeeMarkdown());
#endif
            if (active_guide_fn != nullptr) {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                if (ImGeeBadgeDetail::DrawOpenUserGuideButton(is_light)) {
                    card_open    = false;
                    launch_guide = true;
                    ImGui::TimedTooltip::MarkItemInteracted();
                    ImGui::TimedTooltip::ClearActiveTooltip();
                }
            }
            ImGui::EndInfoBox();
        }
#else
        // Pure-imgui.h fallback when TimedTooltip / InfoBox is disabled
        if (clicked && card_open) {
            ImGui::OpenPopup(box_id);
        }
        if (ImGui::BeginPopup(box_id)) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 380.0f);
            ImGui::TextUnformatted(ImGui::GetAboutImGeeMarkdown());
            ImGui::PopTextWrapPos();
            if (active_guide_fn != nullptr) {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();
                if (ImGeeBadgeDetail::DrawOpenUserGuideButton(is_light)) {
                    card_open    = false;
                    launch_guide = true;
                    ImGui::CloseCurrentPopup();
                }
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
            active_guide_fn(ImGui::GetImGeeUserGuideMarkdown(), "ImGee User Guide", active_guide_ud);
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
