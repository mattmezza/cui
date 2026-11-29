/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_EVENTS_H
#define CUI_PICKER_EVENTS_H
#include "cui_component_events.h"
#include "cui_date_picker_calendar.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Pointer-free applied date selection. Calendar and DatePicker observers report
 * the target and active frame. Date entry can also report the originating Enter. */
typedef struct {
    cui_component_event_metadata event;
    cui_date_selection previous, value;
} cui_date_selection_change;
typedef void (*cui_date_selection_change_fn)(void *, const cui_date_selection_change *);
typedef struct {
    cui_date_selection_change_fn on_change;
    void *user;
} cui_date_selection_handler;

typedef enum {
    CUI_DATE_ENTRY_NONE = 0,
    CUI_DATE_ENTRY_ACCEPTED,
    CUI_DATE_ENTRY_INVALID,
    CUI_DATE_ENTRY_UNAVAILABLE
} cui_date_entry_submission;
typedef struct {
    /* Only locale, minimum, maximum, is_disabled/disabled_user and disabled
     * apply. The same options can be supplied to a separate Calendar picker. */
    cui_calendar_options calendar;
    float width; /* Standard Input width policy. */
    cui_design_size design_size;
    const cui_platform *clipboard;
    /* Optional localized feedback. Empty messages use the default English
     * text. UTF-8, at most CUI_DATE_PATTERN_OUTPUT_LIMIT bytes each. */
    cui_str invalid_message, unavailable_message;
} cui_date_entry_options;
typedef struct {
    cui_edit_result error;
    cui_date_entry_submission submission; /* Outcome of the last Enter this frame. */
    size_t accepted_count, rejected_count;
    bool changed;        /* Net change of the caller's date. */
    size_t change_count; /* Actual optional CHANGE calls. */
} cui_date_entry_result;
/* Single Gregorian date or zero for empty. Standard Input editing, then each
 * admitted Enter validates the draft in order. A failed submission keeps both
 * the draft and the committed date. The context owns draft/history by stable id.
 * External date/format changes and omission discard the draft. The observer runs
 * synchronously after paint, once for a net change, with the last transition's
 * input evidence. Both endpoints in the payload have a zero end. Borrowed
 * options/handler follow the normal date observer mutation/lifetime contract. */
cui_date_entry_result cui_date_entry(cui_context *, cui_id, const cui_theme *, cui_str name,
                                     cui_date *, cui_date_entry_options,
                                     cui_date_selection_handler);
/* Same editor, lifetime and aggregation as cui_date_entry for an empty,
 * partial-start or complete ordered selection. Enter accepts only complete
 * "start .. end" input. It validates both endpoints and commits without
 * exposing a partial change. An unavailable endpoint rejects the whole draft.
 * Calendar range phase and popup focus are owned by the caller. */
cui_date_entry_result cui_date_range_entry(cui_context *, cui_id, const cui_theme *, cui_str name,
                                           cui_date_selection *, cui_date_entry_options,
                                           cui_date_selection_handler);

typedef struct {
    cui_calendar_result control; /* Exact legacy aggregate result. */
    size_t change_count;         /* Zero or one actual observer invocation. */
} cui_calendar_event_result;
/* Each calls its legacy operation once, then notifies at the outer return.
 * Reduce-only does not submit semantics; Base does; Styled also paints first.
 * Date comparison uses cui_date_compare on both endpoints, including zero dates.
 * Missing observer still edits; unused user ignored. Passive/disabled work retains
 * legacy maintenance but never notifies. No submit-only observer is provided.
 * Required nonnull pointers/nonzero id are checked before legacy calls.
 * Do not mutate/free/rebind active state, selection, options/policy resources or
 * context, nor recursively submit UI in the observer. Defer teardown until outer
 * return plus frame/render consumption. Unrelated application flags may change. */
cui_calendar_event_result cui_calendar_reduce_events(cui_context *, cui_id, cui_calendar_state *,
                                                     cui_date_selection *, cui_calendar_options,
                                                     cui_date_selection_handler);
