// ============================================================================
// ImGui Contrib Widgets: Clickable Links & Item Cursor (imgui_clickable_links.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Ergonomic link affordance helpers for Dear ImGui widgets:
// Eliminates repetitive boilerplate by automatically attaching the hand cursor
// (ImGuiMouseCursor_Hand) to buttons, checkboxes, text links, and selectables
// when hovered.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && \
    !defined(IMGEE_DISABLE_CLICKABLE_LINK) && \
    !defined(CONTRIB_DISABLE_CLICKABLE_LINKS) && \
    !defined(CONTRIB_DISABLE_CLICKABLE_LINK) && \
    !defined(IMGUI_CONTRIB_DISABLE_CLICKABLE_LINKS) && \
    !defined(IMGUI_CONTRIB_DISABLE_CLICKABLE_LINK) && \
    !defined(IMGUI_DISABLE_CONTRIB_CLICKABLE_LINKS) && \
    !defined(IMGUI_DISABLE_CONTRIB_CLICKABLE_LINK) && \
    !defined(IMGUI_DISABLE_CLICKABLE_LINKS) && \
    !defined(IMGUI_DISABLE_CLICKABLE_LINK) && \
    !defined(IMGUI_DISABLE_EXTRA_CLICKABLE_LINKS) && \
    !defined(IMGUI_DISABLE_EXTRA_CLICKABLE_LINK)
#ifndef IMGUI_CLICKABLE_LINKS_H
#define IMGUI_CLICKABLE_LINKS_H
#define IMGUI_EXTRA_CLICKABLE_LINK_H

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
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <algorithm>
#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#else
    #include <sys/stat.h>
#endif

#if defined(__has_include)
    #if __has_include("imgui_icons.h")
        #include "imgui_icons.h"
    #elif __has_include("widgets/imgui_icons.h")
        #include "widgets/imgui_icons.h"
    #endif
#else
    #include "imgui_icons.h"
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

#ifndef IMGEE_PROPORTIONAL_CHECKBOX_DEFINED
#define IMGEE_PROPORTIONAL_CHECKBOX_DEFINED
namespace ImGui {
    namespace Detail {
        inline float& GetDefaultCheckboxScaleStorage() {
            static float s_Scale = 0.85f;
            return s_Scale;
        }

        inline void CheckboxAddRect(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, float thickness) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->AddRect(p_min, p_max, col, rounding, thickness, ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->AddRect(p_min, p_max, col, rounding, ImDrawFlags_None, thickness);
#else
            dl->AddRect(p_min, p_max, col, rounding, 0, thickness);
#endif
        }

        inline void CheckboxAddPolyline(ImDrawList* dl, const ImVec2* pts, int count, ImU32 col, float thickness) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->AddPolyline(pts, count, col, thickness, ImDrawFlags_None);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->AddPolyline(pts, count, col, ImDrawFlags_None, thickness);
#else
            dl->AddPolyline(pts, count, col, false, thickness);
#endif
        }

