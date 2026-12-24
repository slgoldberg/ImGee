# ImGee Extensions Suite

This directory contains standalone, self-contained **Extensions** for Dear ImGui within the **ImGee** suite.

---

## What is an Extension?

In ImGee, an **Extension** is a subsystem providing stateful or structural capabilities beyond single immediate-mode controls. Extensions typically:
* Maintain frame-to-frame timing, scroll, or zoom state (`ImGuiContext`-isolated or caller-owned state structs).
* Accept optional configuration structs and callbacks.
* Encapsulate layout pre-calculation, CommonMark/GFM parsing, or semantic font resolution.

### Namespacing Philosophy: Omar Cornut's Standard & Sub-Namespaces

A common question from newcomers is: *"Why not invent a separate root namespace like `extgui::` or `eximgui::` to distinguish extension code?"*

The answer comes down to **Dear ImGui's ecosystem conventions**:

#### 1. Omar Cornut's Ecosystem Standard (Single Point of Discovery)
In official Dear ImGui extensions and ecosystem projects (such as `implot`, `imgui_club`, and `imnodes`), Omar Cornut advocates extending `namespace ImGui { ... }`.
* **Autocomplete & Discoverability:** When typing `ImGui::`, developers discover every capability available across their UI framework in one place.
* **Zero Cognitive Overhead:** Detached root namespaces force developers to memorize which feature lives where and juggle scattered `using namespace` declarations.

#### 2. Second-Level Sub-Namespaces
To keep the root `ImGui::` namespace free of collisions on common function names like `Text` or `Config`, multi-function subsystems encapsulate their APIs inside **second-level sub-namespaces** (`ImGui::<PackageName>::`):

```cpp
ImGui::Markdown::TextWrapped("Configure your **settings** below.");
ImGui::TimedTooltip::Text("Hover-delayed stationary tooltip.");
```

> [!TIP]
> **Forgiving Shorthands:**
> * **`ImGui::MD::`** is an official shorthand alias for **`ImGui::Markdown::`**.
> * Root shorthands such as **`ImGui::TextMD(...)`**, **`ImGui::ButtonMD(...)`**, **`ImGui::BeginZoomedViewport(...)`**, and **`ImGui::DocumentViewer(...)`** work directly under `ImGui::`.
> * Defining `#define IMGEE_ENABLE_GLOBAL_NAMESPACES` publishes `Markdown::`, `MD::`, and `TimedTooltip::` to the global scope.

---

## Current Extensions

