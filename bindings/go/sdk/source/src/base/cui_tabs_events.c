/* SPDX-License-Identifier: MIT */
#include "cui/cui_tabs_events.h"
#include "cui_tabs_reorder_internal.h"

cui_tabs_event_result cui_base_tabs_observe(cui_context *ui, cui_id target,
                                            const cui_choice_item *items, size_t count,
                                            cui_id *selected, cui_tabs_options options,
                                            cui_tabs_handler handler, bool keyboard_reorder,
                                            cui_tab_drop *drop, cui_id drag_scope) {
    cui_tabs_event_result result = {0};
    if (!ui || !target || !selected)
        return result;
    cui_id previous = *selected;
    bool observe = !options.disabled && cui_frame_paint_enabled(ui);
    uint64_t frame = observe ? cui_frame_sequence(ui) : 0;
    result.changed = cui_base_tabs_reorder(ui, items, count, selected, options, keyboard_reorder,
                                           drop, drag_scope);
    if (frame && handler.on_change && previous != *selected) {
        cui_tabs_selection_change event = {.event = {.kind = CUI_COMPONENT_EVENT_CHANGE,
                                                     .target = target,
                                                     .source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                                                     .flags = CUI_COMPONENT_EVENT_HAS_FRAME,
                                                     .frame_sequence = frame},
                                           .previous = previous,
                                           .value = *selected};
        handler.on_change(handler.user, &event);
        result.change_count = 1;
    }
    return result;
}

cui_tabs_event_result cui_base_tabs_events(cui_context *ui, cui_id target,
                                           const cui_choice_item *items, size_t count,
                                           cui_id *selected, cui_tabs_options options,
                                           cui_tabs_handler handler) {
    return cui_base_tabs_observe(ui, target, items, count, selected, options, handler, false, NULL,
                                 0);
}

cui_tabs_reorder_request_v1 cui_tabs_copy_move(cui_context *ui, cui_id target, cui_tab_drop drop) {
    cui_tabs_reorder_request_v1 move = {0};
    uint64_t frame = drop.moved ? cui_frame_sequence(ui) : 0;
    if (frame && cui_frame_paint_enabled(ui) &&
        cui_component_event_init(&move.event, CUI_COMPONENT_EVENT_REQUEST, target, drop.source)) {
        (void)cui_component_event_set_frame_index(&move.event, frame, drop.event_index);
        move.moved = drop.moved;
        move.before = drop.before;
    }
    return move;
}

cui_tabs_reorder_result_v1 cui_base_tabs_reorder_events_v1(cui_context *ui, cui_id target,
                                                           const cui_choice_item *items,
                                                           size_t count, cui_id *selected,
                                                           cui_tabs_options options,
                                                           cui_tabs_handler handler) {
    cui_tab_drop drop = {0};
    cui_tabs_event_result selection =
        cui_base_tabs_observe(ui, target, items, count, selected, options, handler, true, &drop, 0);
    return (cui_tabs_reorder_result_v1){selection, cui_tabs_copy_move(ui, target, drop)};
}
