/* SPDX-License-Identifier: MIT */
#include "cui/cui_date_picker_actions.h"
#include "../base/cui_picker_composition_internal.h"
#include "../base/cui_picker_observer_internal.h"
#include "cui/cui_components.h"
#include "cui_date_picker_actions_internal.h"
#include "cui_picker_paint_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
cui_date_picker_actions_result
cui_date_actions_reduce(cui_context *, cui_id, cui_id, cui_str, cui_date_picker_actions_state *,
                        cui_date_picker_value *, cui_date_picker_actions_options,
                        cui_picker_trigger_format *, cui_picker_popup_trace *);
cui_date_picker_actions_event_result
cui_date_actions_notify_change(cui_date_picker_actions_result, cui_date_picker_actions_handler,
                               uint64_t, cui_id, cui_date_picker_value, cui_date_picker_value);
cui_date_picker_actions_result
cui_picker_date_actions_styled(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                               cui_date_picker_actions_state *s, cui_date_picker_value *v,
                               cui_date_picker_actions_options o, cui_picker_trigger_format *format,
                               cui_date_picker_presentation_v1 presentation, bool track_anchor,
                               cui_picker_popup_view view, cui_picker_popup_trace *popup) {
    if (!t || !s || !v)
        return (cui_date_picker_actions_result){0};
    if (!isfinite(t->font_size) || t->font_size <= 0 || !isfinite(t->padding) || t->padding < 0 ||
        !isfinite(t->gap) || t->gap < 0 || !isfinite(t->radius) || t->radius < 0)
        return (cui_date_picker_actions_result){0};
    float row = 32 * t->font_size / 16;
    cui_picker_popup_layout layout =
        cui_picker_popup_resolve(t, &o.picker, view, 0, o.preset_count * (row + t->gap));
    if (!view.responsive && o.preset_count && !layout.usable)
        return (cui_date_picker_actions_result){0};
    bool viewport_disabled =
        view.responsive && !layout.usable && !o.picker.disabled && !o.picker.calendar.disabled;
    o.picker.disabled |= view.responsive && !layout.usable;
    bool was_open = s->picker.overlay.open;
    cui_id root = cui_date_picker_calendar_id(trigger);
    const bool passive = cui_picker_inline_passive(ui, view);
    cui_date_picker_actions_result r = {.valid = passive};
    if (passive) {
        o.picker.disabled = true;
        cui_picker_format_dates(format, v->dates.start, v->dates.end, o.picker.calendar.locale);
    } else {
        r = cui_date_actions_reduce(ui, trigger, root, name, s, v, o, format, popup);
        if (!r.valid)
            return r;
        cui_picker_popup_viewport_reason(popup, viewport_disabled);
    }
    char text[200], end[96];
    cui_str label = cui_picker_trigger_text(format);
    if (!label.length && cui_date_valid(v->dates.start)) {
        cui_date_format_locale(v->dates.start, o.picker.calendar.locale, text, sizeof text);
        if (v->shape == CUI_DATE_PICKER_RANGE && cui_date_valid(v->dates.end)) {
            cui_date_format_locale(v->dates.end, o.picker.calendar.locale, end, sizeof end);
            size_t n = strlen(text);
            snprintf(text + n, sizeof text - n, " / %s", end);
        }
        label = cui_string(text);
    } else if (!label.length)
        label = o.picker.placeholder.length ? o.picker.placeholder : cui_string("Select date");
    cui_picker_paint_date_button(ui, trigger, t, label, o.picker.width > 0 ? o.picker.width : 240,
                                 o.picker.disabled, false, presentation);
    if (o.cleanable && cui_date_valid(v->dates.start))
        cui_picker_paint_date_button(ui, o.clear_id, t, o.clear_label, 0, o.picker.disabled, true,
                                     presentation);
    if (passive)
        return r;
    cui_picker_popup_scope scope;
    const cui_str popup_name = name.length ? name : cui_string("Select date");
    if (!cui_picker_popup_begin(ui, trigger, t, &s->picker.overlay, popup_name, o.picker.viewport,
                                layout, track_anchor, was_open, &scope))
        return r;
    cui_calendar_options child = o.picker.calendar;
    child.range = s->calendar_value.shape == CUI_DATE_PICKER_RANGE;
    child.disabled = child.disabled || o.picker.disabled;
    cui_calendar_submit_ex(ui, root, &s->picker.calendar, s->calendar_value.dates, child,
                           o.calendar.presentation);
    cui_picker_actions_paint(ui, root, t, &s->picker.calendar, &s->calendar_value.dates, child,
                             o.calendar.presentation);
    cui_date_picker_actions_submit_presets(ui, s, o);
    for (size_t i = 0; i < o.preset_count; i++) {
        if (view.responsive)
            cui_set_tab_stop(ui, o.presets[i].id, true);
        cui_button_paint(ui, o.presets[i].id, t, o.presets[i].label,
                         (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                              .width = layout.content.width - 2 * t->padding,
                                              .disabled = o.picker.disabled});
    }
    if (!was_open) {
        cui_id focus = s->picker.calendar.view == CUI_CALENDAR_YEARS
                           ? (cui_calendar_year_enabled(s->picker.calendar.year_cursor, child)
                                  ? cui_calendar_year_id(root, s->picker.calendar.year_cursor)
                                  : cui_calendar_navigation_id(root, 5))
                       : s->picker.calendar.view == CUI_CALENDAR_MONTHS
                           ? cui_calendar_month_id(root, s->picker.calendar.month_cursor)
                           : cui_calendar_day_id(root, s->picker.calendar.cursor);
        cui_focus(ui, focus);
    }
    cui_picker_popup_end(ui, t, &scope);
    return r;
}