| Extension | Directory | Primary Namespace / Entrypoint | Opt-Out Macro | Description |
| :--- | :--- | :--- | :--- | :--- |
| **TimedTooltip** | [`TimedTooltip/`](TimedTooltip/README.md) | `ImGui::TimedTooltip::` | `IMGEE_DISABLE_TIMED_TOOLTIP` | Stationary, dwell-delayed tooltip engine with post-interaction suppression + `5.0s` release cooldown (auto-bypassed on text change), bounded click-pinning + `SetHostHoverlessPointerCallback`, adaptive unbreakable-token wrap & 12% orphan tolerance, zero-jump Frame-1 custom card measure, and plain-text + Markdown bridges. |
| **Markdown** | [`Markdown/`](Markdown/README.md) | `ImGui::Markdown::` / `ImGui::MD::` | `IMGEE_DISABLE_MARKDOWN` | CommonMark + GFM tables with tristate sorting, drag-resizing, exact inner-vs-outer column math, recursive size-tag & nested-capsule measurement, and fast `'|'` pre-filter, GFM callouts (`> [!NOTE]` .. `[!CAUTION]`), proportional heading scales, `<!-- doc-style* -->` / `<!-- vspace* -->`, document-scoped `regularFont`, cached preprocessing, 3-tier images with floats and lightboxes, inline tags, and `ButtonMD`. |
| **Typography** | [`Typography/`](Typography/README.md) | `ImGui::` (`ImFontRole`, `StyledText`) | `IMGEE_DISABLE_TYPOGRAPHY` | 9-slot semantic font role hierarchy (`ImFontRole`), RAII `ScopedFontRole` guards, and inline `StyledText` (supporting both `<icon .../>` and `<icon ... />` self-closing tags) with continuous baseline alignment. |
| **Viewport** | [`Viewport/`](Viewport/README.md) | `ImGui::BeginZoomedViewport` | `IMGEE_DISABLE_ZOOMABLE_VIEWPORT` | Two-layer zoom container with optional `parent_scale` composition and zoom/resize-invariant scroll anchoring (`preserve_scroll_on_zoom`), keeping outer chrome sharp at `1.0x` while scaling scrollable inner content across `50%..250%`. |
| **DocViewer** | [`DocViewer/`](DocViewer/README.md) | `ImGui::DocumentViewer` | `IMGEE_DISABLE_DOC_VIEWER` | Turnkey standalone Markdown manual viewer with 15x chunk virtualization + LRU preprocess caching, zoom/resize-invariant scroll anchoring, two-row `1.0x` header chrome (`0.325s` debounced zoom + `0ms` Reset), auto-parsed ATX TOC jumper, 1-click scroll return (`↺`/`↻`), `#heading-slug` links, `"Glass"` + opacity/saturation slider, and 5-preset theme picker. |
| **WindowChrome** | [`WindowChrome/`](WindowChrome/README.md) | `ImGui::DrawWindowChromeBar` | `IMGEE_DISABLE_WINDOW_CHROME` | Standalone pure-ImGui window chrome with POD Data-In/Actions-Out API, centered Row-1 title over a subtle luminance-aware drag track (`show_drag_bar = true`), Level-1 Panel (left-pinned Zoom + `[Fit]`, right-justified controls, exact `CalcChromeMinWidth`/`CalcChromeOuterMinWidth`), Level-2 `[⚙]` Configurator popover (narrow-widget left-shift), binary `AdaptiveCollapse` (`16px` hysteresis), `0.325s` zoom debounce + `0ms` Reset, split Glass/Saturation slider, and opaque backdrop saturation compositing. |
| **OverlayCanvas** | [`Overlay/`](Overlay/README.md) | `ImGui::OverlayCanvas` | `IMGEE_DISABLE_OVERLAY` | Passive Layer-2 screen-grid HUD overlay engine for tiered callout bubbles (with seamless speech-bubble notches), anti-aliased HUD labels, and anchored glass pill badges -- double-buffered immediate + retained/TTL modes, off-frame-safe `MeasureOverlayBubble()`, `SetTopClampMargin()`, and zero widget/input capture. |

![Standalone DocumentViewer: Combining Viewport, Markdown, TimedTooltip, Typography, and Themes in a single call](../docs/images/fig_doc_viewer.png)

---

## Authoring Guidelines for Extensions

When adding or extending an ImGee subsystem:

1. **Self-Contained Folder:** Place headers and documentation in `extensions/<ExtensionName>/`.
2. **Header-Only Entrypoint:** Provide a self-contained `.h` entrypoint with order-independent `#include` guards and `#pragma push_macro("min")` / `max` protection for MSVC `<windows.h>` compatibility.
3. **Context & Caller-Owned State:** Isolate ambient state per `ImGuiContext*` or accept an explicit caller-owned state struct (such as `ZoomableViewportState` or `DocumentViewerState`).
4. **Dear ImGui Version Range:** Guard version-specific internals with `#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= ...)` so every header builds cleanly under `-Wall -Wextra -Werror -DIMGUI_DISABLE_OBSOLETE_FUNCTIONS` across Dear ImGui `v1.84.2` through `v1.92.8+`.
5. **Documentation:** Include a clear `README.md` with copy-pasteable C++ examples, configuration tables, and preprocessor opt-out flags.
