// ============================================================================
// ImGui Contrib: Directional Popup Menus & Select Pulldown Widgets
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Description:
//   Provides first-class popup placement, anchoring, and selection widgets:
//   1. Directional Item Anchoring:
//      - OpenPopupAtItem() / BeginAnchoredPopup():
//        Anchors popups relative to the preceding item's bounding box
//        (ImGui::GetItemRectMin/Max).
//      - Supports ImGuiPopupAnchor_AboveItem (blossoms UP for status bars docked
//        at the screen bottom) or ImGuiPopupAnchor_BelowItem (standard dropdown).
//      - Font-scale invariant: anchors to live pixel metrics with sub-pixel
//        precision, eliminating hardcoded magic offsets and text-zoom drift.
//      - Muscle-memory toggle safety: clicking the opener button when the popup
//        is open cleanly toggles it closed without re-opening flicker.
//      - Headroom reporting: ImGui::GetLastPopupHeight(str_id) lets window
//        managers (e.g. WidgetImgWindow) query the exact pixel height needed
//        for XPLM window expansion without manual "boxel" guessing.
//
//   2. SelectPulldown() Widget:
//      - Compact 1-line inline summary dropdown for dataref selectors (IS_SELECT).
//      - Renders active option with down-caret indicator.
//      - Scroll pass-through when closed: mouse-wheel events are NOT captured,
//        allowing parent scrolling lists to scroll smoothly without mutating settings.
//      - Mouse-wheel cycling when open: spinning the wheel inside the open popup
//        cycles active options dynamically without closing the menu.
//      - "Lens UI" open-menu tooltip latching: per-item tooltips dynamically target
//        the newly selected item during wheel navigation until mouse moves deliberately (> 6 px).
//      - Predictable step direction and circular wrapping: configurable via 'wrap'
//        and 'natural_list_order' parameters.
//      - Automatic focus tracking and scroll-into-view (SetItemDefaultFocus / SetScrollHereY).
//      - Optional rich Markdown per-item tooltips and custom widths.
// ============================================================================

#pragma once

#ifndef IMGUI_POPUP_MENUS_H
#define IMGUI_POPUP_MENUS_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_POPUP_MENUS) && \
    !defined(CONTRIB_DISABLE_POPUP_MENUS) && \
    !defined(IMGUI_CONTRIB_DISABLE_POPUP_MENUS) && \
    !defined(IMGUI_DISABLE_POPUP_MENUS) && \
    !defined(IMGUI_DISABLE_CONTRIB_POPUP_MENUS)

#include "imgui.h"
#if defined(__has_include)
    #if __has_include("imgui_internal.h")
        #include "imgui_internal.h"
        #define IMGEE_POPUP_HAS_IMGUI_INTERNAL 1
    #endif
#else
    #include "imgui_internal.h"
    #define IMGEE_POPUP_HAS_IMGUI_INTERNAL 1
#endif
#include <string>
#include <cstring>
#include <vector>
#include <map>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cfloat>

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

#ifndef IMGUI_API
#define IMGUI_API
#endif

// Optional compile-time icon strings for SelectPulldown carets:
#ifndef IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_DOWN
#define IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_DOWN nullptr // e.g. ICON_FA_CHEVRON_DOWN or "  v"
#endif

#ifndef IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_UP
#define IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_UP nullptr   // e.g. ICON_FA_CHEVRON_UP or "  ^"
#endif

enum ImGuiPopupAnchor {
    ImGuiPopupAnchor_BelowItem = 0, // Dropdown: popup top anchors below item
    ImGuiPopupAnchor_AboveItem = 1, // Status bar: popup bottom anchors above item
    ImGuiPopupAnchor_Auto      = 2  // Automatically selects Above or Below based on screen space
};

enum ImGuiPopupAlign {
    ImGuiPopupAlign_Left   = 0, // Align popup left edge with item left edge
    ImGuiPopupAlign_Right  = 1, // Align popup right edge with item right edge
    ImGuiPopupAlign_Center = 2, // Horizontally center popup over item
    ImGuiPopupAlign_Auto   = 3  // Left-align, but right-align if near display right boundary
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

namespace ImGui {

    using PopupAnchor = ImGuiPopupAnchor;
    using PopupAlign  = ImGuiPopupAlign;
    constexpr ImGuiPopupAnchor ImGuiPopupAnchor_BelowItem = ::ImGuiPopupAnchor_BelowItem;
    constexpr ImGuiPopupAnchor ImGuiPopupAnchor_AboveItem = ::ImGuiPopupAnchor_AboveItem;
    constexpr ImGuiPopupAnchor ImGuiPopupAnchor_Auto      = ::ImGuiPopupAnchor_Auto;
    constexpr ImGuiPopupAnchor PopupAnchor_BelowItem      = ::ImGuiPopupAnchor_BelowItem;
    constexpr ImGuiPopupAnchor PopupAnchor_AboveItem      = ::ImGuiPopupAnchor_AboveItem;
    constexpr ImGuiPopupAnchor PopupAnchor_Auto           = ::ImGuiPopupAnchor_Auto;

    constexpr ImGuiPopupAlign  ImGuiPopupAlign_Left       = ::ImGuiPopupAlign_Left;
    constexpr ImGuiPopupAlign  ImGuiPopupAlign_Right      = ::ImGuiPopupAlign_Right;
    constexpr ImGuiPopupAlign  ImGuiPopupAlign_Center     = ::ImGuiPopupAlign_Center;
    constexpr ImGuiPopupAlign  ImGuiPopupAlign_Auto       = ::ImGuiPopupAlign_Auto;
    constexpr ImGuiPopupAlign  PopupAlign_Left            = ::ImGuiPopupAlign_Left;
    constexpr ImGuiPopupAlign  PopupAlign_Right           = ::ImGuiPopupAlign_Right;
    constexpr ImGuiPopupAlign  PopupAlign_Center          = ::ImGuiPopupAlign_Center;
    constexpr ImGuiPopupAlign  PopupAlign_Auto            = ::ImGuiPopupAlign_Auto;

    namespace Detail {
        struct ContextScopedId {
            ImGuiContext* ctx = nullptr;
            ImGuiID       id  = 0;
            bool operator<(const ContextScopedId& rhs) const {
                return (ctx != rhs.ctx) ? (ctx < rhs.ctx) : (id < rhs.id);
            }
        };

        struct AnchoredPopupState {
            ImVec2 anchor_pos  = ImVec2(0.0f, 0.0f);
            ImVec2 item_min    = ImVec2(0.0f, 0.0f);
            ImVec2 item_max    = ImVec2(0.0f, 0.0f);
            ImVec2 last_size   = ImVec2(0.0f, 0.0f);
            ImGuiPopupAnchor anchor           = ImGuiPopupAnchor_Auto;
            ImGuiPopupAnchor requested_anchor = ImGuiPopupAnchor_BelowItem;
            ImGuiPopupAlign  align            = ImGuiPopupAlign_Auto;
            float   anchor_gap_y      = 0.0f;
            float   last_content_h    = 0.0f;
            ImGuiID popup_win_id      = 0;
            bool was_open             = false;
            bool force_close          = false;
            int  last_frame_seen      = -1;
            int  open_frame_count     = 0;
            bool did_offscreen_settle = false;
            bool side_latched         = false;
            ImGuiPopupAnchor latched_anchor = ImGuiPopupAnchor_BelowItem;
            float latched_display_h   = 0.0f;
        };

        inline std::map<ContextScopedId, AnchoredPopupState>& GetPopupStateMap() {
            static std::map<ContextScopedId, AnchoredPopupState> s_Map;
            return s_Map;
        }

        inline AnchoredPopupState& GetOrCreatePopupState(ImGuiID id) {
            ContextScopedId key{ ImGui::GetCurrentContext(), id };
            auto& st = GetPopupStateMap()[key];
            const int cur_frame = ImGui::GetFrameCount();
            if (st.last_frame_seen > cur_frame) {
                st = AnchoredPopupState{};
            }
            st.last_frame_seen = cur_frame;
            return st;
        }

        inline AnchoredPopupState* FindPopupState(ImGuiID id) {
            ContextScopedId key{ ImGui::GetCurrentContext(), id };
            auto& m = GetPopupStateMap();
            auto it = m.find(key);
            if (it == m.end()) return nullptr;
            const int cur_frame = ImGui::GetFrameCount();
            if (it->second.last_frame_seen > cur_frame) {
                it->second = AnchoredPopupState{};
                it->second.last_frame_seen = cur_frame;
                return nullptr;
            }
            return &it->second;
        }

        inline void AddRectCompat(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding = 0.0f, ImDrawFlags flags = 0, float thickness = 1.0f) {
            if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
            dl->AddRect(p_min, p_max, col, rounding, thickness, flags);
#else
            dl->AddRect(p_min, p_max, col, rounding, flags, thickness);
#endif
        }

        inline const char*& GetDefaultPulldownCaretDownStorage() {
            static const char* s_Down = IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_DOWN;
            return s_Down;
        }

        inline const char*& GetDefaultPulldownCaretUpStorage() {
            static const char* s_Up = IMGUI_CONTRIB_DEFAULT_PULLDOWN_CARET_UP;
            return s_Up;
        }