cui_date_picker_actions_result cui_date_picker_actions(cui_context *ui, cui_id trigger,
                                                       const cui_theme *t, cui_str name,
                                                       cui_date_picker_actions_state *s,
                                                       cui_date_picker_value *v,
                                                       cui_date_picker_actions_options o) {
    return cui_picker_date_actions_styled(ui, trigger, t, name, s, v, o, NULL,
                                          (cui_date_picker_presentation_v1){0}, false,
                                          (cui_picker_popup_view){0}, NULL);
}
static cui_date_picker_actions_event_result cui_date_picker_actions_present_common(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_actions_handlers handlers, bool track_anchor, cui_picker_popup_view view,
    cui_date_picker_popup_result *popup_result) {
    if (!value)
        return (cui_date_picker_actions_event_result){0};
    uint64_t frame = options.picker.disabled ? 0 : cui_frame_sequence(ui);
    cui_date_picker_value previous = *value;
    cui_picker_popup_trace trace = {0};
    cui_date_picker_popup_event popup = {0};
    cui_picker_trigger_format format = {.pattern = presentation.pattern};
    cui_date_picker_actions_result control = cui_picker_date_actions_styled(
        ui, trigger, theme, name, s, value, options, format.pattern.length ? &format : NULL,
        presentation, track_anchor, view, popup_result ? &trace : NULL);
    if (popup_result && s)
        *popup_result =
            cui_picker_popup_finish(ui, trigger, s->picker.overlay.open, &trace, &popup);
    cui_date_picker_actions_event_result result = cui_date_actions_notify_change(
        control, handlers.selection, frame, trigger, previous, *value);
    if (popup_result)
        cui_picker_popup_deliver(popup_result, handlers.popup, &popup);
    return result;
}

cui_date_picker_actions_present_result cui_date_picker_actions_present_events(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_actions_handlers handlers) {
    cui_date_picker_actions_present_result result = {0};
    result.selection = cui_date_picker_actions_present_common(
        ui, trigger, theme, name, s, value, options, presentation, handlers, true,
        (cui_picker_popup_view){0}, &result.popup);
    return result;
}

cui_date_picker_actions_present_result cui_date_picker_actions_present_scrollable_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    const cui_scrollbar_style *style, cui_date_picker_actions_handlers handlers) {
    cui_date_picker_actions_present_result result = {0};
    result.selection = cui_date_picker_actions_present_common(
        ui, trigger, theme, name, s, value, options, presentation, handlers, true,
        (cui_picker_popup_view){.style = style, .responsive = true}, &result.popup);
    return result;
}

cui_date_picker_actions_event_result cui_date_picker_actions_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_actions_handler handler) {
    return cui_date_picker_actions_present_common(
        ui, trigger, theme, name, s, value, options, presentation,
        (cui_date_picker_actions_handlers){.selection = handler}, true, (cui_picker_popup_view){0},
        NULL);
}
cui_date_picker_actions_event_result
cui_date_picker_actions_present(cui_context *ui, cui_id trigger, const cui_theme *theme,
                                cui_str name, cui_date_picker_actions_state *s,
                                cui_date_picker_value *value,
                                cui_date_picker_actions_options options, cui_str pattern,
                                cui_date_picker_actions_handler handler) {
    return cui_date_picker_actions_present_common(
        ui, trigger, theme, name, s, value, options,
        (cui_date_picker_presentation_v1){.pattern = pattern},
        (cui_date_picker_actions_handlers){.selection = handler}, false, (cui_picker_popup_view){0},
        NULL);
}

cui_date_picker_actions_event_result cui_date_picker_actions_events(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_actions_handler handler) {
    return cui_date_picker_actions_present(ui, trigger, theme, name, s, value, options,
                                           (cui_str){0}, handler);
}
