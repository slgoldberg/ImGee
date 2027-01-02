// ============================================================================
// ImGui Contrib Widgets: Mouse-Wheel Controls (imgui_mouse_wheel_controls.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// Original Upstream SliderPercent Inspiration: Birger Hoppe (LiveTraffic)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Mouse-wheel enhanced sliders, drag boxes, discrete cyclers, and combos:
// 0. ImGui::GetMouseWheel / GetMouseWheelV / GetMouseWheelH / GetMouseWheelEither:
//    Core mouse-wheel query primitives with optional event consumption to
//    prevent background window scrolling.
// 1. ImGui::AdjustItemOnMouseWheel: Non-intrusive chaser attaching to any
//    preceding continuous range item (Slider*, Drag*, etc., float* or int*)
//    to handle vertical/horizontal scroll-wheel adjustments.
//    (Option C: shows <--> cursor strictly over the physical control track/box).
// 2. ImGui::CycleItemOnMouseWheel: Non-intrusive discrete index chaser
//    attaching to any preceding choice item (Button, Text, Combo, Selectable).
//    Clamps at boundaries by default so fast scrolls never wrap unexpectedly.
// 3. ImGui::ResetButton: Standalone DPI-scaled vector undo/reset button (↺).
// 4. ImGui::MouseWheelSlider / ImGui::PercentSlider / ImGui::MouseWheelDrag:
//    Turnkey sliders and drag boxes (overloaded for float* and int*) with
//    built-in mouse-wheel responsiveness.
// 5. ImGui::SliderWithReset / ImGui::PercentSliderWithReset / ImGui::DragWithReset
//    (also aliased as ResettableSlider / ResettablePercentSlider / ResettableDrag):
//    Composite controls featuring an abutting vector undo/reset button,
//    smart width reservation, built-in mouse-wheel, and dual-tooltip support.
// 6. ImGui::MouseWheelCombo & ImGui::ComboWithReset (aliased as ResettableCombo):
//    Dropdown combo boxes that allow hovering and spinning the mouse wheel
//    to cycle items both when closed AND when open (with Lens UI tooltip latch).
// 7. Mouse-Wheel Auto-Defeat on Scrollable Viewports:
//    Automatically suppresses wheel adjustments and custom resize cursors on
//    scrollable viewports (ScrollMax.y > 0) to give native window scrolling
//    priority. Supports runtime toggle via ImGui::SetMouseWheelAutoDefeat().
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_CONTRIB_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_EXTRA_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_EXTRA_WHEEL_SLIDER) && \
    !defined(IMGUI_DISABLE_EXTRA_MOUSE_WHEEL_SLIDER)
#ifndef IMGUI_MOUSE_WHEEL_CONTROLS_H
#define IMGUI_MOUSE_WHEEL_CONTROLS_H
#define IMGUI_EXTRA_WHEEL_SLIDER_H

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
  #endif
#else
  #if defined(__has_include)
    #if __has_include("imgui_internal.h")
      #include "imgui_internal.h"
    #endif
  #endif
#endif
#include <cmath>

#if !defined(IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER)
  #if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18400
    #define IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER() do { if (GImGui->CurrentWindow) GImGui->CurrentWindow->DC.LastItemStatusFlags &= ~ImGuiItemStatusFlags_HoveredRect; } while (0)
  #else
    #define IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER() do { GImGui->LastItemData.StatusFlags &= ~ImGuiItemStatusFlags_HoveredRect; } while (0)
  #endif
#endif

#if !defined(IMGUI_CONTRIB_SET_LAST_ITEM_ID)
  #if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18400
    #define IMGUI_CONTRIB_SET_LAST_ITEM_ID(item_id) do { if (GImGui && GImGui->CurrentWindow) GImGui->CurrentWindow->DC.LastItemId = (item_id); } while (0)
  #else
    #define IMGUI_CONTRIB_SET_LAST_ITEM_ID(item_id) do { if (GImGui) GImGui->LastItemData.ID = (item_id); } while (0)
  #endif
#endif

#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 18200)
#ifndef ImDrawFlags_RoundCornersAll
  #ifdef ImDrawCornerFlags_All
    #define ImDrawFlags_RoundCornersAll   ImDrawCornerFlags_All
    #define ImDrawFlags_RoundCornersLeft  (ImDrawCornerFlags_TopLeft | ImDrawCornerFlags_BotLeft)
    #define ImDrawFlags_RoundCornersRight (ImDrawCornerFlags_TopRight | ImDrawCornerFlags_BotRight)
    #define ImDrawFlags_RoundCornersNone  (0)
    typedef ImDrawCornerFlags ImDrawFlags;
  #else
    #define ImDrawFlags_RoundCornersAll   (0xF)
    #define ImDrawFlags_RoundCornersLeft  (1 | 4)
    #define ImDrawFlags_RoundCornersRight (2 | 8)
    #define ImDrawFlags_RoundCornersNone  (0)
    typedef int ImDrawFlags;
  #endif
#endif
#endif

#if !defined(IMGUI_VERSION_NUM) || (IMGUI_VERSION_NUM < 18000)
  #ifndef ImGuiSliderFlags
    typedef int ImGuiSliderFlags;
  #endif
#endif
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <unordered_map>

// Combo chevron arrow direction styles (global or per-call):
enum ImGuiComboArrowStyle {
    ImGuiComboArrowStyle_DownWhenClosed  = 0, // Default (Option A): ▼ when closed -> ▲ when open (or ▼ if opened upward)
    ImGuiComboArrowStyle_Standard        = 0, // Alias for DownWhenClosed
    ImGuiComboArrowStyle_RightWhenClosed = 1, // Option B (ABC style): ▶ when closed -> ▼ (or ▲ if opened upward) when open
    ImGuiComboArrowStyle_UpWhenClosed    = 2, // ▲ when closed -> ▼ (or ▲ if opened upward) when open
    ImGuiComboArrowStyle_StaticDown      = 3  // Vanilla ImGui: always ▼
};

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

namespace ImGui {
    using ComboArrowStyle = ImGuiComboArrowStyle;
    constexpr ImGuiComboArrowStyle ComboArrowStyle_DownWhenClosed  = ImGuiComboArrowStyle_DownWhenClosed;
    constexpr ImGuiComboArrowStyle ComboArrowStyle_Standard        = ImGuiComboArrowStyle_Standard;
    constexpr ImGuiComboArrowStyle ComboArrowStyle_RightWhenClosed = ImGuiComboArrowStyle_RightWhenClosed;
    constexpr ImGuiComboArrowStyle ComboArrowStyle_UpWhenClosed    = ImGuiComboArrowStyle_UpWhenClosed;
    constexpr ImGuiComboArrowStyle ComboArrowStyle_StaticDown      = ImGuiComboArrowStyle_StaticDown;
} // namespace ImGui

#if !defined(IMGUI_CONTRIB_DEFAULT_COMBO_ARROW_STYLE)
#if defined(IMGUI_EXTRA_WHEEL_COMBO_ARROW_STYLE)
#define IMGUI_CONTRIB_DEFAULT_COMBO_ARROW_STYLE IMGUI_EXTRA_WHEEL_COMBO_ARROW_STYLE
#else
#define IMGUI_CONTRIB_DEFAULT_COMBO_ARROW_STYLE ImGuiComboArrowStyle_DownWhenClosed
#endif
#endif

#if !defined(IMGEE_DISABLE_RESET_UNDO) && !defined(IMGUI_CONTRIB_DISABLE_RESET_UNDO) && !defined(CONTRIB_DISABLE_RESET_UNDO)
#define IMGUI_CONTRIB_DEFAULT_RESET_UNDO_ENABLED true
#else
#define IMGUI_CONTRIB_DEFAULT_RESET_UNDO_ENABLED false
#endif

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

#if !defined(IMGUI_TOOLTIP_EXT_H) && \
    !defined(IMGEE_DISABLE_EXTENSIONS) && \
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
    !defined(IMGWINDOW_DISABLE_CONTRIB_TIMED_TOOLTIP) && \
    defined(__has_include)
    #if __has_include("../extensions/TimedTooltip/imgui_tooltip_ext.h")
        #include "../extensions/TimedTooltip/imgui_tooltip_ext.h"
    #elif __has_include("imgui_tooltip_ext.h")
        #include "imgui_tooltip_ext.h"
    #endif
#endif

#if !defined(IMGUI_MARKDOWN_EXT_H) && \
    !defined(IMGEE_DISABLE_EXTENSIONS) && \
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
    !defined(IMGWINDOW_DISABLE_CONTRIB_MARKDOWN) && \
    defined(__has_include)
    #if __has_include("../extensions/Markdown/imgui_markdown_ext.h")
        #include "../extensions/Markdown/imgui_markdown_ext.h"
    #elif __has_include("imgui_markdown_ext.h")
        #include "imgui_markdown_ext.h"
    #endif
#endif

// ============================================================================
// Automatic Mouse-Wheel Defeat on Vertically Scrollable Viewports
// ----------------------------------------------------------------------------
// In windows or child panels with active vertical scrolling (ScrollMax.y > 0),
// spinning the mouse wheel to scroll through content can inadvertently adjust
// controls if the cursor passes over a wheel-enabled widget. To prevent this,
// discrete widgets automatically refuse wheel inputs and suppress custom cursors
// when the viewport is scrollable, giving Dear ImGui's window scrolling priority.
// Opt-out compile-time: #define IMGEE_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT
// Opt-out runtime:      ImGui::SetMouseWheelAutoDefeat(false);
// ============================================================================
#ifndef IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED
#define IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED

#ifndef IMGUI_CONTRIB_INTERNAL_INCLUDED
  #if defined(__has_include)
    #if __has_include("imgui_internal.h")
      #include "imgui_internal.h"
      #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
    #endif
  #endif
#endif
#if !defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) && (defined(IMGUI_WINDOW_HARD_MIN_SIZE) || defined(IMGUI_INTERNAL_H))
  #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif


namespace ImGui {
namespace Contrib {
    inline bool& GetMouseWheelAutoDefeatEnabled() {
        static bool s_Enabled = true;
        return s_Enabled;
    }

    inline bool IsCurrentWindowScrollableY() {
#if defined(IMGEE_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT) || \
    defined(CONTRIB_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT) || \
    defined(IMGUI_CONTRIB_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT) || \
    defined(IMGUI_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT)
        return false;
#else
        if (!GetMouseWheelAutoDefeatEnabled()) {
            return false;
        }
#if defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) || defined(IMGUI_INTERNAL_H)
        ImGuiContext* g = ImGui::GetCurrentContext();
        if (g && g->CurrentWindow) {
            for (ImGuiWindow* w = g->CurrentWindow; w != nullptr; w = w->ParentWindow) {
                if (w->ScrollMax.y > 0.0f && !(w->Flags & ImGuiWindowFlags_NoScrollWithMouse))
                    return true;
                if (!(w->Flags & ImGuiWindowFlags_ChildWindow))
                    break;
            }
            return false;
        }
#endif
        return ImGui::GetScrollMaxY() > 0.0f;
#endif
    }
} // namespace Contrib

    inline void SetMouseWheelAutoDefeat(bool enable = true) {
        Contrib::GetMouseWheelAutoDefeatEnabled() = enable;
    }
    inline bool GetMouseWheelAutoDefeat() {
        return Contrib::GetMouseWheelAutoDefeatEnabled();
    }
} // namespace ImGui
#endif // IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED

#ifndef IMGEE_MOUSE_WHEEL_INHIBITED_DEFINED
#define IMGEE_MOUSE_WHEEL_INHIBITED_DEFINED
namespace ImGui {
    /** Returns true if mouse-wheel adjustment on ImGee controls is currently inhibited
     *  because the active window (or an enclosing child region) is vertically scrollable
     *  and mouse-wheel auto-defeat is enabled. */
    inline bool IsMouseWheelInhibited() {
        return Contrib::IsCurrentWindowScrollableY();
    }

    /** Convenience inverse of IsMouseWheelInhibited(): returns true when mouse-wheel
     *  stepping is currently active on ImGee controls in the current window/child. */
    inline bool IsMouseWheelControlActive() {
        return !Contrib::IsCurrentWindowScrollableY();
    }
} // namespace ImGui
#endif // IMGEE_MOUSE_WHEEL_INHIBITED_DEFINED

#ifndef IMGEE_WHEEL_GESTURE_LOCK_DEFINED
#define IMGEE_WHEEL_GESTURE_LOCK_DEFINED
#include <unordered_map>
namespace ImGui {
    namespace Detail {
        struct WheelGestureLockState {
            ImGuiID owner_id        = 0;
            double  last_wheel_time = -10.0;
        };

        inline std::unordered_map<ImGuiContext*, WheelGestureLockState>& GetWheelGestureLockMap() {
            static std::unordered_map<ImGuiContext*, WheelGestureLockState> s_Map;
            return s_Map;
        }

        inline float& GetWheelGestureLockCooldownStorage() {
            static float s_CooldownSec = 0.45f;
            return s_CooldownSec;
        }

        // Consumes vertical or horizontal mouse wheel for 'widget_id' under a per-context
        // scroll-gesture ownership lock. Callers must check IsCurrentWindowScrollableY()
        // BEFORE calling this helper so scrollable parent windows are never intercepted.
        // Passing cooldown_sec < 0.0f uses the configured global cooldown (default 0.45s);
        // an effective cooldown <= 0.0f disables locking cleanly.
        inline float ConsumeLockedMouseWheel(ImGuiID widget_id, float cooldown_sec = -1.0f, bool consume = true) {
            ImGuiContext* ctx = ImGui::GetCurrentContext();
            ImGuiIO& io = ImGui::GetIO();
            const float eff_cooldown = (cooldown_sec >= 0.0f) ? cooldown_sec : GetWheelGestureLockCooldownStorage();

            const float wheel_v = io.MouseWheel;
            const float wheel_h = io.MouseWheelH;
            const float wheel   = (wheel_v != 0.0f) ? wheel_v : wheel_h;

            if (!ctx || eff_cooldown <= 0.0f) {
                if (consume && wheel != 0.0f) {
                    if (wheel_v != 0.0f) io.MouseWheel = 0.0f;
                    if (wheel_h != 0.0f) io.MouseWheelH = 0.0f;
                }
                return wheel;
            }

            WheelGestureLockState& st = GetWheelGestureLockMap()[ctx];
            const double now = ImGui::GetTime();

            if (st.owner_id != 0) {
                const bool clicked_since_lock =
                    ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2) ||
                    (io.MouseClickedTime[0] > st.last_wheel_time) ||
                    (io.MouseClickedTime[1] > st.last_wheel_time) ||
                    (io.MouseClickedTime[2] > st.last_wheel_time);
                if (clicked_since_lock || now < st.last_wheel_time || (now - st.last_wheel_time) >= static_cast<double>(eff_cooldown)) {
                    st.owner_id = 0;
                }
            }

