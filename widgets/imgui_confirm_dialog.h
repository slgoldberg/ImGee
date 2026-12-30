// ============================================================================
// ImGee Widgets: Standalone Confirmation Modal & Dirty-Popover Guard
//                (widgets/imgui_confirm_dialog.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Pure-ImGui, single-header confirmation modal dialog widget with semantic
// theme-aware action button roles, multi-row responsive button layouts,
// optional unified icons & Markdown/StyledText bodies, delayed TimedTooltips,
// optional "Don't ask again" checkbox, 100% opaque Glass-safe backdrop, and
// a TrackDirtyPopoverClose() helper for dirty-state close interception on
// BeginAnchoredPopup() / BeginStripMenu() popovers.
//
// Dependencies:
//   - Public imgui.h ONLY (zero imgui_internal.h, zero XPLM/ImgWindow coupling).
//   - Automatically integrates with ButtonLink, CheckboxLink, Icon/ButtonIcon,
//     MarkdownExt/StyledText, FontRoles (Bold heading), and TimedTooltip when
//     those headers are included, with clean fallbacks if omitted/disabled.
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_CONFIRM_DIALOG   // Exclude ConfirmDialog & helpers
//   #define IMGEE_DISABLE_WIDGETS          // Exclude all ImGee widgets
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_CONFIRM_DIALOG) && \
    !defined(CONTRIB_DISABLE_CONFIRM_DIALOG) && \
    !defined(IMGUI_CONTRIB_DISABLE_CONFIRM_DIALOG) && \
    !defined(IMGUI_DISABLE_CONFIRM_DIALOG) && \
    !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGUI_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_EXTRA_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS)

#ifndef IMGUI_CONFIRM_DIALOG_H
#define IMGUI_CONFIRM_DIALOG_H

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
#include <cfloat>
#include <cmath>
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

// ============================================================================
// Public Types & Enums
// ============================================================================

enum class ConfirmDialogTone : int {
    Info     = 0,
    Question = 1,
    Warning  = 2,
    Danger   = 3
};

enum class ConfirmButtonRole : int {
    Neutral   = 0,
    Primary   = 1,
    Secondary = 2,
    Danger    = 3,
    Cancel    = 4
};

struct ConfirmButtonSpec {
    std::string       label;
    std::string       icon_name;                    // Optional unified icon name (ImGui::Icon / ButtonIcon)
    std::string       tooltip_md;                   // Optional delayed TimedTooltip::TextMD on hover
    ConfirmButtonRole role       = ConfirmButtonRole::Neutral;
    int               row        = 0;               // Buttons sharing the same row divide available width evenly
    bool              is_default = false;           // Optional default visual emphasis
    bool              is_cancel  = false;           // Triggered on Esc if allow_escape_cancel == true
};

struct ConfirmDialogConfig {
    std::string                    title               = "Confirm";
    std::string                    heading;         // Optional bold heading line with tone icon inside body
    std::string                    body;            // Supports MarkdownExt / StyledText when use_markdown == true
    bool                           use_markdown        = true;
    ConfirmDialogTone              tone                = ConfirmDialogTone::Warning;
    std::string                    icon_name;       // Optional override; empty uses tone default
    float                          min_width           = 360.0f;
    float                          max_width           = 520.0f;
    bool                           allow_escape_cancel = true;
    std::string                    dont_ask_again_label;
    std::vector<ConfirmButtonSpec> buttons;
};

struct ConfirmDialogState {
    bool open_requested  = false;
    bool close_requested = false;
    bool is_open         = false;
    bool dont_ask_again  = false;
    int  last_result     = -1;
    bool _needs_scroll   = false;

    void Open() {
        open_requested  = true;
        close_requested = false;
        last_result     = -1;
        _needs_scroll   = false;
    }

    void Close() {
        open_requested  = false;
        close_requested = true;
        is_open         = false;
        _needs_scroll   = false;
    }
};

struct DirtyPopoverGuardState {
    bool was_open = false;
};

// ============================================================================
// Internal Helpers
// ============================================================================

namespace ConfirmDialogDetail {

