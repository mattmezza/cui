/* SPDX-License-Identifier: MIT */
#include "cui/cui_date_time_picker.h"
#include "../base/cui_picker_composition_internal.h"
#include "../base/cui_picker_observer_internal.h"
#include "cui/cui_components.h"
#include "cui_date_time_picker_internal.h"
#include "cui_picker_paint_internal.h"
#include "cui_text_defaults_internal.h"
#include "cui_text_overflow_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
cui_date_time_picker_result cui_datetime_reduce(cui_context *, cui_id, cui_id, cui_id, cui_str,
                                                cui_date_time_picker_state *, cui_date_time_value *,
                                                cui_date_time_picker_options, cui_date_time_value *,
                                                cui_picker_trigger_format *,
                                                cui_picker_popup_trace *);
cui_date_time_picker_event_result cui_datetime_notify_change(cui_date_time_picker_result,
                                                             cui_date_time_picker_handler, uint64_t,
                                                             cui_id, cui_date_time_value,
                                                             const cui_date_time_value *);

cui_str cui_picker_date_time_caption(cui_date_time_value value, cui_date_time_picker_options o,
                                     cui_str formatted, char text[240]) {
    if (formatted.length)
        return formatted;
    if (!cui_date_valid(value.date))
        return o.picker.placeholder.length ? o.picker.placeholder : cui_string("Select date/time");
    char date[200], time_text[16];
    cui_date_format_locale(value.date, o.picker.calendar.locale, date, sizeof date);
    if (o.twelve_hour) {
        const unsigned hour = value.time.hour % 12 ? value.time.hour % 12 : 12;
        const char *period = value.time.hour >= 12 ? "PM" : "AM";
        if (o.precision == CUI_DATE_TIME_SECOND)
            snprintf(time_text, sizeof time_text, "%02u:%02u:%02u %s", hour, value.time.minute,
                     value.time.second, period);
        else
            snprintf(time_text, sizeof time_text, "%02u:%02u %s", hour, value.time.minute, period);
    } else
        cui_time_format(value.time, o.precision == CUI_DATE_TIME_SECOND, time_text,
                        sizeof time_text);
    snprintf(text, 240, "%s %s", date, time_text);
    return cui_string(text);
}