            if (wheel == 0.0f) {
                return 0.0f;
            }

            if (widget_id == 0) {
                const ImVec2 mn = ImGui::GetItemRectMin();
                const unsigned int ux = static_cast<unsigned int>(static_cast<int>(mn.x));
                const unsigned int uy = static_cast<unsigned int>(static_cast<int>(mn.y));
                const ImGuiID fallback = static_cast<ImGuiID>((ux * 73856093u) ^ (uy * 19349663u) ^ 0x51A7u);
                widget_id = (fallback != 0) ? fallback : static_cast<ImGuiID>(0x51A7u);
            }

            if (st.owner_id == 0 || st.owner_id == widget_id) {
                st.owner_id        = widget_id;
                st.last_wheel_time = now;
                if (consume) {
                    if (wheel_v != 0.0f) io.MouseWheel = 0.0f;
                    if (wheel_h != 0.0f) io.MouseWheelH = 0.0f;
                }
                return wheel;
            }

            // Another widget owns this unbroken scroll gesture: refresh last_wheel_time so a
            // continuous hold stays sealed on Widget B, and consume io.MouseWheel to prevent
            // leaking into parent containers.
            st.last_wheel_time = now;
            if (wheel_v != 0.0f) io.MouseWheel = 0.0f;
            if (wheel_h != 0.0f) io.MouseWheelH = 0.0f;
            return 0.0f;
        }
    } // namespace Detail

    inline void ClearWheelGestureLock() {
        if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
            Detail::WheelGestureLockState& st = Detail::GetWheelGestureLockMap()[ctx];
            st.owner_id        = 0;
            st.last_wheel_time = -10.0;
        }
    }

    inline void SetWheelGestureLockCooldown(float cooldown_sec) {
        Detail::GetWheelGestureLockCooldownStorage() = (cooldown_sec > 0.0f) ? cooldown_sec : 0.0f;
    }

    inline float GetWheelGestureLockCooldown() {
        return Detail::GetWheelGestureLockCooldownStorage();
    }
} // namespace ImGui
#endif // IMGEE_WHEEL_GESTURE_LOCK_DEFINED

#ifndef IMGEE_WHEEL_WIDGET_HOVER_TRACKING_DEFINED
#define IMGEE_WHEEL_WIDGET_HOVER_TRACKING_DEFINED 1
#include <unordered_map>
namespace ImGui {
    namespace Detail {
        inline std::unordered_map<ImGuiContext*, int>& GetWheelWidgetHoverFrameMap() {
            static std::unordered_map<ImGuiContext*, int> s_Map;
            return s_Map;
        }

        inline void MarkWheelWidgetHovered() {
            if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
                GetWheelWidgetHoverFrameMap()[ctx] = ImGui::GetFrameCount();
            }
        }

        inline bool IsWheelWidgetHoveredThisFrame() {
            ImGuiContext* ctx = ImGui::GetCurrentContext();
            if (!ctx) return false;
            const auto& m = GetWheelWidgetHoverFrameMap();
            const auto it = m.find(ctx);
            return (it != m.end()) && (it->second == ImGui::GetFrameCount());
        }
    } // namespace Detail
} // namespace ImGui
#endif // IMGEE_WHEEL_WIDGET_HOVER_TRACKING_DEFINED

#ifndef IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED
#define IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED
#include <unordered_map>
namespace ImGui {
    typedef float (*DiscreteWheelIntervalFn)();

    namespace Detail {
        struct DiscreteWheelRatchetState {
            ImGuiID last_id        = 0;
            int     last_dir       = 0;
            double  last_step_time = -10.0;
        };

        inline std::unordered_map<ImGuiContext*, DiscreteWheelRatchetState>& GetDiscreteWheelRatchetMap() {
            static std::unordered_map<ImGuiContext*, DiscreteWheelRatchetState> s_Map;
            return s_Map;
        }

        inline DiscreteWheelIntervalFn& GetDiscreteWheelMinIntervalCallbackStorage() {
            static DiscreteWheelIntervalFn s_Fn = nullptr;
            return s_Fn;
        }

        // < 0.0f (default) = auto-query host callback (falling back to 0.0f when unregistered);
        //   0.0f           = explicitly disabled;
        // > 0.0f           = explicit override in seconds.
        inline float& GetDiscreteWheelMinIntervalStorage() {
            static float s_MinIntervalSec = -1.0f;
            return s_MinIntervalSec;
        }
    } // namespace Detail

    inline void SetDiscreteWheelMinIntervalCallback(DiscreteWheelIntervalFn fn) {
        Detail::GetDiscreteWheelMinIntervalCallbackStorage() = fn;
    }

    inline DiscreteWheelIntervalFn GetDiscreteWheelMinIntervalCallback() {
        return Detail::GetDiscreteWheelMinIntervalCallbackStorage();
    }

    inline void SetDiscreteWheelMinInterval(float seconds) {
        Detail::GetDiscreteWheelMinIntervalStorage() = seconds;
    }

    inline float GetDiscreteWheelMinInterval() {
        return Detail::GetDiscreteWheelMinIntervalStorage();
    }

    inline float GetEffectiveDiscreteWheelMinInterval() {
        const float configured = Detail::GetDiscreteWheelMinIntervalStorage();
        if (configured >= 0.0f) {
            return configured;
        }
        const DiscreteWheelIntervalFn fn = Detail::GetDiscreteWheelMinIntervalCallbackStorage();
        if (fn != nullptr) {
            const float cb = fn();
            return (cb > 0.0f) ? cb : 0.0f;
        }
        return 0.0f;
    }

    inline void ClearDiscreteWheelRatchet() {
        if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
            Detail::DiscreteWheelRatchetState& st = Detail::GetDiscreteWheelRatchetMap()[ctx];
            st.last_id        = 0;
            st.last_dir       = 0;
            st.last_step_time = -10.0;
        }
    }

    namespace Detail {
        // Applies the per-context discrete picker wheel ratchet AFTER ConsumeLockedMouseWheel
        // has already validated ownership and consumed io.MouseWheel. Allows the first flick,
        // a different widget, or an immediate direction reversal at 0ms; suppresses rapid
        // same-direction repeat ticks inside the configured minimum interval.
        inline float ApplyDiscreteWheelRatchet(ImGuiID widget_id, float clicks) {
            if (clicks == 0.0f) {
                return 0.0f;
            }
            const float min_interval = ImGui::GetEffectiveDiscreteWheelMinInterval();
            ImGuiContext* ctx = ImGui::GetCurrentContext();
            if (!ctx || min_interval <= 0.0f) {
                return clicks;
            }

            if (widget_id == 0) {
                const ImVec2 mn = ImGui::GetItemRectMin();
                const unsigned int ux = static_cast<unsigned int>(static_cast<int>(mn.x));
                const unsigned int uy = static_cast<unsigned int>(static_cast<int>(mn.y));
                const ImGuiID fallback = static_cast<ImGuiID>((ux * 73856093u) ^ (uy * 19349663u) ^ 0x51A7u);
                widget_id = (fallback != 0) ? fallback : static_cast<ImGuiID>(0x51A7u);
            }

            const int dir = (clicks < 0.0f) ? -1 : 1;
            const double now = ImGui::GetTime();
            DiscreteWheelRatchetState& st = GetDiscreteWheelRatchetMap()[ctx];

            if (st.last_id == widget_id && st.last_dir == dir &&
                now >= st.last_step_time &&
                (now - st.last_step_time) < static_cast<double>(min_interval)) {
                return 0.0f;
            }

            st.last_id        = widget_id;
            st.last_dir       = dir;
            st.last_step_time = now;
            return clicks;
        }
    } // namespace Detail
} // namespace ImGui
#endif // IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED

namespace ImGui {

    // Internal implementation helpers so composite sliders/drags/combos always
    // compile regardless of which public functions are opted out or where
    // this header is included.
    namespace WheelSliderDetail {

        using Contrib::IsCurrentWindowScrollableY;

#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18000
        inline bool CallSliderFloat(const char* label, float* v, float v_min, float v_max, const char* format, ImGuiSliderFlags) {
            return SliderFloat(label, v, v_min, v_max, format);
        }
        inline bool CallSliderInt(const char* label, int* v, int v_min, int v_max, const char* format, ImGuiSliderFlags) {
            return SliderInt(label, v, v_min, v_max, format);
        }
        inline bool CallDragFloat(const char* label, float* v, float v_speed, float v_min, float v_max, const char* format, ImGuiSliderFlags) {
            return DragFloat(label, v, v_speed, v_min, v_max, format);
        }
        inline bool CallDragInt(const char* label, int* v, float v_speed, int v_min, int v_max, const char* format, ImGuiSliderFlags) {
            return DragInt(label, v, v_speed, v_min, v_max, format);
        }
#else
        inline bool CallSliderFloat(const char* label, float* v, float v_min, float v_max, const char* format, ImGuiSliderFlags flags) {
            return SliderFloat(label, v, v_min, v_max, format, flags);
        }
        inline bool CallSliderInt(const char* label, int* v, int v_min, int v_max, const char* format, ImGuiSliderFlags flags) {
            return SliderInt(label, v, v_min, v_max, format, flags);
        }
        inline bool CallDragFloat(const char* label, float* v, float v_speed, float v_min, float v_max, const char* format, ImGuiSliderFlags flags) {
            return DragFloat(label, v, v_speed, v_min, v_max, format, flags);
        }
        inline bool CallDragInt(const char* label, int* v, float v_speed, int v_min, int v_max, const char* format, ImGuiSliderFlags flags) {
            return DragInt(label, v, v_speed, v_min, v_max, format, flags);
        }
#endif

        template<typename T>
        inline T Clamp(T v, T lo, T hi) {
            return (v < lo) ? lo : (v > hi) ? hi : v;
        }

        inline const char* FindTextDisplayEnd(const char* text, const char* text_end = nullptr) {
            const char* text_display_end = text;
            if (!text_end)
                text_end = (const char*)-1;
            while (text_display_end < text_end && *text_display_end != '\0' && (text_display_end[0] != '#' || text_display_end[1] != '#'))
                text_display_end++;
            return text_display_end;
        }

        inline float GetMouseWheel(bool consume = false)
        {
            if (IsCurrentWindowScrollableY()) return 0.0f;
            ImGuiIO& io = GetIO();
            float result = io.MouseWheel;
            if (consume && result != 0.0f) {
                io.MouseWheel = 0.0f;
            }
            return result;
        }

        inline float GetMouseWheelV(bool consume = false)
        {
            return GetMouseWheel(consume);
        }

        inline float GetMouseWheelH(bool consume = false)
        {
            ImGuiIO& io = GetIO();
            float result = io.MouseWheelH;
            if (consume && result != 0.0f) {
                io.MouseWheelH = 0.0f;
            }
            return result;
        }

        inline float GetMouseWheelEither(bool consume = false)
        {
            if (IsCurrentWindowScrollableY()) return 0.0f;
            float v = GetMouseWheel(consume);
            float h = GetMouseWheelH(consume);
            return (v != 0.0f) ? v : h;
        }

        inline float GetMouseWheelAny(bool consume = false)
        {
            return GetMouseWheelEither(consume);
        }

        inline float WheelStepModifier(const ImGuiIO& io)
        {
            float speed_mult = 1.0f;
            if (io.KeyShift || io.KeyAlt) speed_mult = 0.25f;   // Shift / Opt = fine adjustment
            if (io.KeyCtrl || io.KeySuper) speed_mult = 4.0f;   // Ctrl / Cmd  = coarse adjustment
            return speed_mult;
        }

        inline bool HasClampZeroRangeFlag(ImGuiSliderFlags flags)
        {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
            return (flags & ImGuiSliderFlags_ClampZeroRange) != 0;
#else
            (void)flags;
            return false;
#endif
        }

        template <typename T>
        inline T ApplyOptionalRangeClamp(T candidate, T minVal, T maxVal, bool clamp_zero_range = false)
        {
            const bool is_zero_range = (minVal == static_cast<T>(0) && maxVal == static_cast<T>(0));
            if (is_zero_range && !clamp_zero_range) {
                return candidate; // Unbounded drag (matches ImGui::DragBehaviorT)
            }
            const T lower = (std::min)(minVal, maxVal);
            const T upper = (std::max)(minVal, maxVal);
            return (lower < upper) ? Clamp(candidate, lower, upper) : lower;
        }

        inline bool AdjustFloat(float* valRef,
                                float minVal = 0.0f,
                                float maxVal = 1.0f,
                                float scale = 0.0f,
                                bool setCustomCursor = true,
                                bool allow_passive_click_toggle = false,
                                float track_w_override = 0.0f,
                                bool clamp_zero_range = false)
        {
            if (!valRef || !IsItemHovered())
                return false;

            ImGuiIO& io = GetIO();
            ImVec2 item_min = GetItemRectMin();
            ImVec2 item_max = GetItemRectMax();
            float item_w = item_max.x - item_min.x;
            float track_w = (track_w_override > 0.0f) ? track_w_override : CalcItemWidth();
            if (track_w <= 0.0f || track_w > item_w) {
                track_w = item_w;
            }
            if (io.MousePos.x < item_min.x || io.MousePos.x > item_min.x + track_w) {
                if (io.MousePos.x > item_min.x + track_w && io.MousePos.x <= item_max.x &&
                    io.MousePos.y >= item_min.y && io.MousePos.y <= item_max.y) {
                    if (setCustomCursor) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    Detail::RegisterItemTooltipToggle(true);
                }
                return false;
            }

            if (allow_passive_click_toggle && !IsItemEdited()) {
                Detail::RegisterItemTooltipToggle(true);
            }

            if (IsCurrentWindowScrollableY()) {
                if (setCustomCursor) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
                return false;
            }

            ImGui::Detail::MarkWheelWidgetHovered();
            float clicks = ImGui::Detail::ConsumeLockedMouseWheel(GetItemID());

            bool isHandled = false;
            if (clicks != 0.0f) {
#if defined(IMGUI_TOOLTIP_EXT_H)
                TimedTooltip::ClearActiveTooltip();
                TimedTooltip::MarkItemInteracted();
#endif
                float base_scale = scale;
                if (base_scale <= 0.0f) {
                    const float span = std::fabs(maxVal - minVal);
                    base_scale = (span > 0.0f) ? (span * 0.02f) : 0.01f;
                }
                float eff_scale = base_scale * WheelStepModifier(io);
                float prev = *valRef;
                float next = *valRef + eff_scale * clicks;
                *valRef = ApplyOptionalRangeClamp(next, minVal, maxVal, clamp_zero_range);
                if (*valRef != prev) {
                    isHandled = true;
                }

                // Active wheel scrolling isolates hover from downstream chasers (e.g. TimedTooltip)
                IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
            }

            if (setCustomCursor) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
            }