    inline float ClampF(float v, float lo, float hi) {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    inline bool IsEscapePressedCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
        return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
#else
        const int idx = ImGui::GetIO().KeyMap[ImGuiKey_Escape];
        return (idx >= 0) ? ImGui::IsKeyPressed(idx, false) : false;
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

    inline bool IsLightThemeActive() {
        const ImVec4& bg = ImGui::GetStyle().Colors[ImGuiCol_PopupBg];
        const float lum  = 0.299f * bg.x + 0.587f * bg.y + 0.114f * bg.z;
        return (lum > 0.55f);
    }

    inline ImVec4 GetToneAccent(ConfirmDialogTone tone, bool light_theme) {
        switch (tone) {
            case ConfirmDialogTone::Info:
                return light_theme ? ImVec4(0.12f, 0.44f, 0.78f, 1.0f) : ImVec4(0.36f, 0.74f, 0.98f, 1.0f);
            case ConfirmDialogTone::Question:
                return light_theme ? ImVec4(0.24f, 0.42f, 0.74f, 1.0f) : ImVec4(0.46f, 0.76f, 0.98f, 1.0f);
            case ConfirmDialogTone::Danger:
                return light_theme ? ImVec4(0.76f, 0.16f, 0.18f, 1.0f) : ImVec4(0.95f, 0.34f, 0.34f, 1.0f);
            case ConfirmDialogTone::Warning:
            default:
                return light_theme ? ImVec4(0.76f, 0.48f, 0.06f, 1.0f) : ImVec4(0.96f, 0.72f, 0.22f, 1.0f);
        }
    }

    inline const char* GetDefaultToneIconName(ConfirmDialogTone tone) {
        switch (tone) {
            case ConfirmDialogTone::Info:     return "info";
            case ConfirmDialogTone::Question: return "info";
            case ConfirmDialogTone::Danger:   return "warning";
            case ConfirmDialogTone::Warning:
            default:                          return "warning";
        }
    }

    // Minimal procedural fallback glyph used only when widgets/imgui_icons.h is excluded
    inline void DrawFallbackToneGlyph(ImDrawList* dl, const ImVec2& pos, float sz,
                                      ImU32 col, ConfirmDialogTone tone) {
        if (!dl || sz <= 2.0f) return;
        const float cx = pos.x + sz * 0.5f;
        const float cy = pos.y + sz * 0.5f;
        const float r  = sz * 0.44f;
        if (tone == ConfirmDialogTone::Warning || tone == ConfirmDialogTone::Danger) {
            const ImVec2 top(cx, pos.y + sz * 0.08f);
            const ImVec2 bl(pos.x + sz * 0.08f, pos.y + sz * 0.90f);
            const ImVec2 br(pos.x + sz * 0.92f, pos.y + sz * 0.90f);
            dl->AddTriangle(top, br, bl, col, (std::max)(1.4f, sz * 0.10f));
            dl->AddLine(ImVec2(cx, pos.y + sz * 0.34f), ImVec2(cx, pos.y + sz * 0.64f), col, (std::max)(1.4f, sz * 0.10f));
            dl->AddCircleFilled(ImVec2(cx, pos.y + sz * 0.77f), (std::max)(1.0f, sz * 0.065f), col);
        } else {
            dl->AddCircle(ImVec2(cx, cy), r, col, 20, (std::max)(1.4f, sz * 0.10f));
            dl->AddCircleFilled(ImVec2(cx, pos.y + sz * 0.30f), (std::max)(1.0f, sz * 0.07f), col);
            dl->AddLine(ImVec2(cx, pos.y + sz * 0.46f), ImVec2(cx, pos.y + sz * 0.74f), col, (std::max)(1.4f, sz * 0.10f));
        }
    }

    inline std::string BuildModalTitle(const char* popup_id, const std::string& title) {
        const std::string visible = title.empty() ? std::string("Confirm") : title;
        if (!popup_id || !popup_id[0]) {
            return visible + "###imgee_confirm_dialog";
        }
        const char* hash3 = std::strstr(popup_id, "###");
        if (hash3 != nullptr) {
            return visible + std::string(hash3);
        }
        const char* hash2 = std::strstr(popup_id, "##");
        if (hash2 != nullptr) {
            // Convert ##suffix into ###suffix so dynamic cfg.title updates never break popup identity
            return visible + "###" + std::string(hash2 + 2);
        }
        return visible + "###" + std::string(popup_id);
    }

    inline void AttachDelayedButtonTooltip(const std::string& tooltip_md) {
        if (tooltip_md.empty()) return;
#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED) && \
    !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP) && \
    !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        ImGui::TimedTooltip::TextMD("%s", tooltip_md.c_str());
#elif defined(IMGUI_TOOLTIP_EXT_READY) && \
    !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::Text("%s", tooltip_md.c_str());
#else
        (void)tooltip_md;
#endif
    }