cui_calendar_event_result cui_base_calendar_events(cui_context *, cui_id, cui_calendar_state *,
                                                   cui_date_selection *, cui_calendar_options,
                                                   cui_date_selection_handler);
cui_calendar_event_result cui_calendar_events(cui_context *, cui_id, const cui_theme *,
                                              cui_calendar_state *, cui_date_selection *,
                                              cui_calendar_options, cui_date_selection_handler);
/* DatePicker wraps the entire outer operation, with trigger-ID metadata.
 * Popup open/close and same-date activation alone do not emit CHANGE. */
typedef struct {
    bool changed;        /* Exact Styled legacy bool, including false on late errors. */
    size_t change_count; /* Zero or one actual callback. */
} cui_picker_event_result;
cui_calendar_event_result cui_base_date_picker_events(cui_context *, cui_id trigger,
                                                      cui_id calendar, cui_str name,
                                                      cui_date_picker_state *, cui_date_selection *,
                                                      cui_date_picker_options,
                                                      cui_date_selection_handler);
cui_picker_event_result cui_date_picker_events(cui_context *, cui_id trigger, const cui_theme *,
                                               cui_str name, cui_date_picker_state *,
                                               cui_date_selection *, cui_date_picker_options,
                                               cui_date_selection_handler);
/* Same observer and payload with Calendar presentation and behavior forwarding.
 * The control result is the exact _ex result, including a late Styled false. */
cui_calendar_event_result
cui_base_date_picker_ex_events(cui_context *, cui_id trigger, cui_id calendar, cui_str name,
                               cui_date_picker_state *, cui_date_selection *,
                               cui_date_picker_options, cui_date_picker_calendar_options,
                               cui_date_selection_handler);
cui_picker_event_result cui_date_picker_ex_events(cui_context *, cui_id trigger, const cui_theme *,
                                                  cui_str name, cui_date_picker_state *,
                                                  cui_date_selection *, cui_date_picker_options,
                                                  cui_date_picker_calendar_options,
                                                  cui_date_selection_handler);
/* Custom trigger display for each date endpoint. A usable borrowed pattern
 * preserves name and publishes the displayed selection as its description.
 * An empty or invalid pattern uses normal presentation. The optional handler
 * observes applied dates with the same contract as _ex_events. */
cui_picker_event_result cui_date_picker_present(cui_context *, cui_id trigger, const cui_theme *,
                                                cui_str name, cui_date_picker_state *,
                                                cui_date_selection *, cui_date_picker_options,
                                                cui_date_picker_calendar_options, cui_str pattern,
                                                cui_date_selection_handler);
/* Same value observer and Calendar behavior, with opt-in Styled button paint. */
cui_picker_event_result cui_date_picker_present_v1(cui_context *, cui_id trigger, const cui_theme *,
                                                   cui_str name, cui_date_picker_state *,
                                                   cui_date_selection *, cui_date_picker_options,
                                                   cui_date_picker_calendar_options,
                                                   cui_date_picker_presentation_v1,
                                                   cui_date_selection_handler);
/* A net transition of the caller-owned DatePicker overlay during active
 * submission. The event targets the trigger. Routed input supplies its source
 * and frame/index. Disabled and invalid viewport carry only frame evidence. */
typedef struct {
    cui_component_event_metadata event;
    cui_date_picker_popup_reason reason;
    bool open;
} cui_date_picker_popup_event;
typedef void (*cui_date_picker_popup_fn)(void *, const cui_date_picker_popup_event *);
typedef struct {
    cui_date_picker_popup_fn on_change;
    void *user;
} cui_date_picker_popup_handler;
typedef struct {
    cui_date_selection_handler selection;
    cui_date_picker_popup_handler popup;
} cui_date_picker_handlers;
typedef struct {
    bool open;          /* Final overlay model state. */
    bool changed;       /* Net open/close transition during active submission. */
    size_t event_count; /* Zero or one actual popup callback. */
} cui_date_picker_popup_result;
typedef struct {
    cui_calendar_event_result selection;
    cui_date_picker_popup_result popup;
} cui_base_date_picker_present_result;
typedef struct {
    cui_picker_event_result selection;
    cui_date_picker_popup_result popup;
} cui_date_picker_present_result;
/* Observe once after the picker operation and its selection callback. Base
 * callers compose their popup after return. A same-date confirmation can close;
 * a complete open/close cycle in one call is silent. Omitted, inert and layout-
 * only submissions never notify. Direct overlay updates before the call set
 * its baseline. The lifetime/mutation rules above apply to both handlers. */
