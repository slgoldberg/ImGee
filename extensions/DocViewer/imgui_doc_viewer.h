// ============================================================================
// ImGee Extension: Standalone Markdown Document Viewer (imgui_doc_viewer.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Self-contained, 100% standalone composite Markdown manual & reference viewer
// combining a fixed 1.0x two-row header bar (responsive title, repeating
// [-]/[+] zoom steppers, mouse-wheel zoom slider, 1-click A/B zoom reset/undo,
// optional host window mode hooks, ATX Table-of-Contents section pulldown with
// 1-click scroll-to-top / return-to-reading-spot reset, zero-shift opacity and
// transparency controls, and 5-preset theme picker) with an Nx-zoomed
// ([0.50x .. 2.50x]) MarkdownExt body supporting internal #heading-slug
// navigation, image lightboxes, and crisp 1.0x footer chrome.
//
// Zero X-Plane / ImgWindow dependencies -- compiles standalone against pure
// upstream Dear ImGui (v1.84+ through v1.92+).
//
// Opt-Out Configuration:
//   #define IMGEE_DISABLE_DOC_VIEWER
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_EXTENSIONS) && \
    !defined(CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_CONTRIB_DISABLE_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGUI_DISABLE_EXTENSIONS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_EXTENSIONS) && \
    !defined(IMGEE_DISABLE_DOC_VIEWER) && \
    !defined(CONTRIB_DISABLE_DOC_VIEWER) && \
    !defined(IMGUI_DISABLE_DOC_VIEWER)

#ifndef IMGUI_DOC_VIEWER_H
#define IMGUI_DOC_VIEWER_H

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

// Pull in sibling ImGee extensions & widgets when available (respecting all IMGEE_DISABLE_* flags)
#if defined(__has_include)
    #if __has_include("../TimedTooltip/imgui_tooltip_ext.h")
        #include "../TimedTooltip/imgui_tooltip_ext.h"
    #endif
    #if __has_include("../Markdown/imgui_markdown_ext.h")
        #include "../Markdown/imgui_markdown_ext.h"
    #endif
    #if __has_include("../Typography/imgui_font_roles.h")
        #include "../Typography/imgui_font_roles.h"
    #endif
    #if __has_include("../Viewport/imgui_zoomable_viewport.h")
        #include "../Viewport/imgui_zoomable_viewport.h"
    #endif
    #if __has_include("../../widgets/imgui_icons.h")
        #include "../../widgets/imgui_icons.h"
    #endif
    #if __has_include("../../widgets/imgui_popup_menus.h")
        #include "../../widgets/imgui_popup_menus.h"
    #endif
    #if __has_include("../../widgets/imgui_mouse_wheel_controls.h")
        #include "../../widgets/imgui_mouse_wheel_controls.h"
    #endif
    #if __has_include("../../widgets/imgui_toggle_buttons.h")
        #include "../../widgets/imgui_toggle_buttons.h"
    #endif
    #if __has_include("../../widgets/imgui_clickable_links.h")
        #include "../../widgets/imgui_clickable_links.h"
    #endif
    #if __has_include("../../themes/imgui_styles.h")
        #include "../../themes/imgui_styles.h"
    #endif
#else
    #include "../TimedTooltip/imgui_tooltip_ext.h"
    #include "../Markdown/imgui_markdown_ext.h"
    #include "../Typography/imgui_font_roles.h"
    #include "../Viewport/imgui_zoomable_viewport.h"
    #include "../../widgets/imgui_icons.h"
    #include "../../widgets/imgui_popup_menus.h"
    #include "../../widgets/imgui_mouse_wheel_controls.h"
    #include "../../widgets/imgui_toggle_buttons.h"
    #include "../../widgets/imgui_clickable_links.h"
    #include "../../themes/imgui_styles.h"
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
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

// ----------------------------------------------------------------------------
// 1. Public Types: TOC Entries, Theme Enum, Viewer Config & Persistent State
// ----------------------------------------------------------------------------

enum DocumentViewerTheme_ {
    DocumentViewerTheme_Charcoal = 0, // Sleek slate/graphite studio default
    DocumentViewerTheme_Rusty    = 1, // Warm aviation bronze / terracotta
    DocumentViewerTheme_Dark     = 2, // Stock Dear ImGui Dark
    DocumentViewerTheme_Classic  = 3, // Stock Dear ImGui Classic
    DocumentViewerTheme_Light    = 4, // High-contrast daytime Light
    DocumentViewerTheme_COUNT    = 5
};
typedef int DocumentViewerTheme;

struct DocumentTocEntry {
    int         level         = 1;     // ATX heading level (1 = #, 2 = ##, 3 = ###)
    std::string title;                 // Stripped human-readable heading title
    std::string display_label;         // Indented label shown in the Section Jump pulldown
    std::string slug;                  // GitHub-compatible #anchor slug (deduplicated with -1, -2...)
    size_t      byte_offset   = 0;     // Byte offset in source Markdown buffer
    float       content_y     = -1.0f; // Local scroll Y inside the zoomed viewport (-1 until rendered)
};

struct DocumentViewerChunk {
    size_t byte_start             = 0;     // Byte offset in _preprocessed_md
    size_t byte_len               = 0;     // Byte length of this section chunk
    size_t doc_style_count        = 0;     // Number of doc-style directives preceding this chunk
    bool   preceded_by_blank_line = false; // True if split immediately follows a blank line
    bool   preceded_by_separator  = false; // True if split immediately follows a thematic break
    float  measured_h             = 0.0f;  // CursorPosY delta measured on last measure pass
    float  measured_extent_h      = 0.0f;  // CursorMaxPos.y delta (exact ScrollMaxY on last chunk)
    size_t first_toc_index        = 0;     // First TOC heading index emitted by this chunk
    size_t toc_count              = 0;     // Number of TOC headings emitted by this chunk
    int    first_search_match     = 0;     // First global search match index inside this chunk
    int    search_match_count     = 0;     // Number of search matches inside this chunk
};

#if defined(IMGUI_MARKDOWN_H)
typedef MarkdownConfig DocumentViewerMarkdownConfig;
typedef MarkdownLinkCallback DocumentViewerLinkCallback;
#else
struct DocumentViewerMarkdownConfigPlaceholder {};
typedef DocumentViewerMarkdownConfigPlaceholder DocumentViewerMarkdownConfig;
typedef void DocumentViewerLinkCallback(const char* url, void* userData);
#endif

struct DocumentViewerConfig {
    // --- Title & Asset Discovery ---
    const char* title            = nullptr; // Full title (> 540px); auto-uses first # H1 if nullptr
    const char* medium_title     = nullptr; // Medium title (400..540px); auto-shortened if nullptr
    const char* compact_title    = nullptr; // Compact title (<= 400px); auto-shortened if nullptr
    bool        showTitleIcon    = true;    // Draw procedural book/manual vector icon beside title
    const char* baseDir          = nullptr; // Base directory for relative Markdown images (with images/ fallback)
    const char* externalPdfPath  = nullptr; // Optional companion PDF path/URL (adds [PDF] button in Row 1)

    // --- Markdown & Layout Behavior ---
    const DocumentViewerMarkdownConfig* markdownConfig = nullptr;
    bool   enableImageLightbox   = true;    // Click inline images to inspect in high-contrast lightbox
    bool   showImageCaptions     = true;    // Show [alt] / caption=... beneath Markdown figures
    bool   enableTableTooltips   = true;    // Delayed tristate sort & resize tooltips on GFM tables
    int    maxTocHeadingLevel    = 3;       // Maximum ATX heading depth included in TOC (1..3)
    float  tocWidth              = 220.0f;  // Target width for Row 2 Section Jump SelectPulldown
    float  parentZoom            = 0.0f;    // Outer/parent zoom multiplier (<= 0: auto-detect when embedded via size != 0, 1.0f standalone; > 0: explicit)
    bool   scaleRow2WithZoom     = false;   // Keep Row 2 at parent zoom scale by default (true = also scale with inner document zoom)
    bool   showHeaderRow1          = true;    // Zoom suite (+ optional title + optional host window buttons)
    bool   showTitle               = true;    // Render book icon + title in Row 1 (set false when host owns an outer Row-1 drag/title bar)
    float  zoomCommitDelaySec      = 0.325f;  // Debounce delay (seconds) for wheel / stepper onZoomChanged commits (<= 0 commits immediately)
    bool   showHeaderRow2          = true;    // TOC Section Jump + Opacity/Transparent + Theme picker
    bool   showScrollResetButton   = true;    // [Reset / Restore] 1-click jump-to-top / return-to-reading-spot button beside TOC
    bool   showSearchButton        = true;    // [Find] magnifying glass toggle beside TOC/Scroll Reset in Row 2
    bool   enableSearchShortcut    = false;   // Opt-in Ctrl+F / Cmd+F shortcut (default false for X-Plane plugin safety)
    bool   showOpacityControls     = true;    // Show Opacity/Saturation slider + Transparent/Custom toggle
    bool   showThemePicker         = true;    // Show 5-preset Theme MouseWheelCombo
    bool   showFooter              = true;    // Show compact 1.0x footer bar at bottom of viewer
    bool   showFooterCloseButton   = false;   // Show [Close] button on right side of footer
    const char* footerHint         = nullptr; // Optional left footer override text

    // --- Optional Host Window Chrome Hooks (All hidden by default in standalone mode) ---
    bool   showFitButton           = false;   // [Fit] proportional window resize button
    bool   showCursorToggle        = false;   // Dynamic cursor affordance toggle button
    bool   showPopOutButton        = false;   // [Pop-Out / Pop-In] OS window mode button
    bool   showVrButton            = false;   // [VR] move-into-VR button (shown when !isInVr)
    bool   showCloseButton         = false;   // [X] close button at right end of Row 1
    bool   showReloadButton        = false;   // [Reload] two-arc sync button beside TOC pulldown in Row 2
    bool   isPoppedOut           = false;   // Switches Transparent->Custom & Opacity->Saturation + Pop-In icon
    bool   isInVr                = false;   // Switches Pop button to Pop-In and hides [VR] button

    // --- Optional Host Event Callbacks ---
    void*  userData              = nullptr;
    void (*onZoomChanged)(float oldZoom, float newZoom, void* userData)       = nullptr;
    void (*onFitRequested)(float currentZoom, void* userData)                 = nullptr;
    void (*onCursorToggled)(bool cursorsEnabled, void* userData)              = nullptr;
    void (*onPopOutToggled)(bool wantPopOut, void* userData)                  = nullptr;
    void (*onVrRequested)(void* userData)                                     = nullptr;
    void (*onCloseRequested)(void* userData)                                  = nullptr;
    void (*onReloadRequested)(void* userData)                                 = nullptr;
    void (*onTransparencyToggled)(bool transparentHud, void* userData)        = nullptr;
    void (*onOpacityChanged)(float opacity, void* userData)                   = nullptr;
    void (*onThemeChanged)(int themeIndex, void* userData)                    = nullptr;
#if defined(IMGUI_MARKDOWN_H)
    MarkdownLinkCallback* externalLinkCallback                                = nullptr;
#endif
};

struct DocumentScrollAnchor {
    enum Mode { None = 0, Top = 1, Bottom = 2, TocInterval = 3, ChunkInterval = 4, Proportional = 5 };
    int   mode      = None;
    int   toc_idx   = -1;
    int   chunk_idx = -1;
    float frac      = 0.0f;

    void Clear() {
        mode      = None;
        toc_idx   = -1;
        chunk_idx = -1;
        frac      = 0.0f;
    }
    bool IsActive() const { return mode != None; }
};

struct DocumentViewerState {
#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
    ZoomableViewportState viewport;
#else
    struct FallbackViewportState {
        float  zoom            = 1.0f;
        float  default_zoom    = 1.0f;
        float  last_zoom       = 1.0f;
        float  min_zoom        = 0.50f;
        float  max_zoom        = 2.50f;
        float  wheel_step      = 0.05f;
        float  button_step     = 0.05f;
        bool   border          = false;
        ImVec2 content_padding = ImVec2(20.0f, 14.0f);
        float Clamp(float v) const { return (v < min_zoom) ? min_zoom : ((v > max_zoom) ? max_zoom : v); }
        bool SetZoom(float z) { float c = std::round(Clamp(z) * 1000.0f) / 1000.0f; bool ch = std::fabs(c - zoom) > 0.0005f; zoom = c; return ch; }
        bool StepZoom(float d) { return SetZoom(zoom + d); }
        bool ToggleResetZoom() {
            float b = Clamp(default_zoom);
            if (std::fabs(zoom - b) > 0.0005f) { last_zoom = zoom; zoom = b; return true; }
            float p = Clamp(last_zoom);
            if (std::fabs(p - b) > 0.0005f) { zoom = p; return true; }
            return false;
        }
    } viewport;
#endif

    int         theme_index             = DocumentViewerTheme_Charcoal;
    bool        transparent_hud         = true;
    float       window_opacity          = 0.95f;
    float       prev_window_opacity     = 0.95f;
    bool        dynamic_cursors_enabled = true;
    bool        is_open                 = true;

    // Table of Contents, Scroll Reset & Anchor Jump State
    std::vector<DocumentTocEntry> toc;
    int         active_toc_index         = 0;
    int         pending_scroll_toc_index = -1;
    std::string pending_anchor_slug;
    float       last_scroll_y            = 0.0f;
    float       saved_scroll_y           = 0.0f;
    float       pending_raw_scroll_y     = -1.0f;

    // In-Document Live Search ("Find in Doc", v1.2.0)
    bool        search_open                 = false;
    bool        search_case_sensitive       = false;
    char        search_query[128]           = {};
    int         search_match_count          = 0;
    int         search_active_index         = 0;
    std::vector<float> search_match_ys;
    bool        search_pending_scroll       = false;
    bool        search_focus_requested      = false;
    std::string _search_last_query;
    bool        _search_last_case_sensitive = false;

    // Internal Repeat, Zoom Debounce & Cache Bookkeeping
    int         _dec_repeat_count       = 0;
    int         _inc_repeat_count       = 0;
    float       _slider_start_zoom      = 1.0f;
    float       _committed_zoom         = 1.0f;
    bool        _committed_zoom_init    = false;
    bool        _zoom_dirty             = false;
    bool        _zoom_slider_dragging   = false;
    bool        _zoom_commit_immediate  = false;
    double      _last_zoom_edit_time    = -10.0;
    ImVec2      _zoom_suite_rect_min    = ImVec2(0.0f, 0.0f);
    ImVec2      _zoom_suite_rect_max    = ImVec2(0.0f, 0.0f);
    ImVec2      _zoom_slider_rect_min   = ImVec2(0.0f, 0.0f);
    ImVec2      _zoom_slider_rect_max   = ImVec2(0.0f, 0.0f);
    ImVec2      _zoom_inc_rect_min      = ImVec2(0.0f, 0.0f);
    ImVec2      _zoom_inc_rect_max      = ImVec2(0.0f, 0.0f);
    ImVec2      _right_actions_rect_min = ImVec2(0.0f, 0.0f);
    ImVec2      _right_actions_rect_max = ImVec2(0.0f, 0.0f);
    uint64_t    _cached_doc_hash        = 0;
    size_t      _cached_doc_len       = 0;
    int         _cached_max_toc_level = 0;
    bool        _toc_initialized      = false;
    std::string _auto_doc_title;

    // Section-chunk virtualization & preprocessed Markdown cache (v1.6.1)
    std::string                      _preprocessed_md;
    std::vector<DocumentViewerChunk> _chunks;
    std::vector<std::string>         _doc_style_directives;
    uint64_t                         _preprocessed_doc_hash       = 0;
    size_t                           _preprocessed_doc_len        = 0;
    bool                             _preprocessed_gt_emphasis    = false;
    bool                             _preprocessed_valid          = false;
    bool                             _chunks_measured             = false;
    float                            _measured_avail_w            = -1.0f;
    float                            _measured_zoom               = -1.0f;
    float                            _measured_font_size          = -1.0f;
    float                            _measured_item_spacing_y     = -1.0f;
    const void*                      _measured_regular_font       = nullptr;
    bool                             _measured_search_open        = false;
    uint64_t                         _measured_search_hash        = 0;
    bool                             _measured_search_case        = false;
    size_t                           _last_frame_rendered_chunks  = 0;

    // Zoom- & resize-invariant scroll anchoring (v1.7.0)
    DocumentScrollAnchor             _scroll_anchor;
    DocumentScrollAnchor             _saved_scroll_anchor;
    float                            _scroll_anchor_applied_y     = -1.0f;
    float                            _measured_total_content_y    = 0.0f;

    DocumentViewerState() {
        viewport.min_zoom        = 0.50f;
        viewport.max_zoom        = 2.50f;
        viewport.wheel_step      = 0.05f;
        viewport.button_step     = 0.05f;
        viewport.content_padding = ImVec2(20.0f, 14.0f);
#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
        viewport.preserve_scroll_on_zoom = false; // DocumentViewer owns exact heading/chunk anchoring
#endif
    }

    void InvalidateTocCache() {
        _toc_initialized            = false;
        _cached_doc_hash            = 0;
        _cached_doc_len             = 0;
        _preprocessed_valid         = false;
        _preprocessed_doc_hash      = 0;
        _preprocessed_doc_len       = 0;
        _chunks_measured            = false;
        _preprocessed_md.clear();
        _chunks.clear();
        _doc_style_directives.clear();
        _last_frame_rendered_chunks = 0;
        _scroll_anchor.Clear();
        _saved_scroll_anchor.Clear();
        _scroll_anchor_applied_y    = -1.0f;
        _measured_total_content_y   = 0.0f;
    }
};

// ----------------------------------------------------------------------------
// 2. Slug Generation, ATX TOC Parser, & Theme Application Helpers
// ----------------------------------------------------------------------------

namespace DocViewerDetail {

    inline uint64_t HashDocumentFnv1a(const char* data, size_t len) {
        uint64_t h = 14695981039346656037ull;
        if (!data) return h;
        for (size_t i = 0; i < len; ++i) {
            h ^= static_cast<uint64_t>(static_cast<unsigned char>(data[i]));
            h *= 1099511628211ull;
        }
        return h;
    }

    inline bool IsAsciiAlnum(unsigned char uc) {
        return (uc >= 'a' && uc <= 'z') || (uc >= 'A' && uc <= 'Z') || (uc >= '0' && uc <= '9');
    }

    inline bool IsAsciiHexDigit(unsigned char uc) {
        return (uc >= '0' && uc <= '9') || (uc >= 'a' && uc <= 'f') || (uc >= 'A' && uc <= 'F');
    }

    inline unsigned char AsciiToLower(unsigned char uc) {
        return (uc >= 'A' && uc <= 'Z') ? static_cast<unsigned char>(uc + ('a' - 'A')) : uc;
    }

    inline bool StrCaseEqPrefix(const char* s, size_t avail, const char* lit, size_t lit_len) {
        if (avail < lit_len) return false;
        for (size_t i = 0; i < lit_len; ++i) {
            if (AsciiToLower(static_cast<unsigned char>(s[i])) != static_cast<unsigned char>(lit[i])) {
                return false;
            }
        }
        return true;
    }