        inline bool ProportionalCheckbox(const char* label,
                                         bool* v,
                                         ImVec2* out_box_min = nullptr,
                                         ImVec2* out_box_max = nullptr)
        {
            if (!v) return false;
            const char* safe_label = label ? label : "";
            const float scale = GetDefaultCheckboxScaleStorage();
            const float row_h = ImGui::GetFrameHeight();

            if (scale <= 0.0f || scale >= 1.0f) {
                const bool pressed = ImGui::Checkbox(safe_label, v);
                if (out_box_min || out_box_max) {
                    const ImVec2 mn = ImGui::GetItemRectMin();
                    if (out_box_min) *out_box_min = mn;
                    if (out_box_max) *out_box_max = ImVec2(mn.x + row_h, mn.y + row_h);
                }
                return pressed;
            }

            const ImGuiStyle& style = ImGui::GetStyle();
            const float font_sz = ImGui::GetFontSize();
            const float raw_box = std::round(font_sz * scale);
            const float min_box = (std::min)(10.0f, row_h);
            const float box_sz  = (std::max)(min_box, (std::min)(row_h, raw_box));

            const char* id_pos = std::strstr(safe_label, "##");
            const bool has_visible_text = (id_pos != safe_label) && (safe_label[0] != '\0');
            const ImVec2 label_sz = has_visible_text
                ? ImGui::CalcTextSize(safe_label, id_pos, false)
                : ImVec2(0.0f, 0.0f);

            const float total_w = has_visible_text
                ? (box_sz + style.ItemInnerSpacing.x + label_sz.x)
                : box_sz;

            ImGui::AlignTextToFramePadding();
            const char* btn_id = (safe_label[0] != '\0') ? safe_label : "##imgee_checkbox";
            const bool pressed = ImGui::InvisibleButton(btn_id, ImVec2(total_w, row_h));
            if (pressed) {
                *v = !(*v);
            }

            const bool hovered = ImGui::IsItemHovered();
            const bool held    = ImGui::IsItemActive();

            const ImVec2 item_min = ImGui::GetItemRectMin();
            const float box_y = std::floor(item_min.y + (row_h - box_sz) * 0.5f + 0.5f);
            const ImVec2 box_min(item_min.x, box_y);
            const ImVec2 box_max(item_min.x + box_sz, box_y + box_sz);

            if (out_box_min) *out_box_min = box_min;
            if (out_box_max) *out_box_max = box_max;

            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (dl) {
                const ImU32 bg_col = ImGui::GetColorU32(
                    (held && hovered) ? ImGuiCol_FrameBgActive
                                      : (hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg));
                const float rounding = (std::min)(style.FrameRounding, box_sz * 0.25f);
                dl->AddRectFilled(box_min, box_max, bg_col, rounding);

                if (style.FrameBorderSize > 0.0f) {
                    CheckboxAddRect(dl, box_min, box_max, ImGui::GetColorU32(ImGuiCol_Border),
                                    rounding, style.FrameBorderSize);
                }

                if (*v) {
                    const float pad = (std::max)(2.0f, std::floor(box_sz * 0.20f));
                    const float sz  = (std::max)(4.0f, box_sz - pad * 2.0f);
                    const ImVec2 p0(box_min.x + pad + sz * 0.05f, box_min.y + pad + sz * 0.52f);
                    const ImVec2 p1(box_min.x + pad + sz * 0.36f, box_min.y + pad + sz * 0.84f);
                    const ImVec2 p2(box_min.x + pad + sz * 0.95f, box_min.y + pad + sz * 0.16f);
                    const ImVec2 pts[3] = { p0, p1, p2 };
                    const float thickness = (std::max)(1.5f, box_sz * 0.14f);
                    CheckboxAddPolyline(dl, pts, 3, ImGui::GetColorU32(ImGuiCol_CheckMark), thickness);
                }

                if (has_visible_text) {
                    const float text_x = box_max.x + style.ItemInnerSpacing.x;
                    const float text_y = std::floor(item_min.y + (row_h - label_sz.y) * 0.5f + 0.5f);
                    dl->AddText(ImVec2(text_x, text_y), ImGui::GetColorU32(ImGuiCol_Text), safe_label, id_pos);
                }
            }

            return pressed;
        }
    } // namespace Detail

    inline IMGUI_API void SetDefaultCheckboxScale(float scale) {
        Detail::GetDefaultCheckboxScaleStorage() = scale;
    }

    inline IMGUI_API float GetDefaultCheckboxScale() {
        return Detail::GetDefaultCheckboxScaleStorage();
    }
} // namespace ImGui
#endif // IMGEE_PROPORTIONAL_CHECKBOX_DEFINED

#ifndef IMGEE_PROPORTIONAL_RADIO_BUTTON_DEFINED
#define IMGEE_PROPORTIONAL_RADIO_BUTTON_DEFINED 1
namespace ImGui {
    namespace Detail {
        inline float& GetDefaultRadioButtonScaleStorage() {
            static float s_Scale = 0.85f;
            return s_Scale;
        }

