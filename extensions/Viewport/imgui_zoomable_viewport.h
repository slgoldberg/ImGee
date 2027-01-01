// ============================================================================
// ImGee Extension: Two-Layer Zoomable Viewport (imgui_zoomable_viewport.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Standalone Dear ImGui helper for rendering unscaled 1.0x header/toolbar/
// footer chrome alongside a scrollable Nx-zoomed ([0.50x .. 2.50x]) inner
// content child window, with zero host-SDK dependencies (and optional opt-in
// Ctrl/Cmd+MouseWheel zoom via state.enable_ctrl_wheel).
//
// Usage:
//   static ImGui::ZoomableViewportState s_DocZoom;
//
//   // 1. Fixed 1.0x header / toolbar chrome:
//   ImGui::TextUnformatted("User Guide");
//   ImGui::SameLine();
//   ImGui::ZoomViewportControls(s_DocZoom);
//
//   // 2. Scrollable Nx-zoomed content body (always pair Begin/End!):
//   if (ImGui::BeginZoomedViewport("##DocBody", s_DocZoom, ImVec2(0.0f, -28.0f))) {
//       ImGui::MarkdownExt(markdownText, markdownLen, &mdCfg);
//   }
//   ImGui::EndZoomedViewport();
//
//   // 3. Fixed 1.0x footer chrome:
//   ImGui::TextDisabled("Page 1 of 4");
// ============================================================================

#pragma once

#ifndef IMGUI_ZOOMABLE_VIEWPORT_H
#define IMGUI_ZOOMABLE_VIEWPORT_H

#if !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && \
    !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && \
    !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif
#if defined(__has_include)
    #if __has_include("imgui.h")
        #include "imgui.h"
    #else
        #include <imgui.h>
    #endif
    #if __has_include("imgui_internal.h")
        #include "imgui_internal.h"
    #elif __has_include(<imgui_internal.h>)
        #include <imgui_internal.h>
    #endif
#else
    #include "imgui.h"
    #include "imgui_internal.h"
#endif

#include <cmath>
#include <cstdio>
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

#ifndef IMGEE_INTERNAL_COMPAT_DEFINED
#define IMGEE_INTERNAL_COMPAT_DEFINED
namespace ImGui {
namespace ImGeeCompat {
    inline void PushFont(ImFont* font) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        ImGui::PushFont(font, font ? font->LegacySize : 0.0f);
#else
        ImGui::PushFont(font);
#endif
    }
    inline void Image(ImTextureID user_texture_id, const ImVec2& image_size, const ImVec2& uv0 = ImVec2(0, 0), const ImVec2& uv1 = ImVec2(1, 1), const ImVec4& tint_col = ImVec4(1, 1, 1, 1), const ImVec4& border_col = ImVec4(0, 0, 0, 0)) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
        if (border_col.w > 0.0f) {
            const float border_size = ImGui::GetStyle().ImageBorderSize;
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, border_size > 1.0f ? border_size : 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Border, border_col);
            ImGui::ImageWithBg(user_texture_id, image_size, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_ImageBorderSize, 0.0f);
            ImGui::ImageWithBg(user_texture_id, image_size, uv0, uv1, ImVec4(0, 0, 0, 0), tint_col);
            ImGui::PopStyleVar();
        }
#else
        ImGui::Image(user_texture_id, image_size, uv0, uv1, tint_col, border_col);
#endif
    }
    inline void SetWindowFontScale(float scale) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200) && defined(IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window) {
            window->FontWindowScale = scale;
            ImGui::UpdateCurrentFontSize(0.0f);
        }
#else
        ImGui::SetWindowFontScale(scale);
#endif
    }
} // namespace ImGeeCompat
} // namespace ImGui
#endif // IMGEE_INTERNAL_COMPAT_DEFINED

namespace ImGui {

struct ZoomableViewportState {
    float  zoom              = 1.0f;                 // Active content zoom multiplier (1.0f == 100%)
    float  default_zoom      = 1.0f;                 // Baseline zoom restored by ResetZoom()
    float  last_zoom         = 1.0f;                 // A/B undo memory for ToggleResetZoom()
    float  min_zoom          = 0.50f;                // Minimum clamped zoom (default: 50%)
    float  max_zoom          = 2.50f;                // Maximum clamped zoom (default: 250%)
    float  wheel_step        = 0.05f;                // Zoom increment per mouse-wheel notch (5%)
    float  button_step       = 0.10f;                // Zoom increment per [-]/[+] button press (10%)
    bool   enable_ctrl_wheel       = false;                // Optional opt-in Ctrl+Wheel (and Cmd+Wheel on macOS) zoom
    bool   preserve_scroll_on_zoom = true;                 // Preserve proportional scroll position across zoom/width changes (0=top, 1=bottom tail-follow)
    bool   border                  = false;                // Draw outer border around the content child
    ImVec2 content_padding         = ImVec2(-1.0f, -1.0f); // Optional inner padding (-1 = inherit style.WindowPadding)

