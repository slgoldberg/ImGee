// ============================================================================
// ImGui Contrib Widgets: ToggleButton & ToggleButtons (imgui_toggle_buttons.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Modern binary toggle controls for Dear ImGui:
// 1. ImGui::ToggleButton: Animated pill toggle switch with sliding circle thumb
//    (iOS / Material design style) and automatic hand cursor on hover.
// 2. ImGui::ToggleButtons: Segmented dual-button pair for explicit binary states.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && \
    !defined(IMGEE_DISABLE_TOGGLE_BUTTON) && \
    !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS) && \
    !defined(CONTRIB_DISABLE_TOGGLE_BUTTON) && \
    !defined(IMGUI_CONTRIB_DISABLE_TOGGLE_BUTTONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_TOGGLE_BUTTON) && \
    !defined(IMGUI_DISABLE_CONTRIB_TOGGLE_BUTTONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_TOGGLE_BUTTON) && \
    !defined(IMGUI_DISABLE_TOGGLE_BUTTONS) && \
    !defined(IMGUI_DISABLE_TOGGLE_BUTTON) && \
    !defined(IMGUI_DISABLE_EXTRA_TOGGLE_BUTTONS) && \
    !defined(IMGUI_DISABLE_EXTRA_TOGGLE_BUTTON)
#ifndef IMGUI_TOGGLE_BUTTONS_H
#define IMGUI_TOGGLE_BUTTONS_H
#define IMGUI_EXTRA_TOGGLE_BUTTON_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#include <algorithm>
#include <cstring>
#include <cmath>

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

#if !defined(IMGUI_FONT_ROLES_H) && \
    !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_TYPOGRAPHY) && \
    !defined(CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_CONTRIB_DISABLE_TYPOGRAPHY) && \
    !defined(IMGUI_DISABLE_TYPOGRAPHY) && \
    defined(__has_include)
    #if __has_include("../extensions/Typography/imgui_font_roles.h")
        #include "../extensions/Typography/imgui_font_roles.h"
    #elif __has_include("imgui_font_roles.h")
        #include "imgui_font_roles.h"
    #endif
#endif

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

#ifndef IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR
#define IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR ImGuiMouseCursor_Hand
#endif

#ifndef IMGUI_EXTRA_TOGGLE_DEFAULT_SCALE
#define IMGUI_EXTRA_TOGGLE_DEFAULT_SCALE 0.78f
#endif

// ============================================================================
// Automatic Mouse-Wheel Defeat on Vertically Scrollable Viewports
// ----------------------------------------------------------------------------
// In windows or child panels with active vertical scrolling (ScrollMax.y > 0),
// spinning the mouse wheel to scroll through content can inadvertently adjust
// controls if the cursor passes over a wheel-enabled widget. To prevent this,
// discrete widgets automatically refuse wheel inputs and suppress custom cursors
// when the viewport is scrollable, giving Dear ImGui's window scrolling priority.
// Opt-out compile-time: #define CONTRIB_DISABLE_MOUSE_WHEEL_SCROLL_DEFEAT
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

namespace ImGui {

    namespace ToggleButtonDetail {
        using Contrib::IsCurrentWindowScrollableY;

        struct ToggleConfig {
            float scale = IMGUI_EXTRA_TOGGLE_DEFAULT_SCALE;
            ImU32 col_on = 0;
            ImU32 col_off = 0;
            ImU32 col_thumb = 0;
        };

        inline ToggleConfig& GetToggleConfig() {
            static ToggleConfig s_Cfg;
            return s_Cfg;
        }

