<!-- doc-style-pdf: toc=2 -->
# ImGee: Modern Ergonomic UI Toolkit for Dear ImGui
## Comprehensive Developer & User Manual (v1.7.2)

---

## 1. What ImGee Does For You (Executive Overview)

Stock [Dear ImGui](https://github.com/ocornut/imgui) is a brilliant immediate-mode canvas engineered primarily for game-engine debuggers and developer overlays. The moment you try to ship a polished desktop application, studio or CAD workstation, developer tool, or simulation panel with vanilla ImGui, you hit the same wall every developer hits:

1. **Missing Glyphs & Font Atlas Bloat:** Standard font atlases lack arrows, checkmarks, gears, and reset symbols (`↺`, `▲`, `▼`, `✓`, `⚙`, `✈`), rendering ugly missing-glyph boxes (`?`) unless you bake heavy custom icon fonts into VRAM.
2. **Hyperactive, Jittery Tooltips:** Stock `ImGui::SetTooltip()` flashes instantaneously when sweeping the mouse across controls, vibrates with every hand tremor, and clips off-screen near window edges.
3. **Inert Cursors & Scroll-Wheel Blindness:** Buttons and links leave the cursor on a dead `Arrow`; sliders, combos, and toggles ignore the mouse wheel (or worse, hijack window scrolling when closed); and users hesitate to tune settings because there is no 1-click "revert to default with undo."
4. **Flat, Labor-Intensive Text & Tables:** Mixing bold/monospace/colored inline text, status pills, or sortable/resizable tables requires dozens of lines of manual `ImDrawList` math and state boilerplate.

**`ImGee`** solves all of this in **a single `#include`**, with **zero `.cpp` files to compile** and **zero changes to your build system**:

* **Polite Stationary `TimedTooltip`s:** Dwell-verified, stationary sticky-note tooltips with viewport clamping, scroll dismissal, damped zoom scaling, and full Markdown formatting.
* **Tactile Immediate-Mode UI Controls:** Mouse-wheel sliders, combos, and directional `SelectPulldown`s with "Lens UI" tooltip latching, 1-click Reset-with-Undo (`↺` / `↻`), 270° rotary dimmer knobs with `OFF` detents, animated toggle switches, non-blocking file dialogs, and active OS cursor affordances (`Hand`, `ResizeNS`, `ResizeEW`).
* **Rich Markdown, GFM Tables & Semantic Typography:** Interactive CommonMark with sortable/resizable GFM tables, async 3-tier image loading (memory, disk, and off-thread HTTP/HTTPS) with text-wrapping floats and zoom/pan lightboxes, a turnkey `DocumentViewer`, `ImFontRole` semantic typography, baseline-aligned `StyledText`, status `<pill>` / `<badge>` / `<key>` capsules, curated color themes (`Charcoal`, `Rusty`, `Paper Light`), and a zero-font procedural vector icon engine.

### Ecosystem Relationship: Standalone `ImGee` & Turnkey `ImgWindow` Integration
* **`ImGee`** ([`slgoldberg/ImGee`](https://github.com/slgoldberg/ImGee)) is a **100% generic, standalone ImGui UI toolkit** (`v1.84` through `v1.92+`), living in its own dedicated GitHub repository alongside Lua's **LuiGee** and Peter Buckner's Python package **[`imgee`](https://pypi.org/project/imgee/)** for Python / XPPython3. Born in high-workload studio and flight-simulation environments, nothing in ImGee's core requires X-Plane or any specific windowing backend.
* **`ImgWindow`** ([`slgoldberg/ImgWindow`](https://github.com/slgoldberg/ImgWindow)) is the X-Plane C++ windowing and dynamic Panel Graphics (Vulkan/Metal + OpenGL) framework.
* **`ImgWindow/contrib/`** mounts `ImGee` directly at `contrib/ImGee/` (with convenience forwarder `contrib/imgee.h`) so X-Plane plugin authors using `ImgWindow` get the full toolkit and automatic texture/shutdown bridging out of the box, while keeping `ImgWindow` core 100% decoupled.

```
ImGee/
├── imgee.h                        # Canonical ImGee Master Header & Version Contract
├── imgee_demo.h                   # Opt-in Interactive Showcase (ShowImGeeDemoWindow / ShowImGeeDemoContent)
├── imgee_host_backend.h           # Standalone GPU Texture, Asset Path & Shutdown Hook Contract
├── includes.h                     # Folder Roll-Up Header (-> imgee.h)
├── extensions.h                   # Subsystem Roll-Up (-> extensions/includes.h)
├── widgets.h                      # Subsystem Roll-Up (-> widgets/includes.h)
├── imgee-global.h                 # Opt-in Global Scope Aliases (Markdown::, TimedTooltip::)
├── imgee_stbi_internal.h          # Isolated namespace/symbol-prefixed PNG/JPG/GIF/BMP/TGA decoder
├── imgee_stb_image.cpp            # Optional single-TU build unit (for -DIMGEE_EXTERNAL_STB_IMAGE)
├── stb_image.h                    # Vendored stb_image wrapped inside ImGeeStbi
├── LICENSE                        # Open-Source License (BSD 3-Clause)
├── docs/                          # ImGee User Guide & UX Design Manifesto (MD + PDF)
├── extensions/                    # Flagship Subsystems (TimedTooltip, Markdown, Typography, Viewport, DocViewer, WindowChrome, Overlay)
├── widgets/                       # Immediate-Mode UI Controls, File Dialogs & Vector Icons
└── themes/                        # Curated Color Palettes (Charcoal, Rusty, Paper Light)
```

---

## 2. Structural Architecture: The Two Categories of Content

Every component within ImGee is delivered strictly as a **single, self-contained C++ header file (`.h` only)**. There are zero `.cpp` compilation units to add to your build system, zero static or dynamic link dependencies, and zero order-of-inclusion restrictions. Each header contains its own header guards and self-contained forward declarations; you can `#include` ImGee headers in any order without circular dependency hazards.

ImGee separates its code into two distinct architectural categories:

### 2.1 Flagship Extensions (`extensions/`)
Extensions are feature-complete subsystems that solve deep architectural limitations of stock ImGui. Unlike simple widgets, extensions maintain frame-to-frame state, manage timing delays, parse CommonMark/GFM syntax, manage semantic font registries, or isolate content zoom:

* **`TimedTooltip` (`imgui_tooltip_ext.h`):** Replaces volatile, cursor-following vanilla `ImGui::SetTooltip()` with stationary, delay-timed tooltips featuring display boundary clamping, adaptive unbreakable-token wrap & 12% single-line orphan tolerance, zero-jump Frame-1 measurement on custom cards, post-interaction suppression + `5.0s` release cooldown (auto-bypassed when tooltip text changes), bounded `2.0x`/`60s` click-to-toggle pinning (`SetHostHoverlessPointerCallback`), cursor preservation, and wheel-scroll dismissal.
* **`Markdown` (`imgui_markdown_ext.h`):** Replaces flat plain ASCII with interactive CommonMark, full GFM tables with tristate column sorting, drag-resizing, exact inner-vs-outer column width math, and recursive size-tag/nested-capsule measurement, GFM callouts (`> [!NOTE]` .. `[!CAUTION]`), 3-tier images with text-wrapping floats and same-context lightboxes, parameterized styling tags (`<badge>`, `<pill>`, `<icon>`), and `ButtonMD`.
* **`Typography` (`imgui_font_roles.h` & `imgui_styled_text.h`):** A 9-slot semantic font role registry (`ImFontRole`), RAII scoped font guards (`ScopedFontRole`), and the `StyledText` engine for inline baseline-aligned sizing with zero Markdown document overhead.
* **`Viewport` (`imgui_zoomable_viewport.h`):** Two-layer `BeginZoomedViewport` / `EndZoomedViewport` container with `parent_scale` composition and zoom/resize-invariant scroll anchoring (`preserve_scroll_on_zoom`), keeping window chrome at crisp `1.0x` while zooming scrollable inner content across `50%..250%`.
* **`DocViewer` (`imgui_doc_viewer.h`):** Turnkey standalone `ImGui::DocumentViewer` combining `BeginZoomedViewport` and `MarkdownExt` with 15x section-chunk virtualization + LRU preprocess caching, zoom/resize-invariant scroll anchoring, an auto-parsed ATX TOC section jumper, 1-click scroll-to-top / return-to-spot (`↺`/`↻`), in-document live Find (`Ctrl+F` / `Cmd+F`), `#heading-slug` navigation, `"Glass"` + zero-shift opacity/saturation controls, and 5-preset theme switching.
* **`WindowChrome` (`imgui_window_chrome.h`):** Standalone pure-ImGui window chrome (`IMGEE_DISABLE_WINDOW_CHROME`) with a plain POD Data-In / Actions-Out API, centered Row-1 title over a subtle luminance-aware drag track (`show_drag_bar = true`), Level-1 Panel (left-pinned Zoom + `[Fit]`, right-justified Theme/Glass/Cursor, exact `CalcChromeMinWidth`/`CalcChromeOuterMinWidth`), Level-2 `[⚙]` Configurator popover (narrow-widget left-shift), binary `AdaptiveCollapse` (`16px` hysteresis), and luminance-aware opaque backdrop saturation compositing (`DrawWindowChromeBackdrop`).
* **`OverlayCanvas` (`imgui_overlay_canvas.h`):** Standalone passive Layer-2 HUD overlay engine (`IMGEE_DISABLE_OVERLAY`) for arbitrary screen-grid callout bubbles, anti-aliased HUD labels, and anchored glass pill badges -- double-buffered immediate + retained/TTL modes, off-frame-safe `MeasureOverlayBubble()`, per-canvas `SetTopClampMargin()`, and zero widget or input capture.

> [!IMPORTANT]
> **The Flagship Core:** `TimedTooltip`, `Markdown`, and `Typography` form the foundational triad of the ImGee suite, while `Viewport` and `DocViewer` build directly on top of them for turnkey in-app manuals and reference guides.

### 2.2 Immediate-Mode UI Widgets (`widgets/`) & Curated Themes (`themes/`)
Widgets are lightweight, zero-dependency, immediate-mode controls (`imgui_knobs.h`, `imgui_toggle_buttons.h`, `imgui_mouse_wheel_controls.h`, `imgui_badges.h`, `imgui_popup_menus.h`, `imgui_file_dialog.h`, `imgui_spinners.h`, etc.), paired with curated color palettes (`themes/imgui_styles.h`). They hook directly into ImGui's ambient context (`GImGui`, ID stack, `ImGuiStorage`, and active window draw lists) and live directly in the root `ImGui::` namespace to feel completely native.

* **Completely Independent:** Even if a project chooses not to install or enable any of the extensions, all widgets in `widgets/` remain 100% usable and self-sufficient.
* **Zero Mandatory State:** Widgets execute strictly within the immediate-mode paradigm, drawing antialiased vector geometry directly to `ImDrawList`.

![Example combining ImGee subsystems and widgets: Live Markdown scratchpad with interactive toolbar, status capsules, and vector icons](images/fig_cockpit_scratchpad.png)

---

## 3. Common Design Standards & Ecosystem Philosophy

ImGee follows strict architectural patterns established by the broader ImGui community:

### 3.1 Omar Cornut's Ecosystem Standard (Single Point of Discovery)
In official Dear ImGui extensions and ecosystem projects (such as `implot`, `imgui_club`, and `imnodes`), Omar Cornut explicitly advocates extending `namespace ImGui { ... }`.
* **Discoverability & Autocomplete:** Modern C++ developers rely heavily on IDE autocomplete. When typing `ImGui::`, developers immediately discover every capability available across the toolkit in one place.
* **Zero Cognitive Overhead:** Developers are not forced to memorize artificial root namespaces (such as `extgui::` or `imgee::`) or manage scattered `using namespace` directives.

### 3.2 Second-Level Sub-Namespaces for Subsystems
While extending `namespace ImGui` is essential, placing heavy packages directly into the root risks colliding with future ImGui core functions. ImGee cleanly encapsulates its multi-function subsystems within **second-level sub-namespaces**:
* `ImGui::TimedTooltip::`
* `ImGui::Markdown::` (with official shorthand alias `ImGui::MD::`)

*(Typography helpers such as `ImGui::ImFontRole`, `ImGui::SetFontRole`, `ImGui::ScopedFontRole`, and `ImGui::StyledText` live directly in `ImGui::` alongside standard text APIs.)*

Sub-namespaces allow extensions to reuse ImGui's standard vocabulary without ambiguity:
```cpp
ImGui::TimedTooltip::Text("Hover-delayed stationary tooltip.");
ImGui::MD::TextWrapped("Configure your **workspace** below.");
```

### 3.3 Convenient Root Shorthands & Global Scope
* Shorthands like `ImGui::TextMD(...)` and `ImGui::ButtonMD(...)` are exposed in the root `ImGui::` namespace.
* Defining `#define IMGEE_ENABLE_GLOBAL_NAMESPACES` publishes `Markdown::`, `MD::`, and `TimedTooltip::` directly to the global scope for maximum brevity.

### 3.4 Working with Immediate-Mode Widgets in C++
Developers consuming ImGee widgets should expect standard ImGui immediate-mode conventions:
* **Caller-Owned State:** Controls accept pointers to caller-owned primitives (e.g. `float* value`, `bool* open`). ImGee never allocates heap memory for persistent values unless explicitly requested.
* **Ambient Context:** Functions implicitly draw into the currently active `ImGuiWindow` and utilize ImGui's ambient style and font stacks.
* **ID Stack Safety:** Push and Pop IDs (`ImGui::PushID` / `ImGui::PopID`) apply seamlessly across all ImGee controls, rotary knobs, and reset buttons.

### 3.5 The ImGee UX Design Manifesto (Human Factors Standard)
For the full architectural philosophy, ergonomics theory, and interaction rules governing ImGee, see the companion document:
* **[The ImGee UX Design Manifesto](ImGee_UX_Design_Manifesto.md)** (`ImGee_UX_Design_Manifesto.pdf`):
  * **Part I: The Architectural Foundation (The Framework's Promise):**
    * **Flight Deck Cognitive Reality:** Protecting Expert Mode (muscle memory & peripheral vision); eliminating Thinking Mode interruptions.
    * **The Zero-Inert Law:** Mandatory active cursor affordances (`Hand`, `ResizeNS`, `ResizeEW`, `TextInput`) for all interactive elements.
    * **First-Gesture Discoverability:** Natural list ordering (+1 on scroll down) and eliminating initial-gesture false negatives.
    * **Monotonic vs. Categorical Dialectic:** Strict rules for clamping (`wrap = false`) vs. circular wrapping (`wrap = true`).
    * **The Lens UI Principle:** Modal focus latching with > 6 px hysteresis during open-menu wheel navigation.
    * **Container Pass-Through:** Closed pulldowns pass scroll events through to parent scrollable containers.
    * **Stationary, Polite Assistance (TimedTooltips):** Why stock ImGui tooltips fail (instant-flash strobing, mouse-bound jitter, target occlusion) and why stationary, dwell-verified TimedTooltips prevail.
    * **Reversibility & Non-Destructive Defaults:** 1-click restore (`↺`) with instant undo history.
  * **Part II: The Developer's Covenant (Promises to the End User):**
    * The Seven Sacred Promises: Banish legacy tooltips, match data physics, honor natural list order, eliminate ambiguous cursor pixels, prevent scroll traps, offer 1-click restore, and prioritize semantic scanning hierarchy.
  * **Appendix A: Canonical Verification Checklists:** Turnkey compliance checklists for framework architects and downstream plugin developers.

---

## 4. Generic ImGui Core & Multi-Language Bindings

**ImGee core is 100% generic ImGui.** Nothing in the C++ toolkit inherently requires any simulator or platform-specific framework -- any desktop application, studio/audio/CAD tool, game engine, or simulation host utilizing ImGui can consume ImGee directly.

### 4.1 LuiGee: Lua Bindings for FlyWithLua
For Lua developers in the X-Plane ecosystem, ImGee's UI capabilities are brought directly into the Lua scripting environment as **LuiGee**.
* **Broad Simulator Support:** Available for ImGui-based windows in FlyWithLua across all X-Plane versions from **X-Plane 11.20 through the latest X-Plane 12+ releases and into the future**.
* **Zero-Boilerplate Scripting:** Exposes animated switches, rotary knobs, vector icons, and timed tooltips to Lua developers with idiomatic syntax.

### 4.2 `imgee` (Python / XPPython3)
For Python developers (including XPPython3 plugin authors), Peter Buckner maintains the standalone Python package **[`imgee`](https://pypi.org/project/imgee/)** on PyPI, implementing ImGee's widgets, typography, and UX patterns natively in Python.

### 4.3 Community & Other Language Bindings
We warmly welcome community bindings and wrappers for additional environments and languages (such as **Rust** and **C#**).

---

## 5. Integration Models & Include Paths

One of the central design principles of **ImGee** is immediacy: you do not need to initialize subsystems, configure factories, or add `.cpp` files to your build scripts. Everything is configured and ready out of the box in a single `#include`.

### 5.1 Standalone Clone or Git Submodule (Recommended)
When consuming **ImGee** directly from its standalone Git repository (e.g. `git submodule add https://github.com/slgoldberg/ImGee.git third-party/ImGee`), include `imgee.h`:

```cpp
// When ImGee/ itself is on your -I include path:
#include "imgee.h"

// Or when the parent directory of ImGee/ is on your -I include path:
#include "ImGee/imgee.h"
```

### 5.2 A-La-Carte & Order-Independent Inclusion
ImGee is architecturally modular and order-independent -- cross-extension bridges (such as `ImGui::TimedTooltip::TextMD` and rich Markdown widget tooltips) activate automatically regardless of include order:

```cpp
// Option A: Include only extensions (TimedTooltip, Markdown, Typography, Viewport, DocViewer):
#include "ImGee/extensions.h"

// Option B: Include only immediate-mode UI widgets (Knobs, Toggles, Wheel Sliders, Badges, Icons):
#include "ImGee/widgets.h"

// Option C: Cherry-pick individual headers in any order:
#include "ImGee/widgets/imgui_knobs.h"
```

### 5.3 Standalone GPU Texture & Lifecycle Hook (`ImGee::HostBackend`)
All vector widgets, icons, themes, typography, tooltips, and Markdown text/tables work with zero host callbacks. If your standalone ImGui app (GLFW, SDL, Win32, Metal, Vulkan, DX11/DX12) also renders **local disk or async HTTP/HTTPS Markdown images**, register your texture upload/delete callbacks via `ImGee::SetHostBackend(...)` and call `ImGee::Shutdown()` prior to tearing down your graphics device.

### 5.4 Turnkey X-Plane Integration via `ImgWindow`
When consuming **ImGee** inside an X-Plane project via `ImgWindow` (where `ImGee` is mounted at `ImgWindow/contrib/ImGee/`):

```cpp
// Recommended when the parent folder of ImgWindow/ is on your -I include path:
#include "ImgWindow/contrib/imgee.h"

// Or if ImgWindow/ itself is on your -I include path (e.g. imgui4xp):
#include "contrib/imgee.h"
```

*(Note: `#include "contrib/imgee.h"` includes strictly ImGee, whereas `ImgWindow`'s `#include "contrib.h"` serves as its broader multi-package community umbrella header. Always match exact filename casing so Linux builds succeed cleanly.)*

### 5.5 Ready by Default Out of the Box
Every capability described in this manual is **100% active and enabled out of the box**:
* **Procedural Vector Icons** resolve automatically without font atlas baking.
* **Stationary Timed Tooltips** eliminate cursor jitter and support rich Markdown out of the box.
* **Tactile Input Affordances** (sliders with reset/undo buttons, rotary knobs, animated toggles, directional pulldowns) compile cleanly into `ImGui::`.
* **Formatted Markdown, GFM Tables & 3-Tier Images** render interactive documentation with zero external build dependencies (and bridge automatically to `ImgWindow` texture management whenever `ImgWindow.h` is present).

*(For projects with strict binary constraints or symbol conflicts, granular `IMGEE_DISABLE_*` opt-outs are documented in [Appendix A](#appendix-a-preprocessor-opt-out-configuration--build-matrix)).*

### 5.6 Quick-Start Interactive Showcase (`imgee_demo.h`)
Just like stock ImGui ships `ImGui::ShowDemoWindow(bool* p_open)` so you can try every widget in a running app, ImGee provides an optional single-header showcase in `imgee_demo.h`.

To keep production plugins lean, `imgee_demo.h` is **strictly opt-in** -- zero demo code is compiled unless you pull it in via either of two paths:

```cpp
// Option A: Include imgee_demo.h directly (pulls in imgee.h if needed):
#include "imgee_demo.h"

// Option B: Enable the showcase through the master umbrella header:
#define IMGEE_INCLUDE_DEMO
#include "imgee.h"
```

Once enabled, call the standalone window helper in normal ImGui apps, or embed the inner content directly inside a host-owned window (such as `ImgWindow`, `FlyWithLua` / `LuiGee`, or Python via [`imgee`](https://pypi.org/project/imgee/) / XPPython3):

```cpp
// 1. Standalone ImGui window (mirrors ImGui::ShowDemoWindow):
static bool s_ShowImGeeDemo = true;
if (s_ShowImGeeDemo) {
    ImGui::ShowImGeeDemoWindow(&s_ShowImGeeDemo);
}

// 2. Host-owned / embedded window (legacy 2-arg call, 100% source-compatible):
if (ImGui::Begin("ImGee Interactive Gallery")) {
    // Pass host_supports_transparency = false when popped out to opaque OS chrome:
    ImGui::ShowImGeeDemoContent("##Demo", /*host_supports_transparency=*/true);
}
ImGui::End();

// 3. Host-owned window with optional whole-window proportional zoom hook (v1.6.0):
ImGui::ImGeeDemoHostHooks hooks;
hooks.supports_transparency = true;
hooks.top_right_inset       = 0.0f;  // Reserve trailing px if host overlays a top-right button (e.g. Pop-In)
hooks.zoom_commit_delay_sec = 0.50f; // Debounce rapid wheel / [-]/[+] ticks before resizing host window
hooks.user_data             = my_window_ptr;
hooks.on_zoom_changed = [](float old_zoom, float new_zoom,
                           int unscaled_chrome_w, int unscaled_chrome_h,
                           void* ud) {
    // Combine unscaled_chrome_w/h with host outer chrome and scale window geometry cleanly
    (void)old_zoom; (void)new_zoom; (void)unscaled_chrome_w; (void)unscaled_chrome_h; (void)ud;
};
ImGui::ShowImGeeDemoContent("##Demo", hooks);
```

**Whole-Window Proportional Zoom & `ImGeeDemoHostHooks` (`v1.6.0`):** The fixed `1.0x` top strip places the compact `Zoom:` suite (`75%..200%`, `5%` steps, with repeat-throttled `[-]`/`[+]` buttons, a `MouseWheelSlider`, and a 1-click Reset / A-B Restore button) on the **left** right after the `Demo` menu so rapid resizing never shifts the zoom controls out from under the cursor in 2D or VR, while `Theme:`, **Glass**, and **Opacity/Saturation** (`2%` per wheel notch) stay right-aligned (honoring optional `hooks.top_right_inset`) and the live `IMGEE_VERSION` pill (`[v1.7.2]`) + `ImGui` version readout sit neatly in the bottom status footer. Dragging the slider previews tab content live and commits `on_zoom_changed` immediately on mouse release; wheel notches and `[-]`/`[+]` clicks debounce for `hooks.zoom_commit_delay_sec` (default `0.50s`, set `<= 0.0f` for immediate commits) so continuous zooming fires one clean host resize; Reset/Restore and programmatic `ImGui::SetImGeeDemoZoom(float)` / `ImGui::ToggleResetImGeeDemoZoom()` commit immediately. Top chrome, tabs, and the status footer remain crisp at `1.0x` while tab bodies (including Tab 7's embedded `DocumentViewer` via `parentZoom`) scale proportionally. `ShowImGeeDemoWindow` automatically wires a default proportional resize handler clamped cleanly inside the viewport.

**Non-Destructive Theme, Glass Opacity & Opaque Saturation (`Restore Host Style`):** When the showcase first opens in an `ImGuiContext*`, it captures a snapshot of your host application's current `ImGuiStyle` and auto-detects whether it matches one of the 5 built-in presets or a custom `"Host Style"`. Hover and spin the mouse wheel directly over the top-bar `Theme:` `MouseWheelCombo` to preview palettes without opening a menu. The adjacent **Glass** toggle and always-visible percentage slider (synced 1:1 with Tab 2's **Transparent HUD** toggle and slider) never reset your slider value when switching modes: when **Glass** is ON on a transparent-capable host, **Opacity** adjusts live `ImGuiCol_WindowBg` translucency; when **Glass** is OFF or `host_supports_transparency` is `false` (e.g., popped out to an opaque OS window), ImGee draws a 100% opaque neutral backdrop behind the window so **Saturation** smoothly tunes theme tint intensity with 0% see-through. Click **`Demo -> Restore Host Style`** (or the **Restore Host Style** button on Tab 1) at any time to put your application's original palette, alpha, and metrics back untouched.

**Global Dynamic Cursor Switch (`v1.5.5`):** Call `ImGui::SetDynamicCursorsEnabled(bool enabled)` (default `true`) and `ImGui::GetDynamicCursorsEnabled()` at any time to globally enable or suppress ImGee's `Hand`, `ResizeNS`, and `ResizeEW` hover cursor overrides across every widget and extension (useful when users prefer the native OS pointer or notice software-cursor latency under heavy GPU load).

**Programmatic Tab, Theme & Zoom Helpers (`v1.5.0`, `v1.6.0`) & Live Browser Playground:** Call `ImGui::SetImGeeDemoTab(int tab_index_0_based)`, `ImGui::SetImGeeDemoTheme(int theme_index)`, or `ImGui::SetImGeeDemoZoom(float zoom)` / `ImGui::GetImGeeDemoZoom()` to jump straight to a specific tab (`0..7`), palette (`0..4`), or zoom level (`0.75..2.00`) without locking out manual controls. Hovering the 8 tab headers also supports Natural List Order mouse-wheel cycling (`wheel down` -> next tab, clamped `0..7`, respecting `GetMouseWheelAutoDefeat()`). You can test-drive the exact C++ showcase at 60fps right in your web browser (WebAssembly + WebGL2, zero install, with native browser clipboard & Markdown code-block `Copy` support and thumb-friendly HTML `[-]` `100%` `[+]` zoom controls) at [`https://slgoldberg.github.io/ImGee/playground/`](https://slgoldberg.github.io/ImGee/playground/) (supporting `?tab=1..8`, `?theme=dark|light`, and `?zoom=75..200` deep links).

#### Visual Tour of All 8 Interactive Tabs

<img src="images/fig_demo_tab1.png" align="right" width="310" alt="Tab 1: Overview"/>

**1. Overview:** Switch live between `Charcoal`, `Rusty`, `ImGui Dark`, `ImGui Classic`, and `Paper Light`, inspect live color swatches, preview wrapped `StyledText`, toggle global UX controls (`SetMouseWheelAutoDefeat`, `SetDynamicCursorsEnabled`, live Demo dwell delay), and click **Restore Host Style** to revert cleanly.

<br clear="all"/>

<img src="images/fig_demo_tab2.png" align="right" width="310" alt="Tab 2: Sliders & Knobs"/>

**2. Sliders & Knobs:** Test mouse-wheel `SliderWithReset`, `PercentSliderWithReset`, and `MouseWheelCombo` alongside animated `ToggleButton` switches, segmented `ToggleButtons`, and 270-degree `Knob`, `KnobWithReset`, and two-step `OFF` `DimmerKnob` controls (including hover/click-to-toggle knob label tooltips).

<br clear="all"/>

<img src="images/fig_demo_tab3.png" align="right" width="310" alt="Tab 3: Menus & Links"/>

**3. Menus & Links:** Try `SelectPulldownMD` (scroll pass-through when closed, Lens UI wheel tooltips when open), a Hover-Latching Menu Strip (`BeginMenuStrip` / `BeginStripMenu`) with live `AboveItem` / `BelowItem` anchor switching, `*Link` hand-cursor controls, and `CopyButton` / `CopyLastItemButton`.

<br clear="all"/>

<img src="images/fig_demo_tab4.png" align="right" width="310" alt="Tab 4: Tooltips & Badges"/>

**4. Tooltips & Badges:** Experiment with live-tweakable `TimedTooltip` dwell delay and max-display timeout sliders (affecting tooltips across all 8 tabs without mutating host defaults, plus 1-click Reset Defaults and a `TextMDLink` click-to-toggle chaser), auto-contrasting `Badge` and `Pill` / `PillNamed` capsules, 3D `<key>` keycaps, procedural `Spinner`s, and live `RadialTimer` / `CountdownTimer` dials.

<br clear="all"/>

<img src="images/fig_demo_tab5.png" align="right" width="310" alt="Tab 5: Icons"/>

**5. Icons:** Search and resize all 28 built-in procedural vector icons (`DrawVectorIcon`, including straight keyboard arrows `arrow-up`/`down`/`left`/`right` and filled `caret-*` triangles), test custom tinting, try `IconButton` / `ButtonIcon`, and click any tile to copy its Markdown `:icon:` shortcode to the clipboard.

<br clear="all"/>

<img src="images/fig_demo_tab6.png" align="right" width="310" alt="Tab 6: Files & Diag"/>

**6. Files & Diag:** Exercise non-blocking `FilePickerCombo`, `OpenFileDialog`, and `SaveFileDialog` modals with a live scrollable file preview (and sample file saving in the local directory or `/assets/samples` browser sandbox) alongside live `IMGEE_VERSION`, `IMGUI_VERSION`, `HostBackend` callback status, and active subsystem compile-time flags.

<br clear="all"/>

<img src="images/fig_demo_tab7.png" align="right" width="310" alt="Tab 7: DocViewer"/>

**7. DocViewer:** Test-drive an embedded `DocumentViewer` with `50%-250%` zoom, ATX Table-of-Contents jumping, live In-Document Search (`Ctrl+F`) drawing highlights behind text glyphs, and two-way theme synchronization with the showcase's top bar.

<br clear="all"/>

<img src="images/fig_demo_tab8.png" align="right" width="310" alt="Tab 8: Markdown"/>

**8. Markdown:** Edit live CommonMark side-by-side with rendered output featuring inline `<badge>` / `<pill>` / `<key>` / `:icon:` tags, GFM alert callout cards, tristate sortable and drag-resizable tables with delayed column tooltips, and copyable fenced code blocks.

<br clear="all"/>

---

## 6. Orientation Roadmap & User Manual Directory

To guide developers through the suite, this manual is structured into dedicated, modular reference sections:

* **Getting Started**
  * **[Integration Models & Opt-In Interactive Showcase](#56-quick-start-interactive-showcase-imgee_demoh)**: Single-header include paths, standalone `HostBackend`, `ImgWindow` integration, and the 8-tab `ShowImGeeDemoWindow` / `ShowImGeeDemoContent` showcase.
* **Part I: Flagship Extensions Suite**
  * **[TimedTooltip Extension](#7-flagship-extension-stationary-timed-tooltips-imgui_tooltip_exth)**: Stationary delayed tooltips, screen-edge clamping, and scroll dismissal.
  * **[Markdown Extension](#8-flagship-extension-rich-markdown-engine--gfm-tables-imgui_markdown_exth)**: CommonMark rendering, GFM tables & callouts, 3-tier floated/lightbox images, and custom tags.
  * **[Typography & DocumentViewer](#9-foundation-extension-semantic-typography--font-roles-imgui_font_rolesh--imgui_styled_texth)**: `ImFontRole` 9-slot registry, baseline-aligned `StyledText`, and standalone `ImGui::DocumentViewer` with live Find.
* **Part II: Immediate-Mode UI Widgets & Themes Catalog**
  * **[Procedural Vector Icons](#101-procedural-vector-icon-engine--glyphs-imgui_iconsh)**: Zero-texture vector engine and `IconButton` / `ButtonIcon`.
  * **[Rotary Knobs & Dimmer Dials](#102-rotary-knobs--dimmer-dials-imgui_knobsh)**: 270° potentiometers with ticks, readout, 2-step `OFF` detents, and 1-click reset.
  * **[Mouse-Wheel Sliders with Reset](#103-mouse-wheel-sliders--reset-chasers-imgui_mouse_wheel_controlsh)**: Sliders and combos with natural wheel stepping and 1-click Reset-with-Undo.
  * **[Badges, Pills & Status Capsules](#104-badges-pills--status-capsules-imgui_badgesh)**: Badges, pills, named-icon capsules (`PillNamed`), and `<key>` keycaps.
  * **[Tactile Animated Toggles](#105-tactile-animated-toggle-switches-imgui_toggle_buttonsh)**: Animated toggle switches and segmented dual toggles with per-state tooltips.
  * **[Activity Spinners & Countdown Dials](#106-procedural-activity-spinners--countdown-dials-imgui_spinnersh)**: Activity spinners, progress rings, and radial countdown timers.
  * **[Directional Popups, SelectPulldown & Menu Strips](#107-directional-popups-selectpulldown--hover-latching-menu-strips-imgui_popup_menush)**: Directional blossoming popups, 1-line Lens UI selectors, and Hover-Latching Menu Strips.
  * **[Clickable Links & Copy Buttons](#108-clickable-links-cursor-affordances--copy-buttons-imgui_clickable_linksh--imgui_copy_buttonh)**: Active `Hand` cursor wrappers, click-to-toggle tooltips, and anti-twitch clipboard buttons.
  * **[Non-Blocking File Dialogs & Pickers](#109-non-blocking-file-dialogs--toolbar-pickers-imgui_file_dialogh)**: Non-blocking `OpenFileDialog`, `SaveFileDialog`, and inline `FilePickerCombo`.
  * **[Curated Color Themes](#1010-curated-color-themes-themesimgui_stylesh)**: Turnkey `Charcoal`, `Rusty`, and `Paper Light` palettes replacing ImGui's stock neon blue.
* **Part III: Reference & Standards**
  * **[Appendix A: Preprocessor Opt-Out Configuration](#appendix-a-preprocessor-opt-out-configuration--build-matrix)**: Granular `IMGEE_DISABLE_*` switches for binary size and symbol isolation.
  * **Companion Standard: [The ImGee UX Design Manifesto](ImGee_UX_Design_Manifesto.md)** (`ImGee_UX_Design_Manifesto.pdf`): Canonical human factors and interaction engineering tenets.

---

## 7. Flagship Extension: Stationary Timed Tooltips (`imgui_tooltip_ext.h`)

Vanilla tooltips follow the cursor frame-by-frame like a bee, creating visual distraction, resetting scroll state, and clipping off-screen when near monitor borders. ImGee elevates ImGui tooltips to be stationary, anchored, and cursor-aware:

```cpp
// 1. Plain text stationary tooltip
ImGui::Button("Flaps 15");
ImGui::TimedTooltip::Text("Takeoff flap detent. Generates additional lift with moderate drag.");

// 2. Full Markdown stationary tooltip
ImGui::Button("GPWS");
ImGui::TimedTooltip::TextMD(
    "### Ground Proximity Warning System\n"
    "* **Terrain Ahead:** Pull up immediately.\n"
    "* **Glideslope:** Deviation exceeds 1.3 dots."
);

// 3. Low-level custom widget block (zero-arg EndStationaryTooltip() matches ImGui::EndTooltip()):
ImGui::Button("Engine Monitor");
if (ImGui::TimedTooltip::BeginStationaryTooltip("EngineMonitorTip")) {
    ImGui::Text("EGT: 640 C");
    ImGui::ProgressBar(0.75f, ImVec2(150.0f, 14.0f));
    ImGui::TimedTooltip::EndStationaryTooltip(); // Or pass the same ID / str_id
}
```

*(Note: As of `v1.4.0`, `ImGui::TimedTooltip::EndStationaryTooltip()` can be called with zero arguments just like stock `ImGui::EndTooltip()`. The existing `EndStationaryTooltip(ImGuiID)` and `EndStationaryTooltip(const char*)` overloads remain fully supported and resolve the caller's original tooltip ID from an internal per-context stack so font pops and cached sizes always stay balanced.)*

### Key Tooltip Affordances:

<img src="images/fig_timed_tooltips.png" align="right" width="385" alt="Stationary TimedTooltip with dwell delay and embedded status pills"/>

* **Initial Dwell Delay & Click-Only Mode (`v1.5.1`, 6-frame floor in `v1.5.6`):** Prevents accidental popup flashing while sweeping the mouse across dense control panels (`hover_delay_cycles`, default `25` frames). Active hover dwell enforces a 6-frame minimum floor (`0..5` defensively clamps to `6`), while setting `hover_delay_cycles < 0` (for example `-1`) disables hover auto-triggering completely for **click-only tooltips** driven via `TimedTooltip::TextMDLink` or `TimedTooltip::ToggleOnClick()`. Adaptive `max_display_cycles` measures inner content height (excluding tooltip window padding) so short 1-2 line tips dismiss crisply while tall multi-paragraph manuals gain extra reading time.
* **Stationary Anchor:** Freezes in position once visible, allowing effortless, relaxed reading.
* **Smart Screen Clamping:** Automatically nudges inside the display or host window boundaries.
* **Post-Interaction Suppression, `5.0s` Release Cooldown & Text-Change Bypass (`v1.7.2`):** Clicking, dragging, wheel-scrolling, typing in an `InputText`, or calling `ImGui::TimedTooltip::MarkItemInteracted()` dismisses any active tooltip, latches `dismissed_until_unhover` (`suppress_after_interaction = true`), and starts a per-widget `5.0s` cooldown (`dismiss_cooldown_sec`) measured from the last active interaction frame so tooltips never re-nag right after you adjust a control. When a stateful toggle or button changes its tooltip text after interaction, the cooldown is automatically bypassed on re-hover (`suppressed_text_hash`) so the new state's tooltip opens immediately after normal dwell.
* **Bounded Click-to-Toggle Pinning & Hoverless Pointer Hook (`v1.6.0` / `v1.7.2`):** Tooltips opened via click-to-toggle (`*Link` controls, `TimedTooltip::ToggleOnClick()`, knob/slider/drag/combo labels, and passive `AdjustItemOnMouseWheel` / `CycleItemOnMouseWheel` targets) ignore `IsMouseDragging(0)` while the opening mouse button stays held (`opening_click_held`) and receive a bounded reading lifetime (`pin_click_toggled_tooltips = true`, `click_pin_timeout_multiplier = 2.0f`, plus an unconditional `60s` wall-clock cap). Hosts can register `SetHostHoverlessPointerCallback(bool (*)())` (queried via `IsHostHoverlessPointer()`, auto-wired to `ImgWindow::IsUsingVrWand()`): under a hoverless VR pointer, click-pinned tooltips stay open across post-click `(-FLT_MAX, -FLT_MAX)` cursor clears; on 2D desktop / VR mouse, moving off the item dismisses after `grace_period_cycles`, while activating another widget or clicking outside dismisses immediately with 0 grace.
* **Adaptive Wrap-Width Expansion & Zero-Jump Custom Cards (`v1.7.2`):** Both `TimedTooltip::Text*` and `TimedTooltip::TextMD*` expand wrap width cleanly up to `max_wrap_width` for long unbreakable tokens (file paths, datarefs, URLs, inline `` `code` `` measured with resolved `ImFontRole::Monospace`) and apply a 12% single-line orphan tolerance so near-fit 1-line tips stay on one line. Custom `BeginStationaryTooltip` / `BeginStationaryTooltipProxy` cards perform a one-shot offscreen Frame-1 `DC.CursorMaxPos` measurement so Frame 2 opens directly at its final edge-clamped/flipped position with zero 1-2 frame jump.
* **Host Window-Move Suppression (`SetHostWindowMovingCallback`, `v1.6.0`):** Hosts can register `ImGui::TimedTooltip::SetHostWindowMovingCallback(bool (*)())` (guarded by `IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED`) so dragging or resizing a floating host window -- even via right-drag or custom drag bars where local `io.MousePos` does not move -- immediately dismisses any active tooltip and resets dwell timers cleanly (without latching post-interaction cooldown). Right/middle mouse drags and holds are also suppressed automatically as a standalone fallback.
* **Wheel-Defeat Dismissal:** Rolling the mouse wheel immediately closes the tooltip so it never blocks scrolling views.
* **Base-Font Isolation:** When `TooltipConfig::font` is left `nullptr`, tooltips automatically resolve the base UI font (`ImFontRole::Regular`, `io.FontDefault`, or `io.Fonts->Fonts[0]`) during both pre-measurement and rendering -- so calling `TimedTooltip` inside a compact caller `PushFont(...)` scope never shrinks body text relative to inline bold, italic, or monospace spans.
* **Font Scaling & Damped Compression:** Automatically dampens font zoom (using a non-linear curve with a 0.90f floor and 1.65f ceiling) so tooltips stay readable without ballooning into unwieldy screen-filling rectangles on ultra-wide or 4K monitors.

<br clear="all"/>

---

## 8. Flagship Extension: Rich Markdown Engine & GFM Tables (`imgui_markdown_ext.h`)

The ImGee Markdown engine transforms plain text strings into fully interactive in-app documentation:

```cpp
const char* doc = R"(
# Flight Operations Manual
The **Autopilot Flight Director System** (AFDS) manages aircraft trajectory.

### Status Annunciations
| Mode | Status | Armed | Minimum Speed |
| :--- | :---: | :---: | :--- |
| **LNAV** | <badge=success>ENGAGED</badge> | Yes | `V2 + 15` |
| **VNAV** | <badge=warning>ARMED</badge> | Yes | `250 KTS` |
| **ILS** | <badge>STANDBY</badge> | No | `VREF + 5` |

> [!NOTE]
> Ensure barometric altimeters are set to standard pressure (29.92 IN HG / 1013 HPA) when passing transition altitude.
)";

ImGui::Markdown::Text(doc);
```

### Key Markdown Affordances:
* **Tristate Column Sorting:** Click any column header to cycle Ascending -> Descending -> Default sort.
* **Delayed Table Control Tooltips & Metadata Overrides (`v1.3.0`):** Sortable headers, column dividers, and the right-edge width grip automatically display context-aware `TimedTooltip` guidance (announcing the next step in the tristate sort cycle or A/B layout toggle), controlled globally via `MarkdownConfig::enableTableTooltips` / `tableTooltipCallback` or per-table via `<!-- table-preset: ... -->` directives: `tooltips=off` / `headers-only`, `sort-tooltips=off`, `header-tooltips=off`, `resize-tooltips=off`, `grip-tooltip="..."` / `off`, pipe-separated `col-tooltips="A | B | off"`, and 0-based `tip0="..."` / `col0-tooltip="..."` (with `\n` / `\"` escape decoding and passive hover support on non-sortable tables). When `TimedTooltip` is disabled and no custom callback is set, table controls stay strictly silent rather than falling back to instant-pop tooltips.
* **Interactive Drag Sizing:** Adjust column dividers directly with instant mouse feedback.
* **Persistent Presets:** Save and restore column widths via inline comment tags (`<!-- table-state: ... -->`).
* **Native Blockquotes & GFM Callout Cards:** Standard `> ...` blockquotes (including nested `> > ...` quotes) and all five GitHub-Flavored Markdown callouts (`> [!NOTE]` / `[!INFO]`, `[!TIP]`, `[!IMPORTANT]`, `[!WARNING]`, `[!CAUTION]` in both multi-line and inline forms, plus `<callout type=... title="...">` and `<blockquote>` tags) render out of the box with zero-font procedural vector icons and full nesting support for code blocks (including quoted code fences) and tables.
* **Aligned & Text-Wrapping Figures, Captions, & Interactive Lightbox:** Markdown images support horizontal block alignment (`=68% center`, `align=right`, `<center>![Alt](<pic.png =68%>)</center>`), true text-wrapping floats (`float=left` / `float=right` and HTML `<img align="left|right">` with mid-paragraph reflow, optional `gap=` / `margin=` spacing, explicit `<clear/>` / `<br clear="all"/>` / `<!-- clear -->` clearing, scoped end-of-card clearance, and narrow-viewport fallback), proportional content-zoom scaling (`nozoom` / `scale=fixed` opt-out), centered inline-Markdown figure captions (`caption`, `caption="Figure 1: **Overview**"`, `nocaption`, `mdConfig.showImageCaptions`), `baseDir` documentation subfolder fallbacks (`images/`, `../`, `../images/`), and an opt-in same-context click-to-enlarge lightbox (`lightbox` / `zoom` / `expand`, `nolightbox`, `mdConfig.enableImageLightbox`) clamped to the host window bounds with a top-right hover zoom strip (`[-]  [100%]  [+]  [↺]`), smooth mouse-wheel zoom, drag-to-pan, and zero secondary OS windows.
* **Two-Layer Zoomable Document Viewports (`imgui_zoomable_viewport.h`):** `ImGui::ZoomableViewportState` + `ImGui::BeginZoomedViewport(...)` / `ImGui::EndZoomedViewport()` + `ImGui::ZoomViewportControls(...)` keep header/footer chrome at crisp `1.0x` while zooming scrollable inner content smoothly across `[0.50x .. 2.50x]`.
* **Syntax-Highlighted Code Blocks & Copy Buttons:** Shaded fenced code blocks include built-in syntax highlighting and branded language chips for `lua`, `cpp`, `python` (`py`, `python3`), and `markdown` / `md`, along with one-click clipboard copying and 1.5s visual feedback (automatically suppressed inside non-interactive Markdown `TimedTooltip` popups in `v1.7.0`). Fenced `markdown` / `md` blocks start in live **Preview** mode by default (`MarkdownConfig::defaultMarkdownCodeBlockPreview = true`, with a 1-click `Raw / Preview` toggle in the header and nesting-safe underlay rendering for embedded code blocks and tables); set `defaultMarkdownCodeBlockPreview = false` to opt into Raw-by-default.
* **Proportional Heading Scales, `<!-- doc-style* -->`, `<!-- vspace* -->` & Fast Rendering (`v1.7.0`):** `MarkdownHeadingFormat` adds `scale` (relative multiplier off body size on ImGui `v1.92+`, with `MarkdownConfig::ApplyProportionalHeadings(...)` for 1-line setup) and `spaceBefore`, paired with per-document `<!-- doc-style: ... -->` / `<!-- doc-style-imgui: ... -->` / `<!-- doc-style-pdf: ... -->` directives (including `preset=manual|reference`) and `<!-- vspace -->` / `<!-- vspace=N -->` spacers. `RenderInternal()` establishes `mdConfig.regularFont` as a document-scoped baseline (fixing inline links, list bullets, and `vspace` sizing when ambient and body fonts differ), pre-filters non-pipe prose lines before probing `TryParseTable()`, and exposes `PreprocessMarkdownExt()` / `RenderPreprocessedMarkdownExt()` for one-time cached preprocessing.
* **Exact GFM Table Column Widths, Nested Capsules & Size-Tag Measurement (`v1.7.2`):** `RenderTableBlock()` separates `std::ceil`-rounded pure inner column widths from exact unscaled `table_overhead_w` (matching ImGui's `CellPadding.x` and border math), eliminating `WidthStretch` narrow-column inflation, `WidthFixed` double-padding in 2-column tooltip tables, and premature single-word orphan wrapping. `TableDetail::CalcCellVisualWidth()` delegates to `MeasureMarkdownLineWidth()` (pushing header `boldFont` for header cells), which recurses cleanly across dynamic `<tiny>`..`<huge>` size tags (`0.72x`..`1.50x` on `v1.92+`), bold/italic/color wrappers, and nested capsules (such as `<big><badge mono>...</badge></big>`) while preserving intraword underscores and literal tokens like `C++`.

![GFM Markdown Tables: Resizable, sortable tables with inline status badges](images/fig_gfm_tables.png)

![Fenced Code Containers: Shaded charcoal blocks with language chips and 1-click clipboard copy](images/fig_code_blocks.png)

### 8.1 Blockquotes, GFM Callout Cards & Text-Wrapping Image Floats

Standard CommonMark `> ...` blockquotes and all five GitHub-Flavored Markdown alerts (`> [!NOTE]`, `> [!TIP]`, `> [!IMPORTANT]`, `> [!WARNING]`, `> [!CAUTION]`) render with zero-font procedural vector icons and a splitter-free `ImDrawList` underlay -- allowing callout cards to contain fenced code blocks, GFM tables, and nested quotes freely:

![GFM Alert Callout Cards: All five callout variants with procedural vector icons and tinted underlays](images/fig_callout_cards.png)

For illustrated manuals and checklists, images float left or right with true mid-paragraph text reflow via either Markdown modifiers (`float=right` / `float=left`) or standard GitHub/HTML `<img src="..." align="right" width="380" alt="..."/>` tags (paired with `<br clear="all"/>` when clearing past a tall card early):

```markdown
<img src="images/afds_envelope.png" align="right" width="360" alt="Normal-law flight envelope"/>

Under **Normal Law**, redundant air-data inertial reference units continuously monitor load factor and airspeed...

<br clear="all"/>
```

![Text-Wrapping Image Floats & Figure Captions: Mid-paragraph reflow around a floated schematic with lightbox affordance](images/fig_markdown_floats_captions.png)

### 8.2 Declarative Semantic Style Tags & Macro Aliases

Rather than writing verbose C++ code or nesting raw push/pop color commands, developers can define custom semantic Markdown tags dynamically during plugin startup:

#### 1. Semantic Style Tags (`RegisterMarkdownStyleTag`)
Map custom tags to composite typography styles combining colors, weights, fonts, and background capsules:

```cpp
// Register declarative styles during plugin initialization:
ImGui::RegisterMarkdownStyleTag("cam", "green bold mono");
ImGui::RegisterMarkdownStyleTag("viewmode", "mono bg=#88888840");
ImGui::RegisterMarkdownStyleTag("alert", "bg=#ff4444 fg=#ffffff bold");
```

Use them seamlessly inside any Markdown text:
```cpp
ImGui::MD::Text("Set camera to <cam>Heading</cam> mode or switch to <viewmode>Circle view</viewmode>.");
```

#### 2. Macro Template Tag Aliases (`RegisterMarkdownTagAlias`)
Register reusable tag macros that expand into arbitrary Markdown syntax with `%s` placeholder substitution:

```cpp
// Register tag templates:
ImGui::RegisterMarkdownTagAlias("opt", "<pill #444444 fg=#ffffff>%s</pill>");
ImGui::RegisterMarkdownTagAlias("callsign", "**`%s`**");
ImGui::RegisterMarkdownTagAlias("hotkey", "<key>%s</key>");
```

When evaluated, `<opt>Circle view</opt>` expands into `<pill #444444 fg=#ffffff>Circle view</pill>`, complete with background capsule geometry and baseline alignment.

#### 3. Hex Alpha Transparency & Auto-Contrast
* **Alpha Channels:** Color specifications support 4-digit (`#RGBA`) and 8-digit (`#RRGGBBAA`) hex codes (e.g. `bg=#88888840` or `bg=#8884` for a 25% translucent charcoal pill).
* **Auto-Contrast:** In capsule tags (`<badge>`, `<pill>`), bare color tokens default to the background color (`bg_color`), and the text foreground color is automatically chosen based on perceived luminance (white text on dark capsules, dark text on bright capsules). Explicit `fg=` or `text=` overrides this auto-calculation when desired.
* **Font Role Integration:** Style tags automatically pull loaded fonts from the `ImFontRole` registry:
  * `mono` / `monospace` → Slot 5 (`Monospace`) with fallback to Slot 7 (`MonospaceMedium`)
  * `bold` → Slot 3 (`Bold`) with fallback to Slot 4 (`BoldLarge`)
  * `italic` → Slot 6 (`Italic`) with fallback to Slot 8 (`BoldItalic`)

#### 4. Single-Line vs. Multi-Line Wrapper Scoping
Size wrappers (`<tiny>`, `<small>`, `<regular>`/`<prop>`/`<sans>`, `<big>`, `<large>`, `<huge>`), color/style wrappers (`<color>`, `<col>`, `<style>`), and backdrop wrappers (`<bg>`, `<backdrop>`, `<highlight>`) automatically adapt between inline and block scope based on whether their content spans multiple lines:

* **Single-Line (no newline):** Renders inline within the current paragraph flow. `<bg>` / `<backdrop>` / `<highlight>` draw a tight rounded pill, auto-contrast dark or white ink when no foreground color is specified, and push the composited `ImGuiCol_WindowBg` so nested `<key>` caps automatically match light or dark backdrops.
* **Multi-Line (contains `\n`):** Trims at most one outer leading and trailing newline and dispatches recursively through full block Markdown (`MarkdownExt`) -- so GFM tables, headings, bullet lists, and multi-paragraph sections work directly inside `<huge>...</huge>`, `<color=cyan>...</color>`, or `<bg #FFF199 black>...</bg>`. Multi-line `<bg>` blocks render a nesting-safe rounded underlay card with matching `WindowBg` and table-color contrast isolation.
* **Dynamic Proportional Font Scaling on ImGui `v1.92+` (`v1.6.0`):** On ImGui `v1.92+`, size tags (`<tiny>` `0.72x`, `<small>` `0.85x`, `<regular>`/`<prop>`/`<sans>` `1.0x`, `<big>`/`<large>` `1.25x`, `<huge>` `1.50x`) apply a scoped proportional font multiplier across both Markdown and `StyledText` instead of overwriting font slots. That keeps every font family intact (`<huge><i>hello</i></huge>` renders crisp `1.5x` italics, `<small>**bold** *italic* `code`</small>` scales all three families cleanly, and `## Heading` inside `<huge>` renders at `1.5x` H2 -- visibly bold and larger than `1.5x` body text). On legacy ImGui (`< 1.92`, such as `v1.84.2`), ImGee preserves the baked `ImFontRole` fallback and clamps headings inside `<huge>`/`<large>` so headings never render smaller than body text.

```markdown
<bg #FFF199 black>
**Quick Reference**

| Gesture | Action |
| :--- | :--- |
| <key>Shift+:up-arrow:</key> | Step up |
</bg>
```

---

## 9. Foundation Extension: Semantic Typography & Font Roles (`imgui_font_roles.h` & `imgui_styled_text.h`)

Information-dense user interfaces require clear typographic hierarchy: primary readouts and section banners need crisp, legible headings; captions and secondary annotations need compact subtext; and identifiers, paths, and numeric columns require clean monospaced alignment.

ImGee provides two complementary typography systems:
1. **Semantic Font Roles (`ImGui::ImFontRole`):** A 9-slot canonical font registry (Slots 0..8, plus semantic `Heading1`..`Heading3` and `Tiny` roles) linking logical design roles to loaded rasterized fonts with automatic 4-tier fallbacks.
2. **Inline Styled Text Engine (`ImGui::StyledText`):** Lightweight XML-style tag parsing with baseline alignment, formatted variadic `printf` support, and zero Markdown document overhead.

### 9.1 The `ImGui::ImFontRole` Registry

```cpp
namespace ImGui {
    enum class ImFontRole {
        Regular = 0,        // Slot 0: Primary interface font (e.g. 14px)
        Title,              // Slot 1: Section headers, dialog titles (e.g. 16px)
        Small,              // Slot 2: Captions, annotations, secondary subtext (e.g. 12px)
        Bold,               // Slot 3: Strong emphasis, table headers (e.g. Bold 14px)
        BoldLarge,          // Slot 4: Hero banners, major readouts (e.g. Bold 16px)
        Monospace,          // Slot 5: Datarefs, callsigns, frequencies (e.g. Mono 14px)
        Italic,             // Slot 6: Citations, hints, metadata (e.g. Italic 14px)
        MonospaceMedium,    // Slot 7: Numeric avionics readouts, dials (e.g. Mono Medium 15px)
        BoldItalic,         // Slot 8: Strong soft emphasis (e.g. Bold-Italic 14px)
        Heading1,           // Markdown H1 banner title (falls back to BoldLarge -> Title)
        Heading2,           // Markdown H2 section header (falls back to Title -> Bold)
        Heading3,           // Markdown H3 subsection header (falls back to Bold)
        Tiny,               // Micro subtext, footnotes (falls back to Small)
        Count
    };
}
```

Fonts loaded into slots `0..8` of `ImGui::GetIO().Fonts` map automatically, or you can bind any `ImFont*` explicitly via `ImGui::SetFontRole(...)` and apply roles safely with RAII `ImGui::ScopedFontRole`:

```cpp
// Register explicitly during initialization:
ImGui::SetFontRole(ImGui::ImFontRole::MonospaceMedium, avionicsMonoFont);

// Push & pop safely via RAII guard during rendering:
{
    ImGui::ScopedFontRole guard(ImGui::ImFontRole::Title);
    ImGui::TextUnformatted("Flight Management System");
}
```

### 9.2 Inline Styled Text (`ImGui::StyledText`)
When you want rich typography without building a full CommonMark AST, `ImGui::StyledText` parses XML-style tags (`<b>`, `<i>`, `<mono>`, `<huge>`, `<small>`, `<color>`, `<badge>`, `<pill>`, `<icon .../>`, `<img .../>`) inline with continuous baseline alignment. Self-closing `<icon .../>` and `<img .../>` tags work identically with or without a space before `/>` (e.g. `<icon undo/>`, `<icon undo color=#ffaa00/>`, `<img name=logo/>`).

It supports full `printf`-style formatted variadic arguments out of the box with zero runtime boilerplate:

```cpp
// 1. Variadic formatted text:
ImGui::StyledText("ALT: <huge>%d</huge> <small>%s</small> | SPD: <mono>%.1f</mono> <small>KTS</small>",
                  altitude, altUnits, airspeed);

// 2. Dynamic status pills with computed values:
ImGui::StyledText("Status: <pill #2ecc71>%s</pill> | VOR: <mono>%s</mono>",
                  statusName, identStr);

// 3. Unformatted pointer pairs:
ImGui::StyledTextUnformatted(bufStart, bufEnd);
```

![Semantic Typography & Inline StyledText: Font role hierarchy, baseline-aligned badges and pills, keycaps, and vector icons](images/fig_typography_styled_text.png)

### 9.3 Standalone Markdown Document Viewer (`extensions/DocViewer/imgui_doc_viewer.h`)
When your desktop application, studio tool, or plugin includes a user manual, release notes, or interactive reference guide, `ImGui::DocumentViewer` provides a complete, zero-boilerplate viewer built on top of `BeginZoomedViewport` and `MarkdownExt`:

![Standalone Markdown DocumentViewer: Two-row 1.0x header chrome, section-jump pulldown with 1-click scroll reset, opacity and theme controls, and zoomed Markdown body](images/fig_doc_viewer.png)

* **Two-Row `1.0x` Header Chrome (`v1.7.0` Left-Aligned Zoom, `"Glass"` Toggle & `325ms` Debounce):** Row 1 places the repeating `[-]` / `[+]` zoom steppers, mouse-wheel `Zoom` slider (`50%..250%`), and 1-click A/B zoom reset/undo (`↺` / `↻`) on the **left** so resizing never shifts controls out from under the cursor, with the optional responsive title (`showTitle`, default `true`; set `false` when the host window title bar already displays it) centered/inline and action buttons right-aligned. Row 2 keeps the Table-of-Contents `SelectPulldown` with 1-click scroll-to-top / return-to-reading-spot (`↺` / `↻`), zero-shift `Opacity:` / `Saturation:` (`2%` per wheel notch) + `"Glass"` controls, and 5-preset `Theme:` picker (`Charcoal (Default)`, `Rusty (Bronze)`, `ImGui Dark`, `ImGui Classic`, `Paper Light`) crisp while zooming document prose independently. `DocumentViewerConfig::zoomCommitDelaySec` (default `0.325f` in `v1.7.0`) debounces rapid wheel and `[-]`/`[+]` ticks before firing `onZoomChanged`, while slider-drag release and 1-click Reset/Restore Zoom commit immediately (`0ms`).
* **15x Section-Chunk Virtualization, Cached Preprocessing & Scroll Anchoring (`v1.7.0`):** Large manuals (100-250 KB+) are preprocessed once into an LRU cache and partitioned into heading-aligned chunks so off-screen sections skip word-wrapping, GFM tables, and syntax-highlighted code blocks cleanly while preserving exact scroll height and live search match counts. Zooming or resizing the viewer latches the reader's exact TOC heading/chunk reading spot (eliminating cumulative drift across continuous zoom drags and debounced resize reflows), mirrored for generic scrollable panels via `ZoomableViewportState::preserve_scroll_on_zoom`.
* **Nested Parent-Zoom Composition (`v1.6.0`):** `BeginZoomedViewport(..., float parent_scale = 1.0f)` and `DocumentViewerConfig::parentZoom` (default `1.0f`) compose outer whole-window zoom cleanly across both the viewer's chrome (`parentZoom`) and document body (`parentZoom * viewport.zoom`) so an embedded `DocumentViewer` scales in lockstep with its host window.
* **Automatic Section Jump, Scroll Return, & `#heading-slug` Links:** Scans `#`, `##`, and `###` ATX headings (skipping fenced code blocks and blockquotes) into the Row 2 TOC pulldown, pairs it with a `ResetButton` (`showScrollResetButton = true`) that jumps cleanly to the top of the document and restores your exact previous `ScrollY` spot in one click, and intercepts internal `[Jump](#section-slug)` links to scroll directly to the matching section.
* **In-Document Live Search ("Find in Doc", `v1.2.0`):** A compact Row 2 search toggle (`showSearchButton = true`, plus `Ctrl+F` / `Cmd+F` when `enableSearchShortcut = true`) opens a collapsible `1.0x` Find bar with live match counter (`3 / 12`), circular Prev/Next steppers (`▲` / `▼`) supporting `Enter` / `Shift+Enter` and Natural List Order mouse-wheel stepping, a case-sensitivity toggle (`Aa`), and theme-adaptive highlights drawn cleanly behind text glyphs across headings, prose, GFM tables, fenced code blocks, and inline `<color>` / `<badge>` / `<pill>` / `StyledText` runs.
* **Optional Host Window Hooks:** Exposes clean boolean flags and function-pointer callbacks in `DocumentViewerConfig` (`showFitButton`, `showCursorToggle`, `showPopOutButton`, `showVrButton`, `showCloseButton`, `showReloadButton`, `externalPdfPath`) with zero platform SDK dependencies.

```cpp
static ImGui::DocumentViewerState s_ManualState;

ImGui::DocumentViewerConfig docCfg;
docCfg.title                = "User Manual & Reference";
docCfg.baseDir              = "assets/docs";
docCfg.externalPdfPath      = "assets/docs/User_Manual.pdf";
docCfg.showCloseButton      = true;
docCfg.showSearchButton     = true; // Default: shows Row 2 [Find] toggle
docCfg.enableSearchShortcut = true; // Opt-in (default false for X-Plane safety): Ctrl+F / Cmd+F opens & focuses Find bar

if (!ImGui::DocumentViewer("##UserManual", manualMarkdown, s_ManualState, &docCfg)) {
    s_ShowManualWindow = false; // Closed via Row 1 [X] or optional footer Close button
}
```

#### Programmatic Live Search Control (`v1.2.0`)
If your host window provides its own menu item, toolbar button, or external search trigger, you can drive the viewer's Find bar directly through `DocumentViewerState`:

```cpp
// Open the inline Find bar and focus/select the query input:
if (ImGui::MenuItem("Find in Manual...", "Ctrl+F")) {
    ImGui::OpenDocumentSearch(s_ManualState);
}

// Step programmatically to the next (+1) or previous (-1) match with circular wrap:
if (s_ManualState.search_open && s_ManualState.search_match_count > 0) {
    ImGui::StepDocumentSearchMatch(s_ManualState, +1);
}

// Close the Find bar & clear highlights (preserves search_query for quick reopen):
if (hostRequestedCloseSearch) {
    ImGui::CloseDocumentSearch(s_ManualState);
}
```

* **`DocumentViewerConfig` flags:** `showSearchButton` (default `true`) controls the Row 2 magnifying-glass toggle; `enableSearchShortcut` (default `false` in `v1.5.6` for X-Plane plugin safety; opt-in `true` for standalone desktop apps) enables `Ctrl+F` / `Cmd+F` when the viewer window is focused.
* **`DocumentViewerState` fields:** `search_open`, `search_query[128]`, `search_case_sensitive`, `search_match_count`, and `search_active_index` let host code inspect or pre-populate queries cleanly before calling `OpenDocumentSearch(state)`.

---

### 9.4 Unified Pure-ImGui Window Chrome (`extensions/WindowChrome/imgui_window_chrome.h`, `v1.7.0`)
`ImGui::DrawWindowChromeBar()` provides a standalone, pure-ImGui Layer-2 window header and appearance toolbar using a plain-POD **Data-In / Actions-Out** contract (`WindowChromeConfig`, `WindowChromeHost`, `WindowChromeState` -> `WindowChromeActions`) with zero OS or simulator-SDK dependencies:

![Unified WindowChrome: Full Level-1 Panel chrome with centered Row-1 title, left-pinned Zoom & Fit, right-justified Theme, Glass, Opacity, and Dynamic Cursor toggle](images/fig_chrome_panel.png)

* **Level-1 Panel (`WindowChromeTier::Panel`):** Renders Row 1 (`[X]`, centered monospace title via `center_title = true` over a subtle luminance-aware drag track enabled by `show_drag_bar = true` in-sim, right-aligned `[Pop-Out]`/`[Pop-In]` hidden in VR) and a fixed-`1.0x` Row 2 with **Left-Pinned Zoom + `[Fit]`** and **Right-Justified Theme / Glass / Opacity-Saturation / Cursor** controls. `CalcChromeMinWidth(cfg, &host, extra_left_w)` and `CalcChromeOuterMinWidth(...)` compute exact `1.0x` floor widths dynamically from live style metrics.
* **Level-2 Widget & Binary `AdaptiveCollapse` (`WindowChromeTier::Widget`):** Compact Row 1 with a `[⚙]` Configurator popover (100% opaque `PopupBg`, inner-rect clamped with auto-scroll, automatic left-shift on `< 300px` narrow widgets so `[Fit]` stays reachable, `"Tint"` compact label, auto-close on drag/focus-loss/`Esc`). Under `AdaptiveCollapse`, panels toggle smoothly between Full Row 2 and `[⚙]` using `16px` deadband hysteresis.
* **Split Glass Opacity vs. Opaque Saturation & `325ms` Zoom Debounce:** Maintains separate `glass_opacity` (`0.95f`) and `opaque_saturation` (`1.00f`) values with independent Reset-with-Undo memory; `DrawWindowChromeBackdrop()` paints a luminance-polarized neutral base and composites `ImGuiCol_WindowBg` over it at `alpha = opaque_saturation` so opaque and popped-out windows tint accurately. Wheel/stepper zoom debounces at `0.325s` when `host.debounce_zoom_resize` is enabled, while slider-drag release and 1-click Reset Zoom commit immediately (`0ms`).

![Level-2 WindowChrome Widget Configurator Popover: Compact Row-1 with opaque inner-clamped popover for narrow panels](images/fig_chrome_widget_open.png)

---

### 9.5 Passive HUD Overlay Canvas (`extensions/Overlay/imgui_overlay_canvas.h`, `v1.7.0`)
`ImGui::OverlayCanvas` provides a per-instance, zero-singleton Layer-2 screen-grid overlay renderer for callout bubbles, anti-aliased HUD labels, and anchored glass pill badges rendered directly onto `ImGui::GetWindowDrawList()` with zero ImGui widget, focus, hover, or input capture:

![Passive HUD OverlayCanvas: Stacked speech-bubble callouts, styled inline spans, anchored glass pill badges, and drop-shadow HUD text](images/fig_overlay_canvas.png)

* **Three Passive Primitives:** `OverlayBubbleItem` (`Compact` / `Standard` / `Large` tiers with seamless rounded-card + bottom-left speech-bubble pointer notch contour, dark/light theme polarity, optional `accent_color`, and opt-in pure-DrawList `use_styled_text`), `OverlayTextItem` (drop shadow or glass pill backdrop), and `OverlayBadgeItem` (normalized `anchor_x`/`anchor_y` and optional status dot).
* **Double-Buffered Immediate + Retained/TTL APIs:** `BeginImmediateFrame()` / `AddBubble()` / `AddText()` / `AddBadge()` / `CommitImmediateFrame()` / `ClearImmediate()` swap staging into committed cleanly with zero 1-frame flicker across async callbacks; `PostBubble()` / `PostText()` / `PostBadge()` / `RemoveRetained()` / `PruneExpired()` manage ID-keyed persistent or wall-clock TTL items. `IsEmpty()` lets host overlay windows skip draw calls completely (0 vertices when idle).
* **Off-Frame-Safe Measurement & Dynamic Top Clamp Margin:** `ImGui::MeasureOverlayBubble(item, max_canvas_w)` measures directly via `ImFont::CalcTextSizeA()` (safe when `CurrentWindow == nullptr`, with an analytic fallback when `GImGui == nullptr`) using the exact same layout computation as `Render()` so vertically stacked `BottomLeft` callouts never overlap. `SetTopClampMargin(float margin_px)` / `GetTopClampMargin()` (default `6.0f`; `<= 0` resets) clears auto-hide top menu bars without altering overlay boxel scaling.

---

## 10. Immediate-Mode UI Widgets & Themes Showcase

Standard ImGui controls are built primarily for developer overlays and debug menus. ImGee extends ImGui with a complete suite of tactile, ergonomic immediate-mode widgets designed for responsive desktop, studio, and simulation workflows.

### 10.1 Procedural Vector Icon Engine & Glyphs (`imgui_icons.h`)

<img src="images/fig_vector_icons.png" align="right" width="385" alt="Procedural Vector Icons, IconButton, and ButtonIcon"/>

Standard ImGui plugins often suffer from missing glyphs when attempting to display symbols like reset arrows (`↺`), keyboard arrows (`↑`, `↓`, `←`, `→`), sort carets (`▲`, `▼`), checkmarks (`✓`), gears (`⚙`), or airplanes (`✈`).

ImGee includes a **zero-texture, zero-font procedural vector engine** (`imgui_icons.h`) with **28 built-in icons** (including an upgraded 8-tooth `"gear"` with crisp concentric ring geometry and tight `[0.074f, 0.926f]` bounds in `v1.6.0`) that submits antialiased geometric primitives (lines, arcs, bezier curves, and triangles) directly to ImGui's active `ImDrawList` whenever a custom texture or icon-font glyph is not registered -- including automatic Unicode rescue in Markdown, `StyledText`, and `ImGui::Key("↑")` / `<key>↑</key>` (aliases `ImGui::Kbd` / `<kbd>`).

<br clear="all"/>

#### Vector Push-Buttons: `IconButton` & `ButtonIcon`
Turnkey button helpers render procedural vector icons with `Hand` cursor feedback and optional `TimedTooltip`s:

```cpp
// 1. Square Icon-Only Button with native hand cursor and tooltip
if (ImGui::IconButton("##ResetHdg", "undo", ImVec2(0, 0), "Reset Heading to 360°")) {
    s_Heading = 360.0f;
}

// 2. Icon + Text Button (Icon on Left or Right)
if (ImGui::ButtonIcon("Settings", "gear")) {
    OpenSettingsDialog();
}
if (ImGui::ButtonIcon("Next Waypoint", "caret-right", ImVec2(160, 0), /*icon_on_right=*/true)) {
    AdvanceWaypoint();
}
```

---

### 10.2 Rotary Knobs & Dimmer Dials (`imgui_knobs.h`)
Horizontal sliders take up wide column footprints when laying out audio mixers, lighting dimmers, hardware control strips, or instrument panels. `ImGui::Knob` implements a compact rotary potentiometer:

```
          . - ~ ~ - .
      . '    .---.    ' .
    /       /     \       \
   :       |   *   |       :   <- 270° "Omega" Arc
    \       \     /       /       with Open Deadband at 6 o'clock
      . '    '---'    ' .
          ' -  *  - '
             OFF
```

#### Features:
1. **270-Degree "Omega" Arc:** An open deadband at 6 o'clock immediately communicates an interactive dial.
2. **Tactile Two-Step Detente Switch:** Counter-clockwise rotation dims smoothly down to minimum operating value (e.g., 5%). A deliberate extra mouse-wheel click or drag snaps across the detente gap into the powered-down `"OFF"` state. Rotating clockwise from `"OFF"` snaps instantly back to minimum active power. Pass `ImGuiKnobFlags_NoDetent` (or `ImGuiKnobFlags_NoDetente`) to disable the OFF detent and clamp smoothly at minimum (`v1.7.2`).
3. **Scroll-Wheel & Drag Modifiers:** Hover and roll the wheel (`Shift` or macOS `Opt` (`io.KeyShift || io.KeyAlt`) for `0.25x` fine, `Ctrl` / `Cmd` (`io.KeyCtrl || io.KeySuper`) for `4.0x` coarse) or drag (`Shift` / `Opt` for `0.1x` fine, `Ctrl` / `Cmd` for `2.0x` coarse).
4. **Label Hover, Click-to-Toggle Tooltips & Stacked Layout Stability (`v1.5.5`, `v1.6.0`):** Hovering a knob's label text switches to `ImGuiMouseCursor_Hand` (while the dial shows `ResizeEW`), with `+-3px` vertical hit-test forgiveness (clamped cleanly above the circular dial in stacked mode) so slight click tremor never grabs the dial. Clicking the label cleanly toggles any trailing `TimedTooltip` ON/OFF without dragging or resetting the dial. Stacked knobs (`ImGuiKnobFlags_ValueBelow`) honor `PushItemWidth` / `SetNextItemWidth` (including `-1` in tables) and reserve stable worst-case value width so dials never shift horizontally as formatted readouts grow from `9%` to `100%`. Double-clicking the dial locks out drag creep until button release, and dial drags enforce a `3px` movement deadzone before scrubbing.

```cpp
static float s_PanelLight = 0.75f;

// 1. Standard Knob with perimeter ticks and value readout below:
ImGui::Knob("Panel Light", &s_PanelLight, 0.0f, 1.0f, "%.2f",
            0.0f /* auto radius */, 0.01f /* wheel step */,
            ImGuiKnobFlags_ShowTicks | ImGuiKnobFlags_ValueBelow);

// 2. Composite Knob with 1-Click Reset Chaser (default comes right after &value):
static const float s_DefaultGain = 0.80f;
ImGui::KnobWithReset("Monitor Gain", &s_PanelLight, s_DefaultGain,
                     0.0f, 1.0f, "%.0f%%");
```

![Rotary Knobs & Dimmer Dials: 270-degree potentiometers with tick marks, OFF detente, and 1-click reset](images/fig_rotary_knobs.png)

---

### 10.3 Mouse-Wheel Sliders & Reset Chasers (`imgui_mouse_wheel_controls.h`)

Users often hesitate to experiment with calibrated parameters -- whether tuning display gamma, shader curves, audio trim, or simulation physics -- for fear of losing their working baseline.

ImGee solves this with **Inline 1-Click Restore-to-Default Chasers** (with automatic 1-click Undo/Redo A/B comparison) and matching precision mouse-wheel modifiers (`Shift` or macOS `Opt` (`io.KeyShift || io.KeyAlt`) for `0.25x` fine steps, `Ctrl` / `Cmd` (`io.KeyCtrl || io.KeySuper`) for `4.0x` coarse steps across all mouse-wheel sliders and drags):

* **Proportional Float Auto-Step (`v1.6.0`):** Float sliders (`MouseWheelSlider`, `PercentSlider`, `SliderWithReset`, `PercentSliderWithReset`, `AdjustItemOnMouseWheel`) default `wheel_step` to `0.0f`, which automatically derives **`2%` of `[v_min, v_max]`** per notch (matching `ImGui::Knob`, with a `0.01f` fallback for degenerate ranges). Pass any positive `wheel_step` to specify an exact fixed increment.
* **Click-to-Toggle Tooltips on Passive Labels & Wheel-Chasers (`v1.6.0`):** Hovering the passive right-hand label of `MouseWheelSlider`, `PercentSlider`, `MouseWheelDrag`, `MouseWheelCombo`, `SliderWithReset`, `PercentSliderWithReset`, `DragWithReset`, or `ComboWithReset` displays `ImGuiMouseCursor_Hand`, and clicking the label toggles any trailing `TimedTooltip` ON/OFF without disturbing the track, dropdown, or `[↺]` button. Passive wheel-chaser buttons paired with `AdjustItemOnMouseWheel` also toggle trailing tooltips on click, matching `CycleItemOnMouseWheel`.
* **Unbounded Drags & Proportional Compact Checkboxes (`v1.7.1` / `v1.7.2`):** `MouseWheelDrag` and `DragWithReset` preserve ImGui's unbounded drag semantics (`v_min == v_max == 0`) during mouse-wheel ticks and Reset -> Restore clicks (honoring `ImGuiSliderFlags_ClampZeroRange` on ImGui `>= v1.91.9`). `MouseWheelCheckbox` (alongside `CheckboxLink`) renders a proportional compact checkbox square controlled by `ImGui::SetDefaultCheckboxScale(float)` / `GetDefaultCheckboxScale()` (default `0.85f`, pass `1.0f` for stock ImGui sizing).
* **Universal Wheel-Gesture Ownership Lock & Optional Discrete Picker Ratchet (`v1.6.0`):** Every wheel-consuming ImGee widget participates in a per-`ImGuiContext` scroll-gesture lock (`0.45s` cooldown via `SetWheelGestureLockCooldown` / `ClearWheelGestureLock`) so drifting off one control onto another mid-scroll never hijacks the neighbor. For discrete pickers (`MouseWheelCombo`, `SelectPulldown`, `CycleItemOnMouseWheel`, `BeginStripMenu`), hosts can optionally configure or wire `SetDiscreteWheelMinInterval(float)` / `SetDiscreteWheelMinIntervalCallback(float (*)())` (guarded by `IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED`, default `0.0s` on 2D desktop) to pace same-direction repeat ticks while keeping first flicks and opposite-direction reversals instantaneous (`0ms`).

```cpp
static float s_Gamma = 2.2f;
static const float s_DefaultGamma = 2.2f;

// Renders slider with natural mouse-wheel stepping and an abutting Reset/Undo button.
// Clicking resets to s_DefaultGamma; clicking again swaps back to your previous value!
ImGui::SliderWithReset("Display Gamma", &s_Gamma, s_DefaultGamma, 1.0f, 3.0f, "%.2f");
```

![Sliders with Reset & Wheel Stepping: Mouse-wheel sliders and combos with 1-click A/B undo chasers](images/fig_sliders_reset.png)

---

### 10.4 Badges, Pills & Status Capsules (`imgui_badges.h`)

<img src="images/fig_pills_and_badges.png" align="left" width="380" alt="Status Badges, Pills, PillNamed, and 3D Kbd keycaps"/>

Dense dashboards, inspector panels, and status bars need clear, glanceable capsules for modes, warnings, and keyboard shortcuts without running a full Markdown parser:

* **Auto-Contrasting Capsules (`Badge` / `Pill`):** Computes ITU-R BT.601 luminance of the background color and chooses crisp dark or white text automatically while centering glyphs on the TrueType baseline.
* **Unified Mixed Runs & Keycaps (`PillNamed` / `Key`):** All three capsule families (`Badge`/`Tag`, `Pill`, and `Key`/`Kbd`/`KeyCap`) share one ordered inline tokenizer supporting mixed text and procedural vector icons (`:arrow-up:`, `<icon plane />`, rescued UTF-8 arrows `↑`/`↓`/`←`/`→`) with tight optical advance when mixed and uniform width when icon-only, plus full custom color and semantic variant overloads on `ImGui::Key` / `ImGui::Kbd` with automatic 3D bevel derivation.

<br clear="all"/>

```cpp
ImGui::Pill("ONLINE", ImVec4(0.1f, 0.8f, 0.3f, 1.0f));
ImGui::SameLine();
ImGui::PillNamed("check", "SYNCED", ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
ImGui::SameLine();
ImGui::Key("Shift+:up-arrow:"); // mixed text + tight-advance vector icon
ImGui::SameLine();
ImGui::Key("Space", ImVec4(0.96f, 0.97f, 0.99f, 1.0f)); // custom light keycap (auto dark ink + 3D bevel)
ImGui::SameLine();
ImGui::Key("Abort", ImGui::ImGuiBadgeVariant_Danger);   // semantic variant keycap
```

#### Inline Capsule Syntax & Attribute Parity (Markdown & `StyledText`)

`<badge>` / `<tag>`, `<pill>`, and `<key>` / `<kbd>` / `<kdb>` / `<keycap>` share one unified attribute grammar across both Markdown and `StyledText` (case-insensitive keys, quoted or unquoted values, any order):

| Feature | Supported Forms | Example |
| :--- | :--- | :--- |
| **Background color** | `bg=`, `bgcol=`, `bgcolor=`, `background=`, `fill=`, `=<val>`, or 1st bare token | `<key bg=white>Space</key>`, `<key=white>Space</key>` |
| **Foreground / text color** | `fg=`, `fgcol=`, `fgcolor=`, `text=`, `textcol=`, `textcolor=`, or 2nd bare token | `<key text=black bgcol=white>Esc</key>`, `<key white black>Esc</key>` |
| **Foreground-only override** | Set `fg=`/`text=` without `bg=` to keep default theme-adaptive keycap/capsule body | `<key fg=gold>Enter</key>` |
| **Shorthand color** | `color=`, `col=` (sets `bg` if unset, else `fg`) | `<badge color=info>ATIS B</badge>` |
| **Semantic palette** | `primary`, `success`/`ok`, `warning`/`warn`, `danger`/`error`/`critical`, `info`, `default`/`neutral` | `<key=danger>Abort</key>`, `<pill=success>SYNCED</pill>` |
| **Named & hex colors** | Named UI colors (`white`, `black`, `gold`, `cyan`, ...) and `#RGB`/`#RGBA`/`#RRGGBB`/`#RRGGBBAA` | `<pill bg=#1e3a5f fg=gold>NAV</pill>` |
| **Typography modifiers** | `bold`/`b`, `italic`/`i`, `bolditalic`/`bi`, `mono`/`code`/`m` (`font=`/`style=` forms) | `<badge=info bold>VNAV</badge>` |
| **Inline & attribute icons** | Ordered `:shortcode:`, UTF-8 glyphs (`↑`, `↓`, `←`, `→`), `<icon name />`, or `icon=`/`img=`/`image=` (incl. self-closing `<key icon=arrow-up />`) | `<key>Shift+:up-arrow:</key>`, `<pill>:left-arrow: / :right-arrow:</pill>` |

---

### 10.5 Tactile Animated Toggle Switches (`imgui_toggle_buttons.h`)

<img src="images/fig_toggle_switches.png" align="right" width="375" alt="Animated ToggleButton and segmented ToggleButtons"/>

Replaces plain form checkboxes with smooth, `io.DeltaTime`-animated pill switches (`ToggleButton`) and joined two-way mode selectors (`ToggleButtons`):

* **Unified Single-Rect Hitbox, Clamped Wheel & Per-State Tooltips (`v1.6.0`):** `ImGui::ToggleButton` uses a single seamless bounding box spanning the pill track, inner spacing gap, and text label -- eliminating dead gaps on hover or click (clicking anywhere on the pill or label toggles `bool* v`, matching stock `ImGui::Checkbox`). Spinning the mouse wheel over the switch track toggles state cleanly without wrapping (with wheel-gesture ownership locking), while hovering the label lets scrollable parent panels scroll undisturbed. Optional `(off_tooltip, on_tooltip)` strings attach state-aware `TimedTooltip`s directly.

<br clear="all"/>

```cpp
static bool s_LivePreview = true;
if (ImGui::ToggleButton("Live Preview", &s_LivePreview,
                        "Preview is **OFF**.", "Preview is **ON**.")) {
    RefreshViewport();
}
```

---

### 10.6 Procedural Activity Spinners & Countdown Dials (`imgui_spinners.h`)

<img src="images/fig_spinners_and_dials.png" align="right" width="385" alt="Activity Spinners, ProgressDial, and CountdownTimer dials"/>

Antialiased `ImDrawList` activity spinners, progress rings, and 12-o'clock radial countdown timers with zero texture assets and built-in click-to-toggle `TimedTooltip` support:

* **Ambient Font Scaling:** Passing `radius = 0.0f` scales stroke thickness and diameter automatically with `ImGui::GetFontSize()`.

<br clear="all"/>

```cpp
ImGui::Spinner("Syncing datalink...");
ImGui::RadialTimer("Approach Leg", s_LegFraction, 14.0f, 3.0f, IM_COL32(234, 179, 8, 255));
```

---

### 10.7 Directional Popups, SelectPulldown & Hover-Latching Menu Strips (`imgui_popup_menus.h`)

Provides precision item-anchored popup placement, upward blossoming for bottom-docked status bars, hover-latching horizontal menu strips (`v1.3.0`), and compact 1-line option selectors with Lens UI mouse-wheel interaction:

![Anchored Pulldowns and Hover-Latching Menu Strips: SelectPulldown scroll pass-through and wheel stepping alongside BeginMenuStrip upward-anchored triggers](images/fig_popup_menus.png)

* **Hover-Latching Menu Strips (`BeginMenuStrip` / `BeginStripMenu` / `EndStripMenu` / `EndMenuStrip`, `v1.3.0` / `v1.7.2`)**:
  Builds horizontal toolbar or bottom status-bar menu strips using pure ImGui `Begin`/`End` scoping with **zero C++ callbacks** -- making the exact same API trivial to bind 1:1 into Lua (`LuiGee`) and Python ([`imgee`](https://pypi.org/project/imgee/) / XPPython3).
  - **Config & Defaults (`MenuStripConfig`):** `anchor = ImGuiPopupAnchor_Auto` (or `AboveItem` for bottom status bars / `BelowItem` for top toolbars), `align = ImGuiPopupAlign_Auto`, `autoSameLine = true`, `itemSpacingX = -1.0f` (uses `style.ItemSpacing.x`), `showCaret = true` (honoring `SetDefaultPulldownCaret()` custom strings with procedural triangle fallback), `flipCaretOnOpen = true`, `matchTriggerWidth = true`, `dynamicCursors = true`, `popupFlags = 0`, `anchorGapY = FLT_MAX` (auto-flush), `opaquePopup = true`, and `clampToViewport = true`.
  - **Per-Trigger Overrides (`-1` Inherit Sentinels):** `BeginStripMenu(label, tooltip_md, enabled, width, anchor_override, align_override)` defaults both overrides to `-1`, which inherits `MenuStripConfig::anchor` / `align`. Pass an explicit `ImGuiPopupAnchor` or `ImGuiPopupAlign` enum value on an individual trigger when one edge menu needs different alignment (for example, right-aligning the last menu in a narrow bar).
  - **Open-Popup Mousewheel Navigation & Rich Popovers (`v1.5.6` / `v1.7.2`):** Spinning the mouse wheel inside an open `BeginStripMenu` popup containing `MenuItemLink` rows steps highlights in Natural List Order (clamped, never auto-firing on scroll), latches row `TimedTooltip`s with `> 6px` deliberate-motion hysteresis, and activates the focused item on `Enter` (or normal left-click). Rich widget popovers containing zero `MenuItemLink` items (e.g. tables, checkboxes, scrollable `BeginChild` panes) leave `io.MouseWheel` and cursor untouched so inner controls scroll normally.
  - **Automatic State & Queries:** Pass `state = nullptr` (the default) for automatic internal per-`(ImGuiContext*, ImGuiID)` storage with recycled-context frame guards, or pass a caller-owned `MenuStripState*` to inspect `is_latched` / `active_menu_index` directly. Query strip state from anywhere in the same window with `ImGui::IsMenuStripOpen(str_id)` and `ImGui::GetMenuStripLastPopupSize(str_id)` (useful for headroom checks or disabling conflicting background gestures while a strip menu is open).
  - **Interaction Guarantees:** Clicking any trigger opens its anchored popup and latches the strip; gliding over any sibling trigger switches popups on the exact same frame with zero extra clicks and zero dual-popup overlap. Clicking the active trigger again toggles it closed; clicking outside or pressing `Esc` unlatches automatically; and closed-trigger `TimedTooltip`s are suppressed while any menu is open (staying strictly silent when `TimedTooltip` is disabled).
* **Item-Anchored Popups (`OpenPopupAtItem` & `BeginAnchoredPopup`, `v1.7.2`)**:
  Positions dropdowns flush against the preceding item's bounding box (`GetItemRectMin`/`Max`) using auto-flush border-overlap anchoring (`SetDefaultPopupAnchorGap(FLT_MAX)` / optional `anchor_gap_y`), supports `BelowItem` and upward `AboveItem` with font-scale invariance, `(ImGuiContext*, ImGuiID)` isolation, and muscle-memory toggle protection. By default (`opaque_popup = true`, `clamp_to_viewport = true`), popups composite 100% opaque `PopupBg` over translucent Glass windows, slide horizontally to stay within `DisplaySize.x` (`SlideToFit`), and automatically flip (`BelowItem <-> AboveItem`) or clamp vertical height with ImGui auto-scrolling (preserving caller `SetNextWindowSizeConstraints()` such as `matchTriggerWidth`) so tall menus never clip off the bottom of a short window.
* **1-Line Option Selector (`SelectPulldown` / `SelectPulldownMD`)**:
  - **Scroll Pass-Through When Closed**: Ignores mouse-wheel events while closed so parent scrollable windows never accidentally change settings during scroll navigation.
  - **"Lens UI" Selection-Latched Tooltips**: When spinning the mouse wheel inside an open pulldown menu, per-item tooltips dynamically latch onto the newly selected item (`*current_item`) instead of remaining frozen over whichever row the stationary cursor rests on. Deliberate mouse movement (`> 6 px`) cleanly breaks the latch and reverts to standard spatial hover.
  - **Predictable Wheel Stepping & Circular Wrapping**: Supports optional `bool wrap = false` and `bool natural_list_order = true` parameters. When `wrap = true`, spinning past boundaries wraps smoothly; `natural_list_order = true` increments down the list on downward wheel rotation (`clicks < 0.0f`).
  - **Dynamic Cursor Cues & Caret Clipping**: Shows `ImGuiMouseCursor_Hand` when closed, switches to `ImGuiMouseCursor_ResizeNS` across both the open list and opener button while stepping, and clips long preview labels cleanly before the right-docked vector caret.

```cpp
// 1. 1-line option selector with Lens UI tooltips and circular wheel wrapping:
static int s_SelectedCam = 1;
const char* const kCamModes[] = { "Circle", "Spot", "Tower", "Cockpit" };
const char* const kCamTips[]  = { "**Circle**\nFollow aircraft", "**Spot**\nFixed distance chase", "**Tower**\nAirport tower view", "**Cockpit**\nPilot 3D cockpit" };
if (ImGui::SelectPulldownMD("##CameraMode", &s_SelectedCam, kCamModes, 4, kCamTips, 150.0f, ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left, true /* wrap */)) {
    UpdateCamera(s_SelectedCam);
}

// 2. Hover-latching bottom status-bar menu strip (pure Begin/End, zero callbacks):
ImGui::MenuStripConfig stripCfg;
stripCfg.anchor = ImGuiPopupAnchor_AboveItem; // Blossom upward from bottom bar
stripCfg.align  = ImGuiPopupAlign_Left;

if (ImGui::BeginMenuStrip("##StatusBarStrip", &stripCfg)) {
    if (ImGui::BeginStripMenu("View", "Camera **view modes** and zoom controls.")) {
        if (ImGui::MenuItem("Cockpit 3D")) SetView(0);
        if (ImGui::MenuItem("External Circle")) SetView(1);
        ImGui::EndStripMenu();
    }
    if (ImGui::BeginStripMenu("Track", "Target tracking options.")) {
        if (ImGui::MenuItem("User Aircraft")) SetTarget(0);
        if (ImGui::MenuItem("Nearest AI"))    SetTarget(1);
        ImGui::EndStripMenu();
    }
    // Right-align only the final trigger while inheriting anchor (-1):
    if (ImGui::BeginStripMenu("Presets", "Saved presets.", true, 0.0f,
                              /*anchor_override=*/-1, ImGuiPopupAlign_Right)) {
        if (ImGui::MenuItem("Quick-View 1")) LoadPreset(1);
        ImGui::EndStripMenu();
    }
    ImGui::EndMenuStrip();
}

// Optional headroom / active-menu queries (using the same strip str_id):
if (ImGui::IsMenuStripOpen("##StatusBarStrip")) {
    ImVec2 popupSz = ImGui::GetMenuStripLastPopupSize("##StatusBarStrip");
    (void)popupSz; // Use for layout headroom or suppressing background hover
}
```

---

### 10.8 Clickable Links, Cursor Affordances & Copy Buttons (`imgui_clickable_links.h` & `imgui_copy_button.h`)

<img src="images/fig_clickable_links.png" align="right" width="380" alt="ButtonLink, TextLink, CheckboxLink, and RadioButtonLink with Hand cursor"/>

Stock ImGui leaves interactive buttons, checkboxes, and clickable labels on an inert `Arrow` cursor. `imgui_clickable_links.h` supplies drop-in `*Link` wrappers (`ButtonLink`, `TextLink`, `CheckboxLink`, `RadioButtonLink`, `MenuItemLink`) that set `ImGuiMouseCursor_Hand` automatically and return `LinkClickResult` -- executing actions when tested inside `if (...)`, or toggling a trailing `TimedTooltip` ON/OFF when called as a standalone info link. As of `v1.7.2`, `CheckboxLink` (and `MouseWheelCheckbox`) uses proportional compact checkbox sizing via `ImGui::SetDefaultCheckboxScale(float)` (default `0.85f`, pass `1.0f` for stock ImGui sizing).

<br clear="all"/>

<img src="images/fig_copy_button.png" align="left" width="380" alt="CopyButton and CopyLastItemButton with transient Copied! state"/>

Alongside them, `imgui_copy_button.h` provides anti-twitch clipboard buttons (`CopyButton` for explicit buffers and `CopyLastItemButton` as an automatic chaser behind `InputText`) with procedural vector icons, `1.5s` transient `"Copied!"` confirmation, and an optional `tooltip` parameter (`nullptr` = override-friendly default, `""` = silent, or a custom Markdown tooltip string).

<br clear="all"/>

```cpp
if (ImGui::ButtonLink("Save Route")) SaveRoute();
ImGui::TextLinkUnformatted("(i) Scroll-wheel tip");
ImGui::TimedTooltip::TextMD("Click any `(i)` label to toggle its help card immediately.");

ImGui::InputText("ICAO Route", s_RouteBuf, sizeof(s_RouteBuf));
ImGui::SameLine();
ImGui::CopyLastItemButton("##copy_icao_route");
```

---

### 10.9 Non-Blocking File Dialogs & Toolbar Pickers (`imgui_file_dialog.h`)

Native OS file dialogs block the main render thread, stall full-screen Vulkan/Metal/DX12 swapchains, and are invisible inside VR headsets. ImGee provides pure C++11, non-blocking, in-viewport file browsers using native POSIX (`opendir`/`readdir`) and Win32 (`FindFirstFileW`) APIs with zero shell/console spawning:

```cpp
// 1. Compact inline toolbar file switcher:
static std::string s_ActivePreset = "Default_Docking.json";
if (ImGui::FilePickerCombo("Preset", &s_ActivePreset, "Workspace_Presets", ".json;.ini")) {
    LoadPreset(s_ActivePreset);
}

// 2. Full in-window Open / Save modals (optional confirm_label + '/' Go-to-Path, v1.7.0):
static bool s_ShowOpen = false;
static std::string s_ChosenPath;
if (ImGui::ButtonLink("Load Workspace Preset...")) s_ShowOpen = true;
if (ImGui::OpenFileDialog("Load Workspace Preset", &s_ShowOpen, &s_ChosenPath, "Workspace_Presets", ".json;.ini", "Load")) {
    LoadPreset(s_ChosenPath);
}
```

* **Custom `confirm_label` & Root Sandboxing (`v1.7.0` / `v1.7.2`):** All four overloads of `OpenFileDialog` and `SaveFileDialog` (`std::string*` and `char*`) accept a trailing optional `confirm_label` (default `"Open"` / `"Save"`, falling back safely on `nullptr`/empty) with dynamic primary-button width sizing, plus an optional `bool restrict_to_starting_dir = false` flag that clamps `Up`, `..` traversal, and `/` Go-to-Path strictly inside `starting_dir`.
* **Direct `/` & Clickable Left-Elided `Path:` Bar + Strict Validation (`v1.7.0` / `v1.7.2`):** Navigation uses a single clean `"Up"` button (duplicate `"< Back"` removed), and long paths are pixel-measured and left-elided (`.../FlyWithLua/Scripts (disabled)`) so the leaf folder always stays visible while hovering shows the full path in a `TimedTooltip`. Pressing `/` (when not typing in a text field) or clicking the `Path:` bar opens an inline Go-to-Path input pre-filled with `current_dir` (auto-selected) supporting `~`, relative `.`/`..`, mixed Windows slashes and drive roots (`G:/`), inline error feedback, and two-stage `Escape` (first press exits Go-to-Path only; second press closes the dialog). Typed filenames are strictly validated against `.`/`..`, path separators, illegal characters, and nonexistent files in `OpenFileDialog` with clear inline error messages.

![Non-Blocking File Picker & Modal Browser](images/fig_file_dialog.png)

---

### 10.10 Curated Color Themes (`themes/imgui_styles.h`)

Stock `ImGui::StyleColorsDark()` uses a harsh 2015 electric-blue developer palette. ImGee includes refined, balanced palettes engineered for legible typography and comfortable long sessions:

```cpp
ImGui::ApplyDefaultTheme();     // Applies Charcoal Slate (canonical ImGee default)
ImGui::StyleColorsCharcoal();   // Understated studio graphite & cool platinum accents
ImGui::StyleColorsRusty();      // Warm low-glare bronze / terracotta with soft ivory text
ImGui::StyleColorsPaperLight(); // Crisp, high-contrast publication light theme
```

![Curated Color Themes: Charcoal studio slate default and Rusty warm bronze side-by-side](images/fig_themes_comparison.png)

---

## Appendix A: Preprocessor Opt-Out Configuration & Build Matrix

> [!NOTE]
> **Zero-Overhead Opt-In Architecture:** Core `ImgWindow` never includes `ImGee` (or anything in `contrib/`). The `IMGEE_DISABLE_*` directives below are only needed when you include ImGee (`#include "imgee.h"`, `#include "ImGee/imgee.h"`, or `#include "ImgWindow/contrib/imgee.h"`) and wish to selectively exclude specific subsystems or widgets.

### A.1 Master Suite Toggle
| Preprocessor Define | Scope | Description |
| :--- | :--- | :--- |
| `IMGEE_DISABLE_ALL` | Suite | Excludes the entire ImGee suite when including `imgee.h` or umbrella headers. |

### A.2 Subsystem & Feature Opt-Outs
| Macro Directive | Description |
| :--- | :--- |
| `IMGEE_DISABLE_EXTENSIONS` | Excludes `Typography`, `Markdown`, `TimedTooltip`, `ZoomableViewport`, `DocumentViewer`, `WindowChrome`, and `OverlayCanvas`. |
| `IMGEE_DISABLE_WIDGETS` | Excludes all immediate-mode widgets in `widgets/`. |
| `IMGEE_DISABLE_THEMES` | Excludes `StyleColorsCharcoal` / `StyleColorsRusty` / `StyleColorsPaperLight` in `themes/`. |
| `IMGEE_DISABLE_TIMED_TOOLTIP` | Excludes stationary delayed tooltip engine. |
| `IMGEE_DISABLE_MARKDOWN` | Excludes Markdown parser, GFM tables, and callouts. |
| `IMGEE_DISABLE_TYPOGRAPHY` | Excludes `ImFontRole` and `ImGui::StyledText`. |
| `IMGEE_DISABLE_ZOOMABLE_VIEWPORT` | Excludes `ZoomableViewportState` and `BeginZoomedViewport` / `EndZoomedViewport`. |
| `IMGEE_DISABLE_DOC_VIEWER` | Excludes `DocumentViewer`, `DocumentViewerState`, and `ParseMarkdownToc`. |
| `IMGEE_DISABLE_WINDOW_CHROME` | Excludes standalone pure-ImGui `WindowChrome` (`DrawWindowChromeBar`, `CalcChromeMinWidth`, `DrawWindowChromeBackdrop`). |
| `IMGEE_DISABLE_OVERLAY` | Excludes passive Layer-2 `OverlayCanvas` and `MeasureOverlayBubble`. |
| `IMGEE_DISABLE_ICONS` | Excludes procedural vector icon rendering engine. |
| `IMGEE_DISABLE_ICON_BUTTON` | Excludes `IconButton` and `ButtonIcon` push buttons. |
| `IMGEE_DISABLE_KNOBS` | Excludes rotary knobs, dimmer dials, and detents. |
| `IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS` | Excludes wheel sliders, drags, combos, and reset buttons. |
| `IMGEE_DISABLE_BADGES` | Excludes status badges, pills, `PillNamed`, and keycaps. |
| `IMGEE_DISABLE_POPUP_MENUS` | Excludes directional anchored popups (`AboveItem`) and `SelectPulldown`. |
| `IMGEE_DISABLE_TOGGLE_BUTTONS` | Excludes animated physical toggle switches. |
| `IMGEE_DISABLE_CLICKABLE_LINKS` | Excludes OS hand cursor links (`ButtonLink`, `TextLink`). |
| `IMGEE_DISABLE_COPY_BUTTON` | Excludes `CopyButton` and `CopyLastItemButton`. |
| `IMGEE_DISABLE_FILE_DIALOG` | Excludes `FilePickerCombo`, `OpenFileDialog`, and `SaveFileDialog`. |
| `IMGEE_DISABLE_SPINNERS` | Excludes activity spinners and countdown timer dials. |
| `IMGEE_DISABLE_STB_IMAGE` | Disables ImGee's isolated built-in `stb_image` decoder. |
| `IMGEE_EXTERNAL_STB_IMAGE` | Optional compile-speed optimization: skips inline decoder compilation so you can compile `imgee_stb_image.cpp` once in large multi-TU projects. |
| `IMGEE_NO_IMGWINDOW_BRIDGE` | Disables automatic `ImgWindow.h` discovery and bridging even when `ImgWindow.h` is on `-I`. |
| `IMGEE_FILEPATHS_FORCE_RELATIVE` | Forces local Markdown image URLs to resolve strictly as relative paths (`1` by default with `ImgWindow`, `0` standalone). |
| `IMGEE_ENABLE_GLOBAL_NAMESPACES` | Publishes `Markdown::`, `MD::`, and `TimedTooltip::` to global scope. |
| `IMGEE_INCLUDE_DEMO` | Opt-in switch to pull in `imgee_demo.h` (`ImGui::ShowImGeeDemoWindow` & `ImGui::ShowImGeeDemoContent`) from `imgee.h` (omitted by default for zero production binary overhead). |

> [!NOTE]
> **Backward-Compatible Alias Bridge:** For projects written against earlier pre-v1.0 builds, legacy `CONTRIB_*` switches are automatically mapped to their canonical `IMGEE_*` counterparts with zero build warnings.

---

## Appendix B: Publication-Grade PDF Manual Generator (`tools/generate_manual.py`, `v1.7.0`)

ImGee ships a reusable ReportLab-based Markdown-to-PDF compiler (`tools/generate_manual.py`) shared by ImGee itself and downstream documentation pipelines:

* **Opt-In Printed TOC & Zoom-Preserving Sidebar Bookmarks:** Pass `--toc` / `--toc-depth 1|2|3` (or embed `<!-- doc-style-pdf: toc=2 -->` / `<!-- toc -->`) to emit a compact, dot-leader Table of Contents with page numbers and clickable internal links alongside native collapsible PDF sidebar outlines for every manual. All bookmark and TOC destinations emit PDF `/XYZ null <top> null` so Firefox, Chrome, Acrobat, Preview, and Linux viewers preserve the reader's current zoom level (`Auto Zoom` / `Page Width`) instead of snapping to whole-page `/Fit`.
* **Typography & CommonMark Fidelity:** Supports `<!-- doc-style* -->` (`preset=manual|reference`, per-level heading spacing/scales), `<!-- vspace -->` / `<!-- vspace=N -->`, `Heading4` (`####`), CommonMark soft-wrap paragraph joining (honoring two-trailing-space / backslash hard line breaks), 3-level nested bullet and ordered lists, and `NOSPLIT` GFM alert callout cards so alert headers never orphan across page breaks.

---
*Document Version: 1.7.2 • Author: Steven L. Goldberg (@slgoldberg) and the Rogers • ImGee Suite*