    // Internal scope state managed by BeginZoomedViewport / EndZoomedViewport:
    int    _pushed_style_vars       = 0;
    float  _saved_parent_font_scale = 1.0f;
    bool   _zoom_changed_this_frame = false;
    bool   _scroll_track_init       = false;
    bool   _scroll_restore_pending  = false;
    bool   _scroll_layout_changed   = false;
    float  _last_scroll_y           = 0.0f;
    float  _last_scroll_max_y       = 0.0f;
    float  _last_eff_zoom           = -1.0f;
    float  _last_avail_w            = -1.0f;
    float  _scroll_anchor_frac      = -1.0f; // < 0 = unlatched; 0.0 = top pin; 1.0 = bottom tail-follow
    float  _last_applied_scroll_y   = -1.0f;

    float Clamp(float candidate) const {
        const float lo = (min_zoom > 0.05f) ? min_zoom : 0.05f;
        const float hi = (max_zoom >= lo) ? max_zoom : lo;
        if (candidate < lo) return lo;
        if (candidate > hi) return hi;
        return candidate;
    }

    bool SetZoom(float target_zoom) {
        const float clamped = std::round(Clamp(target_zoom) * 1000.0f) / 1000.0f;
        if (std::fabs(clamped - zoom) > 0.0005f) {
            zoom = clamped;
            return true;
        }
        zoom = clamped;
        return false;
    }

    bool StepZoom(float delta) {
        return SetZoom(zoom + delta);
    }

    bool ResetZoom() {
        const float base = Clamp(default_zoom);
        if (std::fabs(zoom - base) > 0.0005f) {
            last_zoom = zoom;
            zoom = base;
            return true;
        }
        zoom = base;
        return false;
    }

    bool ToggleResetZoom() {
        const float base = Clamp(default_zoom);
        if (std::fabs(zoom - base) > 0.0005f) {
            last_zoom = zoom;
            zoom = base;
            return true;
        }
        const float prev = Clamp(last_zoom);
        if (std::fabs(prev - base) > 0.0005f) {
            zoom = prev;
            return true;
        }
        return false;
    }

    int GetZoomPercent() const {
        return static_cast<int>(std::round(zoom * 100.0f));
    }
};

namespace ZoomViewportDetail {
    inline std::vector<ZoomableViewportState*>& GetActiveViewportStack() {
        static std::vector<ZoomableViewportState*> s_Stack;
        return s_Stack;
    }

