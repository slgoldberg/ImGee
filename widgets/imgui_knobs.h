// ============================================================================
// ImGui Contrib Widgets: Avionics Rotary Knobs & Dimmer Dials (imgui_knobs.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg) & Sirrogerio Il Sigundo
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Standalone C++ immediate-mode avionics rotary knobs, dimmer dials, and
// potentiometers for Dear ImGui.
//
// Key Features:
// 1. Unmistakable Potentiometer Geometry:
//    - 270-degree "Omega" arc (open deadband at 6 o'clock) immediately signals
//      an interactive avionics rotary pot rather than a circular countdown timer.
//    - 3D knurled knob hub with rotating contrast needle/pip and perimeter graduation ticks.
// 2. Tactile Two-Step Detente Switch:
//    - Counter-clockwise rotation dims down and stops cleanly at minimum active brightness
//      (e.g., 5%), preventing accidental power-down in flight.
//    - A deliberate extra downward step past the stop snaps across the detente gap
//      directly into the powered-down "OFF" detente.
//    - Clockwise rotation from "OFF" snaps immediately back to minimum active power.
// 3. Dual-Mode Input Ergonomics:
//    - Mouse-Wheel Primary: Hover and roll wheel (with automatic scroll-defeat).
//    - Click & Drag Secondary: Vertical/horizontal drag or angular scrub.
//    - Range Affordance: Shows ImGuiMouseCursor_ResizeEW (<-->) by default.
// 4. Reset & Undo Integration:
//    - Double-click to restore calibrated default (or toggle between OFF and default).
//    - Turnkey composite KnobWithReset pairing with the vector ↺ ResetButton.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_KNOBS) && \
    !defined(IMGEE_DISABLE_KNOB) && \
    !defined(CONTRIB_DISABLE_KNOBS) && \
    !defined(CONTRIB_DISABLE_KNOB) && \
    !defined(IMGUI_CONTRIB_DISABLE_KNOBS) && \
    !defined(IMGUI_CONTRIB_DISABLE_KNOB) && \
    !defined(IMGUI_DISABLE_CONTRIB_KNOBS) && \
    !defined(IMGUI_DISABLE_CONTRIB_KNOB) && \
    !defined(IMGUI_DISABLE_EXTRA_KNOBS) && \
    !defined(IMGUI_DISABLE_EXTRA_KNOB)
#ifndef IMGUI_KNOBS_H
#define IMGUI_KNOBS_H
#define IMGUI_EXTRA_KNOBS_H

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

#if !defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && \
    !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_CONTRIB_MOUSE_WHEEL_CONTROLS) && \
    !defined(IMGUI_DISABLE_MOUSE_WHEEL_CONTROLS) && \
    defined(__has_include)
    #if __has_include("imgui_mouse_wheel_controls.h")
        #include "imgui_mouse_wheel_controls.h"
    #elif __has_include("widgets/imgui_mouse_wheel_controls.h")
        #include "widgets/imgui_mouse_wheel_controls.h"
    #endif
#endif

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

#if !defined(IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER)
  #if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18400
    #define IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER() do { if (GImGui->CurrentWindow) GImGui->CurrentWindow->DC.LastItemStatusFlags &= ~ImGuiItemStatusFlags_HoveredRect; } while (0)
  #else
    #define IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER() do { GImGui->LastItemData.StatusFlags &= ~ImGuiItemStatusFlags_HoveredRect; } while (0)
  #endif
#endif

#include <cmath>
#include <algorithm>
#include <cstdio>

// -----------------------------------------------------------------------------
// Configuration Flags
// -----------------------------------------------------------------------------
enum ImGuiKnobFlags_ {
    ImGuiKnobFlags_None             = 0,
    ImGuiKnobFlags_NoInput          = 1 << 0, // Display-only dial / gauge
    ImGuiKnobFlags_NoDetente        = 1 << 1, // Disable two-step detent (clamp smoothly at min)
    ImGuiKnobFlags_NoDetent         = ImGuiKnobFlags_NoDetente, // Standard English spelling alias
    ImGuiKnobFlags_ShowTicks        = 1 << 2, // Draw perimeter graduation tick marks
    ImGuiKnobFlags_ValueBelow       = 1 << 3, // Stacked layout: Label top, knob center, readout below
    ImGuiKnobFlags_NoValueText      = 1 << 4, // Suppress formatted value text
    ImGuiKnobFlags_CursorHand       = 1 << 5, // Use Hand cursor instead of default ResizeEW (<-->)
};
typedef int ImGuiKnobFlags;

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

namespace ImGui {

namespace Detail {