        inline float ConsumeMouseWheel(ImGuiID widget_id = 0)
        {
#if defined(IMGEE_DISABLE_TOGGLE_MOUSE_WHEEL) || \
    defined(CONTRIB_DISABLE_TOGGLE_MOUSE_WHEEL) || \
    defined(IMGUI_CONTRIB_DISABLE_TOGGLE_MOUSE_WHEEL) || \
    defined(IMGUI_DISABLE_CONTRIB_TOGGLE_MOUSE_WHEEL) || \
    defined(IMGUI_DISABLE_TOGGLE_MOUSE_WHEEL) || \
    defined(IMGUI_DISABLE_EXTRA_TOGGLE_MOUSE_WHEEL)
            (void)widget_id;
            return 0.0f;
#else
            if (IsCurrentWindowScrollableY()) return 0.0f;
            ImGui::Detail::MarkWheelWidgetHovered();
            return ImGui::Detail::ConsumeLockedMouseWheel(widget_id);
#endif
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

        inline float Clamp01(float v) {
            return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
        }

        inline const char* FindVisibleTextEnd(const char* text) {
            if (!text) return nullptr;
            const char* p = text;
            while (*p) {
                if (p[0] == '#' && p[1] == '#') {
                    return p;
                }
                ++p;
            }
            return p;
        }

        inline float CalcColorChroma(const ImVec4& c) {
            const float mx = (std::max)(c.x, (std::max)(c.y, c.z));
            const float mn = (std::min)(c.x, (std::min)(c.y, c.z));
            return mx - mn;
        }

        inline float CalcColorSaturation(const ImVec4& c) {
            const float mx = (std::max)(c.x, (std::max)(c.y, c.z));
            const float mn = (std::min)(c.x, (std::min)(c.y, c.z));
            return (mx > 1e-4f) ? ((mx - mn) / mx) : 0.0f;
        }

        inline float SrgbChannelToLinear(float c) {
            const float cl = Clamp01(c);
            return (cl <= 0.04045f) ? (cl / 12.92f) : std::pow((cl + 0.055f) / 1.055f, 2.4f);
        }

        inline float CalcRelativeLuminance(const ImVec4& c) {
            return 0.2126f * SrgbChannelToLinear(c.x)
                 + 0.7152f * SrgbChannelToLinear(c.y)
                 + 0.0722f * SrgbChannelToLinear(c.z);
        }

        inline bool IsLightThemeStyle(const ImGuiStyle& style) {
            const ImVec4& bg = style.Colors[ImGuiCol_WindowBg];
            return (0.299f * bg.x + 0.587f * bg.y + 0.114f * bg.z) > 0.55f;
        }

        inline ImVec4 ShiftColorBrightness(const ImVec4& c, float delta) {
            return ImVec4(
                Clamp01(c.x + delta),
                Clamp01(c.y + delta),
                Clamp01(c.z + delta),
                c.w);
        }

        // Theme-aware high-contrast selected segment accent fill:
        // Uses ImGuiCol_CheckMark or ImGuiCol_SliderGrabActive when chromatic
        // (preserving warm amber on Rusty, royal blue on Paper Light, indigo on Classic,
        // ImGui blue on Dark/Light) and falls back to crisp cobalt on monochrome themes
        // such as Charcoal Slate.
        inline ImVec4 ResolveSegmentedAccentFill(const ImGuiStyle& style, bool is_light_theme) {
            const ImVec4 candidates[2] = {
                style.Colors[ImGuiCol_CheckMark],
                style.Colors[ImGuiCol_SliderGrabActive]
            };
            for (int i = 0; i < 2; ++i) {
                const ImVec4& c = candidates[i];
                if (c.w >= 0.40f && CalcColorChroma(c) >= 0.20f && CalcColorSaturation(c) >= 0.25f) {
                    return ImVec4(Clamp01(c.x), Clamp01(c.y), Clamp01(c.z), 1.0f);
                }
            }
            return is_light_theme
                ? ImVec4(0.14f, 0.45f, 0.86f, 1.0f)
                : ImVec4(0.17f, 0.45f, 0.84f, 1.0f);
        }

        // Strict relative-luminance contrast foreground ink for the selected segment fill.
        inline ImVec4 ResolveContrastTextColor(const ImVec4& fill_bg) {
            const float lum = CalcRelativeLuminance(fill_bg);
            return (lum > 0.34f)
                ? ImVec4(0.10f, 0.09f, 0.08f, 1.0f)
                : ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
        }

        inline void AddRectCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                  ImU32 col, float rounding, float thickness) {
            if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->AddRect(p_min, p_max, col, rounding, thickness, ImDrawFlags_RoundCornersAll);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->AddRect(p_min, p_max, col, rounding, ImDrawFlags_RoundCornersAll, thickness);
#else
            dl->AddRect(p_min, p_max, col, rounding, ImDrawCornerFlags_All, thickness);
#endif
        }

        inline void AddRectFilledLeftCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                            ImU32 col, float rounding) {
            if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawFlags_RoundCornersLeft);
#else
            dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawCornerFlags_Left);
#endif
        }

        inline void AddRectFilledRightCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max,
                                             ImU32 col, float rounding) {
            if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18200)
            dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawFlags_RoundCornersRight);
#else
            dl->AddRectFilled(p_min, p_max, col, rounding, ImDrawCornerFlags_Right);