    inline void ExtractDocStyleDirectiveFromComment(const char* comment_inner, size_t inner_len, std::vector<std::string>& out_doc_styles) {
        size_t a = 0;
        size_t b = inner_len;
        while (a < b && (comment_inner[a] == ' ' || comment_inner[a] == '\t' || comment_inner[a] == '\r' || comment_inner[a] == '\n')) ++a;
        while (b > a && (comment_inner[b - 1] == ' ' || comment_inner[b - 1] == '\t' || comment_inner[b - 1] == '\r' || comment_inner[b - 1] == '\n')) --b;
        const size_t tlen = b - a;
        if (tlen < 9) return;
        const char* t = comment_inner + a;
        if (!StrCaseEqPrefix(t, tlen, "doc-style", 9)) return;

        size_t dir_off = 0;
        bool apply_for_ui = false;
        if (tlen >= 13 && StrCaseEqPrefix(t, tlen, "doc-style-pdf", 13)) {
            const char after_c = (tlen > 13) ? t[13] : '\0';
            if (after_c == '\0' || after_c == ':' || after_c == '=' || after_c == ' ' || after_c == '\t') {
                apply_for_ui = false;
            }
        } else if (tlen >= 12 && StrCaseEqPrefix(t, tlen, "doc-style-ui", 12)) {
            const char after_c = (tlen > 12) ? t[12] : '\0';
            if (after_c == '\0' || after_c == ':' || after_c == '=' || after_c == ' ' || after_c == '\t') {
                apply_for_ui = true;
                dir_off = 12;
            }
        } else {
            const char after_c = (tlen > 9) ? t[9] : '\0';
            if (after_c == '\0' || after_c == ':' || after_c == '=' || after_c == ' ' || after_c == '\t') {
                apply_for_ui = true;
                dir_off = 9;
            }
        }
        if (apply_for_ui) {
            while (dir_off < tlen && (t[dir_off] == ':' || t[dir_off] == '=' || t[dir_off] == ' ' || t[dir_off] == '\t')) {
                ++dir_off;
            }
            if (dir_off < tlen) {
                out_doc_styles.emplace_back(t + dir_off, tlen - dir_off);
            }
        }
    }

    // Splits preprocessed Markdown into contiguous section chunks at ATX headings (# / ##, and ###
    // inside oversized >12 KB sections) strictly outside fenced code blocks, HTML comments, and
    // preprocessed <callout>/<blockquote>/<center> blocks. Also extracts UI-applicable
    // <!-- doc-style* --> directives in document order so every chunk inherits exact styling.
    inline void BuildMarkdownChunks(
        const char* src,
        size_t len,
        std::vector<DocumentViewerChunk>& out_chunks,
        std::vector<std::string>& out_doc_styles)
    {
        out_chunks.clear();
        out_doc_styles.clear();

        if (!src || len == 0) {
            DocumentViewerChunk empty_chunk;
            empty_chunk.byte_start = 0;
            empty_chunk.byte_len   = 0;
            out_chunks.push_back(empty_chunk);
            return;
        }

        struct SplitCandidate {
            size_t offset                 = 0;
            int    level                  = 2;
            bool   preceded_by_blank_line = false;
            bool   preceded_by_separator  = false;
            size_t doc_style_count        = 0;
        };
        std::vector<SplitCandidate> candidates;

        bool   in_fence               = false;
        char   fence_char             = 0;
        int    fence_len              = 0;
        bool   in_html_comment        = false;
        int    block_tag_depth        = 0;
        bool   seen_non_trivial       = false;
        bool   prev_line_was_blank    = false;
        bool   prev_line_was_sep      = false;

        size_t pos = 0;
        while (pos < len) {
            const size_t line_start = pos;
            const char* nl = static_cast<const char*>(std::memchr(src + pos, '\n', len - pos));
            size_t line_end = nl ? static_cast<size_t>(nl - src) : len;
            const size_t next_pos = nl ? (line_end + 1) : len;
            if (line_end > line_start && src[line_end - 1] == '\r') {
                --line_end;
            }

            // Count leading indentation (spaces + tabs)
            size_t p = line_start;
            int lead_spaces = 0;
            while (p < line_end && (src[p] == ' ' || src[p] == '\t')) {
                lead_spaces += (src[p] == '\t') ? 4 : 1;
                ++p;
            }

            const bool is_blank = (p >= line_end);

            // Check fenced code block open/close when not inside an HTML comment
            bool line_is_fence = false;
            if (!in_html_comment && !is_blank && lead_spaces <= 3 && (src[p] == '`' || src[p] == '~')) {
                const char fc = src[p];
                int flen = 0;
                size_t fp = p;
                while (fp < line_end && src[fp] == fc) {
                    ++flen;
                    ++fp;
                }
                if (flen >= 3) {
                    if (!in_fence) {
                        bool valid_open = true;
                        if (fc == '`') {
                            for (size_t q = fp; q < line_end; ++q) {
                                if (src[q] == '`') { valid_open = false; break; }
                            }
                        }
                        if (valid_open) {
                            in_fence      = true;
                            fence_char    = fc;
                            fence_len     = flen;
                            line_is_fence = true;
                        }
                    } else if (fc == fence_char && flen >= fence_len) {
                        bool only_ws = true;
                        for (size_t q = fp; q < line_end; ++q) {
                            if (src[q] != ' ' && src[q] != '\t') { only_ws = false; break; }
                        }
                        if (only_ws) {
                            in_fence      = false;
                            fence_char    = 0;
                            fence_len     = 0;
                            line_is_fence = true;
                        }
                    }
                }
            }

            if (in_fence || line_is_fence) {
                seen_non_trivial    = true;
                prev_line_was_blank = false;
                prev_line_was_sep   = false;
                pos = next_pos;
                continue;
            }

            // Check ATX heading split candidate BEFORE updating comment/tag state for this line
            bool line_is_heading = false;
            if (!in_html_comment && block_tag_depth == 0 && !is_blank && lead_spaces <= 3 && src[p] == '#') {
                int h_lvl = 0;
                size_t hp = p;
                while (hp < line_end && src[hp] == '#' && h_lvl < 7) {
                    ++h_lvl;
                    ++hp;
                }
                if (h_lvl >= 1 && h_lvl <= 3 && (hp == line_end || src[hp] == ' ' || src[hp] == '\t')) {
                    line_is_heading = true;
                    if (seen_non_trivial && line_start > 0) {
                        SplitCandidate cand;
                        cand.offset                 = line_start;
                        cand.level                  = h_lvl;
                        cand.preceded_by_blank_line = prev_line_was_blank;
                        cand.preceded_by_separator  = prev_line_was_sep;
                        cand.doc_style_count        = out_doc_styles.size();
                        candidates.push_back(cand);
                    }
                }
            }

            // Scan line for HTML comments (extracting doc-style* directives) and block XML tags
            bool line_only_comments_or_ws = true;
            size_t scan = p;
            while (scan < line_end) {
                if (in_html_comment) {
                    const size_t rem = line_end - scan;
                    size_t close_pos = line_end;
                    for (size_t k = scan; k + 2 < line_end; ++k) {
                        if (src[k] == '-' && src[k + 1] == '-' && src[k + 2] == '>') {
                            close_pos = k;
                            break;
                        }
                    }
                    (void)rem;
                    if (close_pos < line_end) {
                        in_html_comment = false;
                        scan = close_pos + 3;
                    } else {
                        scan = line_end;
                    }
                    continue;
                }

                if (src[scan] == ' ' || src[scan] == '\t') {
                    ++scan;
                    continue;
                }

                if (scan + 3 < line_end && src[scan] == '<' && src[scan + 1] == '!' &&
                    src[scan + 2] == '-' && src[scan + 3] == '-')
                {
                    const size_t inner_start = scan + 4;
                    size_t close_pos = line_end;
                    for (size_t k = inner_start; k + 2 < line_end; ++k) {
                        if (src[k] == '-' && src[k + 1] == '-' && src[k + 2] == '>') {
                            close_pos = k;
                            break;
                        }
                    }
                    if (close_pos < line_end) {
                        ExtractDocStyleDirectiveFromComment(src + inner_start, close_pos - inner_start, out_doc_styles);
                        scan = close_pos + 3;
                    } else {
                        in_html_comment = true;
                        scan = line_end;
                    }
                    continue;
                }

                line_only_comments_or_ws = false;

                if (src[scan] == '<') {
                    const size_t rem = line_end - scan;
                    auto matchTag = [&](const char* open_tag, size_t open_len, const char* close_tag, size_t close_len) -> bool {
                        if (StrCaseEqPrefix(src + scan, rem, open_tag, open_len)) {
                            const char nc = (rem > open_len) ? src[scan + open_len] : '\0';
                            if (nc == '>' || nc == ' ' || nc == '\t') {
                                ++block_tag_depth;
                                return true;
                            }
                        } else if (StrCaseEqPrefix(src + scan, rem, close_tag, close_len)) {
                            if (block_tag_depth > 0) --block_tag_depth;
                            return true;
                        }
                        return false;
                    };
                    if (matchTag("<callout", 8, "</callout>", 10) ||
                        matchTag("<blockquote", 11, "</blockquote>", 13) ||
                        matchTag("<center", 7, "</center>", 9))
                    {
                        const char* gt = static_cast<const char*>(std::memchr(src + scan, '>', rem));
                        scan = gt ? (static_cast<size_t>(gt - src) + 1) : line_end;
                        continue;
                    }
                }
                ++scan;
            }

            // Detect thematic break (--- / *** / ___) for exact heading spacing parity
            bool line_is_sep = false;
            if (!line_is_heading && !is_blank && !line_only_comments_or_ws && lead_spaces <= 3 &&
                (src[p] == '-' || src[p] == '*' || src[p] == '_'))
            {
                const char tc = src[p];
                int tcnt = 0;
                bool ok = true;
                for (size_t q = p; q < line_end; ++q) {
                    if (src[q] == tc) ++tcnt;
                    else if (src[q] != ' ' && src[q] != '\t') { ok = false; break; }
                }
                line_is_sep = ok && (tcnt >= 3);
            }

            if (!is_blank && !line_only_comments_or_ws) {
                seen_non_trivial = true;
            }
            prev_line_was_blank = is_blank;
            prev_line_was_sep   = line_is_sep;
            pos = next_pos;
        }

        // Small documents (< 4 KB) or documents with no split candidates stay a single chunk
        static constexpr size_t MIN_VIRTUALIZE_BYTES  = 4096u;
        static constexpr size_t MAX_SECTION_BYTES     = 12288u;
        static constexpr size_t MIN_SUBCHUNK_BYTES    = 2048u;

        if (len < MIN_VIRTUALIZE_BYTES || candidates.empty()) {
            DocumentViewerChunk single;
            single.byte_start = 0;
            single.byte_len   = len;
            out_chunks.push_back(single);
            return;
        }

        // Select primary boundaries at H1/H2, and refine oversized sections (> 12 KB) at H3
        std::vector<SplitCandidate> chosen;
        chosen.reserve(candidates.size());

        std::vector<size_t> primary_indices;
        for (size_t ci = 0; ci < candidates.size(); ++ci) {
            if (candidates[ci].level <= 2) {
                primary_indices.push_back(ci);
            }
        }

        auto appendRefinedH3s = [&](size_t seg_start_off, size_t seg_end_off, size_t cand_lo, size_t cand_hi) {
            if (seg_end_off <= seg_start_off + MAX_SECTION_BYTES) return;
            size_t last_off = seg_start_off;
            for (size_t ci = cand_lo; ci < cand_hi; ++ci) {
                const SplitCandidate& c = candidates[ci];
                if (c.level == 3 && c.offset > last_off + MIN_SUBCHUNK_BYTES && c.offset < seg_end_off) {
                    chosen.push_back(c);
                    last_off = c.offset;
                }
            }
        };

        size_t prev_off = 0;
        size_t prev_cand_idx = 0;
        for (size_t pi = 0; pi < primary_indices.size(); ++pi) {
            const size_t ci = primary_indices[pi];
            const SplitCandidate& prim = candidates[ci];
            appendRefinedH3s(prev_off, prim.offset, prev_cand_idx, ci);
            if (prim.offset > prev_off) {
                chosen.push_back(prim);
                prev_off = prim.offset;
            }
            prev_cand_idx = ci + 1;
        }
        appendRefinedH3s(prev_off, len, prev_cand_idx, candidates.size());

        // Assemble contiguous chunks [0, b0), [b0, b1), ..., [bk, len)
        size_t cur_start = 0;
        DocumentViewerChunk first_chunk;
        first_chunk.byte_start = 0;
        for (size_t i = 0; i < chosen.size(); ++i) {
            const SplitCandidate& sp = chosen[i];
            if (sp.offset <= cur_start || sp.offset >= len) continue;
            if (out_chunks.empty()) {
                first_chunk.byte_len = sp.offset - cur_start;
                out_chunks.push_back(first_chunk);
            } else {
                out_chunks.back().byte_len = sp.offset - cur_start;
            }
            DocumentViewerChunk next_chunk;
            next_chunk.byte_start             = sp.offset;
            next_chunk.doc_style_count        = sp.doc_style_count;
            next_chunk.preceded_by_blank_line = sp.preceded_by_blank_line;
            next_chunk.preceded_by_separator  = sp.preceded_by_separator;
            out_chunks.push_back(next_chunk);
            cur_start = sp.offset;
        }

        if (out_chunks.empty()) {
            first_chunk.byte_len = len;
            out_chunks.push_back(first_chunk);
        } else {
            out_chunks.back().byte_len = len - cur_start;
        }
    }

    inline ImGuiID GetItemIDCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18600)
        return ImGui::GetItemID();
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18400)
        return GImGui ? GImGui->LastItemData.ID : 0;
#else
        return (GImGui && GImGui->CurrentWindow) ? GImGui->CurrentWindow->DC.LastItemId : 0;
#endif
    }

    inline void PushButtonRepeatCompat(bool repeat) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
        ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, repeat);
#else
        ImGui::PushButtonRepeat(repeat);
#endif
    }

    inline void PopButtonRepeatCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19070)
        ImGui::PopItemFlag();
#else
        ImGui::PopButtonRepeat();
#endif
    }

    inline void SetToolbarCursor(const DocumentViewerState& state, ImGuiMouseCursor cursor) {
        if (state.dynamic_cursors_enabled) {
            ImGui::Detail::SetActiveMouseCursor(cursor);
        }
    }

    inline void ShowDelayedTip(ImGuiID item_id, bool hovered, const char* md_fmt) {
        if (!md_fmt || md_fmt[0] == '\0') return;
#if defined(IMGUI_TOOLTIP_EXT_H) && defined(IMGUI_MARKDOWN_EXT_H) && \
    !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && \
    !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        ImGui::TimedTooltip::TextMDProxy(item_id, hovered, "%s", md_fmt);
#elif defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP)
        ImGui::TimedTooltip::TextProxy(item_id, hovered, "%s", md_fmt);
#else
        // Strict silent fallback when TimedTooltip is disabled (UX Manifesto Tenet VI)
        (void)item_id;
        (void)hovered;
#endif
    }

    // Zero-bias stroke helper so procedural chrome glyphs stay centered on all ImGui versions
    inline void StrokePointsZeroBias(ImDrawList* dl, const ImVec2* pts, int count, ImU32 col, float thickness, ImDrawFlags flags = 0) {
        if (!dl || !pts || count < 2) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddPolyline(pts, count, col, thickness, flags);
#else
        dl->AddPolyline(pts, count, col, flags, thickness);
#endif
    }

    inline void StrokeRectZeroBias(ImDrawList* dl, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float rounding, float thickness) {
        if (!dl) return;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
        dl->AddRect(p_min, p_max, col, rounding, thickness, 0);
#else
        dl->AddRect(p_min, p_max, col, rounding, 0, thickness);
#endif
    }

    enum ToolbarGlyph {
        ToolbarGlyph_None = 0,
        ToolbarGlyph_Book,
        ToolbarGlyph_CursorOn,
        ToolbarGlyph_CursorOff,
        ToolbarGlyph_PopOut,
        ToolbarGlyph_PopIn,
        ToolbarGlyph_Close,
        ToolbarGlyph_Reload,
        ToolbarGlyph_Search,
        ToolbarGlyph_CaretUp,
        ToolbarGlyph_CaretDown
    };

    inline bool IsFindShortcutPressed() {
        const ImGuiIO& io = ImGui::GetIO();
        if (!io.KeyCtrl && !io.KeySuper) return false;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
        return ImGui::IsKeyPressed(ImGuiKey_F, false);
#else
        return ImGui::IsKeyPressed(static_cast<int>('F'), false);
#endif
    }

    inline void DrawToolbarGlyph(ImDrawList* dl, const ImVec2& center, float sz, ImU32 col, ToolbarGlyph glyph) {
        if (!dl || glyph == ToolbarGlyph_None) return;
        const float r = sz * 0.5f;
        const float sw = ImMax(1.25f, sz * 0.11f);

        switch (glyph) {
            case ToolbarGlyph_Book: {
                const float w = r * 0.88f;
                const float h = r * 0.78f;
                StrokeRectZeroBias(dl, ImVec2(center.x - w, center.y - h), ImVec2(center.x + w, center.y + h), col, 1.5f, sw);
                const ImVec2 spine[2] = { ImVec2(center.x, center.y - h), ImVec2(center.x, center.y + h) };
                StrokePointsZeroBias(dl, spine, 2, col, sw);
                break;
            }
            case ToolbarGlyph_CursorOn:
            case ToolbarGlyph_CursorOff: {
                const ImVec2 poly[7] = {
                    ImVec2(center.x - r * 0.52f, center.y - r * 0.78f),
                    ImVec2(center.x - r * 0.52f, center.y + r * 0.54f),
                    ImVec2(center.x - r * 0.16f, center.y + r * 0.22f),
                    ImVec2(center.x + r * 0.08f, center.y + r * 0.78f),
                    ImVec2(center.x + r * 0.30f, center.y + r * 0.68f),
                    ImVec2(center.x + r * 0.06f, center.y + r * 0.14f),
                    ImVec2(center.x + r * 0.48f, center.y + r * 0.14f)
                };
                if (glyph == ToolbarGlyph_CursorOn) {
                    dl->AddTriangleFilled(poly[0], poly[1], poly[6], col);
                    const ImVec2 stem[4] = { poly[2], poly[3], poly[4], poly[5] };
                    dl->AddConvexPolyFilled(stem, 4, col);
                } else {
                    StrokePointsZeroBias(dl, poly, 7, col, sw, ImDrawFlags_Closed);
                }
                break;
            }
            case ToolbarGlyph_PopOut: {
                StrokeRectZeroBias(dl,
                    ImVec2(center.x - r * 0.72f, center.y - r * 0.40f),
                    ImVec2(center.x + r * 0.40f, center.y + r * 0.72f), col, 1.2f, sw);
                const ImVec2 diag[2] = {
                    ImVec2(center.x - r * 0.05f, center.y + r * 0.05f),
                    ImVec2(center.x + r * 0.72f, center.y - r * 0.72f)
                };
                const ImVec2 head[3] = {
                    ImVec2(center.x + r * 0.22f, center.y - r * 0.72f),
                    ImVec2(center.x + r * 0.72f, center.y - r * 0.72f),
                    ImVec2(center.x + r * 0.72f, center.y - r * 0.22f)
                };
                StrokePointsZeroBias(dl, diag, 2, col, sw);
                StrokePointsZeroBias(dl, head, 3, col, sw);
                break;
            }
            case ToolbarGlyph_PopIn: {
                StrokeRectZeroBias(dl,
                    ImVec2(center.x - r * 0.74f, center.y - r * 0.68f),
                    ImVec2(center.x + r * 0.74f, center.y + r * 0.68f), col, 1.5f, sw);
                const ImVec2 bar[2] = {
                    ImVec2(center.x - r * 0.74f, center.y - r * 0.28f),
                    ImVec2(center.x + r * 0.74f, center.y - r * 0.28f)
                };
                StrokePointsZeroBias(dl, bar, 2, col, sw);
                break;
            }
            case ToolbarGlyph_Close: {
                const float d = r * 0.56f;
                const ImVec2 a[2] = { ImVec2(center.x - d, center.y - d), ImVec2(center.x + d, center.y + d) };
                const ImVec2 b[2] = { ImVec2(center.x + d, center.y - d), ImVec2(center.x - d, center.y + d) };
                StrokePointsZeroBias(dl, a, 2, col, sw * 1.15f);
                StrokePointsZeroBias(dl, b, 2, col, sw * 1.15f);
                break;
            }
            case ToolbarGlyph_Reload: {
                // Distinct two-arc circular sync glyph (never visually confused with single-arrow ResetButton)
                const float ar = r * 0.62f;
                const float hw = ImMax(2.2f, r * 0.34f);
                for (int side = 0; side < 2; ++side) {
                    const float a0 = (side == 0) ? -2.62f : 0.52159265f;
                    const float a1 = (side == 0) ? -0.52f : 2.62159265f;
                    dl->PathClear();
                    dl->PathArcTo(center, ar, a0, a1, 12);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19280)
                    dl->PathStroke(col, sw, 0);
#else
                    dl->PathStroke(col, 0, sw);
#endif
                    const float ca = std::cos(a1);
                    const float sa = std::sin(a1);
                    const ImVec2 tip(center.x + ca * ar, center.y + sa * ar);
                    // Clockwise tangent (-sin, cos) and inward/outward normal (cos, sin)
                    const ImVec2 tx(-sa, ca);
                    const ImVec2 nx(ca, sa);
                    const ImVec2 head[3] = {
                        ImVec2(tip.x - tx.x * hw + nx.x * hw * 0.68f, tip.y - tx.y * hw + nx.y * hw * 0.68f),
                        ImVec2(tip.x + tx.x * hw * 0.25f,             tip.y + tx.y * hw * 0.25f),
                        ImVec2(tip.x - tx.x * hw - nx.x * hw * 0.68f, tip.y - tx.y * hw - nx.y * hw * 0.68f)
                    };
                    StrokePointsZeroBias(dl, head, 3, col, sw);
                }
                break;
            }
            case ToolbarGlyph_Search: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - sz * 0.5f, center.y - sz * 0.5f), sz, col, "search")) {
                    break;
                }