    // Helper for mouse-wheel query with scroll-defeat & gesture-ownership lock
    inline float GetKnobMouseWheel(ImGuiID widget_id = 0, bool consume = true) {
#if defined(IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED)
        if (ImGui::Contrib::IsCurrentWindowScrollableY()) return 0.0f;
#else
        if (ImGui::GetScrollMaxY() > 0.0f) return 0.0f;
#endif
        ImGui::Detail::MarkWheelWidgetHovered();
        return ImGui::Detail::ConsumeLockedMouseWheel(widget_id, -1.0f, consume);
    }

    // ImGui 1.91+ renamed ImGuiNextItemData::Flags to HasFlags; SFINAE keeps all versions warning-free.
    template <typename T>
    inline auto GetNextItemDataFlags(const T& d, int) -> decltype(d.HasFlags) { return d.HasFlags; }
    template <typename T>
    inline auto GetNextItemDataFlags(const T& d, long) -> decltype(d.Flags) { return d.Flags; }

} // namespace Detail

    // -------------------------------------------------------------------------
    // 1. Core Avionics Rotary Knob / Dimmer Dial
    // -------------------------------------------------------------------------
    // Renders an authentic 270° omega potentiometer with a solid 3D central hub,
    // rotating needle/pip, perimeter graduation ticks, and optional two-step OFF detente.
    inline IMGUI_API bool KnobEx(const char* label,
                                 float* p_value,
                                 float v_min,
                                 float v_max,
                                 float v_default = 1.0f,
                                 const char* format = "%.2f",
                                 float radius = 0.0f,
                                 float wheel_step = 0.0f,
                                 bool has_off_detente = false,
                                 float v_off = 0.0f,
                                 ImGuiKnobFlags flags = ImGuiKnobFlags_None,
                                 bool* out_is_active = nullptr,
                                 bool* out_is_hovered = nullptr,
                                 bool* out_is_scrolling = nullptr)
    {
        ImGuiWindow* window = GetCurrentWindow();
        if (window->SkipItems || !p_value) return false;

        ImGuiContext& g = *GImGui;
        const ImGuiStyle& style = g.Style;
        const ImGuiID id = window->GetID(label);

        // Standardize sizing relative to font scale and frame height
        if (radius <= 0.0f) {
            radius = GetFrameHeight() * 0.75f;
        }
        radius = ImMax(8.0f, radius);

        const float kPi = 3.14159265358979323846f;
        const float diameter = radius * 2.0f;

        // Potentiometer arc angles (open deadband at 6 o'clock):
        // Active range sweeps 270 degrees from bottom-left to bottom-right:
        const float kMaxAngle = 2.25f * kPi; // ~405 deg (~4:30 o'clock)
        float kMinAngleActive = 0.75f * kPi; // ~135 deg (~7:30 o'clock)
        float kOffAngle       = 0.62f * kPi; // ~111 deg (~7:00 o'clock, across the detente gap)

        const bool eff_off_detente = has_off_detente && ((flags & ImGuiKnobFlags_NoDetente) == 0);

        if (eff_off_detente) {
            kMinAngleActive = 0.82f * kPi; // ~148 deg (~8:00 o'clock)
            kOffAngle       = 0.65f * kPi; // ~117 deg (~7:00 o'clock)
        }

        const char* text_end = FindRenderedTextEnd(label);
        const bool has_label = (text_end > label);

        // Format value readout text (with automatic 100x scaling for percentage formats)
        char val_buf[64] = "";
        const bool scale_pct_fmt = (format && format[0] && v_max <= 1.0f && v_min >= 0.0f && std::strstr(format, "%%") != nullptr);
        const bool is_in_off_detente = eff_off_detente && (*p_value <= v_off);
        if (!(flags & ImGuiKnobFlags_NoValueText)) {
            if (is_in_off_detente) {
                ImFormatString(val_buf, sizeof(val_buf), "OFF");
            } else if (format && format[0]) {
                float display_val = scale_pct_fmt ? (*p_value * 100.0f) : *p_value;
                ImFormatString(val_buf, sizeof(val_buf), format, display_val);
            }
        }
        const bool has_val_text = (val_buf[0] != '\0');
        ImVec2 val_size = has_val_text ? CalcTextSize(val_buf, nullptr, true) : ImVec2(0.0f, 0.0f);
        ImVec2 label_size = has_label ? CalcTextSize(label, text_end, true) : ImVec2(0.0f, 0.0f);

        // Compute layout dimensions: Stacked (Avionics Unit) vs. Inline (Side-by-Side)
        const bool is_stacked = (flags & ImGuiKnobFlags_ValueBelow) != 0;
        float total_w = diameter;
        float total_h = diameter;
        ImVec2 pos = window->DC.CursorPos;

        if (is_stacked) {
            // Stabilize stacked width across full [v_min..v_max] and optional "OFF" text so
            // dial center X never jitters as *p_value transitions (e.g. "OFF" -> "9%" -> "100%").
            float max_val_w = val_size.x;
            if (!(flags & ImGuiKnobFlags_NoValueText)) {
                if (format && format[0]) {
                    char bound_buf[64];
                    const float disp_min = scale_pct_fmt ? (v_min * 100.0f) : v_min;
                    ImFormatString(bound_buf, sizeof(bound_buf), format, disp_min);
                    max_val_w = ImMax(max_val_w, CalcTextSize(bound_buf, nullptr, true).x);

                    const float disp_max = scale_pct_fmt ? (v_max * 100.0f) : v_max;
                    ImFormatString(bound_buf, sizeof(bound_buf), format, disp_max);
                    max_val_w = ImMax(max_val_w, CalcTextSize(bound_buf, nullptr, true).x);
                }
                if (eff_off_detente) {
                    max_val_w = ImMax(max_val_w, CalcTextSize("OFF", nullptr, true).x);
                }
            }

            total_w = ImMax(diameter, ImMax(max_val_w, label_size.x));

            // Honor explicit SetNextItemWidth() / PushItemWidth() (including negative fill widths in tables)
            // while preserving auto-width behavior when no explicit width is active.
            const bool has_next_w   = (Detail::GetNextItemDataFlags(g.NextItemData, 0) & ImGuiNextItemDataFlags_HasWidth) != 0;
            const bool has_pushed_w = (window->DC.ItemWidthStack.Size > 0);
            if (has_next_w || has_pushed_w) {
                const float req_w = CalcItemWidth();
                if (req_w > 0.0f) {
                    total_w = ImMax(total_w, req_w);
                }
            }

            total_h = diameter;
            if (has_label) total_h += label_size.y + style.ItemInnerSpacing.y;
            if (has_val_text) total_h += val_size.y + style.ItemInnerSpacing.y;
        } else {
            // Inline: [Knob] [Value] [Label]
            float text_area_w = 0.0f;
            if (has_val_text) text_area_w += val_size.x;
            if (has_label) text_area_w += (has_val_text ? style.ItemInnerSpacing.x : 0.0f) + label_size.x;
            if (text_area_w > 0.0f) total_w += style.ItemInnerSpacing.x + text_area_w;
            total_h = ImMax(diameter, ImMax(val_size.y, label_size.y));
        }

        const ImRect bb(pos, ImVec2(pos.x + total_w, pos.y + total_h));
        ItemSize(bb, style.FramePadding.y);
        if (!ItemAdd(bb, id)) return false;

        // Center coordinates of the circular knob dial
        ImVec2 center;
        if (is_stacked) {
            float cur_y = pos.y;
            if (has_label) cur_y += label_size.y + style.ItemInnerSpacing.y;
            center = ImVec2(pos.x + total_w * 0.5f, cur_y + radius);
        } else {
            center = ImVec2(pos.x + radius, pos.y + total_h * 0.5f);
        }

        // Compute label hit-test rect with +-3px vertical forgiveness for oblique VR / mouse clicks
        // (clamped cleanly above the circular dial top edge in stacked mode so it never steals dial grabs)
        ImRect label_rect(ImVec2(0.0f, 0.0f), ImVec2(0.0f, 0.0f));
        if (has_label) {
            if (is_stacked) {
                float label_x = pos.x + (total_w - label_size.x) * 0.5f;
                label_rect = ImRect(ImVec2(label_x, pos.y - 3.0f),
                                    ImVec2(label_x + label_size.x, ImMin(pos.y + label_size.y + 3.0f, center.y - radius)));
            } else {
                float label_x = pos.x + diameter + style.ItemInnerSpacing.x;
                if (has_val_text) label_x += val_size.x + style.ItemInnerSpacing.x;
                float label_y = pos.y + (total_h - ImMax(val_size.y, label_size.y)) * 0.5f;
                label_rect = ImRect(ImVec2(label_x, label_y - 3.0f),
                                    ImVec2(label_x + label_size.x, label_y + label_size.y + 3.0f));
            }
        }

        // Interaction behavior
        bool hovered = false, held = false;
        ButtonBehavior(bb, id, &hovered, &held, ImGuiButtonFlags_None);

        ImGuiStorage* storage = window->DC.StateStorage;
        const ImGuiID storage_key_was_min       = id + 0x1000;
        const ImGuiID storage_key_label_press   = id + 0x1001;
        const ImGuiID storage_key_dblclick_lock = id + 0x1002;

        const bool label_hovered = hovered && has_label && label_rect.Contains(g.IO.MousePos);
        if (hovered && IsMouseClicked(0)) {
            storage->SetBool(storage_key_label_press, label_hovered);
        } else if (!held) {
            storage->SetBool(storage_key_label_press, false);
        }
        if (!held) {
            storage->SetBool(storage_key_dblclick_lock, false);
        }
        const bool press_started_on_label = held && storage->GetBool(storage_key_label_press, false);
        const bool dial_held              = held && !press_started_on_label;
        const bool dblclick_locked        = storage->GetBool(storage_key_dblclick_lock, false);
        const bool dragging_dial          = dial_held && !dblclick_locked && IsMouseDragging(0, 3.0f);

        // Mouse cursor affordance: Hand over label text (tooltip toggle), ResizeEW (<-->) over dial
        if (label_hovered && !dial_held) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        } else if (hovered && !(flags & ImGuiKnobFlags_NoInput)) {
            if (flags & ImGuiKnobFlags_CursorHand) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            } else {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeEW);
            }
        }

        // Value Step calculation
        if (wheel_step <= 0.0f) {
            wheel_step = (v_max - v_min) * 0.02f; // Default 2% per scroll notch
            if (wheel_step <= 0.0f) wheel_step = 0.01f;
        }

        bool value_changed = false;
        bool input_interacted = false;
        bool wheel_interacted = false;

        // ---------------------------------------------------------------------
        // Input Handling: Mouse Wheel & Drag
        // ---------------------------------------------------------------------
        if (!(flags & ImGuiKnobFlags_NoInput)) {
            float step_delta = 0.0f;

            // 1. Mouse Wheel (dial/value area only; label passes wheel through)
            if (hovered && !label_hovered) {
                float wheel = Detail::GetKnobMouseWheel(id, true);
                if (wheel != 0.0f) {
                    input_interacted = true;
                    wheel_interacted = true;
                    float speed_mult = 1.0f;
                    if (g.IO.KeyShift || g.IO.KeyAlt) speed_mult = 0.25f; // Shift / Opt = fine adjustment
                    if (g.IO.KeyCtrl || g.IO.KeySuper) speed_mult = 4.0f; // Ctrl / Cmd  = coarse adjustment
                    step_delta += wheel * wheel_step * speed_mult;
                }
            }

            // 2. Mouse Drag (Vertical or Horizontal Scrub)
            if (dragging_dial) {
                float drag_dy = -g.IO.MouseDelta.y; // Standard ImGui drag: up = increase
                if (std::abs(g.IO.MouseDelta.x) > std::abs(g.IO.MouseDelta.y)) {
                    drag_dy = g.IO.MouseDelta.x;   // Right = increase
                }
                if (drag_dy != 0.0f) {
                    input_interacted = true;
                    float speed_mult = 1.0f;
                    if (g.IO.KeyShift || g.IO.KeyAlt) speed_mult = 0.1f;  // Shift / Opt = fine precision
                    if (g.IO.KeyCtrl || g.IO.KeySuper) speed_mult = 2.0f; // Ctrl / Cmd  = coarse scrub
                    float drag_sens = (v_max - v_min) / 120.0f;
                    step_delta += drag_dy * drag_sens * speed_mult;
                }
            }

            // 3. Double-Click to Reset / Toggle Detente (dial/value area only)
            if (hovered && !label_hovered && IsMouseDoubleClicked(0)) {
                input_interacted = true;
                storage->SetBool(storage_key_dblclick_lock, true);
                if (eff_off_detente) {
                    if (*p_value <= v_off) {
                        *p_value = v_default; // Snap to calibrated default from OFF
                    } else if (std::abs(*p_value - v_default) < 0.001f) {
                        *p_value = v_off;     // Snap to OFF if already at default
                    } else {
                        *p_value = v_default;
                    }
                } else {
                    *p_value = v_default;
                }
                value_changed = true;
                step_delta = 0.0f;
            }

            // -----------------------------------------------------------------
            // Two-Step Detente State Engine
            // -----------------------------------------------------------------
            if (step_delta != 0.0f) {
                bool was_at_min = storage->GetBool(storage_key_was_min, false);

                if (step_delta > 0.0f) {
                    // Clockwise rotation (Brightening / Incrementing)
                    if (eff_off_detente && *p_value <= v_off) {
                        // First upward step clicks directly out of OFF to minimum active!
                        *p_value = v_min;
                        storage->SetBool(storage_key_was_min, true);
                        value_changed = true;
                    } else {
                        float new_val = *p_value + step_delta;
                        if (new_val > v_max) new_val = v_max;
                        if (new_val != *p_value) {
                            *p_value = new_val;
                            value_changed = true;
                        }
                        storage->SetBool(storage_key_was_min, false);
                    }
                } else {
                    // Counter-Clockwise rotation (Dimming / Decrementing)
                    if (eff_off_detente) {
                        if (*p_value <= v_off) {
                            // Already OFF, keep in detente
                        } else if (*p_value <= v_min + 0.0001f) {
                            if (was_at_min) {
                                // Deliberate second step past the stop snaps into OFF!
                                *p_value = v_off;
                                storage->SetBool(storage_key_was_min, false);
                                value_changed = true;
                            } else {
                                // First downward click stops firmly at minimum active
                                *p_value = v_min;
                                storage->SetBool(storage_key_was_min, true);
                                value_changed = true;
                            }
                        } else {
                            float new_val = *p_value + step_delta;
                            if (new_val <= v_min) {
                                // Stop at minimum active; do NOT snap directly to OFF
                                new_val = v_min;
                                storage->SetBool(storage_key_was_min, true);
                            } else {
                                storage->SetBool(storage_key_was_min, false);
                            }
                            if (new_val != *p_value) {
                                *p_value = new_val;
                                value_changed = true;
                            }
                        }
                    } else {
                        // Standard clamp at minimum
                        float new_val = *p_value + step_delta;
                        if (new_val < v_min) new_val = v_min;
                        if (new_val != *p_value) {
                            *p_value = new_val;
                            value_changed = true;
                        }
                    }
                }
            }
        }

        // ---------------------------------------------------------------------
        // Graphics Rendering (ImDrawList)
        // ---------------------------------------------------------------------
        ImDrawList* draw_list = window->DrawList;
        const float track_thickness = ImMax(2.0f, radius * 0.16f);
        const float track_radius    = radius - track_thickness * 0.5f;
        const float hub_radius      = radius * 0.68f;

        // Compute Needle/Pip Angle
        float current_angle = kMinAngleActive;
        if (eff_off_detente && *p_value <= v_off) {
            current_angle = kOffAngle;
        } else {
            float frac = 0.0f;
            if (v_max > v_min) {
                frac = ImClamp((*p_value - v_min) / (v_max - v_min), 0.0f, 1.0f);
            }
            current_angle = kMinAngleActive + frac * (kMaxAngle - kMinAngleActive);
        }

        // 1. Background Arc Track (Full active sweep range)
        ImU32 track_bg_col = GetColorU32(ImGuiCol_FrameBg);
        draw_list->PathClear();
        draw_list->PathArcTo(center, track_radius, kMinAngleActive, kMaxAngle, 32);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        draw_list->PathStroke(track_bg_col, track_thickness, false);