    inline int PushRoleButtonColors(ConfirmButtonRole role, bool light_theme) {
        switch (role) {
            case ConfirmButtonRole::Primary:
                if (light_theme) {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.15f, 0.50f, 0.28f, 0.94f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.19f, 0.58f, 0.34f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.12f, 0.42f, 0.23f, 1.00f));
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.20f, 0.52f, 0.30f, 0.88f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.62f, 0.36f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.16f, 0.44f, 0.25f, 1.00f));
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.98f, 0.99f, 0.99f, 1.00f));
                return 4;

            case ConfirmButtonRole::Secondary:
                if (light_theme) {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.20f, 0.40f, 0.62f, 0.92f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.48f, 0.72f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.16f, 0.34f, 0.54f, 1.00f));
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.23f, 0.40f, 0.58f, 0.88f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.29f, 0.49f, 0.70f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.19f, 0.34f, 0.50f, 1.00f));
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.97f, 0.99f, 1.00f, 1.00f));
                return 4;

            case ConfirmButtonRole::Danger:
                if (light_theme) {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.72f, 0.18f, 0.20f, 0.94f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.23f, 0.25f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.60f, 0.14f, 0.16f, 1.00f));
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.64f, 0.18f, 0.20f, 0.90f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.76f, 0.23f, 0.25f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.54f, 0.14f, 0.16f, 1.00f));
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.99f, 0.97f, 0.97f, 1.00f));
                return 4;

            case ConfirmButtonRole::Cancel:
            case ConfirmButtonRole::Neutral:
            default:
                return 0;
        }
    }

    inline ImFont* ResolveBoldFont() {
#if (defined(IMGUI_FONT_ROLES_H) || defined(IMGUI_TYPOGRAPHY_H)) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* f = ImGui::GetFont(ImGui::ImFontRole::Bold)) {
            return f;
        }
#endif
        return nullptr;
    }

    inline void PushBoldFontCompat(ImFont* bold_font) {
        if (!bold_font) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        // Pass 0.0f to preserve the current pre-scaling FontSizeBase (zoom/DPI applies once, never zoom^2).
        ImGui::PushFont(bold_font, 0.0f);
#else
        ImGui::PushFont(bold_font);
#endif
    }

    inline void RenderDialogBody(const std::string& body, bool use_markdown, float wrap_w) {
        if (body.empty()) return;
        const float eff_wrap = (std::max)(80.0f, wrap_w);
        if (use_markdown) {
#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
            ImGui::MarkdownConfig md_cfg;
            if (const ImGui::MarkdownConfig* def_md = ImGui::GetDefaultMarkdownConfig()) {
                md_cfg = *def_md;
            }
            md_cfg.wrapWidth          = eff_wrap;
            md_cfg.showCodeCopyButton = false;
            ImGui::MarkdownExt(body.c_str(), body.size(), &md_cfg);
#elif defined(IMGUI_STYLED_TEXT_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + eff_wrap);
            ImGui::StyledTextWrapped("%s", body.c_str());
            ImGui::PopTextWrapPos();
#else
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + eff_wrap);
            ImGui::TextWrapped("%s", body.c_str());
            ImGui::PopTextWrapPos();
#endif
        } else {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + eff_wrap);
            ImGui::TextWrapped("%s", body.c_str());
            ImGui::PopTextWrapPos();
        }
    }

    inline bool RenderDialogButton(const ConfirmButtonSpec& spec, float btn_w) {
        const std::string lbl = spec.label.empty() ? std::string("OK") : spec.label;
        const ImVec2 sz(btn_w, 0.0f);
        bool clicked = false;

        if (!spec.icon_name.empty()) {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && \
    !defined(IMGEE_DISABLE_ICON_BUTTON) && !defined(CONTRIB_DISABLE_ICON_BUTTON) && !defined(IMGUI_DISABLE_ICON_BUTTON)
            clicked = ImGui::ButtonIcon(lbl.c_str(), spec.icon_name.c_str(), sz, false, nullptr, nullptr);
#elif defined(IMGUI_CLICKABLE_LINKS_H) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
            clicked = static_cast<bool>(ImGui::ButtonLink(lbl.c_str(), sz));
#else
            clicked = ImGui::Button(lbl.c_str(), sz);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
#endif
        } else {
#if defined(IMGUI_CLICKABLE_LINKS_H) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
            clicked = static_cast<bool>(ImGui::ButtonLink(lbl.c_str(), sz));
#else
            clicked = ImGui::Button(lbl.c_str(), sz);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
#endif
        }

        if (spec.is_default) {
            if (ImDrawList* dl = ImGui::GetWindowDrawList()) {
                const ImVec2 p_min = ImGui::GetItemRectMin();
                const ImVec2 p_max = ImGui::GetItemRectMax();
                const float rounding = ImGui::GetStyle().FrameRounding;
                const bool light = IsLightThemeActive();
                const ImVec4 border_f = (spec.role == ConfirmButtonRole::Neutral || spec.role == ConfirmButtonRole::Cancel)
                    ? ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]
                    : (light ? ImVec4(0.05f, 0.07f, 0.10f, 0.35f) : ImVec4(1.00f, 1.00f, 1.00f, 0.42f));
                AddRectCompat(dl, p_min, p_max, ImGui::GetColorU32(border_f), rounding, 1.5f);
            }
        }

        AttachDelayedButtonTooltip(spec.tooltip_md);
        return clicked;
    }

} // namespace ConfirmDialogDetail

