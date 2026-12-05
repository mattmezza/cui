/* SPDX-License-Identifier: MIT */
#ifndef CUI_COMMAND_EVENTS_H
#define CUI_COMMAND_EVENTS_H
#include "cui_background.h"
#include "cui_command.h"
#include "cui_component_events.h"
#include "cui_kbd.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    cui_component_event_metadata event;
    bool has_previous;
    cui_command_index previous, value;
} cui_command_selection_change;
typedef struct {
    cui_component_event_metadata event;
    cui_str value; /* Raw borrowed UTF-8, only through callback; copy explicitly. */
} cui_command_query_change;
typedef struct {
    cui_component_event_metadata event;
    cui_command_index value;
} cui_command_activation;
typedef struct {
    cui_component_event_metadata event; /* REQUEST, not completed host dismissal. */
} cui_command_cancel_request;
typedef void (*cui_command_selection_change_fn)(void *, const cui_command_selection_change *);
typedef void (*cui_command_query_change_fn)(void *, const cui_command_query_change *);
typedef void (*cui_command_activation_fn)(void *, const cui_command_activation *);
typedef void (*cui_command_cancel_request_fn)(void *, const cui_command_cancel_request *);
typedef struct {
    cui_command_selection_change_fn on_selection;
    cui_command_query_change_fn on_query;
    cui_command_activation_fn on_activate;
    cui_command_cancel_request_fn on_cancel;
    void *user;
} cui_command_event_handler;
typedef struct {
    bool control; /* Exact legacy bool; false may mean unchanged, not invalid. */
    bool count_overflow;
    size_t selection_count, query_count, activation_count, cancel_request_count;
} cui_command_event_result;
/* Contextless Base operations carry PROGRAMMATIC target-only metadata. Zero
 * target rejects before mutation; other validation/return policies remain legacy.
 * Rebuild freezes paths, observes raw query BEFORE any legacy hook, then old
 * select -> new selection -> old query. Other pointer-free observers follow old
 * hooks; confirm snapshots identity before action -> captured old confirm -> new.
 * Missing observer ignores user. Query text borrows only through its callback;
 * use cui_component_event_copy_utf8 for retention. Other payloads are copyable.
 * New handlers must not mutate/rebind active state/editor/model/resources, recurse,
 * destroy resources or unwind across C. Copy facts/change unrelated flags and
 * defer teardown. Legacy hook mutations retain their existing timing/lifetimes. */
cui_command_event_result cui_command_rebuild_events(cui_command_state *, cui_id target,
                                                    const cui_command_entry *, size_t,
                                                    cui_str query, bool query_changed,
                                                    cui_command_options, cui_command_event_handler);
cui_command_event_result cui_command_select_events(cui_command_state *, cui_id target,
                                                   cui_command_index, bool scroll,
                                                   cui_command_options, cui_command_event_handler);
cui_command_event_result cui_command_move_events(cui_command_state *, cui_id target, bool forward,
                                                 cui_command_options, cui_command_event_handler);
cui_command_event_result cui_command_confirm_events(cui_command_state *, cui_id target,
                                                    cui_command_options, cui_command_event_handler);
/* Styled leading editor-hash rebuild stays PROGRAMMATIC, even under passive
 * ancestry. UI observers require a proven ordinary active frame. Aggregate query
 * and hover have UNKNOWN/frame-only cause; row activation uses unique genuine
 * evidence or frame-only ambiguity. Old hook ordering and early query exception
 * remain unchanged. Empty-query cancel observer does not close/consume Escape. */
cui_command_event_result cui_command_events(cui_context *, cui_id, const cui_theme *,
                                            cui_command_state *, const cui_command_entry *, size_t,
                                            cui_command_options, cui_command_event_handler);
typedef struct {
    cui_command_activation activation;
    cui_id action;
} cui_command_host_activation_v1;
typedef struct {
    /* Read-only identity lookup. Zero leaves the item without a hosted action. */
    cui_id (*identify)(void *, cui_command_index, const cui_command_item *);
    void (*dispatch)(void *, const cui_command_host_activation_v1 *);
    void *user;
    cui_kbd_binding_source bindings;
    bool mac_symbols;
} cui_command_action_host_v1;
/* Both host hooks must be present. An explicit item.action takes precedence.
 * Hosted dispatch replaces the item action at its synchronous action boundary.
 * The captured old confirm and event observer still run afterward. Result counts
 * count observers only. The pointer-free dispatch record can be copied by value.
 * The host and userdata are borrowed during the call. Hooks may inspect current
 * state and copy work to the owner. Defer active model edits and teardown. */