#else
        draw_list->PathStroke(track_bg_col, false, track_thickness);
#endif

        // 2. Active Value Arc
        if (!is_in_off_detente && current_angle > kMinAngleActive) {
            ImU32 active_arc_col = GetColorU32(hovered ? ImGuiCol_SliderGrabActive : ImGuiCol_SliderGrab);
            if ((active_arc_col & 0xFF000000) == 0) {
                active_arc_col = GetColorU32(ImGuiCol_CheckMark);
            }
            draw_list->PathClear();
            draw_list->PathArcTo(center, track_radius, kMinAngleActive, current_angle, 32);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(active_arc_col, track_thickness, false);
#else
            draw_list->PathStroke(active_arc_col, false, track_thickness);
#endif
        }

        // 3. Detente Station Markings (OFF Notch & Graduation Ticks)
        auto stroke_knob_line = [&](const ImVec2& p1, const ImVec2& p2, ImU32 col, float thickness) {
            draw_list->PathClear();
            draw_list->PathLineTo(p1);
            draw_list->PathLineTo(p2);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            draw_list->PathStroke(col, thickness, 0);
#else
            draw_list->PathStroke(col, 0, thickness);
#endif
        };

        if (eff_off_detente) {
            ImVec2 off_p1(center.x + std::cos(kOffAngle) * (track_radius - track_thickness * 0.5f),
                          center.y + std::sin(kOffAngle) * (track_radius - track_thickness * 0.5f));
            ImVec2 off_p2(center.x + std::cos(kOffAngle) * (track_radius + track_thickness * 0.5f + 1.5f),
                          center.y + std::sin(kOffAngle) * (track_radius + track_thickness * 0.5f + 1.5f));
            ImU32 off_tick_col = is_in_off_detente ? IM_COL32(230, 126, 34, 255) : GetColorU32(ImGuiCol_TextDisabled);
            stroke_knob_line(off_p1, off_p2, off_tick_col, 1.5f);
        }

        if (flags & ImGuiKnobFlags_ShowTicks) {
            for (int t = 0; t <= 4; ++t) {
                float tick_frac = t / 4.0f;
                float tick_angle = kMinAngleActive + tick_frac * (kMaxAngle - kMinAngleActive);
                ImVec2 t1(center.x + std::cos(tick_angle) * (track_radius + track_thickness * 0.5f + 1.0f),
                          center.y + std::sin(tick_angle) * (track_radius + track_thickness * 0.5f + 1.0f));
                ImVec2 t2(center.x + std::cos(tick_angle) * (track_radius + track_thickness * 0.5f + 3.5f),
                          center.y + std::sin(tick_angle) * (track_radius + track_thickness * 0.5f + 3.5f));
                stroke_knob_line(t1, t2, GetColorU32(ImGuiCol_Border), 1.0f);
            }
        }

        // 4. Central Solid 3D Knob Hub / Cap
        ImU32 hub_shadow_col = IM_COL32(0, 0, 0, 120);
        draw_list->AddCircleFilled(ImVec2(center.x + 1.0f, center.y + 1.5f), hub_radius, hub_shadow_col, 32);

        ImU32 hub_body_col = GetColorU32(held ? ImGuiCol_ButtonActive : (hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button));
        draw_list->AddCircleFilled(center, hub_radius, hub_body_col, 32);

        ImU32 rim_col = GetColorU32(ImGuiCol_Border);
        draw_list->AddCircle(center, hub_radius, rim_col, 32, 1.0f);

        // 5. Index Pointer Pip / Radial Needle Line
        float needle_start = hub_radius * 0.35f;
        float needle_end   = hub_radius * 0.85f;
        ImVec2 np1(center.x + std::cos(current_angle) * needle_start,
                   center.y + std::sin(current_angle) * needle_start);
        ImVec2 np2(center.x + std::cos(current_angle) * needle_end,
                   center.y + std::sin(current_angle) * needle_end);

        ImU32 needle_col = IM_COL32(255, 255, 255, 255);
        if (is_in_off_detente) {
            needle_col = IM_COL32(230, 126, 34, 230);
        } else if (dragging_dial) {
            needle_col = GetColorU32(ImGuiCol_SliderGrabActive);
        }
        stroke_knob_line(np1, np2, needle_col, ImMax(1.5f, radius * 0.12f));

        draw_list->AddCircleFilled(center, ImMax(1.5f, hub_radius * 0.20f), needle_col, 16);

        // ---------------------------------------------------------------------
        // Text Rendering: Labels & Formatted Value Readouts
        // ---------------------------------------------------------------------
        if (is_stacked) {
            float cur_y = pos.y;
            if (has_label) {
                float label_x = pos.x + (total_w - label_size.x) * 0.5f;
                RenderText(ImVec2(label_x, cur_y), label, text_end);
                cur_y += label_size.y + style.ItemInnerSpacing.y;
            }
            cur_y += diameter + style.ItemInnerSpacing.y;
            if (has_val_text) {
                float val_x = pos.x + (total_w - val_size.x) * 0.5f;
                ImU32 text_col = is_in_off_detente ? IM_COL32(230, 126, 34, 255) : GetColorU32(ImGuiCol_Text);
                PushStyleColor(ImGuiCol_Text, text_col);
                RenderText(ImVec2(val_x, cur_y), val_buf);
                PopStyleColor();
            }
        } else {
            float text_x = pos.x + diameter + style.ItemInnerSpacing.x;
            float text_y = pos.y + (total_h - ImMax(val_size.y, label_size.y)) * 0.5f;

            if (has_val_text) {
                ImU32 text_col = is_in_off_detente ? IM_COL32(230, 126, 34, 255) : GetColorU32(ImGuiCol_Text);
                PushStyleColor(ImGuiCol_Text, text_col);
                RenderText(ImVec2(text_x, text_y), val_buf);
                PopStyleColor();
                text_x += val_size.x + style.ItemInnerSpacing.x;
            }

            if (has_label) {
                RenderText(ImVec2(text_x, text_y), label, text_end);
            }
        }

        if (label_hovered && !dial_held && !input_interacted) {
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
            Detail::RegisterItemTooltipToggle(true);
#endif
        }

        if (out_is_active)    *out_is_active = dial_held;
        if (out_is_hovered)   *out_is_hovered = hovered;
        if (out_is_scrolling) *out_is_scrolling = wheel_interacted;

        // Active interaction suppresses tooltips and isolates hover
        if (input_interacted || dial_held) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted(id);
