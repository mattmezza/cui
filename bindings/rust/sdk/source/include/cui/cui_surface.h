/* SPDX-License-Identifier: MIT */
#ifndef CUI_SURFACE_H
#define CUI_SURFACE_H
#include "cui_base.h"
#include "cui_component_events.h"
#include "cui_overlay.h"
#include "cui_theme.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    CUI_SURFACE_DIALOG,
    CUI_SURFACE_ALERT,
    CUI_SURFACE_SHEET,
    CUI_SURFACE_POPOVER
} cui_surface_kind;
typedef enum { CUI_SHEET_LEFT, CUI_SHEET_RIGHT, CUI_SHEET_TOP, CUI_SHEET_BOTTOM } cui_sheet_edge;
typedef enum {
    CUI_SURFACE_NONE,
    CUI_SURFACE_ACCEPTED,
    CUI_SURFACE_CANCELLED,
    CUI_SURFACE_CLOSED
} cui_surface_result;
typedef bool (*cui_surface_decision_fn)(void *user, cui_surface_result);
typedef void (*cui_surface_closed_fn)(void *user, cui_surface_result);
typedef struct {
    cui_overlay overlay;
    cui_surface_kind kind;
    cui_surface_result result;
    float sheet_size, resize_origin, resize_size;
    bool resizing;
    cui_surface_result pending_close;
    cui_surface_closed_fn on_close;
    void *close_user;
    float body_scroll, body_maximum;
    cui_rect body_viewport, body_content;
    /* Optional sheet motion; the modal remains mounted until its exit completes. */
    float sheet_progress, sheet_motion_from, sheet_animation_seconds;
    double sheet_motion_start;
    bool sheet_motion_enabled, sheet_closing;
    cui_surface_result sheet_close_result;
} cui_surface_state;
/* Opt-in Popover defaults; zero retains the legacy surface appearance. */
typedef enum {
    CUI_POPOVER_APPEARANCE_LEGACY = 0,
    CUI_POPOVER_APPEARANCE_SOURCE,
    CUI_POPOVER_APPEARANCE_NONE
} cui_popover_appearance;
enum {
    CUI_POPOVER_REFINE_BACKGROUND = 1u << 0,
    CUI_POPOVER_REFINE_FOREGROUND = 1u << 1,
    CUI_POPOVER_REFINE_RADIUS = 1u << 2,
    CUI_POPOVER_REFINE_PADDING = 1u << 3,
    CUI_POPOVER_REFINE_BORDER = 1u << 4,
    CUI_POPOVER_REFINE_SHADOWS = 1u << 5
};
typedef struct {
    unsigned flags;
    cui_color background, foreground, border;
    float radius, padding, border_width;
    size_t shadow_count;
    cui_box_shadow shadows[CUI_BOX_SHADOW_MAX];
} cui_popover_refinement;
typedef struct {
    cui_color background, foreground, border;
    float radius, padding, border_width;
    size_t shadow_count;
    cui_box_shadow shadows[CUI_BOX_SHADOW_MAX];
} cui_popover_style;
/* Additive positioning options consumed by the styled Popover entry points.
 * Existing surface options/state struct ABI and surface_begin are unchanged. */
typedef enum {
    CUI_POPOVER_POSITION_LEGACY = 0,
    CUI_POPOVER_POSITION_ANCHOR
} cui_popover_position_mode;
/* Names identify the popup's own anchor, matched to the opposite trigger edge. */
typedef enum {
    CUI_POPOVER_TOP_LEFT = 0,
    CUI_POPOVER_TOP_CENTER,
    CUI_POPOVER_TOP_RIGHT,
    CUI_POPOVER_BOTTOM_LEFT,
    CUI_POPOVER_BOTTOM_CENTER,
    CUI_POPOVER_BOTTOM_RIGHT,
    CUI_POPOVER_LEFT_CENTER,
    CUI_POPOVER_RIGHT_CENTER
} cui_popover_anchor;
typedef struct {
    cui_popover_position_mode mode;
    cui_popover_anchor anchor;
    /* Zero selects 16 logical pixels; otherwise finite positive. Configure from
     * the host/app root sizing, never infer from theme font size. */
    float reference_rem;
    float offset; /* Signed logical gap, active only with custom_offset. */
    bool custom_offset, arrow;
} cui_popover_position;
typedef enum {
    CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER = 0,
    CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER
} cui_popover_outside_focus;
typedef struct {
    float x, y;
} cui_popover_point;
typedef struct {
    cui_popover_point points[3]; /* Base start, tip, base end. */
    cui_rect join;               /* 1px ring seam patch. */
    cui_popup_side side;         /* Surface side relative to trigger. */
} cui_popover_arrow_geometry;
/* Pure ANCHOR-mode placement: no flip, no shrink, preserves fractional geometry.
 * Source paint rounds displacement later; host pixel snapping is not performed.
 * Margin is finite nonnegative. Trigger extents may be zero; popup/viewport
 * extents must be finite positive. Reference rem defaults to 16; default gap is
 * rem/4 and arrow adds rem*3/8. Explicit offsets may be negative. All inputs and
 * intermediate endpoints must fit finite float geometry. Oversized popups clamp
 * to the viewport minimum plus margin. Nonzero viewport origins are supported.
 * Rejects LEGACY (use existing surface geometry), invalid active fields, NULL
 * output and overflow. Failure leaves output untouched. Inactive offset is
 * ignored. Usable-client viewport/frame insets are supplied by the host. */