cui_command_event_result cui_command_confirm_with_actions_v1(cui_command_state *, cui_id target,
                                                             cui_command_options,
                                                             cui_command_event_handler,
                                                             const cui_command_action_host_v1 *);
/* Styled default rows resolve a binding in FOCUS (input ID when searchable,
 * palette ID otherwise), then GLOBAL. Custom rows own their hint presentation.
 * Identify and lookup may run during composition independently of dispatch.
 * The host owns action registration, shortcut dispatch and deferred work. */
cui_command_event_result cui_command_with_actions_v1(cui_context *, cui_id, const cui_theme *,
                                                     cui_command_state *, const cui_command_entry *,
                                                     size_t, cui_command_options,
                                                     cui_command_event_handler,
                                                     const cui_command_action_host_v1 *);
typedef bool (*cui_command_owner_current_fn)(void *user);
typedef struct {
    cui_command_action_host_v1 actions;
    cui_command_owner_current_fn owner_is_current;
} cui_command_action_host_v2;
/* The optional read-only predicate uses actions.user. False before confirmation
 * skips action and observers. False after an executed action suppresses legacy
 * confirmation and typed activation, while the Base control result remains true.
 * The predicate gates confirmations only. Input consumption stays independent.
 * Keep all borrowed data and the active UI alive through the call. Retire the
 * owner logically during dispatch and perform teardown after the call. */
cui_command_event_result cui_command_confirm_with_actions_v2(cui_command_state *, cui_id target,
                                                             cui_command_options,
                                                             cui_command_event_handler,
                                                             const cui_command_action_host_v2 *);
cui_command_event_result cui_command_with_actions_v2(cui_context *, cui_id, const cui_theme *,
                                                     cui_command_state *, const cui_command_entry *,
                                                     size_t, cui_command_options,
                                                     cui_command_event_handler,
                                                     const cui_command_action_host_v2 *);
typedef struct {
    const cui_background *frame, *frame_disabled;
    const cui_background *result, *result_selected, *result_disabled;
} cui_command_backgrounds;
typedef struct {
    unsigned frame_rejected_phases, result_rejected_phases; /* 1u << cui_state_background_phase */
} cui_command_background_status;
/* Draw V2 override for the palette and its action rows. Disabled takes
 * precedence over selected; a missing/invalid brush keeps that phase's theme
 * fill. Headings and separators keep their paint. Brushes are copied before
 * any callbacks. Status is optional, zeroed on entry, and reports invalid
 * supplied values only when the V2 background feature is available.
 * The existing typed events and optional V2 action owner keep their timing. */
cui_command_event_result
cui_command_with_backgrounds_v1(cui_context *, cui_id, const cui_theme *, cui_command_state *,
                                const cui_command_entry *, size_t, cui_command_options,
                                cui_command_event_handler, const cui_command_action_host_v2 *,
                                cui_command_backgrounds, cui_command_background_status *);

typedef enum {
    CUI_COMMAND_PART_FRAME_V1,
    CUI_COMMAND_PART_SEARCH_V1,
    CUI_COMMAND_PART_RESULT_V1
} cui_command_part_v1;
enum {
    CUI_COMMAND_STYLE_BACKGROUND_V1 = 1u << 0,
    CUI_COMMAND_STYLE_BORDER_V1 = 1u << 1,
    CUI_COMMAND_STYLE_CORNERS_V1 = 1u << 2
};
typedef struct {
    uint32_t fields; /* Explicit zero or transparent values are supported. */
    cui_color background, border;
    cui_border_edges border_widths;
    cui_corner_radii corners;
} cui_command_part_style_v1;
typedef struct {
    cui_command_part_style_v1 frame, search, result;
    cui_command_backgrounds backgrounds;
    const cui_background *search_normal, *search_focused, *search_disabled;
} cui_command_surfaces_v1;
typedef struct {
    unsigned rejected_parts; /* 1u << cui_command_part_v1; invalid fields or lengths. */
    cui_command_background_status backgrounds;
    unsigned search_rejected_phases; /* 1u << cui_state_background_phase. */
} cui_command_surface_status_v1;
/* Named Search bar paint box, submitted only by a searchable palette. Editing
 * and focus still belong to cui_command_input_id. */