        inline float GetPopupMouseWheel(ImGuiID widget_id = 0, bool consume = true) {
#if defined(IMGUI_CONTRIB_WINDOW_SCROLLABLE_Y_DEFINED)
            if (ImGui::Contrib::IsCurrentWindowScrollableY()) return 0.0f;
#endif
            const float raw_clicks = ImGui::Detail::ConsumeLockedMouseWheel(widget_id, -1.0f, consume);
            return ImGui::Detail::ApplyDiscreteWheelRatchet(widget_id, raw_clicks);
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

#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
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
                int next = *current_idx + dir;
                if (next < min_idx) next = min_idx;
                if (next > max_idx) next = max_idx;
                *current_idx = next;
            }

            return (*current_idx != prev);
        }

        inline void AttachTooltipProxy(ImGuiID id, const char* text, bool is_hovered)
        {
            if (!text || text[0] == '\0') return;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
    #if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN) && !defined(IMGUI_CONTRIB_DISABLE_MARKDOWN)
            TimedTooltip::TextMDProxy(id, is_hovered, "%s", text);
    #else
            TimedTooltip::TextProxy(id, is_hovered, "%s", text);
    #endif
#else
            // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
            (void)id;
            (void)is_hovered;
#endif
        }

        // UX Rule #6 strict silent fallback (never falls back to instant-pop ImGui::SetTooltip)
        inline void AttachSilentTimedTooltipProxy(ImGuiID id, const char* text, bool is_hovered)
        {
            if (!text || text[0] == '\0') return;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
    #if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN) && !defined(IMGUI_CONTRIB_DISABLE_MARKDOWN)
            TimedTooltip::TextMDProxy(id, is_hovered, "%s", text);
    #else
            TimedTooltip::TextProxy(id, is_hovered, "%s", text);
    #endif
#else
            (void)id;
            (void)is_hovered;
#endif
        }
    } // namespace Detail

    // ========================================================================
    // Global Caret Configuration & Procedural Drawing
    // ========================================================================

    /// Configure global default caret strings for SelectPulldown widgets (e.g. ICON_FA_CHEVRON_DOWN, ICON_FA_CHEVRON_UP).
    /// If set to nullptr or "", SelectPulldown automatically renders crisp procedural vector arrows!
    inline IMGUI_API void SetDefaultPulldownCaret(const char* down_caret, const char* up_caret = nullptr) {
        Detail::GetDefaultPulldownCaretDownStorage() = down_caret;
        Detail::GetDefaultPulldownCaretUpStorage() = up_caret;
    }

    /// Returns the global default down-caret string (or nullptr if vector fallback is active).
    inline IMGUI_API const char* GetDefaultPulldownCaretDown() {
        return Detail::GetDefaultPulldownCaretDownStorage();
    }

    /// Returns the global default up-caret string (or nullptr if vector fallback is active).
    inline IMGUI_API const char* GetDefaultPulldownCaretUp() {
        return Detail::GetDefaultPulldownCaretUpStorage();
    }