#endif
        }
    } // namespace ToggleButtonDetail

    inline void SetDefaultToggleButtonScale(float scale) {
        ToggleButtonDetail::GetToggleConfig().scale = scale;
    }

    inline void SetDefaultToggleButtonColors(ImU32 col_on = 0, ImU32 col_off = 0, ImU32 col_thumb = 0) {
        ToggleButtonDetail::ToggleConfig& cfg = ToggleButtonDetail::GetToggleConfig();
        cfg.col_on = col_on;
        cfg.col_off = col_off;
        cfg.col_thumb = col_thumb;
    }

    inline void SetDefaultToggleButtonColors(const ImVec4& col_on,
                                             const ImVec4& col_off = ImVec4(0, 0, 0, 0),
                                             const ImVec4& col_thumb = ImVec4(0, 0, 0, 0)) {
        SetDefaultToggleButtonColors(
            ColorConvertFloat4ToU32(col_on),
            (col_off.w > 0.0f || col_off.x > 0.0f || col_off.y > 0.0f || col_off.z > 0.0f) ? ColorConvertFloat4ToU32(col_off) : 0,
            (col_thumb.w > 0.0f || col_thumb.x > 0.0f || col_thumb.y > 0.0f || col_thumb.z > 0.0f) ? ColorConvertFloat4ToU32(col_thumb) : 0
        );
    }

    // -------------------------------------------------------------------------
    // 1. Animated Toggle Switch (Pill Track + Sliding Thumb)
    // -------------------------------------------------------------------------
    // Renders a smooth, resolution-independent toggle pill.
    // If 'label' contains visible text before '##', the label is drawn to the
    // right of the toggle switch inside one unified hitbox (pill + gap + label),
    // matching standard ImGui::Checkbox semantics with zero dead zone between
    // the pill and its label. Clicking or spinning the mouse wheel anywhere
    // over the control toggles/clamps cleanly between Off (wheel down/left)
    // and On (wheel up/right) without wrapping.
    // Optional 'item_tooltips' (2-element array: { off_tooltip, on_tooltip })
    // automatically displays the tooltip for the active state.
    inline IMGUI_API bool ToggleButton(const char* label,
                                       bool* v,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       const char* const item_tooltips[] = nullptr,
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        if (!v || !label) return false;

        ImVec2 p = GetCursorScreenPos();
        ImDrawList* draw_list = GetWindowDrawList();
        const ImGuiStyle& style = GetStyle();

        // Proportional sizing: derived from ambient font size so the switch is visibly
        // smaller than the text height (like native hardware indicators), centered in the frame:
        float frame_h = GetFrameHeight();
        float font_size = GetFontSize();
        float scale_mult = (size_arg.y > 0.0f) ? 1.0f : ToggleButtonDetail::GetToggleConfig().scale;
        if (scale_mult <= 0.0f) scale_mult = 0.78f;

        float height = (size_arg.y > 0.0f) ? size_arg.y : std::floor(font_size * scale_mult + 0.5f);
        float width  = (size_arg.x > 0.0f) ? size_arg.x : std::floor(height * 1.90f + 0.5f);
        float radius = height * 0.5f;

        // Line-level vertical centering so the switch perfectly balances with text baseline:
        float line_h = (size_arg.y > 0.0f) ? (std::max)(size_arg.y, frame_h) : frame_h;
        float y_offset = std::floor((line_h - height) * 0.5f + 0.5f);

        const char* id_pos = std::strstr(label, "##");
        const bool has_visible_text = (id_pos != label) && (label[0] != '\0');
        const ImVec2 label_size = has_visible_text ? CalcTextSize(label, id_pos) : ImVec2(0.0f, 0.0f);
        const float total_w = has_visible_text ? (width + style.ItemInnerSpacing.x + label_size.x) : width;

        ImVec2 pill_min = ImVec2(p.x, p.y + y_offset);
        ImVec2 pill_max = ImVec2(p.x + width, pill_min.y + height);

        // Single unified InvisibleButton covering pill + gap + label (matching ImGui::Checkbox
        // single-rect hitbox semantics, eliminating the dead gap and keeping GetItemID() == GetID(label)):
        const char* btn_id = (label[0] != '\0') ? label : "##toggle_switch";
        bool changed = InvisibleButton(btn_id, ImVec2(total_w, line_h));
        const bool hovered = IsItemHovered();
        const bool held    = IsItemActive();

        PushID(label);
        ImGuiID off_tt_id = GetID("##tt_off");
        ImGuiID on_tt_id  = GetID("##tt_on");
        PopID();

        if (changed) {
            *v = !(*v);
        }

        const bool scroll_defeated = ToggleButtonDetail::IsCurrentWindowScrollableY();
        const ImGuiID id = GetID(label);

        bool is_scrolling = false;
        if (hovered) {
            if (!scroll_defeated && hover_cursor != ImGuiMouseCursor_None) {
                ImGui::Detail::SetActiveMouseCursor(hover_cursor);
            }
            if (allow_mouse_wheel && !scroll_defeated) {
                float wheel = ToggleButtonDetail::ConsumeMouseWheel(id);
                if (wheel != 0.0f) {
                    is_scrolling = true;
                    if (wheel > 0.0f && !(*v)) {
                        *v = true;
                        changed = true;
                    } else if (wheel < 0.0f && *v) {
                        *v = false;
                        changed = true;
                    }
                }
            }
        }

        // Animate sliding thumb smoothly between 0.0f (off) and 1.0f (on)
        ImGuiStorage* storage = GetStateStorage();
        float* p_t = storage ? storage->GetFloatRef(id, *v ? 1.0f : 0.0f) : nullptr;
        float target = *v ? 1.0f : 0.0f;
        if (p_t) {
            float speed = 12.0f; // animation rate
            float dt = GetIO().DeltaTime;
            if (*p_t < target) {
                *p_t = (std::min)(target, *p_t + speed * dt);
            } else if (*p_t > target) {
                *p_t = (std::max)(target, *p_t - speed * dt);
            }
        }
        float t = p_t ? *p_t : target;

        // Render Track (Pill Background)
        ImU32 cfg_col_on = ToggleButtonDetail::GetToggleConfig().col_on;
        ImU32 cfg_col_off = ToggleButtonDetail::GetToggleConfig().col_off;
        ImU32 cfg_col_thumb = ToggleButtonDetail::GetToggleConfig().col_thumb;

        // Ensure off-state track is always a distinct, visible pill even if FrameBg is transparent:
        ImVec4 col_off;
        if (cfg_col_off != 0) {
            col_off = ColorConvertU32ToFloat4(cfg_col_off);
        } else {
            ImVec4 bg = style.Colors[ImGuiCol_FrameBg];
            col_off = (bg.w >= 0.35f) ? bg : ImVec4(0.24f, 0.24f, 0.27f, 0.85f);
        }

        ImVec4 col_on;
        if (cfg_col_on != 0) {
            col_on = ColorConvertU32ToFloat4(cfg_col_on);
        }
#ifdef IMGUI_EXTRA_TOGGLE_ON_COLOR
        else {
            col_on = ColorConvertU32ToFloat4(IMGUI_EXTRA_TOGGLE_ON_COLOR);
        }
#else
        else {
            // Prefer theme's active button color (HILITE_COLOR), falling back to grab active or checkmark:
            col_on = style.Colors[ImGuiCol_ButtonActive];
            if (col_on.w <= 0.0f || (col_on.x == col_off.x && col_on.y == col_off.y && col_on.z == col_off.z)) {
                col_on = style.Colors[ImGuiCol_SliderGrabActive];
            }
            if (col_on.w <= 0.0f) {
                col_on = style.Colors[ImGuiCol_CheckMark];
            }
        }
#endif

        ImVec4 track_vec = ImVec4(
            col_off.x + (col_on.x - col_off.x) * t,
            col_off.y + (col_on.y - col_off.y) * t,
            col_off.z + (col_on.z - col_off.z) * t,
            col_off.w + (col_on.w - col_off.w) * t
        );
        ImU32 track_col = GetColorU32(track_vec);
        draw_list->AddRectFilled(pill_min, pill_max, track_col, radius);

        // Always render a subtle track boundary for clean definition on dark themes:
        ImU32 border_col = (style.FrameBorderSize > 0.0f) ? GetColorU32(ImGuiCol_Border) : IM_COL32(255, 255, 255, 35);
        draw_list->AddRect(pill_min, pill_max, border_col, radius);

        // Render Sliding Circular Thumb (Crisp white knob for high contrast on all themes)
        float thumb_radius = radius - 1.25f;
        if (thumb_radius < 2.0f) thumb_radius = 2.0f;
        float x_min = pill_min.x + radius;
        float x_max = pill_max.x - radius;
        float thumb_x = x_min + (x_max - x_min) * t;
        float thumb_y = pill_min.y + radius;

        ImU32 thumb_col;
        if (cfg_col_thumb != 0) {
            thumb_col = cfg_col_thumb;
        } else {
            // Solid bright white/silver knob matching standard iOS/Material switch design:
            thumb_col = held ? IM_COL32(220, 220, 225, 255) : IM_COL32(250, 250, 252, 255);
        }
        draw_list->AddCircleFilled(ImVec2(thumb_x, thumb_y), thumb_radius, thumb_col);
        draw_list->AddCircle(ImVec2(thumb_x, thumb_y), thumb_radius, IM_COL32(0, 0, 0, 50), 0, 1.0f);

        // Render Optional Label Text directly inside the unified hitbox (matching ImGui::Checkbox)
        if (has_visible_text) {
            ImVec2 label_pos(
                std::floor(p.x + width + style.ItemInnerSpacing.x),
                std::floor(p.y + (line_h - label_size.y) * 0.5f + 0.5f));
            draw_list->AddText(label_pos, GetColorU32(ImGuiCol_Text), label, id_pos);
        }

#if defined(IMGUI_TOOLTIP_EXT_H)
        if (changed || is_scrolling) {
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
            if (item_tooltips) {
                TimedTooltip::MarkItemInteracted(off_tt_id);
                TimedTooltip::MarkItemInteracted(on_tt_id);
            }
        }
#endif

        if (changed || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        }

        if (item_tooltips) {
            bool any_hovered = hovered && !changed && !is_scrolling;
            if (item_tooltips[0] && item_tooltips[0][0] != '\0') {
                ToggleButtonDetail::AttachTooltipProxy(off_tt_id, item_tooltips[0], any_hovered && !(*v));
            }
            if (item_tooltips[1] && item_tooltips[1][0] != '\0') {
                ToggleButtonDetail::AttachTooltipProxy(on_tt_id, item_tooltips[1], any_hovered && (*v));
            }
        }

        return changed;
    }

    // Overload without item_tooltips for direct (label, v, size_arg, allow_mouse_wheel, hover_cursor) calls:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       bool* v,
                                       const ImVec2& size_arg,
                                       bool allow_mouse_wheel,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, v, size_arg, nullptr, allow_mouse_wheel, hover_cursor);
    }

    // Direct (label, v, item_tooltips) overload without requiring explicit ImVec2 size:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       bool* v,
                                       const char* const item_tooltips[],
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, v, ImVec2(0.0f, 0.0f), item_tooltips, allow_mouse_wheel, hover_cursor);
    }

    // Direct dual-string (label, v, off_tooltip, on_tooltip) overload:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       bool* v,
                                       const char* off_tooltip,
                                       const char* on_tooltip,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        const char* tooltips[2] = { off_tooltip, on_tooltip };
        return ToggleButton(label, v, size_arg, tooltips, allow_mouse_wheel, hover_cursor);
    }

    // Overloads accepting int* v (0 = Off, non-zero = On), matching ToggleButtons:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       int* v,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       const char* const item_tooltips[] = nullptr,
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        if (!v) return false;
        bool val = (*v != 0);
        bool res = ToggleButton(label, &val, size_arg, item_tooltips, allow_mouse_wheel, hover_cursor);
        if (res) *v = val ? 1 : 0;
        return res;
    }

    inline IMGUI_API bool ToggleButton(const char* label,
                                       int* v,
                                       const ImVec2& size_arg,
                                       bool allow_mouse_wheel,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, v, size_arg, nullptr, allow_mouse_wheel, hover_cursor);
    }

    // Direct (label, int* v, item_tooltips) overload without requiring explicit ImVec2 size:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       int* v,
                                       const char* const item_tooltips[],
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, v, ImVec2(0.0f, 0.0f), item_tooltips, allow_mouse_wheel, hover_cursor);
    }

    // Direct dual-string (label, int* v, off_tooltip, on_tooltip) overload:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       int* v,
                                       const char* off_tooltip,
                                       const char* on_tooltip,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        const char* tooltips[2] = { off_tooltip, on_tooltip };
        return ToggleButton(label, v, size_arg, tooltips, allow_mouse_wheel, hover_cursor);
    }

    // Reference int& overloads for seamless drop-in syntax:
    inline IMGUI_API bool ToggleButton(const char* label,
                                       int& v,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       const char* const item_tooltips[] = nullptr,
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, &v, size_arg, item_tooltips, allow_mouse_wheel, hover_cursor);
    }

    inline IMGUI_API bool ToggleButton(const char* label,
                                       int& v,
                                       const char* const item_tooltips[],
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, &v, ImVec2(0.0f, 0.0f), item_tooltips, allow_mouse_wheel, hover_cursor);
    }

    inline IMGUI_API bool ToggleButton(const char* label,
                                       int& v,
                                       const char* off_tooltip,
                                       const char* on_tooltip,
                                       const ImVec2& size_arg = ImVec2(0.0f, 0.0f),
                                       bool allow_mouse_wheel = true,
                                       ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButton(label, &v, off_tooltip, on_tooltip, size_arg, allow_mouse_wheel, hover_cursor);
    }

    // -------------------------------------------------------------------------
    // 2. Segmented Dual-State Toggle Buttons
    // -------------------------------------------------------------------------
    // Side-by-side joined button pair for explicit binary states.
    // Highlights the active button and toggles the target variable.
    // - If 'label' contains visible text before '##', draws a clickable right-hand
    //   label (which toggles on click, shows Hand cursor, and ignores mouse-wheel).
    // - Spinning the mouse wheel over either button clamps cleanly between
    //   Off (0, wheel down/left) and On (1, wheel up/right) without wrapping.
    // - Supports optional per-state 'item_tooltips' ({ off_tooltip, on_tooltip })
    //   and 'out_hovered_item' (-1 = none, 0 = Off button, 1 = On button) with
    //   automatic wheel-selection tooltip latching until the mouse moves (> 1.5px).
    inline IMGUI_API bool ToggleButtons(const char* label,
                                        int* v,
                                        const char* label_off,
                                        const char* label_on,
                                        const ImVec2& button_size = ImVec2(0.0f, 0.0f),
                                        const char* const item_tooltips[] = nullptr,
                                        int* out_hovered_item = nullptr,
                                        bool allow_mouse_wheel = true,
                                        ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        if (out_hovered_item) *out_hovered_item = -1;
        if (!v || !label || !label_off || !label_on) return false;

        ImGuiIO& io = GetIO();
        ImGuiID toggle_id = GetID(label);

        static ImGuiID s_WheelLatchToggleID = 0;
        static ImVec2  s_WheelLatchMousePos = ImVec2(-1.0f, -1.0f);

        if (s_WheelLatchToggleID == toggle_id) {
            if (std::abs(io.MousePos.x - s_WheelLatchMousePos.x) > 1.5f ||
                std::abs(io.MousePos.y - s_WheelLatchMousePos.y) > 1.5f) {
                s_WheelLatchToggleID = 0;
#if defined(IMGUI_TOOLTIP_EXT_H)
                TimedTooltip::ClearActiveTooltip();
#endif
            }
        }

        BeginGroup();
        PushID(label);
        bool changed = false;
        bool is_on = (*v != 0);

        const ImGuiStyle& style = GetStyle();
        const char* off_vis_end = ToggleButtonDetail::FindVisibleTextEnd(label_off);
        const char* on_vis_end  = ToggleButtonDetail::FindVisibleTextEnd(label_on);
        ImFont* const reg_font  = GetFont();
        ImFont* bold_font       = reg_font;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* f_bold = ImGui::GetFont(ImGui::ImFontRole::Bold)) {
            bold_font = f_bold;
        }