cui_id cui_command_search_surface_id(cui_id);
/* Scalar styles work in Draw V1 and V2. Active lengths are finite [0,4096]
 * logical pixels. Frame border widths also set its physical inner insets.
 * Search and result borders paint inside their existing geometry. Parts with
 * no style retain the default. The result style applies only to action rows.
 * A result's solid fill applies when it is unhighlighted.
 * Negotiated Draw V2 brushes override a part's solid fill for their phase.
 * Search uses disabled > focused > normal. Missing or invalid brushes keep
 * the solid fill for that phase. Values are snapshotted before callbacks.
 * Invalid parts and brushes fall back independently and set status bits.
 * NULL surfaces means ordinary paint. Existing events keep their timing. */
cui_command_event_result
cui_command_with_surfaces_v1(cui_context *, cui_id, const cui_theme *, cui_command_state *,
                             const cui_command_entry *, size_t, cui_command_options,
                             cui_command_event_handler, const cui_command_action_host_v2 *,
                             const cui_command_surfaces_v1 *, cui_command_surface_status_v1 *);

typedef enum {
    CUI_COMMAND_RESULT_TEXT_NORMAL,
    CUI_COMMAND_RESULT_TEXT_SELECTED,
    CUI_COMMAND_RESULT_TEXT_DISABLED
} cui_command_result_text_phase;
typedef struct {
    cui_command_surfaces_v1 surfaces;
    const cui_text_paint *result_text, *result_selected_text, *result_disabled_text;
} cui_command_surfaces_v2;
typedef struct {
    cui_command_surface_status_v1 surfaces;
    unsigned rejected_text_phases; /* 1u << cui_command_result_text_phase */
} cui_command_surface_status_v2;
/* Optional solid or linear paint for single-line built-in result titles.
 * Disabled takes precedence over selected. NULL keeps each phase's own
 * fallback foreground. The visible prefix and ellipsis share one gradient.
 * Text paint and stops are snapshotted before callbacks. Invalid paint
 * falls back independently and sets its status bit before callbacks.
 * Result geometry, search input, headings, shortcut hints and custom
 * content use their existing layout and paint contracts. */
cui_command_event_result
cui_command_with_surfaces_v2(cui_context *, cui_id, const cui_theme *, cui_command_state *,
                             const cui_command_entry *, size_t, cui_command_options,
                             cui_command_event_handler, const cui_command_action_host_v2 *,
                             const cui_command_surfaces_v2 *, cui_command_surface_status_v2 *);
typedef enum {
    CUI_COMMAND_TEXT_SEARCH_V1,
    CUI_COMMAND_TEXT_RESULT_V1,
    CUI_COMMAND_TEXT_GROUP_V1,
    CUI_COMMAND_TEXT_EMPTY_V1,
    CUI_COMMAND_TEXT_PART_COUNT_V1
} cui_command_text_part_v1;
typedef struct {
    cui_text_defaults_v2 parts[CUI_COMMAND_TEXT_PART_COUNT_V1];
} cui_command_typography_v1;
typedef struct {
    cui_command_surfaces_v2 surfaces;
    cui_command_typography_v1 typography;
} cui_command_surfaces_v3;
typedef struct {
    cui_command_surface_status_v2 surfaces;
    unsigned rejected_text_parts; /* 1u << cui_command_text_part_v1 */
} cui_command_surface_status_v3;
/* Independently override fields of the four built-in text roles. Absent fields
 * keep their usual inheritance, explicit resets match box defaults. Result
 * foreground applies to enabled, unselected titles. State paint still takes
 * precedence. Group and Empty tints affect only their built-in text. The Search
 * tint applies to editable text; placeholder and disabled colors use the theme.
 * Custom slots and shortcuts retain their own typography. Measure and paint
 * share resolved metrics. Invalid roles fall back independently; all typography
 * is copied before callbacks. NULL keeps the ordinary presentation. */
cui_command_event_result
cui_command_with_surfaces_v3(cui_context *, cui_id, const cui_theme *, cui_command_state *,
                             const cui_command_entry *, size_t, cui_command_options,
                             cui_command_event_handler, const cui_command_action_host_v2 *,
                             const cui_command_surfaces_v3 *, cui_command_surface_status_v3 *);
#ifdef __cplusplus
}
#endif
#endif