#endif
                const ImVec2 lens_c(center.x - r * 0.16f, center.y - r * 0.16f);
                const float lens_r = r * 0.46f;
                dl->AddCircle(lens_c, lens_r, col, 16, sw * 1.05f);
                const ImVec2 handle[2] = {
                    ImVec2(lens_c.x + lens_r * 0.72f, lens_c.y + lens_r * 0.72f),
                    ImVec2(center.x + r * 0.68f, center.y + r * 0.68f)
                };
                StrokePointsZeroBias(dl, handle, 2, col, sw * 1.35f);
                break;
            }
            case ToolbarGlyph_CaretUp: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - sz * 0.5f, center.y - sz * 0.5f), sz, col, "caret-up")) {
                    break;
                }
#endif
                dl->AddTriangleFilled(
                    ImVec2(center.x, center.y - r * 0.44f),
                    ImVec2(center.x - r * 0.54f, center.y + r * 0.36f),
                    ImVec2(center.x + r * 0.54f, center.y + r * 0.36f),
                    col);
                break;
            }
            case ToolbarGlyph_CaretDown: {
#if defined(CONTRIB_ICONS_AVAILABLE) && !defined(IMGEE_DISABLE_ICONS) && !defined(CONTRIB_DISABLE_ICONS) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS)
                if (ImGui::DrawVectorIcon(dl, ImVec2(center.x - sz * 0.5f, center.y - sz * 0.5f), sz, col, "caret-down")) {
                    break;
                }
#endif
                dl->AddTriangleFilled(
                    ImVec2(center.x - r * 0.54f, center.y - r * 0.36f),
                    ImVec2(center.x + r * 0.54f, center.y - r * 0.36f),
                    ImVec2(center.x, center.y + r * 0.44f),
                    col);
                break;
            }
            default:
                break;
        }
    }

    inline bool ToolbarGlyphButton(const char* str_id, ToolbarGlyph glyph, const DocumentViewerState& state, const char* md_tip, const ImVec2& size = ImVec2(24.0f, 0.0f), bool muted = false, bool active = false) {
        const float h = (size.y > 0.0f) ? size.y : ImGui::GetFrameHeight();
        const ImVec2 btn_sz((size.x > 0.0f) ? size.x : h, h);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        bool clicked = ImGui::Button(str_id, btn_sz);
        if (active) {
            ImGui::PopStyleColor();
        }
        bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (hovered) {
            SetToolbarCursor(state, ImGuiMouseCursor_Hand);
        }
        const ImVec2 mn = ImGui::GetItemRectMin();
        const ImVec2 mx = ImGui::GetItemRectMax();
        const ImVec2 center((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
        const ImU32 col = ImGui::GetColorU32(muted ? ImGuiCol_TextDisabled : ImGuiCol_Text);
        DrawToolbarGlyph(ImGui::GetWindowDrawList(), center, ImGui::GetFontSize() * 0.92f, col, glyph);
        if (md_tip && md_tip[0] != '\0') {
            ShowDelayedTip(GetItemIDCompat(), hovered, md_tip);
        }
        return clicked;
    }

    // Strips inline Markdown emphasis, backticks, HTML tags, and [label](url) links into clean plain text
    inline std::string StripHeadingInlineMarkup(const char* s, size_t len) {
        if (!s || len == 0) return std::string();
        std::string out;
        out.reserve(len);

        size_t i = 0;
        while (i < len) {
            // HTML tags <...>
            if (s[i] == '<') {
                size_t close_gt = i + 1;
                while (close_gt < len && s[close_gt] != '>') ++close_gt;
                if (close_gt < len) {
                    i = close_gt + 1;
                    continue;
                }
            }
            // Markdown link [label](url) -> keep label
            if (s[i] == '[') {
                size_t rb = i + 1;
                while (rb < len && s[rb] != ']') ++rb;
                if (rb + 1 < len && s[rb + 1] == '(') {
                    size_t rp = rb + 2;
                    while (rp < len && s[rp] != ')') ++rp;
                    if (rp < len) {
                        std::string inner = StripHeadingInlineMarkup(s + i + 1, rb - (i + 1));
                        out += inner;
                        i = rp + 1;
                        continue;
                    }
                }
            }
            // Strip emphasis/code delimiters
            if (s[i] == '*' || s[i] == '_' || s[i] == '`' || s[i] == '~') {
                ++i;
                continue;
            }
            out.push_back(s[i++]);
        }

        // Trim leading/trailing whitespace and collapse internal runs of spaces
        std::string collapsed;
        collapsed.reserve(out.size());
        bool prev_space = true;
        for (size_t k = 0; k < out.size(); ++k) {
            unsigned char ch = static_cast<unsigned char>(out[k]);
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                if (!prev_space) {
                    collapsed.push_back(' ');
                    prev_space = true;
                }
            } else {
                collapsed.push_back(out[k]);
                prev_space = false;
            }
        }
        if (!collapsed.empty() && collapsed.back() == ' ') {
            collapsed.pop_back();
        }
        return collapsed;
    }

    inline std::string UrlDecodeAnchor(const char* s, size_t len) {
        std::string out;
        out.reserve(len);
        for (size_t i = 0; i < len; ++i) {
            if (s[i] == '%' && i + 2 < len &&
                IsAsciiHexDigit(static_cast<unsigned char>(s[i + 1])) &&
                IsAsciiHexDigit(static_cast<unsigned char>(s[i + 2]))) {
                auto hexVal = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                    return 0;
                };
                out.push_back(static_cast<char>((hexVal(s[i + 1]) << 4) | hexVal(s[i + 2])));
                i += 2;
            } else {
                out.push_back(s[i]);
            }
        }
        return out;
    }

    inline float CalcExpectedToggleWidth(const char* label) {
        const ImGuiStyle& style = ImGui::GetStyle();
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS)
        const float font_sz = ImGui::GetFontSize();
        float scale_mult = ToggleButtonDetail::GetToggleConfig().scale;
        if (scale_mult <= 0.0f) scale_mult = 0.78f;
        const float h = std::floor(font_sz * scale_mult + 0.5f);
        const float pill_w = std::floor(h * 1.90f + 0.5f);
#else
        const float pill_w = ImGui::GetFrameHeight();
#endif
        const char* id_pos = label ? std::strstr(label, "##") : nullptr;
        const bool has_text = label && (id_pos != label) && (label[0] != '\0');
        const float text_w = has_text ? ImGui::CalcTextSize(label, id_pos, false).x : 0.0f;
        return pill_w + (has_text ? (style.ItemInnerSpacing.x + text_w) : 0.0f);
    }

    inline std::string AutoShortenTitle(const std::string& full_title, size_t max_chars) {
        if (full_title.size() <= max_chars) return full_title;
        // Prefer splitting before " -- " or ":" if present
        size_t dash_pos = full_title.find(" -- ");
        if (dash_pos != std::string::npos && dash_pos <= max_chars && dash_pos >= 4) {
            return full_title.substr(0, dash_pos);
        }
        size_t colon_pos = full_title.find(':');
        if (colon_pos != std::string::npos && colon_pos <= max_chars && colon_pos >= 4) {
            return full_title.substr(0, colon_pos);
        }
        if (max_chars <= 3) return full_title.substr(0, max_chars);
        size_t cut = max_chars - 3;
        while (cut > 4 && full_title[cut] != ' ') --cut;
        if (cut <= 4) cut = max_chars - 3;
        return full_title.substr(0, cut) + "...";
    }

    struct ActiveDocRenderContext {
        DocumentViewerState*        state          = nullptr;
        const DocumentViewerConfig* config         = nullptr;
        ImGuiWindow*                viewportWindow = nullptr;
        float                       topPaddingY    = 14.0f;
        size_t                      headingCursor  = 0;
#if defined(IMGUI_MARKDOWN_H)
        MarkdownFormalCallback*     baseFormatCb   = nullptr;
        MarkdownLinkCallback*       baseLinkCb     = nullptr;
        void*                       baseUserData   = nullptr;
#endif
    };

    inline ActiveDocRenderContext*& GetActiveRenderContext() {
        static ActiveDocRenderContext* s_Ctx = nullptr;
        return s_Ctx;
    }

} // namespace DocViewerDetail

// Generates a GitHub-Flavored Markdown anchor slug (e.g. "## 2. Quick Start!" -> "2-quick-start")
inline std::string MakeMarkdownHeadingSlug(const char* text, size_t len) {
    std::string clean = DocViewerDetail::StripHeadingInlineMarkup(text, len);
    std::string slug;
    slug.reserve(clean.size());

    for (size_t i = 0; i < clean.size(); ++i) {
        unsigned char uc = static_cast<unsigned char>(clean[i]);
        if (DocViewerDetail::IsAsciiAlnum(uc)) {
            slug.push_back(static_cast<char>(DocViewerDetail::AsciiToLower(uc)));
        } else if (uc == '-' || uc == '_') {
            slug.push_back(static_cast<char>(uc));
        } else if (uc == ' ' || uc == '\t') {
            slug.push_back('-');
        } else if (uc >= 0x80) {
            // Preserve UTF-8 multibyte bytes intact regardless of process LC_CTYPE locale
            slug.push_back(static_cast<char>(uc));
        }
    }

    // Trim leading/trailing hyphens if whole heading was punctuation-padded
    while (!slug.empty() && slug.front() == '-') slug.erase(slug.begin());
    while (!slug.empty() && slug.back() == '-') slug.pop_back();
    return slug;
}

inline std::string MakeMarkdownHeadingSlug(const std::string& text) {
    return MakeMarkdownHeadingSlug(text.c_str(), text.size());
}

// Scans ATX headings (# .. ###) while skipping fenced code blocks (``` / ~~~) and > blockquotes
inline void ParseMarkdownToc(
    const char* markdown,
    size_t markdown_len,
    std::vector<DocumentTocEntry>& out_toc,
    int max_heading_level = 3,
    std::string* out_first_h1 = nullptr)
{
    out_toc.clear();
    if (out_first_h1) out_first_h1->clear();
    if (!markdown || markdown_len == 0) return;

    const int clamped_max_level = (max_heading_level < 1) ? 1 : ((max_heading_level > 6) ? 6 : max_heading_level);
    std::unordered_map<std::string, int> slug_counts;

    bool   in_fence   = false;
    char   fence_char = '\0';
    size_t fence_len  = 0;

    size_t pos = 0;
    while (pos < markdown_len) {
        const size_t line_start = pos;
        size_t line_end = pos;
        while (line_end < markdown_len && markdown[line_end] != '\n' && markdown[line_end] != '\r') {
            ++line_end;
        }
        pos = line_end;
        if (pos < markdown_len && markdown[pos] == '\r') ++pos;
        if (pos < markdown_len && markdown[pos] == '\n') ++pos;

        // Count leading spaces (CommonMark allows 0..3 leading spaces on ATX headings and code fences)
        size_t p = line_start;
        size_t leading_spaces = 0;
        while (p < line_end && markdown[p] == ' ') {
            ++p;
            ++leading_spaces;
        }

        // Check fenced code blocks (both top-level and '>' blockquote-prefixed fences)
        size_t fp = p;
        if (!in_fence && leading_spaces <= 3 && fp < line_end && markdown[fp] == '>') {
            // Skip blockquote lines completely for top-level TOC
            continue;
        }

        if (leading_spaces <= 3 && fp < line_end && (markdown[fp] == '`' || markdown[fp] == '~')) {
            const char fc = markdown[fp];
            size_t run = 0;
            while (fp + run < line_end && markdown[fp + run] == fc) {
                ++run;
            }
            if (run >= 3) {
                if (!in_fence) {
                    // Backtick info strings cannot contain additional backticks on the same line
                    bool valid_open = true;
                    if (fc == '`') {
                        for (size_t k = fp + run; k < line_end; ++k) {
                            if (markdown[k] == '`') { valid_open = false; break; }
                        }
                    }
                    if (valid_open) {
                        in_fence = true;
                        fence_char = fc;
                        fence_len = run;
                        continue;
                    }
                } else if (fc == fence_char && run >= fence_len) {
                    bool only_ws = true;
                    for (size_t k = fp + run; k < line_end; ++k) {
                        if (markdown[k] != ' ' && markdown[k] != '\t') { only_ws = false; break; }
                    }
                    if (only_ws) {
                        in_fence = false;
                        fence_char = '\0';
                        fence_len = 0;
                        continue;
                    }
                }
            }
        }

        if (in_fence || leading_spaces > 3 || p >= line_end || markdown[p] != '#') {
            continue;
        }

        int h_level = 0;
        while (p < line_end && markdown[p] == '#' && h_level < 7) {
            ++h_level;
            ++p;
        }
        if (h_level < 1 || h_level > 6) {
            continue;
        }
        // ATX heading requires whitespace (or end-of-line) immediately after '#' run
        if (p < line_end && markdown[p] != ' ' && markdown[p] != '\t') {
            continue;
        }
        while (p < line_end && (markdown[p] == ' ' || markdown[p] == '\t')) {
            ++p;
        }

        // Trim optional CommonMark closing '#' sequence preceded by space/tab
        size_t h_end = line_end;
        while (h_end > p && (markdown[h_end - 1] == ' ' || markdown[h_end - 1] == '\t')) {
            --h_end;
        }
        size_t hash_tail = h_end;
        while (hash_tail > p && markdown[hash_tail - 1] == '#') {
            --hash_tail;
        }
        if (hash_tail < h_end && (hash_tail == p || markdown[hash_tail - 1] == ' ' || markdown[hash_tail - 1] == '\t')) {
            h_end = hash_tail;
            while (h_end > p && (markdown[h_end - 1] == ' ' || markdown[h_end - 1] == '\t')) {
                --h_end;
            }
        }

        std::string clean_title = DocViewerDetail::StripHeadingInlineMarkup(markdown + p, h_end - p);
        if (clean_title.empty()) {
            continue;
        }

        if (h_level == 1 && out_first_h1 && out_first_h1->empty()) {
            *out_first_h1 = clean_title;
        }

        if (h_level > clamped_max_level) {
            continue;
        }

        std::string base_slug = MakeMarkdownHeadingSlug(markdown + p, h_end - p);
        if (base_slug.empty()) {
            base_slug = "section";
        }
        int seen = slug_counts[base_slug]++;
        std::string unique_slug = (seen == 0) ? base_slug : (base_slug + "-" + std::to_string(seen));

        DocumentTocEntry entry;
        entry.level       = h_level;
        entry.title       = clean_title;
        entry.slug        = unique_slug;
        entry.byte_offset = line_start;
        entry.content_y   = -1.0f;
        if (h_level == 1) {
            entry.display_label = clean_title;
        } else if (h_level == 2) {
            entry.display_label = "  " + clean_title;
        } else {
            entry.display_label = "    " + clean_title;
        }
        out_toc.push_back(entry);
    }
}

