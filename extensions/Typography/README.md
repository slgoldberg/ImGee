# ImGee Typography & StyledText Extension

The **Typography** extension provides semantic font hierarchy management and a lightweight, inline rich text engine for Dear ImGui as part of the **ImGee** UI toolkit.

Unlike full Markdown documents (which enforce paragraph margins, headers, block indentation, and thematic breaks), the **Inline StyledText Engine** is designed for tight UI elements: data readouts, status pills, tables, buttons, and mixed-style sentences where continuous baseline alignment is paramount.

---

## 🚀 Key Features

1. **Semantic Font Hierarchy (`ImGui::ImFontRole`)**:
   Eliminates hardcoded font pointers (`m_pHeaderFont->...`). Applications register fonts by semantic role (`Regular`, `Title`, `Small`, `Bold`, `BoldLarge`, `Monospace`, `Italic`), and widgets request fonts by role.
2. **Commutative Scoped Font Guard (`ImGui::ScopedFontRole`)**:
   Zero-leak RAII guard that safely pushes a semantic font role and pops it upon exiting the scope.
3. **Inline StyledText Engine (`ImGui::StyledText`)**:
   Renders mixed bold, italic, monospace, colored text, badges, pills, keyboard keycaps, and images within a single immediate-mode call.
4. **Continuous Vertical Baseline Alignment**:
   Inline badges, pills, `<key>` keycaps (aliases `<kbd>`, `<kdb>`, `<keycap>`), and icons automatically compute line metrics to align their optical center with the surrounding text baseline, completely eliminating vertical text jitter.
5. **Universal Procedural Vector Icons**:
   Full integration with `imgui_icons.h` -- supports `<icon caret-up />`, emoji shortcodes (`:gear:`), raw Unicode glyphs (`▲`, `↺`), and named memory textures.
6. **Layout Pre-Measurement**:
   For measuring wrapped multi-line rich text or Markdown blocks prior to rendering, use `ImGui::MD::CalcSize(...)` (aliased as `ImGui::MD::CalcTextSize(...)`) in `extensions/Markdown/imgui_markdown_ext.h`.

---

## 1. Semantic Font Roles (`imgui_font_roles.h`)

### The Problem
Traditional Dear ImGui applications pass raw `ImFont*` pointers across classes or query fragile array indices (`Fonts[2]`). If a specific font size or style isn't loaded, code either asserts or crashes.

### The Solution: Semantic Roles & 4-Tier Fallback
Font roles decouple your layout code from font assets:

```cpp
#include "imgee.h"
// (Or a-la-carte: #include "extensions/Typography/imgui_styled_text.h", or via ImgWindow: #include "ImgWindow/contrib/imgee.h")

// Available Roles in namespace ImGui:
enum class ImFontRole : int {
    Regular = 0,     // Slot 0: Standard body text (14px)
    Title = 1,       // Slot 1: Window & section titles (16px)
    Small = 2,       // Slot 2: Compact subtext & captions (12px)
    Bold = 3,        // Slot 3: Bold emphasis (14px bold)
    BoldLarge = 4,   // Slot 4: Large bold banners (16px+ bold)
    Monospace = 5,   // Slot 5: Code, datarefs & numeric readouts
    Italic = 6,      // Slot 6: True italic text
    MonospaceMedium = 7, // Slot 7: Compact monospace tables
    BoldItalic = 8,  // Slot 8: Bold-italic emphasis

    // Extended Document Roles:
    Heading1 = 9,    // Document H1 (falls back to BoldLarge -> Title -> Bold)
    Heading2 = 10,   // Document H2 (falls back to Title -> Bold)
    Heading3 = 11,   // Document H3 (falls back to Bold -> Regular)
    Tiny = 12        // Micro 10px text (falls back to Small -> Regular)
};
```