            return isHandled;
        }

        inline bool AdjustInt(int* valRef,
                              int minVal = 0,
                              int maxVal = 100,
                              float scale = 1.0f,
                              bool setCustomCursor = true,
                              bool allow_passive_click_toggle = false,
                              float track_w_override = 0.0f,
                              bool clamp_zero_range = false)
        {
            if (!valRef || !IsItemHovered())
                return false;

            ImGuiIO& io = GetIO();
            ImVec2 item_min = GetItemRectMin();
            ImVec2 item_max = GetItemRectMax();
            float item_w = item_max.x - item_min.x;
            float track_w = (track_w_override > 0.0f) ? track_w_override : CalcItemWidth();
            if (track_w <= 0.0f || track_w > item_w) {
                track_w = item_w;
            }
            if (io.MousePos.x < item_min.x || io.MousePos.x > item_min.x + track_w) {
                if (io.MousePos.x > item_min.x + track_w && io.MousePos.x <= item_max.x &&
                    io.MousePos.y >= item_min.y && io.MousePos.y <= item_max.y) {
                    if (setCustomCursor) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                    }
                    Detail::RegisterItemTooltipToggle(true);
                }
                return false;
            }

            if (allow_passive_click_toggle && !IsItemEdited()) {
                Detail::RegisterItemTooltipToggle(true);
            }

            if (IsCurrentWindowScrollableY()) {
                if (setCustomCursor) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
                return false;
            }

            ImGui::Detail::MarkWheelWidgetHovered();
            float clicks = ImGui::Detail::ConsumeLockedMouseWheel(GetItemID());

            bool isHandled = false;
            if (clicks != 0.0f) {
#if defined(IMGUI_TOOLTIP_EXT_H)
                TimedTooltip::ClearActiveTooltip();
                TimedTooltip::MarkItemInteracted();
#endif
                float eff_scale = scale * WheelStepModifier(io);
                int delta = (int)std::round(eff_scale * clicks);
                if (delta == 0) delta = (clicks < 0.0f) ? -1 : 1;

                int prev = *valRef;
                int next = *valRef + delta;
                *valRef = ApplyOptionalRangeClamp(next, minVal, maxVal, clamp_zero_range);
                if (*valRef != prev) {
                    isHandled = true;
                }

                // Active wheel scrolling isolates hover from downstream chasers (e.g. TimedTooltip)
                IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
            }

            if (setCustomCursor) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
            }

            return isHandled;
        }

        inline bool CycleIndex(int* current_idx,
                               int min_idx,
                               int max_idx,
                               float clicks,
                               bool wrap = false,
                               bool natural_list_order = true)
        {
            if (!current_idx || max_idx <= min_idx || clicks == 0.0f)
                return false;

#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
#endif

            int dir = (clicks < 0.0f) ? (natural_list_order ? 1 : -1)
                                      : (natural_list_order ? -1 : 1);

            int prev = *current_idx;
            int count = (max_idx - min_idx) + 1;

            if (wrap) {
                int offset = (*current_idx - min_idx + dir) % count;
                if (offset < 0) offset += count;
                *current_idx = min_idx + offset;
            } else {
                *current_idx = Clamp(*current_idx + dir, min_idx, max_idx);
            }

            return (*current_idx != prev);
        }

        inline void AttachTooltipProxy(ImGuiID id, const char* text, bool is_hovered)
        {
            if (!text || text[0] == '\0') return;
#if defined(IMGUI_MARKDOWN_EXT_H) && defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::TextMDProxy(id, is_hovered, "%s", text);
#elif defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::TextProxy(id, is_hovered, "%s", text);
#else
            // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
            (void)id;
            (void)is_hovered;
#endif
        }

        inline void AttachTooltip(const char* text, bool is_hovered)
        {
            if (!text || text[0] == '\0') return;
#if defined(IMGUI_MARKDOWN_EXT_H) && defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::Detail::ScopedDefaultTooltip default_scope(true);
            (void)is_hovered;
            TimedTooltip::TextMD("%s", text);
#elif defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::Detail::ScopedDefaultTooltip default_scope(true);
            (void)is_hovered;
            TimedTooltip::Text("%s", text);
#else
            // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
            (void)is_hovered;
#endif
        }

        inline ImGuiComboArrowStyle& GetDefaultComboArrowStyleStorage()
        {
            static ImGuiComboArrowStyle s_Style = IMGUI_CONTRIB_DEFAULT_COMBO_ARROW_STYLE;
            return s_Style;
        }

        inline bool& GetResetButtonUndoEnabledStorage()
        {
            static bool s_Enabled = IMGUI_CONTRIB_DEFAULT_RESET_UNDO_ENABLED;
            return s_Enabled;
        }

        struct ResetUndoEntry {
            float last_float = 0.0f;
            int   last_int   = 0;
            bool  has_last   = false;
        };

        inline ResetUndoEntry& GetResetUndoEntry(ImGuiID id)
        {
            static std::unordered_map<ImGuiID, ResetUndoEntry> s_Map;
            return s_Map[id];
        }

        inline void DrawComboArrow(ImDrawList* draw_list, ImVec2 pos, ImU32 col, ImGuiDir dir, float font_size, float scale = 1.0f)
        {
            if (!draw_list) return;
            const float h = font_size;
            float r = h * 0.40f * scale;
            ImVec2 center(pos.x + h * 0.50f, pos.y + h * 0.50f * scale);

            ImVec2 a(0.0f, 0.0f), b(0.0f, 0.0f), c(0.0f, 0.0f);
            switch (dir) {
            case ImGuiDir_Up:
            case ImGuiDir_Down:
                if (dir == ImGuiDir_Up) r = -r;
                a = ImVec2(+0.000f * r, +0.750f * r);
                b = ImVec2(-0.866f * r, -0.750f * r);
                c = ImVec2(+0.866f * r, -0.750f * r);
                break;
            case ImGuiDir_Left:
            case ImGuiDir_Right:
                if (dir == ImGuiDir_Left) r = -r;
                a = ImVec2(+0.750f * r, +0.000f * r);
                b = ImVec2(-0.750f * r, +0.866f * r);
                c = ImVec2(-0.750f * r, -0.866f * r);
                break;
            default:
                return;
            }
            draw_list->AddTriangleFilled(ImVec2(center.x + a.x, center.y + a.y),
                                         ImVec2(center.x + b.x, center.y + b.y),
                                         ImVec2(center.x + c.x, center.y + c.y),
                                         col);
        }

    } // namespace WheelSliderDetail

