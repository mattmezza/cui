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
cui_size cui_picker_date_actions_extent(const cui_theme *t, cui_calendar_options calendar,
                                        size_t presets) {
    float cell = calendar.cell_size >= 20 ? fminf(calendar.cell_size, 128) : 32;
    unsigned months = calendar.months < 1 ? 1 : calendar.months > 3 ? 3 : calendar.months;
    float row = 32 * t->font_size / 16;
    return (cui_size){(cell * 7 + 12) * months + t->padding * 2 + t->gap * (months - 1),
                      cell * 7.7f + 14 + t->padding * 2 + presets * (row + t->gap)};
}
cui_date_picker_actions_result
cui_picker_date_actions_styled(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                               cui_date_picker_actions_state *s, cui_date_picker_value *v,
                               cui_date_picker_actions_options o, cui_picker_trigger_format *format,
                               cui_date_picker_presentation_v1 presentation, bool track_anchor,
                               cui_picker_popup_trace *popup) {
    if (!t || !s)
        return (cui_date_picker_actions_result){0};
    if (!isfinite(t->font_size) || t->font_size <= 0 || !isfinite(t->padding) || t->padding < 0 ||
        !isfinite(t->gap) || t->gap < 0 || !isfinite(t->radius) || t->radius < 0)
        return (cui_date_picker_actions_result){0};
    cui_size size = cui_picker_date_actions_extent(t, o.picker.calendar, o.preset_count);
    float width = size.width, height = size.height;
    if (o.preset_count && (!isfinite(width) || !isfinite(height) || width > o.picker.viewport.w ||
                           height > o.picker.viewport.h))
        return (cui_date_picker_actions_result){0};
    bool was_open = s->picker.overlay.open;
    cui_id root = cui_date_picker_calendar_id(trigger);
    cui_date_picker_actions_result r =
        cui_date_actions_reduce(ui, trigger, root, name, s, v, o, format, popup);
    if (!r.valid)
        return r;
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
    if (!s->picker.overlay.open)
        return r;
    cui_rect anchor = cui_bounds(ui, trigger);
    cui_popup_result placement =
        cui_popup_place(anchor, (cui_size){width, height}, o.picker.viewport, CUI_POPUP_BELOW, 4);
    cui_overlay_set_bounds(&s->picker.overlay, placement.bounds);
    if (!cui_overlay_begin(ui, &s->picker.overlay))
        return r;
    cui_begin_portal(ui, s->picker.overlay.id,
                     (cui_box){.background = t->surface,
                               .border = t->border,
                               .border_width = 1,
                               .radius = t->radius,
                               .align_x = CUI_ALIGN_CENTER,
                               .align_y = CUI_ALIGN_CENTER,
                               .clip = true},
                     placement.bounds, 100);
    if (track_anchor)
        cui_picker_watch_date_anchor(ui, trigger, anchor);
    cui_calendar_options child = o.picker.calendar;
    child.range = s->calendar_value.shape == CUI_DATE_PICKER_RANGE;
    child.disabled = child.disabled || o.picker.disabled;
    cui_calendar_submit_ex(ui, root, &s->picker.calendar, s->calendar_value.dates, child,
                           o.calendar.presentation);
    cui_picker_actions_paint(ui, root, t, &s->picker.calendar, &s->calendar_value.dates, child,
                             o.calendar.presentation);
    cui_date_picker_actions_submit_presets(ui, s, o);
    for (size_t i = 0; i < o.preset_count; i++)
        cui_button_paint(ui, o.presets[i].id, t, o.presets[i].label,
                         (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                              .width = width - 2 * t->padding,
                                              .disabled = o.picker.disabled});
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
    cui_end_box(ui);
    cui_overlay_end(ui);
    return r;
}

cui_date_picker_actions_result cui_date_picker_actions(cui_context *ui, cui_id trigger,
                                                       const cui_theme *t, cui_str name,
                                                       cui_date_picker_actions_state *s,
                                                       cui_date_picker_value *v,
                                                       cui_date_picker_actions_options o) {
    return cui_picker_date_actions_styled(ui, trigger, t, name, s, v, o, NULL,
                                          (cui_date_picker_presentation_v1){0}, false, NULL);
}
static cui_date_picker_actions_event_result cui_date_picker_actions_present_common(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_actions_handlers handlers, bool track_anchor,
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
        presentation, track_anchor, popup_result ? &trace : NULL);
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
        ui, trigger, theme, name, s, value, options, presentation, handlers, true, &result.popup);
    return result;
}

cui_date_picker_actions_event_result cui_date_picker_actions_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_presentation_v1 presentation,
    cui_date_picker_actions_handler handler) {
    return cui_date_picker_actions_present_common(
        ui, trigger, theme, name, s, value, options, presentation,
        (cui_date_picker_actions_handlers){.selection = handler}, true, NULL);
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
        (cui_date_picker_actions_handlers){.selection = handler}, false, NULL);
}

cui_date_picker_actions_event_result cui_date_picker_actions_events(
    cui_context *ui, cui_id trigger, const cui_theme *theme, cui_str name,
    cui_date_picker_actions_state *s, cui_date_picker_value *value,
    cui_date_picker_actions_options options, cui_date_picker_actions_handler handler) {
    return cui_date_picker_actions_present(ui, trigger, theme, name, s, value, options,
                                           (cui_str){0}, handler);
}
