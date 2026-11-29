/* SPDX-License-Identifier: MIT */
#include "cui/cui_picker_events.h"
#include "../base/cui_picker_composition_internal.h"
#include "cui_picker_paint_internal.h"
cui_calendar_event_result cui_calendar_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_calendar_state *state,
                                              cui_date_selection *selection,
                                              cui_calendar_options options,
                                              cui_date_selection_handler handler) {
    cui_calendar_event_result result = {0};
    if (!ui || !id || !theme || !state || !selection)
        return result;
    cui_date_selection before = *selection;
    uint64_t frame = !options.disabled && cui_frame_paint_enabled(ui) ? cui_frame_sequence(ui) : 0;
    result.control = cui_calendar(ui, id, theme, state, selection, options);
    if (frame && handler.on_change &&
        (cui_date_compare(before.start, selection->start) ||
         cui_date_compare(before.end, selection->end))) {
        cui_date_selection_change event = {.event = {.kind = CUI_COMPONENT_EVENT_CHANGE,
                                                     .target = id,
                                                     .source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                                                     .flags = CUI_COMPONENT_EVENT_HAS_FRAME,
                                                     .frame_sequence = frame},
                                           .previous = before,
                                           .value = *selection};
        handler.on_change(handler.user, &event);
        result.change_count = 1;
    }
    return result;
}

static cui_picker_event_result cui_date_picker_present_common(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_picker_presentation_v1 presentation,
    cui_date_selection_handler handler, bool track_anchor) {
    cui_picker_event_result result = {0};
    if (!ui || !trigger || !theme || !state || !selection)
        return result;
    cui_date_selection before = *selection;
    uint64_t frame = !options.disabled && !options.calendar.disabled && cui_frame_paint_enabled(ui)
                         ? cui_frame_sequence(ui)
                         : 0;
    cui_picker_trigger_format format = {.pattern = presentation.pattern};
    result.changed = cui_picker_date_picker_styled(
        ui, trigger, theme, name, state, selection, options, extension,
        format.pattern.length ? &format : NULL, presentation, track_anchor);
    if (frame && handler.on_change &&
        (cui_date_compare(before.start, selection->start) ||
         cui_date_compare(before.end, selection->end))) {
        cui_date_selection_change event = {.event = {.kind = CUI_COMPONENT_EVENT_CHANGE,
                                                     .target = trigger,
                                                     .source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                                                     .flags = CUI_COMPONENT_EVENT_HAS_FRAME,
                                                     .frame_sequence = frame},
                                           .previous = before,
                                           .value = *selection};
        handler.on_change(handler.user, &event);
        result.change_count = 1;
    }
    return result;
}

cui_picker_event_result cui_date_picker_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_picker_presentation_v1 presentation,
    cui_date_selection_handler handler) {
    return cui_date_picker_present_common(ui, trigger, theme, name, state, selection, options,
                                          extension, presentation, handler, true);
}
cui_picker_event_result
cui_date_picker_present(cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
                        cui_date_picker_state *state, cui_date_selection *selection,
                        cui_date_picker_options options, cui_date_picker_calendar_options extension,
                        cui_str pattern, cui_date_selection_handler handler) {
    return cui_date_picker_present_common(
        ui, trigger, theme, name, state, selection, options, extension,
        (cui_date_picker_presentation_v1){.pattern = pattern}, handler, false);
}
cui_picker_event_result cui_date_picker_ex_events(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_selection_handler handler) {
    return cui_date_picker_present(ui, trigger, theme, name, state, selection, options, extension,
                                   (cui_str){0}, handler);
}
cui_picker_event_result
cui_date_picker_events(cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
                       cui_date_picker_state *state, cui_date_selection *selection,
                       cui_date_picker_options options, cui_date_selection_handler handler) {
    return cui_date_picker_ex_events(ui, trigger, theme, name, state, selection, options,
                                     (cui_date_picker_calendar_options){0}, handler);
}

cui_picker_event_result cui_color_picker_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                                cui_color_state *state, cui_color *color,
                                                cui_color_picker_options options,
                                                cui_color_handler handler) {
    cui_picker_event_result result = {0};
    if (!ui || !id || !state || !color || !theme)
        return result;
    cui_color before = *color;
    uint64_t frame = !options.disabled && !options.readonly && cui_frame_paint_enabled(ui)
                         ? cui_frame_sequence(ui)
                         : 0;
    result.changed = cui_color_picker(ui, id, theme, state, color, options);
    if (frame && handler.on_change &&
        (before.r != color->r || before.g != color->g || before.b != color->b ||
         before.a != color->a)) {
        cui_color_change event = {.event = {.kind = CUI_COMPONENT_EVENT_CHANGE,
                                            .target = id,
                                            .source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                                            .flags = CUI_COMPONENT_EVENT_HAS_FRAME,
                                            .frame_sequence = frame},
                                  .previous = before,
                                  .value = *color};
        handler.on_change(handler.user, &event);
        result.change_count = 1;
    }
    return result;
}

cui_picker_event_result cui_time_field_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_str name, cui_time_state *state, cui_time *time,
                                              cui_time_options options, cui_time_handler handler) {
    cui_picker_event_result result = {0};
    if (!ui || !id || !state || !time || !theme)
        return result;
    cui_time before = *time;
    uint64_t frame = !options.disabled && !options.readonly && cui_frame_paint_enabled(ui)
                         ? cui_frame_sequence(ui)
                         : 0;
    result.changed = cui_time_field(ui, id, theme, name, state, time, options);
    if (frame && handler.on_change &&
        (before.hour != time->hour || before.minute != time->minute ||
         before.second != time->second)) {
        cui_time_change event = {.event = {.kind = CUI_COMPONENT_EVENT_CHANGE,
                                           .target = id,
                                           .source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                                           .flags = CUI_COMPONENT_EVENT_HAS_FRAME,
                                           .frame_sequence = frame},
                                 .previous = before,
                                 .value = *time};
        handler.on_change(handler.user, &event);
        result.change_count = 1;
    }
    return result;
}