bool cui_popover_position_resolve(cui_rect trigger, cui_size popup, cui_rect viewport, float margin,
                                  cui_popover_position, cui_rect *out);
/* Pure arrow math for final, already-clamped surface bounds. Positive surface
 * extents, nonnegative trigger extents, depth and radius; all finite. Depth=0
 * produces a degenerate triangle and a zero-width seam patch. Uses source theme
 * radius (not refined surface radius). Failure leaves output untouched. */
bool cui_popover_arrow_resolve(cui_rect surface, cui_rect trigger, cui_popover_anchor, float depth,
                               float radius, cui_popover_arrow_geometry *out);
/* Pure validators/resolver; invalid input leaves output untouched. Source p_3 is
 * 12 logical pixels at pinned 16px rem; customize padding for another host rem. */
bool cui_popover_refinement_valid(cui_popover_appearance, cui_popover_refinement);
bool cui_popover_style_resolve(const cui_theme *, cui_popover_appearance, cui_popover_refinement,
                               cui_popover_style *out);
typedef struct {
    cui_rect viewport, anchor;
    float width, height, margin;
    cui_sheet_edge edge;
    cui_popup_side side;
    bool modal_popover, no_escape_dismiss, no_outside_dismiss, alert_outside_dismiss, hide_close,
        show_alert_close;
    int16_t layer; /* Zero chooses 100; nested surfaces should use a higher layer. */
    bool no_sheet_resize;
    /* A fixed effective range disables resize input. It clamps displayed
     * user sizing while preserving the saved sheet_size. */
    float sheet_minimum, sheet_maximum;
    cui_surface_decision_fn decide; /* False keeps the surface open. */
    void *decision_user;
    cui_surface_closed_fn on_close; /* Runs after close and its focus handling. */
    void *close_user;
    /* Zero preserves immediate opening/closing. Uses cui_frame_time(ui). */
    float sheet_animation_seconds;
    bool reduced_motion;
    const cui_scrollbar_style *scrollbar_style; /* Borrowed during begin; NULL uses theme. */
    /* Consumed only for POPOVER; copied values, no retained layer pointers. */
    cui_popover_appearance popover_appearance;
    cui_popover_refinement popover_refinement;
} cui_surface_options;
/* Pure surface defaults + placement. LEGACY ignores every other position field
 * and delegates existing Popover geometry. ANCHOR uses finite width/height <=0
 * defaults420/260 without shrinking; margin must be finite nonnegative. Failure
 * leaves output untouched. options.anchor is the current-frame trigger bounds. */
bool cui_popover_surface_geometry(cui_surface_options, cui_popover_position, cui_rect *out);
void cui_surface_init(cui_surface_state *, cui_id, cui_surface_kind);
void cui_surface_open(cui_context *, cui_surface_state *, cui_id trigger);
void cui_surface_close(cui_context *, cui_surface_state *, cui_surface_result);
/* Safe between frames; the next submitted frame applies the decision policy. */
void cui_surface_request_close(cui_context *, cui_surface_state *, cui_surface_result);
cui_surface_result cui_surface_take_result(cui_surface_state *);
cui_rect cui_surface_geometry(cui_surface_kind, cui_surface_options);
cui_rect cui_surface_current_geometry(const cui_surface_state *, cui_surface_options);
cui_rect cui_surface_resize_bounds(const cui_surface_state *, cui_surface_options);
/* Parts: 1 close, 2 confirm, 3 cancel, 4 title, 5 resize, 6 body viewport,
 * 7 body content, 8 passive arrow paint portal (no semantics/input). */
