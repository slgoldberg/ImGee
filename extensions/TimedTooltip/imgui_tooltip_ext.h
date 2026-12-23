// ============================================================================
// ImGee Extension: TimedTooltip (extensions/TimedTooltip/imgui_tooltip_ext.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Contributors:
//   - Steven L. Goldberg: Stationary positioning, edge-docking, wiggle-latch,
//     hermetic style isolation, auto-wrapping, and Markdown synergy.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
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
    !defined(IMGWINDOW_DISABLE_CONTRIB_TIMED_TOOLTIP)
#ifndef IMGUI_TOOLTIP_EXT_H
#define IMGUI_TOOLTIP_EXT_H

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
#else
    #include "imgui_internal.h"
    #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif
#endif
#if !defined(IMGUI_CONTRIB_INTERNAL_INCLUDED) && (defined(IMGUI_WINDOW_HARD_MIN_SIZE) || defined(IMGUI_INTERNAL_H))
    #define IMGUI_CONTRIB_INTERNAL_INCLUDED 1
#endif
#include <map>
#include <unordered_map>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

#ifndef IMGUI_PRINTFARGS
#if defined(__clang__) || defined(__GNUC__)
#define IMGUI_PRINTFARGS(FMT, X) __attribute__((format(printf, FMT, X)))
#else
#define IMGUI_PRINTFARGS(FMT, X)
#endif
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
#endif

namespace ImGui {
namespace TimedTooltip {

    enum TooltipFontScalePolicy {
        TooltipFontScale_Damped = 0,    // Default: Open-sky 1.0x floor + upper dampening curve
        TooltipFontScale_FixedChrome,   // Strategy A: Strictly 1.0x baseline (monitor DPI only)
        TooltipFontScale_LinearInherit  // Legacy 1:1 coupling (SetWindowFontScale(S_win))
    };

    inline TooltipFontScalePolicy& GetDefaultFontScalePolicy() {
        static TooltipFontScalePolicy s_DefaultPolicy = TooltipFontScale_Damped;
        return s_DefaultPolicy;
    }
    inline void SetDefaultFontScalePolicy(TooltipFontScalePolicy policy) {
        GetDefaultFontScalePolicy() = policy;
    }
    inline void SetFontScalePolicy(TooltipFontScalePolicy policy) {
        SetDefaultFontScalePolicy(policy);
    }

    struct TooltipFontScaleConfig {
        TooltipFontScalePolicy Policy = TooltipFontScale_Damped;
        float RelativeMultiplier = 1.0f; // Multiplies policy scale; floored at 0.75x
        float AbsoluteOverride = 0.0f;   // 0.0f = auto; >0.0f = bypasses curve, clamped to [0.75f, 2.25f]
    };

    inline float CalculateEffectiveTooltipFontScale(float window_scale, const TooltipFontScaleConfig& cfg) {
        // Channel 2: Emphatic Absolute Override (CSS !important)
        if (cfg.AbsoluteOverride > 0.0f) {
            return ImClamp(cfg.AbsoluteOverride, 0.75f, 2.25f);
        }

        // Channel 1: Policy Resolution
        float base_scale = 1.0f;
        switch (cfg.Policy) {
            case TooltipFontScale_FixedChrome:
                base_scale = 1.0f;
                break;
            case TooltipFontScale_LinearInherit:
                base_scale = window_scale;
                break;
            case TooltipFontScale_Damped:
            default:
                if (window_scale <= 1.0f) {
                    // Gentle downscale ease (slope 0.18) with a protective 0.90x floor so small text never becomes microprint:
                    base_scale = ImClamp(1.0f + 0.18f * (window_scale - 1.0f), 0.90f, 1.0f);
                } else {
                    // Sub-linear upper ramp (slope 0.55) with responsive mid-range punch and extended 1.65x ceiling:
                    base_scale = ImClamp(1.0f + 0.55f * (window_scale - 1.0f), 1.0f, 1.65f);
                }
                break;
        }

        // Apply Relative Multiplier with legibility protection
        float final_scale = base_scale * cfg.RelativeMultiplier;
        return ImMax(final_scale, 0.75f); // Guard against accidental microprint
    }

    struct TooltipConfig {
        int hover_delay_cycles = 25;      // Low Watermark: Cycles before appearing (~0.4s at 60fps; < 0 disables hover trigger for click-only tooltips; 0..5 defensively clamps to 6)
        int max_display_cycles = 504;     // High Watermark: Cycles before auto-hiding (< 0 disables auto-hide)
        int grace_period_cycles = 12;     // Forgiveness cycles for slipping off the widget
        float size_skew_multiplier = 0.5f;// Add extra cycles per pixel of height for massive manuals
        bool enable_wiggle_latch = true;  // Keep alive if mouse wiggles
        bool suppress_after_interaction = true; // Suppress hover re-trigger after click/drag/wheel/typing until unhover + cooldown
        float dismiss_cooldown_sec = 5.0f;      // Per-widget seconds (ImGui::GetTime()) after last active interaction/release before passive hover re-arms (<= 0.0f re-arms immediately on unhover)
        bool pin_click_toggled_tooltips = true; // Apply click_pin_timeout_multiplier to click-toggled tooltips (still bounded by adaptive timeout & 60s wall-clock cap)
        float click_pin_timeout_multiplier = 2.0f; // Multiplier on adaptive max_display_cycles for click-toggled tooltips when pin_click_toggled_tooltips is true (clamped >= 1.0f)
        
        float default_wrap_width = 360.0f;// Target comfortable sticky-note width (360.0f; short text shrink-wraps)
        float min_wrap_width = 240.0f;    // Minimum constraint before forced truncation/overflow
        float max_wrap_width = 600.0f;    // Upper ceiling for wide manuals/tables
        ImVec2 padding = ImVec2(8.0f, 6.0f);                     // Compact internal padding around tooltip text
        ImVec2 item_spacing = ImVec2(4.0f, 0.0f);                // Tight vertical line pitch (matches native font leading)
        ImVec2 frame_padding = ImVec2(2.0f, 1.0f);               // Compact frame padding
        float indent_spacing = 20.0f;                            // Isolated standard indent spacing
        float bullet_spacing = 4.0f;                             // Gap between bullet glyph and text (default 4.0f)
        
        // Font scaling channels (v2.4 RFC):
        TooltipFontScalePolicy font_scale_policy = TooltipFontScale_Damped; // Policy: Damped (default), FixedChrome, or LinearInherit
        float font_scale_multiplier = 1.0f;                                // Channel 1: Relative multiplier (floored at 0.90x safety floor)
        float font_scale = 0.0f;                                           // Channel 2: 0.0f = auto / damped; >0.0f = AbsoluteOverride [0.75f, 2.25f]
        ImFont* font = nullptr;                                            // Custom font for tooltip overlay window (if nullptr, resolves base Regular/Default UI font)
        
        ImVec4 bg_color = ImVec4(1.0f, 0.95f, 0.6f, 1.0f);      // Yellow Sticky Note (100% opaque)
        ImVec4 border_color = ImVec4(0.8f, 0.75f, 0.4f, 1.0f);   // Slightly darker border
        ImVec4 text_color = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);      // Black text

        void SetBgColor(ImU32 col) { bg_color = ColorConvertU32ToFloat4(col); }
        void SetBorderColor(ImU32 col) { border_color = ColorConvertU32ToFloat4(col); }
        void SetTextColor(ImU32 col) { text_color = ColorConvertU32ToFloat4(col); }

        TooltipFontScaleConfig GetFontScaleConfig() const {
            TooltipFontScaleConfig cfg;
            cfg.Policy = font_scale_policy;
            cfg.RelativeMultiplier = font_scale_multiplier;
            cfg.AbsoluteOverride = font_scale;
            return cfg;
        }
        void SetFontScaleConfig(const TooltipFontScaleConfig& cfg) {
            font_scale_policy = cfg.Policy;
            font_scale_multiplier = cfg.RelativeMultiplier;
            font_scale = cfg.AbsoluteOverride;
        }
    };

    inline const TooltipConfig*& GetDefaultTooltipConfig() {
        static const TooltipConfig* s_DefaultConfig = nullptr;
        return s_DefaultConfig;
    }
    inline void SetDefaultTooltipConfig(const TooltipConfig* config) {
        GetDefaultTooltipConfig() = config;
    }

    // Returns a reference to the active TooltipConfig:
    // If a global config was set via SetDefaultTooltipConfig(), returns that.
    // Otherwise, returns the built-in default configuration.
    inline const TooltipConfig& GetCurrentTooltipConfig() {
        const TooltipConfig* config = GetDefaultTooltipConfig();
        if (config) return *config;
        static const TooltipConfig s_BuiltinDefaultConfig;
        return s_BuiltinDefaultConfig;
    }

    // Direct convenience helper to get an editable copy of the current configuration:
    // e.g. TooltipConfig wideConfig = ImGui::TimedTooltip::GetConfig();
    inline TooltipConfig GetConfig() {
        return GetCurrentTooltipConfig();
    }

    namespace Detail {
        typedef ImFont* (*BaseFontResolverFn)();