inline void ApplyDocumentViewerTheme(
    int theme_index,
    bool transparent_hud = false,
    float window_opacity = 0.95f,
    ImGuiStyle* dst = nullptr)
{
    ImGuiStyle* style = dst ? dst : &ImGui::GetStyle();
    switch (theme_index) {
        case DocumentViewerTheme_Charcoal:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::ApplyDefaultTheme(style);
#else
            ImGui::StyleColorsDark(style);
#endif
            break;
        case DocumentViewerTheme_Rusty:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsRusty(style);
#else
            ImGui::StyleColorsDark(style);
#endif
            break;
        case DocumentViewerTheme_Dark:
            ImGui::StyleColorsDark(style);
            break;
        case DocumentViewerTheme_Classic:
            ImGui::StyleColorsClassic(style);
            break;
        case DocumentViewerTheme_Light:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::StyleColorsPaperLight(style);
#else
            ImGui::StyleColorsLight(style);
#endif
            break;
        default:
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            ImGui::ApplyDefaultTheme(style);
#else
            ImGui::StyleColorsDark(style);
#endif
            break;
    }

    if (transparent_hud) {
        const float alpha = (window_opacity < 0.10f) ? 0.10f : ((window_opacity > 1.0f) ? 1.0f : window_opacity);
        style->Colors[ImGuiCol_WindowBg].w = alpha;
        style->Colors[ImGuiCol_Border].w   = (std::min)(1.0f, alpha * 0.8f + 0.2f);
    } else {
        style->Colors[ImGuiCol_WindowBg].w = 1.0f;
        style->Colors[ImGuiCol_Border].w   = 1.0f;
    }
}

inline bool JumpToDocumentHeading(DocumentViewerState& state, int toc_index) {
    if (toc_index < 0 || static_cast<size_t>(toc_index) >= state.toc.size()) {
        return false;
    }
    state.active_toc_index         = toc_index;
    state.pending_scroll_toc_index = toc_index;
    state.pending_anchor_slug.clear();
    state._scroll_anchor.Clear();
    state._scroll_anchor_applied_y = -1.0f;
    return true;
}

namespace DocViewerDetail {
    inline std::string CollapseSlugHyphens(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        bool prev_hyphen = false;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '-') {
                if (!prev_hyphen) {
                    out.push_back('-');
                    prev_hyphen = true;
                }
            } else {
                out.push_back(s[i]);
                prev_hyphen = false;
            }
        }
        return out;
    }
} // namespace DocViewerDetail

inline bool JumpToDocumentAnchor(DocumentViewerState& state, const char* anchor_or_slug) {
    if (!anchor_or_slug || anchor_or_slug[0] == '\0') return false;
    const char* raw = (anchor_or_slug[0] == '#') ? (anchor_or_slug + 1) : anchor_or_slug;
    if (raw[0] == '\0') return false;

    const std::string decoded = DocViewerDetail::UrlDecodeAnchor(raw, std::strlen(raw));
    std::string target_slug = MakeMarkdownHeadingSlug(decoded);
    std::string raw_lower = decoded;
    for (size_t i = 0; i < raw_lower.size(); ++i) {
        raw_lower[i] = static_cast<char>(DocViewerDetail::AsciiToLower(static_cast<unsigned char>(raw_lower[i])));
    }

    // Pass 1: exact GFM slug match
    for (size_t i = 0; i < state.toc.size(); ++i) {
        if (state.toc[i].slug == raw_lower || (!target_slug.empty() && state.toc[i].slug == target_slug)) {
            state.active_toc_index         = static_cast<int>(i);
            state.pending_scroll_toc_index = static_cast<int>(i);
            state.pending_anchor_slug.clear();
            return true;
        }
    }

    // Pass 2: collapsed-hyphen fallback (so #3-missed-approach-holding matches 3-missed-approach--holding)
    const std::string collapsed_raw    = DocViewerDetail::CollapseSlugHyphens(raw_lower);
    const std::string collapsed_target = DocViewerDetail::CollapseSlugHyphens(target_slug);
    for (size_t i = 0; i < state.toc.size(); ++i) {
        const std::string collapsed_toc = DocViewerDetail::CollapseSlugHyphens(state.toc[i].slug);
        if (collapsed_toc == collapsed_raw || (!collapsed_target.empty() && collapsed_toc == collapsed_target)) {
            state.active_toc_index         = static_cast<int>(i);
            state.pending_scroll_toc_index = static_cast<int>(i);
            state.pending_anchor_slug.clear();
            return true;
        }
    }

    // Defer slug resolution in case TOC has not been parsed yet
    state.pending_anchor_slug = !target_slug.empty() ? target_slug : raw_lower;
    return true;
}

// 1-click A/B toggle between top of document (0.0f) and saved reading spot (saved_scroll_y)
inline bool ToggleDocumentScrollReset(DocumentViewerState& state) {
    const bool is_scrolled = (state.last_scroll_y > 4.0f);
    const bool can_restore = !is_scrolled && (state.saved_scroll_y > 4.0f);
    if (is_scrolled) {
        state.saved_scroll_y           = state.last_scroll_y;
        state._saved_scroll_anchor.Clear(); // Captured lazily against current measured layout before any reflow
        state.pending_raw_scroll_y     = 0.0f;
        state.pending_scroll_toc_index = -1;
        state.pending_anchor_slug.clear();
        state.active_toc_index         = 0;
        state._scroll_anchor.Clear();
        state._scroll_anchor_applied_y = -1.0f;
        return true;
    }
    if (can_restore) {
        state.pending_raw_scroll_y     = state.saved_scroll_y;
        state.pending_scroll_toc_index = -1;
        state.pending_anchor_slug.clear();
        state._scroll_anchor.Clear();
        state._scroll_anchor_applied_y = -1.0f;
        return true;
    }
    return false;
}

// In-Document Live Search ("Find in Doc") Helpers (v1.2.0)
inline void OpenDocumentSearch(DocumentViewerState& state) {
    state.search_open            = true;
    state.search_focus_requested = true;
    if (state.search_query[0] != '\0') {
        state.search_pending_scroll = true;
    }
}

inline void CloseDocumentSearch(DocumentViewerState& state) {
    state.search_open            = false;
    state.search_focus_requested = false;
    state.search_pending_scroll  = false;
    state.search_match_count     = 0;
    state.search_match_ys.clear();
}

inline bool StepDocumentSearchMatch(DocumentViewerState& state, int delta) {
    if (state.search_match_count <= 0) {
        return false;
    }
    const int n = state.search_match_count;
    int next = (state.search_active_index + delta) % n;
    if (next < 0) next += n;
    state.search_active_index   = next;
    state.search_pending_scroll = true;
    return true;
}

// ----------------------------------------------------------------------------
// 3. Composite DocumentViewer Widget
// ----------------------------------------------------------------------------

inline bool DocumentViewer(
    const char* str_id,
    const char* markdown_text,
    size_t markdown_len,
    DocumentViewerState& state,
    const DocumentViewerConfig* config = nullptr,
    const ImVec2& size = ImVec2(0.0f, 0.0f))
{
    static const DocumentViewerConfig s_DefaultConfig;
    const DocumentViewerConfig& cfg = config ? *config : s_DefaultConfig;

    if (!markdown_text) {
        markdown_text = "";
        markdown_len  = 0;
    }

    // Refresh cached TOC only when the document content or max heading level changes
    const int max_toc_lvl = (cfg.maxTocHeadingLevel < 1) ? 1 : ((cfg.maxTocHeadingLevel > 6) ? 6 : cfg.maxTocHeadingLevel);
    const uint64_t doc_hash = DocViewerDetail::HashDocumentFnv1a(markdown_text, markdown_len);
    if (!state._toc_initialized ||
        state._cached_doc_hash != doc_hash ||
        state._cached_doc_len != markdown_len ||
        state._cached_max_toc_level != max_toc_lvl)
    {
        ParseMarkdownToc(markdown_text, markdown_len, state.toc, max_toc_lvl, &state._auto_doc_title);
        state._cached_doc_hash      = doc_hash;
        state._cached_doc_len       = markdown_len;
        state._cached_max_toc_level = max_toc_lvl;
        state._toc_initialized      = true;
        if (state.active_toc_index >= static_cast<int>(state.toc.size())) {
            state.active_toc_index = 0;
        }
    }

    // Resolve any deferred #anchor jump now that state.toc is populated
    if (!state.pending_anchor_slug.empty()) {
        const std::string target = state.pending_anchor_slug;
        state.pending_anchor_slug.clear();
        bool resolved = false;
        for (size_t i = 0; i < state.toc.size(); ++i) {
            if (state.toc[i].slug == target) {
                state.active_toc_index         = static_cast<int>(i);
                state.pending_scroll_toc_index = static_cast<int>(i);
                resolved = true;
                break;
            }
        }
        if (!resolved) {
            const std::string collapsed_target = DocViewerDetail::CollapseSlugHyphens(target);
            for (size_t i = 0; i < state.toc.size(); ++i) {
                if (DocViewerDetail::CollapseSlugHyphens(state.toc[i].slug) == collapsed_target) {
                    state.active_toc_index         = static_cast<int>(i);
                    state.pending_scroll_toc_index = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    ImGui::PushID(str_id ? str_id : "##imgee_doc_viewer");

    // Capture ambient outer font scale BEFORE BeginChild resets the child's FontWindowScale to 1.0f:
    ImGuiWindow* outer_win = ImGui::GetCurrentWindow();
    const float outer_font_scale = (outer_win && outer_win->FontWindowScale > 0.05f)
        ? outer_win->FontWindowScale
        : 1.0f;

    const bool use_outer_child = (size.x != 0.0f || size.y != 0.0f);
    if (use_outer_child) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        ImGui::BeginChild("##doc_viewer_frame", size, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#else
        ImGui::BeginChild("##doc_viewer_frame", size, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
#endif
    }

    ImGuiWindow* host_win = ImGui::GetCurrentWindow();
    const float saved_host_scale = host_win ? host_win->FontWindowScale : 1.0f;

    // Effective parent zoom multiplier:
    // - Explicit cfg.parentZoom > 0.0f takes precedence.
    // - When <= 0.0f and embedded (use_outer_child), inherit outer_font_scale captured before BeginChild.
    // - When <= 0.0f and standalone top-level (!use_outer_child), remain at exact 1.0f.
    const float raw_parent_zoom = (cfg.parentZoom > 0.0f)
        ? cfg.parentZoom
        : (use_outer_child ? outer_font_scale : 1.0f);
    const float effective_parent_zoom = (std::fabs(raw_parent_zoom - 1.0f) < 0.0005f)
        ? 1.0f
        : ImClamp(raw_parent_zoom, 0.35f, 3.00f);
    const float pz = effective_parent_zoom;

    // Optional Ctrl+F / Cmd+F keyboard shortcut to open & focus Find bar
    if (cfg.enableSearchShortcut &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        DocViewerDetail::IsFindShortcutPressed())
    {
        OpenDocumentSearch(state);
    }

    // ========================================================================
    // A. HEADER CHROME ROW 1 (Parent-Zoom-Scaled Title + Zoom Suite + Host Hooks)
    // ========================================================================
    ImGui::ImGeeCompat::SetWindowFontScale(pz);

    const ImGuiStyle& style = ImGui::GetStyle();
    const float win_w = ImGui::GetContentRegionAvail().x + style.WindowPadding.x * 2.0f;
    const float scrollbar_pad = (host_win && host_win->ScrollbarY) ? host_win->ScrollbarSizes.x : 0.0f;
    const float right_margin = use_outer_child ? 2.0f : (style.WindowPadding.x + scrollbar_pad);

    // Lazily synchronize committed zoom baseline (respects external state.viewport.SetZoom when idle):
    if (!state._committed_zoom_init) {
        state._committed_zoom        = state.viewport.zoom;
        state._committed_zoom_init   = true;
        state._zoom_dirty            = false;
        state._zoom_slider_dragging  = false;
        state._zoom_commit_immediate = false;
    } else if (!state._zoom_dirty && !state._zoom_slider_dragging && !state._zoom_commit_immediate &&
               std::fabs(state.viewport.zoom - state._committed_zoom) > 0.0005f) {
        state._committed_zoom = state.viewport.zoom;
    }

    bool zoom_slider_active = false;
    auto markZoomEditedDebounced = [&]() {
        state._zoom_dirty          = true;
        state._last_zoom_edit_time = ImGui::GetTime();
    };
    auto markZoomCommitImmediate = [&]() {
        state._zoom_dirty            = true;
        state._zoom_commit_immediate = true;
    };

    state._zoom_suite_rect_min    = ImVec2(0.0f, 0.0f);
    state._zoom_suite_rect_max    = ImVec2(0.0f, 0.0f);
    state._zoom_slider_rect_min   = ImVec2(0.0f, 0.0f);
    state._zoom_slider_rect_max   = ImVec2(0.0f, 0.0f);
    state._zoom_inc_rect_min      = ImVec2(0.0f, 0.0f);
    state._zoom_inc_rect_max      = ImVec2(0.0f, 0.0f);
    state._right_actions_rect_min = ImVec2(0.0f, 0.0f);
    state._right_actions_rect_max = ImVec2(0.0f, 0.0f);

    if (cfg.showHeaderRow1) {
        // Compute exact fixed widths of Left Zoom suite (+ optional [Fit]) and Right optional host buttons
        const bool has_pdf_btn   = (cfg.externalPdfPath && cfg.externalPdfPath[0] != '\0');
        const bool has_vr_btn    = (cfg.showVrButton && !cfg.isInVr);
        const float reset_btn_w  = ImGui::GetFrameHeight();
        const float r1_step_w    = std::floor(22.0f * pz + 0.5f);
        const float r1_gap_sm    = std::floor(3.0f * pz + 0.5f);
        const float r1_gap_md    = std::floor(4.0f * pz + 0.5f);
        const float r1_gap_lg    = std::floor(6.0f * pz + 0.5f);
        const float r1_gap_xl    = std::floor(8.0f * pz + 0.5f);
        const float r1_icon_w    = std::floor(24.0f * pz + 0.5f);
        const float r1_fit_w     = std::floor(32.0f * pz + 0.5f);
        const float r1_pdf_w     = std::floor(38.0f * pz + 0.5f);
        const float r1_vr_w      = std::floor(28.0f * pz + 0.5f);
        const float r1_slider_lo = std::floor(76.0f * pz + 0.5f);
        const float r1_slider_hi = std::floor(126.0f * pz + 0.5f);

        float right_actions_w = 0.0f;
        auto addRightBtnW = [&](float w, float gap) {
            if (right_actions_w > 0.0f) right_actions_w += gap;
            right_actions_w += w;
        };
        if (has_pdf_btn)          addRightBtnW(r1_pdf_w,  r1_gap_lg);
        if (cfg.showCursorToggle) addRightBtnW(r1_icon_w, r1_gap_xl);
        if (cfg.showPopOutButton) addRightBtnW(r1_icon_w, r1_gap_md);
        if (has_vr_btn)           addRightBtnW(r1_vr_w,   r1_gap_md);
        if (cfg.showCloseButton)  addRightBtnW(r1_icon_w, r1_gap_lg);

        float left_fixed_w = r1_step_w + r1_gap_sm + r1_gap_sm + r1_step_w + r1_gap_sm + reset_btn_w;
        if (cfg.showFitButton) left_fixed_w += r1_gap_sm + r1_fit_w;

        const float row1_start_x   = ImGui::GetCursorPosX();
        const float right_reserve  = (right_actions_w > 0.0f) ? (right_actions_w + r1_gap_lg) : 0.0f;
        const float title_reserve  = cfg.showTitle ? (120.0f * pz) : 0.0f;
        const float zoom_slider_w  = ImClamp(
            ImGui::GetWindowWidth() - row1_start_x - right_margin - right_reserve - left_fixed_w - title_reserve,
            r1_slider_lo, r1_slider_hi);

        // ====================================================================
        // Zone 1 (Left): Zoom Suite [-] [Slider] [+] [↺] (+ optional [Fit])
        // ====================================================================
        state._zoom_suite_rect_min = ImGui::GetCursorScreenPos();

        // 1. [-] Repeating Zoom-Out Stepper
        DocViewerDetail::PushButtonRepeatCompat(true);
        bool dec_clicked = ImGui::Button("-##dv_zoom_dec", ImVec2(r1_step_w, 0.0f));
        DocViewerDetail::PopButtonRepeatCompat();
        bool dec_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (dec_hovered) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
        if (dec_clicked) {
            const bool is_init = ImGui::IsItemActivated() || ImGui::IsMouseClicked(0) || ImGui::IsItemDeactivated();
            bool allow_step = false;
            if (is_init) {
                state._dec_repeat_count = 0;
                allow_step = true;
            } else if ((++state._dec_repeat_count % 2) == 0) {
                allow_step = true;
            }
            if (allow_step) {
                if (state.viewport.StepZoom(-state.viewport.button_step)) {
                    markZoomEditedDebounced();
                }
            }
        }
        DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), dec_hovered,
            "Zoom Out (-5%)\n\n*Click or hold down to step smoothly*");

        ImGui::SameLine(0.0f, r1_gap_sm);

        // 2. Zoom Slider (50% .. 250%) + 2% Mouse-Wheel Stepping
        const float pre_slider_z = state.viewport.zoom;
        float pct = state.viewport.zoom * 100.0f;
        ImGui::SetNextItemWidth(zoom_slider_w);
        if (ImGui::SliderFloat("##dv_zoom_slider", &pct, state.viewport.min_zoom * 100.0f, state.viewport.max_zoom * 100.0f, "Zoom %.0f%%")) {
            if (state.viewport.SetZoom(pct / 100.0f)) {
                state._zoom_dirty = true;
            }
        }
        zoom_slider_active = ImGui::IsItemActive();
        state._zoom_slider_dragging = zoom_slider_active;
        state._zoom_slider_rect_min = ImGui::GetItemRectMin();
        state._zoom_slider_rect_max = ImGui::GetItemRectMax();
        if (ImGui::IsItemActivated()) {
            state._slider_start_zoom = pre_slider_z;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            state._slider_start_zoom = state.viewport.zoom;
            markZoomCommitImmediate();
        }
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_ADJUST_MOUSE_WHEEL)
        {
            float wheel_z = state.viewport.zoom;
            if (ImGui::AdjustItemOnMouseWheel(&wheel_z, state.viewport.min_zoom, state.viewport.max_zoom, 0.02f, state.dynamic_cursors_enabled)) {
                if (state.viewport.SetZoom(wheel_z)) {
                    markZoomEditedDebounced();
                }
            }
        }
#else
        if (ImGui::IsItemHovered()) {
            DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_ResizeEW);
        }
#endif
        DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), ImGui::IsItemHovered(),
            "**Document Content Zoom**\n\nRoll mouse wheel (`2%`) or drag slider (`50%` to `250%`).\n*Toolbar chrome stays crisp at `1.0x`.*");

        ImGui::SameLine(0.0f, r1_gap_sm);

        // 3. [+] Repeating Zoom-In Stepper
        DocViewerDetail::PushButtonRepeatCompat(true);
        bool inc_clicked = ImGui::Button("+##dv_zoom_inc", ImVec2(r1_step_w, 0.0f));
        DocViewerDetail::PopButtonRepeatCompat();
        state._zoom_inc_rect_min = ImGui::GetItemRectMin();
        state._zoom_inc_rect_max = ImGui::GetItemRectMax();
        bool inc_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (inc_hovered) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
        if (inc_clicked) {
            const bool is_init = ImGui::IsItemActivated() || ImGui::IsMouseClicked(0) || ImGui::IsItemDeactivated();
            bool allow_step = false;
            if (is_init) {
                state._inc_repeat_count = 0;
                allow_step = true;
            } else if ((++state._inc_repeat_count % 2) == 0) {
                allow_step = true;
            }
            if (allow_step) {
                if (state.viewport.StepZoom(+state.viewport.button_step)) {
                    markZoomEditedDebounced();
                }
            }
        }
        DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), inc_hovered,
            "Zoom In (+5%)\n\n*Click or hold down to step smoothly*");

        ImGui::SameLine(0.0f, r1_gap_sm);

        // 4. [Reset / Restore] Vector Button with 1-Click A/B Undo Memory
        const float base_z = state.viewport.Clamp(state.viewport.default_zoom);
        const float prev_z = state.viewport.Clamp(state.viewport.last_zoom);
        const bool is_zoom_mod = std::fabs(state.viewport.zoom - base_z) > 0.0005f;
        const bool can_zoom_restore = !is_zoom_mod && (std::fabs(prev_z - base_z) > 0.0005f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_RESET_BUTTON) && !defined(CONTRIB_DISABLE_RESET_BUTTON)
        bool rst_clicked = ImGui::ResetButton("##dv_zoom_reset", is_zoom_mod, 0.0f, false, nullptr, can_zoom_restore);