    /// Procedural vector arrow rendering helper (DPI-scaled equilateral triangle rendered via ImDrawList).
    /// Draws crisp vector arrows without requiring font icons or Unicode Geometric Shapes glyphs.
    inline IMGUI_API void DrawPulldownArrow(ImDrawList* draw_list, ImVec2 pos, ImU32 col, ImGuiDir dir, float font_size, float scale = 1.0f) {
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

    // ========================================================================
    // Headroom Queries (For Window Managers / Subclasses)
    // ========================================================================

    /// Returns the last measured content size of the specified popup window,
    /// or ImVec2(0, 0) if it has not yet been rendered.
    inline IMGUI_API ImVec2 GetLastPopupSize(const char* str_id) {
        if (!str_id || !*str_id) return ImVec2(0.0f, 0.0f);
        ImGuiID id = ImGui::GetID(str_id);
        if (Detail::AnchoredPopupState* st = Detail::FindPopupState(id)) {
            return st->last_size;
        }
        return ImVec2(0.0f, 0.0f);
    }

    /// Returns the last measured height in pixels of the specified popup window.
    inline IMGUI_API float GetLastPopupHeight(const char* str_id) {
        return GetLastPopupSize(str_id).y;
    }

    // ========================================================================
    // Anchored Popup Openers & Chasers
    // ========================================================================

    namespace Detail {
        inline float& GetDefaultPopupAnchorGapStorage() {
            static float s_Gap = FLT_MAX; // FLT_MAX = auto-flush (-max(FrameBorderSize, PopupBorderSize) when both > 0, else 0.0f)
            return s_Gap;
        }

        inline float ResolvePopupAnchorGap(float requested_gap_y, const ImGuiStyle& style) {
            float eff = (requested_gap_y == FLT_MAX) ? GetDefaultPopupAnchorGapStorage() : requested_gap_y;
            if (eff == FLT_MAX) {
                if (style.FrameBorderSize > 0.0f && style.PopupBorderSize > 0.0f) {
                    return -(std::max)(style.FrameBorderSize, style.PopupBorderSize);
                }
                return 0.0f;
            }
            return eff;
        }

#if defined(IMGEE_POPUP_HAS_IMGUI_INTERNAL)
        template <typename T>
        inline auto GetPopupNextWindowDataFlags(const T& d, int) -> decltype(d.HasFlags) { return d.HasFlags; }
        template <typename T>
        inline auto GetPopupNextWindowDataFlags(const T& d, long) -> decltype(d.Flags) { return d.Flags; }
#endif

        // Peeks any pending SetNextWindowSize() or SetNextWindowSizeConstraints() min-width on Frame 1
        // so wide popovers land at their final slide-to-fit X position with zero 1-frame jump.
        inline float PeekNextWindowMinOrExplicitWidth() {
#if defined(IMGEE_POPUP_HAS_IMGUI_INTERNAL) && defined(IMGUI_VERSION)
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (!g) return 0.0f;
            const auto flags = GetPopupNextWindowDataFlags(g->NextWindowData, 0);
            float w = 0.0f;
            if ((flags & ImGuiNextWindowDataFlags_HasSize) != 0 && g->NextWindowData.SizeVal.x > 0.0f) {
                w = (std::max)(w, g->NextWindowData.SizeVal.x);
            }
            if ((flags & ImGuiNextWindowDataFlags_HasSizeConstraint) != 0 && g->NextWindowData.SizeConstraintRect.Min.x > 0.0f) {
                w = (std::max)(w, g->NextWindowData.SizeConstraintRect.Min.x);
            }
            return w;
#else
            return 0.0f;
#endif
        }

        // Merges a viewport vertical max-height cap into any caller-supplied size constraints
        // without clobbering caller min/max width, min height, or custom SizeCallback.
        inline void ApplyPopupMaxHeightConstraint(float max_h) {
            if (max_h <= 0.0f) return;
#if defined(IMGEE_POPUP_HAS_IMGUI_INTERNAL) && defined(IMGUI_VERSION)
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (g) {
                const auto flags = GetPopupNextWindowDataFlags(g->NextWindowData, 0);
                if ((flags & ImGuiNextWindowDataFlags_HasSizeConstraint) != 0) {
                    ImVec2 min_sz = g->NextWindowData.SizeConstraintRect.Min;
                    ImVec2 max_sz = g->NextWindowData.SizeConstraintRect.Max;
                    if (max_sz.y >= 0.0f) {
                        max_sz.y = (std::min)(max_sz.y, max_h);
                        if (min_sz.y >= 0.0f) {
                            min_sz.y = (std::min)(min_sz.y, max_sz.y);
                        }
                    }
                    ImGui::SetNextWindowSizeConstraints(min_sz, max_sz,
                                                        g->NextWindowData.SizeCallback,
                                                        g->NextWindowData.SizeCallbackUserData);
                    return;
                }
                if ((flags & ImGuiNextWindowDataFlags_HasSize) != 0 &&
                    g->NextWindowData.SizeVal.y > 0.0f &&
                    g->NextWindowData.SizeVal.y <= max_h) {
                    return;
                }
            }
#endif
            ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, max_h));
        }
    } // namespace Detail

    /// Sets the global default vertical gap (in pixels) between a trigger item and its anchored popup.
    /// Default is FLT_MAX (auto-flush: -max(FrameBorderSize, PopupBorderSize) when both borders > 0, else 0.0f).
    inline IMGUI_API void SetDefaultPopupAnchorGap(float gap_y) {
        Detail::GetDefaultPopupAnchorGapStorage() = gap_y;
    }

    /// Returns the current global default vertical anchor gap (FLT_MAX = auto-flush).
    inline IMGUI_API float GetDefaultPopupAnchorGap() {
        return Detail::GetDefaultPopupAnchorGapStorage();
    }

    /// Open a popup anchored to the preceding item (Button, ButtonMD, Pill, Selectable, etc.).
    /// Call immediately after submitting the item:
    ///   if (ImGui::Button("View Mode")) {
    ///       ImGui::OpenPopupAtItem("##ViewMenu", ImGuiPopupAnchor_AboveItem);
    ///   }
    /// Returns true if the popup was opened, or false if it was toggled closed.
    inline IMGUI_API bool OpenPopupAtItem(const char* str_id,
                                          ImGuiPopupAnchor anchor = ImGuiPopupAnchor_Auto,
                                          ImGuiPopupAlign align = ImGuiPopupAlign_Auto,
                                          ImGuiPopupFlags popup_flags = 0,
                                          float anchor_gap_y = FLT_MAX)
    {
        if (!str_id || !*str_id) return false;
        ImGuiID id = ImGui::GetID(str_id);
        auto& state = Detail::GetOrCreatePopupState(id);

        // Muscle-memory toggle safety: if already open, toggle it closed cleanly
        if (ImGui::IsPopupOpen(str_id, popup_flags)) {
            state.force_close = true;
            state.was_open = false;
            return false;
        }

        ImGuiIO& io = ImGui::GetIO();
        ImGuiStyle& style = ImGui::GetStyle();

        state.item_min = ImGui::GetItemRectMin();
        state.item_max = ImGui::GetItemRectMax();
        state.anchor   = anchor;
        state.align    = align;

        // Auto vertical resolution based on screen position (preserve ImGuiPopupAlign_Auto
        // so BeginAnchoredPopup() resolves best-fit horizontal slide using actual popup width).
        if (state.anchor == ImGuiPopupAnchor_Auto) {
            state.anchor = (state.item_max.y > io.DisplaySize.y * 0.70f)
                ? ImGuiPopupAnchor_AboveItem
                : ImGuiPopupAnchor_BelowItem;
        }
        state.requested_anchor = state.anchor;

        // Calculate target anchor coordinates (symmetric for AboveItem & BelowItem)
        const float eff_gap = Detail::ResolvePopupAnchorGap(anchor_gap_y, style);
        state.anchor_gap_y = eff_gap;
        float target_y = (state.anchor == ImGuiPopupAnchor_AboveItem)
            ? (state.item_min.y - eff_gap)
            : (state.item_max.y + eff_gap);

        float target_x = state.item_min.x;
        if (state.align == ImGuiPopupAlign_Right) {
            target_x = state.item_max.x;
        } else if (state.align == ImGuiPopupAlign_Center) {
            target_x = (state.item_min.x + state.item_max.x) * 0.5f;
        }

        state.anchor_pos           = ImVec2(target_x, target_y);
        state.was_open             = true;
        state.open_frame_count     = 0;
        state.did_offscreen_settle = false;
        state.side_latched         = false;
        state.latched_display_h    = 0.0f;

        ImGui::OpenPopup(str_id, popup_flags);
        return true;
    }

    /// Open a popup anchored to an explicit screen position.
    inline IMGUI_API bool OpenPopupAtPos(const char* str_id,
                                         ImVec2 pos,
                                         ImGuiPopupAnchor anchor = ImGuiPopupAnchor_Auto,
                                         ImGuiPopupAlign align = ImGuiPopupAlign_Auto,
                                         ImGuiPopupFlags popup_flags = 0)
    {
        if (!str_id || !*str_id) return false;
        ImGuiID id = ImGui::GetID(str_id);
        auto& state = Detail::GetOrCreatePopupState(id);

        if (ImGui::IsPopupOpen(str_id, popup_flags)) {
            ImGui::CloseCurrentPopup();
            state.was_open = false;
            return false;
        }

        ImGuiIO& io = ImGui::GetIO();
        state.item_min = pos;
        state.item_max = pos;
        state.anchor   = anchor;
        state.align    = align;

        if (state.anchor == ImGuiPopupAnchor_Auto) {
            state.anchor = (pos.y > io.DisplaySize.y * 0.70f)
                ? ImGuiPopupAnchor_AboveItem
                : ImGuiPopupAnchor_BelowItem;
        }
        state.requested_anchor = state.anchor;
        state.anchor_gap_y     = 0.0f;

        state.anchor_pos           = pos;
        state.was_open             = true;
        state.open_frame_count     = 0;
        state.did_offscreen_settle = false;
        state.side_latched         = false;
        state.latched_display_h    = 0.0f;

        ImGui::OpenPopup(str_id, popup_flags);
        return true;
    }

    /// Begin a popup window positioned according to its anchor coordinates.
    /// Call in place of standard ImGui::BeginPopup():
    ///   if (ImGui::BeginAnchoredPopup("##ViewMenu")) {
    ///       // ... menu items ...
    ///       ImGui::EndPopup();
    ///   }
    inline IMGUI_API bool BeginAnchoredPopup(const char* str_id,
                                             ImGuiWindowFlags flags = 0,
                                             bool opaque_popup = true,
                                             bool clamp_to_viewport = true) {
        if (!str_id || !*str_id) return false;
        ImGuiID id = ImGui::GetID(str_id);
        Detail::AnchoredPopupState* st = Detail::FindPopupState(id);

        bool offscreen_settle = false;
        if (st && st->was_open) {
            const ImGuiIO& io = ImGui::GetIO();
            const ImGuiStyle& style = ImGui::GetStyle();

            ImGuiPopupAnchor eff_anchor = st->requested_anchor;
            ImVec2 pivot(0.0f, (eff_anchor == ImGuiPopupAnchor_AboveItem) ? 1.0f : 0.0f);
            float pos_x = st->anchor_pos.x;
            float pos_y = st->anchor_pos.y;

            if (st->align == ImGuiPopupAlign_Right) {
                pos_x = st->item_max.x;
                pivot.x = 1.0f;
            } else if (st->align == ImGuiPopupAlign_Center) {
                pos_x = (st->item_min.x + st->item_max.x) * 0.5f;
                pivot.x = 0.5f;
            } else {
                // ImGuiPopupAlign_Auto or ImGuiPopupAlign_Left: start aligned at item_min.x
                pos_x = st->item_min.x;
                pivot.x = 0.0f;
            }

            if (clamp_to_viewport && io.DisplaySize.x > 0.0f) {
                const float display_w = io.DisplaySize.x;
                const float raw_pad = (std::max)(4.0f, style.DisplayWindowPadding.x);
                const float pad = (display_w > raw_pad * 2.0f) ? raw_pad : 0.0f;
                const float pop_w = (st->last_size.x > 0.0f)
                    ? st->last_size.x
                    : Detail::PeekNextWindowMinOrExplicitWidth();

                if (st->align == ImGuiPopupAlign_Right) {
                    if (pop_w > 0.0f && (pos_x - pop_w) < pad) {
                        pos_x = pad;
                        pivot.x = 0.0f;
                    }
                } else if (st->align == ImGuiPopupAlign_Center) {
                    if (pop_w > 0.0f) {
                        const float max_left = (std::max)(pad, display_w - pad - pop_w);
                        float left_x = pos_x - pop_w * 0.5f;
                        if (left_x < pad) left_x = pad;
                        if (left_x > max_left) left_x = max_left;
                        pos_x = left_x;
                        pivot.x = 0.0f;
                    }
                } else {
                    // Auto or Left: SlideToFit left only by the right-edge overflow
                    if (pop_w > 0.0f && (pos_x + pop_w) > (display_w - pad)) {
                        pos_x = (std::max)(pad, display_w - pad - pop_w);
                    }
                    pivot.x = 0.0f;
                }
            }

            bool clamped_v = false;
            if (clamp_to_viewport && io.DisplaySize.y > 0.0f) {
                bool width_jumped = false;
#if defined(IMGEE_POPUP_HAS_IMGUI_INTERNAL) && defined(IMGUI_VERSION)
                // Peek live CursorMaxPos delta from hidden Frame 1 (or previous frame) so Frame 2
                // immediately flips or un-clamps with zero 1-frame wrong-side jump.
                // Also detect narrow-seed Frame-1 TextWrapped inflation where measured content width
                // significantly exceeds prev_win->SizeFull.x (> 8px).
                if (st->popup_win_id != 0) {
                    if (ImGuiWindow* prev_win = ImGui::FindWindowByID(st->popup_win_id)) {
                        const float raw_content_y = (prev_win->ContentSizeExplicit.y > 0.0f)
                            ? prev_win->ContentSizeExplicit.y
                            : (prev_win->DC.CursorMaxPos.y - prev_win->DC.CursorStartPos.y);
                        if (raw_content_y > 0.0f) {
                            const float border_h = (style.PopupBorderSize > 0.0f) ? (style.PopupBorderSize * 2.0f) : 0.0f;
                            const float pad_win_y = (prev_win->WindowPadding.y > 0.0f) ? prev_win->WindowPadding.y : style.WindowPadding.y;
                            st->last_content_h = raw_content_y + pad_win_y * 2.0f + border_h;
                        }
                        if (st->open_frame_count <= 2 && !st->did_offscreen_settle) {
                            const float raw_content_x = (prev_win->ContentSizeExplicit.x > 0.0f)
                                ? prev_win->ContentSizeExplicit.x
                                : (prev_win->DC.CursorMaxPos.x - prev_win->DC.CursorStartPos.x);
                            const float border_w  = (style.PopupBorderSize > 0.0f) ? (style.PopupBorderSize * 2.0f) : 0.0f;
                            const float pad_win_x = (prev_win->WindowPadding.x > 0.0f) ? prev_win->WindowPadding.x : style.WindowPadding.x;
                            const float measured_full_w = raw_content_x + pad_win_x * 2.0f + border_w;
                            if (raw_content_x > 0.0f && prev_win->SizeFull.x > 0.0f &&
                                measured_full_w > prev_win->SizeFull.x + 8.0f) {
                                width_jumped = true;
                            }
                        }
                    }
                }
#endif
                const float display_h   = io.DisplaySize.y;
                const float raw_pad_y   = (std::max)(4.0f, style.DisplayWindowPadding.y);
                const float pad_y       = (display_h > raw_pad_y * 2.0f) ? raw_pad_y : 0.0f;
                const float below_y     = st->item_max.y + st->anchor_gap_y;
                const float above_y     = st->item_min.y - st->anchor_gap_y;
                const float avail_below = (std::max)(0.0f, (display_h - pad_y) - below_y);
                const float avail_above = (std::max)(0.0f, above_y - pad_y);

                const float nat_h = (st->last_content_h > 0.0f) ? st->last_content_h : st->last_size.y;
                const bool viewport_h_changed = st->side_latched && (std::fabs(display_h - st->latched_display_h) > 1.0f);

                if (st->side_latched && !viewport_h_changed) {
                    // Latch resolved vertical side while open so minor content height edits
                    // never ping-pong the popup across the anchor item mid-display.
                    eff_anchor = st->latched_anchor;
                } else if (nat_h > 0.0f) {
                    if (eff_anchor == ImGuiPopupAnchor_BelowItem && nat_h > avail_below && avail_above > avail_below) {
                        eff_anchor = ImGuiPopupAnchor_AboveItem;
                    } else if (eff_anchor == ImGuiPopupAnchor_AboveItem && nat_h > avail_above && avail_below > avail_above) {
                        eff_anchor = ImGuiPopupAnchor_BelowItem;
                    }
                    if (viewport_h_changed) {
                        st->latched_anchor    = eff_anchor;
                        st->latched_display_h = display_h;
                    }
                }

                // When opening an auto-sized popup whose Frame-1 width jumped (> 8px, e.g.
                // TextWrapped inside a narrow default seed alongside wider controls), defer
                // onscreen placement by 1 offscreen settle frame so the very first visible
                // frame opens at settled width, settled height, and exact final side
                // (whether flipping sides or staying BelowItem).
                if (width_jumped && !st->side_latched && !st->did_offscreen_settle) {
                    offscreen_settle         = true;
                    st->did_offscreen_settle = true;
                    st->anchor               = st->requested_anchor;
                    clamped_v                = true;
                    ImGui::SetNextWindowPos(ImVec2(-10000.0f, -10000.0f), ImGuiCond_Always, ImVec2(0.0f, 0.0f));
                } else {
                    const float chosen_avail = (eff_anchor == ImGuiPopupAnchor_AboveItem) ? avail_above : avail_below;
                    const float max_vp_h     = (std::max)(1.0f, display_h - pad_y * 2.0f);
                    const float min_usable_h = (std::min)(max_vp_h, (std::max)(80.0f, ImGui::GetFrameHeightWithSpacing() * 3.0f));

                    float max_h = chosen_avail;
                    if (chosen_avail >= min_usable_h || (nat_h > 0.0f && nat_h <= chosen_avail)) {
                        pos_y   = (eff_anchor == ImGuiPopupAnchor_AboveItem) ? above_y : below_y;
                        pivot.y = (eff_anchor == ImGuiPopupAnchor_AboveItem) ? 1.0f : 0.0f;
                        max_h   = chosen_avail;
                    } else {
                        // Both sides cramped in a very short window: clamp into the full viewport height
                        max_h = max_vp_h;
                        const float eff_h = (nat_h > 0.0f) ? (std::min)(nat_h, max_vp_h) : max_vp_h;
                        const float max_top = (std::max)(pad_y, display_h - pad_y - eff_h);
                        pos_y   = (std::max)(pad_y, (std::min)(below_y, max_top));
                        pivot.y = 0.0f;
                    }

                    Detail::ApplyPopupMaxHeightConstraint(max_h);
                    st->anchor = eff_anchor;
                    clamped_v = true;
                }
            }

            if (!offscreen_settle) {
                if (st->last_size.y > 0.0f || st->last_content_h > 0.0f || (clamped_v && pivot.y == 0.0f)) {
                    // Known size (or top-anchored clamped popup): exact pivot placement
                    ImGui::SetNextWindowPos(ImVec2(pos_x, pos_y), ImGuiCond_Always, pivot);
                } else {
                    // First appearance before measurement: estimate top-left to avoid jumping
                    float est_h = ImGui::GetFontSize() * 3.5f;
                    float start_y = (eff_anchor == ImGuiPopupAnchor_AboveItem)
                        ? (pos_y - est_h)
                        : pos_y;
                    ImGui::SetNextWindowPos(ImVec2(pos_x, start_y), ImGuiCond_Always, ImVec2(pivot.x, 0.0f));
                }
            }
        }

        if (st && st->force_close) {
            st->force_close = false;
            st->was_open = false;
            if (ImGui::BeginPopup(str_id, flags)) {
                ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            return false;
        }

        // Enforce 100% opaque PopupBg over translucent Glass windows while keeping
        // ColorStack strictly balanced (BeginPopup paints background before returning).
        bool pushed_opaque_bg = false;
        if (opaque_popup && ImGui::IsPopupOpen(str_id)) {
            ImGui::SetNextWindowBgAlpha(1.0f);
            ImVec4 pop_bg = ImGui::GetStyle().Colors[ImGuiCol_PopupBg];
            pop_bg.w = 1.0f;
            ImGui::PushStyleColor(ImGuiCol_PopupBg, pop_bg);
            pushed_opaque_bg = true;
        }
        bool open = ImGui::BeginPopup(str_id, flags);
        if (pushed_opaque_bg) {
            ImGui::PopStyleColor();
        }
        if (open) {
            if (st) {
                st->last_size = ImGui::GetWindowSize();
                st->last_frame_seen = ImGui::GetFrameCount();
                st->open_frame_count++;
#if defined(IMGEE_POPUP_HAS_IMGUI_INTERNAL) && defined(IMGUI_VERSION)
                if (ImGuiWindow* pop_win = ImGui::GetCurrentWindowRead()) {
                    st->popup_win_id = pop_win->ID;
                    const float border_h = (ImGui::GetStyle().PopupBorderSize > 0.0f)
                        ? (ImGui::GetStyle().PopupBorderSize * 2.0f) : 0.0f;
                    if (pop_win->ContentSize.y > 0.0f) {
                        st->last_content_h = pop_win->ContentSize.y + pop_win->WindowPadding.y * 2.0f + border_h;
                    } else if (!pop_win->Hidden) {
                        st->last_content_h = st->last_size.y;
                    }
                    if (!pop_win->Hidden && !offscreen_settle && !st->side_latched && clamp_to_viewport) {
                        st->side_latched      = true;
                        st->latched_anchor    = st->anchor;
                        st->latched_display_h = ImGui::GetIO().DisplaySize.y;
                    }
                }
#else
                if (st->open_frame_count >= 2 && !offscreen_settle && !st->side_latched && clamp_to_viewport) {
                    st->side_latched      = true;
                    st->latched_anchor    = st->anchor;
                    st->latched_display_h = ImGui::GetIO().DisplaySize.y;
                }
#endif
            }
        } else {
            if (st) {
                st->was_open             = false;
                st->open_frame_count     = 0;
                st->did_offscreen_settle = false;
                st->side_latched         = false;
                st->latched_display_h    = 0.0f;
            }
        }
        return open;
    }

    // ========================================================================
    // Hover-Latching Menu Strip (v1.3.0)
    // ========================================================================

    struct MenuStripConfig {
        ImGuiPopupAnchor anchor            = ImGuiPopupAnchor_Auto; // AboveItem (status bar), BelowItem (menu bar), or Auto
        ImGuiPopupAlign  align             = ImGuiPopupAlign_Auto;  // Left, Right, Center, or Auto
        bool             autoSameLine      = true;                  // Automatically places sibling triggers on one row
        float            itemSpacingX      = -1.0f;                 // < 0 uses style.ItemSpacing.x
        bool             showCaret         = true;                  // Draws procedural vector caret matching anchor direction
        bool             flipCaretOnOpen   = true;                  // Flips caret direction while this menu is open
        bool             matchTriggerWidth = true;                  // Enforce popup min-width >= trigger button width
        bool             dynamicCursors    = true;                  // Active ImGuiMouseCursor_Hand on strip triggers
        ImGuiWindowFlags popupFlags        = 0;                     // Extra flags forwarded to BeginAnchoredPopup
        float            anchorGapY        = FLT_MAX;               // Vertical gap in px (FLT_MAX inherits GetDefaultPopupAnchorGap())
        bool             opaquePopup       = true;                  // Enforce 100% opaque PopupBg even under Glass themes
        bool             clampToViewport   = true;                  // Best-fit horizontal slide-to-fit & vertical flip/clamp/scroll within DisplaySize
    };

    struct MenuStripState {
        bool    is_latched                 = false;                 // True while any menu in this strip is open
        ImGuiID active_menu_id             = 0;                     // ID of currently open menu (0 if closed)
        int     active_menu_index          = -1;                    // 0-based index of currently open menu (-1 if closed)
        ImVec2  last_popup_size            = ImVec2(0.0f, 0.0f);    // Last measured size of active popup (headroom query)

        struct TriggerSlot {
            ImGuiID menu_id  = 0;
            ImVec2  rect_min = ImVec2(0.0f, 0.0f);
            ImVec2  rect_max = ImVec2(0.0f, 0.0f);
            bool    enabled  = true;
        };

        // Internal frame-sync bookkeeping (managed by BeginMenuStrip / BeginStripMenu / EndMenuStrip)
        ImGuiID _hovered_menu_id_prev      = 0;
        ImGuiID _hovered_menu_id_curr      = 0;
        ImGuiID _suppress_click_menu_id    = 0;
        ImGuiID _opened_while_mouse_down_id = 0;
        ImGuiID _pre_switch_target_id      = 0;
        ImVec2  _active_popup_min          = ImVec2(0.0f, 0.0f);
        ImVec2  _active_popup_max          = ImVec2(0.0f, 0.0f);
        bool    _any_open_this_frame       = false;
        int     _item_count                = 0;
        int     _last_frame_seen           = -1;
        // Internal wheel-navigation state inside open strip popups (v1.5.6)
        ImGuiID _wheel_nav_menu_id         = 0;
        int     _wheel_nav_index           = -1;
        int     _wheel_nav_item_count      = 0;
        ImVec2  _wheel_nav_mouse_anchor    = ImVec2(-1.0f, -1.0f);
        std::vector<TriggerSlot> _slots_prev;
        std::vector<TriggerSlot> _slots_curr;
    };

    namespace Detail {
        struct ActiveMenuStripScope {
            ImGuiID         strip_id = 0;
            MenuStripConfig config;
            MenuStripState* state    = nullptr;
        };

        inline std::map<ContextScopedId, MenuStripState>& GetMenuStripStateMap() {
            static std::map<ContextScopedId, MenuStripState> s_Map;
            return s_Map;
        }

        inline std::map<ImGuiContext*, std::vector<ActiveMenuStripScope>>& GetActiveMenuStripStackMap() {
            static std::map<ImGuiContext*, std::vector<ActiveMenuStripScope>> s_Stacks;
            return s_Stacks;
        }

        inline MenuStripState& GetOrCreateMenuStripState(ImGuiID strip_id) {
            ContextScopedId key{ ImGui::GetCurrentContext(), strip_id };
            auto& st = GetMenuStripStateMap()[key];
            const int cur_frame = ImGui::GetFrameCount();
            if (st._last_frame_seen > cur_frame) {
                st = MenuStripState{};
            }
            st._last_frame_seen = cur_frame;
            return st;
        }

        inline MenuStripState* FindMenuStripState(ImGuiID strip_id) {
            ContextScopedId key{ ImGui::GetCurrentContext(), strip_id };
            auto& m = GetMenuStripStateMap();
            auto it = m.find(key);
            if (it == m.end()) return nullptr;
            const int cur_frame = ImGui::GetFrameCount();
            if (it->second._last_frame_seen > cur_frame) {
                it->second = MenuStripState{};
                it->second._last_frame_seen = cur_frame;
                return nullptr;
            }
            return &it->second;
        }
    } // namespace Detail

    /// Opens a hover-latching horizontal menu strip scope.
    /// Passing state = nullptr uses internal (ImGuiContext*, ImGuiID)-keyed storage automatically.
    /// Always pair with EndMenuStrip().
    inline IMGUI_API bool BeginMenuStrip(const char* str_id,
                                         const MenuStripConfig* config = nullptr,
                                         MenuStripState* state = nullptr)
    {
        const char* safe_id = (str_id && str_id[0] != '\0') ? str_id : "##imgee_menu_strip";
        const ImGuiID strip_id = ImGui::GetID(safe_id);
        ImGui::PushID(static_cast<int>(strip_id));

        MenuStripState* st = state ? state : &Detail::GetOrCreateMenuStripState(strip_id);
        const int cur_frame = ImGui::GetFrameCount();
        if (st->_last_frame_seen > cur_frame) {
            *st = MenuStripState{};
        }
        st->_last_frame_seen = cur_frame;

        // Release stale click guards once LMB is no longer held or releasing
        if (!ImGui::IsMouseDown(0) && !ImGui::IsMouseReleased(0)) {
            st->_suppress_click_menu_id     = 0;
            st->_opened_while_mouse_down_id = 0;
        }

        // Determine which enabled trigger slot the mouse is actually over on this frame
        // (ignoring any slot hidden underneath the currently open popup rect).
        ImGuiID live_mouse_slot_id = 0;
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup)) {
            const ImGuiIO& io = ImGui::GetIO();
            const bool has_pop = (st->_active_popup_max.x > st->_active_popup_min.x &&
                                  st->_active_popup_max.y > st->_active_popup_min.y);
            const bool in_pop = has_pop &&
                                (io.MousePos.x >= st->_active_popup_min.x && io.MousePos.x <= st->_active_popup_max.x &&
                                 io.MousePos.y >= st->_active_popup_min.y && io.MousePos.y <= st->_active_popup_max.y);
            if (!in_pop) {
                for (size_t si = 0; si < st->_slots_prev.size(); ++si) {
                    const MenuStripState::TriggerSlot& sl = st->_slots_prev[si];
                    if (sl.enabled &&
                        io.MousePos.x >= sl.rect_min.x && io.MousePos.x <= sl.rect_max.x &&
                        io.MousePos.y >= sl.rect_min.y && io.MousePos.y <= sl.rect_max.y)
                    {
                        live_mouse_slot_id = sl.menu_id;
                        break;
                    }
                }
            }
        }

        // Muscle-memory toggle guard: if the user pressed LMB directly over the currently open
        // trigger, Dear ImGui's popup dismissal will close the popup before Button() fires on
        // release. Record _suppress_click_menu_id so the release click does NOT bounce it back open.
        // Clicking a *sibling* trigger leaves _suppress_click_menu_id == 0 so it switches cleanly!
        if (st->active_menu_id != 0 && ImGui::IsMouseClicked(0)) {
            const bool clicking_active_trigger = (live_mouse_slot_id != 0)
                ? (live_mouse_slot_id == st->active_menu_id)
                : (st->_hovered_menu_id_prev == st->active_menu_id);
            if (clicking_active_trigger) {
                st->_suppress_click_menu_id = st->active_menu_id;
                st->is_latched = false;
            }
        }

        st->_hovered_menu_id_curr = 0;
        st->_pre_switch_target_id = 0;
        st->_any_open_this_frame  = false;
        st->_item_count           = 0;
        st->_slots_curr.clear();

        // Pre-pass hover-switch detection: if latched and mouse has moved onto an enabled sibling
        // trigger, suppress rendering the outgoing popup on this frame so forward glides (A -> B)
        // and direct sibling clicks transition cleanly with zero 1-frame dual-popup overlap!
        if (st->is_latched && st->active_menu_id != 0 &&
            live_mouse_slot_id != 0 && live_mouse_slot_id != st->active_menu_id)
        {
            st->_pre_switch_target_id = live_mouse_slot_id;
        }

        Detail::ActiveMenuStripScope scope;
        scope.strip_id = strip_id;
        if (config) scope.config = *config;
        scope.state = st;
        Detail::GetActiveMenuStripStackMap()[ImGui::GetCurrentContext()].push_back(scope);
        return true;
    }

    /// Submits a menu strip trigger button and opens its anchored popup scope if open.
    /// anchor_override / align_override default to -1 (inherit MenuStripConfig::anchor / align).
    /// Returns true while the menu popup is open (caller MUST call EndStripMenu() iff true).
    inline IMGUI_API bool BeginStripMenu(const char* label,
                                         const char* tooltip_md = nullptr,
                                         bool enabled = true,
                                         float width = 0.0f,
                                         int anchor_override = -1,
                                         int align_override = -1)
    {
        auto& stack = Detail::GetActiveMenuStripStackMap()[ImGui::GetCurrentContext()];
        if (stack.empty() || !stack.back().state) return false;

        Detail::ActiveMenuStripScope& scope = stack.back();
        MenuStripState* st = scope.state;
        const MenuStripConfig& cfg = scope.config;
        const int item_idx = st->_item_count++;

        if (cfg.autoSameLine && item_idx > 0) {
            ImGui::SameLine(0.0f, cfg.itemSpacingX);
        }

        const char* safe_label = label ? label : "";
        const ImGuiID menu_id = ImGui::GetID(safe_label);
        char popup_id[64];
        std::snprintf(popup_id, sizeof(popup_id), "##MenuStrip_%08X", static_cast<unsigned int>(menu_id));

        const ImGuiPopupAnchor resolved_anchor = (anchor_override >= 0)
            ? static_cast<ImGuiPopupAnchor>(anchor_override)
            : cfg.anchor;
        const ImGuiPopupAlign resolved_align = (align_override >= 0)
            ? static_cast<ImGuiPopupAlign>(align_override)
            : cfg.align;

        const ImGuiIO& io = ImGui::GetIO();
        const ImGuiStyle& style = ImGui::GetStyle();
        const float font_size = ImGui::GetFontSize();
        const float btn_h = ImGui::GetFrameHeight();
        const float pad_x = style.FramePadding.x;

        // Determine visible label text (strip ##ID suffix)
        const char* label_end = std::strstr(safe_label, "##");
        if (!label_end) label_end = safe_label + std::strlen(safe_label);
        const ImVec2 text_sz = (label_end > safe_label)
            ? ImGui::CalcTextSize(safe_label, label_end, false)
            : ImVec2(0.0f, font_size);

        const char* down_caret = GetDefaultPulldownCaretDown();
        const char* up_caret   = GetDefaultPulldownCaretUp();
        const bool has_down_caret = (down_caret != nullptr && down_caret[0] != '\0');
        const bool has_up_caret   = (up_caret != nullptr && up_caret[0] != '\0');
        const bool has_any_custom_caret = has_down_caret || has_up_caret;

        float caret_w = 0.0f;
        if (cfg.showCaret) {
            if (has_any_custom_caret) {
                const float w_down = has_down_caret ? ImGui::CalcTextSize(down_caret, nullptr, true).x : 0.0f;
                const float w_up   = has_up_caret   ? ImGui::CalcTextSize(up_caret, nullptr, true).x   : 0.0f;
                caret_w = (std::max)(w_down, w_up);
            } else {
                caret_w = font_size * 0.72f;
            }
        }
        const float caret_gap = (cfg.showCaret && label_end > safe_label) ? (pad_x * 0.65f) : 0.0f;
        const float min_btn_w = pad_x * 2.0f + text_sz.x + caret_gap + caret_w;
        float btn_w = min_btn_w;
        if (width > 0.0f) {
            btn_w = width;
        } else if (width < 0.0f) {
            btn_w = (std::max)(min_btn_w, ImGui::GetContentRegionAvail().x + width);
        }

        const bool was_open_before = ImGui::IsPopupOpen(popup_id);
        const bool show_active_style = (st->_pre_switch_target_id != 0)
            ? (st->_pre_switch_target_id == menu_id)
            : (was_open_before || (st->is_latched && st->active_menu_id == menu_id));

        if (!enabled) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
            ImGui::BeginDisabled(true);
#else
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, style.Alpha * 0.5f);
#endif
        }

        if (show_active_style) {
            ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, style.Colors[ImGuiCol_ButtonActive]);
        }

        char btn_id[80];
        std::snprintf(btn_id, sizeof(btn_id), "##StripBtn_%08X", static_cast<unsigned int>(menu_id));
        const bool raw_clicked = ImGui::Button(btn_id, ImVec2(btn_w, btn_h));
        const bool clicked = enabled && raw_clicked;

        if (show_active_style) {
            ImGui::PopStyleColor(2);
        }

        if (!enabled) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
            ImGui::EndDisabled();