        inline bool IsActiveItemTypingText(ImGuiID target_id = 0) {
            if (!GImGui || GImGui->ActiveId == 0) return false;
            if (target_id != 0 && GImGui->ActiveId != target_id) return false;
            return ImGui::GetIO().WantTextInput || (GImGui->InputTextState.ID == GImGui->ActiveId);
        }

        // Queries implicit hover on the preceding item while preserving hover continuity across
        // multi-frame clicks on non-ButtonBehavior items (such as Badge / Kbd) where Dear ImGui
        // assigns ActiveId = CurrentWindow->MoveId at end-of-frame on mouse-down.
        inline bool IsTooltipTargetItemHovered() {
            if (ImGui::IsItemActive() && IsActiveItemTypingText(ImGui::GetItemID())) {
                return false;
            }
            ImGuiHoveredFlags flags = ImGuiHoveredFlags_None;
            if (GImGui && GImGui->CurrentWindow && GImGui->ActiveId != 0 && GImGui->ActiveId == GImGui->CurrentWindow->MoveId) {
                flags |= ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
            }
            return ImGui::IsItemHovered(flags);
        }

        inline BaseFontResolverFn& GetBaseFontResolver() {
            static BaseFontResolverFn s_Resolver = nullptr;
            return s_Resolver;
        }

        // Resolves the isolated base font for tooltips so transient caller PushFont(...) scopes
        // (such as compact toolbar footers) never shrink tooltip body text relative to inline roles.
        inline ImFont* ResolveBaseTooltipFont(const TooltipConfig* config = nullptr) {
            if (config && config->font) {
                return config->font;
            }
            BaseFontResolverFn resolver = GetBaseFontResolver();
            if (resolver) {
                if (ImFont* role_font = resolver()) {
                    return role_font;
                }
            }
            if (ImGui::GetCurrentContext()) {
                ImGuiIO& io = ImGui::GetIO();
                if (io.FontDefault) {
                    return io.FontDefault;
                }
                if (io.Fonts && io.Fonts->Fonts.Size > 0) {
                    return io.Fonts->Fonts[0];
                }
            }
            return nullptr;
        }

        inline float GetFontNativePixelSize(const ImFont* font) {
            if (!font) return 0.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
            if (font->LegacySize > 0.0f) return font->LegacySize;
#else
            if (font->FontSize > 0.0f) return font->FontSize;
#endif
            return 0.0f;
        }
        inline std::map<ImGuiContext*, std::vector<ImGuiID>>& GetActiveTooltipIdStackMap() {
            static std::map<ImGuiContext*, std::vector<ImGuiID>> s_ActiveIdStacks;
            return s_ActiveIdStacks;
        }

        // Internal default-priority scope so built-in widget tooltips (e.g. CopyButton,
        // ResetButton) yield automatically whenever a caller attaches a trailing TimedTooltip
        // to the same item ID -- zero public signature changes required.
        inline bool& IsDefaultTooltipScopeActive() {
            static bool s_Active = false;
            return s_Active;
        }

        struct ScopedDefaultTooltip {
            bool prev;
            explicit ScopedDefaultTooltip(bool enable = true) : prev(IsDefaultTooltipScopeActive()) {
                if (enable) IsDefaultTooltipScopeActive() = true;
            }
            ~ScopedDefaultTooltip() {
                IsDefaultTooltipScopeActive() = prev;
            }
        };
    } // namespace Detail

    // Resolves the active font scale using the v2.4 Open-Sky Damped Curve & Two-Channel Override system:
    inline float GetActiveFontScale(const TooltipConfig* config = nullptr) {
        float global_font_scale = 1.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
        if (GImGui) {
            global_font_scale = GImGui->Style.FontScaleMain * GImGui->Style.FontScaleDpi;
        }
#else
        if (ImGui::GetIO().FontGlobalScale > 0.0f) {
            global_font_scale = ImGui::GetIO().FontGlobalScale;
        }
#endif
        if (global_font_scale <= 0.0f) global_font_scale = 1.0f;

        // Compute pure local window zoom (dividing out global_font_scale and ambient native pixel size)
        // so SetWindowFontScale(scale) on the tooltip window never double-counts global DPI/UI scaling
        // or inflates 16px+ base fonts against a hardcoded 14px denominator.
        float window_scale = 1.0f;
        if (GImGui && GImGui->Font) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
            float ambient_native = (GImGui->FontSizeBase > 0.0f) ? GImGui->FontSizeBase : Detail::GetFontNativePixelSize(GImGui->Font);
#else
            float ambient_native = Detail::GetFontNativePixelSize(GImGui->Font);
#endif
            float cur_font_size = ImGui::GetFontSize();
            if (ambient_native > 0.0f && cur_font_size > 0.0f) {
                window_scale = cur_font_size / (ambient_native * global_font_scale);
            }
        }
        if (window_scale <= 0.0f) window_scale = 1.0f;

        TooltipFontScaleConfig cfg;
        cfg.Policy = GetDefaultFontScalePolicy();
        if (config) {
            cfg.Policy = config->font_scale_policy;
            cfg.RelativeMultiplier = config->font_scale_multiplier;
            cfg.AbsoluteOverride = config->font_scale;
        }
        return CalculateEffectiveTooltipFontScale(window_scale, cfg);
    }

    struct TooltipState {
        int hover_cycles = 0;
        int unhover_grace_cycles = 0;
        int display_cycles = 0;
        ImVec2 last_mouse_pos = ImVec2(-1, -1);
        ImVec2 locked_mouse_pos = ImVec2(-1, -1);
        ImVec2 locked_pos = ImVec2(-1, -1);
        ImVec2 last_size = ImVec2(0, 0);
        ImVec2 perfect_size = ImVec2(0, 0);
        float cached_wrap_width = 0.0f; // Resolved effective wrap width cached per text/scale for Frame 2+ parity
        float last_scale = 1.0f;
        ImGuiID last_text_hash = 0;
        bool is_displayed = false;
        bool is_cooldown = false; // Prevents reappearing if they remain perfectly still after auto-hide
        bool manual_trigger = false; // Set by click-to-toggle so hover_delay_cycles < 0 (click-only) opens cleanly
        bool pinned_by_click = false; // True when opened via click-to-toggle; survives unhover / (-FLT_MAX) cursor clear
        bool opening_click_held = false; // True while LMB remains held from the opening click; guards against VR trigger-release tremor
        int opened_frame = -1;        // Frame count when displayed, so same-frame click never self-dismisses
        double opened_time = -1e9;    // ImGui::GetTime() when displayed, for framerate-independent wall-clock safety cap
        bool dismissed_until_unhover = false; // Latched on widget interaction / click-dismiss until pointer leaves widget
        double last_interaction_time = -1e9;  // ImGui::GetTime() of most recent active interaction / click-dismiss
        int last_interacted_frame = -1;       // Frame count of most recent MarkItemInteracted / click / interaction latch
        ImGuiID suppressed_text_hash = 0;     // Text hash latched at interaction/dismiss; changing text bypasses dismiss_cooldown_sec
        bool font_pushed = false;
        bool did_offscreen_measure = false; // One-shot guard for Frame-1 offscreen sizing of custom BeginStationaryTooltip cards
        int last_frame_updated = 0;
        ImGuiContext* last_context_updated = nullptr;
        int last_ticked_frame = -1;
        int last_rendered_frame = -1;
        int caller_override_frame = -1;
        bool last_call_was_default = false;
    };

    inline ImGuiID& GetActiveTooltipID() {
        // Use ImGui's global state storage to guarantee a single mutex across all Translation Units!
        // We use a hardcoded integer key (0x71701337) because ImGui::GetID() hashes based on the UI stack!
        // If we used GetID(), tooltips inside groups would generate different Mutex keys!
        static ImGuiID s_FallbackID = 0;
        ImGuiContext* ctx = ImGui::GetCurrentContext();
        if (!ctx || !ctx->CurrentWindow) return s_FallbackID;
        return *(ImGuiID*)ImGui::GetStateStorage()->GetIntRef(0x71701337, 0);
    }

    inline std::unordered_map<ImGuiID, TooltipState>& GetTooltipStateMap() {
        static std::unordered_map<ImGuiContext*, std::unordered_map<ImGuiID, TooltipState>> s_PerContextTooltipStates;
        return s_PerContextTooltipStates[ImGui::GetCurrentContext()];
    }

    // Forcefully dismisses the currently active tooltip (useful for UI state changes/loading screens)
    inline void ClearActiveTooltip() {
        ImGuiID active_id = GetActiveTooltipID();
        auto& state_map = GetTooltipStateMap();
        if (active_id != 0) {
            TooltipState& state = state_map[active_id];
            state.is_displayed = false;
            state.did_offscreen_measure = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            state.hover_cycles = 0;
            state.unhover_grace_cycles = 0;
            state.is_cooldown = false;
            state.manual_trigger = false;
            GetActiveTooltipID() = 0;
        }
        for (auto& kv : state_map) {
            if (kv.second.is_displayed || kv.second.hover_cycles > 0 || kv.second.pinned_by_click || kv.second.opening_click_held || kv.second.manual_trigger) {
                kv.second.is_displayed = false;
                kv.second.did_offscreen_measure = false;
                kv.second.pinned_by_click = false;
                kv.second.opening_click_held = false;
                kv.second.opened_frame = -1;
                kv.second.opened_time = -1e9;
                kv.second.hover_cycles = 0;
                kv.second.unhover_grace_cycles = 0;
                kv.second.is_cooldown = false;
                kv.second.manual_trigger = false;
            }
        }
    }

    namespace Detail {
        struct PendingInteractedRect {
            ImGuiContext* context = nullptr;
            int           frame   = -1;
            ImVec2        rmin    = ImVec2(0.0f, 0.0f);
            ImVec2        rmax    = ImVec2(0.0f, 0.0f);
        };

        inline PendingInteractedRect& GetPendingInteractedRect() {
            static PendingInteractedRect s_Rect;
            return s_Rect;
        }
    } // namespace Detail

    // Marks a specific widget (or the preceding item when hash_id == 0) as interacted with
    // (wheel-scrolled, dragged, clicked, or reset), dismissing any displayed tooltip for that
    // item and latching its per-widget interaction suppression & release-timed cooldown.
    inline void MarkItemInteracted(ImGuiID hash_id = 0, const TooltipConfig* config_override = nullptr) {
        ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
        if (!cur_ctx) return;
        const int cur_frame = ImGui::GetFrameCount();
        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;

        if (hash_id == 0) {
            hash_id = ImGui::GetItemID();
            // Also stamp last item rect for 1 frame so composite EndGroup() widgets (whose
            // trailing GetItemID() is 0 and whose trailing TimedTooltip falls back to text/coord ID)
            // still latch cleanly onto their resolved tooltip state!
            if (cur_ctx->CurrentWindow) {
                Detail::PendingInteractedRect& pr = Detail::GetPendingInteractedRect();
                pr.context = cur_ctx;
                pr.frame   = cur_frame;
                pr.rmin    = ImGui::GetItemRectMin();
                pr.rmax    = ImGui::GetItemRectMax();
            }
        }
        if (hash_id == 0) return;

        TooltipState& state = GetTooltipStateMap()[hash_id];
        if (state.is_displayed) {
            state.is_displayed = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
        }
        state.did_offscreen_measure = false;
        state.hover_cycles = 0;
        state.unhover_grace_cycles = 0;
        state.is_cooldown = false;
        state.manual_trigger = false;
        if (config->suppress_after_interaction) {
            state.dismissed_until_unhover = true;
            state.last_interaction_time = ImGui::GetTime();
            state.last_interacted_frame = cur_frame;
            state.suppressed_text_hash = state.last_text_hash;
        }
    }

    namespace Detail {
        inline void ApplyPendingInteractedRect(ImGuiID resolved_id, const TooltipConfig* config_override = nullptr) {
            if (resolved_id == 0) return;
            ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
            if (!cur_ctx || !cur_ctx->CurrentWindow) return;
            const PendingInteractedRect& pr = GetPendingInteractedRect();
            if (pr.context == cur_ctx && pr.frame == ImGui::GetFrameCount()) {
                const ImVec2 rmin = ImGui::GetItemRectMin();
                const ImVec2 rmax = ImGui::GetItemRectMax();
                if (rmin.x == pr.rmin.x && rmin.y == pr.rmin.y &&
                    rmax.x == pr.rmax.x && rmax.y == pr.rmax.y) {
                    MarkItemInteracted(resolved_id, config_override);
                }
            }
        }
    } // namespace Detail