cui_id cui_surface_part_id(cui_id, unsigned part);
/* Reduction precedes submission. Animated sheets retain their modal through exit. */
bool cui_base_surface_update(cui_context *, cui_surface_state *, cui_surface_options);
bool cui_base_surface_begin(cui_context *, cui_surface_state *, cui_str title, cui_str description,
                            cui_surface_options);
typedef enum {
    CUI_SHEET_INPUT_MODAL_V1,
    CUI_SHEET_INPUT_NONMODAL_V1,
    CUI_SHEET_INPUT_TRAPPED_FOCUS_V1
} cui_sheet_input_v1;
/* Use one policy throughout an open lifetime. Trapped focus keeps Tab,
 * keyboard input and targeted accessibility Focus inside the Sheet. Outside
 * pointer and accessibility actions remain available without moving focus
 * outside. The panel covers viewport input behind its bounds. Neither
 * nonmodal policy dismisses on outside press. Invalid policies fail before
 * reduction. Balance true with base_surface_end and compose the panel under
 * its overlay ID. */
bool cui_base_sheet_begin_with_input_v1(cui_context *, cui_surface_state *, cui_str title,
                                        cui_str description, cui_surface_options,
                                        cui_sheet_input_v1);
/* Persistent Sheet with ordinary background input and no outside dismissal.
 * Use throughout the open lifetime. Balance true with cui_base_surface_end
 * and compose the panel under the semantic's overlay ID. */
bool cui_base_sheet_begin_nonmodal_v1(cui_context *, cui_surface_state *, cui_str title,
                                      cui_str description, cui_surface_options);
/* KEEP_POINTER preserves Core's focus on an accepted outside primary press
 * on a nonmodal Popover. All other closes use ordinary focus restoration.
 * Submit once per frame. Invalid policy returns false before state mutation. */
bool cui_base_surface_begin_with_outside_focus(cui_context *, cui_surface_state *, cui_str title,
                                               cui_str description, cui_surface_options,
                                               cui_popover_outside_focus);
void cui_base_surface_end(cui_context *);
/* Submit inside a box/portal with resize part ID, after base begin. */
void cui_base_surface_submit_resize(cui_context *, const cui_surface_state *, cui_surface_options);
/* Submit inside the clipped body viewport (part 6). Place the scrolling
 * children under content part 7. A Sheet uses completed geometry to reveal
 * newly focused children. Keep state alive through end_frame for bounds. */
void cui_base_surface_submit_body(cui_context *, cui_surface_state *);
/* Caller composes arbitrary children, then ends the surface. The painted panel
 * portal uses state.overlay.id; body/title/resize/arrow/backdrop are separate.
 * Begin opens nested body content: to style panel use its named ID, not the
 * current-open-box setter. Apply after submission, e.g. after surface_end. */
bool cui_surface_begin(cui_context *, const cui_theme *, cui_surface_state *, cui_str title,
                       cui_str description, cui_surface_options);
enum {
    CUI_SHEET_STYLE_BACKGROUND_V1 = 1u << 0,
    CUI_SHEET_STYLE_FOREGROUND_V1 = 1u << 1,
    CUI_SHEET_STYLE_BORDER_V1 = 1u << 2,
    CUI_SHEET_STYLE_BORDER_WIDTH_V1 = 1u << 3,
    CUI_SHEET_STYLE_RADIUS_V1 = 1u << 4,
    CUI_SHEET_STYLE_PADDING_V1 = 1u << 5,
    CUI_SHEET_STYLE_GAP_V1 = 1u << 6,
    CUI_SHEET_STYLE_BACKDROP_V1 = 1u << 7
};
typedef struct {
    uint32_t fields;
    cui_color background, foreground, border, backdrop;
    float border_width, radius, padding, gap;
} cui_sheet_style_v1;
/* Inactive fields inherit. Active dimensions must be finite in [0, 4096]. */
bool cui_sheet_style_valid_v1(cui_sheet_style_v1);
/* Styled Sheet with scoped heading/body foreground and panel layout. Zero
 * style uses the legacy Surface appearance. Backdrop alpha zero leaves modal
 * input and outside dismissal intact. Invalid kind/style returns before input
 * reduction. Same state, lifetime and close timing as cui_surface_begin.
 * Balance true with cui_surface_end. */
