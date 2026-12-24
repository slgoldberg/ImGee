# ImGee Extension: Unified Pure-ImGui Window Chrome (`imgui_window_chrome.h`)

Standalone, header-only Layer-2 window chrome extension for ImGui (`v1.84.2` through `v1.92+`). It provides a plain-POD **Data-In / Actions-Out** API, composable sub-widgets, and a 1-call `ImGui::DrawWindowChromeBar()` wrapper -- with zero `imgui_internal.h`, OS, or simulator-SDK dependencies.

**Opt-out macro:** `#define IMGEE_DISABLE_WINDOW_CHROME`

---

## Core Design: Data-In / Actions-Out

Instead of requiring a maze of function-pointer callbacks, `WindowChrome` takes three plain structs and returns a `WindowChromeActions` value every frame:

* **`ImGui::WindowChromeConfig`** -- Static per-window policy (`tier`, `width_policy`, `title`, `min_zoom`/`max_zoom`/`default_zoom`, `zoom_commit_delay_sec`, split `glass_opacity_*`/`opaque_sat_*` defaults, and feature toggles).
* **`ImGui::WindowChromeHost`** -- Per-frame host status (`supports_transparency`, `is_self_decorated`, `is_popped_out`, `is_in_vr`, `is_in_front`, `is_moving`, `is_resizable`, `scale_on_zoom`, `can_fit`, `has_fit_undo`, `top_right_inset`, `debounce_zoom_resize`).
* **`ImGui::WindowChromeState`** -- Persistent mutable UI state (`theme_index`, `glass_on`, `glass_opacity`, `opaque_saturation`, `dynamic_cursors`, `configurator_open`, `viewport` zoom + A/B undo memory, and internal drag/collapse latches).
* **`ImGui::WindowChromeActions`** -- Returned by value (`close_requested`, `popout_toggled`/`want_popout`, `zoom_changed`, `zoom_committed` with `from_zoom`/`to_zoom`, `fit_requested`, `theme_changed`, `glass_changed`, `opacity_changed`, `cursors_changed`, `is_collapsed`, window-local `drag_rect_min`/`drag_rect_max`, and live `1.0x` `measured_chrome_h`).

---

## Quick Start

```cpp
#include "imgee.h" // or standalone #include "extensions/WindowChrome/imgui_window_chrome.h"

static ImGui::WindowChromeState s_ChromeState;

ImGui::WindowChromeConfig cfg;
cfg.title        = "Instrument Panel";
cfg.tier         = ImGui::WindowChromeTier::Panel;
cfg.width_policy = ImGui::WindowChromeWidthPolicy::AdaptiveCollapse;

ImGui::WindowChromeHost host;
host.supports_transparency = !is_popped_out;
host.is_self_decorated     = true;
host.is_popped_out         = is_popped_out;
host.is_in_vr              = is_in_vr;
host.is_in_front           = is_in_front;
host.is_moving             = is_being_dragged;

// 1. Optional opaque neutral backdrop honoring active theme luminance polarity:
ImGui::DrawWindowChromeBackdrop(host, s_ChromeState);

// 2. Render fixed-1.0x chrome (does not leak font scale into body content):
ImGui::WindowChromeActions act = ImGui::DrawWindowChromeBar(cfg, host, s_ChromeState);

// 3. Apply host actions cleanly outside any PushStyleColor scope:
if (act.theme_changed) {
    ImGui::ApplyWindowChromeTheme(s_ChromeState.theme_index);
}
if (act.zoom_committed) {
    // Resize host window from act.from_zoom -> act.to_zoom
}
if (act.fit_requested) {
    // Snap or undo-restore window aspect
}
if (act.close_requested) {
    is_open = false;
}
```

---

## Key Behavioral Invariants

1. **Level 1 (`WindowChromeTier::Panel`):** Renders Row 1 (`[X]`, monospace title centered by default via `cfg.center_title = true` over a subtle luminance-aware drag track enabled by `cfg.show_drag_bar = true` in-sim, clamped safely to the drag strip, plus right-aligned `[Pop-Out]`/`[Pop-In]` hidden in VR) and a fixed-`1.0x` Row 2 with **Left-Pinned Zoom** (`Zoom: [-] [100%] [+] [↺] [Fit]`) and **Right-Justified Appearance & Controls** (`Theme` picker, `Glass` toggle + split `Opacity`/`Saturation` slider, dynamic cursor toggle `[↗]`, and popped-out `[Pop-In]`). `[Fit]` is shown only when `host.is_resizable && host.scale_on_zoom`. Wheel/stepper zoom commits debounce cleanly at `0.325s` when `host.debounce_zoom_resize` is active, while 1-click Reset/Restore Zoom commits immediately (`0ms`).
2. **Level 2 (`WindowChromeTier::Widget` / `[⚙]` Configurator Popover):** Compact Row 1 with a `[⚙]` popover pinned below the button (automatically left-shifting `anchor_x` toward `host_pos.x + pad_x` on narrow `< 300px` widgets so `[Fit]` stays reachable, while staying flush under `[⚙]` on wider windows), forced to `1.0f` `ImGuiCol_PopupBg` alpha, clamped to the remaining inner window rect with auto-scroll, using compact `"Tint"` labeling inside the narrow popover, never opened while `host.is_moving`, auto-closed on `host.is_moving`, `(!host.is_in_front && !host.is_in_vr)`, `Esc`, `[Close]`, or clicking `[⚙]` again, and never mutating the active theme inside an open `PushStyleColor` scope.
3. **Binary `AdaptiveCollapse` & Exact `1.0x` Minimum Width:** `ImGui::CalcChromeMinWidth(cfg, &host, extra_left_w)` computes exact inner content width from live `1.0x` `CalcTextSize()` and `ImGui::GetStyle()` metrics (paired with convenience `ImGui::CalcChromeOuterMinWidth()` adding `WindowPadding.x * 2`). Under `WindowChromeWidthPolicy::AdaptiveCollapse`, panels switch cleanly between Full Row 2 and the `[⚙]` Configurator with a `16px` deadband hysteresis (collapse at `avail_w < min_w`, re-expand at `avail_w >= min_w + 16.0f`).
4. **Split Glass Opacity & Opaque Saturation:** Uses two independent values and distinct ImGui IDs (`##wc_glass_opacity` default `0.95f` vs. `##wc_opaque_sat` default `1.00f`) so `PercentSliderWithReset` undo memory never leaks across modes. When `!host.supports_transparency`, `Glass` renders forced OFF inside `BeginDisabledCompat` (native `BeginDisabled` on `>= v1.85`, alpha-dimmed + input-blocked on `v1.84.2`) without mutating `state.glass_on`.
5. **Luminance-Aware Neutral Backdrop with Saturation Composite:** `ImGui::DrawWindowChromeBackdrop()` paints a `100%` opaque neutral backdrop matching the active theme's luminance polarity (dark neutral for dark themes, clean light neutral for `Paper Light` / `ImGui Light`) and composites `ImGuiCol_WindowBg` over it at `alpha = state.opaque_saturation` whenever `effective_glass` is `false`, so the `Saturation` / `Tint` slider works identically in opaque and popped-out modes.
6. **Composable Sub-Widgets:** Domain-specific viewers can call `DrawWindowChromeRow1`, `DrawWindowChromeZoomSuite`, `DrawWindowChromeThemePicker`, `DrawWindowChromeAppearanceSuite`, `DrawWindowChromeCursorToggle`, `DrawWindowChromeConfiguratorPopup`, `DrawWindowChromeBackdrop`, and `DrawWindowChromeGlyph` directly without double chrome.