        inline bool ProportionalRadioButton(const char* label,
                                            bool active,
                                            ImVec2* out_circle_min = nullptr,
                                            ImVec2* out_circle_max = nullptr)
        {
            const char* safe_label = label ? label : "";
            const float scale = GetDefaultRadioButtonScaleStorage();
            const float row_h = ImGui::GetFrameHeight();

            if (scale <= 0.0f || std::fabs(scale - 1.0f) < 0.005f) {
                const bool pressed = ImGui::RadioButton(safe_label, active);
                if (out_circle_min || out_circle_max) {
                    const ImVec2 mn = ImGui::GetItemRectMin();
                    if (out_circle_min) *out_circle_min = mn;
                    if (out_circle_max) *out_circle_max = ImVec2(mn.x + row_h, mn.y + row_h);
                }
                return pressed;
            }

            const ImGuiStyle& style = ImGui::GetStyle();
            const float raw_d    = std::round(row_h * scale);
            const float min_d    = (std::min)(10.0f, row_h);
            const float circle_d = (std::max)(min_d, raw_d);
            const float eff_h    = (std::max)(row_h, circle_d);

            const char* id_pos = std::strstr(safe_label, "##");
            const bool has_visible_text = (id_pos != safe_label) && (safe_label[0] != '\0');
            const ImVec2 label_sz = has_visible_text
                ? ImGui::CalcTextSize(safe_label, id_pos, false)
                : ImVec2(0.0f, 0.0f);

            const float total_w = has_visible_text
                ? (circle_d + style.ItemInnerSpacing.x + label_sz.x)
                : circle_d;

            ImGui::AlignTextToFramePadding();
            const char* btn_id = (safe_label[0] != '\0') ? safe_label : "##imgee_radio";
            const bool pressed = ImGui::InvisibleButton(btn_id, ImVec2(total_w, eff_h));

            const bool hovered = ImGui::IsItemHovered();
            const bool held    = ImGui::IsItemActive();

            const ImVec2 item_min = ImGui::GetItemRectMin();
            const float circle_y = std::floor(item_min.y + (eff_h - circle_d) * 0.5f + 0.5f);
            const ImVec2 circle_min(item_min.x, circle_y);
            const ImVec2 circle_max(item_min.x + circle_d, circle_y + circle_d);

            if (out_circle_min) *out_circle_min = circle_min;
            if (out_circle_max) *out_circle_max = circle_max;

            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (dl) {
                const ImVec2 center(
                    std::floor(circle_min.x + circle_d * 0.5f + 0.5f),
                    std::floor(circle_min.y + circle_d * 0.5f + 0.5f));
                const float radius = (std::max)(3.0f, (circle_d - 1.0f) * 0.5f);

                const ImU32 bg_col = ImGui::GetColorU32(
                    (held && hovered) ? ImGuiCol_FrameBgActive
                                      : (hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg));
                dl->AddCircleFilled(center, radius, bg_col, 0);

                if (active) {
                    const float pad   = (std::max)(1.0f, std::floor(circle_d / 6.0f));
                    const float dot_r = (std::max)(1.5f, radius - pad);
                    dl->AddCircleFilled(center, dot_r, ImGui::GetColorU32(ImGuiCol_CheckMark), 0);
                }

                if (style.FrameBorderSize > 0.0f) {
                    if (style.Colors[ImGuiCol_BorderShadow].w > 0.0f) {
                        dl->AddCircle(ImVec2(center.x + 1.0f, center.y + 1.0f), radius,
                                      ImGui::GetColorU32(ImGuiCol_BorderShadow), 0, style.FrameBorderSize);
                    }
                    dl->AddCircle(center, radius, ImGui::GetColorU32(ImGuiCol_Border), 0, style.FrameBorderSize);
                }

                if (has_visible_text) {
                    const float text_x = circle_max.x + style.ItemInnerSpacing.x;
                    const float text_y = std::floor(item_min.y + (eff_h - label_sz.y) * 0.5f + 0.5f);
                    dl->AddText(ImVec2(text_x, text_y), ImGui::GetColorU32(ImGuiCol_Text), safe_label, id_pos);
                }
            }

            return pressed;
        }
    } // namespace Detail

    inline IMGUI_API void SetDefaultRadioButtonScale(float scale) {
        if (!(scale == scale)) {
            scale = 0.85f;
        }
        if (scale < 0.50f) scale = 0.50f;
        if (scale > 1.25f) scale = 1.25f;
        Detail::GetDefaultRadioButtonScaleStorage() = scale;
    }

    inline IMGUI_API float GetDefaultRadioButtonScale() {
        return Detail::GetDefaultRadioButtonScaleStorage();
    }
} // namespace ImGui
#endif // IMGEE_PROPORTIONAL_RADIO_BUTTON_DEFINED

#ifndef IMGEE_STRIP_WHEEL_NAV_BRIDGE_DEFINED
#define IMGEE_STRIP_WHEEL_NAV_BRIDGE_DEFINED
namespace ImGui {
namespace Detail {
    struct StripPopupWheelNavState {
        ImGuiContext* context           = nullptr;
        int           frame_count       = -1;
        bool          active            = false;
        int           target_index      = -1;
        int           current_item_idx  = 0;
        int           total_enabled     = 0;
        bool          activate_enter    = false;
        bool          wheel_stepped     = false;
        bool          consumed_activate = false;
    };