static cui_date_time_picker_result
cui_datetime_styled(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                    cui_date_time_picker_state *s, cui_date_time_value *v,
                    cui_date_time_picker_options o, cui_date_time_value *before_input,
                    cui_picker_trigger_format *format, cui_date_picker_presentation_v1 presentation,
                    bool track_anchor, cui_picker_popup_view view, cui_picker_popup_trace *popup) {
    if (!ui || !t || !s || !v)
        return (cui_date_time_picker_result){0};
    if (!isfinite(t->font_size) || t->font_size <= 0 || !isfinite(t->padding) || t->padding < 0 ||
        !isfinite(t->gap) || t->gap < 0 || !isfinite(t->radius) || t->radius < 0)
        return (cui_date_time_picker_result){0};
    float row = 32 * t->font_size / 16;
    float segments = 2 + (o.precision == CUI_DATE_TIME_SECOND) + o.twelve_hour;
    float width = segments * (2 * t->font_size + 4) + (segments - 1) * 4 +
                  (o.precision == CUI_DATE_TIME_SECOND ? 2 : 1) * t->font_size + 4 * t->padding;
    const cui_time_options clock_options = {.seconds = o.precision == CUI_DATE_TIME_SECOND,
                                            .twelve_hour = o.twelve_hour};
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const bool scoped = (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) != 0;
    cui_picker_time_presentation clock = {0};
    float time_height = t->font_size * 2.5f + 2 * t->padding;
    if (scoped) {
        clock = cui_picker_time_prepare(ui, t, clock_options, defaults);
        width = fmaxf(width, clock.size.width + 2 * t->padding);
        time_height = clock.size.height + clock.line_height;
        const cui_control_label_type preset = cui_control_label_typography(
            ui, defaults, 14 * (t->font_size / 16), 17.5f * (t->font_size / 16), true);
        row = fmaxf(
            row,
            fmaxf(cui_control_label_line_extent(ui, preset),
                  cui_measure_text_ex(ui, cui_string("Mg"), preset.size, preset.style).height));
    }
    float extra_height = o.preset_count * (row + t->gap) + time_height + 3 * t->gap;
    cui_picker_popup_layout layout =
        cui_picker_popup_resolve(t, &o.picker, view, width, extra_height);
    if (!layout.usable && !view.responsive)
        return (cui_date_time_picker_result){0};
    bool viewport_disabled = !layout.usable && !o.picker.disabled;
    o.picker.disabled |= !layout.usable;
    bool was_open = s->actions.picker.overlay.open;
    cui_id root = cui_date_picker_calendar_id(trigger);
    const bool passive = cui_picker_inline_passive(ui, view);
    cui_date_time_picker_result r = {.valid = passive};
    if (passive) {
        o.picker.disabled = true;
        if (format)
            format->length =
                cui_date_time_format_pattern(v->date, v->time, o.picker.calendar.locale,
                                             format->pattern, format->text, sizeof format->text);
    } else {
        r = cui_datetime_reduce(ui, trigger, root, cui_date_time_picker_time_id(trigger), name, s,
                                v, o, before_input, format, popup);
        if (!r.valid)
            return r;
        cui_picker_popup_viewport_reason(popup, viewport_disabled);
    }
    char text[240];
    const cui_str formatted = cui_picker_trigger_text(format);
    const cui_str label = cui_picker_date_time_caption(*v, o, formatted, text);
    if (!passive && view.responsive && !formatted.length && cui_date_valid(v->date))
        cui_set_semantic_details(ui, trigger,
                                 (cui_semantic_details){.description = label,
                                                        .expanded = s->actions.picker.overlay.open,
                                                        .controls = s->actions.picker.overlay.id});
    cui_picker_paint_date_button(ui, trigger, t, label, o.picker.width > 0 ? o.picker.width : 240,
                                 o.picker.disabled, false, presentation);
    if (o.cleanable && cui_date_valid(v->date))
        cui_picker_paint_date_button(ui, o.clear_id, t, o.clear_label, 0, o.picker.disabled, true,
                                     presentation);
    if (passive)
        return r;
    cui_picker_popup_scope scope;
    const cui_str popup_name = name.length ? name : cui_string("Select date and time");
    if (!cui_picker_popup_begin(ui, trigger, t, &s->actions.picker.overlay, popup_name,
                                o.picker.viewport, layout, track_anchor, was_open, &scope))
        return r;
    cui_calendar_options child = o.picker.calendar;
    child.range = false;
    child.disabled = child.disabled || o.picker.disabled;
    cui_calendar_submit_ex(ui, root, &s->actions.picker.calendar, s->actions.calendar_value.dates,
                           child, o.calendar.presentation);
    cui_picker_actions_paint(ui, root, t, &s->actions.picker.calendar,
                             &s->actions.calendar_value.dates, child, o.calendar.presentation);
    const cui_id time = cui_date_time_picker_time_id(trigger);
    const cui_str caption = o.time_label.length ? o.time_label : cui_string("Time");
    if (scoped) {
        const cui_text_ellipsis_options label = {.width = layout.content.width - 2 * t->padding,
                                                 .font_size = clock.font,
                                                 .color = t->muted,
                                                 .text_style = clock.style};
        if (cui_measure_text_ex(ui, caption, clock.font, clock.style).width <= label.width ||
            !cui_text_ellipsis_passive(ui, time ^ UINT64_C(0x8074beb4a04c2339), caption, label,
                                       clock.line_height))
            cui_text_line(ui, caption, clock.font, t->muted, clock.line_height, clock.style);
    } else
        cui_text(ui, caption, t->font_size, t->muted);
    cui_date_time_picker_submit_time(ui, time, s, v, o);
    cui_time_options clock_paint = clock_options;
    clock_paint.disabled = o.picker.disabled;
    cui_picker_time_paint_prepared(ui, time, t, &v->time, clock_paint, scoped ? &clock : NULL);
    cui_date_time_picker_submit_presets(ui, s, o);
    for (size_t i = 0; i < o.preset_count; i++) {
        if (view.responsive)
            cui_set_tab_stop(ui, o.presets[i].id, true);
        cui_button_paint(ui, o.presets[i].id, t, o.presets[i].label,
                         (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                              .width = layout.content.width - 2 * t->padding,
                                              .height = scoped ? row : 0,
                                              .disabled = o.picker.disabled});
    }
    if (!was_open) {
        cui_id focus =
            s->actions.picker.calendar.view == CUI_CALENDAR_YEARS
                ? (cui_calendar_year_enabled(s->actions.picker.calendar.year_cursor, child)
                       ? cui_calendar_year_id(root, s->actions.picker.calendar.year_cursor)
                       : cui_calendar_navigation_id(root, 5))
            : s->actions.picker.calendar.view == CUI_CALENDAR_MONTHS
                ? cui_calendar_month_id(root, s->actions.picker.calendar.month_cursor)
                : cui_calendar_day_id(root, s->actions.picker.calendar.cursor);
        cui_focus(ui, focus);
    }
    cui_picker_popup_end(ui, t, &scope);
    return r;
}

