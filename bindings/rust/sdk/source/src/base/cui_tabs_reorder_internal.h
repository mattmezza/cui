/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABS_REORDER_INTERNAL_H
#define CUI_TABS_REORDER_INTERNAL_H
#include "cui/cui_tabs_events.h"

/* Copy the final admitted move independently of the current insertion marker. */
typedef struct {
    cui_id moved, before;
    size_t event_index;
    cui_component_event_source source;
} cui_tab_drop;

/* Test the previous layout, projecting by the current submission's scroll delta. */
bool cui_tab_drag_destination(cui_context *, const cui_choice_item *, size_t count,
                              cui_tabs_options, float x, float y, float scroll_delta,
                              cui_id *before);
bool cui_base_tabs_reorder(cui_context *, const cui_choice_item *, size_t count, cui_id *selected,
                           cui_tabs_options, bool keyboard_reorder, cui_tab_drop *,
                           cui_id drag_scope);
cui_tabs_event_result cui_base_tabs_observe(cui_context *, cui_id target, const cui_choice_item *,
                                            size_t count, cui_id *selected, cui_tabs_options,
                                            cui_tabs_handler, bool keyboard_reorder, cui_tab_drop *,
                                            cui_id drag_scope);
cui_tabs_reorder_request_v1 cui_tabs_copy_move(cui_context *, cui_id target, cui_tab_drop);

#endif