#ifndef IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED
#define IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED
#endif

    // Optional host-window moving/resizing query hook (e.g. ImgWindow::IsWindowMoving() -> (bool)dragWhat).
    // When registered and returning true, TimedTooltip immediately dismisses any active tooltip and keeps
    // all hover dwell timers slammed to 0 -- even during right-drag or custom drag-bar moves where
    // window-local io.MousePos has zero delta. Zero ImgWindow/XPLM coupling in standalone ImGee.
    typedef bool (*HostWindowMovingFn)();

    inline HostWindowMovingFn& GetHostWindowMovingCallbackRef() {
        static HostWindowMovingFn s_fn = nullptr;
        return s_fn;
    }

    inline void SetHostWindowMovingCallback(HostWindowMovingFn fn) {
        GetHostWindowMovingCallbackRef() = fn;
    }

    inline HostWindowMovingFn GetHostWindowMovingCallback() {
        return GetHostWindowMovingCallbackRef();
    }

    inline bool IsHostWindowMoving() {
        const HostWindowMovingFn fn = GetHostWindowMovingCallbackRef();
        return (fn != nullptr && fn());
    }

#ifndef IMGEE_TIMED_TOOLTIP_HOVERLESS_CALLBACK_DEFINED
#define IMGEE_TIMED_TOOLTIP_HOVERLESS_CALLBACK_DEFINED
#endif

    // Optional hoverless-pointer query hook (e.g. ImgWindow::IsHoverlessPointer() -> VR laser-wand mode).
    // When registered and returning true, click-pinned (*Link) tooltips survive (-FLT_MAX) post-click cursor
    // clears. When registered and returning false (2D desktop / VR mouse), moving off the item or leaving
    // the window dismisses normally. Zero ImgWindow/XPLM coupling in standalone ImGee.
    typedef bool (*HostHoverlessPointerFn)();

    inline HostHoverlessPointerFn& GetHostHoverlessPointerCallbackRef() {
        static HostHoverlessPointerFn s_fn = nullptr;
        return s_fn;
    }

    inline void SetHostHoverlessPointerCallback(HostHoverlessPointerFn fn) {
        GetHostHoverlessPointerCallbackRef() = fn;
    }

    inline HostHoverlessPointerFn GetHostHoverlessPointerCallback() {
        return GetHostHoverlessPointerCallbackRef();
    }

    inline bool IsHostHoverlessPointer() {
        const HostHoverlessPointerFn fn = GetHostHoverlessPointerCallbackRef();
        return (fn != nullptr && fn());
    }


    namespace Detail {
        // Early gate shared by TextProxyV, TextMDProxyV, and BeginStationaryTooltipProxy.
        // Returns false when a built-in default tooltip should yield to a caller override,
        // when a same-frame regular duplicate arrives for the same hash_id, or when a
        // frame-1 handoff arrives after the default already opened ImGui::Begin() this frame.
        inline bool PreCheckTooltipEntry(TooltipState& state, ImGuiContext* cur_ctx, int cur_frame, bool is_default) {
            const bool same_ctx = (state.last_context_updated == cur_ctx);
            if (is_default) {
                if (same_ctx && state.caller_override_frame >= cur_frame - 1) {
                    return false;
                }
                if (same_ctx && state.last_ticked_frame == cur_frame) {
                    return false;
                }
                return true;
            }
            if (same_ctx && state.last_ticked_frame == cur_frame) {
                if (state.last_call_was_default) {
                    // Frame-1 handoff: claim override so built-in default yields next frame onward.
                    state.caller_override_frame = cur_frame;
                    state.last_call_was_default = false;
                    // Never open ImGui::Begin("##TT_...") a second time in the same frame.
                    if (state.last_rendered_frame == cur_frame) {
                        return false;
                    }
                    return true;
                }
                // Duplicate regular tooltip call for the same hash_id in the same frame.
                return false;
            }
            return true;
        }

        inline int ComputeAdaptiveMaxTimeout(int base_max_display_cycles,
                                             float inner_w,
                                             float inner_h,
                                             float line_h,
                                             float scale,
                                             float size_skew_multiplier) {
            if (base_max_display_cycles < 0 || inner_h <= 0.0f) {
                return base_max_display_cycles;
            }
            const float safe_scale = (scale > 0.0f) ? scale : 1.0f;
            const float safe_line_h = (std::max)(14.0f * safe_scale, line_h);
            const float ssMult = (std::min)((std::max)(0.125f, size_skew_multiplier), 0.875f);
            const float base_f = static_cast<float>(base_max_display_cycles);
            const float width_chunks = (inner_w > 0.0f) ? (inner_w / safe_line_h) : 0.0f;
            const int min_floor = (std::min)((std::max)(1, base_max_display_cycles / 4), 90);

            if (inner_h <= 1.35f * safe_line_h) {
                // 1-line tip: aggressively scale down so short stationary tips dismiss crisply
                const int raw = static_cast<int>(ssMult * (0.50f * base_f + width_chunks));
                const int cap = (std::max)(min_floor, static_cast<int>(base_f * 0.65f));
                return (std::max)(min_floor, (std::min)(cap, raw));
            }
            if (inner_h <= 2.45f * safe_line_h) {
                // 2-line tip: shorten cleanly below baseline
                const int raw = static_cast<int>(ssMult * (0.67f * base_f + width_chunks));
                const int cap = (std::max)(min_floor, static_cast<int>(base_f * 0.85f));
                return (std::max)(min_floor, (std::min)(cap, raw));
            }
            if (inner_h <= 4.5f * safe_line_h) {
                // Medium (3-4 lines): stay at baseline max_display_cycles
                return base_max_display_cycles;
            }
            // Tall multi-paragraph / table manuals: add reading time proportional to height above 4.5 lines
            const float extra_h = inner_h - 4.5f * safe_line_h;
            return base_max_display_cycles + (std::max)(1, static_cast<int>(extra_h * ssMult));
        }

        inline bool BeginStationaryTooltipProxyImpl(ImGuiID hash_id, bool is_hovered, const TooltipConfig* config_override, bool prechecked) {
            ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
            int cur_frame = ImGui::GetFrameCount();
            const bool is_default = IsDefaultTooltipScopeActive();

            TooltipState& state = GetTooltipStateMap()[hash_id];
            if (!prechecked && !PreCheckTooltipEntry(state, cur_ctx, cur_frame, is_default)) {
                return false;
            }

            // Foreground-Widget Hover Priority:
            // In Dear ImGui, ImGui::IsItemHovered() only tests bounding-box overlap (HoveredRect),
            // so a later full-width background Selectable(SpanAllColumns) on the same line will also
            // report IsItemHovered() == true even when the mouse is over an earlier Button on that line!
            // The first widget in a given (ImGuiContext*, frame_count) that passes is_hovered == true
            // claims tooltip hover for the frame; any later overlapping widget yields automatically.
            static ImGuiContext* s_ClaimedHoverCtx   = nullptr;
            static int           s_ClaimedHoverFrame = -1;
            static ImGuiID       s_ClaimedHoverID    = 0;
            bool preempted_by_other_widget = false;
            if (is_hovered) {
                if (s_ClaimedHoverCtx != cur_ctx || s_ClaimedHoverFrame != cur_frame) {
                    s_ClaimedHoverCtx   = cur_ctx;
                    s_ClaimedHoverFrame = cur_frame;
                    s_ClaimedHoverID    = hash_id;
                } else if (s_ClaimedHoverID != hash_id) {
                    is_hovered = false;
                    preempted_by_other_widget = true;
                }
            } else if (s_ClaimedHoverCtx == cur_ctx && s_ClaimedHoverFrame == cur_frame && s_ClaimedHoverID != hash_id) {
                preempted_by_other_widget = true;
            }

            const int prev_frame_updated = state.last_frame_updated;
            const ImGuiContext* prev_ctx_updated = state.last_context_updated;
            if (prev_frame_updated > 0 && (prev_ctx_updated != cur_ctx || (cur_frame - prev_frame_updated) > 1)) {
                if (GetActiveTooltipID() == hash_id) {
                    GetActiveTooltipID() = 0;
                }
                state.is_displayed = false;
                state.did_offscreen_measure = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.hover_cycles = 0;
                state.unhover_grace_cycles = 0;
                state.is_cooldown = false;
                state.last_ticked_frame = -1;
                state.last_rendered_frame = -1;
                state.caller_override_frame = -1;
                state.last_call_was_default = false;
                if (prev_ctx_updated != cur_ctx) {
                    state.dismissed_until_unhover = false;
                    state.last_interaction_time = -1e9;
                    state.last_interacted_frame = -1;
                    state.suppressed_text_hash = 0;
                } else if (state.last_interacted_frame != cur_frame) {
                    // Same context, widget was not hovered/rendered for >1 frame -> unhovered,
                    // while preserving state.last_interaction_time for the release cooldown.
                    state.dismissed_until_unhover = false;
                    state.suppressed_text_hash = 0;
                }
            }
            const bool already_ticked_this_frame   = (prev_ctx_updated == cur_ctx && state.last_ticked_frame == cur_frame);
            const bool already_rendered_this_frame = (prev_ctx_updated == cur_ctx && state.last_rendered_frame == cur_frame);
            state.last_frame_updated = cur_frame; // Mark as alive this frame!
            state.last_context_updated = cur_ctx;
            state.last_ticked_frame = cur_frame;
            state.last_call_was_default = is_default;
            if (!is_default) {
                state.caller_override_frame = cur_frame;
            }
        
            // Garbage Collection & Immediate Preemption:
            // If another widget is now the foreground hovered/clicked widget, or if the active tooltip was
            // abandoned (e.g. its ImGuiID changed due to a label toggle), release the active tooltip immediately.
            ImGuiID active_id = GetActiveTooltipID();
            if (active_id != 0 && active_id != hash_id) {
                TooltipState& active_state = GetTooltipStateMap()[active_id];
                bool abandoned_in_same_ctx = (active_state.last_context_updated == cur_ctx &&
                                              active_state.last_frame_updated < cur_frame - 1);
                if (is_hovered || state.manual_trigger || abandoned_in_same_ctx || !active_state.is_displayed) {
                    active_state.is_displayed = false;
                    active_state.did_offscreen_measure = false;
                    active_state.pinned_by_click = false;
                    active_state.opening_click_held = false;
                    active_state.opened_frame = -1;
                    active_state.opened_time = -1e9;
                    active_state.hover_cycles = 0;
                    active_state.unhover_grace_cycles = 0;
                    active_state.is_cooldown = false;
                    active_state.manual_trigger = false;
                    GetActiveTooltipID() = 0;
                }
            }
        
            const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
            static const TooltipConfig fallback_config;
            if (!config) config = &fallback_config;

            // Enforce minimum 6-frame active dwell floor (< 0 stays click-only; 0..5 clamps to 6)
            const int effective_delay = (config->hover_delay_cycles < 0)
                ? -1
                : (std::max)(6, config->hover_delay_cycles);

            ImGuiIO& io = GetIO();
            if (state.opening_click_held && !io.MouseDown[0]) {
                state.opening_click_held = false;
            }
            const bool ignore_opening_lmb_drag = state.is_displayed && state.pinned_by_click && state.opening_click_held;
            const bool is_mouse_wheel_active   = (io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f);
            const bool is_mouse_dragging       = (!ignore_opening_lmb_drag && ImGui::IsMouseDragging(0)) ||
                                                 ImGui::IsMouseDragging(1) || ImGui::IsMouseDragging(2) ||
                                                 io.MouseDown[1] || io.MouseDown[2];
            const bool is_host_window_moving   = IsHostWindowMoving();
            const bool is_typing_in_target     = Detail::IsActiveItemTypingText(hash_id);
            const bool is_active_widget        = (hash_id != 0 && cur_ctx && cur_ctx->ActiveId == hash_id &&
                                                  !state.manual_trigger && !ignore_opening_lmb_drag);
            const bool other_widget_active     = state.is_displayed &&
                                                 (cur_frame > state.opened_frame) &&
                                                 !state.opening_click_held &&
                                                 cur_ctx &&
                                                 (cur_ctx->ActiveId != 0) &&
                                                 (cur_ctx->ActiveId != hash_id);
            const bool is_widget_interacting   = is_typing_in_target || is_active_widget ||
                                                 (is_hovered && (is_mouse_wheel_active || is_mouse_dragging));
            const bool is_input_suppressing    = is_mouse_wheel_active || is_mouse_dragging ||
                                                 is_host_window_moving || is_typing_in_target || is_active_widget;

            if (is_host_window_moving) {
                // Moving the host window is not interacting with this specific widget:
                // dismiss active tooltips cleanly WITHOUT latching dismissed_until_unhover or cooldown.
                state.hover_cycles = 0;
                state.unhover_grace_cycles = 0;
                state.manual_trigger = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.did_offscreen_measure = false;
                if (state.is_displayed) {
                    state.is_displayed = false;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                    state.is_cooldown = false;
                }
                if (GetActiveTooltipID() != 0) {
                    ClearActiveTooltip();
                }
                return false;
            }

            const double now = ImGui::GetTime();
            if (is_widget_interacting && config->suppress_after_interaction) {
                // Refresh on EVERY active interaction frame so cooldown counts from release / end of interaction.
                // Never overwrite an earlier suppressed_text_hash once the tooltip text has already flipped to
                // a new, unseen string during this interaction.
                if (!(state.last_text_hash != 0 && state.suppressed_text_hash != 0 &&
                      state.last_text_hash != state.suppressed_text_hash)) {
                    state.suppressed_text_hash = state.last_text_hash;
                }
                state.dismissed_until_unhover = true;
                state.last_interaction_time = now;
                state.last_interacted_frame = cur_frame;
            }

            if (is_typing_in_target) {
                state.hover_cycles = 0;
                state.unhover_grace_cycles = 0;
                state.manual_trigger = false;
                state.pinned_by_click = false;
                state.opening_click_held = false;
                state.opened_frame = -1;
                state.opened_time = -1e9;
                state.did_offscreen_measure = false;
                if (state.is_displayed) {
                    state.is_displayed = false;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                    state.is_cooldown = false;
                }
                return false;
            }

            if (!is_hovered && !is_active_widget && state.last_interacted_frame != cur_frame) {
                state.dismissed_until_unhover = false;
            }

            const bool same_suppressed_text =
                (state.suppressed_text_hash == 0 || state.last_text_hash == 0 ||
                 state.last_text_hash == state.suppressed_text_hash);
            const bool in_dismiss_cooldown =
                same_suppressed_text &&
                config->suppress_after_interaction &&
                config->dismiss_cooldown_sec > 0.0f &&
                (now >= state.last_interaction_time) &&
                ((now - state.last_interaction_time) < static_cast<double>(config->dismiss_cooldown_sec));
            const bool hover_suppressed =
                config->suppress_after_interaction &&
                (state.dismissed_until_unhover || in_dismiss_cooldown);

            // 1. Hover Latch (Low Watermark & Grace Period; tick at most once per frame per hash_id)
            if (!already_ticked_this_frame) {
                if (is_input_suppressing || other_widget_active) {
                    // User input active (wheel, drag, active widget, or another widget taking active focus)
                    // -> dismiss immediately with zero grace and slam low-water timer back to 0!
                    state.hover_cycles = 0;
                    state.unhover_grace_cycles = 0;
                    state.manual_trigger = false;
                    state.pinned_by_click = false;
                    state.opening_click_held = false;
                    state.opened_frame = -1;
                    state.opened_time = -1e9;
                    state.did_offscreen_measure = false;
                    if (state.is_displayed) {
                        state.is_displayed = false;
                        if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                        state.is_cooldown = false;
                    }
                } else if (is_hovered) {
                    state.unhover_grace_cycles = 0;
                    if (hover_suppressed) {
                        // Post-interaction latch or release cooldown active -> keep hover timer at 0
                        // and block the is_cooldown mouse-wiggle shortcut from re-opening.
                        state.hover_cycles = 0;
                    } else if (!state.is_cooldown) {
                        if (effective_delay >= 0) {
                            state.hover_cycles++;
                        }
                    } else if (effective_delay >= 0) {
                        // If in cooldown, wiggling the mouse wakes it back up instantly (skip in click-only mode)
                        ImVec2 current_mouse = ImGui::GetMousePos();
                        if (current_mouse.x > -FLT_MAX * 0.5f && current_mouse.y > -FLT_MAX * 0.5f &&
                            (std::abs(current_mouse.x - state.last_mouse_pos.x) > 1.0f || std::abs(current_mouse.y - state.last_mouse_pos.y) > 1.0f)) {
                            state.is_cooldown = false;
                            state.hover_cycles = effective_delay; // Instant pop!
                        }
                    }
                } else {
                    if (state.is_displayed) {
                        const bool cursor_invalidated = (io.MousePos.x <= -FLT_MAX * 0.5f || io.MousePos.y <= -FLT_MAX * 0.5f);
                        const bool keep_pinned_on_invalidated_cursor =
                            state.pinned_by_click &&
                            cursor_invalidated &&
                            (GetHostHoverlessPointerCallback() == nullptr || IsHostHoverlessPointer());
                        const bool outside_click = (cur_frame > state.opened_frame) &&
                                                   (ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) || ImGui::IsMouseClicked(2));
                        if (keep_pinned_on_invalidated_cursor) {
                            // VR laser-wand mode (or standalone host without hoverless callback on -FLT_MAX clear):
                            // keep click-pinned tooltip alive until preemption, click, active widget, or timeout.
                            if (preempted_by_other_widget || outside_click) {
                                state.is_displayed = false;
                                state.did_offscreen_measure = false;
                                state.pinned_by_click = false;
                                state.opening_click_held = false;
                                state.opened_frame = -1;
                                state.opened_time = -1e9;
                                if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                                state.hover_cycles = 0;
                                state.unhover_grace_cycles = 0;
                                state.is_cooldown = false;
                                state.manual_trigger = false;
                            }
                        } else {
                            // Hover-capable pointer moved off item (grace period) or exited window (-FLT_MAX -> immediate),
                            // or another widget preempted / user clicked outside (immediate, zero grace).
                            state.unhover_grace_cycles++;
                            if (preempted_by_other_widget || outside_click || cursor_invalidated ||
                                state.unhover_grace_cycles > config->grace_period_cycles) {
                                state.is_displayed = false;
                                state.did_offscreen_measure = false;
                                state.pinned_by_click = false;
                                state.opening_click_held = false;
                                state.opened_frame = -1;
                                state.opened_time = -1e9;
                                if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
                                state.hover_cycles = 0;
                                state.unhover_grace_cycles = 0;
                                state.is_cooldown = false;
                                state.manual_trigger = false;
                            }
                        }
                    } else {
                        state.hover_cycles = 0;
                        state.is_cooldown = false;
                        state.pinned_by_click = false;
                        state.opening_click_held = false;
                        state.opened_frame = -1;
                        state.opened_time = -1e9;
                        state.did_offscreen_measure = false;
                        // Preserve state.manual_trigger so click-to-toggle arriving on an unhovered frame opens below!
                    }
                }
            }

            float scale = GetActiveFontScale(config);
            if (scale <= 0.0f) scale = 1.0f;

            // Invalidate cached dimensions if ambient font scale changed across hovers:
            if (std::abs(scale - state.last_scale) > 0.001f) {
                state.last_scale = scale;
                // Only invalidate if this was cached from an earlier frame, NEVER if perfect_size was calculated this frame!
                if (prev_frame_updated < cur_frame) {
                    state.perfect_size = ImVec2(0.0f, 0.0f);
                    state.last_size = ImVec2(0.0f, 0.0f);
                    state.cached_wrap_width = 0.0f;
                }
            }

            // Trigger Display (With Global Mutex; effective_delay < 0 disables hover auto-trigger for click-only tooltips)
            const bool hover_ready = is_hovered &&
                                     !hover_suppressed &&
                                     !state.is_cooldown &&
                                     !is_input_suppressing &&
                                     (effective_delay >= 0) &&
                                     (state.hover_cycles >= effective_delay);
            if (!state.is_displayed && !is_input_suppressing && (state.manual_trigger || hover_ready)) {
                if (GetActiveTooltipID() == 0 || GetActiveTooltipID() == hash_id) {
                    const bool opened_via_click = state.manual_trigger;
                    GetActiveTooltipID() = hash_id; // CLAIM THE MUTEX!
                    state.is_displayed = true;
                    state.did_offscreen_measure = false;
                    state.pinned_by_click = opened_via_click;
                    state.opening_click_held = opened_via_click && io.MouseDown[0];
                    state.opened_frame = cur_frame;
                    state.opened_time = now;
                    state.manual_trigger = false;
                    state.display_cycles = 0;
                    state.suppressed_text_hash = 0;
                    state.last_interaction_time = -1e9;
                    // Lock anchor position (offset slightly so the cursor doesn't cover the text).
                    // If MousePos is invalidated (-FLT_MAX, e.g. VR post-click clear), anchor from ItemRectMax.
                    ImVec2 anchor = ImGui::GetMousePos();
                    if (anchor.x <= -FLT_MAX * 0.5f || anchor.y <= -FLT_MAX * 0.5f) {
                        anchor = ImGui::GetItemRectMax();
                    }
                    state.locked_pos = ImVec2(anchor.x + 15.0f * scale, anchor.y + 15.0f * scale);
                    state.locked_mouse_pos = anchor;
                    state.last_mouse_pos = anchor;
                }
            }

            // 2. Display Latch & Wiggle Safety
            if (state.is_displayed) {
                if (already_rendered_this_frame) {
                    return false;
                }
                ImVec2 current_mouse = ImGui::GetMousePos();
            
                if (config->enable_wiggle_latch && is_hovered &&
                    current_mouse.x > -FLT_MAX * 0.5f && current_mouse.y > -FLT_MAX * 0.5f) {
                    // If they move the mouse more than a micro-pixel while hovering the target, reset the auto-hide timer!
                    if (std::abs(current_mouse.x - state.last_mouse_pos.x) > 1.0f || 
                        std::abs(current_mouse.y - state.last_mouse_pos.y) > 1.0f) {
                        state.display_cycles = 0;
                        state.opened_time = now;
                        state.last_mouse_pos = current_mouse;
                    }
                }
            
                if (!already_ticked_this_frame) {
                    state.display_cycles++;
                }
            
                // Calculate size-skewed High Watermark using true inner content height (excluding window padding),
                // scaling click-toggled tooltips by click_pin_timeout_multiplier (2.0x default) and always
                // enforcing a framerate-independent 60.0s wall-clock safety cap so no tooltip is ever orphaned.
                const ImVec2 scaled_padding = ImVec2(config->padding.x * scale, config->padding.y * scale);
                constexpr double kMaxSafetyDisplaySec = 60.0;
                bool high_water_expired = (state.opened_time > -1e8) && (now >= state.opened_time) &&
                                          ((now - state.opened_time) >= kMaxSafetyDisplaySec);
                if (!high_water_expired && config->max_display_cycles >= 0) {
                    const float inner_h = (state.perfect_size.y > 0.0f)
                        ? state.perfect_size.y
                        : ((state.last_size.y > 0.0f) ? (std::max)(0.0f, state.last_size.y - scaled_padding.y * 2.0f) : 0.0f);
                    const float inner_w = (state.perfect_size.x > 0.0f)
                        ? state.perfect_size.x
                        : ((state.last_size.x > 0.0f) ? (std::max)(0.0f, state.last_size.x - scaled_padding.x * 2.0f) : 0.0f);
                    const float line_h = (std::max)(14.0f * scale, ImGui::GetTextLineHeightWithSpacing());
                    int max_timeout = ComputeAdaptiveMaxTimeout(
                        config->max_display_cycles, inner_w, inner_h, line_h, scale, config->size_skew_multiplier);
                    if (config->pin_click_toggled_tooltips && state.pinned_by_click) {
                        const float mult = (std::max)(1.0f, config->click_pin_timeout_multiplier);
                        max_timeout = static_cast<int>(std::ceil(static_cast<float>(max_timeout) * mult));
                    }

                    if (state.display_cycles > max_timeout) {
                        high_water_expired = true;
                    }
                }

                // High Watermark or wall-clock safety cap: Auto-hide triggered
                if (high_water_expired) {
                    state.is_displayed = false;
                    state.did_offscreen_measure = false;
                    state.pinned_by_click = false;
                    state.opening_click_held = false;
                    state.opened_frame = -1;
                    state.opened_time = -1e9;
                    if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0; // RELEASE MUTEX
                    state.is_cooldown = true; // Prevent it from instantly popping back up!
                    state.hover_cycles = 0;
                    return false;
                }

                // 3. Render Stationary Window with automatic screen-edge clamping (flips above/left of cursor if clipping!)
                ImVec2 render_pos = state.locked_pos;
                ImVec2 display_size = ImGui::GetIO().DisplaySize;
                float expected_h = (state.perfect_size.y > 0.0f) ? (state.perfect_size.y + scaled_padding.y * 2.0f) : ((state.last_size.y >= 20.0f) ? state.last_size.y : 0.0f);
                float expected_w = (state.perfect_size.x > 0.0f) ? (state.perfect_size.x + scaled_padding.x * 2.0f) : ((state.last_size.x >= 35.0f) ? state.last_size.x : 0.0f);

                // Ensure expected dimensions don't exceed the active display boundaries
                if (expected_w > display_size.x - 25.0f) expected_w = display_size.x - 25.0f;
                if (expected_h > display_size.y - 25.0f) expected_h = display_size.y - 25.0f;

                ImVec2 pivot(0.0f, 0.0f);

                // Flip UPWARDS above cursor if tooltip would clip off the bottom of the screen!
                if (expected_h > 0.0f && render_pos.y + expected_h + 10.0f > display_size.y) {
                    render_pos.y = state.locked_mouse_pos.y - 6.0f * scale;
                    pivot.y = 1.0f;
                    if (render_pos.y - expected_h < 10.0f) {
                        render_pos.y = 10.0f;
                        pivot.y = 0.0f;
                    }
                }

                // Shift LEFTWARDS (or flip left of cursor) if tooltip would clip off the right edge of the screen!
                if (expected_w > 0.0f && render_pos.x + expected_w + 10.0f > display_size.x) {
                    render_pos.x = state.locked_mouse_pos.x - 6.0f * scale;
                    pivot.x = 1.0f;
                    if (render_pos.x - expected_w < 10.0f) {
                        render_pos.x = 10.0f;
                        pivot.x = 0.0f;
                    }
                }

                // One-shot offscreen measurement frame for unmeasured custom BeginStationaryTooltip cards
                // (where perfect_size == (0,0) and last_size == (0,0)): avoids a 1-frame flash in the
                // unflipped position before EndStationaryTooltip captures exact Frame-1 layout bounds.
                if ((expected_w <= 0.0f || expected_h <= 0.0f) && !state.did_offscreen_measure) {
                    render_pos = ImVec2(-10000.0f, -10000.0f);
                    pivot = ImVec2(0.0f, 0.0f);
                    state.did_offscreen_measure = true;
                } else if (expected_w >= 35.0f && expected_h >= 20.0f) {
                    state.did_offscreen_measure = false;
                }

                ImGui::SetNextWindowPos(render_pos, ImGuiCond_Always, pivot);
                char window_name[32];
                snprintf(window_name, sizeof(window_name), "##TT_%08X", hash_id);
                if (ImGuiWindow* cached_win = ImGui::FindWindowByName(window_name)) {
                    cached_win->FontWindowScale = scale;
                }
                if (expected_w >= 35.0f && expected_h >= 20.0f) {
                    ImGui::SetNextWindowSize(ImVec2(expected_w, expected_h), ImGuiCond_Appearing);
                }
                ImGui::PushStyleColor(ImGuiCol_WindowBg, config->bg_color);
                ImGui::PushStyleColor(ImGuiCol_PopupBg, config->bg_color);
                ImGui::PushStyleColor(ImGuiCol_Border, config->border_color);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, scaled_padding);
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(config->item_spacing.x * scale, config->item_spacing.y * scale));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(config->frame_padding.x * scale, config->frame_padding.y * scale));
                ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, config->indent_spacing * scale);
                bool open = ImGui::Begin(window_name, nullptr, ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                (void)open;
                state.last_rendered_frame = cur_frame;
                ImGui::ImGeeCompat::SetWindowFontScale(scale);
                auto lerpCol = [](const ImVec4& bg, const ImVec4& fg, float t) -> ImVec4 {
                    auto clamp01 = [](float v) { return (v < 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v); };
                    return ImVec4(
                        clamp01(bg.x + (fg.x - bg.x) * t),
                        clamp01(bg.y + (fg.y - bg.y) * t),
                        clamp01(bg.z + (fg.z - bg.z) * t),
                        1.0f);
                };
                const ImVec4& tt_bg = config->bg_color;
                const ImVec4& tt_fg = config->text_color;
                ImGui::PushStyleColor(ImGuiCol_Text, tt_fg); // Pushed AFTER Begin to affect window contents!
                ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImVec4(tt_fg.x, tt_fg.y, tt_fg.z, tt_fg.w * 0.62f));
                ImGui::PushStyleColor(ImGuiCol_Separator, tt_fg); // Ensures markdown horizontal lines match the text color!
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18000)
                ImGui::PushStyleColor(ImGuiCol_TableHeaderBg,     lerpCol(tt_bg, tt_fg, 0.14f));
                ImGui::PushStyleColor(ImGuiCol_TableRowBg,        ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt,     ImVec4(tt_fg.x, tt_fg.y, tt_fg.z, 0.05f));
                ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, ImVec4(tt_fg.x, tt_fg.y, tt_fg.z, 0.38f));
                ImGui::PushStyleColor(ImGuiCol_TableBorderLight,  ImVec4(tt_fg.x, tt_fg.y, tt_fg.z, 0.20f));
