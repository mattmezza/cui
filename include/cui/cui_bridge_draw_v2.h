/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_DRAW_V2_H
#define CUI_BRIDGE_DRAW_V2_H
#include "cui_bridge.h"
#include "cui_command_events.h"
#include "cui_draw_v2.h"
#include "cui_slider_palette.h"
#ifdef __cplusplus
extern "C" {
#endif

/* C-only opt-in for an SDL bridge app. Pass 1 to query the initialized
 * renderer and select Draw V2 with backgrounds for step/run. Pass 0 to
 * select the default V1 path. Call on the UI thread between frames.
 * The bridge re-queries V2 support each frame. Failure never retries through
 * V1. A failed setter keeps the prior selection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_sdl_draw_v2(cui_bridge_app *, uint32_t enabled);

/* Compose one frame for a caller-owned V2 renderer, with BACKEND_NONE only.
 * Set options from that renderer's current support query. Both pointers are
 * required and must be disjoint from one another and the app's storage.
 * On success, consume the borrowed list synchronously, before another bridge
 * mutation or attempted step. Failure clears out and publishes no list.
 * Input stays queued if frame admission fails. An admitted frame can still
 * process input before a later error, and the result never replays events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_step_draw_v2(cui_bridge_app *, float dt,
                                                         const cui_frame_v2_options *,
                                                         cui_draw_list_v2 *out);

/* Copy a solid or two-stop gradient for one CUI_BRIDGE_BUTTON_PAINT_*_V1
 * phase. Owner thread, between steps. NULL clears; an explicit transparent
 * brush overrides the fill. Errors preserve the prior value. The brush
 * replaces only the resolved fill in frames with V2 backgrounds enabled.
 * Works on standalone and joined Buttons and named Dialog/Notification actions. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_set_background_v1(cui_bridge_app *,
                                                                     cui_bridge_node button,
                                                                     uint32_t phase,
                                                                     const cui_background *);
/* Set the shared fill of each joined segment for a phase. A child fill for
 * the same phase takes precedence; clearing it restores the shared value.
 * Each gradient is anchored to its own segment. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_set_background_v1(cui_bridge_app *,
                                                                           cui_bridge_node group,
                                                                           uint32_t phase,
                                                                           const cui_background *);

/* Same copied brush and phase rules as Button. SELECTED is invalid. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_set_jump_background_v1(
    cui_bridge_app *, cui_bridge_node scroller, uint32_t phase, const cui_background *);

enum { CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1, CUI_BRIDGE_SWITCH_BACKGROUND_THUMB_V1 };
/* Copy a fill for one Switch part and CUI_STATE_BACKGROUND_* phase. Call on
 * the owner thread between steps. NULL clears that entry. An explicit
 * transparent brush replaces the fill. Errors preserve the prior value.
 * Applies to ordinary, Settings and keyed DataTable Switches in frames with
 * V2 backgrounds enabled. Each part resolves its own phase and fallback. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_switch_set_background_v1(cui_bridge_app *,
                                                                     cui_bridge_node control,
                                                                     uint32_t part, uint32_t phase,
                                                                     const cui_background *);
/* Copy a Checkbox indicator fill for one CUI_STATE_BACKGROUND_* phase.
 * Same ownership, clear and frame rules as the Switch setter. Ordinary,
 * Settings and keyed DataTable Checkboxes use the same phase rules. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_checkbox_set_background_v1(cui_bridge_app *,
                                                                       cui_bridge_node control,
                                                                       uint32_t phase,
                                                                       const cui_background *);
/* Copy a Toggle surface fill for one CUI_STATE_BACKGROUND_* phase. Same
 * ownership, clear and frame rules as the Switch setter. Focus is gated by
 * the Toggle appearance. Ordinary and keyed DataTable Toggles are supported. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_toggle_set_background_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t phase,
                                                                     const cui_background *);
/* Copy a CUI_STATE_BACKGROUND_* phase for the indicator of a standalone
 * Radio or a direct RadioGroup Item. A local phase overrides the group
 * phase. NULL clears a phase and reveals the group value if present. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_set_background_v1(cui_bridge_app *,
                                                                    cui_bridge_node option,
                                                                    uint32_t phase,
                                                                    const cui_background *);
/* Copy a shared indicator phase for each current and future group item.
 * Same ownership, clear and frame rules as the Switch setter. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_group_set_background_v1(cui_bridge_app *,
                                                                          cui_bridge_node group,
                                                                          uint32_t phase,
                                                                          const cui_background *);
/* Copy a phase for a typed Slider's TRACK, FILL, START_THUMB or END_THUMB.
 * The part uses CUI_BRIDGE_SLIDER_* from cui_bridge.h. Thumb paint targets the
 * inner surface. NULL clears a phase. ROOT and SELECTED are invalid here.
 * Call on the owner thread between steps. V1 frames use the ordinary style.
 * Styling leaves the controlled request queue and issued receipts unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_set_background_v1(cui_bridge_app *,
                                                                     cui_bridge_node slider,
                                                                     uint32_t part, uint32_t phase,
                                                                     const cui_background *);

/* Copy a palette for a retained typed Slider. NULL restores the app theme.
 * Call between steps on the owner thread. Invalid palettes leave the old
 * value intact. Gradient thumbs use negotiated Draw V2 backgrounds when
 * enabled, or the first stop's solid color otherwise. With backgrounds
 * enabled, per-part phase brushes take precedence over the palette.
 * Palette edits neither enqueue events nor revise issued request receipts. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_set_palette_v1(cui_bridge_app *,
                                                                  cui_bridge_node slider,
                                                                  const cui_slider_palette *);

enum { CUI_BRIDGE_PROGRESS_TRACK_V1, CUI_BRIDGE_PROGRESS_FILL_V1 };
/* Copy a linear Progress brush for one part, or pass NULL to clear it.
 * Paint applies in Draw V2 frames with backgrounds enabled. The bridge
 * owns the copy; callers can reuse the brush after this call returns. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_progress_set_background_v1(cui_bridge_app *,
                                                                       cui_bridge_node,
                                                                       uint32_t part,
                                                                       const cui_background *);
/* Copy a Command frame's NORMAL or DISABLED brush, or an action Item's
 * NORMAL, SELECTED or DISABLED brush. Disabled takes precedence. NULL clears
 * a phase and restores that phase's theme paint. Group and separator handles
 * are unsupported. V1 keeps theme fills. The bridge owns each copy and emits
 * no event. Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_background_v1(cui_bridge_app *,
                                                                      cui_bridge_node,
                                                                      uint32_t phase,
                                                                      const cui_background *);
/* Copy a Search bar brush for NORMAL, FOCUSED or DISABLED on a Command node.
 * The existing frame/Item setter is independent. Same copies, fallback and
 * thread rules. Search paint is dormant while the palette hides Search. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_search_background_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t phase, const cui_background *);
/* Copy a frame, Search or default result style on a Command. An action Item
 * accepts RESULT and overrides only its supplied fields. NULL or zero fields
 * restores the inherited style. Scalars work in Draw V1 and V2. Invalid
 * styles preserve the old copy. Owner thread between steps. No events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_part_style_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t part, const cui_command_part_style_v1 *);
#ifdef __cplusplus
}
#endif
#endif