#endif
        const float font_sz = GetFontSize();
        auto measureSegText = [&](ImFont* f, const char* b, const char* e) -> ImVec2 {
            if (!b || b >= e) return ImVec2(0.0f, font_sz);
            if (f) {
                return f->CalcTextSizeA(font_sz, FLT_MAX, 0.0f, b, e);
            }
            return CalcTextSize(b, e, false);
        };
        const ImVec2 off_reg_sz  = measureSegText(reg_font, label_off, off_vis_end);
        const ImVec2 off_bold_sz = (bold_font != reg_font) ? measureSegText(bold_font, label_off, off_vis_end) : off_reg_sz;
        const ImVec2 on_reg_sz   = measureSegText(reg_font, label_on, on_vis_end);
        const ImVec2 on_bold_sz  = (bold_font != reg_font) ? measureSegText(bold_font, label_on, on_vis_end) : on_reg_sz;
        const float off_max_tw   = (std::max)(off_reg_sz.x, off_bold_sz.x);
        const float on_max_tw    = (std::max)(on_reg_sz.x,  on_bold_sz.x);
        const float max_th       = (std::max)((std::max)(off_reg_sz.y, off_bold_sz.y),
                                              (std::max)(on_reg_sz.y,  on_bold_sz.y));
        const float frame_h     = GetFrameHeight();
        const float off_w       = (button_size.x > 0.0f)
            ? button_size.x
            : (std::max)(1.0f, std::ceil(off_max_tw + style.FramePadding.x * 2.0f));
        const float on_w        = (button_size.x > 0.0f)
            ? button_size.x
            : (std::max)(1.0f, std::ceil(on_max_tw + style.FramePadding.x * 2.0f));
        const float seg_h       = (button_size.y > 0.0f)
            ? button_size.y
            : (std::max)(1.0f, std::ceil((std::max)(frame_h, max_th + style.FramePadding.y * 2.0f)));

        const char* off_btn_id = (label_off[0] != '\0') ? label_off : "##seg_off";
        const char* on_btn_id  = (label_on[0]  != '\0') ? label_on  : "##seg_on";

        PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, style.ItemSpacing.y));

        // Off Segment (0)
        const bool off_clicked = InvisibleButton(off_btn_id, ImVec2(off_w, seg_h));
        const ImVec2 off_min   = GetItemRectMin();
        const ImVec2 off_max   = GetItemRectMax();
        const bool off_hovered = IsItemHovered();
        const bool off_held    = IsItemActive();
        const ImGuiID off_id   = GetID(off_btn_id);

        SameLine(0.0f, 0.0f);

        // On Segment (1)
        const bool on_clicked  = InvisibleButton(on_btn_id, ImVec2(on_w, seg_h));
        const ImVec2 on_min    = GetItemRectMin();
        const ImVec2 on_max    = GetItemRectMax();
        const bool on_hovered  = IsItemHovered();
        const bool on_held     = IsItemActive();
        const ImGuiID on_id    = GetID(on_btn_id);

        PopStyleVar();

        if (off_clicked) {
            s_WheelLatchToggleID = 0;
            if (is_on) {
                *v = 0;
                is_on = false;
                changed = true;
            }
        }
        if (on_clicked) {
            s_WheelLatchToggleID = 0;
            if (!is_on) {
                *v = 1;
                is_on = true;
                changed = true;
            }
        }

        // Optional Right-Side Clickable Label (Matches ImGui::Checkbox & ToggleButton)
        const bool scroll_defeated = ToggleButtonDetail::IsCurrentWindowScrollableY();
        bool label_hovered = false;
        const char* id_pos = std::strstr(label, "##");
        bool has_visible_text = (id_pos != label) && (label[0] != '\0');
        if (has_visible_text) {
            SameLine(0.0f, style.ItemInnerSpacing.x);
            AlignTextToFramePadding();
            if (id_pos) {
                TextUnformatted(label, id_pos);
            } else {
                TextUnformatted(label);
            }
            label_hovered = IsItemHovered();
            if (label_hovered) {
                if (!scroll_defeated) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
                }
                if (IsItemClicked()) {
                    s_WheelLatchToggleID = 0;
                    *v = is_on ? 0 : 1;
                    is_on = !is_on;
                    changed = true;
                }
            }
        }

        bool is_scrolling = false;
        if (off_hovered || on_hovered) {
            if (!scroll_defeated && hover_cursor != ImGuiMouseCursor_None) {
                ImGui::Detail::SetActiveMouseCursor(hover_cursor);
            }
            if (allow_mouse_wheel && !scroll_defeated) {
                float wheel = ToggleButtonDetail::ConsumeMouseWheel(toggle_id);
                if (wheel != 0.0f) {
                    is_scrolling = true;
                    s_WheelLatchToggleID = toggle_id;
                    s_WheelLatchMousePos = io.MousePos;
#if defined(IMGUI_TOOLTIP_EXT_H)
                    TimedTooltip::ClearActiveTooltip();
#endif
                    if (wheel > 0.0f && !is_on) {
                        *v = 1;
                        is_on = true;
                        changed = true;
                    } else if (wheel < 0.0f && is_on) {
                        *v = 0;
                        is_on = false;
                        changed = true;
                    }
                }
            }
        } else if (!label_hovered && s_WheelLatchToggleID == toggle_id) {
            s_WheelLatchToggleID = 0;
        }

        // Paint unified segmented control using the updated state (zero 1-frame lag).
        // ImGui::GetColorU32(ImVec4) automatically scales alpha by style.Alpha so
        // ImGui::BeginDisabled() dims the entire control uniformly.
        if (ImDrawList* dl = GetWindowDrawList()) {
            const bool is_light_theme  = ToggleButtonDetail::IsLightThemeStyle(style);
            const ImVec4 base_accent   = ToggleButtonDetail::ResolveSegmentedAccentFill(style, is_light_theme);
            const float accent_lum     = ToggleButtonDetail::CalcRelativeLuminance(base_accent);
            const ImVec4 base_trough(
                style.Colors[ImGuiCol_FrameBg].x,
                style.Colors[ImGuiCol_FrameBg].y,
                style.Colors[ImGuiCol_FrameBg].z,
                (std::max)(style.Colors[ImGuiCol_FrameBg].w, 0.85f));
            const ImVec4 base_text     = style.Colors[ImGuiCol_Text];
            const float rounding       = (std::min)(style.FrameRounding, (on_max.y - off_min.y) * 0.5f);

            auto resolveSegmentColors = [&](bool selected, bool hovered, bool held,
                                            ImVec4& out_fill, ImVec4& out_text) {
                if (selected) {
                    if (held) {
                        out_fill = ToggleButtonDetail::ShiftColorBrightness(base_accent, -0.05f);
                    } else if (hovered) {
                        out_fill = ToggleButtonDetail::ShiftColorBrightness(
                            base_accent, (accent_lum > 0.34f) ? 0.05f : 0.07f);
                    } else {
                        out_fill = base_accent;
                    }
                    out_text = ToggleButtonDetail::ResolveContrastTextColor(out_fill);
                } else {
                    if (held) {
                        out_fill = ToggleButtonDetail::ShiftColorBrightness(
                            base_trough, is_light_theme ? -0.10f : 0.11f);
                        out_fill.w = (std::max)(out_fill.w, 0.96f);
                    } else if (hovered) {
                        out_fill = ToggleButtonDetail::ShiftColorBrightness(
                            base_trough, is_light_theme ? -0.06f : 0.08f);
                        out_fill.w = (std::max)(out_fill.w, 0.94f);
                    } else {
                        out_fill = base_trough;
                    }
                    out_text = base_text;
                    out_text.w *= (hovered || held) ? 0.95f : 0.78f;
                }
            };

            ImVec4 off_fill, off_text_col;
            ImVec4 on_fill,  on_text_col;
            resolveSegmentColors(!is_on, off_hovered, off_held, off_fill, off_text_col);
            resolveSegmentColors( is_on, on_hovered,  on_held,  on_fill,  on_text_col);

            ToggleButtonDetail::AddRectFilledLeftCompat(dl,  off_min, off_max, GetColorU32(off_fill), rounding);
            ToggleButtonDetail::AddRectFilledRightCompat(dl, on_min,  on_max,  GetColorU32(on_fill),  rounding);

            // Crisp 1px vertical center divider + 1px unified outer border
            ImVec4 border_col = style.Colors[ImGuiCol_Border];
            border_col.w = (std::max)(border_col.w, is_light_theme ? 0.65f : 0.70f);
            const ImU32 border_u32 = GetColorU32(border_col);
            const float div_x = std::floor(off_max.x) + 0.5f;
            dl->AddLine(ImVec2(div_x, off_min.y + 0.5f), ImVec2(div_x, on_max.y - 0.5f), border_u32, 1.0f);
            ToggleButtonDetail::AddRectCompat(dl, off_min, on_max, border_u32, rounding, 1.0f);

            // Centered visible label text per segment (active segment uses Bold role when registered;
            // rendered directly via AddText(font, font_sz, ...) for 0px shift & zero v1.92 double-scaling).
            auto drawSegmentLabel = [&](const ImVec2& r_min, const ImVec2& r_max,
                                        const char* txt_begin, const char* txt_end,
                                        ImFont* seg_font, const ImVec2& txt_sz, const ImVec4& txt_col) {
                if (!txt_begin || txt_begin >= txt_end) return;
                const float rw = r_max.x - r_min.x;
                const float rh = r_max.y - r_min.y;
                const bool need_clip = (txt_sz.x > rw - 2.0f) || (txt_sz.y > rh);
                if (need_clip) {
                    dl->PushClipRect(r_min, r_max, true);
                }
                const ImVec2 tpos(
                    std::floor(r_min.x + (rw - txt_sz.x) * 0.5f),
                    std::floor(r_min.y + (rh - txt_sz.y) * 0.5f));
                if (seg_font) {
                    dl->AddText(seg_font, font_sz, tpos, GetColorU32(txt_col), txt_begin, txt_end);
                } else {
                    dl->AddText(tpos, GetColorU32(txt_col), txt_begin, txt_end);
                }
                if (need_clip) {
                    dl->PopClipRect();
                }
            };

            drawSegmentLabel(off_min, off_max, label_off, off_vis_end,
                             !is_on ? bold_font : reg_font, !is_on ? off_bold_sz : off_reg_sz, off_text_col);
            drawSegmentLabel(on_min,  on_max,  label_on,  on_vis_end,
                              is_on ? bold_font : reg_font,  is_on ? on_bold_sz  : on_reg_sz,  on_text_col);
        }

        int effective_hovered = -1;
        if (off_hovered || on_hovered) {
            if (s_WheelLatchToggleID == toggle_id) {
                effective_hovered = is_on ? 1 : 0;
            } else {
                effective_hovered = on_hovered ? 1 : 0;
            }
        } else if (label_hovered) {
            effective_hovered = is_on ? 1 : 0;
        }
        if (out_hovered_item) {
            *out_hovered_item = effective_hovered;
        }

        if (item_tooltips) {
            if (item_tooltips[0] && item_tooltips[0][0] != '\0') {
                ToggleButtonDetail::AttachTooltipProxy(off_id, item_tooltips[0], (effective_hovered == 0) && !changed && !is_scrolling);
            }
            if (item_tooltips[1] && item_tooltips[1][0] != '\0') {
                ToggleButtonDetail::AttachTooltipProxy(on_id, item_tooltips[1], (effective_hovered == 1) && !changed && !is_scrolling);
            }
        }

        PopID();
        EndGroup();
        // EndGroup() clears LastItemData.ID to 0; restore toggle_id so trailing
        // TimedTooltip::Text/TextMD() and MarkItemInteracted() bind to a real ID.
        IMGUI_CONTRIB_SET_LAST_ITEM_ID(toggle_id);

