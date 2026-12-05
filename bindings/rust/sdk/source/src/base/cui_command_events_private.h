/* SPDX-License-Identifier: MIT */
#ifndef CUI_COMMAND_EVENTS_PRIVATE_H
#define CUI_COMMAND_EVENTS_PRIVATE_H
#include "cui/cui_command_events.h"
typedef struct {
    cui_id target;
    cui_command_event_handler handler;
    cui_command_event_result result;
    cui_component_event_metadata cause;
    bool has_cause, suppress;
    const cui_command_action_host_v1 *host;
    cui_command_owner_current_fn owner_is_current;
} cui_command_events_private_observer;
static inline cui_id cui_command_host_action(const cui_command_action_host_v1 *host,
                                             cui_command_index index,
                                             const cui_command_item *item) {
    return host && host->identify && host->dispatch && !item->action
               ? host->identify(host->user, index, item)
               : 0;
}
bool cui_command_events_private_rebuild(cui_command_state *, const cui_command_entry *, size_t,
                                        cui_str, bool, cui_command_options,
                                        cui_command_events_private_observer *);
bool cui_command_events_private_select(cui_command_state *, cui_command_index, bool,
                                       cui_command_options, cui_command_events_private_observer *);
bool cui_command_events_private_move(cui_command_state *, bool, cui_command_options,
                                     cui_command_events_private_observer *);
bool cui_command_events_private_confirm(cui_command_state *, cui_command_options,
                                        cui_command_events_private_observer *);
/* Optional bridge identity for a styled action row. The model's public
 * indices and callback payloads keep their existing meaning. */
typedef cui_id (*cui_command_row_identity_fn)(const cui_command_item *);
typedef bool (*cui_command_row_binding_fn)(const cui_command_item *, cui_kbd_stroke *,
                                           cui_kbd_options *);
typedef void (*cui_command_row_paint_fn)(cui_context *, cui_id, const cui_command_item *,
                                         cui_state_background_phase);
typedef const cui_command_part_style_v1 *(*cui_command_row_style_fn)(const cui_command_item *);
/* Retained slot content can use the current width. Negative defers to layout. */
typedef void (*cui_command_slot_render_fn)(cui_context *, float width, void *);
bool cui_command_private_style_valid(const cui_command_part_style_v1 *);
typedef struct {
    bool search_keys_only;
    bool replace_search;
    bool silent_query_sync;
    bool update_highlight;
    bool suppress_hover_highlight;
    cui_command_index highlight;
    const cui_command_part_style_v1 *frame_style, *search_style, *result_style;
    const cui_state_background_snapshot *frame_backgrounds, *search_backgrounds,
        *result_backgrounds;
    const cui_text_paint *result_text[CUI_COMMAND_RESULT_TEXT_DISABLED + 1];
    const cui_command_typography_v1 *typography;
    cui_command_row_style_fn style_result;
    cui_command_row_paint_fn paint_result;
    cui_command_slot_render_fn render_slot;
    void *header_slot, *footer_slot, *empty_slot;
    float empty_slot_height;
} cui_command_render_policy;
cui_command_event_result
cui_command_events_private_render(cui_context *, cui_id, const cui_theme *, cui_command_state *,
                                  const cui_command_entry *, size_t, cui_command_options,
                                  cui_command_event_handler, cui_command_row_identity_fn,
                                  cui_command_row_binding_fn, cui_command_render_policy);
#endif
