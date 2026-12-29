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
//   - ImGui::GetAboutImGeeMarkdown() -- embedded simmer-first + developer-link
//                            Markdown copy with zero file I/O.
//
// Dependencies:
//   - Public imgui.h ONLY (zero imgui_internal.h, zero XPLM/ImgWindow coupling).
//   - Seamlessly integrates with ImGee's unified icon engine, TimedTooltip,
//     InfoBox, MarkdownExt, and OpenURL when included, with clean compile-time
//     fallbacks if any sibling is omitted or disabled.
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_IMGEE_BADGE   // Exclude ImGeeStamp & ImGeeBadge
//   #define IMGEE_DISABLE_WIDGETS       // Exclude all ImGee widgets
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
#define IMGEE_ATTRIBUTION_BADGE_DEFINED 1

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
// 1. Public Configuration & Host Attribution Bridge
// ============================================================================

struct ImGeeAttributionConfig {
    const char* label            = nullptr;       // Default: "UI powered by ImGee" (Stamp) / "Made with ImGee" (Badge)
    const char* url              = "https://slgoldberg.github.io/ImGee/";
    const char* icon_name        = "imgee_logo";  // Named texture -> procedural "imgee" mark fallback
    bool        show_icon        = true;          // Leading logo mark (Badge) / trailing external-link icon (Stamp)
    bool        muted            = true;          // Subtle styling so host plugin branding stays primary
    bool        show_version     = true;          // Include IMGEE_VERSION (+ registered host version) in tooltip & card
    float       font_scale       = 0.88f;         // Compact footer scale (<= 0.0f inherits 1.0x)
    bool        interactive_card = true;          // Default Badge InfoBox is interactive (clickable links, [X], Esc)
    void      (*on_click)(void* user_data) = nullptr; // Optional click override (e.g., launch ImgDocWindow)
    void*       user_data        = nullptr;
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

} // namespace ImGeeBadgeDetail

// ============================================================================
// 2. Host Attribution Registration & Embedded "About ImGee" Copy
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
        "**For developers:** "
        "[Visual Dashboard](https://slgoldberg.github.io/ImGee/) | "
        "[WASM Playground](https://slgoldberg.github.io/ImGee/playground/) | "
        "[GitHub](https://github.com/slgoldberg/ImGee)";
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
        tip += "\nShared controls: Zoom, Themes, Glass, mouse-wheel stepping, and Pop-Out / VR.";
        tip += (cfg.on_click != nullptr)
            ? "\nClick for details."
            : "\nClick to open documentation.";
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
        (void)ImGui::ShowInfoBoxMD(box_id, &card_open, badge_min, badge_max, ImGui::GetAboutImGeeMarkdown(), ib_cfg);
#else
        // Pure-imgui.h fallback when TimedTooltip / InfoBox is disabled
        if (clicked && card_open) {
            ImGui::OpenPopup(box_id);
        }
        if (ImGui::BeginPopup(box_id)) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 380.0f);
            ImGui::TextUnformatted(ImGui::GetAboutImGeeMarkdown());
            ImGui::PopTextWrapPos();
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
