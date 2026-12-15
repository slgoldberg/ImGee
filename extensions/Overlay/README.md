# ImGee Extension: Passive HUD Overlay Canvas (`imgui_overlay_canvas.h`)

Standalone, header-only Layer-2 passive HUD overlay engine for ImGui (`v1.84.2` through `v1.92+`). It renders arbitrary screen-grid callout bubbles, anti-aliased HUD labels, and anchored glass pill badges directly onto the active window's `ImDrawList` -- with **zero** ImGui widget, focus, hover, or input capture, **zero** global singletons, and **zero** `imgui_internal.h` or simulator-SDK dependencies.

**Opt-out macro:** `#define IMGEE_DISABLE_OVERLAY`

---

## Core Design

* **Per-Instance Isolation (`ImGui::OverlayCanvas`):** Every plugin or subsystem owns its own `OverlayCanvas` instance so independent overlays never collide.
* **Double-Buffered Immediate Frame API:** `BeginImmediateFrame()` clears only the staging buffer while leaving the last committed snapshot untouched until `CommitImmediateFrame()` swaps buffers -- preventing 1-frame flicker when draw-submission callbacks run asynchronously from overlay render passes.
* **Retained / Wall-Clock TTL API:** `PostBubble()`, `PostText()`, and `PostBadge()` store ID-keyed items with optional wall-clock `ttl_sec` (`<= 0` = persistent until `RemoveRetained(id)` or `ClearRetained()`), pruned cleanly via `PruneExpired()`.
* **Zero Idle Cost:** `IsEmpty(now_sec)` returns `true` whenever both committed immediate and live retained lists are empty, and `Render()` emits **0 vertices** so host overlay windows skip submission cleanly when idle.
* **Off-Frame-Safe Measurement (`MeasureOverlayBubble()`):** Measures `OverlayBubbleItem` dimensions directly via `ImFont::CalcTextSizeA()` (never `ImGui::CalcTextSize()`, with a clean analytic fallback when `GImGui == nullptr` or the atlas is not yet built), sharing the exact layout computation with `Render()` so vertically stacked `BottomLeft` callout bubbles align with zero overlap.
* **Dual Coordinate Origins & Dynamic Top Clamp Margin:** Supports both `OverlayCoordOrigin::TopLeft` (`+Y` down) and `OverlayCoordOrigin::BottomLeft` (`+Y` up), automatic canvas-edge clamping (`clamp_to_canvas = true`), and per-canvas `SetTopClampMargin(float margin_px)` / `GetTopClampMargin()` (default `6.0f`; `<= 0` resets) so hosts can clear auto-hide top menu bars without shrinking canvas bounds.

---

## Quick Start

```cpp
#include "imgee.h" // or standalone #include "extensions/Overlay/imgui_overlay_canvas.h"

static ImGui::OverlayCanvas s_Overlay;

// 1. Immediate per-frame submission (safe outside ImGui::NewFrame()):
s_Overlay.BeginImmediateFrame();

ImGui::OverlayBubbleItem b;
b.x      = 24.0f;
b.y      = 40.0f;
b.origin = ImGui::OverlayCoordOrigin::BottomLeft;
b.tier   = ImGui::OverlayBubbleTier::Standard; // Compact / Standard / Large
b.title  = "Flight Telemetry";
b.lines  = { "IAS 142 kt | ALT 5,500 ft", "HDG 270 | VS +0 fpm" };
b.accent_color = ImVec4(0.25f, 0.78f, 0.95f, 1.0f);

const ImGui::OverlayBubbleMetrics m = ImGui::MeasureOverlayBubble(b);
s_Overlay.AddBubble(b);

// Stack a second bubble directly above the first with zero overlap:
b.y += m.total_height + 8.0f;
b.tier  = ImGui::OverlayBubbleTier::Compact;
b.title = "Wind";
b.lines = { "240 @ 12 kt" };
s_Overlay.AddBubble(b);

s_Overlay.CommitImmediateFrame();

// 2. Retained / TTL glass badge (keyed by ID):
ImGui::OverlayBadgeItem badge;
badge.x         = canvas_size.x * 0.5f;
badge.y         = 14.0f;
badge.anchor_x  = 0.5f;
badge.text      = "SPLIT VIEW";
badge.dot_color = ImVec4(0.30f, 0.90f, 0.45f, 1.0f);
badge.ttl_sec   = 4.0f;
s_Overlay.PostBadge("split_indicator", badge);

// 3. Render onto a full-screen passive overlay window (0 vertices when empty):
if (!s_Overlay.IsEmpty()) {
    s_Overlay.SetTopClampMargin(menu_bar_visible ? 34.0f : 0.0f);
    s_Overlay.Render(canvas_size);
}
```

![Passive HUD OverlayCanvas: Stacked speech-bubble callouts, styled inline spans, anchored glass pill badges, and drop-shadow HUD text](../../docs/images/fig_overlay_canvas.png)
