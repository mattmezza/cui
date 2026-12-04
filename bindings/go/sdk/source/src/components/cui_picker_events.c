/* SPDX-License-Identifier: MIT */
#include "cui/cui_picker_events.h"
#include "../base/cui_picker_composition_internal.h"
#include "../base/cui_picker_observer_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_input_private.h"
#include "cui_picker_events_internal.h"
#include "cui_picker_paint_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char draft[CUI_DATE_RANGE_NUMERIC_CAPACITY], format[CUI_DATE_RANGE_NUMERIC_CAPACITY];
    cui_edit *edit;
    cui_input_state input;
    cui_date_selection last_value;
    bool range;
    uint64_t last_frame;
    cui_date_entry_submission validation;
} cui_date_entry_draft;

static const cui_id cui_date_entry_namespace = UINT64_C(0x57607909202bc8ee);

typedef struct {
    cui_calendar_options calendar;
    cui_date_selection value;
    bool range;
    cui_date_entry_result *result;
    cui_date_entry_submission validation;
    cui_component_event_metadata metadata;
} cui_date_entry_observation;

static void cui_date_entry_destroy(void *user) {
    cui_date_entry_draft *draft = user;
    cui_edit_destroy(draft->edit);
}

static bool cui_date_entry_date_or_empty(cui_date value) {
    return (!value.year && !value.month && !value.day) || cui_date_valid(value);
}

static bool cui_date_entry_message_valid(cui_str message) {
    return !message.length ||
           (message.length <= CUI_DATE_PATTERN_OUTPUT_LIMIT && message.data &&
            !memchr(message.data, 0, message.length) && cui_edit_valid_utf8(message));
}

static bool cui_date_entry_changed(cui_date_selection a, cui_date_selection b) {
    return cui_date_compare(a.start, b.start) || cui_date_compare(a.end, b.end);
}

static void cui_date_entry_format(char *text, size_t capacity, cui_date_selection value,
                                  const cui_date_locale *locale) {
    size_t bytes = cui_date_format_locale(value.start, locale, text, capacity);
    const size_t join_size = sizeof(CUI_DATE_RANGE_NUMERIC_SEPARATOR) - 1;
    if (!cui_date_valid(value.end) || bytes >= capacity || join_size >= capacity - bytes)
        return;
    memcpy(text + bytes, CUI_DATE_RANGE_NUMERIC_SEPARATOR, join_size);
    bytes += join_size;
    cui_date_format_locale(value.end, locale, text + bytes, capacity - bytes);
}

static void cui_date_entry_example(char format[CUI_DATE_RANGE_NUMERIC_CAPACITY], bool range,
                                   const cui_date_locale *locale) {
    const size_t capacity = range ? CUI_DATE_RANGE_NUMERIC_CAPACITY : CUI_DATE_NUMERIC_CAPACITY;
    const cui_date_selection example =
        range ? (cui_date_selection){.start = {2000, 12, 1}, .end = {2000, 12, 31}}
              : (cui_date_selection){.start = {2000, 12, 31}};
    cui_date_entry_format(format, capacity, example, locale);
}

enum {
    CUI_DATE_ENTRY_MESSAGE_CAPACITY = CUI_DATE_RANGE_NUMERIC_CAPACITY +
    sizeof("Enter a range like ")
};

static cui_str cui_date_entry_message(cui_date_entry_submission validation, bool range,
                                      const char *format, cui_date_entry_options options,
                                      char text[CUI_DATE_ENTRY_MESSAGE_CAPACITY]) {
    if (validation == CUI_DATE_ENTRY_NONE)
        return (cui_str){0};
    if (validation != CUI_DATE_ENTRY_INVALID) {
        if (options.unavailable_message.length)
            return options.unavailable_message;
        return cui_string(range ? "The start or end date is unavailable"
                                : "This date is unavailable");
    }
    if (options.invalid_message.length)
        return options.invalid_message;
    snprintf(text, CUI_DATE_ENTRY_MESSAGE_CAPACITY,
             range ? "Enter a range like %s" : "Enter a date like %s", format);
    return cui_string(text);
}

