// ============================================================================
// ImGee Widgets: Directory Roll-Up Header (widgets/includes.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE)
//
// Includes all immediate-mode Dear ImGui widgets in widgets/.
//
// Opt-Out Configuration:
// By default, including this header makes all ImGee widgets available in
// the root ImGui:: namespace with zero friction.
// If any widget collides with existing identifiers in your project, define any
// of the following canonical macros BEFORE including this header:
//
//   #define IMGEE_DISABLE_TOGGLE_BUTTONS        // Exclude ToggleButton & ToggleButtons
//   #define IMGEE_DISABLE_TOGGLE_MOUSE_WHEEL    // Exclude mouse-wheel on ToggleButton(s)
//   #define IMGEE_DISABLE_MOUSE_WHEEL_CONTROLS  // Exclude all wheel sliders, drags, cyclers & combos
//   #define IMGEE_DISABLE_CLICKABLE_LINKS       // Exclude ButtonLink, TextLink & AttachItemCursor
//   #define IMGEE_DISABLE_BADGES                // Exclude Badge, Pill & Kbd widgets
//   #define IMGEE_DISABLE_SPINNERS              // Exclude Spinner, RadialTimer & CountdownTimer
//   #define IMGEE_DISABLE_COPY_BUTTON           // Exclude CopyButton & CopyLastItemButton
//   #define IMGEE_DISABLE_KNOBS                 // Exclude Knob, DimmerKnob & RotaryDial
//   #define IMGEE_DISABLE_FILE_DIALOG           // Exclude FilePickerCombo, OpenFileDialog & SaveFileDialog
//   #define IMGEE_DISABLE_CONFIRM_DIALOG        // Exclude DrawConfirmDialog, MakeConfirmDialog & TrackDirtyPopoverClose
//   #define IMGEE_DISABLE_SEARCH_FILTER         // Exclude SearchFilterBar & PassesSearchFilter
//   #define IMGEE_DISABLE_IMGEE_BADGE           // Exclude ImGeeStamp, ImGeeBadge & host attribution helpers
//   #define IMGEE_DISABLE_POPUP_MENUS           // Exclude SelectPulldown, OpenPopupAtItem & BeginAnchoredPopup
//   #define IMGEE_DISABLE_ICONS                 // Exclude procedural vector icon engine & ImGui::Icon
//   #define IMGEE_DISABLE_ICON_BUTTON           // Exclude IconButton & ButtonIcon
//
// Fine-grained opt-outs within imgui_mouse_wheel_controls.h:
//   #define IMGEE_DISABLE_GET_MOUSE_WHEEL       // Exclude GetMouseWheel* primitives
//   #define IMGEE_DISABLE_ADJUST_MOUSE_WHEEL    // Exclude AdjustItemOnMouseWheel()
//   #define IMGEE_DISABLE_CYCLE_MOUSE_WHEEL     // Exclude CycleItemOnMouseWheel()
//   #define IMGEE_DISABLE_PERCENT_SLIDER        // Exclude PercentSlider() & SliderPercent()
//   #define IMGEE_DISABLE_SLIDER_PERCENT        // Exclude only the SliderPercent() alias
//   #define IMGEE_DISABLE_MOUSE_WHEEL_COMBO     // Exclude MouseWheelCombo & ComboWithReset
//
// (Note: Legacy CONTRIB_DISABLE_*, IMGUI_CONTRIB_DISABLE_*, and
//  IMGUI_DISABLE_EXTRA_* macro names are also honored automatically.)
//
// Or include individual widget headers directly (in any order):
//   #include "widgets/imgui_toggle_buttons.h"
//   #include "widgets/imgui_mouse_wheel_controls.h"
//   #include "widgets/imgui_clickable_links.h"
// ============================================================================

#pragma once

#ifndef IMGUI_CONTRIB_WIDGETS_INCLUDES_H
#define IMGUI_CONTRIB_WIDGETS_INCLUDES_H

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_CONTRIB_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_CONTRIB_WIDGETS) && \
    !defined(IMGUI_DISABLE_WIDGETS) && \
    !defined(IMGUI_DISABLE_EXTRA_WIDGETS) && \
    !defined(IMGWINDOW_DISABLE_CONTRIB_WIDGETS)

#include "imgui_icons.h"
#include "imgui_toggle_buttons.h"
#include "imgui_mouse_wheel_controls.h"
#include "imgui_clickable_links.h"
#include "imgui_badges.h"
#include "imgui_spinners.h"
#include "imgui_copy_button.h"
#include "imgui_knobs.h"
#include "imgui_file_dialog.h"
#include "imgui_confirm_dialog.h"
#include "imgui_search_filter.h"
#include "imgui_popup_menus.h"
#include "imgui_imgee_badge.h"

#endif // !CONTRIB_DISABLE_WIDGETS

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_CONTRIB_WIDGETS_INCLUDES_H
