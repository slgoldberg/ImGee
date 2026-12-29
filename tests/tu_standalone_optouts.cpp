// ============================================================================
// Standalone Opt-Out & Fail-Fast Isolation Verification
// Verifies that IMGEE_DISABLE_* prevents disabled headers from being pulled in
// either standalone (via widget __has_include) or via imgee.h.
// ============================================================================

#define IMGEE_DISABLE_MARKDOWN
#define IMGEE_DISABLE_KNOBS
#define IMGEE_DISABLE_OVERLAY
#define IMGEE_DISABLE_TOAST
#define IMGEE_DISABLE_TICKER
#define IMGEE_DISABLE_CONFIRM_DIALOG
#define IMGEE_DISABLE_IMGEE_BADGE
#include "widgets/imgui_copy_button.h"
#include "imgee.h"
#include "imgee_test_common.h"

#if defined(IMGUI_MARKDOWN_EXT_H)
#error "IMGEE_DISABLE_MARKDOWN failed to exclude imgui_markdown_ext.h"
#endif

#if defined(IMGUI_TIMED_TOOLTIP_MD_BRIDGE_DEFINED)
#error "TimedTooltip::TextMD bridge must not exist when Markdown is disabled"
#endif

#if defined(IMGUI_KNOBS_H)
#error "IMGEE_DISABLE_KNOBS failed to exclude imgui_knobs.h"
#endif

#if defined(IMGUI_OVERLAY_CANVAS_H)
#error "IMGEE_DISABLE_OVERLAY failed to exclude imgui_overlay_canvas.h"
#endif

#if defined(IMGUI_TOAST_H)
#error "IMGEE_DISABLE_TOAST failed to exclude imgui_toast.h"
#endif

#if defined(IMGUI_TICKER_H)
#error "IMGEE_DISABLE_TICKER failed to exclude imgui_ticker.h"
#endif

#if defined(IMGUI_CONFIRM_DIALOG_H)
#error "IMGEE_DISABLE_CONFIRM_DIALOG failed to exclude imgui_confirm_dialog.h"
#endif

#if defined(IMGUI_IMGEE_BADGE_H)
#error "IMGEE_DISABLE_IMGEE_BADGE failed to exclude imgui_imgee_badge.h"
#endif

#if defined(IMGEE_USER_GUIDE_LAUNCHER_DEFINED)
#error "IMGEE_DISABLE_IMGEE_BADGE failed to exclude IMGEE_USER_GUIDE_LAUNCHER_DEFINED"
#endif

#if !defined(IMGUI_TOOLTIP_EXT_H)
#error "TimedTooltip should remain enabled when only Markdown and Knobs are disabled"
#endif

namespace ImGeeTests {

int VerifyStandaloneOptOuts() {
    return 7;
}

} // namespace ImGeeTests