#if defined(IMGUI_TOOLTIP_EXT_H)
        if (changed || is_scrolling) {
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
            if (item_tooltips) {
                TimedTooltip::MarkItemInteracted(off_id);
                TimedTooltip::MarkItemInteracted(on_id);
            }
        }
#endif

        if (changed || is_scrolling) {
            IMGUI_CONTRIB_CLEAR_LAST_ITEM_HOVER();
        }

        return changed;
    }

    inline IMGUI_API bool ToggleButtons(const char* label,
                                        bool* v,
                                        const char* label_off,
                                        const char* label_on,
                                        const ImVec2& button_size = ImVec2(0.0f, 0.0f),
                                        const char* const item_tooltips[] = nullptr,
                                        int* out_hovered_item = nullptr,
                                        bool allow_mouse_wheel = true,
                                        ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        if (!v) return false;
        int val = *v ? 1 : 0;
        bool res = ToggleButtons(label, &val, label_off, label_on, button_size,
                                 item_tooltips, out_hovered_item, allow_mouse_wheel, hover_cursor);
        if (res) *v = (val != 0);
        return res;
    }

    // Overloads for direct (label, v, label_off, label_on, button_size, allow_mouse_wheel, hover_cursor) calls:
    inline IMGUI_API bool ToggleButtons(const char* label,
                                        int* v,
                                        const char* label_off,
                                        const char* label_on,
                                        const ImVec2& button_size,
                                        bool allow_mouse_wheel,
                                        ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButtons(label, v, label_off, label_on, button_size, nullptr, nullptr, allow_mouse_wheel, hover_cursor);
    }

    inline IMGUI_API bool ToggleButtons(const char* label,
                                        bool* v,
                                        const char* label_off,
                                        const char* label_on,
                                        const ImVec2& button_size,
                                        bool allow_mouse_wheel,
                                        ImGuiMouseCursor hover_cursor = IMGUI_EXTRA_TOGGLE_DEFAULT_CURSOR)
    {
        return ToggleButtons(label, v, label_off, label_on, button_size, nullptr, nullptr, allow_mouse_wheel, hover_cursor);
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_EXTRA_TOGGLE_BUTTON_H
#endif // IMGUI_DISABLE_EXTRA_TOGGLE_BUTTON