    inline StripPopupWheelNavState& GetStripPopupWheelNavState() {
        static StripPopupWheelNavState s_Nav;
        return s_Nav;
    }

    inline bool IsStripPopupWheelNavActive() {
        const StripPopupWheelNavState& nav = GetStripPopupWheelNavState();
        return nav.active &&
               nav.context == ImGui::GetCurrentContext() &&
               nav.frame_count == ImGui::GetFrameCount();
    }
} // namespace Detail
} // namespace ImGui
#endif // IMGEE_STRIP_WHEEL_NAV_BRIDGE_DEFINED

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

    // -------------------------------------------------------------------------
    // 1. Core Item Cursor Chaser (AttachItemCursor)
    // -------------------------------------------------------------------------
    // Call immediately after drawing any interactive element (Item) to attach
    // a hover cursor (defaults to ImGuiMouseCursor_Hand when no cursor is passed).
    inline IMGUI_API void AttachItemCursor(ImGuiMouseCursor cursor = ImGuiMouseCursor_Hand)
    {
        if (IsItemHovered()) {
            ImGui::Detail::SetActiveMouseCursor(cursor);
        }
    }

    inline IMGUI_API void ShowLinkCursorOnHover()
    {
        AttachItemCursor(ImGuiMouseCursor_Hand);
    }

    // -------------------------------------------------------------------------
    // 2. Buttons with Hand Cursor (and Auto-Toggle Tooltip Support)
    // -------------------------------------------------------------------------
    // If called inside `if (ImGui::ButtonLink(...))`, clicking runs the `if` body
    // and dismisses any open TimedTooltip. If called as a standalone statement
    // `ImGui::ButtonLink(...);` followed by `ImGui::TimedTooltip::TextMD(...)`,
    // clicking automatically toggles the tooltip ON and OFF!

    inline IMGUI_API LinkClickResult ButtonLink(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f))
    {
        bool result = Button(label, size);
        AttachItemCursor();
        Detail::RegisterItemTooltipToggle(true);
        return LinkClickResult(result);
    }

    inline IMGUI_API LinkClickResult ButtonLink(const std::string& label, const ImVec2& size = ImVec2(0.0f, 0.0f))
    {
        return ButtonLink(label.c_str(), size);
    }

    inline IMGUI_API LinkClickResult SmallButtonLink(const char* label)
    {
        bool result = SmallButton(label);
        AttachItemCursor();
        Detail::RegisterItemTooltipToggle(true);
        return LinkClickResult(result);
    }

    inline IMGUI_API LinkClickResult SmallButtonLink(const std::string& label)
    {
        return SmallButtonLink(label.c_str());
    }

    // -------------------------------------------------------------------------
    // 3. Clickable Text Links
    // -------------------------------------------------------------------------
    // Renders text with the hand cursor (ImGuiMouseCursor_Hand) on hover and
    // returns true if clicked (or automatically toggles a trailing TimedTooltip
    // on click when the return value is not tested in an `if (...)` block).
    // Preserves the current ambient text color unless an explicit 'col_override'
    // is supplied.
    //
    // Note: Dear ImGui v1.91+ added `bool ImGui::TextLink(const char*)` to imgui.h,
    // which draws in ImGuiCol_TextLink (baby blue) with an underline and uses
    // ButtonBehavior. To ensure 1-argument string literals (`ImGui::TextLink("...")`)
    // resolve to Contrib's ambient-color, click-to-toggle TextLink instead of
    // Dear ImGui's hyperlink, `TextLink` is redirected to `TextLinkContrib` below
    // (with Dear ImGui's native hyperlink preserved as `ImGui::NativeTextLink`).

    // Forward declaration for NativeTextLink fallback
    inline IMGUI_API LinkClickResult TextLinkContrib(const char* label, const ImVec4* col_override);

    inline IMGUI_API bool NativeTextLink(const char* label)
    {
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM >= 19090
        return ::ImGui::TextLink(label);
#else
        return (bool)TextLinkContrib(label, nullptr);
#endif
    }

    inline IMGUI_API LinkClickResult TextLinkUnformatted(const char* text, const char* text_end = nullptr)
    {
        TextUnformatted(text, text_end);
        AttachItemCursor();
        bool clicked = IsItemClicked();
        Detail::RegisterItemTooltipToggle(true);
        return LinkClickResult(clicked);
    }

    inline IMGUI_API LinkClickResult TextLinkContrib(const char* label, const ImVec4* col_override = nullptr)
    {
        if (col_override) {
            PushStyleColor(ImGuiCol_Text, *col_override);
        }
        TextUnformatted(label);
        if (col_override) {
            PopStyleColor();
        }

        AttachItemCursor();
        bool clicked = IsItemClicked();
        Detail::RegisterItemTooltipToggle(true);
        return LinkClickResult(clicked);
    }

    inline IMGUI_API LinkClickResult TextLinkContrib(const char* label, ImU32 col_override)
    {
        ImVec4 col = ColorConvertU32ToFloat4(col_override);
        return TextLinkContrib(label, &col);
    }

    inline IMGUI_API LinkClickResult TextLinkContrib(const std::string& label, const ImVec4* col_override = nullptr)
    {
        return TextLinkContrib(label.c_str(), col_override);
    }

    inline IMGUI_API LinkClickResult TextLinkContrib(const std::string& label, ImU32 col_override)
    {
        ImVec4 col = ColorConvertU32ToFloat4(col_override);
        return TextLinkContrib(label.c_str(), &col);
    }

    inline IMGUI_API LinkClickResult TextLink(const char* label, const ImVec4* col_override)
    {
        return TextLinkContrib(label, col_override);
    }

    inline IMGUI_API LinkClickResult TextLink(const char* label, ImU32 col_override)
    {
        return TextLinkContrib(label, col_override);
    }

    inline IMGUI_API LinkClickResult TextLink(const std::string& label, const ImVec4* col_override = nullptr)
    {
        return TextLinkContrib(label.c_str(), col_override);
    }

    inline IMGUI_API LinkClickResult TextLink(const std::string& label, ImU32 col_override)
    {
        return TextLinkContrib(label, col_override);
    }