#else
        bool rst_clicked = ImGui::Button(can_zoom_restore ? "U##dv_zoom_reset" : "R##dv_zoom_reset", ImVec2(reset_btn_w, 0.0f));
#endif
        bool rst_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (rst_hovered) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
        if (rst_clicked) {
            if (state.viewport.ToggleResetZoom()) {
                markZoomCommitImmediate();
            }
        }
        {
            char rst_tip[196];
            if (is_zoom_mod) {
                std::snprintf(rst_tip, sizeof(rst_tip), "**Reset Zoom:** Revert from **%d%%** back to **%d%%** baseline.",
                              static_cast<int>(std::round(state.viewport.zoom * 100.0f)),
                              static_cast<int>(std::round(base_z * 100.0f)));
            } else if (can_zoom_restore) {
                std::snprintf(rst_tip, sizeof(rst_tip), "**Restore Prior Zoom:** 1-click toggle back to **%d%%**.",
                              static_cast<int>(std::round(prev_z * 100.0f)));
            } else {
                std::snprintf(rst_tip, sizeof(rst_tip), "**Zoom Baseline:** Already at **%d%%**.",
                              static_cast<int>(std::round(base_z * 100.0f)));
            }
            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), rst_hovered, rst_tip);
        }

        // Optional [Fit] button sits immediately beside [Reset] on the left
        if (cfg.showFitButton) {
            ImGui::SameLine(0.0f, r1_gap_sm);
            if (ImGui::Button("Fit##dv_fit", ImVec2(r1_fit_w, 0.0f))) {
                if (cfg.onFitRequested) cfg.onFitRequested(state.viewport.zoom, cfg.userData);
            }
            bool fit_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (fit_hov) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
            char fit_tip[196];
            std::snprintf(fit_tip, sizeof(fit_tip),
                          "**Fit Window to Baseline**\n\nResizes host window proportionally to current **%d%%** zoom.",
                          static_cast<int>(std::round(state.viewport.zoom * 100.0f)));
            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), fit_hov, fit_tip);
        }
        state._zoom_suite_rect_max = ImGui::GetItemRectMax();

        // ====================================================================
        // Zone 2 (Middle, optional cfg.showTitle): Book Icon + Responsive Title
        // Clipped cleanly to remaining middle space so it never pushes Zoom
        // off the left edge or overlaps right-aligned host action buttons.
        // ====================================================================
        const float after_left_x = state._zoom_suite_rect_max.x - ImGui::GetWindowPos().x;
        const float mid_start_x  = after_left_x + r1_gap_xl;
        const float right_edge_x = ImGui::GetWindowWidth() - right_margin;
        const float mid_end_x    = right_edge_x - right_actions_w - ((right_actions_w > 0.0f) ? r1_gap_lg : 0.0f);
        const float mid_avail_w  = mid_end_x - mid_start_x;

        if (cfg.showTitle && mid_avail_w >= 28.0f * pz) {
            const std::string base_title = (cfg.title && cfg.title[0] != '\0')
                ? std::string(cfg.title)
                : (!state._auto_doc_title.empty() ? state._auto_doc_title : std::string("Documentation"));
            const std::string med_title = (cfg.medium_title && cfg.medium_title[0] != '\0')
                ? std::string(cfg.medium_title)
                : DocViewerDetail::AutoShortenTitle(base_title, 22);
            const std::string cmp_title = (cfg.compact_title && cfg.compact_title[0] != '\0')
                ? std::string(cfg.compact_title)
                : DocViewerDetail::AutoShortenTitle(med_title, 12);

            ImGui::SameLine(mid_start_x);
            const float frame_h = ImGui::GetFrameHeight();
            const float icon_sz = ImGui::GetFontSize() * 1.05f;
            const float icon_reserve = cfg.showTitleIcon ? (icon_sz + 5.0f * pz) : 0.0f;
            const bool draw_icon = cfg.showTitleIcon && (mid_avail_w > icon_reserve + 24.0f * pz);
            float text_avail_w = mid_avail_w - (draw_icon ? icon_reserve : 0.0f);

            if (draw_icon) {
                const ImVec2 icon_p = ImGui::GetCursorScreenPos();
                DocViewerDetail::DrawToolbarGlyph(
                    ImGui::GetWindowDrawList(),
                    ImVec2(icon_p.x + icon_sz * 0.5f, icon_p.y + frame_h * 0.5f),
                    icon_sz,
                    ImGui::GetColorU32(ImGuiCol_Text),
                    DocViewerDetail::ToolbarGlyph_Book);
                ImGui::Dummy(ImVec2(icon_reserve, frame_h));
                ImGui::SameLine(0.0f, 0.0f);
            }

            bool pushed_title_font = false;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
            if (ImFont* title_font = ImGui::GetFont(ImGui::ImFontRole::Title)) {
                ImGui::ImGeeCompat::PushFont(title_font);
                pushed_title_font = true;
            } else if (ImFont* bold_font = ImGui::GetFont(ImGui::ImFontRole::Bold)) {
                ImGui::ImGeeCompat::PushFont(bold_font);
                pushed_title_font = true;
            }
#endif
            const float base_w = ImGui::CalcTextSize(base_title.c_str()).x;
            const float med_w  = ImGui::CalcTextSize(med_title.c_str()).x;
            const std::string& chosen_title = (base_w <= text_avail_w) ? base_title : ((med_w <= text_avail_w) ? med_title : cmp_title);

            const ImVec2 title_p0 = ImGui::GetCursorScreenPos();
            const float title_h   = ImGui::GetTextLineHeight();
            const float title_y   = title_p0.y + std::floor((frame_h - title_h) * 0.5f + 0.5f);
            const ImVec4 clip_rect(title_p0.x, title_p0.y, title_p0.x + (std::max)(0.0f, text_avail_w), title_p0.y + frame_h + 2.0f);
            ImGui::GetWindowDrawList()->AddText(
                ImGui::GetFont(), ImGui::GetFontSize(),
                ImVec2(title_p0.x, title_y),
                ImGui::GetColorU32(ImGuiCol_Text),
                chosen_title.c_str(), nullptr, 0.0f, &clip_rect);
            const float rendered_w = (std::min)(text_avail_w, ImGui::CalcTextSize(chosen_title.c_str()).x);
            ImGui::Dummy(ImVec2((std::max)(0.0f, rendered_w), frame_h));
            if (pushed_title_font) {
                ImGui::PopFont();
            }
        }

        // ====================================================================
        // Zone 3 (Right): Optional Host Action Buttons ([PDF] [Cursor] [Pop-Out] [VR] [X])
        // ====================================================================
        if (right_actions_w > 0.0f) {
            const float min_right_x    = (ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x) + r1_gap_lg;
            const float target_right_x = right_edge_x - right_actions_w;
            ImGui::SameLine((std::max)(min_right_x, target_right_x));
            state._right_actions_rect_min = ImGui::GetCursorScreenPos();

            bool first_right_btn = true;
            auto placeRightGap = [&](float gap) {
                if (!first_right_btn) {
                    ImGui::SameLine(0.0f, gap);
                }
                first_right_btn = false;
            };

            if (has_pdf_btn) {
                placeRightGap(r1_gap_lg);
                if (ImGui::Button("PDF##dv_pdf", ImVec2(r1_pdf_w, 0.0f))) {
#if defined(IMGUI_MARKDOWN_H)
                    if (cfg.externalLinkCallback) {
                        MarkdownLinkCallbackData ld = {};
                        ld.text = "PDF";
                        ld.textLength = 3;
                        ld.link = cfg.externalPdfPath;
                        ld.linkLength = static_cast<int>(std::strlen(cfg.externalPdfPath));
                        ld.userData = cfg.userData;
                        ld.isImage = false;
                        cfg.externalLinkCallback(ld);
                    } else
#endif
                    {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
                        ImGui::OpenURL(cfg.externalPdfPath);
#endif
                    }
                }
                bool pdf_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
                if (pdf_hov) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
                DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), pdf_hov,
                    "**Open External PDF**\n\nLaunches the companion PDF manual in your system viewer.");
            }

            if (cfg.showCursorToggle) {
                placeRightGap(r1_gap_xl);
                const char* cur_tip = state.dynamic_cursors_enabled
                    ? "**Dynamic Cursors:** <pill color=#2ecc71>ACTIVE</pill>\n\nClick to switch to standard OS arrow cursor."
                    : "**Dynamic Cursors:** <pill color=#7f8c8d>DISABLED</pill>\n\nClick to enable contextual hand & resize cursors.";
                if (DocViewerDetail::ToolbarGlyphButton(
                        "##dv_cursor_toggle",
                        state.dynamic_cursors_enabled ? DocViewerDetail::ToolbarGlyph_CursorOn : DocViewerDetail::ToolbarGlyph_CursorOff,
                        state, cur_tip, ImVec2(r1_icon_w, 0.0f), !state.dynamic_cursors_enabled))
                {
                    state.dynamic_cursors_enabled = !state.dynamic_cursors_enabled;
                    if (cfg.onCursorToggled) cfg.onCursorToggled(state.dynamic_cursors_enabled, cfg.userData);
                }
            }

            if (cfg.showPopOutButton) {
                placeRightGap(r1_gap_md);
                const bool is_out = (cfg.isPoppedOut || cfg.isInVr);
                const char* pop_tip = is_out
                    ? "**Move Back Into Application**\n\nDocks this manual back inside the main viewport."
                    : "**Pop Out Window**\n\nDetaches this manual into an independent desktop OS window.";
                if (DocViewerDetail::ToolbarGlyphButton(
                        "##dv_popout",
                        is_out ? DocViewerDetail::ToolbarGlyph_PopIn : DocViewerDetail::ToolbarGlyph_PopOut,
                        state, pop_tip, ImVec2(r1_icon_w, 0.0f)))
                {
                    if (cfg.onPopOutToggled) cfg.onPopOutToggled(!is_out, cfg.userData);
                }
            }

            if (has_vr_btn) {
                placeRightGap(r1_gap_md);
                if (ImGui::Button("VR##dv_vr", ImVec2(r1_vr_w, 0.0f))) {
                    if (cfg.onVrRequested) cfg.onVrRequested(cfg.userData);
                }
                bool vr_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
                if (vr_hov) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
                DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), vr_hov,
                    "**Move Into VR**\n\nAttaches this manual window into the VR workspace.");
            }

            if (cfg.showCloseButton) {
                placeRightGap(r1_gap_lg);
                if (DocViewerDetail::ToolbarGlyphButton("##dv_close", DocViewerDetail::ToolbarGlyph_Close, state,
                                                        "**Close Manual**", ImVec2(r1_icon_w, 0.0f))) {
                    state.is_open = false;
                    if (cfg.onCloseRequested) cfg.onCloseRequested(cfg.userData);
                }
            }

            state._right_actions_rect_max = ImGui::GetItemRectMax();
        }
    }

    // ========================================================================
    // B. HEADER CHROME ROW 2 (TOC Section Jump + Invariant Opacity & Theme)
    // ========================================================================
    if (cfg.showHeaderRow2) {
        const float r2_scale = cfg.scaleRow2WithZoom
            ? ((pz == 1.0f) ? state.viewport.zoom : ImClamp(pz * state.viewport.zoom, 0.35f, 3.50f))
            : pz;
        ImGui::ImGeeCompat::SetWindowFontScale(r2_scale);

        static const char* const kThemeNames[DocumentViewerTheme_COUNT] = {
            "Charcoal (Default)",
            "Rusty (Bronze)",
            "ImGui Dark",
            "ImGui Classic",
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
            "Paper Light"
#else
            "ImGui Light"
#endif
        };

        const char* toggle_label = cfg.isPoppedOut ? "Custom##dv_trans" : "Glass##dv_trans";
        const char* opac_label   = cfg.isPoppedOut ? "Saturation:" : "Opacity:";
        const float section_gap  = 10.0f * r2_scale;
        const float opac_slider_w = 88.0f * r2_scale;
        float max_theme_label_w = 0.0f;
        for (int ti = 0; ti < DocumentViewerTheme_COUNT; ++ti) {
            const float tw = ImGui::CalcTextSize(kThemeNames[ti]).x;
            if (tw > max_theme_label_w) max_theme_label_w = tw;
        }
        const ImGuiStyle& r2_st   = ImGui::GetStyle();
        const float theme_combo_w = std::ceil(max_theme_label_w + r2_st.FramePadding.x * 2.0f + ImGui::GetFrameHeight() + 6.0f * r2_scale);

        const float r2_icon_w          = std::floor(24.0f * r2_scale + 0.5f);
        const float r2_gap_sm          = std::floor(3.0f * r2_scale + 0.5f);
        const float r2_gap_md          = std::floor(4.0f * r2_scale + 0.5f);
        const bool  r2_fallback_actions = !cfg.showHeaderRow1;
        const bool  has_r2_pdf          = r2_fallback_actions && (cfg.externalPdfPath && cfg.externalPdfPath[0] != '\0');
        const bool  has_r2_reload_right = r2_fallback_actions && cfg.showReloadButton;
        const bool  has_r2_reload_left  = !r2_fallback_actions && cfg.showReloadButton;
        const float r2_pdf_w            = has_r2_pdf ? (std::max)(34.0f * r2_scale, ImGui::CalcTextSize("PDF").x + r2_st.FramePadding.x * 2.0f) : 0.0f;

        float right_r2_w = 0.0f;
        if (cfg.showOpacityControls) {
            const float toggle_w = DocViewerDetail::CalcExpectedToggleWidth(toggle_label);
            right_r2_w += toggle_w;
            if (state.transparent_hud) {
                const float opac_lbl_w = ImGui::CalcTextSize(opac_label).x;
                right_r2_w += opac_lbl_w + 4.0f * r2_scale + opac_slider_w + section_gap;
            }
        }
        if (cfg.showThemePicker) {
            if (right_r2_w > 0.0f) right_r2_w += section_gap;
            const float theme_lbl_w = ImGui::CalcTextSize("Theme:").x;
            right_r2_w += theme_lbl_w + 4.0f * r2_scale + theme_combo_w;
        }
        if (has_r2_reload_right) {
            if (right_r2_w > 0.0f) right_r2_w += section_gap;
            right_r2_w += r2_icon_w;
        }
        if (has_r2_pdf) {
            if (right_r2_w > 0.0f) right_r2_w += (has_r2_reload_right ? r2_gap_md : section_gap);
            right_r2_w += r2_pdf_w;
        }

        // 1. Left: Section Jump TOC SelectPulldown (+ 1-click Scroll Reset + Find + optional left Reload button)
        ImGui::AlignTextToFramePadding();
        const bool show_sec_lbl = (win_w > 620.0f * r2_scale);
        if (show_sec_lbl) {
            ImGui::TextDisabled("Section:");
            ImGui::SameLine(0.0f, 4.0f * r2_scale);
        }

        const float scroll_rst_reserve = cfg.showScrollResetButton ? (ImGui::GetFrameHeight() + r2_gap_sm) : 0.0f;
        const float search_reserve     = cfg.showSearchButton ? (r2_icon_w + r2_gap_md) : 0.0f;
        const float reload_reserve     = has_r2_reload_left ? (r2_icon_w + r2_gap_md) : 0.0f;
        const float max_toc_avail = ImGui::GetWindowWidth() - ImGui::GetCursorPosX() - right_r2_w - right_margin - scroll_rst_reserve - search_reserve - reload_reserve - 12.0f * r2_scale;
        const float toc_min_w = 95.0f * r2_scale;
        const float toc_w = ImClamp(cfg.tocWidth * r2_scale, toc_min_w, (std::max)(toc_min_w, max_toc_avail));

        if (!state.toc.empty()) {
            std::vector<std::string> toc_labels;
            toc_labels.reserve(state.toc.size());
            for (size_t i = 0; i < state.toc.size(); ++i) {
                toc_labels.push_back(state.toc[i].display_label);
            }
            int sel = ImClamp(state.active_toc_index, 0, static_cast<int>(state.toc.size()) - 1);
            bool jumped = false;
#if defined(IMGUI_POPUP_MENUS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_POPUP_MENUS) && !defined(CONTRIB_DISABLE_POPUP_MENUS)
            jumped = ImGui::SelectPulldown("##dv_toc_jump", &sel, toc_labels, nullptr, toc_w);
#else
            std::vector<const char*> ptrs;
            ptrs.reserve(toc_labels.size());
            for (size_t i = 0; i < toc_labels.size(); ++i) ptrs.push_back(toc_labels[i].c_str());
            ImGui::SetNextItemWidth(toc_w);
            jumped = ImGui::Combo("##dv_toc_jump", &sel, ptrs.data(), static_cast<int>(ptrs.size()));
#endif
            if (jumped) {
                JumpToDocumentHeading(state, sel);
            }
            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), ImGui::IsItemHovered(),
                "**Jump to Section**\n\nClick to open Table of Contents, then click or spin mouse wheel to jump.");
        } else {
            ImGui::TextDisabled("No sections");
        }

        if (cfg.showScrollResetButton) {
            ImGui::SameLine(0.0f, r2_gap_sm);
            const bool is_scrolled = (state.last_scroll_y > 4.0f);
            const bool can_restore = !is_scrolled && (state.saved_scroll_y > 4.0f);
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(IMGEE_DISABLE_RESET_BUTTON) && !defined(CONTRIB_DISABLE_RESET_BUTTON)
            bool scroll_rst_clicked = ImGui::ResetButton("##dv_scroll_reset", is_scrolled, 0.0f, false, nullptr, can_restore);
#else
            const float fh = ImGui::GetFrameHeight();
            const bool actionable = (is_scrolled || can_restore);
            if (!actionable) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, style.Alpha * 0.45f);
            bool scroll_rst_clicked = ImGui::Button(can_restore ? "U##dv_scroll_reset" : "R##dv_scroll_reset", ImVec2(fh, fh)) && actionable;
            if (!actionable) ImGui::PopStyleVar();