bool cui_sheet_begin_v1(cui_context *, const cui_theme *, cui_surface_state *, cui_str title,
                        cui_str description, cui_surface_options, cui_sheet_style_v1);
typedef struct {
    float top, right, bottom, left;
} cui_sheet_insets_v1;
typedef struct {
    cui_sheet_style_v1 style;
    cui_sheet_insets_v1 insets;
} cui_sheet_presentation_v1;
/* Insets are finite logical pixels in [0, 4096]. The resolver scales each
 * opposing pair proportionally when needed to leave at least one logical
 * pixel or, for a subpixel viewport, the entire extent. Failure leaves out
 * untouched. Base-only hosts can pass the result as the options viewport. */
bool cui_sheet_insets_valid_v1(cui_sheet_insets_v1);
bool cui_sheet_inset_viewport_v1(cui_rect viewport, cui_sheet_insets_v1, cui_rect *out);
/* Insets affect the panel, resize range and motion. The backdrop covers the
 * original viewport. Zero insets keep normal placement, including the uniform
 * margin. The modal input/dismissal policy is the same as cui_sheet_begin_v1.
 * Balance true with cui_surface_end. Invalid inputs fail before reduction. */
bool cui_sheet_present_v1(cui_context *, const cui_theme *, cui_surface_state *, cui_str title,
                          cui_str description, cui_surface_options, cui_sheet_presentation_v1);
/* Persistent Sheet with no backdrop or outside dismissal. The app stays
 * interactive outside the panel, including during exit. An accepted close
 * only restores the trigger if focus is inside. Use throughout one open
 * lifetime. Geometry, styling and begin/end follow cui_sheet_present_v1. */
bool cui_sheet_present_nonmodal_v1(cui_context *, const cui_theme *, cui_surface_state *,
                                   cui_str title, cui_str description, cui_surface_options,
                                   cui_sheet_presentation_v1);
typedef void (*cui_sheet_header_fn)(cui_context *, const cui_theme *, void *user);
typedef struct {
    cui_sheet_presentation_v1 presentation;
    cui_sheet_header_fn header;
    void *header_user;
    bool nonmodal;
} cui_sheet_composition_v1;
/* A supplied header replaces the visible title and runs once during successful
 * submission, before the scrolling body. The callback and userdata are borrowed
 * for this call. Title still names the panel (empty uses "Sheet"). Close and
 * description stay in their usual positions. Balance true with surface_end. */
bool cui_sheet_begin_composed_v1(cui_context *, const cui_theme *, cui_surface_state *,
                                 cui_str title, cui_str description, cui_surface_options,
                                 cui_sheet_composition_v1);
typedef struct {
    cui_sheet_presentation_v1 presentation;
    cui_sheet_header_fn header;
    void *header_user;
    cui_sheet_input_v1 input;
} cui_sheet_composition_v2;
/* Same title, header, insets and begin/end contract as the V1 composition.
 * Both nonmodal policies omit the backdrop, including during exit. */
bool cui_sheet_begin_composed_v2(cui_context *, const cui_theme *, cui_surface_state *,
                                 cui_str title, cui_str description, cui_surface_options,
                                 cui_sheet_composition_v2);
/* Opt-in source anchor/offset/arrow consumption; requires POPOVER state. LEGACY
 * delegates surface_begin and ignores inactive position fields. Balance true
 * with surface_end. Invalid active geometry returns false before state update.
 * Arrow is decoration only: panel-only hit/dismiss/semantic bounds are retained.
 * Arrow fill follows refinement (NONE without explicit background uses popover);
 * 1px theme-text alpha26 outline is omitted for NONE. Corner inset uses theme
 * radius, not refined radius. Arrow clips to options.viewport and host viewport,
 * inherits panel opacity, paints after panel contents at its layer. Logical
 * positioning retains fractions; no host pixel snapping. Portable bounded-miter
 * mesh raster/AA differs from GPUI PathBuilder; exact pixel parity is not claimed.
 * Arrow payload/paint-command capacity failure balances internal boxes and
 * suppresses frame draw output. Layout-node capacity follows the existing Core
 * contract (balanced failure, potentially partial ordinary paint). Later frames
 * may retry. No legacy public struct ABI change. */
bool cui_popover_begin(cui_context *, const cui_theme *, cui_surface_state *, cui_str title,
                       cui_str description, cui_surface_options, cui_popover_position);