#else
                (void)lerpCol;
                (void)tt_bg;
#endif
                ImFont* target_font = Detail::ResolveBaseTooltipFont(config);
                if (target_font) {
                    ImGui::ImGeeCompat::PushFont(target_font);
                    state.font_pushed = true;
                } else {
                    state.font_pushed = false;
                }
                // Once Begin() is called, always return true so caller invokes EndStationaryTooltip()
                // to properly close the window and pop styles, avoiding 1-frame titlebar blips on appearance.
                Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()].push_back(hash_id);
                return true;
            }
        
            return false;
        }
    } // namespace Detail

    inline bool BeginStationaryTooltipProxy(ImGuiID hash_id, bool is_hovered, const TooltipConfig* config_override = nullptr) {
        return Detail::BeginStationaryTooltipProxyImpl(hash_id, is_hovered, config_override, false);
    }

    inline bool BeginStationaryTooltipProxy(const char* str_id, bool is_hovered, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltipProxy(ImGui::GetID(str_id), is_hovered, config_override);
    }

    inline bool BeginStationaryTooltip(ImGuiID hash_id, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltipProxy(hash_id, Detail::IsTooltipTargetItemHovered(), config_override);
    }

    inline bool BeginStationaryTooltip(const char* str_id, const TooltipConfig* config_override = nullptr) {
        return BeginStationaryTooltip(ImGui::GetID(str_id), config_override);
    }

    inline void EndStationaryTooltip(ImGuiID hash_id) {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty() && active_stack.back() == hash_id) {
            active_stack.pop_back();
        }
        TooltipState& state = GetTooltipStateMap()[hash_id];
        
        // Capture size mathematically so the next frame can calculate the skew ratio and edge-flip!
        // On Frame 1 of a brand-new AlwaysAutoResize window (or after last_size is cleared on content
        // change), GetWindowSize() still reflects ImGui's (32, 32) default or stale prior bounds;
        // measure directly from DC.CursorMaxPos (translation-invariant) so Frame 2 flips with zero jump.
        ImVec2 cur_size = ImGui::GetWindowSize();
