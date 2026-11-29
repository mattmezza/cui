/* SPDX-License-Identifier: MIT */
#ifndef CUI_PICKER_OBSERVER_INTERNAL_H
#define CUI_PICKER_OBSERVER_INTERNAL_H
#include "cui/cui_picker_events.h"
static inline cui_component_event_metadata cui_picker_popup_metadata(cui_context *ui, cui_id id,
                                                                     size_t index) {
    cui_component_event_metadata event = {0};
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    if (index < count) {
        switch (events[index].type) {
        case CUI_EVENT_POINTER_DOWN:
        case CUI_EVENT_POINTER_UP:
            source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            break;
        case CUI_EVENT_KEY_DOWN:
        case CUI_EVENT_KEY_UP:
            source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
            break;
        case CUI_EVENT_ACCESSIBILITY_ACTION:
            source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
            break;
        default:
            break;
        }
    }
    cui_component_event_init(&event, CUI_COMPONENT_EVENT_LIFECYCLE, id, source);
    event.frame_sequence = cui_frame_sequence(ui);
    if (event.frame_sequence)
        event.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    if (index < count)
        cui_component_event_set_frame_index(&event, event.frame_sequence, index);
    return event;
}
static inline cui_date_picker_popup_result
cui_picker_popup_finish(cui_context *ui, cui_id id, bool before, bool open,
                        const cui_picker_popup_trace *trace, cui_date_picker_popup_event *event) {
    bool changed = trace->reason && before != open;
    if (changed)
        *event =
            (cui_date_picker_popup_event){.event = cui_picker_popup_metadata(ui, id, trace->index),
                                          .reason = trace->reason,
                                          .open = open};
    return (cui_date_picker_popup_result){.open = open, .changed = changed};
}
static inline void cui_picker_popup_deliver(cui_date_picker_popup_result *result,
                                            cui_date_picker_popup_handler handler,
                                            const cui_date_picker_popup_event *event) {
    if (result->changed && handler.on_change) {
        handler.on_change(handler.user, event);
        result->event_count = 1;
    }
}
#endif