/* Same composition and positioning contract with an explicit outside-focus policy. */
bool cui_popover_begin_with_outside_focus(cui_context *, const cui_theme *, cui_surface_state *,
                                          cui_str title, cui_str description, cui_surface_options,
                                          cui_popover_position, cui_popover_outside_focus);
typedef enum {
    CUI_POPOVER_DISMISS_CLOSE_BUTTON_V1,
    CUI_POPOVER_DISMISS_ESCAPE_V1,
    CUI_POPOVER_DISMISS_OUTSIDE_PRESS_V1,
    CUI_POPOVER_DISMISS_REQUEST_V1
} cui_popover_dismiss_cause_v1;
typedef struct {
    cui_component_event_metadata event;
    cui_popover_dismiss_cause_v1 cause;
    cui_surface_result close_result;
    bool current_open, requested_open;
    cui_event_type event_type;                     /* Present with CUI_COMPONENT_EVENT_HAS_INDEX. */
    cui_key key;                                   /* Present for keyboard source. */
    unsigned modifiers;                            /* Present for keyboard or pointer source. */
    cui_pointer_activation_sample pointer;         /* Raw sample for pointer source. */
    cui_accessibility_action accessibility_action; /* Present for accessibility source. */
} cui_popover_dismiss_request_v1;
typedef bool (*cui_popover_dismiss_fn_v1)(void *user, const cui_popover_dismiss_request_v1 *);
typedef struct {
    cui_id trigger;
    bool open;
    cui_popover_dismiss_fn_v1 on_dismiss;
    void *user;
} cui_popover_control_v1;
typedef struct {
    bool valid;           /* Arguments passed preflight. */
    bool submitted;       /* Balance with surface_end, even if a child later closes. */
    bool open;            /* Actual surface state when begin returned. */
    size_t request_count; /* Number of synchronous policy calls in this begin. */
    cui_surface_result accepted_close;
} cui_popover_control_result_v1;
/* Submit once per frame with a stable nonzero trigger distinct from the
 * Popover ID. The owner supplies open each frame. Synchronization is silent;
 * owner close restores focus if still inside the panel. Set options.decide
 * and decision_user to NULL. A false or missing policy vetoes dismissal.
 * A true policy closes immediately with legacy focus/result/observer timing.
 * The application can update its model in the handler or from accepted_close.
 * Approval neither consumes input nor prevents platform defaults. Policy
 * userdata and request are borrowed through the call; copy the request by
 * value to defer processing. The legacy on_close keeps its existing lifetime.
 * No recursive submission, surface mutation or context teardown in callbacks.
 * Invalid preflight leaves state unchanged. Resource/overlay admission may
 * fail after preflight; use submitted to balance composition. */
cui_popover_control_result_v1 cui_popover_begin_controlled_v1(
    cui_context *, const cui_theme *, cui_surface_state *, cui_str title, cui_str description,
    cui_surface_options, cui_popover_position, cui_popover_outside_focus, cui_popover_control_v1);
/* Call after submitting an enabled trigger with a stable interactive ID, in
 * its scope. Consumes unconsumed secondary pointer downs routed to that exact
 * ID, coalesced into one true per frame. Routing uses the prior clipped layout.
 * False leaves input untouched. The caller chooses whether to open or close.
 * Does not alter focus, invoke callbacks or control host default behavior. */
bool cui_popover_take_secondary_press(cui_context *, cui_id trigger);
/* After submitting the trigger and optional panel, update the trigger's current
 * controls/expanded details. Pass the begin result for this frame, or false
 * when omitting the panel. Call when closed, too. Only an admitted panel opened
 * for this trigger is linked. Button, Link and MenuItem triggers also publish
 * the Dialog popup marker in both states. Other semantic details are preserved. Returns false
 * for a missing trigger, invalid state/IDs or use outside active submission.
 * Does not move focus, consume input or dispatch callbacks. */
bool cui_popover_link_trigger(cui_context *, const cui_surface_state *, cui_id trigger,
                              bool admitted);
void cui_surface_end(cui_context *);
/* Close the body and begin a fixed footer row; surface_end closes the footer. */
void cui_surface_footer_begin(cui_context *, const cui_theme *);
/* Complete confirmation composition. Results persist until explicitly taken. */
void cui_alert_dialog(cui_context *, const cui_theme *, cui_surface_state *, cui_str title,
                      cui_str description, cui_str confirm, cui_str cancel, cui_surface_options);
#ifdef __cplusplus
}
#endif
#endif