#endif
            bool scroll_rst_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (scroll_rst_hov && (is_scrolled || can_restore)) {
                DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
            }
            if (scroll_rst_clicked) {
                (void)ToggleDocumentScrollReset(state);
            }
            const char* scroll_rst_tip = is_scrolled
                ? "**Jump to Top:** Scroll back to the start of the document (saves your current reading spot)."
                : (can_restore
                    ? "**Return to Reading Spot:** 1-click jump back to your previous scroll position."
                    : "**At Top of Document**");
            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), scroll_rst_hov, scroll_rst_tip);
        }

        if (cfg.showSearchButton) {
            ImGui::SameLine(0.0f, r2_gap_md);
            const bool dv_is_macos = (ImGui::GetCurrentContext() != nullptr)
                ? ImGui::GetIO().ConfigMacOSXBehaviors
#if defined(__APPLE__)
                : true;
#else
                : false;
#endif
            const char* find_tip = state.search_open
                ? "**Close Find Bar**\n\nHides search bar and clears highlights (preserves query text)."
                : (cfg.enableSearchShortcut
                    ? (dv_is_macos
                        ? "**Find in Document** (`Cmd+F`)\n\nSearch headings, prose, code blocks, tables, and styled tags."
                        : "**Find in Document** (`Ctrl+F`)\n\nSearch headings, prose, code blocks, tables, and styled tags.")
                    : "**Find in Document**\n\nSearch headings, prose, code blocks, tables, and styled tags.");
            if (DocViewerDetail::ToolbarGlyphButton("##dv_search_toggle", DocViewerDetail::ToolbarGlyph_Search, state,
                                                    find_tip, ImVec2(r2_icon_w, 0.0f), false, state.search_open)) {
                if (state.search_open) {
                    CloseDocumentSearch(state);
                } else {
                    OpenDocumentSearch(state);
                }
            }
        }

        if (has_r2_reload_left) {
            ImGui::SameLine(0.0f, r2_gap_md);
            if (DocViewerDetail::ToolbarGlyphButton("##dv_reload", DocViewerDetail::ToolbarGlyph_Reload, state,
                                                    "**Reload Document**\n\nRe-reads Markdown source and refreshes images.",
                                                    ImVec2(r2_icon_w, 0.0f))) {
                state.InvalidateTocCache();
                if (cfg.onReloadRequested) cfg.onReloadRequested(cfg.userData);
            }
        }

        // 2. Right: Zero-Shift Opacity/Saturation + Transparent/Custom Toggle + Theme Picker
        if (right_r2_w > 0.0f) {
            const float min_r2_x = ImGui::GetCursorPosX() + ImGui::GetFrameHeight() * 0.2f;
            ImGui::SameLine();
            const float after_toc_x = ImGui::GetCursorPosX();
            const float r2_target_x = ImGui::GetWindowWidth() - right_r2_w - right_margin;
            ImGui::SameLine((std::max)((std::max)(min_r2_x, after_toc_x), r2_target_x));

            if (cfg.showOpacityControls) {
                // Render Opacity/Saturation TO THE LEFT of the toggle so the toggle & Theme never shift!
                if (state.transparent_hud) {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(opac_label);
                    ImGui::SameLine(0.0f, 4.0f * r2_scale);
                    ImGui::SetNextItemWidth(opac_slider_w);
                    bool opac_changed = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_PERCENT_SLIDER)
                    opac_changed = ImGui::PercentSliderWithReset(
                        cfg.isPoppedOut ? "##dv_saturation" : "##dv_opacity",
                        &state.window_opacity, 0.95f, 0.10f, 1.00f, "%.0f%%", 0, 0.02f, nullptr, &state.prev_window_opacity);
#else
                    float op_pct = state.window_opacity * 100.0f;
                    if (ImGui::SliderFloat("##dv_opacity", &op_pct, 10.0f, 100.0f, "%.0f%%")) {
                        state.window_opacity = op_pct / 100.0f;
                        opac_changed = true;
                    }
#endif
                    if (opac_changed) {
                        ImGuiStyle& st = ImGui::GetStyle();
                        st.Colors[ImGuiCol_WindowBg].w = state.window_opacity;
                        st.Colors[ImGuiCol_Border].w   = (std::min)(1.0f, state.window_opacity * 0.8f + 0.2f);
                        if (cfg.onOpacityChanged) cfg.onOpacityChanged(state.window_opacity, cfg.userData);
                    }
                    {
                        char op_tip[240];
                        if (cfg.isPoppedOut) {
                            std::snprintf(op_tip, sizeof(op_tip),
                                "**Desktop Window Saturation**\n\nDrag or spin mouse wheel to tune backdrop contrast (**%.0f%%**).",
                                state.window_opacity * 100.0f);
                        } else {
                            std::snprintf(op_tip, sizeof(op_tip),
                                "**Continuous Backdrop Opacity**\n\nDrag or spin mouse wheel to tune glass transparency (**%.0f%%**).",
                                state.window_opacity * 100.0f);
                        }
                        DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), ImGui::IsItemHovered(), op_tip);
                    }
                    ImGui::SameLine(0.0f, section_gap);
                }

                const char* off_tip = cfg.isPoppedOut
                    ? "Custom HUD: <pill color=#7f8c8d>OFF</pill>\n\nStandard opaque window styling. Click to enable saturation control."
                    : "Glass: <pill color=#7f8c8d>OFF</pill>\n\nOpaque window background. Click to enable translucent glass opacity.";
                const char* on_tip = cfg.isPoppedOut
                    ? "Custom HUD: <pill color=#2ecc71>ON</pill>\n\nContinuous backdrop saturation active. Click to restore opaque background."
                    : "Glass: <pill color=#2ecc71>ON</pill>\n\nTranslucent glass backdrop active. Click to restore opaque background.";
                const char* toggle_tips[2] = { off_tip, on_tip };

                bool trans_toggled = false;
#if defined(IMGUI_TOGGLE_BUTTONS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_TOGGLE_BUTTONS) && !defined(CONTRIB_DISABLE_TOGGLE_BUTTONS)
                trans_toggled = ImGui::ToggleButton(
                    toggle_label, &state.transparent_hud, ImVec2(0.0f, 0.0f), toggle_tips, true,
                    state.dynamic_cursors_enabled ? ImGuiMouseCursor_Hand : ImGuiMouseCursor_None);
#else
                (void)toggle_tips;
                trans_toggled = ImGui::Checkbox(toggle_label, &state.transparent_hud);
#endif
                if (trans_toggled) {
                    ApplyDocumentViewerTheme(state.theme_index, state.transparent_hud, state.window_opacity);
                    if (cfg.onTransparencyToggled) cfg.onTransparencyToggled(state.transparent_hud, cfg.userData);
                }

                if (cfg.showThemePicker) {
                    ImGui::SameLine(0.0f, section_gap);
                }
            }

            if (cfg.showThemePicker) {
                static const char* const kThemeTips[DocumentViewerTheme_COUNT] = {
                    "**Charcoal (Default)**\nSleek modern slate and graphite studio palette.",
                    "**Rusty (Bronze)**\nWarm low-glare bronze and terracotta palette.",
                    "**ImGui Dark**\nStock Dear ImGui dark color scheme.",
                    "**ImGui Classic**\nClassic Dear ImGui indigo color scheme.",
#if defined(IMGUI_STYLES_H) && !defined(IMGEE_DISABLE_THEMES) && !defined(CONTRIB_DISABLE_THEMES)
                    "**Paper Light**\nClean, high-contrast publication light color scheme."
#else
                    "**ImGui Light**\nHigh-contrast daytime light color scheme."
#endif
                };

                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted("Theme:");
                ImGui::SameLine(0.0f, 4.0f * r2_scale);
                ImGui::SetNextItemWidth(theme_combo_w);
                state.theme_index = ImClamp(state.theme_index, 0, DocumentViewerTheme_COUNT - 1);
                bool theme_changed = false;
#if defined(IMGUI_MOUSE_WHEEL_CONTROLS_H) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_CONTROLS) && !defined(CONTRIB_DISABLE_MOUSE_WHEEL_COMBO)
                theme_changed = ImGui::MouseWheelCombo(
                    "##dv_theme", &state.theme_index, kThemeNames, DocumentViewerTheme_COUNT, -1, true, kThemeTips,
                    state.dynamic_cursors_enabled ? ImGuiMouseCursor_Hand : ImGuiMouseCursor_None,
                    state.dynamic_cursors_enabled ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_None);
#else
                (void)kThemeTips;
                theme_changed = ImGui::Combo("##dv_theme", &state.theme_index, kThemeNames, DocumentViewerTheme_COUNT);
#endif
                if (theme_changed) {
                    ApplyDocumentViewerTheme(state.theme_index, state.transparent_hud, state.window_opacity);
                    if (cfg.onThemeChanged) cfg.onThemeChanged(state.theme_index, cfg.userData);
                }
                DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), ImGui::IsItemHovered(),
                    "**Color Theme Preset**\n\nClick dropdown or roll mouse wheel to cycle palettes while preserving opacity.");
            }

            // Right-aligned [Reload] & [PDF] fallback when Row 1 is delegated to WindowChrome (!cfg.showHeaderRow1)
            bool r2_right_placed = cfg.showOpacityControls || cfg.showThemePicker;
            if (has_r2_reload_right) {
                if (r2_right_placed) {
                    ImGui::SameLine(0.0f, section_gap);
                }
                if (DocViewerDetail::ToolbarGlyphButton("##dv_reload", DocViewerDetail::ToolbarGlyph_Reload, state,
                                                        "**Reload Document**\n\nRe-reads Markdown source and refreshes images.",
                                                        ImVec2(r2_icon_w, 0.0f))) {
                    state.InvalidateTocCache();
                    if (cfg.onReloadRequested) cfg.onReloadRequested(cfg.userData);
                }
                r2_right_placed = true;
            }
            if (has_r2_pdf) {
                if (r2_right_placed) {
                    ImGui::SameLine(0.0f, has_r2_reload_right ? r2_gap_md : section_gap);
                }
                if (ImGui::Button("PDF##dv_pdf", ImVec2(r2_pdf_w, 0.0f))) {
#if defined(IMGUI_MARKDOWN_H)
                    if (cfg.externalLinkCallback) {
                        MarkdownLinkCallbackData ld = {};
                        ld.text = "PDF";
                        ld.textLength = 3;
                        ld.link = cfg.externalPdfPath;
                        ld.linkLength = static_cast<int>(std::strlen(cfg.externalPdfPath));
                        ld.userData = cfg.userData;
                        ld.isImage = false;
                        cfg.externalLinkCallback(ld);
                    } else
#endif
                    {
#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
                        ImGui::OpenURL(cfg.externalPdfPath);
#endif
                    }
                }
                const bool pdf_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
                if (pdf_hov) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
                DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), pdf_hov,
                    "**Open External PDF**\n\nLaunches the companion PDF manual in your system viewer.");
            }
        }
    }

    // ========================================================================
    // B2. COLLAPSIBLE FIND-IN-DOCUMENT BAR (v1.2.0, Scaled With Parent Zoom)
    // ========================================================================
    if (state.search_open) {
        ImGui::ImGeeCompat::SetWindowFontScale(pz);
        const float bar_avail_w = ImGui::GetContentRegionAvail().x;
        const float counter_w   = (std::max)(58.0f * pz, ImGui::CalcTextSize("999 / 999").x + 10.0f * pz);
        const float step_btn_w  = std::floor(24.0f * pz + 0.5f);
        const float case_btn_w  = (std::max)(28.0f * pz, ImGui::CalcTextSize("Aa").x + 10.0f * pz);
        const float close_btn_w = std::floor(24.0f * pz + 0.5f);
        const float f_gap_2     = std::floor(2.0f * pz + 0.5f);
        const float f_gap_4     = std::floor(4.0f * pz + 0.5f);
        const float f_gap_6     = std::floor(6.0f * pz + 0.5f);
        const float f_gap_8     = std::floor(8.0f * pz + 0.5f);
        const float controls_w  = counter_w + f_gap_6 + f_gap_4 + step_btn_w + f_gap_2 + step_btn_w + f_gap_6 + case_btn_w + f_gap_4 + close_btn_w;
        const float input_w     = ImClamp(bar_avail_w - controls_w - f_gap_8, 96.0f * pz, 340.0f * pz);

        const bool just_opened_focus = state.search_focus_requested;
        if (just_opened_focus) {
            ImGui::SetKeyboardFocusHere();
            state.search_focus_requested = false;
        }
        ImGui::SetNextItemWidth(input_w);
        const ImGuiInputTextFlags input_flags =
            ImGuiInputTextFlags_EnterReturnsTrue |
            (just_opened_focus ? ImGuiInputTextFlags_AutoSelectAll : 0);
        const bool enter_pressed = ImGui::InputTextWithHint(
            "##dv_search_input", "Find in document...",
            state.search_query, sizeof(state.search_query), input_flags);
        if (ImGui::IsItemHovered()) {
            DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_TextInput);
        }

        // Detect live query or case-sensitivity edits before handling Enter
        const bool query_edited = (state._search_last_query != state.search_query);
        if (query_edited) {
            state._search_last_query    = state.search_query;
            state.search_active_index   = 0;
            state.search_pending_scroll = (state.search_query[0] != '\0');
        }

        if (enter_pressed) {
            if (!query_edited && state.search_query[0] != '\0' && state.search_match_count > 0) {
                const bool shift_held = ImGui::GetIO().KeyShift;
                StepDocumentSearchMatch(state, shift_held ? -1 : +1);
            }
            // Keep focus in InputText so rapid Enter / Shift+Enter stepping stays smooth
            // without releasing host keyboard focus (Esc or clicking outside deactivates cleanly)
            ImGui::SetKeyboardFocusHere(-1);
        }

        // Helper for Natural List Order mouse-wheel stepping (wheel DOWN = +1, UP = -1)
        auto handleSearchWheel = [&](bool hovered) {
            if (!hovered || state.search_match_count <= 0) return;
            const float wheel = ImGui::GetIO().MouseWheel;
            if (wheel < 0.0f) {
                StepDocumentSearchMatch(state, +1);
            } else if (wheel > 0.0f) {
                StepDocumentSearchMatch(state, -1);
            }
        };

        // Match counter readout [ 3 / 12 ] with Natural List Order wheel stepping
        ImGui::SameLine(0.0f, f_gap_6);
        {
            char count_buf[32];
            const bool has_query = (state.search_query[0] != '\0');
            if (!has_query) {
                std::snprintf(count_buf, sizeof(count_buf), "--");
            } else if (state.search_match_count <= 0) {
                std::snprintf(count_buf, sizeof(count_buf), "0 / 0");
            } else {
                const int display_idx = ImClamp(state.search_active_index, 0, state.search_match_count - 1) + 1;
                std::snprintf(count_buf, sizeof(count_buf), "%d / %d", display_idx, state.search_match_count);
            }

            const float fh = ImGui::GetFrameHeight();
            const ImVec2 c_pos = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##dv_search_counter", ImVec2(counter_w, fh));
            const bool cnt_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (cnt_hov && state.search_match_count > 1) {
                DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_ResizeNS);
            }
            handleSearchWheel(cnt_hov);

            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 c_max(c_pos.x + counter_w, c_pos.y + fh);
            const ImU32 bg_col = ImGui::GetColorU32(cnt_hov && state.search_match_count > 0 ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg);
            dl->AddRectFilled(c_pos, c_max, bg_col, ImGui::GetStyle().FrameRounding);

            ImU32 txt_col = ImGui::GetColorU32(ImGuiCol_Text);
            if (!has_query) {
                txt_col = ImGui::GetColorU32(ImGuiCol_TextDisabled);
            } else if (state.search_match_count <= 0) {
                const ImVec4 win_bg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                const bool is_light = (win_bg.x * 0.299f + win_bg.y * 0.587f + win_bg.z * 0.114f) > 0.55f;
                txt_col = is_light ? IM_COL32(190, 48, 48, 255) : IM_COL32(235, 110, 105, 255);
            }
            const ImVec2 txt_sz = ImGui::CalcTextSize(count_buf);
            dl->AddText(ImVec2(c_pos.x + (counter_w - txt_sz.x) * 0.5f, c_pos.y + (fh - txt_sz.y) * 0.5f), txt_col, count_buf);

            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), cnt_hov,
                "**Match Counter**\n\nRoll mouse wheel down for next match, up for previous.");
        }

        // Previous Match [caret-up] & Next Match [caret-down] repeating steppers
        const bool has_matches = (state.search_match_count > 0);
        ImGui::SameLine(0.0f, f_gap_4);
        DocViewerDetail::PushButtonRepeatCompat(true);
        if (DocViewerDetail::ToolbarGlyphButton("##dv_search_prev", DocViewerDetail::ToolbarGlyph_CaretUp, state,
                                                "**Previous Match** (`Shift+Enter`)\n\nClick or roll mouse wheel to step through matches.",
                                                ImVec2(step_btn_w, 0.0f), !has_matches)) {
            if (has_matches) StepDocumentSearchMatch(state, -1);
        }
        {
            const bool prev_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (prev_hov && has_matches && ImGui::GetIO().MouseWheel != 0.0f) {
                DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_ResizeNS);
            }
            handleSearchWheel(prev_hov);
        }

        ImGui::SameLine(0.0f, f_gap_2);
        if (DocViewerDetail::ToolbarGlyphButton("##dv_search_next", DocViewerDetail::ToolbarGlyph_CaretDown, state,
                                                "**Next Match** (`Enter`)\n\nClick or roll mouse wheel to step through matches.",
                                                ImVec2(step_btn_w, 0.0f), !has_matches)) {
            if (has_matches) StepDocumentSearchMatch(state, +1);
        }
        {
            const bool next_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (next_hov && has_matches && ImGui::GetIO().MouseWheel != 0.0f) {
                DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_ResizeNS);
            }
            handleSearchWheel(next_hov);
        }
        DocViewerDetail::PopButtonRepeatCompat();

        // [Aa] Case-sensitivity toggle
        ImGui::SameLine(0.0f, f_gap_6);
        // Push and pop from one snapshot: the click flips search_case_sensitive between them, so testing it
        // again for the pop would pop one too many (OFF -> ON) or leak the push (ON -> OFF).
        const bool case_highlighted = state.search_case_sensitive;
        if (case_highlighted) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (ImGui::Button("Aa##dv_search_case", ImVec2(case_btn_w, 0.0f))) {
            state.search_case_sensitive = !state.search_case_sensitive;
        }
        if (case_highlighted) {
            ImGui::PopStyleColor();
        }
        {
            const bool case_hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (case_hov) DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
            DocViewerDetail::ShowDelayedTip(DocViewerDetail::GetItemIDCompat(), case_hov,
                state.search_case_sensitive
                    ? "**Match Case:** ON\n\nClick to switch to case-insensitive search."
                    : "**Match Case:** OFF\n\nClick to enable case-sensitive search.");
        }
        if (state._search_last_case_sensitive != state.search_case_sensitive) {
            state._search_last_case_sensitive = state.search_case_sensitive;
            state.search_active_index         = 0;
            state.search_pending_scroll       = (state.search_query[0] != '\0');
        }

        // [X] Close Find bar (preserves query text, clears highlights)
        ImGui::SameLine(0.0f, f_gap_4);
        if (DocViewerDetail::ToolbarGlyphButton("##dv_search_close", DocViewerDetail::ToolbarGlyph_Close, state,
                                                "**Close Find Bar**\n\nHides search bar and clears highlights (preserves query text).",
                                                ImVec2(close_btn_w, 0.0f))) {
            CloseDocumentSearch(state);
        }
    }

    if (cfg.showHeaderRow1 || cfg.showHeaderRow2 || state.search_open) {
        ImGui::ImGeeCompat::SetWindowFontScale(pz);
        ImGui::Separator();
    }

    // ========================================================================
    // C. Nx ZOOMED MARKDOWN VIEWPORT BODY (Composed With Parent Zoom)
    // ========================================================================
    float footer_reserve_h = 0.0f;
    const float footer_gap_y = std::floor(4.0f * pz + 0.5f);
    float footer_content_h = 0.0f;
    if (cfg.showFooter) {
        ImGui::ImGeeCompat::SetWindowFontScale(pz);
        float footer_text_h = ImGui::GetTextLineHeight();
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* sm = ImGui::GetFont(ImGui::ImFontRole::Small)) {
            ImGui::ImGeeCompat::PushFont(sm);
            footer_text_h = ImGui::GetTextLineHeight();
            ImGui::PopFont();
        }