static cui_input_options cui_date_entry_input(cui_date_entry_options options) {
    return (cui_input_options){.width = options.width,
                               .design_size = options.design_size,
                               .disabled = options.calendar.disabled,
                               .clipboard = options.clipboard};
}

bool cui_picker_date_entry_height(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_date_selection value, bool range,
                                  cui_date_entry_options options, bool submitted, float *height) {
    cui_input_metrics metrics;
    if (!cui_input_measure(cui_date_entry_input(options), theme->font_size, &metrics) ||
        options.width < 0)
        return false;
    *height = metrics.height;
    const cui_date_entry_draft *draft = cui_resource_find(ui, id, cui_date_entry_namespace);
    if (!draft || !draft->edit || draft->validation == CUI_DATE_ENTRY_NONE)
        return true;
    const uint64_t frame = cui_frame_sequence(ui);
    if (submitted) {
        if (draft->last_frame != frame)
            return true;
    } else {
        if (!frame || draft->last_frame != frame - 1 || draft->range != range ||
            cui_date_entry_changed(draft->last_value, value))
            return true;
        char format[CUI_DATE_RANGE_NUMERIC_CAPACITY];
        cui_date_entry_example(format, range, options.calendar.locale);
        if (strcmp(draft->format, format))
            return true;
    }
    char text[CUI_DATE_ENTRY_MESSAGE_CAPACITY];
    const cui_str message =
        cui_date_entry_message(draft->validation, range, draft->format, options, text);
    const float width = options.width > 0 ? options.width : 280;
    float message_height;
    if (!cui_core_measure_paragraph_height(ui, message, theme->font_size, 0, (cui_text_style){0},
                                           CUI_TEXT_WRAP_WORDS, width, &message_height))
        return false;
    *height += truncf(fminf(theme->gap, 65535)) + message_height;
    return true;
}

static void cui_date_entry_observe(void *user, const cui_component_text_event *event) {
    cui_date_entry_observation *observation = user;
    if (event->event.kind == CUI_COMPONENT_EVENT_CHANGE) {
        observation->validation = CUI_DATE_ENTRY_NONE;
        return;
    }
    if (event->event.kind != CUI_COMPONENT_EVENT_SUBMIT || !event->has_text)
        return;
    cui_date_entry_result *result = observation->result;
    cui_date_selection candidate = {0};
    const cui_date_locale *locale = observation->calendar.locale;
    bool parsed = observation->range ? cui_date_range_parse_locale(event->text, locale, &candidate)
                                     : cui_date_parse_locale(event->text, locale, &candidate.start);
    if (!parsed) {
        result->submission = CUI_DATE_ENTRY_INVALID;
    } else if (!cui_calendar_date_enabled(candidate.start, observation->calendar) ||
               (observation->range &&
                !cui_calendar_date_enabled(candidate.end, observation->calendar))) {
        result->submission = CUI_DATE_ENTRY_UNAVAILABLE;
    } else {
        result->submission = CUI_DATE_ENTRY_ACCEPTED;
        if (cui_date_entry_changed(candidate, observation->value)) {
            observation->value = candidate;
            observation->metadata = event->event;
            observation->metadata.kind = CUI_COMPONENT_EVENT_CHANGE;
        }
    }
    if (result->submission == CUI_DATE_ENTRY_ACCEPTED) {
        ++result->accepted_count;
        observation->validation = CUI_DATE_ENTRY_NONE;
    } else {
        ++result->rejected_count;
        observation->validation = result->submission;
    }
}