#ifndef IMGEE_SCOPED_ABUTTING_FRAME_DEFINED
#define IMGEE_SCOPED_ABUTTING_FRAME_DEFINED 1
    /** Public RAII 2-channel frame guard for seamless abutting multi-part control strips
     *  (e.g. [Browse] + [InputText] + [Reset] or [Slider] + [Reset]).
     *
     *  Pushes transparent FrameBg* (or Button* when `is_button = true`) and FrameBorderSize = 0
     *  on Channel 1 while the inner stock widget draws, then paints a single native rounded/flat
     *  background + border on Channel 0 behind it using `round_corners` (e.g.
     *  ImDrawFlags_RoundCornersLeft, ImDrawFlags_RoundCornersRight, ImDrawFlags_RoundCornersNone).
     *  Eliminates translucent alpha double-blending and curved internal seam artifacts at any
     *  FrameRounding. If Finish() is not called manually, ~ScopedAbuttingFrame() auto-finishes
     *  using IsItemActive() / IsItemHovered() / GetItemRectMin()..Max(). */
    struct ScopedAbuttingFrame {
        ImDrawList*        dl                = nullptr;
        ImDrawListSplitter splitter;
        bool               active            = false;
        bool               is_button_style   = false;
        ImDrawFlags        corner_flags      = ImDrawFlags_RoundCornersLeft;
        float              saved_rounding    = 0.0f;
        float              saved_border_size = 0.0f;
        ImU32              saved_bg          = 0;
        ImU32              saved_bg_hov      = 0;
        ImU32              saved_bg_act      = 0;
        ImU32              saved_border_col  = 0;

        explicit ScopedAbuttingFrame(ImDrawFlags round_corners = ImDrawFlags_RoundCornersLeft,
                                     bool is_button = false)
            : is_button_style(is_button)
            , corner_flags(round_corners) {
            const ImGuiStyle& style = GetStyle();
            if (style.FrameRounding > 0.5f) {
                dl = GetWindowDrawList();
                if (dl) {
                    saved_rounding    = style.FrameRounding;
                    saved_border_size = style.FrameBorderSize;
                    saved_border_col  = GetColorU32(ImGuiCol_Border);
                    if (is_button_style) {
                        saved_bg     = GetColorU32(ImGuiCol_Button);
                        saved_bg_hov = GetColorU32(ImGuiCol_ButtonHovered);
                        saved_bg_act = GetColorU32(ImGuiCol_ButtonActive);
                        PushStyleColor(ImGuiCol_Button,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                        PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                        PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                    } else {
                        saved_bg     = GetColorU32(ImGuiCol_FrameBg);
                        saved_bg_hov = GetColorU32(ImGuiCol_FrameBgHovered);
                        saved_bg_act = GetColorU32(ImGuiCol_FrameBgActive);
                        PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                        PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                        PushStyleColor(ImGuiCol_FrameBgActive,  ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                    }
                    PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);

                    splitter.Split(dl, 2);
                    splitter.SetCurrentChannel(dl, 1);
                    active = true;
                }
            }
        }

        void Finish(bool is_active, bool is_hovered) {
            if (!active || !dl) return;
            PopStyleVar(1);
            PopStyleColor(3);

            const ImVec2 r_min = GetItemRectMin();
            const ImVec2 r_max = GetItemRectMax();
            if ((r_max.x - r_min.x) > 2.0f && (r_max.y - r_min.y) > 2.0f) {
                const bool use_act = is_button_style ? (is_active && is_hovered) : is_active;
                const ImU32 bg_col = use_act ? saved_bg_act
                                             : (is_hovered ? saved_bg_hov : saved_bg);
                const bool flat_all = (corner_flags == ImDrawFlags_RoundCornersNone);
                const float eff_rounding = flat_all ? 0.0f : saved_rounding;
                splitter.SetCurrentChannel(dl, 0);
                dl->AddRectFilled(r_min, r_max, bg_col, eff_rounding, corner_flags);
                if (saved_border_size > 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
                    dl->AddRect(r_min, r_max, saved_border_col, eff_rounding, saved_border_size, corner_flags);
#else
                    dl->AddRect(r_min, r_max, saved_border_col, eff_rounding, corner_flags, saved_border_size);
#endif
                }
            }
            splitter.Merge(dl);
            active = false;
        }

        ~ScopedAbuttingFrame() {
            if (active && dl) {
                Finish(IsItemActive(), IsItemHovered());
            }
        }
    };
#endif // IMGEE_SCOPED_ABUTTING_FRAME_DEFINED

    namespace WheelSliderDetail {

        // Internal convenience adapter used by *WithReset sliders/drags:
        struct AbuttingRightCornerGuard : public ImGui::ScopedAbuttingFrame {
            explicit AbuttingRightCornerGuard(const ImGuiStyle& /*style*/)
                : ImGui::ScopedAbuttingFrame(ImDrawFlags_RoundCornersLeft, false) {}
        };

        inline bool ComboWithWheelEx(const char* label,
                                     int* current_item,
                                     const char* const items[],
                                     int items_count,
                                     int popup_max_height_in_items = -1,
                                     bool wrap = false,
                                     bool natural_list_order = true,
                                     const char* const item_tooltips[] = nullptr,
                                     ImGuiMouseCursor hover_cursor = ImGuiMouseCursor_ResizeNS,
                                     ImGuiMouseCursor popup_cursor = ImGuiMouseCursor_ResizeNS,
                                     bool* out_popup_open = nullptr,
                                     bool* out_is_scrolling = nullptr,
                                     bool abutting_right = false)
        {
            if (out_popup_open) *out_popup_open = false;
            if (out_is_scrolling) *out_is_scrolling = false;
            if (!current_item || !items || items_count <= 0)
                return false;

            ImGuiIO& io = GetIO();
            ImGuiID combo_id = GetID(label);

            // Track whether the open popup is currently in "wheel-selection tooltip latch" mode:
            // When the user spins the wheel while the dropdown menu is open, per-item tooltips
            // target the newly selected item (*current_item) instead of whichever row the
            // stationary mouse cursor happens to be resting over, until the mouse is deliberately moved.
            static ImGuiID s_WheelLatchComboID = 0;
            static ImVec2  s_WheelLatchMousePos = ImVec2(-1.0f, -1.0f);

            // Capture the physical combo box frame rect [ Preview | ▼ ] (excluding right-side label)
            // and split it into the Preview Text zone [box_min.x .. value_x2] and the
            // Chevron Arrow Button zone [value_x2 .. box_max.x]:
            ImDrawList* parent_draw_list = GetWindowDrawList();
            ImFont* parent_font = GetFont();
            const float parent_font_size = GetFontSize();
            const ImGuiStyle& style = GetStyle();
            const float  saved_rounding    = style.FrameRounding;
            const float  saved_border_size = style.FrameBorderSize;
            const ImVec2 parent_frame_pad  = style.FramePadding;
            const ImU32  saved_frame_bg    = GetColorU32(ImGuiCol_FrameBg);
            const ImU32  saved_frame_hov   = GetColorU32(ImGuiCol_FrameBgHovered);
            const ImU32  saved_btn_col     = GetColorU32(ImGuiCol_Button);
            const ImU32  saved_btn_hov     = GetColorU32(ImGuiCol_ButtonHovered);
            const ImU32  saved_border_col  = GetColorU32(ImGuiCol_Border);
            const ImU32  saved_text_col    = GetColorU32(ImGuiCol_Text);

            ImVec2 box_min = GetCursorScreenPos();
            float box_w = CalcItemWidth();
            float box_h = GetFrameHeight();
            ImVec2 box_max(box_min.x + box_w, box_min.y + box_h);
            float arrow_size = box_h;
            float value_x2 = (std::max)(box_min.x, box_max.x - arrow_size);
            const bool item_visible = IsRectVisible(box_min, box_max);

            const char* preview_value = (*current_item >= 0 && *current_item < items_count && items[*current_item])
                                        ? items[*current_item]
                                        : "";

            if (popup_max_height_in_items != -1) {
                float max_h = (GetTextLineHeightWithSpacing() * popup_max_height_in_items) +
                              (style.WindowPadding.y * 2.0f);
                SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, max_h));
            }

            // Render BeginCombo with transparent frame + NoArrowButton on Channel 1 so stock
            // ImGui handles item layout, hit-testing, NavCursor, right-side label, and popup
            // opening, while Channel 0 paints a single native RoundCornersLeft preview box,
            // clean chevron button (flat right when abutting ResetButton), preview text,
            // rotating chevron arrow, and single outer border (zero double-blend / ghost arc).
            ImDrawListSplitter combo_splitter;
            const bool use_splitter = (parent_draw_list != nullptr && box_w > 0.0f && box_h > 0.0f);
            if (use_splitter) {
                combo_splitter.Split(parent_draw_list, 2);
                combo_splitter.SetCurrentChannel(parent_draw_list, 1);
            }
            PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
            bool changed = false;
            bool popup_open = BeginCombo(label, "", ImGuiComboFlags_NoArrowButton);
            PopStyleVar(1);
            PopStyleColor(2);
            if (out_popup_open) *out_popup_open = popup_open;

            bool in_box_y = (io.MousePos.y >= box_min.y && io.MousePos.y <= box_max.y);
            bool preview_hovered_rect = in_box_y && (io.MousePos.x >= box_min.x && io.MousePos.x < value_x2);
            bool arrow_hovered_rect   = in_box_y && (io.MousePos.x >= value_x2  && io.MousePos.x <= box_max.x);
            bool combo_item_hovered   = popup_open ? (preview_hovered_rect || arrow_hovered_rect)
                                                   : IsItemHovered();
            bool preview_hovered      = combo_item_hovered && preview_hovered_rect;
            bool arrow_hovered        = combo_item_hovered && arrow_hovered_rect;

            // Determine chevron arrow direction based on configured ImGuiComboArrowStyle and open/closed state:
            bool opens_up = popup_open && (GetWindowPos().y < box_min.y);
            ImGuiComboArrowStyle arrow_style = GetDefaultComboArrowStyleStorage();
            ImGuiDir arrow_dir = ImGuiDir_Down;
            switch (arrow_style) {
            case ImGuiComboArrowStyle_DownWhenClosed:
                arrow_dir = popup_open ? (opens_up ? ImGuiDir_Down : ImGuiDir_Up) : ImGuiDir_Down;
                break;
            case ImGuiComboArrowStyle_RightWhenClosed:
                arrow_dir = popup_open ? (opens_up ? ImGuiDir_Up : ImGuiDir_Down) : ImGuiDir_Right;
                break;
            case ImGuiComboArrowStyle_UpWhenClosed:
                arrow_dir = popup_open ? (opens_up ? ImGuiDir_Up : ImGuiDir_Down) : ImGuiDir_Up;
                break;
            case ImGuiComboArrowStyle_StaticDown:
            default:
                arrow_dir = ImGuiDir_Down;
                break;
            }

            // Paint the combo box chrome cleanly on Channel 0 of parent_draw_list:
            //  1) Preview zone [box_min .. (value_x2, box_max.y)] keeps native RoundCornersLeft,
            //  2) Chevron button [value_x2 .. box_max] lights up strictly on chevron hover or open,
            //     and squares its right corners when abutting_right is true (matching ResetButton),
            //  3) Preview text + rotating chevron arrow + single outer border (no ghost arc).
            if (use_splitter) {
                if (popup_open || item_visible) {
                    combo_splitter.SetCurrentChannel(parent_draw_list, 0);
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18200
                    const ImDrawCornerFlags left_flags   = ImDrawCornerFlags_Left;
                    const ImDrawCornerFlags round_flags  = abutting_right
                        ? ((box_w <= arrow_size) ? ImDrawCornerFlags_Left : 0)
                        : ((box_w <= arrow_size) ? ImDrawCornerFlags_All : ImDrawCornerFlags_Right);
                    const ImDrawCornerFlags border_flags = abutting_right ? ImDrawCornerFlags_Left : ImDrawCornerFlags_All;
#else
                    const ImDrawFlags left_flags   = ImDrawFlags_RoundCornersLeft;
                    const ImDrawFlags round_flags  = abutting_right
                        ? ((box_w <= arrow_size) ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersNone)
                        : ((box_w <= arrow_size) ? ImDrawFlags_RoundCornersAll : ImDrawFlags_RoundCornersRight);
                    const ImDrawFlags border_flags = abutting_right ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersAll;
#endif
                    const ImU32 preview_col = combo_item_hovered ? saved_frame_hov : saved_frame_bg;
                    if (value_x2 > box_min.x) {
                        parent_draw_list->AddRectFilled(box_min, ImVec2(value_x2, box_max.y),
                                                        preview_col, saved_rounding, left_flags);
                    }

                    const ImU32 btn_col = (popup_open || arrow_hovered) ? saved_btn_hov : saved_btn_col;
                    const float btn_rounding = (abutting_right && box_w > arrow_size) ? 0.0f : saved_rounding;
                    parent_draw_list->AddRectFilled(ImVec2(value_x2, box_min.y), box_max,
                                                    btn_col, btn_rounding, round_flags);

                    if (preview_value[0] != '\0' && value_x2 > box_min.x + parent_frame_pad.x) {
                        const ImVec4 text_clip(box_min.x, box_min.y, value_x2, box_max.y);
                        parent_draw_list->AddText(parent_font, parent_font_size,
                                                  ImVec2(box_min.x + parent_frame_pad.x, box_min.y + parent_frame_pad.y),
                                                  saved_text_col, preview_value, nullptr, 0.0f, &text_clip);
                    }

                    if (value_x2 + arrow_size - parent_frame_pad.x <= box_max.x) {
                        DrawComboArrow(parent_draw_list,
                                       ImVec2(value_x2 + parent_frame_pad.y, box_min.y + parent_frame_pad.y),
                                       saved_text_col, arrow_dir, parent_font_size, 1.0f);
                    }

                    if (saved_border_size > 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
                        parent_draw_list->AddRect(box_min, box_max, saved_border_col,
                                                  saved_rounding, saved_border_size, border_flags);
#else
                        parent_draw_list->AddRect(box_min, box_max, saved_border_col,
                                                  saved_rounding, border_flags, saved_border_size);
#endif
                    }
                }
                combo_splitter.Merge(parent_draw_list);
            }

            if (popup_open) {
                // Break the wheel-selection tooltip latch only when the mouse moves deliberately (> 6 px),
                // ignoring tiny 1-2 px physical mouse jiggles while spinning a notched scroll wheel:
                if (s_WheelLatchComboID == combo_id) {
                    if (std::abs(io.MousePos.x - s_WheelLatchMousePos.x) > 6.0f ||
                        std::abs(io.MousePos.y - s_WheelLatchMousePos.y) > 6.0f) {
                        s_WheelLatchComboID = 0;
#if defined(IMGUI_TOOLTIP_EXT_H)
                        TimedTooltip::ClearActiveTooltip();
#endif
                    }
                }

                // Dropdown menu is OPEN:
                //  - Hovering over the chevron button [▼] shows the Hand cursor and ignores mouse-wheel.
                //  - Hovering over the preview text box or inside the open popup list shows the scroll
                //    cursor and cycles items on mouse-wheel.
                bool popup_hovered = IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem |
                                                     ImGuiHoveredFlags_ChildWindows);

                bool wheel_stepped = false;
                if (arrow_hovered && !popup_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                } else if (popup_hovered || preview_hovered) {
                    if (popup_hovered && popup_cursor != ImGuiMouseCursor_None) {
                        ImGui::Detail::SetActiveMouseCursor(popup_cursor);
                    } else if (preview_hovered && hover_cursor != ImGuiMouseCursor_None) {
                        ImGui::Detail::SetActiveMouseCursor(hover_cursor);
                    }
                    const bool combo_scrollable = IsCurrentWindowScrollableY();
                    if (!combo_scrollable) {
                        ImGui::Detail::MarkWheelWidgetHovered();
                    }
                    float raw_clicks = combo_scrollable ? 0.0f : ImGui::Detail::ConsumeLockedMouseWheel(combo_id);
                    float clicks = ImGui::Detail::ApplyDiscreteWheelRatchet(combo_id, raw_clicks);
                    if (raw_clicks != 0.0f && out_is_scrolling) *out_is_scrolling = true;
                    if (clicks != 0.0f) {
                        s_WheelLatchComboID = combo_id;
                        s_WheelLatchMousePos = io.MousePos;
#if defined(IMGUI_TOOLTIP_EXT_H)
                        TimedTooltip::ClearActiveTooltip();
#endif
                        if (CycleIndex(current_item, 0, items_count - 1, clicks, wrap, natural_list_order)) {
                            changed = true;
                            wheel_stepped = true;
                        }
                    }
                }

                for (int i = 0; i < items_count; i++) {
                    const char* item_text = items[i] ? items[i] : "*Unknown item*";
                    PushID(i);
                    const bool item_selected = (i == *current_item);
                    if (Selectable(item_text, item_selected)) {
                        s_WheelLatchComboID = 0;
                        if (*current_item != i) {
                            changed = true;
                            *current_item = i;
                        }
                    }
                    bool item_hovered = IsItemHovered();
                    if (item_hovered && popup_cursor != ImGuiMouseCursor_None) {
                        ImGui::Detail::SetActiveMouseCursor(popup_cursor);
                    }
                    if (item_tooltips && item_tooltips[i] && item_tooltips[i][0] != '\0') {
                        bool tooltip_target = (s_WheelLatchComboID == combo_id || ((preview_hovered || arrow_hovered) && !popup_hovered))
                                              ? ((i == *current_item) && !wheel_stepped)
                                              : item_hovered;
                        AttachTooltipProxy(GetItemID(), item_tooltips[i], tooltip_target);
                    }
                    if (item_selected) {
                        SetItemDefaultFocus();
                        if (wheel_stepped) {
                            SetScrollHereY();
                        }
                    }
                    PopID();
                }

                EndCombo();
            } else {
                if (s_WheelLatchComboID == combo_id) {
                    s_WheelLatchComboID = 0;
                }
                // Dropdown menu is CLOSED:
                //  - Hovering over the chevron button [▼] shows the Hand cursor (signaling it is a
                //    clickable dropdown button) and does NOT cycle on mouse-wheel.
                //  - Hovering over the preview text box [box_min.x .. value_x2] shows hover_cursor
                //    (ResizeNS / ResizeEW) and cycles items on mouse-wheel.
                //  - Hovering over the passive right-hand label text (box_max.x .. item_max.x]
                //    shows the Hand cursor and registers click-to-toggle for a trailing TimedTooltip.
                if (arrow_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                } else if (preview_hovered) {
                    if (!IsCurrentWindowScrollableY()) {
                        ImGui::Detail::MarkWheelWidgetHovered();
                        if (hover_cursor != ImGuiMouseCursor_None) {
                            ImGui::Detail::SetActiveMouseCursor(hover_cursor);
                        }
                        float raw_clicks = ImGui::Detail::ConsumeLockedMouseWheel(combo_id);
                        float clicks = ImGui::Detail::ApplyDiscreteWheelRatchet(combo_id, raw_clicks);
                        if (raw_clicks != 0.0f && out_is_scrolling) *out_is_scrolling = true;
                        if (clicks != 0.0f) {
                            if (CycleIndex(current_item, 0, items_count - 1, clicks, wrap, natural_list_order)) {
                                changed = true;
                            }
                        }
                    }
                } else if (combo_item_hovered) {
                    ImVec2 item_min = GetItemRectMin();
                    ImVec2 item_max = GetItemRectMax();
                    if (io.MousePos.x > box_max.x && io.MousePos.x <= item_max.x &&
                        io.MousePos.y >= item_min.y && io.MousePos.y <= item_max.y) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        Detail::RegisterItemTooltipToggle(true);
                    }
                }
            }

            return changed;
        }

    } // namespace WheelSliderDetail

    // -------------------------------------------------------------------------
    // 0. Core Mouse-Wheel Primitives
    // -------------------------------------------------------------------------
    // Returns mouse-wheel clicks for the current frame. When 'consume' is true,
    // zeroes out GetIO().MouseWheel / MouseWheelH so parent scrollable windows
    // do not scroll while the user is adjusting a hovered widget.
#if !defined(IMGEE_DISABLE_GET_MOUSE_WHEEL) && \
    !defined(CONTRIB_DISABLE_GET_MOUSE_WHEEL) && \
    !defined(IMGUI_CONTRIB_DISABLE_GET_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CONTRIB_GET_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_GET_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_EXTRA_GET_MOUSE_WHEEL)
    inline IMGUI_API float GetMouseWheel(bool consume = false)
    {
        return WheelSliderDetail::GetMouseWheel(consume);
    }

    inline IMGUI_API float GetMouseWheelV(bool consume = false)
    {
        return WheelSliderDetail::GetMouseWheelV(consume);
    }

    inline IMGUI_API float GetMouseWheelH(bool consume = false)
    {
        return WheelSliderDetail::GetMouseWheelH(consume);
    }

    // Semantically equivalent to: (v = GetMouseWheel(consume)) != 0 ? v : GetMouseWheelH(consume)
    inline IMGUI_API float GetMouseWheelEither(bool consume = false)
    {
        return WheelSliderDetail::GetMouseWheelEither(consume);
    }

    inline IMGUI_API float GetMouseWheelAny(bool consume = false)
    {
        return WheelSliderDetail::GetMouseWheelEither(consume);
    }