#if !defined(CONTRIB_DISABLE_LINK_MACROS) && !defined(CONTRIB_NO_LINK_MACROS) && !defined(IMGUI_DISABLE_LINK_MACROS)
#ifndef TextLink
#define TextLink TextLinkContrib
#endif
#endif

    // -------------------------------------------------------------------------
    // 4. Input & Selection Controls with Hand Cursor
    // -------------------------------------------------------------------------

    inline IMGUI_API bool CheckboxLink(const char* label, bool* v)
    {
        bool result = Detail::ProportionalCheckbox(label, v);
        AttachItemCursor();
        return result;
    }

    inline IMGUI_API bool RadioButtonLink(const char* label, bool active)
    {
        const bool result = Detail::ProportionalRadioButton(label, active);
        AttachItemCursor();
        return result;
    }

    inline IMGUI_API bool RadioButtonLink(const char* label, int* v, int v_button)
    {
        const bool pressed = Detail::ProportionalRadioButton(label, (v != nullptr) && (*v == v_button));
        if (pressed && v != nullptr) {
            *v = v_button;
        }
        AttachItemCursor();
        return pressed;
    }

    inline IMGUI_API bool SelectableLink(const char* label,
                                         bool selected = false,
                                         ImGuiSelectableFlags flags = 0,
                                         const ImVec2& size = ImVec2(0.0f, 0.0f))
    {
        bool result = Selectable(label, selected, flags, size);
        AttachItemCursor();
        return result;
    }

    inline IMGUI_API bool SelectableLink(const char* label,
                                         bool* p_selected,
                                         ImGuiSelectableFlags flags = 0,
                                         const ImVec2& size = ImVec2(0.0f, 0.0f))
    {
        bool result = Selectable(label, p_selected, flags, size);
        AttachItemCursor();
        return result;
    }