static cui_date_entry_result cui_date_entry_common(cui_context *ui, cui_id id,
                                                   const cui_theme *theme, cui_str name,
                                                   cui_date *start, cui_date *end,
                                                   cui_date_entry_options options,
                                                   cui_date_selection_handler handler) {
    if (!cui_frame_is_submitting(ui) || !id || !theme || !start || !name.data || !name.length)
        return (cui_date_entry_result){.error = CUI_EDIT_INVALID_ARGUMENT};
    const bool range = end != NULL;
    const size_t capacity = range ? CUI_DATE_RANGE_NUMERIC_CAPACITY : CUI_DATE_NUMERIC_CAPACITY;
    const cui_date_selection previous = {.start = *start, .end = range ? *end : (cui_date){0}};
    cui_calendar_options calendar = options.calendar;
    cui_str separator;
    cui_input_metrics metrics;
    cui_input_options input = cui_date_entry_input(options);
    if (!isfinite(options.width) || !isfinite(theme->gap) || theme->gap < 0 ||
        !cui_input_measure(input, theme->font_size, &metrics) ||
        !cui_date_entry_date_or_empty(previous.start) ||
        !cui_date_entry_date_or_empty(previous.end) ||
        (cui_date_valid(previous.end) &&
         (!cui_date_valid(previous.start) || cui_date_compare(previous.start, previous.end) > 0)) ||
        !cui_date_entry_date_or_empty(calendar.minimum) ||
        !cui_date_entry_date_or_empty(calendar.maximum) ||
        (cui_date_valid(calendar.minimum) && cui_date_valid(calendar.maximum) &&
         cui_date_compare(calendar.minimum, calendar.maximum) > 0) ||
        !cui_picker_date_numeric(&separator, calendar.locale) ||
        !cui_date_entry_message_valid(options.invalid_message) ||
        !cui_date_entry_message_valid(options.unavailable_message))
        return (cui_date_entry_result){.error = CUI_EDIT_INVALID_ARGUMENT};
    char format[CUI_DATE_RANGE_NUMERIC_CAPACITY];
    cui_date_entry_example(format, range, calendar.locale);
    cui_date_entry_draft *draft = cui_resource_get(ui, id, cui_date_entry_namespace, sizeof(*draft),
                                                   NULL, cui_date_entry_destroy);
    uint64_t frame = cui_frame_sequence(ui);
    if (!draft)
        return (cui_date_entry_result){.error = CUI_EDIT_CAPACITY};
    if (frame && frame == draft->last_frame)
        return (cui_date_entry_result){.error = CUI_EDIT_INVALID_ARGUMENT};
    if (!draft->edit || draft->range != range ||
        cui_date_entry_changed(draft->last_value, previous) || strcmp(draft->format, format) ||
        (frame && frame - 1 != draft->last_frame)) {
        cui_date_entry_destroy(draft);
        *draft = (cui_date_entry_draft){.last_value = previous, .range = range};
        strcpy(draft->format, format);
        cui_date_entry_format(draft->draft, capacity, previous, calendar.locale);
        draft->edit = cui_edit_create((cui_edit_config){.buffer = draft->draft,
                                                        .capacity = capacity,
                                                        .history_bytes = 1024,
                                                        .max_history_steps = 8});
        if (!draft->edit)
            return (cui_date_entry_result){.error = CUI_EDIT_CAPACITY};
    }
    if (frame)
        draft->last_frame = frame;

    cui_date_entry_result result = {0};
    cui_date_entry_observation observation = {.calendar = calendar,
                                              .value = previous,
                                              .range = range,
                                              .result = &result,
                                              .validation = draft->validation};
    input.placeholder = cui_string(format);
    float width = options.width < 0 ? -1 : options.width > 0 ? options.width : 280;
    cui_begin_box(ui, 0, (cui_box){.width = width, .gap = theme->gap});
    result.error =
        cui_input_private_reduce(
            ui, id, theme, name, draft->edit, &draft->input, NULL, &input, NULL, (cui_rect){0},
            false,
            (cui_component_text_handler){.callback = cui_date_entry_observe, .user = &observation},
            NULL)
            .control.error;
    draft->validation = observation.validation;
    char error[CUI_DATE_ENTRY_MESSAGE_CAPACITY];
    const cui_str message =
        cui_date_entry_message(draft->validation, range, format, options, error);
    if (message.length) {
        input.invalid = true;
        /* This is an ordinary single-line textbox with no password or readonly policy. */
        cui_set_semantic_details(ui, id,
                                 (cui_semantic_details){.invalid = true, .description = message});
    }
    (void)cui_set_semantic_text_value_v1(ui, id, cui_edit_get_text(draft->edit));
    cui_input_paint(ui, id, theme, name, draft->edit, &draft->input, input);
    if (message.length)
        (void)cui_text_paragraph_colored(ui, message, theme->font_size, theme->danger, 0,
                                         (cui_text_style){0}, true, NULL, 0);
    cui_end_box(ui);

    result.changed = cui_date_entry_changed(previous, observation.value);
    if (result.changed) {
        *start = observation.value.start;
        if (range)
            *end = observation.value.end;
        draft->last_value = observation.value;
        if (handler.on_change) {
            const cui_date_selection_change event = {
                .event = observation.metadata, .previous = previous, .value = observation.value};
            result.change_count = 1;
            handler.on_change(handler.user, &event);
        }
    }
    return result;
}