#endif // !CONTRIB_DISABLE_GET_MOUSE_WHEEL

    // -------------------------------------------------------------------------
    // 1. AdjustItemOnMouseWheel Chaser (Continuous Scalar Ranges: Slider*, Drag*)
    // -------------------------------------------------------------------------
#if !defined(IMGEE_DISABLE_ADJUST_MOUSE_WHEEL) && \
    !defined(CONTRIB_DISABLE_ADJUST_MOUSE_WHEEL) && \
    !defined(CONTRIB_DISABLE_ADJUST_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_CONTRIB_DISABLE_ADJUST_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CONTRIB_ADJUST_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_ADJUST_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_EXTRA_ADJUST_MOUSE_WHEEL) && \
    !defined(IMGUI_CONTRIB_DISABLE_ADJUST_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CONTRIB_ADJUST_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_ADJUST_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_EXTRA_ADJUST_ITEM_ON_MOUSE_WHEEL)
    // Attaches to any preceding range item (SliderFloat, SliderInt, DragFloat,
    // DragInt, etc.) via IsItemHovered().
    // Inspects mouse-wheel delta (vertical or horizontal), applies scaled step
    // increments/decrements with boundary clamping (Shift = 0.25x fine,
    // Ctrl/Cmd [io.KeyCtrl || io.KeySuper] = 4.0x coarse), and consumes the wheel event.
    // Option C: Shows the East-West resize cursor (ImGuiMouseCursor_ResizeEW)
    // strictly when the mouse hovers over the physical control box (not label).
    //
    // Returns true if the referenced value was adjusted.
    inline IMGUI_API bool AdjustItemOnMouseWheel(float* valRef,
                                                 float minVal = 0.0f,
                                                 float maxVal = 1.0f,
                                                 float scale = 0.0f,
                                                 bool setCustomCursor = true)
    {
        return WheelSliderDetail::AdjustFloat(valRef, minVal, maxVal, scale, setCustomCursor, true);
    }

    inline IMGUI_API bool AdjustItemOnMouseWheel(int* valRef,
                                                 int minVal = 0,
                                                 int maxVal = 100,
                                                 float scale = 1.0f,
                                                 bool setCustomCursor = true)
    {
        return WheelSliderDetail::AdjustInt(valRef, minVal, maxVal, scale, setCustomCursor, true);
    }
#endif // !CONTRIB_DISABLE_ADJUST_MOUSE_WHEEL

#if !defined(IMGEE_DISABLE_CYCLE_MOUSE_WHEEL) && \
    !defined(CONTRIB_DISABLE_CYCLE_MOUSE_WHEEL) && \
    !defined(CONTRIB_DISABLE_CYCLE_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_CONTRIB_DISABLE_CYCLE_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CONTRIB_CYCLE_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CYCLE_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_EXTRA_CYCLE_MOUSE_WHEEL) && \
    !defined(IMGUI_CONTRIB_DISABLE_CYCLE_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CONTRIB_CYCLE_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_CYCLE_ITEM_ON_MOUSE_WHEEL) && \
    !defined(IMGUI_DISABLE_EXTRA_CYCLE_ITEM_ON_MOUSE_WHEEL)
    // -------------------------------------------------------------------------
    // 2. CycleItemOnMouseWheel Chaser (Discrete Choices / Menus / Combos)
    // -------------------------------------------------------------------------
    // Configurable default cursor when hovering over a CycleItemOnMouseWheel target.
    // Define IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR before including this header
    // (e.g. to ImGuiMouseCursor_ResizeEW or ImGuiMouseCursor_None) to override globally.
#ifndef IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR
#define IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR ImGuiMouseCursor_ResizeNS
#endif

    // Attaches to any preceding widget (Button, Text, Combo, Selectable) via
    // IsItemHovered(). Shows a directional scroll cursor (ResizeNS by default,
    // or pass ImGuiMouseCursor_ResizeEW / ImGuiMouseCursor_None) whenever the
    // widget is hovered and "hot" for mouse-wheel input.
    //
    // Steps 'current_idx' by 1 item per scroll gesture and clamps to
    // [min_idx, max_idx] (or [0, item_count - 1]) by default (wrap = false) so
    // fast scrolling stops cleanly at the ends without wrapping unexpectedly.
    //
    // By default (natural_list_order = true), scrolling down (negative wheel)
    // advances to the next item (+1) and scrolling up moves to the previous (-1),
    // matching vertical dropdown menu order. Pass natural_list_order = false to
    // reverse.
    inline IMGUI_API bool CycleItemOnMouseWheel(int* current_idx,
                                                int min_idx,
                                                int max_idx,
                                                bool wrap = false,
                                                bool natural_list_order = true,
                                                bool consume = true,
                                                ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR)
    {
        if (!current_idx || max_idx <= min_idx || !IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup))
            return false;
        if (WheelSliderDetail::IsCurrentWindowScrollableY())
            return false;

        ImGui::Detail::MarkWheelWidgetHovered();
        if (hover_cursor != ImGuiMouseCursor_None) {
            // When attached to a container group (GetItemID() == 0, e.g. after EndGroup() inside BeginPopup),
            // preserve any explicit cursor (such as ImGuiMouseCursor_Hand on an inner TextLink or MenuItemLink)
            // already set by a hovered child widget inside the group:
            if (GetItemID() != 0 || GetMouseCursor() == ImGuiMouseCursor_Arrow) {
                ImGui::Detail::SetActiveMouseCursor(hover_cursor);
            }
        }

        // Allow clicking a passive wheel-cycled button/widget to toggle its TimedTooltip ON/OFF
        // (unless the click was already consumed by an `if (ImGui::ButtonLink(...))` handler):
        Detail::RegisterItemTooltipToggle(true);

        const ImGuiID item_id = GetItemID();
        float raw_clicks = ImGui::Detail::ConsumeLockedMouseWheel(item_id, -1.0f, consume);
        float clicks = ImGui::Detail::ApplyDiscreteWheelRatchet(item_id, raw_clicks);
        bool cycled = WheelSliderDetail::CycleIndex(current_idx, min_idx, max_idx, clicks, wrap, natural_list_order);
        bool unlatched = Detail::KeepWheelLatchAlive(cycled || raw_clicks != 0.0f);
        if (cycled || raw_clicks != 0.0f || unlatched) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            if (cycled || raw_clicks != 0.0f) {
                TimedTooltip::MarkItemInteracted();
            }
#endif
            if (raw_clicks != 0.0f) {
                IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
            }
        }
        return cycled;
    }

    inline IMGUI_API bool CycleItemOnMouseWheel(int* current_idx,
                                                int item_count,
                                                bool wrap = false,
                                                bool natural_list_order = true,
                                                bool consume = true,
                                                ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR)
    {
        if (item_count <= 1) return false;
        return CycleItemOnMouseWheel(current_idx, 0, item_count - 1, wrap, natural_list_order, consume, hover_cursor);
    }

    // Boolean / Checkbox mouse-wheel chaser:
    // When attached to a Checkbox, 'only_over_box = true' (default) restricts
    // both the scroll cursor and mouse-wheel toggling strictly to the square
    // [✓] box on the left, while hovering over the text label to the right
    // shows ImGuiMouseCursor_Hand and ignores the wheel!
    // By default (wrap = false), scrolling up/right turns the checkbox ON (true)
    // and scrolling down/left turns it OFF (false), clamping cleanly at both ends.
    namespace WheelSliderDetail {
        inline bool CycleBoolOnMouseWheelImpl(bool* v,
                                              bool wrap,
                                              bool only_over_box,
                                              bool consume,
                                              ImGuiMouseCursor hover_cursor,
                                              const ImVec2* box_min_override = nullptr,
                                              const ImVec2* box_max_override = nullptr)
        {
            if (!v || !IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup))
                return false;
            if (IsCurrentWindowScrollableY()) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                return false;
            }

            if (only_over_box) {
                const float mx = GetIO().MousePos.x;
                if (box_min_override && box_max_override) {
                    const float hit_min_x = box_min_override->x - 2.0f;
                    const float hit_max_x = box_max_override->x + 2.0f;
                    if (mx < hit_min_x || mx > hit_max_x) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        return false;
                    }
                } else {
                    ImVec2 item_min = GetItemRectMin();
                    float box_max_x = item_min.x + GetFrameHeight();
                    if (mx > box_max_x) {
                        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                        return false;
                    }
                }
            }

            ImGui::Detail::MarkWheelWidgetHovered();

            if (hover_cursor != ImGuiMouseCursor_None) {
                if (GetItemID() != 0 || GetMouseCursor() == ImGuiMouseCursor_Arrow) {
                    ImGui::Detail::SetActiveMouseCursor(hover_cursor);
                }
            }

            Detail::RegisterItemTooltipToggle(true);

            const ImGuiID item_id = GetItemID();
            float raw_clicks = ImGui::Detail::ConsumeLockedMouseWheel(item_id, -1.0f, consume);
            float clicks = ImGui::Detail::ApplyDiscreteWheelRatchet(item_id, raw_clicks);
            bool changed = false;
            if (clicks != 0.0f) {
                if (wrap) {
                    int steps = (int)std::round(std::fabs(clicks));
                    if (steps < 1) steps = 1;
                    if (steps % 2 != 0) {
                        *v = !(*v);
                        changed = true;
                    }
                } else {
                    if (clicks > 0.0f && !(*v)) {
                        *v = true;
                        changed = true;
                    } else if (clicks < 0.0f && *v) {
                        *v = false;
                        changed = true;
                    }
                }
            }

            bool unlatched = Detail::KeepWheelLatchAlive(changed || raw_clicks != 0.0f);
            if (changed || raw_clicks != 0.0f || unlatched) {
#if defined(IMGUI_TOOLTIP_EXT_H)
                TimedTooltip::ClearActiveTooltip();
                if (changed || raw_clicks != 0.0f) {
                    TimedTooltip::MarkItemInteracted();
                }
#endif
                if (raw_clicks != 0.0f) {
                    IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
                }
            }
            return changed;
        }
    } // namespace WheelSliderDetail

    inline IMGUI_API bool CycleItemOnMouseWheel(bool* v,
                                                bool wrap = false,
                                                bool only_over_box = true,
                                                bool consume = true,
                                                ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR)
    {
        return WheelSliderDetail::CycleBoolOnMouseWheelImpl(v, wrap, only_over_box, consume, hover_cursor);
    }

    inline IMGUI_API bool CycleItemOnMouseWheel(bool* v,
                                                ImGuiMouseCursor_ hover_cursor,
                                                bool wrap = false,
                                                bool only_over_box = true,
                                                bool consume = true)
    {
        return CycleItemOnMouseWheel(v, wrap, only_over_box, consume, (ImGuiMouseCursor)hover_cursor);
    }

    inline IMGUI_API bool ToggleItemOnMouseWheel(bool* v,
                                                 bool wrap = false,
                                                 bool only_over_box = true,
                                                 bool consume = true,
                                                 ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR)
    {
        return CycleItemOnMouseWheel(v, wrap, only_over_box, consume, hover_cursor);
    }

    inline IMGUI_API bool ToggleItemOnMouseWheel(bool* v,
                                                 ImGuiMouseCursor_ hover_cursor,
                                                 bool wrap = false,
                                                 bool only_over_box = true,
                                                 bool consume = true)
    {
        return CycleItemOnMouseWheel(v, wrap, only_over_box, consume, (ImGuiMouseCursor)hover_cursor);
    }

    // Turnkey Mouse-Wheel Checkbox (toggles on wheel ONLY over the compact square [✓] box,
    // shows Hand cursor over the text label):
    inline IMGUI_API bool MouseWheelCheckbox(const char* label,
                                             bool* v,
                                             bool wrap = false,
                                             bool only_over_box = true,
                                             ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR)
    {
        ImVec2 box_min(0.0f, 0.0f), box_max(0.0f, 0.0f);
        bool changed = Detail::ProportionalCheckbox(label, v, &box_min, &box_max);
        if (WheelSliderDetail::CycleBoolOnMouseWheelImpl(v, wrap, only_over_box, true, hover_cursor, &box_min, &box_max)) {
            changed = true;
        }
        return changed;
    }

    inline IMGUI_API bool MouseWheelCheckbox(const char* label,
                                             bool* v,
                                             ImGuiMouseCursor_ hover_cursor,
                                             bool wrap = false,
                                             bool only_over_box = true)
    {
        return MouseWheelCheckbox(label, v, wrap, only_over_box, (ImGuiMouseCursor)hover_cursor);
    }
#endif // !CONTRIB_DISABLE_CYCLE_MOUSE_WHEEL

    // -------------------------------------------------------------------------
    // 3. Undo/Reset Button Helper (Custom Icon Strings or Vector Fallback)
    // -------------------------------------------------------------------------
    // Callers with FontAwesome (or custom icon fonts/text) can configure the
    // default reset button label (and optional restore/redo label) globally via:
    //   ImGui::SetDefaultResetButtonLabel(ICON_FA_UNDO, ICON_FA_REDO);
    // or at compile time before including this header via:
    //   #define IMGUI_CONTRIB_DEFAULT_RESET_LABEL      ICON_FA_UNDO
    //   #define IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT  ICON_FA_REDO // (or IMGUI_CONTRIB_DEFAULT_REDO_LABEL / IMGUI_CONTRIB_DEFAULT_RESTORE_LABEL)
    // or per-call via `reset_label` / `restore_label`.
    // When no label string is set (nullptr or ""), ResetButton automatically draws
    // a crisp, DPI-scaled counter-clockwise vector undo arrow (↺) for Reset, and
    // flips to a clockwise vector redo arrow (↻) when in Restore-Previous mode!

#ifndef IMGUI_CONTRIB_DEFAULT_RESET_LABEL
#define IMGUI_CONTRIB_DEFAULT_RESET_LABEL nullptr
#endif