// ============================================================================
// Public API
// ============================================================================

/** Zero-boilerplate builder for a standard 2-button (or 1-button if cancel_label is empty)
 *  confirmation dialog. Button 0 is confirm (default); Button 1 is cancel (Esc target). */
inline ConfirmDialogConfig MakeConfirmDialog(
    const std::string& title,
    const std::string& body,
    const std::string& confirm_label,
    const std::string& cancel_label = "Cancel",
    ConfirmDialogTone  tone         = ConfirmDialogTone::Warning,
    ConfirmButtonRole  confirm_role = ConfirmButtonRole::Danger)
{
    ConfirmDialogConfig cfg;
    cfg.title               = title.empty() ? std::string("Confirm") : title;
    cfg.body                = body;
    cfg.use_markdown        = true;
    cfg.tone                = tone;
    cfg.allow_escape_cancel = true;

    ConfirmButtonSpec confirm_btn;
    confirm_btn.label      = confirm_label.empty() ? std::string("Confirm") : confirm_label;
    confirm_btn.role       = confirm_role;
    confirm_btn.row        = 0;
    confirm_btn.is_default = true;
    confirm_btn.is_cancel  = false;
    cfg.buttons.push_back(confirm_btn);

    if (!cancel_label.empty()) {
        ConfirmButtonSpec cancel_btn;
        cancel_btn.label      = cancel_label;
        cancel_btn.role       = ConfirmButtonRole::Cancel;
        cancel_btn.row        = 0;
        cancel_btn.is_default = false;
        cancel_btn.is_cancel  = true;
        cfg.buttons.push_back(cancel_btn);
    }

    return cfg;
}

/** Dirty-popover close interception helper for BeginAnchoredPopup() / BeginStripMenu().
 *  Returns true (and calls confirm_state.Open()) on the exact frame a dirty popover closes
 *  without an explicit commit (outside-click, Esc, or trigger toggle). Lets a [Keep Editing]
 *  action simply re-open the popover cleanly without nesting ImGui modals inside popups. */
inline bool TrackDirtyPopoverClose(bool popup_open_this_frame,
                                   bool has_unsaved_changes,
                                   bool committed_this_frame,
                                   DirtyPopoverGuardState& guard,
                                   ConfirmDialogState& confirm_state)
{
    if (committed_this_frame) {
        // Explicit commit either on the closing frame (popup_open_this_frame == true right
        // before CloseCurrentPopup takes effect next frame) or on the closed frame itself:
        // disarm the guard so the ensuing close does not raise a spurious modal.
        guard.was_open = false;
        return false;
    }

    if (popup_open_this_frame) {
        guard.was_open = true;
        return false;
    }

    if (guard.was_open) {
        guard.was_open = false;
        if (has_unsaved_changes) {
            confirm_state.Open();
            return true;
        }
    }
    return false;
}