#if defined(IMGUI_INTERNAL_H) || defined(IMGUI_CONTRIB_INTERNAL_INCLUDED)
        if (cur_size.x < 35.0f || cur_size.y < 20.0f || state.last_size.x <= 0.0f || state.last_size.y <= 0.0f) {
            if (ImGuiWindow* cur_win = ImGui::GetCurrentWindowRead()) {
                ImVec2 measured(
                    std::ceil((cur_win->DC.CursorMaxPos.x - cur_win->Pos.x) + cur_win->WindowPadding.x),
                    std::ceil((cur_win->DC.CursorMaxPos.y - cur_win->Pos.y) + cur_win->WindowPadding.y));
                if (measured.x >= 35.0f && measured.y >= 20.0f) {
                    cur_size = measured;
                }
            }
        }
#endif
        if (cur_size.x >= 35.0f && cur_size.y >= 20.0f) {
            state.last_size = cur_size;
        }
        if (state.font_pushed) {
            ImGui::PopFont();
            state.font_pushed = false;
        }
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18000)
        ImGui::PopStyleColor(8); // Pop Text, TextDisabled, Separator + 5 Table colors
#else
        ImGui::PopStyleColor(3); // Pop Text, TextDisabled, Separator
#endif
        ImGui::End();
        ImGui::PopStyleVar(4);    // Pop WindowPadding, ItemSpacing, FramePadding, IndentSpacing
        ImGui::PopStyleColor(3); // Pop Window, Popup, Border
    }

    inline void EndStationaryTooltip(const char* str_id) {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty()) {
            EndStationaryTooltip(active_stack.back());
            return;
        }
        EndStationaryTooltip(ImGui::GetID(str_id));
    }

    inline void EndStationaryTooltip() {
        auto& active_stack = Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()];
        if (!active_stack.empty()) {
            EndStationaryTooltip(active_stack.back());
        }
    }

    using Config = TooltipConfig;
    using State = TooltipState;

} // namespace TimedTooltip
} // namespace ImGui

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
namespace TimedTooltip {