#if !defined(IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT)
#if defined(IMGUI_CONTRIB_DEFAULT_REDO_LABEL)
#define IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT IMGUI_CONTRIB_DEFAULT_REDO_LABEL
#elif defined(IMGUI_CONTRIB_DEFAULT_RESTORE_LABEL)
#define IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT IMGUI_CONTRIB_DEFAULT_RESTORE_LABEL
#elif defined(IMGUI_CONTRIB_DEFAULT_RESTORE_LAST_LABEL)
#define IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT IMGUI_CONTRIB_DEFAULT_RESTORE_LAST_LABEL
#else
#define IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT nullptr
#endif
#endif

    inline IMGUI_API void SetDefaultComboArrowStyle(ImGuiComboArrowStyle style)
    {
        WheelSliderDetail::GetDefaultComboArrowStyleStorage() = style;
    }

    inline IMGUI_API ImGuiComboArrowStyle GetDefaultComboArrowStyle()
    {
        return WheelSliderDetail::GetDefaultComboArrowStyleStorage();
    }

    inline IMGUI_API void SetResetButtonUndoEnabled(bool enabled)
    {
        WheelSliderDetail::GetResetButtonUndoEnabledStorage() = enabled;
    }

    inline IMGUI_API bool GetResetButtonUndoEnabled()
    {
        return WheelSliderDetail::GetResetButtonUndoEnabledStorage();
    }

    namespace WheelSliderDetail {
        inline const char*& GetDefaultResetButtonLabelStorage()
        {
            static const char* s_DefaultLabel = IMGUI_CONTRIB_DEFAULT_RESET_LABEL;
            return s_DefaultLabel;
        }

        inline const char*& GetDefaultRestoreButtonLabelStorage()
        {
            static const char* s_DefaultRestoreLabel = IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT;
            return s_DefaultRestoreLabel;
        }

        inline float CalcResetButtonWidth(float height,
                                          bool abutting,
                                          const char* reset_label = nullptr,
                                          const char* restore_label = nullptr)
        {
            (void)abutting;
            float width = height;
            const char* primary = (reset_label != nullptr) ? reset_label : GetDefaultResetButtonLabelStorage();
            const char* alt     = (restore_label != nullptr) ? restore_label : GetDefaultRestoreButtonLabelStorage();
            const float pad_x   = GetStyle().FramePadding.x * 1.5f;
            if (primary && primary[0] != '\0') {
                ImVec2 sz = CalcTextSize(primary, nullptr, true);
                if (sz.x + pad_x > width) width = std::ceil(sz.x + pad_x);
            }
            if (alt && alt[0] != '\0') {
                ImVec2 sz = CalcTextSize(alt, nullptr, true);
                if (sz.x + pad_x > width) width = std::ceil(sz.x + pad_x);
            }
            return width;
        }

        inline bool ResolveFloatUndo(ImGuiID undo_id,
                                     float current_val,
                                     float default_val,
                                     float eps,
                                     const float* v_last_ptr,
                                     float* out_restore_val)
        {
            if (!GetResetButtonUndoEnabledStorage()) return false;
            if (std::abs(current_val - default_val) > eps) return false;
            if (v_last_ptr != nullptr) {
                if (!std::isnan(*v_last_ptr) && std::abs(*v_last_ptr - default_val) > eps) {
                    if (out_restore_val) *out_restore_val = *v_last_ptr;
                    return true;
                }
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            if (entry.has_last && std::abs(entry.last_float - default_val) > eps) {
                if (out_restore_val) *out_restore_val = entry.last_float;
                return true;
            }
            return false;
        }

        inline void RecordFloatReset(ImGuiID undo_id, float val_before_reset, float* v_last_ptr)
        {
            if (v_last_ptr != nullptr) {
                *v_last_ptr = val_before_reset;
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            entry.last_float = val_before_reset;
            entry.has_last   = true;
        }

        inline void ClearFloatUndo(ImGuiID undo_id, float default_val, float* v_last_ptr)
        {
            if (v_last_ptr != nullptr) {
                *v_last_ptr = default_val;
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            entry.has_last = false;
        }

        inline bool ResolveIntUndo(ImGuiID undo_id,
                                   int current_val,
                                   int default_val,
                                   const int* v_last_ptr,
                                   int* out_restore_val)
        {
            if (!GetResetButtonUndoEnabledStorage()) return false;
            if (current_val != default_val) return false;
            if (v_last_ptr != nullptr) {
                if (*v_last_ptr != default_val) {
                    if (out_restore_val) *out_restore_val = *v_last_ptr;
                    return true;
                }
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            if (entry.has_last && entry.last_int != default_val) {
                if (out_restore_val) *out_restore_val = entry.last_int;
                return true;
            }
            return false;
        }

        inline void RecordIntReset(ImGuiID undo_id, int val_before_reset, int* v_last_ptr)
        {
            if (v_last_ptr != nullptr) {
                *v_last_ptr = val_before_reset;
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            entry.last_int = val_before_reset;
            entry.has_last = true;
        }

        inline void ClearIntUndo(ImGuiID undo_id, int default_val, int* v_last_ptr)
        {
            if (v_last_ptr != nullptr) {
                *v_last_ptr = default_val;
            }
            ResetUndoEntry& entry = GetResetUndoEntry(undo_id);
            entry.has_last = false;
        }
    } // namespace WheelSliderDetail

    inline IMGUI_API void SetDefaultResetButtonLabel(const char* reset_label,
                                                     const char* restore_label = IMGUI_CONTRIB_DEFAULT_RESET_LABEL_ALT)
    {
        WheelSliderDetail::GetDefaultResetButtonLabelStorage() = reset_label;
        WheelSliderDetail::GetDefaultRestoreButtonLabelStorage() = restore_label;
    }

    inline IMGUI_API const char* GetDefaultResetButtonLabel()
    {
        return WheelSliderDetail::GetDefaultResetButtonLabelStorage();
    }

    inline IMGUI_API void SetDefaultRestoreButtonLabel(const char* restore_label)
    {
        WheelSliderDetail::GetDefaultRestoreButtonLabelStorage() = restore_label;
    }

    inline IMGUI_API const char* GetDefaultRestoreButtonLabel()
    {
        return WheelSliderDetail::GetDefaultRestoreButtonLabelStorage();
    }

    inline IMGUI_API void SetDefaultRedoButtonLabel(const char* redo_label)
    {
        WheelSliderDetail::GetDefaultRestoreButtonLabelStorage() = redo_label;
    }

    inline IMGUI_API const char* GetDefaultRedoButtonLabel()
    {
        return WheelSliderDetail::GetDefaultRestoreButtonLabelStorage();
    }

    inline IMGUI_API bool ResetButton(const char* str_id,
                                      bool is_modified = true,
                                      float width_arg = 0.0f,
                                      bool abutting = false,
                                      const char* reset_label = nullptr,
                                      bool is_restore_mode = false,
                                      const char* restore_label = nullptr)
    {
        const char* primary_label = (reset_label != nullptr) ? reset_label : GetDefaultResetButtonLabel();
        const char* alt_label     = (restore_label != nullptr) ? restore_label : GetDefaultRestoreButtonLabel();
        if (!alt_label || alt_label[0] == '\0') {
            alt_label = primary_label;
        }

        const bool use_restore_visual = (!is_modified && is_restore_mode);
        const bool is_actionable      = (is_modified || is_restore_mode);
        const char* label_to_draw     = use_restore_visual ? alt_label : primary_label;
        const bool has_custom_label   = (label_to_draw != nullptr && label_to_draw[0] != '\0');

        float height = GetFrameHeight();
        float width  = (width_arg > 0.0f)
                       ? width_arg
                       : WheelSliderDetail::CalcResetButtonWidth(height, abutting, primary_label, alt_label);

        PushID(str_id);
        ImVec2 p = GetCursorScreenPos();
        bool pressed = InvisibleButton("##reset_btn", ImVec2(width, height));
        bool hovered = IsItemHovered();
        bool active = IsItemActive();
        PopID();

        if (hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }
        // When already at default with nothing to restore (!is_actionable), clicking the
        // dimmed reset button immediately toggles its status tooltip ON/OFF!
        Detail::RegisterItemTooltipToggle(!is_actionable);

        ImDrawList* draw_list = GetWindowDrawList();
        const ImGuiStyle& style = GetStyle();
        ImU32 bg_col = GetColorU32(active ? ImGuiCol_ButtonActive : (hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button));
        float rounding = style.FrameRounding;
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18200
        ImDrawCornerFlags round_flags = abutting ? ImDrawCornerFlags_Right : ImDrawCornerFlags_All;
#else
        ImDrawFlags round_flags = abutting ? ImDrawFlags_RoundCornersRight : ImDrawFlags_RoundCornersAll;
#endif
        draw_list->AddRectFilled(p, ImVec2(p.x + width, p.y + height), bg_col, rounding, round_flags);
        if (style.FrameBorderSize > 0.0f && !abutting) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->AddRect(p, ImVec2(p.x + width, p.y + height), GetColorU32(ImGuiCol_Border), rounding, style.FrameBorderSize, round_flags);
#else
            draw_list->AddRect(p, ImVec2(p.x + width, p.y + height), GetColorU32(ImGuiCol_Border), rounding, round_flags, style.FrameBorderSize);
#endif
        }

        // Color: prominent text color if actionable (modified OR restore-previous ready), dimmed if idle at default!
        ImU32 icon_col = GetColorU32(is_actionable ? ImGuiCol_Text : ImGuiCol_TextDisabled);

        if (has_custom_label) {
            const char* text_end = WheelSliderDetail::FindTextDisplayEnd(label_to_draw);
            ImVec2 text_sz = CalcTextSize(label_to_draw, text_end, false);
            ImVec2 text_pos(std::floor(p.x + (width - text_sz.x) * 0.5f),
                            std::floor(p.y + (height - text_sz.y) * 0.5f));
            draw_list->AddText(text_pos, icon_col, label_to_draw, text_end);
        } else if (use_restore_visual) {
            // Draw clockwise redo/restore circular arc (matching ICON_FA_REDO / U+21BB):
            // Horizontal mirror of the counter-clockwise undo arc: sweeps clockwise from
            // bottom-right (~4:30) around the left and top to the top-right arrowhead (~1:15).
            ImVec2 center(p.x + width * 0.48f, p.y + height * 0.52f);
            float radius = height * 0.25f;
            float thickness = (std::max)(1.2f, height * 0.095f);

            const float kPI = 3.14159265f;
            const float a_tail = 0.28f * kPI;
            const float a_neck = 1.54f * kPI; // back of arrowhead sits directly on the circle here
            const float a_stroke_end = a_neck + 0.10f; // extend stroke slightly inside triangle body
            draw_list->PathArcTo(center, radius, a_tail, a_stroke_end, 16);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(icon_col, thickness, 0);
#else
            draw_list->PathStroke(icon_col, 0, thickness);
#endif

            const float a_dir = a_neck + 0.08f;
            const float cos_d = std::cos(a_dir);
            const float sin_d = std::sin(a_dir);
            const float tx = -sin_d; // unit tangent in clockwise (increasing angle) direction
            const float ty =  cos_d;
            const float nx =  cos_d; // unit outward normal
            const float ny =  sin_d;

            const float arrow_len = radius * 0.95f;
            const float arrow_w   = radius * 0.66f;
            ImVec2 back(center.x + radius * std::cos(a_neck), center.y + radius * std::sin(a_neck));
            ImVec2 tip(back.x + tx * arrow_len, back.y + ty * arrow_len);
            ImVec2 p1(back.x + nx * arrow_w, back.y + ny * arrow_w);
            ImVec2 p2(back.x - nx * arrow_w, back.y - ny * arrow_w);
            // Clockwise winding in screen space (+Y down): (tip, p2, p1)
            draw_list->AddTriangleFilled(tip, p2, p1, icon_col);
        } else {
            // Draw counter-clockwise undo circular arc (matching ICON_FA_UNDO / U+21BA):
            ImVec2 center(p.x + width * 0.52f, p.y + height * 0.52f);
            float radius = height * 0.25f;
            float thickness = (std::max)(1.2f, height * 0.095f);

            const float kPI = 3.14159265f;
            const float a_neck = -0.54f * kPI; // back of arrowhead sits directly on the circle here
            const float a_stroke_start = a_neck - 0.10f; // extend stroke slightly inside triangle body
            const float a_tail =  0.72f * kPI;
            draw_list->PathArcTo(center, radius, a_stroke_start, a_tail, 16);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(icon_col, thickness, 0);
#else
            draw_list->PathStroke(icon_col, 0, thickness);
#endif

            const float a_dir = a_neck - 0.08f;
            const float cos_d = std::cos(a_dir);
            const float sin_d = std::sin(a_dir);
            const float tx =  sin_d; // unit tangent in counter-clockwise (decreasing angle) direction
            const float ty = -cos_d;
            const float nx =  cos_d; // unit outward normal
            const float ny =  sin_d;

            const float arrow_len = radius * 0.95f;
            const float arrow_w   = radius * 0.66f;
            ImVec2 back(center.x + radius * std::cos(a_neck), center.y + radius * std::sin(a_neck));
            ImVec2 tip(back.x + tx * arrow_len, back.y + ty * arrow_len);
            ImVec2 p1(back.x + nx * arrow_w, back.y + ny * arrow_w);
            ImVec2 p2(back.x - nx * arrow_w, back.y - ny * arrow_w);
            // Clockwise winding in screen space (+Y down): (tip, p1, p2)
            draw_list->AddTriangleFilled(tip, p1, p2, icon_col);
        }

        return pressed;
    }

    // -------------------------------------------------------------------------
    // 4. Turnkey Mouse-Wheel Sliders & Drag Boxes (Overloaded for float* & int*)
    // -------------------------------------------------------------------------

    inline IMGUI_API bool MouseWheelSlider(const char* label,
                                           float* v,
                                           float v_min,
                                           float v_max,
                                           const char* format = "%.3f",
                                           ImGuiSliderFlags flags = 0,
                                           float wheel_step = 0.0f)
    {
        const float frame_w = CalcItemWidth();
        bool changed = WheelSliderDetail::CallSliderFloat(label, v, v_min, v_max, format, flags);
        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, wheel_step, true, false, frame_w))
            changed = true;
        return changed;
    }

    inline IMGUI_API bool MouseWheelSlider(const char* label,
                                           int* v,
                                           int v_min,
                                           int v_max,
                                           const char* format = "%d",
                                           ImGuiSliderFlags flags = 0,
                                           float wheel_step = 1.0f)
    {
        const float frame_w = CalcItemWidth();
        bool changed = WheelSliderDetail::CallSliderInt(label, v, v_min, v_max, format, flags);
        if (WheelSliderDetail::AdjustInt(v, v_min, v_max, wheel_step, true, false, frame_w))
            changed = true;
        return changed;
    }

    // Turnkey Mouse-Wheel Drag Boxes (Overloaded for float* & int*):
    // When 'wheel_step' is 0.0f (default), steps by 'v_speed' per wheel notch.
    inline IMGUI_API bool MouseWheelDrag(const char* label,
                                         float* v,
                                         float v_speed = 1.0f,
                                         float v_min = 0.0f,
                                         float v_max = 0.0f,
                                         const char* format = "%.3f",
                                         ImGuiSliderFlags flags = 0,
                                         float wheel_step = 0.0f)
    {
        const float frame_w = CalcItemWidth();
        bool changed = WheelSliderDetail::CallDragFloat(label, v, v_speed, v_min, v_max, format, flags);
        float step = (wheel_step > 0.0f) ? wheel_step : ((v_speed > 0.0f) ? v_speed : 1.0f);
        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, step, true, false, frame_w, WheelSliderDetail::HasClampZeroRangeFlag(flags)))
            changed = true;
        return changed;
    }

    inline IMGUI_API bool MouseWheelDrag(const char* label,
                                         int* v,
                                         float v_speed = 1.0f,
                                         int v_min = 0,
                                         int v_max = 0,
                                         const char* format = "%d",
                                         ImGuiSliderFlags flags = 0,
                                         float wheel_step = 0.0f)
    {
        const float frame_w = CalcItemWidth();
        bool changed = WheelSliderDetail::CallDragInt(label, v, v_speed, v_min, v_max, format, flags);
        float step = (wheel_step > 0.0f) ? wheel_step : (std::max)(1.0f, v_speed);
        if (WheelSliderDetail::AdjustInt(v, v_min, v_max, step, true, false, frame_w, WheelSliderDetail::HasClampZeroRangeFlag(flags)))
            changed = true;
        return changed;
    }

    // -------------------------------------------------------------------------
    // 5. PercentSlider (0.0 .. 1.0 displayed as 0% .. 100%, with Mouse-Wheel)
    // -------------------------------------------------------------------------