#endif
        footer_content_h = cfg.showFooterCloseButton ? ImGui::GetFrameHeight() : footer_text_h;
        footer_reserve_h = footer_gap_y + 1.0f + footer_gap_y + footer_content_h;
    }

    const ImVec2 body_size(0.0f, (footer_reserve_h > 0.0f) ? -footer_reserve_h : 0.0f);

#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
    state.viewport.preserve_scroll_on_zoom = false; // DocumentViewer owns exact heading/chunk anchoring
    const bool body_visible = ImGui::BeginZoomedViewport(
        "##dv_markdown_body", state.viewport, body_size, ImGuiWindowFlags_AlwaysVerticalScrollbar, pz);
    if (state.viewport._zoom_changed_this_frame) {
        markZoomEditedDebounced();
    }
#else
    const ImVec2 eff_body_pad = (pz == 1.0f)
        ? state.viewport.content_padding
        : ImVec2(std::floor(state.viewport.content_padding.x * pz + 0.5f),
                 std::floor(state.viewport.content_padding.y * pz + 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, eff_body_pad);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    const bool body_visible = ImGui::BeginChild(
        "##dv_markdown_body", body_size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_AlwaysVerticalScrollbar);
#else
    const bool body_visible = ImGui::BeginChild(
        "##dv_markdown_body", body_size, false, ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_AlwaysVerticalScrollbar);
#endif
    const float fallback_body_zoom = (pz == 1.0f)
        ? state.viewport.zoom
        : ImClamp(pz * state.viewport.zoom, 0.35f, 3.50f);
    ImGui::ImGeeCompat::SetWindowFontScale(fallback_body_zoom);
#endif

    if (body_visible) {
        ImGuiWindow* vp_win = ImGui::GetCurrentWindow();
        const float top_pad_y = vp_win ? vp_win->WindowPadding.y : 14.0f;

        bool applied_raw_scroll = false;
        if (state.pending_raw_scroll_y >= 0.0f) {
            const float raw_target_y = (std::max)(0.0f, state.pending_raw_scroll_y);
            ImGui::SetScrollY(raw_target_y);
            state.last_scroll_y = raw_target_y;
            state.pending_raw_scroll_y = -1.0f;
            state._scroll_anchor.Clear();
            state._scroll_anchor_applied_y = -1.0f;
            applied_raw_scroll = true;
        }

        bool applied_anchor_scroll = false;
        float applied_anchor_y     = 0.0f;
        float applied_anchor_max_y = 0.0f;

#if defined(IMGUI_MARKDOWN_EXT_H) && !defined(IMGEE_DISABLE_MARKDOWN) && !defined(CONTRIB_DISABLE_MARKDOWN)
        // Helpers for zoom- & resize-invariant heading/chunk scroll anchoring
        auto captureScrollAnchor = [&](float src_scroll_y, float src_scroll_max_y) -> DocumentScrollAnchor {
            DocumentScrollAnchor a;
            if (src_scroll_y <= 2.0f) {
                a.mode = DocumentScrollAnchor::Top;
                return a;
            }
            if (src_scroll_max_y > 4.0f && src_scroll_y >= src_scroll_max_y - 4.0f) {
                a.mode = DocumentScrollAnchor::Bottom;
                return a;
            }
            const float anchor_y = src_scroll_y + top_pad_y;
            const float total_y  = (state._measured_total_content_y > top_pad_y)
                ? state._measured_total_content_y
                : (src_scroll_max_y + ImGui::GetWindowHeight());

            // Primary: TOC-interval anchor (highest precision)
            int best_toc = -1;
            for (size_t ti = 0; ti < state.toc.size(); ++ti) {
                if (state.toc[ti].content_y >= 0.0f && state.toc[ti].content_y <= anchor_y + 0.5f) {
                    best_toc = static_cast<int>(ti);
                }
            }
            if (best_toc >= 0) {
                const float start_y = state.toc[static_cast<size_t>(best_toc)].content_y;
                float end_y = -1.0f;
                for (size_t tj = static_cast<size_t>(best_toc) + 1; tj < state.toc.size(); ++tj) {
                    if (state.toc[tj].content_y > start_y + 0.5f) {
                        end_y = state.toc[tj].content_y;
                        break;
                    }
                }
                if (end_y < 0.0f) {
                    end_y = (total_y > start_y + 1.0f) ? total_y : (start_y + 1.0f);
                }
                a.mode    = DocumentScrollAnchor::TocInterval;
                a.toc_idx = best_toc;
                a.frac    = ImClamp((anchor_y - start_y) / (std::max)(1.0f, end_y - start_y), 0.0f, 1.0f);
                return a;
            }

            // Secondary: Chunk-interval fallback (headingless docs or before first heading)
            if (!state._chunks.empty()) {
                float cur_y = top_pad_y;
                for (size_t ci = 0; ci < state._chunks.size(); ++ci) {
                    const DocumentViewerChunk& ch = state._chunks[ci];
                    const float ch_h = (ci + 1 == state._chunks.size() && ch.measured_extent_h > 0.0f)
                        ? ch.measured_extent_h
                        : ch.measured_h;
                    if (ch_h > 0.0f && (anchor_y <= cur_y + ch_h + 0.5f || ci + 1 == state._chunks.size())) {
                        a.mode      = DocumentScrollAnchor::ChunkInterval;
                        a.chunk_idx = static_cast<int>(ci);
                        a.frac      = ImClamp((anchor_y - cur_y) / (std::max)(1.0f, ch_h), 0.0f, 1.0f);
                        return a;
                    }
                    cur_y += ch_h;
                }
            }

            // Tertiary: Proportional fallback
            const float denom = (src_scroll_max_y > 4.0f) ? src_scroll_max_y : (std::max)(1.0f, total_y);
            a.mode = DocumentScrollAnchor::Proportional;
            a.frac = ImClamp(src_scroll_y / denom, 0.0f, 1.0f);
            return a;
        };

        auto resolveScrollAnchor = [&](const DocumentScrollAnchor& a, float new_total_y, float new_max_scroll) -> float {
            switch (a.mode) {
                case DocumentScrollAnchor::Top:
                    return 0.0f;
                case DocumentScrollAnchor::Bottom:
                    return new_max_scroll;
                case DocumentScrollAnchor::TocInterval: {
                    if (a.toc_idx >= 0 && static_cast<size_t>(a.toc_idx) < state.toc.size()) {
                        const float start_y = state.toc[static_cast<size_t>(a.toc_idx)].content_y;
                        if (start_y >= 0.0f) {
                            float end_y = -1.0f;
                            for (size_t tj = static_cast<size_t>(a.toc_idx) + 1; tj < state.toc.size(); ++tj) {
                                if (state.toc[tj].content_y > start_y + 0.5f) {
                                    end_y = state.toc[tj].content_y;
                                    break;
                                }
                            }
                            if (end_y < 0.0f) {
                                end_y = (new_total_y > start_y + 1.0f) ? new_total_y : (start_y + 1.0f);
                            }
                            const float new_anchor_y = start_y + a.frac * (std::max)(0.0f, end_y - start_y);
                            return ImClamp(new_anchor_y - top_pad_y, 0.0f, new_max_scroll);
                        }
                    }
                    return ImClamp(a.frac * new_max_scroll, 0.0f, new_max_scroll);
                }
                case DocumentScrollAnchor::ChunkInterval: {
                    if (a.chunk_idx >= 0 && static_cast<size_t>(a.chunk_idx) < state._chunks.size()) {
                        float cur_y = top_pad_y;
                        for (size_t ci = 0; ci < static_cast<size_t>(a.chunk_idx); ++ci) {
                            cur_y += state._chunks[ci].measured_h;
                        }
                        const DocumentViewerChunk& ch = state._chunks[static_cast<size_t>(a.chunk_idx)];
                        const float ch_h = (static_cast<size_t>(a.chunk_idx) + 1 == state._chunks.size() && ch.measured_extent_h > 0.0f)
                            ? ch.measured_extent_h
                            : ch.measured_h;
                        const float new_anchor_y = cur_y + a.frac * (std::max)(0.0f, ch_h);
                        return ImClamp(new_anchor_y - top_pad_y, 0.0f, new_max_scroll);
                    }
                    return ImClamp(a.frac * new_max_scroll, 0.0f, new_max_scroll);
                }
                case DocumentScrollAnchor::Proportional:
                    return ImClamp(a.frac * new_max_scroll, 0.0f, new_max_scroll);
                default:
                    return ImGui::GetScrollY();
            }
        };
        const MarkdownConfig* base_md = cfg.markdownConfig ? cfg.markdownConfig : ImGui::GetDefaultMarkdownConfig();
        MarkdownConfig md_cfg = base_md ? *base_md : MarkdownConfig();
        if (cfg.baseDir && cfg.baseDir[0] != '\0') {
            md_cfg.baseDir = cfg.baseDir;
        }
        if (!md_cfg.imageCallback) {
            md_cfg.imageCallback = &ImGui::MarkdownImageService::DefaultMarkdownImageCallback;
        }
        md_cfg.enableImageLightbox = cfg.enableImageLightbox;
        md_cfg.showImageCaptions   = cfg.showImageCaptions;
        md_cfg.enableTableTooltips = cfg.enableTableTooltips;
        md_cfg.wrapWidth           = 0.0f;

        // Wire semantic font roles automatically if caller did not populate MarkdownConfig fonts
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (!md_cfg.h1Font)         md_cfg.h1Font         = ImGui::GetFont(ImGui::ImFontRole::Heading1);
        if (!md_cfg.h2Font)         md_cfg.h2Font         = ImGui::GetFont(ImGui::ImFontRole::Heading2);
        if (!md_cfg.h3Font)         md_cfg.h3Font         = ImGui::GetFont(ImGui::ImFontRole::Heading3);
        if (!md_cfg.boldFont)       md_cfg.boldFont       = ImGui::GetFont(ImGui::ImFontRole::Bold);
        if (!md_cfg.italicFont)     md_cfg.italicFont     = ImGui::GetFont(ImGui::ImFontRole::Italic);
        if (!md_cfg.boldItalicFont) md_cfg.boldItalicFont = ImGui::GetFont(ImGui::ImFontRole::BoldItalic);
        if (!md_cfg.monoFont)       md_cfg.monoFont       = ImGui::GetFont(ImGui::ImFontRole::Monospace);
        if (!md_cfg.regularFont)    md_cfg.regularFont    = ImGui::GetFont(ImGui::ImFontRole::Regular);
#endif

        // Preprocess Markdown once per content change and split into section chunks
        const bool gt_is_emphasis = (md_cfg.emphasisChars && std::strchr(md_cfg.emphasisChars, '>') != nullptr);
        const bool doc_content_changed =
            !state._preprocessed_valid ||
            state._preprocessed_doc_hash != doc_hash ||
            state._preprocessed_doc_len != markdown_len ||
            state._preprocessed_gt_emphasis != gt_is_emphasis;
        if (doc_content_changed) {
            ImGui::PreprocessMarkdownExt(markdown_text, markdown_len, md_cfg, state._preprocessed_md);
            DocViewerDetail::BuildMarkdownChunks(
                state._preprocessed_md.c_str(),
                state._preprocessed_md.size(),
                state._chunks,
                state._doc_style_directives);
            state._preprocessed_doc_hash    = doc_hash;
            state._preprocessed_doc_len     = markdown_len;
            state._preprocessed_gt_emphasis = gt_is_emphasis;
            state._preprocessed_valid       = true;
            state._chunks_measured          = false;
            state._scroll_anchor.Clear();
            state._saved_scroll_anchor.Clear();
            state._scroll_anchor_applied_y  = -1.0f;
            state._measured_total_content_y = 0.0f;
        }

        // Determine whether layout/search metrics require a full measure pass this frame
        const float cur_avail_w   = ImGui::GetContentRegionAvail().x;
        const float cur_eff_zoom  = (vp_win && vp_win->FontWindowScale > 0.05f) ? vp_win->FontWindowScale : state.viewport.zoom;
        const float cur_font_size = ImGui::GetFontSize();
        const float cur_item_sp_y = ImGui::GetStyle().ItemSpacing.y;
        const size_t active_query_len = state.search_open ? std::strlen(state.search_query) : 0u;
        const bool search_active      = (state.search_open && active_query_len > 0u);
        const uint64_t cur_search_hash = search_active
            ? DocViewerDetail::HashDocumentFnv1a(state.search_query, active_query_len)
            : 0ull;

        const bool has_unmeasured_toc_jump =
            (state.pending_scroll_toc_index >= 0 &&
             static_cast<size_t>(state.pending_scroll_toc_index) < state.toc.size() &&
             state.toc[static_cast<size_t>(state.pending_scroll_toc_index)].content_y < 0.0f);

        const bool layout_changed =
            !state._chunks_measured ||
            std::fabs(cur_avail_w   - state._measured_avail_w)        > 0.5f ||
            std::fabs(cur_eff_zoom  - state._measured_zoom)           > 0.001f ||
            std::fabs(cur_font_size - state._measured_font_size)      > 0.1f ||
            std::fabs(cur_item_sp_y - state._measured_item_spacing_y) > 0.1f ||
            state._measured_regular_font != static_cast<const void*>(md_cfg.regularFont);

        // Lazily anchor saved_scroll_y (for [Top / Return to Reading Spot]) against the valid layout before reflow
        if (state._chunks_measured && !doc_content_changed &&
            state.saved_scroll_y > 4.0f && !state._saved_scroll_anchor.IsActive())
        {
            state._saved_scroll_anchor = captureScrollAnchor(state.saved_scroll_y, ImGui::GetScrollMaxY());
        }

        // Release latched scroll anchor once the user manually scrolls on a steady-state frame
        if (!layout_changed && !applied_raw_scroll && state._scroll_anchor.IsActive()) {
            const float cur_sy    = ImGui::GetScrollY();
            const float cur_max_y = ImGui::GetScrollMaxY();
            const bool still_bot  = (state._scroll_anchor.mode == DocumentScrollAnchor::Bottom) &&
                                    (cur_max_y > 4.0f && cur_sy >= cur_max_y - 4.0f);
            const bool still_top  = (state._scroll_anchor.mode == DocumentScrollAnchor::Top) &&
                                    (cur_sy <= 2.0f);
            if (still_bot || still_top) {
                state._scroll_anchor_applied_y = cur_sy;
            } else if (state._scroll_anchor_applied_y >= 0.0f &&
                       std::fabs(cur_sy - state._scroll_anchor_applied_y) > 1.5f)
            {
                state._scroll_anchor.Clear();
                state._scroll_anchor_applied_y = -1.0f;
            }
        }

        // Capture/preserve reading-spot anchor BEFORE re-measuring when layout changes
        bool restore_anchor_after_measure = false;
        if (layout_changed && state._chunks_measured && !doc_content_changed) {
            if (applied_raw_scroll || state.pending_scroll_toc_index >= 0 || state.search_pending_scroll) {
                state._scroll_anchor.Clear();
                state._scroll_anchor_applied_y = -1.0f;
            } else {
                if (!state._scroll_anchor.IsActive()) {
                    state._scroll_anchor = captureScrollAnchor(ImGui::GetScrollY(), ImGui::GetScrollMaxY());
                }
                restore_anchor_after_measure = state._scroll_anchor.IsActive();
            }
        }

        const bool need_measure =
            layout_changed ||
            state._chunks.size() <= 1 ||
            state._measured_search_open != search_active ||
            state._measured_search_hash != cur_search_hash ||
            state._measured_search_case != state.search_case_sensitive ||
            has_unmeasured_toc_jump;

        // Immediate jump if target TOC entry already has a valid measured content_y for the current layout
        if (!layout_changed &&
            state.pending_scroll_toc_index >= 0 &&
            static_cast<size_t>(state.pending_scroll_toc_index) < state.toc.size())
        {
            const float target_y = state.toc[static_cast<size_t>(state.pending_scroll_toc_index)].content_y;
            if (target_y >= 0.0f) {
                ImGui::SetScrollY((std::max)(0.0f, target_y - top_pad_y));
                state.pending_scroll_toc_index = -1;
            }
        }

        DocViewerDetail::ActiveDocRenderContext render_ctx;
        render_ctx.state          = &state;
        render_ctx.config         = &cfg;
        render_ctx.viewportWindow = vp_win;
        render_ctx.topPaddingY    = top_pad_y;
        render_ctx.headingCursor  = 0;
        render_ctx.baseFormatCb   = md_cfg.formatCallback ? md_cfg.formatCallback : &ImGui::defaultMarkdownFormatCallback;
        render_ctx.baseLinkCb     = cfg.externalLinkCallback ? cfg.externalLinkCallback
                                  : (md_cfg.linkCallback ? md_cfg.linkCallback : ImGui::GetDefaultMarkdownLinkCallback());
        render_ctx.baseUserData   = md_cfg.userData ? md_cfg.userData : cfg.userData;

        DocViewerDetail::ActiveDocRenderContext* prev_ctx = DocViewerDetail::GetActiveRenderContext();
        DocViewerDetail::GetActiveRenderContext() = &render_ctx;

        md_cfg.formatCallback = [](const MarkdownFormatInfo& info, bool start) {
            DocViewerDetail::ActiveDocRenderContext* rctx = DocViewerDetail::GetActiveRenderContext();
            if (rctx && rctx->baseFormatCb) {
                rctx->baseFormatCb(info, start);
            } else {
                ImGui::defaultMarkdownFormatCallback(info, start);
            }
            if (start && rctx && rctx->state &&
                info.type == MarkdownFormatType::HEADING &&
                info.level >= 1 && info.level <= rctx->state->_cached_max_toc_level &&
                MarkdownDetail::GetRenderNestingDepth() == 1 &&
                ImGui::GetCurrentWindow() == rctx->viewportWindow &&
                ImGui::GetCurrentTable() == nullptr)
            {
                if (rctx->headingCursor < rctx->state->toc.size()) {
                    rctx->state->toc[rctx->headingCursor].content_y = ImGui::GetCursorPosY();
                    rctx->headingCursor++;
                }
            }
        };

        md_cfg.linkCallback = [](MarkdownLinkCallbackData data) {
            DocViewerDetail::ActiveDocRenderContext* rctx = DocViewerDetail::GetActiveRenderContext();
            if (!data.link || data.linkLength <= 0) return;

            // Intercept internal #heading-slug links directly inside the DocumentViewer!
            if (!data.isImage && data.link[0] == '#') {
                if (rctx && rctx->state) {
                    std::string anchor(data.link, static_cast<size_t>(data.linkLength));
                    ImGui::JumpToDocumentAnchor(*rctx->state, anchor.c_str());
                }
                return;
            }

            if (rctx && rctx->baseLinkCb) {
                MarkdownLinkCallbackData fwd = data;
                fwd.userData = rctx->baseUserData;
                rctx->baseLinkCb(fwd);
                return;
            }

#if defined(IMGUI_CLICKABLE_LINKS_READY) && !defined(IMGEE_DISABLE_WIDGETS) && !defined(CONTRIB_DISABLE_WIDGETS) && !defined(IMGEE_DISABLE_CLICKABLE_LINKS) && !defined(CONTRIB_DISABLE_CLICKABLE_LINKS)
            if (!data.isImage) {
                std::string url(data.link, static_cast<size_t>(data.linkLength));
                ImGui::OpenURL(url);
            }
#endif
        };

        if (need_measure) {
            state.search_match_ys.clear();
        }
        MarkdownDetail::MarkdownSearchContext search_ctx;
        if (search_active) {
            search_ctx.query         = state.search_query;
            search_ctx.queryLen      = active_query_len;
            search_ctx.caseSensitive = state.search_case_sensitive;
            search_ctx.activeIndex   = state.search_active_index;
            search_ctx.matchCount    = 0;
            search_ctx.matchLocalYs  = need_measure ? &state.search_match_ys : nullptr;
            search_ctx.viewportWin   = vp_win;
        }

        state._last_frame_rendered_chunks = 0;
        const float scroll_y    = ImGui::GetScrollY();
        const float viewport_h  = ImGui::GetWindowHeight();
        const float overscan    = 250.0f;
        const float vis_min     = scroll_y - overscan;
        const float vis_max     = scroll_y + viewport_h + overscan;
        const char* pre_base    = state._preprocessed_md.c_str();
        const size_t num_chunks = state._chunks.size();

        auto buildChunkConfig = [&](const DocumentViewerChunk& chunk) -> MarkdownConfig {
            MarkdownConfig chunk_cfg = md_cfg;
            if (chunk.doc_style_count > 0 && !state._doc_style_directives.empty()) {
                const size_t n = (std::min)(chunk.doc_style_count, state._doc_style_directives.size());
                for (size_t di = 0; di < n; ++di) {
                    const std::string& body = state._doc_style_directives[di];
                    MarkdownDetail::ApplyDocStyleDirective(body.c_str(), body.size(), chunk_cfg, md_cfg);
                }
            }
            return chunk_cfg;
        };

        bool invalidated_by_search_delta = false;
        {
            MarkdownDetail::ScopedMarkdownSearchContext search_scope(search_active ? &search_ctx : nullptr);

            for (size_t k = 0; k < num_chunks; ++k) {
                DocumentViewerChunk& chunk = state._chunks[k];
                const float chunk_y = ImGui::GetCursorPosY();

                if (!need_measure) {
                    const float chunk_bottom = chunk_y + chunk.measured_h;
                    if (chunk_bottom < vis_min || chunk_y > vis_max) {
                        const float dummy_h = (k + 1 == num_chunks && chunk.measured_extent_h > 0.0f)
                            ? chunk.measured_extent_h
                            : chunk.measured_h;
                        if (dummy_h > 0.0f) {
                            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
                            ImGui::Dummy(ImVec2(0.0f, dummy_h));
                            ImGui::PopStyleVar();
                        }
                        continue;
                    }
                }

                const size_t toc_before = need_measure ? render_ctx.headingCursor : chunk.first_toc_index;
                render_ctx.headingCursor = toc_before;
                const int match_before = need_measure ? search_ctx.matchCount : chunk.first_search_match;
                search_ctx.matchCount = match_before;

                const MarkdownConfig chunk_cfg = buildChunkConfig(chunk);

                ImGui::PushID(static_cast<int>(k));
                {
                    MarkdownDetail::ScopedContinuationChunk cont_scope(
                        k > 0, chunk.preceded_by_blank_line, chunk.preceded_by_separator);
                    ImGui::RenderPreprocessedMarkdownExt(
                        pre_base + chunk.byte_start, chunk.byte_len, &chunk_cfg, true);
                }
                ImGui::PopID();
                ++state._last_frame_rendered_chunks;

                const float actual_h = (std::max)(0.0f, ImGui::GetCursorPosY() - chunk_y);
                const float cur_max_y_local = vp_win
                    ? (vp_win->DC.CursorMaxPos.y - vp_win->Pos.y + vp_win->Scroll.y)
                    : (chunk_y + actual_h);
                const float actual_extent_h = (std::max)(0.0f, cur_max_y_local - chunk_y);

                if (need_measure) {
                    chunk.first_toc_index    = toc_before;
                    chunk.toc_count          = (render_ctx.headingCursor >= toc_before) ? (render_ctx.headingCursor - toc_before) : 0u;
                    chunk.first_search_match = match_before;
                    chunk.search_match_count = (search_ctx.matchCount >= match_before) ? (search_ctx.matchCount - match_before) : 0;
                    chunk.measured_h         = actual_h;
                    chunk.measured_extent_h  = actual_extent_h;
                } else {
                    const float delta_h = actual_h - chunk.measured_h;
                    if (std::fabs(delta_h) > 0.5f) {
                        chunk.measured_h        = actual_h;
                        chunk.measured_extent_h = actual_extent_h;
                        const size_t toc_after = chunk.first_toc_index + chunk.toc_count;
                        for (size_t ti = toc_after; ti < state.toc.size(); ++ti) {
                            if (state.toc[ti].content_y >= 0.0f) {
                                state.toc[ti].content_y += delta_h;
                            }
                        }
                        const size_t match_after = static_cast<size_t>(
                            (std::max)(0, chunk.first_search_match + chunk.search_match_count));
                        for (size_t mi = match_after; mi < state.search_match_ys.size(); ++mi) {
                            state.search_match_ys[mi] += delta_h;
                        }
                    }
                    if (search_active && (search_ctx.matchCount - match_before) != chunk.search_match_count) {
                        invalidated_by_search_delta = true;
                    }
                }
            }
        }

        if (need_measure) {
            const float new_total_content_y = vp_win
                ? (vp_win->DC.CursorMaxPos.y - vp_win->Pos.y + vp_win->Scroll.y)
                : ImGui::GetCursorPosY();
            const float inner_h = vp_win ? vp_win->InnerRect.GetHeight() : ImGui::GetWindowHeight();
            const float est_new_max_scroll = (std::max)(0.0f, (new_total_content_y + top_pad_y) - inner_h);

            state._measured_avail_w         = cur_avail_w;
            state._measured_zoom            = cur_eff_zoom;
            state._measured_font_size       = cur_font_size;
            state._measured_item_spacing_y  = cur_item_sp_y;
            state._measured_regular_font    = static_cast<const void*>(md_cfg.regularFont);
            state._measured_search_open     = search_active;
            state._measured_search_hash     = cur_search_hash;
            state._measured_search_case     = state.search_case_sensitive;
            state._measured_total_content_y = new_total_content_y;
            state._chunks_measured          = true;

            // Keep saved_scroll_y ([Top / Return to Reading Spot]) synced across zoom & width reflow
            if (layout_changed && state._saved_scroll_anchor.IsActive() && state.saved_scroll_y > 0.0f) {
                state.saved_scroll_y = resolveScrollAnchor(
                    state._saved_scroll_anchor, new_total_content_y, est_new_max_scroll);
            }

            // Same-frame scroll restore from latched reading-spot anchor (zero cumulative drift)
            if (restore_anchor_after_measure &&
                state.pending_scroll_toc_index < 0 &&
                !state.search_pending_scroll)
            {
                const float restored_y = resolveScrollAnchor(
                    state._scroll_anchor, new_total_content_y, est_new_max_scroll);
                if (state._scroll_anchor.mode == DocumentScrollAnchor::Bottom) {
                    // Slight overshoot lets ImGui clamp to its exact finalized ScrollMaxY on next Begin
                    ImGui::SetScrollY((est_new_max_scroll > 0.0f) ? (est_new_max_scroll + 64.0f) : 0.0f);
                } else {
                    ImGui::SetScrollY(restored_y);
                }
                state._scroll_anchor_applied_y = restored_y;
                applied_anchor_scroll          = true;
                applied_anchor_y               = restored_y;
                applied_anchor_max_y           = est_new_max_scroll;
            }
        } else if (invalidated_by_search_delta) {
            state._chunks_measured = false;
        }

        if (search_active) {
            if (need_measure) {
                state.search_match_count = search_ctx.matchCount;
            }
            if (state.search_match_count <= 0) {
                state.search_active_index   = 0;
                state.search_pending_scroll = false;
            } else {
                if (state.search_active_index >= state.search_match_count) {
                    state.search_active_index = 0;
                } else if (state.search_active_index < 0) {
                    state.search_active_index = state.search_match_count - 1;
                }
            }
        } else {
            state.search_match_count    = 0;
            state.search_pending_scroll = false;
            state.search_match_ys.clear();
        }

        DocViewerDetail::GetActiveRenderContext() = prev_ctx;
#else
        if (state.pending_scroll_toc_index >= 0 &&
            static_cast<size_t>(state.pending_scroll_toc_index) < state.toc.size())
        {
            const float target_y = state.toc[static_cast<size_t>(state.pending_scroll_toc_index)].content_y;
            if (target_y >= 0.0f) {
                ImGui::SetScrollY((std::max)(0.0f, target_y - top_pad_y));
                state.pending_scroll_toc_index = -1;
            }
        }
        state.search_match_count    = 0;
        state.search_pending_scroll = false;
        ImGui::TextWrapped("%.*s", static_cast<int>(markdown_len), markdown_text);
#endif

        // Same-frame forward jump resolution (e.g. first-frame JumpToDocumentHeading or clicking a #slug link!)
        if (state.pending_scroll_toc_index >= 0 &&
            static_cast<size_t>(state.pending_scroll_toc_index) < state.toc.size())
        {
            const float target_y = state.toc[static_cast<size_t>(state.pending_scroll_toc_index)].content_y;
            if (target_y >= 0.0f) {
                ImGui::SetScrollY((std::max)(0.0f, target_y - top_pad_y));
                state.pending_scroll_toc_index = -1;
                state._scroll_anchor.Clear();
                state._scroll_anchor_applied_y = -1.0f;
            }
        }

        // Same-frame auto-scroll to active search match (zoom-invariant local Y)
        if (state.search_pending_scroll &&
            state.search_active_index >= 0 &&
            static_cast<size_t>(state.search_active_index) < state.search_match_ys.size())
        {
            const float match_y = state.search_match_ys[static_cast<size_t>(state.search_active_index)];
            const float vp_h    = ImGui::GetWindowHeight();
            const float target_scroll_y = (std::max)(0.0f, match_y - vp_h * 0.35f);
            ImGui::SetScrollY(target_scroll_y);
            state.search_pending_scroll = false;
            state._scroll_anchor.Clear();
            state._scroll_anchor_applied_y = -1.0f;
        }

        // Sync active_toc_index with manual user scrolling (or same-frame anchored restore with zero 1-frame flicker)
        if (!applied_raw_scroll) {
            state.last_scroll_y = applied_anchor_scroll ? applied_anchor_y : ImGui::GetScrollY();
            if (state.pending_scroll_toc_index < 0 && !state.toc.empty()) {
                const float max_scroll = applied_anchor_scroll ? applied_anchor_max_y : ImGui::GetScrollMaxY();
                if (max_scroll > 4.0f && state.last_scroll_y >= max_scroll - 4.0f) {
                    state.active_toc_index = static_cast<int>(state.toc.size()) - 1;
                } else {
                    const float eff_body_z = (vp_win && vp_win->FontWindowScale > 0.05f) ? vp_win->FontWindowScale : state.viewport.zoom;
                    const float probe_y = state.last_scroll_y + top_pad_y + 12.0f * eff_body_z;
                    int current_sec = 0;
                    for (size_t i = 0; i < state.toc.size(); ++i) {
                        if (state.toc[i].content_y >= 0.0f && state.toc[i].content_y <= probe_y) {
                            current_sec = static_cast<int>(i);
                        }
                    }
                    state.active_toc_index = current_sec;
                }
            }
        }
    }

#if defined(IMGUI_ZOOMABLE_VIEWPORT_H) && !defined(IMGEE_DISABLE_ZOOMABLE_VIEWPORT) && !defined(CONTRIB_DISABLE_ZOOMABLE_VIEWPORT) && !defined(IMGUI_DISABLE_ZOOMABLE_VIEWPORT)
    ImGui::EndZoomedViewport(state.viewport);
#else
    ImGui::EndChild();
    ImGui::PopStyleVar();
#endif
    const float child_bottom_y = ImGui::GetItemRectMax().y;

    // ========================================================================
    // D. OPTIONAL FOOTER CHROME (Parent-Zoom-Scaled, Base-Font Isolated)
    // ========================================================================
    if (cfg.showFooter) {
        ImGui::ImGeeCompat::SetWindowFontScale(pz);
        const float footer_left_x = ImGui::GetCursorScreenPos().x;
        ImGui::SetCursorScreenPos(ImVec2(footer_left_x, child_bottom_y + footer_gap_y));
        ImGui::Separator();
        ImGui::SetCursorScreenPos(ImVec2(footer_left_x, child_bottom_y + footer_gap_y + 1.0f + footer_gap_y));

        bool pushed_small = false;
#if defined(IMGUI_FONT_ROLES_H) && !defined(IMGEE_DISABLE_TYPOGRAPHY) && !defined(CONTRIB_DISABLE_TYPOGRAPHY)
        if (ImFont* sm = ImGui::GetFont(ImGui::ImFontRole::Small)) {
            ImGui::ImGeeCompat::PushFont(sm);
            pushed_small = true;
        }
#endif
        if (cfg.showFooterCloseButton) {
            ImGui::AlignTextToFramePadding();
        }
        if (cfg.footerHint && cfg.footerHint[0] != '\0') {
            ImGui::TextDisabled("%s", cfg.footerHint);
        } else if (!state.toc.empty() &&
                   state.active_toc_index >= 0 &&
                   static_cast<size_t>(state.active_toc_index) < state.toc.size())
        {
            ImGui::TextDisabled("%s  |  Click images to enlarge",
                                state.toc[static_cast<size_t>(state.active_toc_index)].title.c_str());
        } else {
            ImGui::TextDisabled("Click images to enlarge");
        }
        if (pushed_small) {
            ImGui::PopFont();
        }

        if (cfg.showFooterCloseButton) {
            const float close_w = std::floor(64.0f * pz + 0.5f);
            const float close_x = ImGui::GetWindowWidth() - close_w - right_margin;
            ImGui::SameLine((std::max)(ImGui::GetCursorPosX() + 8.0f * pz, close_x));
            if (ImGui::Button("Close##dv_footer_close", ImVec2(close_w, footer_content_h))) {
                state.is_open = false;
                if (cfg.onCloseRequested) cfg.onCloseRequested(cfg.userData);
            }
            if (ImGui::IsItemHovered()) {
                DocViewerDetail::SetToolbarCursor(state, ImGuiMouseCursor_Hand);
            }
        }
    }

    // Reconcile debounced / immediate onZoomChanged host resize commit:
    if (!zoom_slider_active && (state._zoom_dirty || state._zoom_commit_immediate)) {
        if (std::fabs(state.viewport.zoom - state._committed_zoom) <= 0.0005f) {
            state._zoom_dirty            = false;
            state._zoom_commit_immediate = false;
        } else {
            const double now = ImGui::GetTime();
            const bool delay_elapsed = (cfg.zoomCommitDelaySec <= 0.0f) ||
                                       (state._last_zoom_edit_time < 0.0) ||
                                       (now < state._last_zoom_edit_time) ||
                                       ((now - state._last_zoom_edit_time) >= static_cast<double>(cfg.zoomCommitDelaySec));
            if (state._zoom_commit_immediate || delay_elapsed) {
                const float old_z = state._committed_zoom;
                const float new_z = state.viewport.zoom;
                state._committed_zoom        = new_z;
                state._zoom_dirty            = false;
                state._zoom_commit_immediate = false;
                if (cfg.onZoomChanged) {
                    cfg.onZoomChanged(old_z, new_z, cfg.userData);
                }
            }
        }
    }

    // Restore caller's ambient window font scale cleanly
    if (host_win && std::fabs(host_win->FontWindowScale - saved_host_scale) > 0.0001f) {
        ImGui::ImGeeCompat::SetWindowFontScale(saved_host_scale);
    }

    if (use_outer_child) {
        ImGui::EndChild();
    }
    ImGui::PopID();

    return state.is_open;
}