#else
            ImGui::PopStyleVar();
#endif
        }

        const ImVec2 item_min = ImGui::GetItemRectMin();
        const ImVec2 item_max = ImGui::GetItemRectMax();
        {
            MenuStripState::TriggerSlot slot;
            slot.menu_id  = menu_id;
            slot.rect_min = item_min;
            slot.rect_max = item_max;
            slot.enabled  = enabled;
            st->_slots_curr.push_back(slot);
        }

        // Guard against accidentally hover-switching to a sibling trigger hidden behind the open popup
        const bool has_popup_rect = (st->_active_popup_max.x > st->_active_popup_min.x &&
                                     st->_active_popup_max.y > st->_active_popup_min.y);
        const bool mouse_in_active_popup = has_popup_rect &&
                                           (io.MousePos.x >= st->_active_popup_min.x && io.MousePos.x <= st->_active_popup_max.x &&
                                            io.MousePos.y >= st->_active_popup_min.y && io.MousePos.y <= st->_active_popup_max.y);

        ImGuiHoveredFlags hov_flags = ImGuiHoveredFlags_AllowWhenBlockedByPopup;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
        if (!enabled) hov_flags |= ImGuiHoveredFlags_AllowWhenDisabled;
#endif
        const bool raw_hovered = ImGui::IsItemHovered(hov_flags) && !mouse_in_active_popup;
        const bool btn_hovered = enabled && raw_hovered;

        if (btn_hovered) {
            st->_hovered_menu_id_curr = menu_id;
            if (cfg.dynamicCursors) {
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            }
        }

        // Draw crisp trigger label + optional procedural vector caret + Paper Light active ring
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 txt_col = ImGui::GetColorU32(enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled);
        if (show_active_style) {
            const ImVec4 win_bg = style.Colors[ImGuiCol_WindowBg];
            const bool is_light = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
            if (is_light) {
                Detail::AddRectCompat(dl, item_min, item_max, IM_COL32(37, 99, 215, 190), style.FrameRounding, 0, 1.0f);
            }
        }

        const float text_x = item_min.x + pad_x;
        const float text_y = item_min.y + (btn_h - text_sz.y) * 0.5f;
        const float clip_right = cfg.showCaret ? (item_max.x - pad_x - caret_w - caret_gap * 0.5f) : (item_max.x - pad_x);
        if (label_end > safe_label && clip_right > text_x) {
            const ImVec4 clip_rect(text_x, item_min.y, clip_right, item_max.y);
            dl->AddText(ImGui::GetFont(), font_size, ImVec2(text_x, text_y), txt_col,
                        safe_label, label_end, 0.0f, &clip_rect);
        }

        if (cfg.showCaret) {
            ImGuiPopupAnchor eff_anchor = resolved_anchor;
            if (eff_anchor == ImGuiPopupAnchor_Auto) {
                eff_anchor = (item_max.y > io.DisplaySize.y * 0.70f)
                    ? ImGuiPopupAnchor_AboveItem
                    : ImGuiPopupAnchor_BelowItem;
            }
            const bool points_up = (eff_anchor == ImGuiPopupAnchor_AboveItem)
                ? (cfg.flipCaretOnOpen ? !show_active_style : true)
                : (cfg.flipCaretOnOpen ?  show_active_style : false);
            const char* custom_icon = points_up
                ? (has_up_caret ? up_caret : down_caret)
                : (has_down_caret ? down_caret : up_caret);
            if (custom_icon != nullptr && custom_icon[0] != '\0') {
                const ImVec2 icon_sz = ImGui::CalcTextSize(custom_icon, nullptr, true);
                const float icon_x = item_max.x - pad_x - icon_sz.x;
                const float icon_y = item_min.y + (btn_h - icon_sz.y) * 0.5f;
                dl->AddText(ImVec2(icon_x, icon_y), txt_col, custom_icon);
            } else {
                const float arrow_x = item_max.x - pad_x - font_size * 0.85f;
                const float arrow_y = item_min.y + (btn_h - font_size) * 0.5f;
                DrawPulldownArrow(dl, ImVec2(arrow_x, arrow_y), txt_col,
                                  points_up ? ImGuiDir_Up : ImGuiDir_Down, font_size, 0.85f);
            }
        }

        // Open / Hover-Switch / Toggle-Close state transitions
        auto openThisMenu = [&]() {
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
            if (OpenPopupAtItem(popup_id, resolved_anchor, resolved_align, 0, cfg.anchorGapY)) {
                st->is_latched              = true;
                st->active_menu_id          = menu_id;
                st->active_menu_index       = item_idx;
                st->_suppress_click_menu_id = 0;
            }
        };

        const bool sibling_direct_click = enabled && btn_hovered && ImGui::IsMouseClicked(0) &&
                                          (st->active_menu_id != 0) && (st->active_menu_id != menu_id);
        const bool hover_switch = enabled && st->is_latched && btn_hovered &&
                                  !was_open_before && (st->active_menu_id != menu_id);

        if (clicked) {
            if (st->_suppress_click_menu_id == menu_id) {
                // Swallow mouse-release after muscle-memory toggle close on mouse-down
                st->_suppress_click_menu_id = 0;
                st->is_latched = false;
                if (was_open_before) {
                    Detail::AnchoredPopupState& pst = Detail::GetOrCreatePopupState(ImGui::GetID(popup_id));
                    pst.force_close = true;
                    pst.was_open = false;
                }
            } else if (st->_opened_while_mouse_down_id == menu_id) {
                // Already switched/opened on mouse-down of this exact click: keep it open on release!
                st->_opened_while_mouse_down_id = 0;
            } else if (was_open_before) {
                // Single-frame toggle close
                OpenPopupAtItem(popup_id, resolved_anchor, resolved_align, 0, cfg.anchorGapY);
                st->is_latched = false;
                st->active_menu_id = 0;
                st->active_menu_index = -1;
            } else {
                openThisMenu();
            }
        } else if (sibling_direct_click || hover_switch) {
            openThisMenu();
            if (ImGui::IsMouseDown(0)) {
                st->_opened_while_mouse_down_id = menu_id;
            }
        }

        // Stationary TimedTooltip on closed triggers (suppressed while any menu in the strip is open)
        if (tooltip_md && tooltip_md[0] != '\0') {
            const bool allow_tip = !st->is_latched && !was_open_before && raw_hovered;
            Detail::AttachSilentTimedTooltipProxy(menu_id, tooltip_md, allow_tip);
        }

        if (cfg.matchTriggerWidth) {
            ImGui::SetNextWindowSizeConstraints(ImVec2(btn_w, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
        }

        // If a sibling trigger is taking over on this frame, skip rendering the outgoing popup
        if (st->_pre_switch_target_id != 0 && st->_pre_switch_target_id != menu_id) {
            return false;
        }

        const bool popup_open = BeginAnchoredPopup(popup_id, cfg.popupFlags, cfg.opaquePopup, cfg.clampToViewport);
        if (popup_open) {
            const ImVec2 p_pos = ImGui::GetWindowPos();
            const ImVec2 p_sz  = ImGui::GetWindowSize();
            st->_any_open_this_frame = true;
            st->is_latched           = true;
            st->active_menu_id       = menu_id;
            st->active_menu_index    = item_idx;
            st->last_popup_size      = p_sz;
            st->_active_popup_min    = p_pos;
            st->_active_popup_max    = ImVec2(p_pos.x + p_sz.x, p_pos.y + p_sz.y);

            // Reset wheel navigation when entering a different sibling menu popup
            if (st->_wheel_nav_menu_id != menu_id) {
                st->_wheel_nav_menu_id      = menu_id;
                st->_wheel_nav_index        = -1;
                st->_wheel_nav_item_count   = 0;
                st->_wheel_nav_mouse_anchor = ImVec2(-1.0f, -1.0f);
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
                Detail::GetLinkClickToggleState().wheel_latched = false;
#endif
            }

            // Break wheel-driven row focus only on deliberate pointer movement (> 6 px)
            if (st->_wheel_nav_index >= 0) {
                if (std::abs(io.MousePos.x - st->_wheel_nav_mouse_anchor.x) > 6.0f ||
                    std::abs(io.MousePos.y - st->_wheel_nav_mouse_anchor.y) > 6.0f) {
                    st->_wheel_nav_index = -1;
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
                    Detail::GetLinkClickToggleState().wheel_latched = false;
#endif
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                    TimedTooltip::ClearActiveTooltip();
#endif
                }
            }

            const bool popup_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) ||
                                       ImGui::IsWindowHovered() ||
                                       ImGui::IsAnyItemHovered();
            bool wheel_stepped = false;
            if (st->_wheel_nav_item_count > 0 && (popup_hovered || btn_hovered)) {
                if (cfg.dynamicCursors && st->_wheel_nav_index >= 0) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeNS);
                }
                const float clicks = Detail::GetPopupMouseWheel(menu_id, true);
                if (clicks != 0.0f) {
                    const int max_idx = st->_wheel_nav_item_count - 1;
                    if (st->_wheel_nav_index < 0) {
                        st->_wheel_nav_index = (clicks < 0.0f) ? 0 : max_idx;
                    } else {
                        const int dir = (clicks < 0.0f) ? 1 : -1; // Natural List Order (clamped, never auto-fires)
                        int next_idx = st->_wheel_nav_index + dir;
                        if (next_idx < 0) next_idx = 0;
                        if (next_idx > max_idx) next_idx = max_idx;
                        st->_wheel_nav_index = next_idx;
                    }
                    st->_wheel_nav_mouse_anchor = io.MousePos;
                    wheel_stepped = true;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                    TimedTooltip::ClearActiveTooltip();
#endif
                }
            }

            bool enter_pressed = false;
            if (st->_wheel_nav_index >= 0) {
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
                if (Detail::KeepWheelLatchAlive(wheel_stepped)) {
                    st->_wheel_nav_index = -1;
                }
#endif
                if (st->_wheel_nav_index >= 0) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                    enter_pressed = ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                                    ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
#else
                    const int enter_idx = ImGui::GetKeyIndex(ImGuiKey_Enter);
                    const int kp_idx    = ImGui::GetKeyIndex(ImGuiKey_KeyPadEnter);
                    enter_pressed = (enter_idx >= 0 && ImGui::IsKeyPressed(enter_idx, false)) ||
                                    (kp_idx >= 0 && ImGui::IsKeyPressed(kp_idx, false));
#endif
                }
            }

            Detail::StripPopupWheelNavState& nav = Detail::GetStripPopupWheelNavState();
            nav.context           = ImGui::GetCurrentContext();
            nav.frame_count       = ImGui::GetFrameCount();
            nav.active            = true;
            nav.target_index      = st->_wheel_nav_index;
            nav.current_item_idx  = 0;
            nav.total_enabled     = 0;
            nav.activate_enter    = enter_pressed;
            nav.wheel_stepped     = wheel_stepped;
            nav.consumed_activate = false;
            return true;
        }
        return false;
    }

    inline IMGUI_API void EndStripMenu() {
        auto& stack = Detail::GetActiveMenuStripStackMap()[ImGui::GetCurrentContext()];
        if (!stack.empty() && stack.back().state) {
            MenuStripState* st = stack.back().state;
            Detail::StripPopupWheelNavState& nav = Detail::GetStripPopupWheelNavState();
            if (nav.active && nav.context == ImGui::GetCurrentContext() && nav.frame_count == ImGui::GetFrameCount()) {
                st->_wheel_nav_item_count = nav.total_enabled;
                if (nav.total_enabled == 0) {
                    st->_wheel_nav_index = -1;
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
                    Detail::GetLinkClickToggleState().wheel_latched = false;
#endif
                } else if (st->_wheel_nav_index >= 0 && st->_wheel_nav_index >= nav.total_enabled) {
                    st->_wheel_nav_index = nav.total_enabled - 1;
                }
                if (nav.consumed_activate) {
                    st->_wheel_nav_index        = -1;
                    st->_wheel_nav_menu_id      = 0;
                    st->_wheel_nav_item_count   = 0;
                    st->_wheel_nav_mouse_anchor = ImVec2(-1.0f, -1.0f);
                    st->is_latched              = false;
#if defined(IMGUI_LINK_CLICK_RESULT_DEFINED)
                    Detail::GetLinkClickToggleState().wheel_latched = false;
#endif
                }
                nav.active = false;
            }
        }
        ImGui::EndPopup();
    }

    inline IMGUI_API void EndMenuStrip() {
        auto& stack = Detail::GetActiveMenuStripStackMap()[ImGui::GetCurrentContext()];
        if (!stack.empty()) {
            MenuStripState* st = stack.back().state;
            if (st) {
                st->_hovered_menu_id_prev = st->_hovered_menu_id_curr;
                st->_slots_prev.swap(st->_slots_curr);
                st->_slots_curr.clear();
                st->_pre_switch_target_id = 0;
                if (!ImGui::IsMouseDown(0)) {
                    st->_suppress_click_menu_id     = 0;
                    st->_opened_while_mouse_down_id = 0;
                }
                if (!st->_any_open_this_frame) {
                    st->is_latched              = false;
                    st->active_menu_id          = 0;
                    st->active_menu_index       = -1;
                    st->_active_popup_min       = ImVec2(0.0f, 0.0f);
                    st->_active_popup_max       = ImVec2(0.0f, 0.0f);
                    st->_wheel_nav_menu_id      = 0;
                    st->_wheel_nav_index        = -1;
                    st->_wheel_nav_item_count   = 0;
                    st->_wheel_nav_mouse_anchor = ImVec2(-1.0f, -1.0f);
                }
            }
            stack.pop_back();
        }
        ImGui::PopID();
    }

    /// Returns true if any menu inside the specified menu strip is currently open.
    inline IMGUI_API bool IsMenuStripOpen(const char* str_id) {
        if (!str_id || !*str_id) return false;
        const ImGuiID strip_id = ImGui::GetID(str_id);
        const MenuStripState* st = Detail::FindMenuStripState(strip_id);
        return st ? st->is_latched : false;
    }

    /// Returns the last measured pixel size of the active popup inside the specified menu strip.
    inline IMGUI_API ImVec2 GetMenuStripLastPopupSize(const char* str_id) {
        if (!str_id || !*str_id) return ImVec2(0.0f, 0.0f);
        const ImGuiID strip_id = ImGui::GetID(str_id);
        const MenuStripState* st = Detail::FindMenuStripState(strip_id);
        return st ? st->last_popup_size : ImVec2(0.0f, 0.0f);
    }

    // ========================================================================
    // SelectPulldown Widget (For Settings & Inline Datarefs)
    // ========================================================================

    /// Renders a compact 1-line dataref / radio pulldown selector.
    /// - When closed: Renders active item with caret (vector arrow or custom icon font).
    ///   Mouse-wheel events are NOT captured, allowing parent container scrolling without accidental edits.
    /// - When open: Mouse-wheel cycles active selection dynamically without closing popup.
    /// - "Lens UI" tooltip latching: When wheel is spun inside popup, per-item tooltips target
    ///   the newly selected item (*current_item) until mouse moves deliberately (> 6 px).
    /// - Supports directional anchoring (ImGuiPopupAnchor_BelowItem or ImGuiPopupAnchor_AboveItem).
    /// - Optional per-item tooltips displayed on option hover (using TimedTooltip and Markdown if available).
    /// - Supports circular wrapping (wrap = true) and natural list ordering (natural_list_order).
    inline IMGUI_API bool SelectPulldown(const char* label,
                                         int* current_item,
                                         const char* const items[],
                                         int items_count,
                                         const char* const tooltips[] = nullptr,
                                         float width = 0.0f,
                                         ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                         ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                         bool wrap = false,
                                         bool natural_list_order = true)
    {
        if (!current_item || !items || items_count <= 0) return false;
        ImGuiIO& io = ImGui::GetIO();
        ImGuiStyle& style = ImGui::GetStyle();
        float font_size = ImGui::GetFontSize();
        float btn_h = ImGui::GetFrameHeight();
        float pad_x = style.FramePadding.x;

        ImGuiID id = ImGui::GetID(label);
        char popup_id[64];
        std::snprintf(popup_id, sizeof(popup_id), "##SelectPulldown_%08X", (unsigned int)id);

        static ImGuiID s_WheelLatchPulldownID = 0;
        static ImVec2  s_WheelLatchMousePos = ImVec2(-1.0f, -1.0f);

        int cur_idx = *current_item;
        if (cur_idx < 0) cur_idx = 0;
        if (cur_idx >= items_count) cur_idx = items_count - 1;

        const char* preview_text = items[cur_idx];
        if (!preview_text) preview_text = "";

        bool is_open = ImGui::IsPopupOpen(popup_id);

        // Reset wheel latch if popup closed
        if (!is_open && s_WheelLatchPulldownID == id) {
            s_WheelLatchPulldownID = 0;
        }

        // Determine caret direction & custom icon string:
        // Anchored above (e.g. status bar): closed points UP (▲), open points DOWN (▼).
        // Anchored below (e.g. dropdown): closed points DOWN (▼), open points UP (▲).
        bool points_up = (anchor == ImGuiPopupAnchor_AboveItem) ? !is_open : is_open;

        const char* down_caret = GetDefaultPulldownCaretDown();
        const char* up_caret   = GetDefaultPulldownCaretUp();
        const char* custom_icon = points_up ? (up_caret ? up_caret : down_caret) : down_caret;
        bool has_custom_icon = (custom_icon != nullptr && custom_icon[0] != '\0');

        // Calculate button width:
        ImVec2 text_sz = ImGui::CalcTextSize(preview_text, nullptr, true);
        float arrow_w = has_custom_icon 
            ? ImGui::CalcTextSize(custom_icon, nullptr, true).x 
            : (font_size * 0.85f);
        float arrow_zone_w = arrow_w + pad_x;
        float min_btn_w = text_sz.x + pad_x * 2.0f + arrow_zone_w;

        float btn_w = min_btn_w;
        if (width > 0.0f) {
            btn_w = width;
        } else if (width < 0.0f) {
            btn_w = (std::max)(min_btn_w, ImGui::GetContentRegionAvail().x + width);
        }

        if (is_open) {
            ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonHovered]);
        }

        std::string btn_id = std::string("##") + popup_id;
        bool clicked = ImGui::Button(btn_id.c_str(), ImVec2(btn_w, btn_h));
        ImGuiHoveredFlags hover_flags = is_open ? ImGuiHoveredFlags_AllowWhenBlockedByPopup : ImGuiHoveredFlags_None;
        bool btn_hovered = ImGui::IsItemHovered(hover_flags);
        if (btn_hovered) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (is_open) {
            ImGui::PopStyleColor();
        }

        // Draw caret / arrow docked at the right edge of the button, and clip preview
        // text strictly to the left of the caret zone so narrow explicit widths never collide:
        ImVec2 item_min = ImGui::GetItemRectMin();
        ImVec2 item_max = ImGui::GetItemRectMax();
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        ImU32 icon_col = ImGui::GetColorU32(ImGuiCol_Text);

        float icon_left_x = item_max.x - pad_x;
        if (has_custom_icon) {
            ImVec2 icon_sz = ImGui::CalcTextSize(custom_icon, nullptr, true);
            icon_left_x = item_max.x - pad_x - icon_sz.x;
            ImVec2 icon_pos(icon_left_x, item_min.y + (btn_h - icon_sz.y) * 0.5f);
            draw_list->AddText(icon_pos, icon_col, custom_icon);
        } else {
            ImGuiDir arrow_dir = points_up ? ImGuiDir_Up : ImGuiDir_Down;
            icon_left_x = item_max.x - pad_x - font_size * 0.85f;
            ImVec2 arrow_pos(icon_left_x, item_min.y + (btn_h - font_size) * 0.5f);
            DrawPulldownArrow(draw_list, arrow_pos, icon_col, arrow_dir, font_size, 1.0f);
        }

        const char* preview_end = std::strstr(preview_text, "##");
        if (!preview_end) {
            preview_end = preview_text + std::strlen(preview_text);
        }
        float text_clip_max_x = (std::max)(item_min.x + pad_x, icon_left_x - pad_x * 0.5f);
        if (preview_end > preview_text && text_clip_max_x > item_min.x + pad_x) {
            ImVec4 clip_rect(item_min.x + pad_x, item_min.y, text_clip_max_x, item_max.y);
            ImVec2 text_pos(item_min.x + pad_x, item_min.y + (btn_h - text_sz.y) * 0.5f);
            draw_list->AddText(ImGui::GetFont(), font_size, text_pos, icon_col,
                               preview_text, preview_end, 0.0f, &clip_rect);
        }

        bool value_changed = false;
        if (clicked) {
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
            TimedTooltip::ClearActiveTooltip();
            TimedTooltip::MarkItemInteracted();
#endif
            OpenPopupAtItem(popup_id, anchor, align);
        }

        // Enforce popup minimum width to match button width
        ImGui::SetNextWindowSizeConstraints(ImVec2(btn_w, 0.0f), ImVec2(FLT_MAX, FLT_MAX));

        // Render options inside open popup
        if (BeginAnchoredPopup(popup_id)) {
            // Break the wheel-selection tooltip latch only when the mouse moves deliberately (> 6 px),
            // ignoring tiny 1-2 px physical mouse jiggles while spinning a notched scroll wheel:
            if (s_WheelLatchPulldownID == id) {
                if (std::abs(io.MousePos.x - s_WheelLatchMousePos.x) > 6.0f ||
                    std::abs(io.MousePos.y - s_WheelLatchMousePos.y) > 6.0f) {
                    s_WheelLatchPulldownID = 0;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                    TimedTooltip::ClearActiveTooltip();
#endif
                }
            }

            bool popup_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) ||
                                 ImGui::IsWindowHovered() ||
                                 ImGui::IsAnyItemHovered();
            bool wheel_stepped = false;

            // In-menu wheel cycling: allow spinning while hovering popup items OR the opener button!
            if (popup_hovered || btn_hovered) {
                ImGui::Detail::MarkWheelWidgetHovered();
                ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeNS);
                float clicks = Detail::GetPopupMouseWheel(id, true);
                if (clicks != 0.0f) {
                    s_WheelLatchPulldownID = id;
                    s_WheelLatchMousePos = io.MousePos;
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                    TimedTooltip::ClearActiveTooltip();
#endif
                    if (Detail::CycleIndex(current_item, 0, items_count - 1, clicks, wrap, natural_list_order)) {
                        value_changed = true;
                        wheel_stepped = true;
                    }
                }
            }

            for (int i = 0; i < items_count; i++) {
                ImGui::PushID(i);
                const char* item_text = items[i] ? items[i] : "*Unknown item*";
                bool is_selected = (i == *current_item);
                if (ImGui::Selectable(item_text, is_selected)) {
                    s_WheelLatchPulldownID = 0;
                    if (*current_item != i) {
                        *current_item = i;
                        value_changed = true;
                    }
                }
                bool item_hovered = ImGui::IsItemHovered();
                if (item_hovered) {
                    ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_ResizeNS);
                }
                if (tooltips && tooltips[i] && tooltips[i][0] != '\0') {
                    bool tooltip_target = (s_WheelLatchPulldownID == id)
                                          ? ((i == *current_item) && !wheel_stepped)
                                          : item_hovered;
                    Detail::AttachTooltipProxy(ImGui::GetItemID(), tooltips[i], tooltip_target);
                }
                if (is_selected) {
                    ImGui::SetItemDefaultFocus();
                    if (wheel_stepped) {
                        ImGui::SetScrollHereY();
                    }
                }
                ImGui::PopID();
            }

            ImGui::EndPopup();
        }

        return value_changed;
    }

    /// std::vector overload of SelectPulldown
    inline IMGUI_API bool SelectPulldown(const char* label,
                                         int* current_item,
                                         const std::vector<std::string>& items,
                                         const std::vector<std::string>* tooltips = nullptr,
                                         float width = 0.0f,
                                         ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                         ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                         bool wrap = false,
                                         bool natural_list_order = true)
    {
        if (!current_item || items.empty()) return false;
        std::vector<const char*> item_ptrs;
        item_ptrs.reserve(items.size());
        for (const auto& s : items) item_ptrs.push_back(s.c_str());

        std::vector<const char*> tip_ptrs;
        if (tooltips && tooltips->size() == items.size()) {
            tip_ptrs.reserve(tooltips->size());
            for (const auto& t : *tooltips) tip_ptrs.push_back(t.c_str());
        }

        return SelectPulldown(label, current_item, item_ptrs.data(), (int)item_ptrs.size(),
                              tip_ptrs.empty() ? nullptr : tip_ptrs.data(), width, anchor, align,
                              wrap, natural_list_order);
    }

    // ========================================================================
    // Explicit Markdown Shorthands & Sub-Namespace Aliases
    // ========================================================================

    /// Explicit Markdown alias: ImGui::SelectPulldownMD(...)
    inline IMGUI_API bool SelectPulldownMD(const char* label,
                                           int* current_item,
                                           const char* const items[],
                                           int items_count,
                                           const char* const tooltips[] = nullptr,
                                           float width = 0.0f,
                                           ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                           ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                           bool wrap = false,
                                           bool natural_list_order = true)
    {
        return SelectPulldown(label, current_item, items, items_count, tooltips, width, anchor, align, wrap, natural_list_order);
    }

    /// Explicit Markdown alias (std::vector overload): ImGui::SelectPulldownMD(...)
    inline IMGUI_API bool SelectPulldownMD(const char* label,
                                           int* current_item,
                                           const std::vector<std::string>& items,
                                           const std::vector<std::string>* tooltips = nullptr,
                                           float width = 0.0f,
                                           ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                           ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                           bool wrap = false,
                                           bool natural_list_order = true)
    {
        return SelectPulldown(label, current_item, items, tooltips, width, anchor, align, wrap, natural_list_order);
    }

    namespace Markdown {
        /// Sub-namespace alias: ImGui::Markdown::SelectPulldown(...) / ImGui::MD::SelectPulldown(...)
        inline bool SelectPulldown(const char* label,
                                   int* current_item,
                                   const char* const items[],
                                   int items_count,
                                   const char* const tooltips[] = nullptr,
                                   float width = 0.0f,
                                   ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                   ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                   bool wrap = false,
                                   bool natural_list_order = true)
        {
            return ImGui::SelectPulldown(label, current_item, items, items_count, tooltips, width, anchor, align, wrap, natural_list_order);
        }

        inline bool SelectPulldown(const char* label,
                                   int* current_item,
                                   const std::vector<std::string>& items,
                                   const std::vector<std::string>* tooltips = nullptr,
                                   float width = 0.0f,
                                   ImGuiPopupAnchor anchor = ImGuiPopupAnchor_BelowItem,
                                   ImGuiPopupAlign align = ImGuiPopupAlign_Left,
                                   bool wrap = false,
                                   bool natural_list_order = true)
        {
            return ImGui::SelectPulldown(label, current_item, items, tooltips, width, anchor, align, wrap, natural_list_order);
        }
    } // namespace Markdown

    namespace MD = Markdown;

} // namespace ImGui

#endif // !CONTRIB_DISABLE_POPUP_MENUS

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_POPUP_MENUS_H