#if !defined(IMGEE_DISABLE_PERCENT_SLIDER) && \
    !defined(CONTRIB_DISABLE_PERCENT_SLIDER) && \
    !defined(IMGUI_CONTRIB_DISABLE_PERCENT_SLIDER) && \
    !defined(IMGUI_DISABLE_CONTRIB_PERCENT_SLIDER) && \
    !defined(IMGUI_DISABLE_PERCENT_SLIDER) && \
    !defined(IMGUI_DISABLE_EXTRA_PERCENT_SLIDER)
    inline IMGUI_API bool PercentSlider(const char* label,
                                        float* v,
                                        float v_min = 0.0f,
                                        float v_max = 1.0f,
                                        const char* format = "%.0f%%",
                                        ImGuiSliderFlags flags = 0,
                                        float wheel_step = 0.0f)
    {
        if (!v) return false;

        const float frame_w = CalcItemWidth();
        float pct = *v * 100.0f;
        bool changed = WheelSliderDetail::CallSliderFloat(label, &pct, v_min * 100.0f, v_max * 100.0f, format, flags);
        *v = pct / 100.0f;

        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, wheel_step, true, false, frame_w))
            changed = true;

        return changed;
    }

#if !defined(IMGEE_DISABLE_SLIDER_PERCENT) && \
    !defined(CONTRIB_DISABLE_SLIDER_PERCENT) && \
    !defined(IMGUI_CONTRIB_DISABLE_SLIDER_PERCENT) && \
    !defined(IMGUI_DISABLE_CONTRIB_SLIDER_PERCENT) && \
    !defined(IMGUI_DISABLE_SLIDER_PERCENT) && \
    !defined(IMGUI_DISABLE_EXTRA_SLIDER_PERCENT)
    inline IMGUI_API bool SliderPercent(const char* label,
                                        float* v,
                                        float v_min = 0.0f,
                                        float v_max = 1.0f,
                                        const char* format = "%.0f%%",
                                        ImGuiSliderFlags flags = 0,
                                        float wheel_step = 0.0f)
    {
        return PercentSlider(label, v, v_min, v_max, format, flags, wheel_step);
    }