#define IMGEE_TAB_ITEM_LINK_DEFINED 1

    /// Drop-in replacement for ImGui::BeginTabItem() that applies the Hand cursor
    /// on hover (honoring GetDynamicCursorsEnabled()) for Zero-Inert Cursor Law parity.
    inline IMGUI_API bool BeginTabItemLink(const char* label,
                                           bool* p_open = nullptr,
                                           ImGuiTabItemFlags flags = 0)
    {
        bool open = BeginTabItem(label, p_open, flags);
        AttachItemCursor();
        return open;
    }

    inline IMGUI_API bool BeginTabItemLink(const std::string& label,
                                           bool* p_open = nullptr,
                                           ImGuiTabItemFlags flags = 0)
    {
        return BeginTabItemLink(label.c_str(), p_open, flags);
    }

    inline IMGUI_API bool NativeMenuItem(const char* label,
                                         const char* shortcut = nullptr,
                                         bool selected = false,
                                         bool enabled = true)
    {
        return ::ImGui::MenuItem(label, shortcut, selected, enabled);
    }

    inline IMGUI_API bool NativeMenuItem(const char* label,
                                         const char* shortcut,
                                         bool* p_selected,
                                         bool enabled = true)
    {
        return ::ImGui::MenuItem(label, shortcut, p_selected, enabled);
    }

    inline IMGUI_API bool MenuItemContrib(const char* label,
                                          const char* shortcut = nullptr,
                                          bool selected = false,
                                          bool enabled = true)
    {
        bool result = NativeMenuItem(label, shortcut, selected, enabled);
        Detail::RegisterMenuItemSelection(selected, result, false);
        return result;
    }

    inline IMGUI_API bool MenuItemContrib(const char* label,
                                          const char* shortcut,
                                          bool* p_selected,
                                          bool enabled = true)
    {
        bool result = NativeMenuItem(label, shortcut, p_selected, enabled);
        Detail::RegisterMenuItemSelection(p_selected ? *p_selected : false, result, false);
        return result;
    }

    namespace Detail {
        inline void RenderStripWheelHighlightForLastItem(bool wheel_stepped)
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (dl) {
                const ImVec2 r_min = ImGui::GetItemRectMin();
                const ImVec2 r_max = ImGui::GetItemRectMax();
                const ImGuiStyle& style = ImGui::GetStyle();
                ImVec4 fill = style.Colors[ImGuiCol_HeaderHovered];
                fill.w = (fill.w > 0.0f) ? (fill.w * 0.42f) : 0.35f;
                ImVec4 accent = style.Colors[ImGuiCol_HeaderActive];
                accent.w = 0.95f;
                const float rounding = style.FrameRounding > 0.0f ? style.FrameRounding : 2.0f;
                dl->AddRectFilled(r_min, r_max, ImGui::ColorConvertFloat4ToU32(fill), rounding);
                dl->AddRectFilled(r_min, ImVec2(r_min.x + 2.5f, r_max.y), ImGui::ColorConvertFloat4ToU32(accent), 1.0f);
                dl->AddRect(r_min, r_max, ImGui::ColorConvertFloat4ToU32(accent), rounding);
            }
            ImGui::SetItemDefaultFocus();
            if (wheel_stepped) {
                ImGui::SetScrollHereY();
            }
        }
    } // namespace Detail

    inline IMGUI_API LinkClickResult MenuItemLink(const char* label,
                                                  const char* shortcut = nullptr,
                                                  bool selected = false,
                                                  bool enabled = true)
    {
        bool wheel_nav_active  = false;
        bool is_wheel_target   = false;
        bool wheel_stepped     = false;
        bool wheel_enter_fired = false;
        if (Detail::IsStripPopupWheelNavActive()) {
            Detail::StripPopupWheelNavState& nav = Detail::GetStripPopupWheelNavState();
            wheel_nav_active = (nav.target_index >= 0);
            wheel_stepped    = nav.wheel_stepped;
            if (enabled) {
                const int my_idx = nav.current_item_idx++;
                nav.total_enabled = nav.current_item_idx;
                if (nav.target_index >= 0 && my_idx == nav.target_index) {
                    is_wheel_target = true;
                    if (nav.activate_enter && !nav.consumed_activate) {
                        wheel_enter_fired     = true;
                        nav.consumed_activate = true;
                    }
                }
            }
        }

        bool result = NativeMenuItem(label, shortcut, selected, enabled);
        if (enabled) {
            AttachItemCursor();
        }
        if (is_wheel_target) {
            Detail::RenderStripWheelHighlightForLastItem(wheel_stepped);
        }
        if (wheel_enter_fired) {
            result = true;
            ImGui::CloseCurrentPopup();
        }
        Detail::RegisterMenuItemSelection(wheel_nav_active ? is_wheel_target : selected, result, true);
        return LinkClickResult(result);
    }

    inline IMGUI_API LinkClickResult MenuItemLink(const char* label,
                                                  const char* shortcut,
                                                  bool* p_selected,
                                                  bool enabled = true)
    {
        bool wheel_nav_active  = false;
        bool is_wheel_target   = false;
        bool wheel_stepped     = false;
        bool wheel_enter_fired = false;
        if (Detail::IsStripPopupWheelNavActive()) {
            Detail::StripPopupWheelNavState& nav = Detail::GetStripPopupWheelNavState();
            wheel_nav_active = (nav.target_index >= 0);
            wheel_stepped    = nav.wheel_stepped;
            if (enabled) {
                const int my_idx = nav.current_item_idx++;
                nav.total_enabled = nav.current_item_idx;
                if (nav.target_index >= 0 && my_idx == nav.target_index) {
                    is_wheel_target = true;
                    if (nav.activate_enter && !nav.consumed_activate) {
                        wheel_enter_fired     = true;
                        nav.consumed_activate = true;
                    }
                }
            }
        }

        bool result = NativeMenuItem(label, shortcut, p_selected, enabled);
        if (enabled) {
            AttachItemCursor();
        }
        if (is_wheel_target) {
            Detail::RenderStripWheelHighlightForLastItem(wheel_stepped);
        }
        if (wheel_enter_fired) {
            if (p_selected) {
                *p_selected = !(*p_selected);
            }
            result = true;
            ImGui::CloseCurrentPopup();
        }
        Detail::RegisterMenuItemSelection(wheel_nav_active ? is_wheel_target : (p_selected ? *p_selected : false), result, true);
        return LinkClickResult(result);
    }