    inline bool IsZoomModifierHeld(const ImGuiIO& io) {
#if defined(__APPLE__)
        return io.KeyCtrl || io.KeySuper;
#else
        return io.KeyCtrl || (io.ConfigMacOSXBehaviors && io.KeySuper);
#endif
    }
} // namespace ZoomViewportDetail

inline bool SetViewportZoom(ZoomableViewportState& state, float target_zoom) {
    return state.SetZoom(target_zoom);
}

inline bool StepViewportZoom(ZoomableViewportState& state, float delta) {
    return state.StepZoom(delta);
}

inline bool ResetViewportZoom(ZoomableViewportState& state, bool allow_undo_toggle = false) {
    return allow_undo_toggle ? state.ToggleResetZoom() : state.ResetZoom();
}

// Begins a scrollable inner child viewport whose content is scaled by state.zoom
// (composed multiplicatively with optional parent_scale when embedded inside a zoomed host),
// while leaving all surrounding parent window chrome at its own scale.
// Always pair with ImGui::EndZoomedViewport() (unconditionally, matching ImGui::BeginChild).
inline bool BeginZoomedViewport(
    const char* str_id,
    ZoomableViewportState& state,
    const ImVec2& size = ImVec2(0.0f, 0.0f),
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_HorizontalScrollbar,
    float parent_scale = 1.0f)
{
    state.zoom = state.Clamp(state.zoom);
    state._pushed_style_vars = 0;
    state._zoom_changed_this_frame = false;

    const float safe_parent_scale = (parent_scale > 0.05f)
        ? ((std::fabs(parent_scale - 1.0f) < 0.0005f) ? 1.0f : ImClamp(parent_scale, 0.35f, 3.00f))
        : 1.0f;

    ImGuiWindow* parent_win = ImGui::GetCurrentWindow();
    state._saved_parent_font_scale = parent_win ? parent_win->FontWindowScale : 1.0f;

    const bool has_custom_padding = (state.content_padding.x >= 0.0f && state.content_padding.y >= 0.0f);
    if (has_custom_padding) {
        const ImVec2 eff_pad = (safe_parent_scale == 1.0f)
            ? state.content_padding
            : ImVec2(std::floor(state.content_padding.x * safe_parent_scale + 0.5f),
                     std::floor(state.content_padding.y * safe_parent_scale + 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, eff_pad);
        state._pushed_style_vars++;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const bool mod_held = state.enable_ctrl_wheel && ZoomViewportDetail::IsZoomModifierHeld(io);

    ImGuiWindowFlags effective_flags = window_flags;
    if (mod_held) {
        // Prevent vertical page scroll jump while Ctrl/Cmd+MouseWheel zooming
        effective_flags |= ImGuiWindowFlags_NoScrollWithMouse;
    }

    const bool use_window_padding = has_custom_padding || state.border;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19090)
    ImGuiChildFlags child_flags = state.border ? ImGuiChildFlags_Borders : ImGuiChildFlags_None;
    if (use_window_padding) child_flags |= ImGuiChildFlags_AlwaysUseWindowPadding;
    const bool visible = ImGui::BeginChild(str_id ? str_id : "##imgee_zoomed_viewport", size, child_flags, effective_flags);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    ImGuiChildFlags child_flags = state.border ? ImGuiChildFlags_Border : ImGuiChildFlags_None;
    if (use_window_padding) child_flags |= ImGuiChildFlags_AlwaysUseWindowPadding;
    const bool visible = ImGui::BeginChild(str_id ? str_id : "##imgee_zoomed_viewport", size, child_flags, effective_flags);
#else
    if (use_window_padding) effective_flags |= ImGuiWindowFlags_AlwaysUseWindowPadding;
    const bool visible = ImGui::BeginChild(str_id ? str_id : "##imgee_zoomed_viewport", size, state.border, effective_flags);
#endif

    ZoomViewportDetail::GetActiveViewportStack().push_back(&state);

    if (visible && mod_held && std::fabs(io.MouseWheel) > 0.0001f) {
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
            const float wheel = io.MouseWheel;
            const float notches = (std::fabs(wheel) < 1.0f) ? wheel : std::round(wheel);
            state._zoom_changed_this_frame = state.StepZoom(notches * state.wheel_step);
            ImGui::GetIO().MouseWheel = 0.0f;
        }
    }

    const float effective_zoom = (safe_parent_scale == 1.0f)
        ? state.zoom
        : ImClamp(state.zoom * safe_parent_scale, 0.35f, 3.50f);
    ImGui::ImGeeCompat::SetWindowFontScale(effective_zoom);

    state._scroll_layout_changed = false;
    if (visible && state.preserve_scroll_on_zoom) {
        const float cur_scroll_y     = ImGui::GetScrollY();
        const float cur_scroll_max_y = ImGui::GetScrollMaxY();
        const float cur_avail_w      = ImGui::GetContentRegionAvail().x;

        if (!state._scroll_track_init) {
            state._scroll_track_init      = true;
            state._last_eff_zoom          = effective_zoom;
            state._last_avail_w           = cur_avail_w;
            state._last_scroll_y          = cur_scroll_y;
            state._last_scroll_max_y      = cur_scroll_max_y;
            state._scroll_anchor_frac     = -1.0f;
            state._scroll_restore_pending = false;
            state._last_applied_scroll_y  = -1.0f;
        } else {
            const bool layout_changed =
                std::fabs(effective_zoom - state._last_eff_zoom) > 0.001f ||
                std::fabs(cur_avail_w - state._last_avail_w) > 0.5f;

            if (layout_changed) {
                // Latch proportional scroll fraction once across consecutive zoom/resize frames (zero drift)
                if (state._scroll_anchor_frac < 0.0f) {
                    const float ref_max = (cur_scroll_max_y > 4.0f) ? cur_scroll_max_y : state._last_scroll_max_y;
                    if (ref_max > 4.0f) {
                        if (cur_scroll_y <= 2.0f) {
                            state._scroll_anchor_frac = 0.0f;
                        } else if (cur_scroll_y >= ref_max - 4.0f) {
                            state._scroll_anchor_frac = 1.0f;
                        } else {
                            state._scroll_anchor_frac = ImClamp(cur_scroll_y / ref_max, 0.0f, 1.0f);
                        }
                    }
                }
                state._scroll_layout_changed  = true;
                state._scroll_restore_pending = (state._scroll_anchor_frac >= 0.0f);
                state._last_eff_zoom          = effective_zoom;
                state._last_avail_w           = cur_avail_w;
            } else if (state._scroll_anchor_frac >= 0.0f) {
                if (state._scroll_restore_pending) {
                    // Apply exact restoration once ImGui has finalized ScrollMaxY for the new layout
                    const float target_y = (state._scroll_anchor_frac >= 0.9999f)
                        ? cur_scroll_max_y
                        : ImClamp(state._scroll_anchor_frac * cur_scroll_max_y, 0.0f, cur_scroll_max_y);
                    if (std::fabs(cur_scroll_y - target_y) > 0.5f) {
                        ImGui::SetScrollY(target_y);
                    }
                    state._last_applied_scroll_y  = target_y;
                    state._scroll_restore_pending = false;
                } else {
                    const bool at_pinned_bottom = (state._scroll_anchor_frac >= 0.9999f) &&
                                                  (cur_scroll_max_y > 4.0f) &&
                                                  (cur_scroll_y >= cur_scroll_max_y - 4.0f);
                    const bool at_pinned_top    = (state._scroll_anchor_frac <= 0.0001f) &&
                                                  (cur_scroll_y <= 2.0f);
                    const bool user_scrolled =
                        !at_pinned_bottom && !at_pinned_top &&
                        ((state._last_applied_scroll_y >= 0.0f)
                            ? (std::fabs(cur_scroll_y - state._last_applied_scroll_y) > 1.5f)
                            : (std::fabs(cur_scroll_y - state._last_scroll_y) > 1.5f));
                    if (user_scrolled) {
                        state._scroll_anchor_frac    = -1.0f;
                        state._last_applied_scroll_y = -1.0f;
                    } else if (std::fabs(cur_scroll_max_y - state._last_scroll_max_y) > 1.0f && cur_scroll_max_y > 4.0f) {
                        const float target_y = (state._scroll_anchor_frac >= 0.9999f)
                            ? cur_scroll_max_y
                            : ImClamp(state._scroll_anchor_frac * cur_scroll_max_y, 0.0f, cur_scroll_max_y);
                        if (std::fabs(cur_scroll_y - target_y) > 0.5f) {
                            ImGui::SetScrollY(target_y);
                        }
                        state._last_applied_scroll_y = target_y;
                    }
                }
            }
            state._last_scroll_y     = cur_scroll_y;
            state._last_scroll_max_y = cur_scroll_max_y;
        }
    } else if (!state.preserve_scroll_on_zoom) {
        state._scroll_anchor_frac     = -1.0f;
        state._scroll_restore_pending = false;
        state._last_applied_scroll_y  = -1.0f;
    }

    return visible;
}

inline void EndZoomedViewport(ZoomableViewportState& state) {
    // Immediate same-frame scroll estimate on layout-change frames so the very next frame
    // already opens near the exact target (refined against finalized ScrollMaxY on next Begin).
    if (state.preserve_scroll_on_zoom && state._scroll_layout_changed && state._scroll_anchor_frac >= 0.0f) {
        if (ImGuiWindow* w = ImGui::GetCurrentWindow()) {
            const float content_h = ImMax(0.0f, w->DC.CursorMaxPos.y - w->DC.CursorStartPos.y);
            const float inner_h   = w->InnerRect.GetHeight();
            const float est_max   = ImMax(0.0f, content_h + w->WindowPadding.y * 2.0f - inner_h);
            const float target_y  = (state._scroll_anchor_frac >= 0.9999f)
                ? est_max
                : ImClamp(state._scroll_anchor_frac * est_max, 0.0f, est_max);
            ImGui::SetScrollY(target_y);
            state._last_applied_scroll_y = target_y;
        }
    }
    state._scroll_layout_changed = false;

    std::vector<ZoomableViewportState*>& stack = ZoomViewportDetail::GetActiveViewportStack();
    if (!stack.empty() && stack.back() == &state) {
        stack.pop_back();
    } else {
        for (size_t i = stack.size(); i > 0; --i) {
            if (stack[i - 1] == &state) {
                stack.erase(stack.begin() + static_cast<std::ptrdiff_t>(i - 1));
                break;
            }
        }
    }

    ImGui::EndChild();

    if (state._pushed_style_vars > 0) {
        ImGui::PopStyleVar(state._pushed_style_vars);
        state._pushed_style_vars = 0;
    }

    // Ensure parent window chrome scale remains pristine after exiting child scope
    ImGuiWindow* restored_win = ImGui::GetCurrentWindow();
    if (restored_win && std::fabs(restored_win->FontWindowScale - state._saved_parent_font_scale) > 0.0001f) {
        ImGui::ImGeeCompat::SetWindowFontScale(state._saved_parent_font_scale);
    }
}

inline void EndZoomedViewport() {
    std::vector<ZoomableViewportState*>& stack = ZoomViewportDetail::GetActiveViewportStack();
    if (!stack.empty() && stack.back() != nullptr) {
        ZoomableViewportState* top = stack.back();
        EndZoomedViewport(*top);
    } else {
        if (!stack.empty()) stack.pop_back();
        ImGui::EndChild();
    }
}

// Compact 1.0x toolbar control cluster: [-] [100%] [+]
// Clicking the percentage button toggles between default_zoom and the previous custom zoom.
// Hovering over the percentage button and scrolling the mouse wheel steps zoom.
inline bool ZoomViewportControls(ZoomableViewportState& state, const char* id_suffix = "##imgee_zoom_ctrl") {
    bool changed = false;
    ImGui::PushID(id_suffix ? id_suffix : "##imgee_zoom_ctrl");

    const float lo = (state.min_zoom > 0.05f) ? state.min_zoom : 0.05f;
    const float hi = (state.max_zoom >= lo) ? state.max_zoom : lo;
    const bool at_min = (state.zoom <= lo + 0.001f);
    const bool at_max = (state.zoom >= hi - 0.001f);

    const float btn_h = ImGui::GetFrameHeight();
    const ImVec2 step_sz(btn_h, btn_h);

    // 1. [-] Repeating Zoom-Out Stepper
    if (at_min) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
#else
    ImGui::PushButtonRepeat(true);
#endif
    if (ImGui::Button("-##zoom_out", step_sz) && !at_min) {
        changed |= state.StepZoom(-state.button_step);
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::MarkItemInteracted();
#endif
    }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PopItemFlag();
#else
    ImGui::PopButtonRepeat();
#endif
    if (!at_min && ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
    if (at_min) ImGui::PopStyleVar();

    ImGui::SameLine(0.0f, 3.0f);

    // 2. [ 100% ] Reset / A/B Undo Button + Mouse-Wheel Zoom
    // Use ### (stable ID) so changing the percentage text never alters ImGuiID or resets TimedTooltip latches.
    char pct_label[32];
    std::snprintf(pct_label, sizeof(pct_label), "%d%%###zoom_reset", state.GetZoomPercent());
    const float pct_w = ImMax(52.0f, ImGui::CalcTextSize("250%").x + ImGui::GetStyle().FramePadding.x * 2.0f);
    if (ImGui::Button(pct_label, ImVec2(pct_w, btn_h))) {
        changed |= state.ToggleResetZoom();
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::MarkItemInteracted();
#endif
    }
    if (ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::Detail::MarkWheelWidgetHovered();
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) {
            changed |= state.StepZoom(wheel * state.wheel_step);
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
            ImGui::TimedTooltip::MarkItemInteracted();
#endif
        }
    }

    ImGui::SameLine(0.0f, 3.0f);

    // 3. [+] Repeating Zoom-In Stepper
    if (at_max) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.45f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
#else
    ImGui::PushButtonRepeat(true);
#endif
    if (ImGui::Button("+##zoom_in", step_sz) && !at_max) {
        changed |= state.StepZoom(state.button_step);
#if defined(IMGUI_TOOLTIP_EXT_READY) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::MarkItemInteracted();
#endif
    }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
    ImGui::PopItemFlag();
#else
    ImGui::PopButtonRepeat();
#endif
    if (!at_max && ImGui::IsItemHovered()) {
        ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
    }
    if (at_max) ImGui::PopStyleVar();

    ImGui::PopID();
    return changed;
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // !IMGEE_DISABLE_ZOOMABLE_VIEWPORT
#endif // IMGUI_ZOOMABLE_VIEWPORT_H