cui_base_date_picker_present_result
cui_base_date_picker_present_events(cui_context *, cui_id trigger, cui_id calendar, cui_str name,
                                    cui_date_picker_state *, cui_date_selection *,
                                    cui_date_picker_options, cui_date_picker_calendar_options,
                                    cui_date_picker_handlers);
cui_date_picker_present_result
cui_date_picker_present_events(cui_context *, cui_id trigger, const cui_theme *, cui_str name,
                               cui_date_picker_state *, cui_date_selection *,
                               cui_date_picker_options, cui_date_picker_calendar_options,
                               cui_date_picker_presentation_v1, cui_date_picker_handlers);
/* Scrollable Styled popup for single dates and ranges. Calendar cells can
 * compact to 20 logical pixels. The scrollbar style is borrowed for this
 * call, or inherited from the theme with NULL. A viewport too small to use
 * disables the trigger and can close an open popup with INVALID_VIEWPORT.
 * Scrolling alone reports no selection or lifecycle event. */
cui_date_picker_present_result cui_date_picker_present_scrollable_v1(
    cui_context *, cui_id trigger, const cui_theme *, cui_str name, cui_date_picker_state *,
    cui_date_selection *, cui_date_picker_options, cui_date_picker_calendar_options,
    cui_date_picker_presentation_v1, const cui_scrollbar_style *, cui_date_picker_handlers);
/* Applied RGBA only. Latent HSV/capture/synchronization changes are not CHANGE. */
typedef struct {
    cui_component_event_metadata event;
    cui_color previous, value;
} cui_color_change;
typedef void (*cui_color_change_fn)(void *, const cui_color_change *);
typedef struct {
    cui_color_change_fn on_change;
    void *user;
} cui_color_handler;
cui_picker_event_result cui_base_color_picker_events(cui_context *, cui_id, cui_color_state *,
                                                     cui_color *, cui_color_picker_options,
                                                     cui_color_handler);
cui_picker_event_result cui_color_picker_events(cui_context *, cui_id, const cui_theme *,
                                                cui_color_state *, cui_color *,
                                                cui_color_picker_options, cui_color_handler);
/* Applied final time only. Draft/focus changes and net-zero edits are silent.
 * Calls the complete legacy operation once, then observes after semantics (Base)
 * or paint (Styled). UNKNOWN cause, proven active frame only, no input index.
 * Payload copies by value; handler/user borrowed. The lifetime and mutation
 * restrictions above apply. Disabled/readonly/passive/inert never notify.
 * Missing observer preserves edits. Invalid time, including hidden seconds,
 * retains legacy rejection. No request/commit/submit or IME contract is added. */
typedef struct {
    cui_component_event_metadata event;
    cui_time previous, value;
} cui_time_change;
typedef void (*cui_time_change_fn)(void *, const cui_time_change *);
typedef struct {
    cui_time_change_fn on_change;
    void *user;
} cui_time_handler;
cui_picker_event_result cui_base_time_field_events(cui_context *, cui_id, cui_str, cui_time_state *,
                                                   cui_time *, cui_time_options, cui_time_handler);
cui_picker_event_result cui_time_field_events(cui_context *, cui_id, const cui_theme *, cui_str,
                                              cui_time_state *, cui_time *, cui_time_options,
                                              cui_time_handler);
#ifdef __cplusplus
}
#endif
#endif