/** Draws a centered, scale-aware, Glass-safe opaque confirmation modal dialog.
 *  Returns:
 *    - `0 .. N-1` on the exact frame the user clicks button `i` (or presses `Esc` when a
 *      button has `is_cancel == true` and `cfg.allow_escape_cancel == true`).
 *    - `-2` on the exact frame the user dismisses via `Esc` when `cfg.allow_escape_cancel`
 *      is true and no button has `is_cancel == true`.
 *    - `-1` on all other frames (modal closed or still open awaiting user choice). */
inline int DrawConfirmDialog(const char* popup_id,
                             const ConfirmDialogConfig& cfg,
                             ConfirmDialogState& state)
{
    const std::string modal_title = ConfirmDialogDetail::BuildModalTitle(popup_id, cfg.title);

    if (state.open_requested) {
        ImGui::OpenPopup(modal_title.c_str());
        state.open_requested  = false;
        state.close_requested = false;
    }

    // Scale-aware constraints safely clamped to current viewport bounds
    const float font_sz = (std::max)(8.0f, ImGui::GetFontSize());
    const float scale   = ConfirmDialogDetail::ClampF(font_sz / 14.0f, 0.75f, 3.0f);

    ImVec2 vp_center(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f);
    ImVec2 vp_size = ImGui::GetIO().DisplaySize;
#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM >= 18000)
    if (const ImGuiViewport* vp = ImGui::GetMainViewport()) {
        if (vp->Size.x > 0.0f && vp->Size.y > 0.0f) {
            vp_center = vp->GetCenter();
            vp_size   = vp->Size;
        }
    }
#endif
    const float vp_max_w = (std::max)(180.0f, vp_size.x - 24.0f);
    const float vp_max_h = (std::max)(140.0f, vp_size.y - 32.0f);

    float eff_max_w = (cfg.max_width > 0.0f) ? (cfg.max_width * scale) : (520.0f * scale);
    eff_max_w       = (std::min)(eff_max_w, vp_max_w);
    float eff_min_w = (cfg.min_width > 0.0f) ? (cfg.min_width * scale) : (360.0f * scale);
    eff_min_w       = (std::min)(eff_min_w, eff_max_w);

    ImGui::SetNextWindowPos(vp_center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(eff_min_w, 0.0f), ImVec2(eff_max_w, vp_max_h));

    // Guarantee 100% opaque modal backdrop, crisp border separation & strong dim overlay
    // even over translucent Glass windows or dark host panels.
    const ImGuiStyle& st    = ImGui::GetStyle();
    const bool light_theme  = ConfirmDialogDetail::IsLightThemeActive();
    const ImVec4 tone_col   = ConfirmDialogDetail::GetToneAccent(cfg.tone, light_theme);
    ImVec4 opaque_bg        = st.Colors[ImGuiCol_PopupBg];
    const float bg_rgb_sum  = opaque_bg.x + opaque_bg.y + opaque_bg.z;
    if (bg_rgb_sum < 0.05f && !light_theme) {
        opaque_bg = ImVec4(0.11f, 0.13f, 0.17f, 1.00f);
    } else if (light_theme && bg_rgb_sum < 1.50f) {
        opaque_bg = ImVec4(0.97f, 0.97f, 0.98f, 1.00f);
    }
    opaque_bg.w = 1.00f;

    // Crisp high-contrast modal border (bright slate + subtle tone tint in dark themes;
    // dark slate + subtle tone tint in light themes) matching BLU-fx modal sharpness.
    const ImVec4 base_border = light_theme
        ? ImVec4(0.28f, 0.34f, 0.42f, 1.00f)
        : ImVec4(0.54f, 0.60f, 0.68f, 1.00f);
    const ImVec4 modal_border(
        base_border.x * 0.72f + tone_col.x * 0.28f,
        base_border.y * 0.72f + tone_col.y * 0.28f,
        base_border.z * 0.72f + tone_col.z * 0.28f,
        light_theme ? 0.90f : 0.94f);
    const float modal_border_sz = (scale >= 1.35f) ? 2.0f : 1.5f;

    ImVec4 dim_bg = st.Colors[ImGuiCol_ModalWindowDimBg];
    if (dim_bg.w < 0.58f) {
        dim_bg = light_theme
            ? ImVec4(0.08f, 0.10f, 0.14f, 0.58f)
            : ImVec4(0.02f, 0.03f, 0.05f, 0.62f);
    }

    ImGui::PushStyleColor(ImGuiCol_PopupBg, opaque_bg);
    ImGui::PushStyleColor(ImGuiCol_Border, modal_border);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, dim_bg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, modal_border_sz);

    int result = -1;
    // Suppress spurious ~2px vertical scrollbars under AlwaysAutoResize + vp_max_h constraints
    // unless rendered content genuinely exceeds vp_max_h.
    ImGuiWindowFlags modal_flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings;
    if (!state._needs_scroll) {
        modal_flags |= ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    }

    if (ImGui::BeginPopupModal(modal_title.c_str(), nullptr, modal_flags)) {
        if (state.close_requested) {
            state.close_requested = false;
            state.is_open         = false;
            state._needs_scroll   = false;
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            ImGui::PopStyleVar(1);
            ImGui::PopStyleColor(3);
            return -1;
        }

        state.is_open = true;

        const char*  eff_icon     = cfg.icon_name.empty()
            ? ConfirmDialogDetail::GetDefaultToneIconName(cfg.tone)
            : cfg.icon_name.c_str();
        (void)eff_icon;
        const float  icon_sz      = std::round(font_sz * 1.12f);
        const float  icon_gap     = std::round(8.0f * scale);
        const float  content_avail = (std::max)(80.0f, ImGui::GetContentRegionAvail().x);

        auto renderToneIcon = [&]() {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS)
            if (eff_icon && eff_icon[0] && ImGui::IsResolvableIcon(eff_icon)) {
                ImGui::Icon(eff_icon, icon_sz, &tone_col);
                return;
            }
#endif
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float oy = std::round((font_sz - icon_sz) * 0.5f);
            ImGui::Dummy(ImVec2(icon_sz, font_sz));
            ConfirmDialogDetail::DrawFallbackToneGlyph(
                ImGui::GetWindowDrawList(), ImVec2(p.x, p.y + oy), icon_sz,
                ImGui::GetColorU32(tone_col), cfg.tone);
        };

        // 1. Optional bold heading + tone icon (BLU-fx style), or inline tone icon beside body
        if (!cfg.heading.empty()) {
            renderToneIcon();
            ImGui::SameLine(0.0f, icon_gap);
            ImFont* bold_font = ConfirmDialogDetail::ResolveBoldFont();
            ConfirmDialogDetail::PushBoldFontCompat(bold_font);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + (std::max)(60.0f, content_avail - icon_sz - icon_gap));
            ImGui::TextWrapped("%s", cfg.heading.c_str());
            ImGui::PopTextWrapPos();
            if (bold_font) {
                ImGui::PopFont();
            }

            if (!cfg.body.empty()) {
                ImGui::Spacing();
                ConfirmDialogDetail::RenderDialogBody(cfg.body, cfg.use_markdown, content_avail);
            }
        } else if (!cfg.body.empty()) {
            renderToneIcon();
            ImGui::SameLine(0.0f, icon_gap);
            const float body_wrap_w = (std::max)(80.0f, content_avail - icon_sz - icon_gap);
            ImGui::BeginGroup();
            ConfirmDialogDetail::RenderDialogBody(cfg.body, cfg.use_markdown, body_wrap_w);
            ImGui::EndGroup();
        }

        // 2. Optional "Don't ask again" checkbox
        if (!cfg.dont_ask_again_label.empty()) {
            ImGui::Spacing();
#if defined(IMGUI_CLICKABLE_LINKS_H) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
            ImGui::CheckboxLink(cfg.dont_ask_again_label.c_str(), &state.dont_ask_again);
#else
            ImGui::Checkbox(cfg.dont_ask_again_label.c_str(), &state.dont_ask_again);
            if (ImGui::IsItemHovered()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
#endif
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // 3. Action button rows (grouped by ascending `row`, preserving caller index order within each row)
        if (cfg.buttons.empty()) {
            ConfirmButtonSpec fallback_ok;
            fallback_ok.label      = "OK";
            fallback_ok.role       = ConfirmButtonRole::Primary;
            fallback_ok.is_default = true;
            const int pushed = ConfirmDialogDetail::PushRoleButtonColors(fallback_ok.role, light_theme);
            const bool clicked = ConfirmDialogDetail::RenderDialogButton(fallback_ok, ImGui::GetContentRegionAvail().x);
            if (pushed > 0) ImGui::PopStyleColor(pushed);
            if (clicked) {
                result = 0;
            }
        } else {
            std::vector<int> row_ids;
            row_ids.reserve(cfg.buttons.size());
            for (size_t i = 0; i < cfg.buttons.size(); ++i) {
                const int r = cfg.buttons[i].row;
                if (std::find(row_ids.begin(), row_ids.end(), r) == row_ids.end()) {
                    row_ids.push_back(r);
                }
            }
            std::sort(row_ids.begin(), row_ids.end());

            const float item_gap = ImGui::GetStyle().ItemSpacing.x;
            for (size_t ri = 0; ri < row_ids.size(); ++ri) {
                if (ri > 0) {
                    ImGui::Spacing();
                }
                const int target_row = row_ids[ri];
                std::vector<int> indices;
                for (size_t bi = 0; bi < cfg.buttons.size(); ++bi) {
                    if (cfg.buttons[bi].row == target_row) {
                        indices.push_back(static_cast<int>(bi));
                    }
                }
                const size_t count = indices.size();
                if (count == 0) continue;

                const float avail_w = (std::max)(40.0f, ImGui::GetContentRegionAvail().x);
                const float total_gap = item_gap * static_cast<float>(count - 1);
                const float base_btn_w = (count == 1)
                    ? avail_w
                    : std::floor((std::max)(24.0f, avail_w - total_gap) / static_cast<float>(count));

                for (size_t k = 0; k < count; ++k) {
                    if (k > 0) {
                        ImGui::SameLine(0.0f, item_gap);
                    }
                    const int orig_idx = indices[k];
                    const ConfirmButtonSpec& spec = cfg.buttons[static_cast<size_t>(orig_idx)];
                    const float btn_w = (count == 1)
                        ? avail_w
                        : ((k + 1 == count)
                            ? (std::max)(24.0f, avail_w - (base_btn_w + item_gap) * static_cast<float>(count - 1))
                            : base_btn_w);

                    ImGui::PushID(orig_idx);
                    const int pushed = ConfirmDialogDetail::PushRoleButtonColors(spec.role, light_theme);
                    const bool clicked = ConfirmDialogDetail::RenderDialogButton(spec, btn_w);
                    if (pushed > 0) {
                        ImGui::PopStyleColor(pushed);
                    }
                    ImGui::PopID();

                    if (clicked && result == -1) {
                        result = orig_idx;
                    }
                }
            }
        }

        // 4. Optional Escape-to-cancel handling
        if (result == -1 && cfg.allow_escape_cancel && ConfirmDialogDetail::IsEscapePressedCompat()) {
            int cancel_idx = -2;
            for (size_t i = 0; i < cfg.buttons.size(); ++i) {
                if (cfg.buttons[i].is_cancel) {
                    cancel_idx = static_cast<int>(i);
                    break;
                }
            }
            result = cancel_idx;
        }

        // Track whether content genuinely overflows vp_max_h so huge dialogs get a scrollbar
        // on the next frame while normal confirmation dialogs remain 100% scrollbar-free.
        const float required_outer_h = (ImGui::GetCursorPosY() - st.ItemSpacing.y) + st.WindowPadding.y;
        state._needs_scroll = (required_outer_h > vp_max_h + 2.0f) || (ImGui::GetScrollMaxY() > 2.0f);

        if (result != -1) {
            state.last_result   = result;
            state.is_open       = false;
            state._needs_scroll = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    } else {
        state.is_open         = false;
        state.close_requested = false;
        state._needs_scroll   = false;
    }

    ImGui::PopStyleVar(1);
    ImGui::PopStyleColor(3);
    return result;
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_CONFIRM_DIALOG_H
#endif // !IMGEE_DISABLE_CONFIRM_DIALOG && !IMGEE_DISABLE_WIDGETS