#endif
#endif // !CONTRIB_DISABLE_PERCENT_SLIDER

    // -------------------------------------------------------------------------
    // 6. Composite Sliders & Drag Boxes with Reset [ Control | ↺/↻ ] Label
    // -------------------------------------------------------------------------
    // Eliminates all developer layout headache: automatically reserves width,
    // places an abutting reset/restore button next to the control box, appends
    // the label, and provides dual-tooltip, mouse-wheel, and Reset-with-Undo
    // (1-click A/B toggle between default and previous value) support!
    // Pass an optional `v_last` pointer if you want the pre-reset value persisted
    // in your own variable/dataref across sessions; otherwise session memory is
    // managed automatically per widget ID.

    inline IMGUI_API bool SliderWithReset(const char* label,
                                          float* v,
                                          float v_default,
                                          float v_min,
                                          float v_max,
                                          const char* format = "%.3f",
                                          ImGuiSliderFlags flags = 0,
                                          float wheel_step = 0.0f,
                                          const char* reset_tooltip = nullptr,
                                          float* v_last = nullptr)
    {
        if (!v) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float slider_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Slider Track:
        WheelSliderDetail::AbuttingRightCornerGuard seam_guard(style);
        PushItemWidth(slider_w);
        bool changed = WheelSliderDetail::CallSliderFloat("##slider", v, v_min, v_max, format, flags);
        PopItemWidth();
        bool slider_active = IsItemActive();
        seam_guard.Finish(slider_active, IsItemHovered());

        ImGuiIO& io = GetIO();
        float wheel_clicks = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        bool is_scrolling = (wheel_clicks != 0.0f && IsItemHovered() && !WheelSliderDetail::IsCurrentWindowScrollableY());

        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, wheel_step))
            changed = true;

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        const float kEps = 0.0005f;
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && std::abs(*v - v_default) <= kEps) {
            WheelSliderDetail::ClearFloatUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = std::abs(*v - v_default) > kEps;
        float restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveFloatUndo(undo_id, *v, v_default, kEps, v_last, &restore_val);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordFloatReset(undo_id, *v, v_last);
                *v = v_default;
                changed = true;
            } else if (can_restore) {
                *v = WheelSliderDetail::ApplyOptionalRangeClamp(restore_val, v_min, v_max, WheelSliderDetail::HasClampZeroRangeFlag(flags));
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        char val_str[64];
        std::snprintf(val_str, sizeof(val_str), format, v_default);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            std::snprintf(prev_str, sizeof(prev_str), format, restore_val);
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        if (slider_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || slider_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    inline IMGUI_API bool SliderWithReset(const char* label,
                                          int* v,
                                          int v_default,
                                          int v_min,
                                          int v_max,
                                          const char* format = "%d",
                                          ImGuiSliderFlags flags = 0,
                                          float wheel_step = 1.0f,
                                          const char* reset_tooltip = nullptr,
                                          int* v_last = nullptr)
    {
        if (!v) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float slider_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Slider Track:
        WheelSliderDetail::AbuttingRightCornerGuard seam_guard(style);
        PushItemWidth(slider_w);
        bool changed = WheelSliderDetail::CallSliderInt("##slider", v, v_min, v_max, format, flags);
        PopItemWidth();
        bool slider_active = IsItemActive();
        seam_guard.Finish(slider_active, IsItemHovered());

        ImGuiIO& io = GetIO();
        float wheel_clicks = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        bool is_scrolling = (wheel_clicks != 0.0f && IsItemHovered() && !WheelSliderDetail::IsCurrentWindowScrollableY());

        if (WheelSliderDetail::AdjustInt(v, v_min, v_max, wheel_step))
            changed = true;

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && *v == v_default) {
            WheelSliderDetail::ClearIntUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = (*v != v_default);
        int restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveIntUndo(undo_id, *v, v_default, v_last, &restore_val);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordIntReset(undo_id, *v, v_last);
                *v = v_default;
                changed = true;
            } else if (can_restore) {
                *v = WheelSliderDetail::ApplyOptionalRangeClamp(restore_val, v_min, v_max, WheelSliderDetail::HasClampZeroRangeFlag(flags));
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        char val_str[64];
        std::snprintf(val_str, sizeof(val_str), format, v_default);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            std::snprintf(prev_str, sizeof(prev_str), format, restore_val);
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        if (slider_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || slider_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    inline IMGUI_API bool PercentSliderWithReset(const char* label,
                                                 float* v,
                                                 float v_default = 1.0f,
                                                 float v_min = 0.0f,
                                                 float v_max = 1.0f,
                                                 const char* format = "%.0f%%",
                                                 ImGuiSliderFlags flags = 0,
                                                 float wheel_step = 0.0f,
                                                 const char* reset_tooltip = nullptr,
                                                 float* v_last = nullptr)
    {
        if (!v) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float slider_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Slider Track (Percent):
        float pct = *v * 100.0f;
        WheelSliderDetail::AbuttingRightCornerGuard seam_guard(style);
        PushItemWidth(slider_w);
        bool changed = WheelSliderDetail::CallSliderFloat("##slider", &pct, v_min * 100.0f, v_max * 100.0f, format, flags);
        PopItemWidth();
        *v = pct / 100.0f;
        bool slider_active = IsItemActive();
        seam_guard.Finish(slider_active, IsItemHovered());

        ImGuiIO& io = GetIO();
        float wheel_clicks = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        bool is_scrolling = (wheel_clicks != 0.0f && IsItemHovered() && !WheelSliderDetail::IsCurrentWindowScrollableY());

        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, wheel_step))
            changed = true;

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        const float kEps = 0.001f;
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && std::abs(*v - v_default) <= kEps) {
            WheelSliderDetail::ClearFloatUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = std::abs(*v - v_default) > kEps;
        float restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveFloatUndo(undo_id, *v, v_default, kEps, v_last, &restore_val);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordFloatReset(undo_id, *v, v_last);
                *v = v_default;
                changed = true;
            } else if (can_restore) {
                *v = WheelSliderDetail::ApplyOptionalRangeClamp(restore_val, v_min, v_max, WheelSliderDetail::HasClampZeroRangeFlag(flags));
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        char val_str[64];
        std::snprintf(val_str, sizeof(val_str), format, v_default * 100.0f);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            std::snprintf(prev_str, sizeof(prev_str), format, restore_val * 100.0f);
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        if (slider_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || slider_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    // Composite Drag Boxes with Reset [ Drag Box | ↺/↻ ] Label (Overloaded for float* & int*):
    inline IMGUI_API bool DragWithReset(const char* label,
                                        float* v,
                                        float v_default,
                                        float v_speed = 1.0f,
                                        float v_min = 0.0f,
                                        float v_max = 0.0f,
                                        const char* format = "%.3f",
                                        ImGuiSliderFlags flags = 0,
                                        float wheel_step = 0.0f,
                                        const char* reset_tooltip = nullptr,
                                        float* v_last = nullptr)
    {
        if (!v) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float drag_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Drag Box:
        WheelSliderDetail::AbuttingRightCornerGuard seam_guard(style);
        PushItemWidth(drag_w);
        bool changed = WheelSliderDetail::CallDragFloat("##drag", v, v_speed, v_min, v_max, format, flags);
        PopItemWidth();
        bool drag_active = IsItemActive();
        seam_guard.Finish(drag_active, IsItemHovered());

        ImGuiIO& io = GetIO();
        float wheel_clicks = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        bool is_scrolling = (wheel_clicks != 0.0f && IsItemHovered() && !WheelSliderDetail::IsCurrentWindowScrollableY());

        float step = (wheel_step > 0.0f) ? wheel_step : ((v_speed > 0.0f) ? v_speed : 1.0f);
        if (WheelSliderDetail::AdjustFloat(v, v_min, v_max, step, true, false, 0.0f, WheelSliderDetail::HasClampZeroRangeFlag(flags)))
            changed = true;

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        const float kEps = 0.0005f;
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && std::abs(*v - v_default) <= kEps) {
            WheelSliderDetail::ClearFloatUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = std::abs(*v - v_default) > kEps;
        float restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveFloatUndo(undo_id, *v, v_default, kEps, v_last, &restore_val);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordFloatReset(undo_id, *v, v_last);
                *v = v_default;
                changed = true;
            } else if (can_restore) {
                *v = WheelSliderDetail::ApplyOptionalRangeClamp(restore_val, v_min, v_max, WheelSliderDetail::HasClampZeroRangeFlag(flags));
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        char val_str[64];
        std::snprintf(val_str, sizeof(val_str), format, v_default);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            std::snprintf(prev_str, sizeof(prev_str), format, restore_val);
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        if (drag_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || drag_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    inline IMGUI_API bool DragWithReset(const char* label,
                                        int* v,
                                        int v_default,
                                        float v_speed = 1.0f,
                                        int v_min = 0,
                                        int v_max = 0,
                                        const char* format = "%d",
                                        ImGuiSliderFlags flags = 0,
                                        float wheel_step = 0.0f,
                                        const char* reset_tooltip = nullptr,
                                        int* v_last = nullptr)
    {
        if (!v) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float drag_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Drag Box:
        WheelSliderDetail::AbuttingRightCornerGuard seam_guard(style);
        PushItemWidth(drag_w);
        bool changed = WheelSliderDetail::CallDragInt("##drag", v, v_speed, v_min, v_max, format, flags);
        PopItemWidth();
        bool drag_active = IsItemActive();
        seam_guard.Finish(drag_active, IsItemHovered());

        ImGuiIO& io = GetIO();
        float wheel_clicks = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;
        bool is_scrolling = (wheel_clicks != 0.0f && IsItemHovered() && !WheelSliderDetail::IsCurrentWindowScrollableY());

        float step = (wheel_step > 0.0f) ? wheel_step : (std::max)(1.0f, v_speed);
        if (WheelSliderDetail::AdjustInt(v, v_min, v_max, step, true, false, 0.0f, WheelSliderDetail::HasClampZeroRangeFlag(flags)))
            changed = true;

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && *v == v_default) {
            WheelSliderDetail::ClearIntUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = (*v != v_default);
        int restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveIntUndo(undo_id, *v, v_default, v_last, &restore_val);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordIntReset(undo_id, *v, v_last);
                *v = v_default;
                changed = true;
            } else if (can_restore) {
                *v = WheelSliderDetail::ApplyOptionalRangeClamp(restore_val, v_min, v_max, WheelSliderDetail::HasClampZeroRangeFlag(flags));
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        char val_str[64];
        std::snprintf(val_str, sizeof(val_str), format, v_default);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            std::snprintf(prev_str, sizeof(prev_str), format, restore_val);
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        if (drag_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || drag_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    // Alternate adjective & explicit mouse-wheel forms (Resettable*, MouseWheel*WithReset):
    inline IMGUI_API bool ResettableSlider(const char* label, float* v, float v_default, float v_min, float v_max, const char* format = "%.3f", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return SliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool ResettableSlider(const char* label, int* v, int v_default, int v_min, int v_max, const char* format = "%d", ImGuiSliderFlags flags = 0, float wheel_step = 1.0f, const char* reset_tooltip = nullptr, int* v_last = nullptr)
    {
        return SliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool ResettablePercentSlider(const char* label, float* v, float v_default = 1.0f, float v_min = 0.0f, float v_max = 1.0f, const char* format = "%.0f%%", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return PercentSliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool SliderPercentWithReset(const char* label, float* v, float v_default = 1.0f, float v_min = 0.0f, float v_max = 1.0f, const char* format = "%.0f%%", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return PercentSliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool ResettableDrag(const char* label, float* v, float v_default, float v_speed = 1.0f, float v_min = 0.0f, float v_max = 0.0f, const char* format = "%.3f", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return DragWithReset(label, v, v_default, v_speed, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool ResettableDrag(const char* label, int* v, int v_default, float v_speed = 1.0f, int v_min = 0, int v_max = 0, const char* format = "%d", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, int* v_last = nullptr)
    {
        return DragWithReset(label, v, v_default, v_speed, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool MouseWheelSliderWithReset(const char* label, float* v, float v_default, float v_min, float v_max, const char* format = "%.3f", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return SliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool MouseWheelSliderWithReset(const char* label, int* v, int v_default, int v_min, int v_max, const char* format = "%d", ImGuiSliderFlags flags = 0, float wheel_step = 1.0f, const char* reset_tooltip = nullptr, int* v_last = nullptr)
    {
        return SliderWithReset(label, v, v_default, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool MouseWheelDragWithReset(const char* label, float* v, float v_default, float v_speed = 1.0f, float v_min = 0.0f, float v_max = 0.0f, const char* format = "%.3f", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, float* v_last = nullptr)
    {
        return DragWithReset(label, v, v_default, v_speed, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

    inline IMGUI_API bool MouseWheelDragWithReset(const char* label, int* v, int v_default, float v_speed = 1.0f, int v_min = 0, int v_max = 0, const char* format = "%d", ImGuiSliderFlags flags = 0, float wheel_step = 0.0f, const char* reset_tooltip = nullptr, int* v_last = nullptr)
    {
        return DragWithReset(label, v, v_default, v_speed, v_min, v_max, format, flags, wheel_step, reset_tooltip, v_last);
    }

#if !defined(IMGEE_DISABLE_MOUSE_WHEEL_COMBO) && \
    !defined(CONTRIB_DISABLE_MOUSE_WHEEL_COMBO) && \
    !defined(IMGUI_CONTRIB_DISABLE_MOUSE_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_CONTRIB_MOUSE_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_MOUSE_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_EXTRA_MOUSE_WHEEL_COMBO) && \
    !defined(CONTRIB_DISABLE_WHEEL_COMBO) && \
    !defined(IMGUI_CONTRIB_DISABLE_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_CONTRIB_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_WHEEL_COMBO) && \
    !defined(IMGUI_DISABLE_EXTRA_WHEEL_COMBO)
    // -------------------------------------------------------------------------
    // 7. MouseWheelCombo & ComboWithReset
    // -------------------------------------------------------------------------
    // Configurable default cursors for MouseWheelCombo / ComboWithReset:
    //  - IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR: shown when hovering over the
    //    combo box preview area (default: ImGuiMouseCursor_ResizeNS). Hovering
    //    over the right-hand chevron button [▼] always shows ImGuiMouseCursor_Hand
    //    and ignores mouse-wheel scrolling.
    //  - IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR: shown when hovering over items
    //    inside the open dropdown popup list (default: ImGuiMouseCursor_ResizeNS).
    // Define either macro to ImGuiMouseCursor_None (or ImGuiMouseCursor_Arrow /
    // ImGuiMouseCursor_Hand) before including this header to change the default,
    // or pass 'hover_cursor' / 'popup_cursor' per call.
#ifndef IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR
#define IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR ImGuiMouseCursor_ResizeNS
#endif

#ifndef IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR
#define IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR ImGuiMouseCursor_ResizeNS
#endif

    // Turnkey dropdown combo controls that allow the user to:
    //  a) Hover over the closed combo box preview text and spin the mouse wheel
    //     to step through items directly in-place (clamped to [0, items_count - 1]), OR
    //  b) Click the combo or chevron button [▼] to open the dropdown popup list
    //     and STILL spin the mouse wheel while hovering over the open list (or
    //     preview box) to step through items live, OR click any item to select and close.
    // Supports optional per-item tooltips ('item_tooltips[]') with open-menu
    // wheel-selection tooltip latching ("Lens UI"), independent cursor
    // customization for the combo preview ('hover_cursor') vs open popup ('popup_cursor'),
    // and configurable chevron arrow styles (ImGui::SetDefaultComboArrowStyle).

    inline IMGUI_API bool MouseWheelCombo(const char* label,
                                          int* current_item,
                                          const char* const items[],
                                          int items_count,
                                          int popup_max_height_in_items = -1,
                                          bool wrap = false,
                                          const char* const item_tooltips[] = nullptr,
                                          ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR,
                                          ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR)
    {
        bool popup_open = false;
        bool is_scrolling = false;
        bool changed = WheelSliderDetail::ComboWithWheelEx(label, current_item, items, items_count,
                                                           popup_max_height_in_items, wrap, true,
                                                           item_tooltips, hover_cursor, popup_cursor,
                                                           &popup_open, &is_scrolling);
        bool combo_header_active = IsItemActive();
        if (combo_header_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }
        if (popup_open || combo_header_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        }
        return changed;
    }

    // Null-separated string overload ("Item 1\0Item 2\0Item 3\0\0")
    inline IMGUI_API bool MouseWheelCombo(const char* label,
                                          int* current_item,
                                          const char* items_separated_by_zeros,
                                          int popup_max_height_in_items = -1,
                                          bool wrap = false,
                                          const char* const item_tooltips[] = nullptr,
                                          ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR,
                                          ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR)
    {
        if (!items_separated_by_zeros) return false;
        const char* items_buf[64];
        int count = 0;
        const char* p = items_separated_by_zeros;
        while (*p && count < 64) {
            items_buf[count++] = p;
            p += std::strlen(p) + 1;
        }
        return MouseWheelCombo(label, current_item, items_buf, count,
                               popup_max_height_in_items, wrap, item_tooltips, hover_cursor, popup_cursor);
    }

    // Composite Combo with Reset: [ Combo Box | ↺/↻ ] Label (with Built-In Mouse-Wheel & Reset-with-Undo)
    inline IMGUI_API bool ComboWithReset(const char* label,
                                         int* current_item,
                                         int default_item,
                                         const char* const items[],
                                         int items_count,
                                         int popup_max_height_in_items = -1,
                                         bool wrap = false,
                                         const char* reset_tooltip = nullptr,
                                         const char* const item_tooltips[] = nullptr,
                                         ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR,
                                         ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR,
                                         int* last_item = nullptr)
    {
        if (!current_item || !items || items_count <= 0) return false;

        const ImGuiID group_id = GetID(label ? label : "##with_reset");
        BeginGroup();
        PushID(label);

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        float btn_size = GetFrameHeight();
        float btn_w = WheelSliderDetail::CalcResetButtonWidth(btn_size, true);
        const ImGuiStyle& style = GetStyle();
        float total_item_w = CalcItemWidth();
        float combo_w = (std::max)(50.0f, total_item_w - btn_w);

        // 1. Combo Box (supports wheel cycling both when closed AND while popup is open):
        bool popup_open = false;
        bool is_scrolling = false;
        PushItemWidth(combo_w);
        bool changed = WheelSliderDetail::ComboWithWheelEx("##combo", current_item, items, items_count,
                                                           popup_max_height_in_items, wrap, true,
                                                           item_tooltips, hover_cursor, popup_cursor,
                                                           &popup_open, &is_scrolling, true);
        PopItemWidth();
        bool combo_header_active = IsItemActive();

        // 2. Abutting Reset / Restore-Previous Button (0 gap, flat left edge):
        int clamped_default = WheelSliderDetail::Clamp(default_item, 0, items_count - 1);
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && *current_item == clamped_default) {
            WheelSliderDetail::ClearIntUndo(undo_id, clamped_default, last_item);
        }

        SameLine(0.0f, 0.0f);
        bool is_modified = (*current_item != clamped_default);
        int restore_item = clamped_default;
        bool can_restore = !is_modified &&
                           WheelSliderDetail::ResolveIntUndo(undo_id, *current_item, clamped_default, last_item, &restore_item) &&
                           (restore_item >= 0 && restore_item < items_count);

        if (ResetButton("##reset", is_modified, btn_w, true, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordIntReset(undo_id, *current_item, last_item);
                *current_item = clamped_default;
                changed = true;
            } else if (can_restore) {
                *current_item = WheelSliderDetail::Clamp(restore_item, 0, items_count - 1);
                changed = true;
            }
        }
        bool reset_hovered = IsItemHovered();

        char default_buf[256];
        const char* def_name = (clamped_default >= 0 && clamped_default < items_count && items[clamped_default])
                               ? items[clamped_default] : "default";
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                std::snprintf(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                std::snprintf(default_buf, sizeof(default_buf), "Click to revert to default (%s).", def_name);
            }
        } else if (can_restore) {
            const char* prev_name = (restore_item >= 0 && restore_item < items_count && items[restore_item])
                                    ? items[restore_item] : "previous";
            std::snprintf(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", def_name, prev_name);
        } else {
            std::snprintf(default_buf, sizeof(default_buf), "Already at default (%s).", def_name);
        }

        WheelSliderDetail::AttachTooltip(default_buf, reset_hovered);

        // 3. Label Text:
        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(group_id);

        // 4. Input Blocking & Hover Isolation:
        // Note: Do NOT clear active tooltip merely because popup_open is true,
        // so per-item tooltips inside the open popup can display undisturbed.
        if (combo_header_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || popup_open || combo_header_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        } else if (label_hovered) {
            Detail::RegisterItemTooltipToggle(true);
        }

        return changed;
    }

    // Null-separated string overload for ComboWithReset ("Item 1\0Item 2\0Item 3\0\0")
    inline IMGUI_API bool ComboWithReset(const char* label,
                                         int* current_item,
                                         int default_item,
                                         const char* items_separated_by_zeros,
                                         int popup_max_height_in_items = -1,
                                         bool wrap = false,
                                         const char* reset_tooltip = nullptr,
                                         const char* const item_tooltips[] = nullptr,
                                         ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR,
                                         ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR,
                                         int* last_item = nullptr)
    {
        if (!items_separated_by_zeros) return false;
        const char* items_buf[64];
        int count = 0;
        const char* p = items_separated_by_zeros;
        while (*p && count < 64) {
            items_buf[count++] = p;
            p += std::strlen(p) + 1;
        }
        return ComboWithReset(label, current_item, default_item, items_buf, count,
                              popup_max_height_in_items, wrap, reset_tooltip, item_tooltips,
                              hover_cursor, popup_cursor, last_item);
    }

    // Alternate adjective & explicit mouse-wheel forms (ResettableCombo, MouseWheelComboWithReset):
    inline IMGUI_API bool ResettableCombo(const char* label, int* current_item, int default_item, const char* const items[], int items_count, int popup_max_height_in_items = -1, bool wrap = false, const char* reset_tooltip = nullptr, const char* const item_tooltips[] = nullptr, ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR, ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR, int* last_item = nullptr)
    {
        return ComboWithReset(label, current_item, default_item, items, items_count, popup_max_height_in_items, wrap, reset_tooltip, item_tooltips, hover_cursor, popup_cursor, last_item);
    }

    inline IMGUI_API bool ResettableCombo(const char* label, int* current_item, int default_item, const char* items_separated_by_zeros, int popup_max_height_in_items = -1, bool wrap = false, const char* reset_tooltip = nullptr, const char* const item_tooltips[] = nullptr, ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR, ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR, int* last_item = nullptr)
    {
        return ComboWithReset(label, current_item, default_item, items_separated_by_zeros, popup_max_height_in_items, wrap, reset_tooltip, item_tooltips, hover_cursor, popup_cursor, last_item);
    }

    inline IMGUI_API bool MouseWheelComboWithReset(const char* label, int* current_item, int default_item, const char* const items[], int items_count, int popup_max_height_in_items = -1, bool wrap = false, const char* reset_tooltip = nullptr, const char* const item_tooltips[] = nullptr, ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR, ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR, int* last_item = nullptr)
    {
        return ComboWithReset(label, current_item, default_item, items, items_count, popup_max_height_in_items, wrap, reset_tooltip, item_tooltips, hover_cursor, popup_cursor, last_item);
    }

    inline IMGUI_API bool MouseWheelComboWithReset(const char* label, int* current_item, int default_item, const char* items_separated_by_zeros, int popup_max_height_in_items = -1, bool wrap = false, const char* reset_tooltip = nullptr, const char* const item_tooltips[] = nullptr, ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_WHEEL_COMBO_DEFAULT_CURSOR, ImGuiMouseCursor popup_cursor = IMGUI_EXTRA_WHEEL_COMBO_POPUP_CURSOR, int* last_item = nullptr)
    {
        return ComboWithReset(label, current_item, default_item, items_separated_by_zeros, popup_max_height_in_items, wrap, reset_tooltip, item_tooltips, hover_cursor, popup_cursor, last_item);
    }
#endif // !CONTRIB_DISABLE_MOUSE_WHEEL_COMBO

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_MOUSE_WHEEL_CONTROLS_H
#endif // !IMGUI_DISABLE_MOUSE_WHEEL_CONTROLS