#if !defined(CONTRIB_DISABLE_LINK_MACROS) && !defined(CONTRIB_NO_LINK_MACROS) && !defined(IMGUI_DISABLE_LINK_MACROS)
#ifndef MenuItem
#define MenuItem MenuItemContrib
#endif
#endif

#if defined(_WIN32)
    namespace ClickableLinksDetail {
        inline bool Win32ShellOpen(const char* target_cstr)
        {
            if (!target_cstr || target_cstr[0] == '\0') return false;
            typedef HINSTANCE (WINAPI *ShellExecuteA_t)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
            static ShellExecuteA_t s_ShellExecuteA = []() -> ShellExecuteA_t {
                HMODULE hShell32 = LoadLibraryA("shell32.dll");
                if (!hShell32) return nullptr;
                return reinterpret_cast<ShellExecuteA_t>(
                    reinterpret_cast<void*>(GetProcAddress(hShell32, "ShellExecuteA")));
            }();
            if (!s_ShellExecuteA) return false;
            HINSTANCE res = s_ShellExecuteA(NULL, "open", target_cstr, NULL, NULL, 1 /* SW_SHOWNORMAL */);
            return (reinterpret_cast<INT_PTR>(res) > 32);
        }
    }
#endif

    /**
     * @brief Cross-platform helper to open a web URL, local file, or document in
     * the operating system's default viewer or browser.
     *
     * Handles:
     * - Web URLs ("https://...", "http://...") -> default system browser
     * - Standard file URIs ("file://path/to/doc.pdf", "file:///...") -> default registered viewer
     * - Local prefix ("local:path/to/doc.pdf") -> default registered viewer
     * - Relative paths ("Resources/plugins/.../manual.pdf") -> resolved relative to current working directory
     *
     * @param url_or_path Null-terminated string containing URL, file URI, or relative path.
     * @return true if successfully dispatched to the OS, false on empty or invalid input.
     */
    inline IMGUI_API bool OpenURL(const char* url_or_path)
    {
        if (!url_or_path || url_or_path[0] == '\0') {
            return false;
        }

        std::string target = url_or_path;

        // Strip "local:" or "file://" scheme prefixes if present
        if (target.rfind("local:", 0) == 0) {
            target = target.substr(6);
        } else if (target.rfind("file://", 0) == 0) {
            target = target.substr(7);
#if !defined(_WIN32)
            // On Unix/Mac, "file:///path" has a 3rd slash denoting the root '/'
            if (target.size() >= 2 && target[0] == '/' && target[1] == '/') {
                target = target.substr(1);
            }
#endif
        }

        if (target.empty()) {
            return false;
        }

        // Web URLs: dispatch straight to default browser
        if (target.rfind("http://", 0) == 0 || target.rfind("https://", 0) == 0) {
#if defined(_WIN32)
            return ClickableLinksDetail::Win32ShellOpen(target.c_str());
#elif defined(__APPLE__)
            std::string cmd = "open \"" + target + "\" &";
            return (system(cmd.c_str()) == 0);
#else
            std::string cmd = "xdg-open \"" + target + "\" &";
            return (system(cmd.c_str()) == 0);
#endif
        }

        // Local files / documents
        std::string resolved = target;

#if defined(_WIN32)
        return ClickableLinksDetail::Win32ShellOpen(resolved.c_str());
#elif defined(__APPLE__)
        std::string cmd = "open \"" + resolved + "\" &";
        return (system(cmd.c_str()) == 0);
#else
        std::string cmd = "xdg-open \"" + resolved + "\" &";
        return (system(cmd.c_str()) == 0);
#endif
    }

    inline IMGUI_API bool OpenURL(const std::string& url_or_path)
    {
        return OpenURL(url_or_path.c_str());
    }

    inline IMGUI_API bool OpenDocument(const char* path)
    {
        return OpenURL(path);
    }

    inline IMGUI_API bool OpenDocument(const std::string& path)
    {
        return OpenURL(path.c_str());
    }

    // -------------------------------------------------------------------------
    // 6. External Hyperlinks with Procedural Vector Breakout Icon
    // -------------------------------------------------------------------------
    // Renders an external hyperlink in ImGuiCol_TextLink with an inline procedural
    // breakout icon (↗) requiring zero font-glyph or texture dependencies.
    // If 'url' is provided, clicking the link or the breakout icon automatically
    // launches the destination in the default browser. Returns true on click.

    inline IMGUI_API bool ExternalTextLink(const char* label, const char* url = nullptr)
    {
        bool clicked = NativeTextLink(label);
        SameLine(0.0f, GetStyle().ItemInnerSpacing.x * 0.5f);

        float font_size = GetFontSize();
        float icon_sz = std::round(font_size * 0.75f);
        ImVec2 pos = GetCursorScreenPos();
        float offset_y = std::round((font_size - icon_sz) * 0.5f);

        ImU32 col = GetColorU32(ImGuiCol_Text);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19100)
        if (GetStyle().Colors[ImGuiCol_TextLink].w > 0.0f) {
            col = GetColorU32(ImGuiCol_TextLink);
        }