#### Registering Font Roles
During startup, bind your loaded `ImFont*` handles to semantic roles (if you load fonts in ImGee's standard 9-slot order into `io.Fonts->Fonts[0..8]`, slots `0..8` resolve automatically even without explicit calls!):

```cpp
void InitializeFonts() {
    ImFontAtlas* atlas = ImGui::GetIO().Fonts; // (or ImgWindow::sFontAtlas when hosted in ImgWindow)
    ImFont* fontRegular = atlas->AddFontFromFileTTF("fonts/Roboto-Regular.ttf", 15.0f);
    ImFont* fontBold    = atlas->AddFontFromFileTTF("fonts/Roboto-Bold.ttf", 15.0f);
    ImFont* fontTitle   = atlas->AddFontFromFileTTF("fonts/Roboto-Bold.ttf", 20.0f);
    ImFont* fontMono    = atlas->AddFontFromFileTTF("fonts/SourceCodePro-Regular.ttf", 14.0f);

    ImGui::SetFontRole(ImGui::ImFontRole::Regular,   fontRegular);
    ImGui::SetFontRole(ImGui::ImFontRole::Bold,      fontBold);
    ImGui::SetFontRole(ImGui::ImFontRole::Title,     fontTitle);
    ImGui::SetFontRole(ImGui::ImFontRole::Monospace, fontMono);
}
```

#### Scoped Font Guards (`ImGui::ScopedFontRole`)
Use RAII guards to push and pop font roles safely:

```cpp
{
    ImGui::ScopedFontRole titleGuard(ImGui::ImFontRole::Title);
    ImGui::Text("Avionics Status & Navigation");
} // Restores previous font automatically

{
    ImGui::ScopedFontRole monoGuard(ImGui::ImFontRole::Monospace);
    ImGui::Text("RAW NMEA: $GPGGA,123519,4807.038,N,01131.000,E*47");
}
```

---

## 2. Inline StyledText Engine (`imgui_styled_text.h`)

`ImGui::StyledText` parses lightweight XML-style tags and renders continuous text flows across lines with unbroken baseline alignment across fonts, capsules, keycaps, and icons.

![Semantic Typography & Inline StyledText: Font role hierarchy, baseline-aligned badges and pills, keycaps, and vector icons](../../docs/images/fig_typography_styled_text.png)

### Function Signatures

Like standard `ImGui::Text()`, `StyledText` uses `printf`-style variadic format strings:

```cpp
void ImGui::StyledText(const char* fmt, ...);
void ImGui::StyledTextWrapped(const char* fmt, ...);
void ImGui::StyledTextUnformatted(const char* text, const char* text_end = nullptr);
void ImGui::StyledTextWrappedUnformatted(const char* text, const char* text_end = nullptr);
```

> [!NOTE]
> **Pure XML-Tag Mode (Zero Markdown Parsing):** Both `StyledText` and `StyledTextWrapped` (and their `*Unformatted` forms) stay strictly in pure XML-tag mode with native word- and capsule-aware wrapping -- they never parse Markdown syntax (`_`, `*`, `#`, `>`, backticks), so underscored identifiers and simulation datarefs (such as `sim/cockpit2/gauges_0`) always print literally.

### Basic Usage

```cpp
// Inline bold, italic, and color:
ImGui::StyledText("Transponder is <color=green>ACTIVE</color> on <b>XPDR1</b>.");

// Variadic formatted output:
ImGui::StyledText("Altitude: <huge>%.0f</huge> <small>FT</small> | Status: <color=green>%s</color>", alt, status);

// Wrapped text:
ImGui::StyledTextWrapped("Notice: Route clearance is <i>pending</i> from <color=#3498db>%s</color>.", facility);
```

### Supported Tag Catalog

| Tag | Example Syntax | Description |
| :--- | :--- | :--- |
| **Small** | `<small>reduced text</small>` | Applies `ImFontRole::Small` (Slot 2, typically 12px / -2px) |
| **Tiny** | `<tiny>micro text</tiny>` | Applies `ImFontRole::Tiny` (10px micro font, or fallback to `Small`) |
| **Big / Large** | `<big>larger text</big>` or `<large>...</large>` | Applies `ImFontRole::Title` (Slot 1, typically 16px / +2px) |
| **Huge** | `<huge>hero text</huge>` | Applies `ImFontRole::BoldLarge` (Slot 4, 16px+ bold) |
| **Regular** | `<regular>normal</regular>` or `<sans>...</sans>` | Applies `ImFontRole::Regular` (Slot 0 default body font) |
| **Bold** | `<b>bold text</b>` or `<strong>...</strong>` | Applies `ImFontRole::Bold` (Slot 3) |
| **Italic** | `<i>italic text</i>` or `<em>...</em>` | Applies `ImFontRole::Italic` (Slot 6) |
| **Monospace** | `<mono>code</mono>` or `<code>code</code>` | Applies `ImFontRole::Monospace` (Slot 5) |
| **Color** | `<color=red>warning</color>` or `<color=#ffaa00>caution</color>` | Applies foreground text color (named or hex) |
| **Headings** | `<h1>Banner</h1>`, `<h2>Section</h2>`, `<h3>Subsection</h3>` | Applies Heading1..3 / Title / Bold font roles |
| **Badges** | `<badge=primary>v1.14</badge>` | Inline rounded badge pill |
| **Pills** | `<pill color=#2ecc71>ARMED</pill>` | Interactive status pill with background color |
| **Keys** | `<key>Ctrl+C</key>` *(aliases: `<kbd>`, `<kdb>`, `<keycap>`)* | 3D-styled keyboard keycap (proportional font, matching Markdown) |
| **Textures** | `<img name="my_logo" width=24 height=24/>` or `<img ... />` | Named texture resolved via `ImGui::SetNamedTextureResolver` / `ImGee::HostBackend::ResolveNamedTexture` (or `ImgWindow::RegisterNamedTexture` / `RegisterMemoryImage` when hosted in `ImgWindow`); accepts self-closing `/>` with or without a preceding space |
| **Vector Icons**| `<icon caret-up/>`, `<icon undo color=#ffaa00/>`, `:gear:`, `▲` | Procedural vector icon from `imgui_icons.h`; self-closing `/>` works with or without a preceding space (matching Markdown) |

---

## 3. Direct Semantic Text Helpers (`imgui_font_roles.h`)

For standard Dear ImGui UI layouts where XML tags are not needed, direct wrapper functions render text immediately with semantic font roles:

```cpp
// Formatted and unformatted small text (Slot 2, 12px):
ImGui::SmallText("Altitude: %.0f ft", altitude);
ImGui::SmallTextUnformatted("Captions and secondary subtext");

// Micro tiny text (Slot 2 fallback or dedicated 10px):
ImGui::TinyText("v1.0.2 [Beta]");
ImGui::TinyTextUnformatted("FAA Advisory Circular AC 90-66B");

// Title / header text (Slot 1, 16px):
ImGui::TitleText("Flight Plan: %s -> %s", dep, dest);

// Monospace text (Slot 5):
ImGui::MonoText("ICAO: %s | SQUAWK: %04d", callsign, squawk);
```

---

## 4. In-Memory Image & Icon Integration

The StyledText engine integrates directly with named textures (resolved via `ImGui::SetNamedTextureResolver` or `ImGee::HostBackend::ResolveNamedTexture`, and automatically bridged to `ImgWindow::RegisterNamedTexture` / `ImgWindow::RegisterMemoryImage` when `ImgWindow.h` is present) as well as procedural vector icons.

### In-Memory Textures (`<img ... />`)
```cpp
// Register a named-texture resolver callback in standalone Dear ImGui apps:
ImGui::SetNamedTextureResolver([](const char* name, ImVec2* outSize) -> ImTextureID {
    return MyTextureRegistry_Find(name, outSize);
});
// (Or set ImGee::HostBackend::ResolveNamedTexture via ImGee::SetHostBackend(...).)

// 1. Render inline with text:
ImGui::StyledText("Server: <img name='status_beacon' width=20 height=20 /> ONLINE");

// 2. Embedded inside an icon pill:
ImGui::StyledText("Pipeline: <pill icon=status_beacon color=#2ecc71>ACTIVE</pill>");

// 3. Standalone unary indicator:
ImGui::StyledText("Alert: <pill icon=status_beacon color=#e74c3c />");
```

### Procedural Vector Icons (`<icon ... />`)
Zero-font, zero-texture vector icons automatically align with the text baseline:

```cpp
// Explicit icon tag:
ImGui::StyledText("Navigation: <icon caret-up /> Climb to FL350");

// Emoji shortcodes:
ImGui::StyledText("Avionics: :gear: System nominal :check: Verified");

// Raw Unicode rescue:
ImGui::StyledText("Heading: ▲ 180° | Pitch: ▼ -2.5° | Revert: ↺");
```

---

## 5. Pre-Measurement for Wrapped Rich Text

`StyledText` is an immediate-mode inline renderer without a standalone size-measurement pass. When calculating floating window bounds, stationary tooltip geometry, or wrapped column heights before drawing, use `ImGui::MD::CalcSize(...)` (aliased as `ImGui::MD::CalcTextSize(...)`) from the companion Markdown extension, which supports `<pill>`, `<badge>`, `<key>` / `<kbd>`, `<icon>`, and `<color>` tags:

```cpp
ImVec2 size = ImGui::MD::CalcSize(ImGui::GetID("transponder_tip"), 1,
                                  "Transponder: <pill color=green>ACTIVE</pill>", 300.0f);
// size.x = total rendered width in pixels
// size.y = total rendered height in pixels
```

---

## 6. Opt-Out Configuration

If your project defines conflicting identifiers, define the following before including `imgee.h` (or `extensions.h`):

```cpp
#define IMGEE_DISABLE_TYPOGRAPHY    // Disables Typography and StyledText extension
```