#endif
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        }

        return value_changed;
    }

    // -------------------------------------------------------------------------
    // 2. Convenience Wrappers & Avionics Aliases
    // -------------------------------------------------------------------------

    inline IMGUI_API bool Knob(const char* label,
                               float* p_value,
                               float v_min = 0.0f,
                               float v_max = 1.0f,
                               const char* format = "%.2f",
                               float radius = 0.0f,
                               float wheel_step = 0.0f,
                               ImGuiKnobFlags flags = ImGuiKnobFlags_None)
    {
        return KnobEx(label, p_value, v_min, v_max, v_min, format, radius, wheel_step, false, 0.0f, flags);
    }

    inline IMGUI_API bool DimmerKnob(const char* label,
                                     float* p_value,
                                     float v_min_active = 0.05f,
                                     float v_max = 1.0f,
                                     float v_default = 1.0f,
                                     const char* format = "%.0f%%",
                                     float radius = 0.0f,
                                     float wheel_step = 0.02f,
                                     bool has_off_detente = true,
                                     float v_off = 0.0f,
                                     ImGuiKnobFlags flags = ImGuiKnobFlags_None)
    {
        return KnobEx(label, p_value, v_min_active, v_max, v_default, format, radius, wheel_step, has_off_detente, v_off, flags);
    }

    inline IMGUI_API bool RotaryDial(const char* label,
                                     float* p_value,
                                     float v_min = 0.0f,
                                     float v_max = 1.0f,
                                     const char* format = "%.2f",
                                     float radius = 0.0f,
                                     float wheel_step = 0.0f,
                                     ImGuiKnobFlags flags = ImGuiKnobFlags_None)
    {
        return Knob(label, p_value, v_min, v_max, format, radius, wheel_step, flags);
    }

    inline IMGUI_API bool KnobPercent(const char* label,
                                      float* p_value,
                                      float v_default = 1.0f,
                                      float v_min = 0.0f,
                                      float v_max = 1.0f,
                                      const char* format = "%.0f%%",
                                      float radius = 0.0f,
                                      float wheel_step = 0.01f)
    {
        return KnobEx(label, p_value, v_min, v_max, v_default, format, radius, wheel_step, false, 0.0f, ImGuiKnobFlags_None);
    }

    // -------------------------------------------------------------------------
    // 3. Composite Rotary Knob with 1-Click Vector Reset & Undo (↺/↻)
    // -------------------------------------------------------------------------
    inline IMGUI_API bool KnobWithReset(const char* label,
                                        float* p_value,
                                        float v_default,
                                        float v_min,
                                        float v_max,
                                        const char* format = "%.2f",
                                        float radius = 0.0f,
                                        float wheel_step = 0.0f,
                                        const char* reset_tooltip = nullptr,
                                        ImGuiKnobFlags flags = ImGuiKnobFlags_None,
                                        float* v_last = nullptr)
    {
        (void)reset_tooltip;
        (void)v_last;
        ImGuiWindow* window = GetCurrentWindow();
        ImGuiContext& g = *GImGui;
        ImGuiID group_id = window->GetID(label);

        BeginGroup();
        PushID(label);

        const float start_local_y = GetCursorPosY();
        float knob_radius = (radius <= 0.0f) ? (GetFrameHeight() * 0.75f) : radius;
        knob_radius = ImMax(8.0f, knob_radius);
        const float knob_diameter = knob_radius * 2.0f;

        const char* id_pos = std::strstr(label, "##");
        bool has_label = (id_pos != label) && (label[0] != '\0');

        // Capture pre-interaction wheel clicks before KnobEx consumes them:
        ImGuiIO& io = GetIO();
        float pre_wheel = (io.MouseWheel != 0.0f) ? io.MouseWheel : io.MouseWheelH;

        bool knob_active = false;
        bool knob_hovered = false;
        bool is_scrolling = false;

        // Draw knob + formatted value readout, suppressing label inside KnobEx
        // so the reset button [↺] sits immediately between value and label text:
        bool changed = KnobEx("##knob", p_value, v_min, v_max, v_default, format, radius, wheel_step, false, 0.0f, flags,
                              &knob_active, &knob_hovered, &is_scrolling);
        if (!knob_active && (g.ActiveId != 0 && g.ActiveId == window->GetID("##knob"))) {
            knob_active = true;
        }
        if (!is_scrolling && pre_wheel != 0.0f && knob_hovered) {
            is_scrolling = true;
        }

        bool reset_hovered = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_RESET_BUTTON) && !defined(CONTRIB_DISABLE_RESET_BUTTON)
        const float kEps = 0.0001f;
        ImGuiID undo_id = GetID("##reset_undo");
        if (changed && std::abs(*p_value - v_default) <= kEps) {
            WheelSliderDetail::ClearFloatUndo(undo_id, v_default, v_last);
        }

        SameLine(0.0f, GetStyle().ItemInnerSpacing.x);
        float btn_size = GetFrameHeight();
        if (knob_diameter > btn_size) {
            SetCursorPosY(start_local_y + (knob_diameter - btn_size) * 0.5f);
        }
        bool is_modified = std::abs(*p_value - v_default) > kEps;
        float restore_val = v_default;
        bool can_restore = !is_modified && WheelSliderDetail::ResolveFloatUndo(undo_id, *p_value, v_default, kEps, v_last, &restore_val);

        char reset_id[64];
        ImFormatString(reset_id, sizeof(reset_id), "##reset_%s", label);
        if (ResetButton(reset_id, is_modified, 0.0f, false, nullptr, can_restore)) {
            if (is_modified) {
                WheelSliderDetail::RecordFloatReset(undo_id, *p_value, v_last);
                *p_value = v_default;
                changed = true;
            } else if (can_restore) {
                float lower = (std::min)(v_min, v_max);
                float upper = (std::max)(v_min, v_max);
                *p_value = (lower < upper) ? WheelSliderDetail::Clamp(restore_val, lower, upper) : lower;
                changed = true;
            }
        }
        reset_hovered = IsItemHovered();

        const bool scale_pct_disp = (v_max <= 1.0f && v_min >= 0.0f && std::strstr(format, "%%") != nullptr);
        char default_buf[256];
        char val_str[64];
        float display_def = scale_pct_disp ? (v_default * 100.0f) : v_default;
        ImFormatString(val_str, sizeof(val_str), format, display_def);
        if (is_modified) {
            if (reset_tooltip && reset_tooltip[0] != '\0') {
                ImFormatString(default_buf, sizeof(default_buf), "%s", reset_tooltip);
            } else {
                ImFormatString(default_buf, sizeof(default_buf), "Click to revert to default (%s).", val_str);
            }
        } else if (can_restore) {
            char prev_str[64];
            float display_prev = scale_pct_disp ? (restore_val * 100.0f) : restore_val;
            ImFormatString(prev_str, sizeof(prev_str), format, display_prev);
            ImFormatString(default_buf, sizeof(default_buf), "At default (%s). Click to restore previous (%s).", val_str, prev_str);
        } else {
            ImFormatString(default_buf, sizeof(default_buf), "Already at default (%s).", val_str);
        }