    // Explicitly marks the preceding widget as a click-to-toggle tooltip target for this frame:
    inline void ToggleOnClick(bool enable = true) {
        ImGui::Detail::RegisterItemTooltipToggle(enable);
    }

    // Handles item click: dismisses if currently displayed; otherwise, if 'toggle_on_click'
    // is true (e.g. passive text, slider/drag/combo label, or unconsumed *Link widget),
    // immediately triggers tooltip display on click!
    inline void HandleTooltipClick(ImGuiID hash_id, bool is_clicked, bool toggle_on_click = false, const TooltipConfig* config_override = nullptr) {
        if (IsHostWindowMoving()) {
            ClearActiveTooltip();
            return;
        }
        if (!is_clicked || hash_id == 0) return;
        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;

        TooltipState& state = GetTooltipStateMap()[hash_id];
        if (state.is_displayed) {
            state.is_displayed = false;
            state.did_offscreen_measure = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            if (GetActiveTooltipID() == hash_id) GetActiveTooltipID() = 0;
            state.hover_cycles = 0;
            state.unhover_grace_cycles = 0;
            state.is_cooldown = false;
            state.manual_trigger = false;
            if (config->suppress_after_interaction) {
                state.dismissed_until_unhover = true;
                state.last_interaction_time = ImGui::GetTime();
                state.last_interacted_frame = ImGui::GetFrameCount();
                state.suppressed_text_hash = state.last_text_hash;
            }
        } else if (toggle_on_click) {
            if (GetActiveTooltipID() != 0 && GetActiveTooltipID() != hash_id) {
                ClearActiveTooltip();
            }
            // Explicit click-to-toggle always bypasses interaction latch and release cooldown
            state.dismissed_until_unhover = false;
            state.last_interaction_time = -1e9;
            state.last_interacted_frame = -1;
            state.suppressed_text_hash = 0;
            state.did_offscreen_measure = false;
            state.is_cooldown = false;
            state.unhover_grace_cycles = 0;
            state.manual_trigger = true;
            state.hover_cycles = 1000000; // Satisfies hover_delay_cycles immediately in BeginStationaryTooltipProxy!
        } else {
            state.hover_cycles = 0;
            state.unhover_grace_cycles = 0;
            state.is_cooldown = false;
            state.manual_trigger = false;
            state.pinned_by_click = false;
            state.opening_click_held = false;
            state.opened_frame = -1;
            state.opened_time = -1e9;
            state.did_offscreen_measure = false;
            if (config->suppress_after_interaction) {
                state.dismissed_until_unhover = true;
                state.last_interaction_time = ImGui::GetTime();
                state.last_interacted_frame = ImGui::GetFrameCount();
                state.suppressed_text_hash = state.last_text_hash;
            }
        }
    }