cui_date_time_picker_result cui_date_time_picker(cui_context *ui, cui_id trigger,
                                                 const cui_theme *t, cui_str name,
                                                 cui_date_time_picker_state *s,
                                                 cui_date_time_value *v,
                                                 cui_date_time_picker_options o) {
    return cui_datetime_styled(ui, trigger, t, name, s, v, o, NULL, NULL,
                               (cui_date_picker_presentation_v1){0}, false,
                               (cui_picker_popup_view){0}, NULL);
}

static cui_date_time_picker_event_result cui_date_time_picker_present_common(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, cui_date_time_picker_handlers handlers,
    bool track_anchor, cui_picker_popup_view view, cui_date_picker_popup_result *popup_result) {
    uint64_t frame = o.picker.disabled ? 0 : cui_frame_sequence(ui);
    cui_date_time_value before_input = {0};
    cui_picker_popup_trace trace = {.inline_popup = view.inline_popup,
                                    .inline_clear = o.cleanable ? o.clear_id : 0};
    cui_date_picker_popup_event popup = {0};
    cui_picker_trigger_format format = {.pattern = presentation.pattern};
    cui_date_time_picker_result control = cui_datetime_styled(
        ui, trigger, t, name, s, v, o, &before_input, format.pattern.length ? &format : NULL,
        presentation, track_anchor, view, popup_result ? &trace : NULL);
    if (popup_result && s)
        *popup_result =
            cui_picker_popup_finish(ui, trigger, s->actions.picker.overlay.open, &trace, &popup);
    cui_date_time_picker_event_result result =
        cui_datetime_notify_change(control, handlers.selection, frame, trigger, before_input, v);
    if (popup_result)
        cui_picker_popup_deliver(popup_result, handlers.popup, &popup);
    return result;
}

cui_date_time_picker_present_result cui_date_time_picker_present_events(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, cui_date_time_picker_handlers handlers) {
    cui_date_time_picker_present_result result = {0};
    result.selection =
        cui_date_time_picker_present_common(ui, trigger, t, name, s, v, o, presentation, handlers,
                                            true, (cui_picker_popup_view){0}, &result.popup);
    return result;
}

cui_date_time_picker_present_result cui_picker_date_time_present_scrollable(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, const cui_scrollbar_style *style,
    bool inline_popup, cui_date_time_picker_handlers handlers) {
    cui_date_time_picker_present_result result = {0};
    result.selection = cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, presentation, handlers, true,
        (cui_picker_popup_view){.style = style, .responsive = true, .inline_popup = inline_popup},
        &result.popup);
    return result;
}

cui_date_time_picker_present_result cui_date_time_picker_present_scrollable_v1(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, const cui_scrollbar_style *style,
    cui_date_time_picker_handlers handlers) {
    return cui_picker_date_time_present_scrollable(ui, trigger, t, name, s, v, o, presentation,
                                                   style, false, handlers);
}

cui_date_time_picker_event_result cui_date_time_picker_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, presentation,
        (cui_date_time_picker_handlers){.selection = handler}, true, (cui_picker_popup_view){0},
        NULL);
}
cui_date_time_picker_event_result
cui_date_time_picker_present(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                             cui_date_time_picker_state *s, cui_date_time_value *v,
                             cui_date_time_picker_options o, cui_str pattern,
                             cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, (cui_date_picker_presentation_v1){.pattern = pattern},
        (cui_date_time_picker_handlers){.selection = handler}, false, (cui_picker_popup_view){0},
        NULL);
}

cui_date_time_picker_event_result
cui_date_time_picker_events(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                            cui_date_time_picker_state *s, cui_date_time_value *v,
                            cui_date_time_picker_options o, cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present(ui, trigger, t, name, s, v, o, (cui_str){0}, handler);
}