#if defined(IMGUI_MARKDOWN_EXT_H) && defined(IMGUI_TOOLTIP_EXT_H)
        {
            TimedTooltip::Detail::ScopedDefaultTooltip default_scope(!(is_modified && reset_tooltip && reset_tooltip[0] != '\0'));
            TimedTooltip::TextMD("%s", default_buf);
        }
#elif defined(IMGUI_TOOLTIP_EXT_H)
        {
            TimedTooltip::Detail::ScopedDefaultTooltip default_scope(!(is_modified && reset_tooltip && reset_tooltip[0] != '\0'));
            TimedTooltip::Text("%s", default_buf);
        }
#else
        // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
        (void)reset_hovered;
#endif
#endif

        bool label_hovered = false;
        if (has_label) {
            SameLine(0.0f, GetStyle().ItemInnerSpacing.x);
            float font_size = GetFontSize();
            float target_y = (knob_diameter > font_size)
                ? (start_local_y + (knob_diameter - font_size) * 0.5f)
                : start_local_y;
            // TextEx internally adds window->DC.CurrLineTextBaseOffset (set by ResetButton frame padding);
            // subtract it so the label aligns with the exact pixel equator of the knob value readout:
            SetCursorPosY(target_y - window->DC.CurrLineTextBaseOffset);
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered && !knob_active && !is_scrolling) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        PopID();
        EndGroup();
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18400
        if (g.CurrentWindow)
            g.CurrentWindow->DC.LastItemId = group_id;
#else
        g.LastItemData.ID = group_id;
#endif

        if (label_hovered && !reset_hovered && !knob_active && !is_scrolling) {
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
            Detail::RegisterItemTooltipToggle(true);
#endif
        }

        if (knob_active || is_scrolling || changed) {
#if defined(IMGUI_TOOLTIP_EXT_H)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
        }

        if (reset_hovered || knob_active || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        }
        return changed;
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_KNOBS_H
#endif // Collision guards