cui_date_entry_result cui_date_entry(cui_context *ui, cui_id id, const cui_theme *theme,
                                     cui_str name, cui_date *value, cui_date_entry_options options,
                                     cui_date_selection_handler handler) {
    return cui_date_entry_common(ui, id, theme, name, value, NULL, options, handler);
}

cui_date_entry_result cui_date_range_entry(cui_context *ui, cui_id id, const cui_theme *theme,
                                           cui_str name, cui_date_selection *value,
                                           cui_date_entry_options options,
                                           cui_date_selection_handler handler) {
    if (!value)
        return (cui_date_entry_result){.error = CUI_EDIT_INVALID_ARGUMENT};
    return cui_date_entry_common(ui, id, theme, name, &value->start, &value->end, options, handler);
}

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
    cui_date_picker_handlers handlers, bool track_anchor, cui_picker_popup_view view,
    cui_date_picker_popup_result *popup_result) {
    cui_picker_event_result result = {0};
    if (!ui || !trigger || !theme || !state || !selection)
        return result;
    cui_date_selection before = *selection;
    uint64_t frame = !options.disabled && !options.calendar.disabled && cui_frame_paint_enabled(ui)
                         ? cui_frame_sequence(ui)
                         : 0;
    cui_picker_trigger_format format = {.pattern = presentation.pattern};
    cui_picker_popup_trace trace = {0};
    cui_date_picker_popup_event popup = {0};
    result.changed = cui_picker_date_picker_styled(
        ui, trigger, theme, name, state, selection, options, extension,
        format.pattern.length ? &format : NULL, presentation, track_anchor, view,
        popup_result && cui_frame_sequence(ui) ? &trace : NULL);
    if (popup_result)
        *popup_result = cui_picker_popup_finish(ui, trigger, state->overlay.open, &trace, &popup);
    cui_date_selection_handler handler = handlers.selection;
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
    if (popup_result)
        cui_picker_popup_deliver(popup_result, handlers.popup, &popup);
    return result;
}

cui_date_picker_present_result cui_date_picker_present_events(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_handlers handlers) {
    cui_date_picker_present_result result = {0};
    result.selection = cui_date_picker_present_common(
        ui, trigger, theme, name, state, selection, options, extension, presentation, handlers,
        true, (cui_picker_popup_view){0}, &result.popup);
    return result;
}

cui_date_picker_present_result cui_date_picker_present_scrollable_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_picker_presentation_v1 presentation,
    const cui_scrollbar_style *style, cui_date_picker_handlers handlers) {
    cui_date_picker_present_result result = {0};
    result.selection = cui_date_picker_present_common(
        ui, trigger, theme, name, state, selection, options, extension, presentation, handlers,
        true, (cui_picker_popup_view){.style = style, .responsive = true}, &result.popup);
    return result;
}

cui_picker_event_result cui_date_picker_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_state *state, cui_date_selection *selection, cui_date_picker_options options,
    cui_date_picker_calendar_options extension, cui_date_picker_presentation_v1 presentation,
    cui_date_selection_handler handler) {
    return cui_date_picker_present_common(
        ui, trigger, theme, name, state, selection, options, extension, presentation,
        (cui_date_picker_handlers){.selection = handler}, true, (cui_picker_popup_view){0}, NULL);
}
cui_picker_event_result
cui_date_picker_present(cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
                        cui_date_picker_state *state, cui_date_selection *selection,
                        cui_date_picker_options options, cui_date_picker_calendar_options extension,
                        cui_str pattern, cui_date_selection_handler handler) {
    return cui_date_picker_present_common(
        ui, trigger, theme, name, state, selection, options, extension,
        (cui_date_picker_presentation_v1){.pattern = pattern},
        (cui_date_picker_handlers){.selection = handler}, false, (cui_picker_popup_view){0}, NULL);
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