#else
        col = GetColorU32(ImVec4(0.45f, 0.75f, 1.00f, 1.00f));
#endif

        Dummy(ImVec2(icon_sz, font_size));
        if (IsItemHovered()) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }
        if (IsItemClicked()) {
            clicked = true;
        }
#if defined(CONTRIB_ICONS_AVAILABLE)
        DrawVectorIcon(GetWindowDrawList(), ImVec2(pos.x, pos.y + offset_y), icon_sz, col, "external-link");
#else
        (void)pos;
        (void)offset_y;
        (void)col;
#endif

        if (clicked && url && *url) {
            OpenURL(url);
        }
        return clicked;
    }

    inline IMGUI_API bool ExternalTextLink(const std::string& label, const char* url = nullptr)
    {
        return ExternalTextLink(label.c_str(), url);
    }

    inline IMGUI_API bool ExternalTextLink(const std::string& label, const std::string& url)
    {
        return ExternalTextLink(label.c_str(), url.c_str());
    }

    inline IMGUI_API bool ExternalTextLink(const char* label, const std::string& url)
    {
        return ExternalTextLink(label, url.c_str());
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_CLICKABLE_LINKS_READY 1

#endif // IMGUI_EXTRA_CLICKABLE_LINK_H

// Order-independent ClickableLinks <-> Markdown link-callback bridge:
#if defined(IMGUI_CLICKABLE_LINKS_READY) && defined(IMGUI_MARKDOWN_READY) && !defined(IMGUI_MARKDOWN_AUTO_LINK_BRIDGED)
#define IMGUI_MARKDOWN_AUTO_LINK_BRIDGED
namespace ImGui {
namespace Detail {
    inline void AutoMarkdownLinkHandler(MarkdownLinkCallbackData data) {
        if (!data.isImage && data.link && data.linkLength > 0) {
            std::string url(data.link, (size_t)data.linkLength);
            OpenURL(url.c_str());
        }
    }

    struct MarkdownAutoLinkInit {
        MarkdownAutoLinkInit() {
            if (!GetDefaultMarkdownLinkCallback()) {
                SetDefaultMarkdownLinkCallback(AutoMarkdownLinkHandler);
            }
        }
    };
    static MarkdownAutoLinkInit s_MarkdownAutoLinkInit;
}
} // namespace ImGui
#endif

#endif // IMGUI_DISABLE_EXTRA_CLICKABLE_LINK