    namespace Detail {
        // Single-pass O(N) helper: measures the widest whitespace-delimited unbreakable token
        // (e.g. long file path, dataref, URL) in plain text using the exact tooltip font & size.
        inline float MeasureMaxUnbreakableTokenWidth(const char* text, ImFont* font, float effective_font_size) {
            if (!text || !text[0] || !font || effective_font_size <= 0.0f) return 0.0f;
            float max_w = 0.0f;
            const char* p = text;
            while (*p) {
                while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
                if (!*p) break;
                const char* start = p;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') ++p;
                if (p > start) {
                    const float w = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, start, p).x;
                    if (w > max_w) max_w = w;
                }
            }
            return max_w;
        }
    } // namespace Detail

    inline bool TextProxyV(ImGuiID id, bool is_hovered, const TooltipConfig* config_override, const char* fmt, va_list args, bool is_clicked = false, bool toggle_on_click = false) {
        if (id == 0) {
            // When id == 0 (e.g. after EndGroup() or custom layout), derive a unique ID
            // so multiple rows in loops calling DelayedTooltip("%s", text) do not collide!
            if (fmt && args) {
                va_list args_id;
                va_copy(args_id, args);
                char id_buf[256];
                vsnprintf(id_buf, sizeof(id_buf), fmt, args_id);
                va_end(args_id);
                if (id_buf[0] != '\0') {
                    id = ImGui::GetID(id_buf);
                }
            }
            if (id == 0) {
                // Secondary fallback: use screen position of current/last item
                ImVec2 item_min = ImGui::GetItemRectMin();
                int coord_key = (int)item_min.x ^ ((int)item_min.y << 16);
                id = ImGui::GetID(coord_key != 0 ? &coord_key : (const void*)(fmt ? fmt : "##timed_tt_anon"));
            }
        }

        TooltipState& state = GetTooltipStateMap()[id];
        if (!Detail::PreCheckTooltipEntry(state, ImGui::GetCurrentContext(), ImGui::GetFrameCount(), Detail::IsDefaultTooltipScopeActive())) {
            return false;
        }

        ImGuiMouseCursor previous_cursor = ImGui::GetMouseCursor();

        if (is_hovered && !IsHostWindowMoving() && previous_cursor == ImGuiMouseCursor_Arrow) {
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
            previous_cursor = ImGuiMouseCursor_Hand;
        }

        if (!toggle_on_click) {
            toggle_on_click = ImGui::Detail::ShouldToggleTooltipOnClick(id, ImGui::IsItemActive());
        }

        Detail::ApplyPendingInteractedRect(id, config_override);
        HandleTooltipClick(id, is_clicked, toggle_on_click, config_override);

        const TooltipConfig* config = config_override ? config_override : GetDefaultTooltipConfig();
        static const TooltipConfig fallback_config;
        if (!config) config = &fallback_config;
        
        float scale = GetActiveFontScale(config);
        if (scale <= 0.0f) scale = 1.0f;

        const bool scale_changed = (std::abs(scale - state.last_scale) > 0.001f);
        if (scale_changed) {
            state.perfect_size = ImVec2(0.0f, 0.0f);
            state.last_size = ImVec2(0.0f, 0.0f);
            state.cached_wrap_width = 0.0f;
            state.last_scale = scale;
        }

        const ImGuiContext* cur_ctx = ImGui::GetCurrentContext();
        const int cur_frame = ImGui::GetFrameCount();
        if (state.last_frame_updated > 0 && (state.last_context_updated != cur_ctx || (cur_frame - state.last_frame_updated) > 1)) {
            state.perfect_size = ImVec2(0.0f, 0.0f);
            state.last_size = ImVec2(0.0f, 0.0f);
            state.cached_wrap_width = 0.0f;
        }

        const bool no_wrap = (config->default_wrap_width < 0.0f);
        float max_screen_w = (std::max)(100.0f, ImGui::GetIO().DisplaySize.x - 40.0f);
        float min_w = config->min_wrap_width * scale;
        float max_w = config->max_wrap_width * scale;
        if (min_w < 50.0f * scale) min_w = 50.0f * scale;
        if (max_w < min_w) max_w = min_w;
        if (max_w > max_screen_w) max_w = max_screen_w;
        if (min_w > max_w) min_w = max_w;

        float target_w = (config->default_wrap_width > 0.0f) ? (config->default_wrap_width * scale) : (360.0f * scale);
        float wrap_limit = (target_w < min_w) ? min_w : (target_w > max_w) ? max_w : target_w;
        if (wrap_limit > max_screen_w) wrap_limit = max_screen_w;
        if (fmt && (state.perfect_size.x <= 0.0f || scale_changed || is_hovered || state.is_displayed || state.hover_cycles > 0)) {
            va_list args_sz;
            va_copy(args_sz, args);
            char sz_buf[4096];
            vsnprintf(sz_buf, sizeof(sz_buf), fmt, args_sz);
            va_end(args_sz);

            ImGuiID cur_text_hash = ImHashStr(sz_buf);
            if (cur_text_hash != state.last_text_hash || scale_changed) {
                state.last_text_hash = cur_text_hash;
                state.perfect_size = ImVec2(0.0f, 0.0f);
                state.last_size = ImVec2(0.0f, 0.0f);
                state.cached_wrap_width = 0.0f;
            }

            if (state.perfect_size.x <= 0.0f) {
                ImFont* font = Detail::ResolveBaseTooltipFont(config);
                if (!font) font = ImGui::GetFont();
                float base_font_size = Detail::GetFontNativePixelSize(font);
                if (base_font_size <= 0.0f) {
                    float parent_scale = (GImGui && GImGui->CurrentWindow && GImGui->CurrentWindow->FontWindowScale > 0.0f) 
                        ? GImGui->CurrentWindow->FontWindowScale : 1.0f;
                    base_font_size = ImGui::GetFontSize() / parent_scale;
                }
                if (base_font_size <= 0.0f) base_font_size = 14.0f;
                float global_font_scale = 1.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                if (GImGui) {
                    global_font_scale = GImGui->Style.FontScaleMain * GImGui->Style.FontScaleDpi;
                }
#else
                if (ImGui::GetIO().FontGlobalScale > 0.0f) {
                    global_font_scale = ImGui::GetIO().FontGlobalScale;
                }
#endif
                if (global_font_scale <= 0.0f) global_font_scale = 1.0f;
                float effective_font_size = base_font_size * global_font_scale * scale;

                if (no_wrap) {
                    state.perfect_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, sz_buf);
                    state.cached_wrap_width = -1.0f;
                } else {
                    float eff_wrap_limit = wrap_limit;
                    const float max_tok_w = Detail::MeasureMaxUnbreakableTokenWidth(sz_buf, font, effective_font_size);
                    if (max_tok_w > eff_wrap_limit) {
                        eff_wrap_limit = (std::min)(ceilf(max_tok_w) + 6.0f * scale, max_w);
                    }
                    const ImVec2 raw_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, -1.0f, sz_buf);
                    const float orphan_limit = (std::min)(eff_wrap_limit * 1.12f, max_w);
                    if (raw_size.x <= orphan_limit) {
                        eff_wrap_limit = (std::min)((std::max)(eff_wrap_limit, ceilf(raw_size.x) + 4.0f * scale), max_w);
                        state.perfect_size = raw_size;
                    } else {
                        state.perfect_size = font->CalcTextSizeA(effective_font_size, FLT_MAX, eff_wrap_limit, sz_buf);
                    }
                    state.cached_wrap_width = eff_wrap_limit;
                }
                state.perfect_size.x = ceilf(state.perfect_size.x);
                state.perfect_size.y = ceilf(state.perfect_size.y);
            }
        }

        float render_wrap_limit = wrap_limit;
        if (!no_wrap && state.cached_wrap_width > 0.0f) {
            render_wrap_limit = (std::min)(state.cached_wrap_width, max_w);
        }

        bool displayed = false;
        if (Detail::BeginStationaryTooltipProxyImpl(id, is_hovered, config_override, true)) {
            displayed = true;

            // 1. Audit and sanitize wrap constraints against screen boundaries
            if (no_wrap) {
                // Explicit non-wrapping mode (single line per '\n'):
                ImGui::TextV(fmt, args);
            } else {
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + render_wrap_limit);
                ImGui::TextV(fmt, args);
                ImGui::PopTextWrapPos();
            }

            EndStationaryTooltip(id);
        }

        if (previous_cursor != ImGui::GetMouseCursor()) {
            ImGui::Detail::SetActiveMouseCursor(previous_cursor);
        }
        return displayed;
    }

    inline bool TextV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool toggle = ImGui::Detail::ShouldToggleTooltipOnClick(raw_id, ImGui::IsItemActive());
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), toggle);
    }

    inline bool TextLinkV(const TooltipConfig* config_override, const char* fmt, va_list args) {
        ImGuiID raw_id = ImGui::GetItemID();
        bool hovered = ImGui::Detail::ResolveItemTooltipHover(raw_id, Detail::IsTooltipTargetItemHovered());
        return TextProxyV(raw_id, hovered, config_override, fmt, args, ImGui::IsItemClicked(), true);
    }

    // Proxy Timed Tooltips (accept explicit ID and explicit is_hovered state):
    inline bool TextProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(4, 5);
    inline bool TextProxy(ImGuiID id, bool is_hovered, const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, config, fmt, args, ImGui::IsItemClicked(), ImGui::Detail::ShouldToggleTooltipOnClick(id, false));
        va_end(args);
        return res;
    }

    inline bool TextProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextProxy(ImGuiID id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, nullptr, fmt, args, ImGui::IsItemClicked(), ImGui::Detail::ShouldToggleTooltipOnClick(id, false));
        va_end(args);
        return res;
    }

    inline bool TextProxyToggle(ImGuiID id, bool is_hovered, bool toggle_on_click, const char* fmt, ...) IMGUI_PRINTFARGS(4, 5);
    inline bool TextProxyToggle(ImGuiID id, bool is_hovered, bool toggle_on_click, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(id, is_hovered, nullptr, fmt, args, ImGui::IsItemClicked(), toggle_on_click);
        va_end(args);
        return res;
    }

    inline bool TextProxy(const char* str_id, bool is_hovered, const char* fmt, ...) IMGUI_PRINTFARGS(3, 4);
    inline bool TextProxy(const char* str_id, bool is_hovered, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextProxyV(ImGui::GetID(str_id), is_hovered, nullptr, fmt, args, ImGui::IsItemClicked());
        va_end(args);
        return res;
    }

    inline bool TextProxy(ImGuiID id, bool is_hovered, const std::string& text, const TooltipConfig* config = nullptr) {
        return TextProxy(id, is_hovered, config, "%s", text.c_str());
    }

    inline bool TextProxy(const char* str_id, bool is_hovered, const std::string& text, const TooltipConfig* config = nullptr) {
        return TextProxy(ImGui::GetID(str_id), is_hovered, config, "%s", text.c_str());
    }

    // Plain-text Timed Tooltip with per-call config override
    inline bool Text(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool Text(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextV(config, fmt, args);
        va_end(args);
        return res;
    }

    // Plain-text Timed Tooltip: mirrors standard ImGui vocabulary (ImGui::TimedTooltip::Text)
    inline bool Text(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool Text(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool Text(const std::string& text, const TooltipConfig* config = nullptr) {
        return Text(config, "%s", text.c_str());
    }

    // Non-wrapping Unformatted Timed Tooltip (never auto-wraps; single line per '\n'):
    inline bool TextUnformatted(const char* text, const TooltipConfig* config = nullptr) {
        if (!text) return false;
        TooltipConfig local_cfg = config ? *config : GetCurrentTooltipConfig();
        local_cfg.default_wrap_width = -1.0f;
        return Text(&local_cfg, "%s", text);
    }

    inline bool TextUnformatted(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextUnformatted(text.c_str(), config);
    }

    // Explicit click-to-toggle Timed Tooltip chasers (ImGui::TimedTooltip::TextLink):
#pragma push_macro("TextLink")
#undef TextLink
    inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextLink(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLink(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextLink(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLink(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextLink(config, "%s", text.c_str());
    }

    inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) IMGUI_PRINTFARGS(2, 3);
    inline bool TextLinkContrib(const TooltipConfig* config, const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(config, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLinkContrib(const char* fmt, ...) IMGUI_PRINTFARGS(1, 2);
    inline bool TextLinkContrib(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        bool res = TextLinkV(nullptr, fmt, args);
        va_end(args);
        return res;
    }

    inline bool TextLinkContrib(const std::string& text, const TooltipConfig* config = nullptr) {
        return TextLinkContrib(config, "%s", text.c_str());
    }
#pragma pop_macro("TextLink")

} // namespace TimedTooltip

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#define IMGUI_TOOLTIP_EXT_READY 1

#if defined(IMGUI_FONT_ROLES_READY) && !defined(IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED)
#define IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED
namespace ImGui {
namespace TimedTooltip {
namespace Detail {
    inline ImFont* ResolveBaseFontViaTypographyRole() {
        if (ImFont* explicit_role = ImGui::Detail::GetFontRoleSlot(ImGui::ImFontRole::Regular)) {
            return explicit_role;
        }
        if (ImGui::GetCurrentContext()) {
            ImGuiIO& io = ImGui::GetIO();
            if (io.FontDefault) {
                return io.FontDefault;
            }
            if (io.Fonts && io.Fonts->Fonts.Size > 0) {
                return ImGui::GetFont(ImGui::ImFontRole::Regular);
            }
        }
        return nullptr;
    }
    struct TimedTooltipTypographyBridgeRunner {
        TimedTooltipTypographyBridgeRunner() {
            GetBaseFontResolver() = &ResolveBaseFontViaTypographyRole;
        }
    };
    static TimedTooltipTypographyBridgeRunner s_TimedTooltipTypographyBridgeRunner;
} // namespace Detail
} // namespace TimedTooltip
} // namespace ImGui
#endif

#if defined(IMGUI_MARKDOWN_EXT_READY) && !defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
#if defined(__has_include)
#if __has_include("../Markdown/imgui_markdown_ext.h")
#include "../Markdown/imgui_markdown_ext.h"
#elif __has_include("imgui_markdown_ext.h")
#include "imgui_markdown_ext.h"
#endif
#endif
#endif

#endif // IMGUI_TOOLTIP_EXT_H
#endif // !IMGUI_DISABLE_TIMED_TOOLTIP