inline bool DocumentViewer(
    const char* str_id,
    const std::string& markdown_text,
    DocumentViewerState& state,
    const DocumentViewerConfig* config = nullptr,
    const ImVec2& size = ImVec2(0.0f, 0.0f))
{
    return DocumentViewer(str_id, markdown_text.c_str(), markdown_text.size(), state, config, size);
}

inline bool DocumentViewer(
    const char* str_id,
    const char* markdown_text,
    DocumentViewerState& state,
    const DocumentViewerConfig* config = nullptr,
    const ImVec2& size = ImVec2(0.0f, 0.0f))
{
    const size_t len = markdown_text ? std::strlen(markdown_text) : 0;
    return DocumentViewer(str_id, markdown_text, len, state, config, size);
}

// Convenience overload with automatic per-ID persistent state
inline bool DocumentViewer(
    const char* str_id,
    const std::string& markdown_text,
    const DocumentViewerConfig* config = nullptr,
    const ImVec2& size = ImVec2(0.0f, 0.0f))
{
    static std::unordered_map<ImGuiID, DocumentViewerState> s_States;
    const ImGuiID key = ImGui::GetID(str_id ? str_id : "##imgee_doc_viewer");
    return DocumentViewer(str_id, markdown_text.c_str(), markdown_text.size(), s_States[key], config, size);
}

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_DOC_VIEWER_H
#endif // !IMGEE_DISABLE_DOC_VIEWER
