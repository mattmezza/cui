/* SPDX-License-Identifier: MIT */
#include "cui/cui_date_time_picker.h"
#include "../base/cui_picker_composition_internal.h"
#include "../base/cui_picker_observer_internal.h"
#include "cui/cui_components.h"
#include "cui_picker_paint_internal.h"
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

static cui_size cui_datetime_extent(const cui_theme *t, cui_date_time_picker_options o) {
    float cell = o.picker.calendar.cell_size >= 20 ? fminf(o.picker.calendar.cell_size, 128) : 32;
    unsigned months = o.picker.calendar.months < 1   ? 1
                      : o.picker.calendar.months > 3 ? 3
                                                     : o.picker.calendar.months;
    float width = (cell * 7 + 12) * months + t->padding * 2 + t->gap * (months - 1);
    float row = 32 * t->font_size / 16;
    float segments = 2 + (o.precision == CUI_DATE_TIME_SECOND) + o.twelve_hour;
    float time_width = segments * (2 * t->font_size + 4) + (segments - 1) * 4 +
                       (o.precision == CUI_DATE_TIME_SECOND ? 2 : 1) * t->font_size +
                       2 * t->padding;
    width = fmaxf(width, time_width + 2 * t->padding);
    float height = cell * 7.7f + 14 + t->padding * 2 + o.preset_count * (row + t->gap) +
                   t->font_size * 2.5f + 2 * t->padding + 3 * t->gap;
    return (cui_size){width, height};
}

static bool cui_datetime_fits(cui_size size, cui_rect viewport) {
    return isfinite(size.width) && isfinite(size.height) && size.width <= viewport.w &&
           size.height <= viewport.h;
}

typedef struct {
    const cui_scrollbar_style *style;
    bool responsive;
} cui_datetime_viewport_options;

typedef struct {
    cui_scroll_state scroll;
    cui_rect content;
    uint64_t frame;
    cui_id focus;
    float height;
} cui_datetime_scroll;

static void cui_datetime_fit_width(const cui_theme *t, cui_calendar_options *o, float width) {
    unsigned months = o->months < 1 ? 1 : o->months > 3 ? 3 : o->months;
    float cell = o->cell_size >= 20 ? fminf(o->cell_size, 128) : 32;
    float available = (width - 2 * t->padding - (months - 1) * t->gap) / months;
    o->cell_size = fmaxf(20, fminf(cell, floorf((available - 12) / 7)));
}

static float cui_datetime_scroll_height(cui_rect anchor, cui_rect viewport, float minimum) {
    float above = anchor.y - viewport.y - 4;
    float below = viewport.y + viewport.h - anchor.y - anchor.h - 4;
    float side = fminf(viewport.h, fmaxf(above, below));
    return side >= minimum ? side : viewport.h;
}

static void cui_datetime_reveal_focus(cui_context *ui, cui_id popup, cui_id body,
                                      cui_datetime_scroll *state, float height) {
    cui_id focus = cui_focused(ui);
    if (!focus || focus == cui_scrollbar_id(body, true) || !cui_focus_within(ui, popup)) {
        state->focus = 0;
        return;
    }
    if (focus == state->focus && height == state->height)
        return;
    cui_rect target = cui_bounds(ui, focus);
    if (target.h <= 0 || state->content.h <= 0)
        return;
    float top = target.y - state->content.y;
    state->scroll.y = fminf(top, fmaxf(state->scroll.y, top + target.h - height));
    state->focus = focus;
}

static cui_date_time_picker_result
cui_datetime_styled(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                    cui_date_time_picker_state *s, cui_date_time_value *v,
                    cui_date_time_picker_options o, cui_date_time_value *before_input,
                    cui_picker_trigger_format *format, cui_date_picker_presentation_v1 presentation,
                    bool track_anchor, cui_datetime_viewport_options view,
                    cui_picker_popup_trace *popup) {
    if (!t || !s)
        return (cui_date_time_picker_result){0};
    if (!isfinite(t->font_size) || t->font_size <= 0 || !isfinite(t->padding) || t->padding < 0 ||
        !isfinite(t->gap) || t->gap < 0 || !isfinite(t->radius) || t->radius < 0)
        return (cui_date_time_picker_result){0};
    cui_rect viewport = o.picker.viewport;
    if (view.responsive)
        cui_datetime_fit_width(t, &o.picker.calendar, viewport.w);
    cui_size extent = cui_datetime_extent(t, o);
    float minimum = fmaxf(48, 2 * t->font_size);
    bool overflow = view.responsive && extent.height > viewport.h;
    cui_scroll_options scroll =
        cui_scroll_resolve(t, (cui_scroll_options){.width = viewport.w,
                                                   .height = viewport.h,
                                                   .vertical = true,
                                                   .axis_lock = true,
                                                   .scrollbar_style = view.style});
    float gutter = 0;
    if (overflow && viewport.h >= minimum && viewport.w > 0) {
        gutter = viewport.w - cui_scroll_layout(scroll).viewport.width;
        cui_datetime_fit_width(t, &o.picker.calendar, viewport.w - gutter);
        extent = cui_datetime_extent(t, o);
    }
    bool fits = overflow ? isfinite(extent.width) && extent.width + gutter <= viewport.w &&
                               viewport.h >= minimum
                         : cui_datetime_fits(extent, viewport);
    if (!fits && !view.responsive)
        return (cui_date_time_picker_result){0};
    bool viewport_disabled = !fits && !o.picker.disabled;
    o.picker.disabled = o.picker.disabled || !fits;
    bool was_open = s->actions.picker.overlay.open;
    cui_id root = cui_date_picker_calendar_id(trigger);
    cui_date_time_picker_result r =
        cui_datetime_reduce(ui, trigger, root, cui_date_time_picker_time_id(trigger), name, s, v, o,
                            before_input, format, popup);
    if (!r.valid)
        return r;
    if (viewport_disabled && popup && popup->reason == CUI_DATE_PICKER_POPUP_DISABLED)
        popup->reason = CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT;
    char text[240], date[200], time_text[16];
    cui_str label = cui_picker_trigger_text(format);
    if (!label.length && cui_date_valid(v->date)) {
        cui_date_format_locale(v->date, o.picker.calendar.locale, date, sizeof date);
        if (o.twelve_hour) {
            unsigned hour = v->time.hour % 12 ? v->time.hour % 12 : 12;
            if (o.precision == CUI_DATE_TIME_SECOND)
                snprintf(time_text, sizeof time_text, "%02u:%02u:%02u %s", hour, v->time.minute,
                         v->time.second, v->time.hour >= 12 ? "PM" : "AM");
            else
                snprintf(time_text, sizeof time_text, "%02u:%02u %s", hour, v->time.minute,
                         v->time.hour >= 12 ? "PM" : "AM");
        } else
            cui_time_format(v->time, o.precision == CUI_DATE_TIME_SECOND, time_text,
                            sizeof time_text);
        snprintf(text, sizeof text, "%s %s", date, time_text);
        label = cui_string(text);
    } else if (!label.length)
        label = o.picker.placeholder.length ? o.picker.placeholder : cui_string("Select date/time");
    if (view.responsive && !cui_picker_trigger_text(format).length && cui_date_valid(v->date))
        cui_set_semantic_details(ui, trigger,
                                 (cui_semantic_details){.description = label,
                                                        .expanded = s->actions.picker.overlay.open,
                                                        .controls = s->actions.picker.overlay.id});
    cui_picker_paint_date_button(ui, trigger, t, label, o.picker.width > 0 ? o.picker.width : 240,
                                 o.picker.disabled, false, presentation);
    if (o.cleanable && cui_date_valid(v->date))
        cui_picker_paint_date_button(ui, o.clear_id, t, o.clear_label, 0, o.picker.disabled, true,
                                     presentation);
    if (!s->actions.picker.overlay.open)
        return r;
    cui_rect anchor = cui_bounds(ui, trigger);
    cui_size panel = extent;
    if (overflow) {
        panel.height = cui_datetime_scroll_height(anchor, viewport, minimum);
        /* Reuse the gutter computed for the full viewport, including the theme's
         * maximum bar width. The actual scrollbar can take less space. */
        panel.width += gutter;
    }
    cui_popup_result placement = cui_popup_place(anchor, panel, viewport, CUI_POPUP_BELOW, 4);
    cui_overlay_set_bounds(&s->actions.picker.overlay, placement.bounds);
    if (!cui_overlay_begin(ui, &s->actions.picker.overlay))
        return r;
    cui_begin_portal(ui, s->actions.picker.overlay.id,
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
    cui_id popup_id = s->actions.picker.overlay.id;
    cui_id body = popup_id ^ UINT64_C(0x19401103ef2cd125);
    cui_id content = popup_id ^ UINT64_C(0xb4871edd8583f6a9);
    cui_datetime_scroll *scroll_state = NULL;
    if (overflow) {
        scroll_state = cui_resource_get(ui, popup_id, UINT64_C(0x25a6323d8f5c14be),
                                        sizeof *scroll_state, NULL, NULL);
        if (scroll_state) {
            uint64_t frame = cui_frame_sequence(ui);
            if (!was_open || scroll_state->frame + 1 != frame)
                *scroll_state = (cui_datetime_scroll){0};
            scroll_state->frame = frame;
            scroll.width = panel.width;
            scroll.height = panel.height;
            scroll.content_height =
                scroll_state->content.h > 0 ? scroll_state->content.h : extent.height;
            cui_datetime_reveal_focus(ui, popup_id, body, scroll_state, scroll.height);
            scroll_state->height = scroll.height;
            if (cui_scrollable_begin(ui, body, t, &scroll_state->scroll, scroll)) {
                cui_begin_box(ui, content, (cui_box){.width = -1, .align_x = CUI_ALIGN_CENTER});
                cui_track_bounds(ui, content, &scroll_state->content);
            } else {
                scroll_state = NULL;
            }
        }
    }
    cui_calendar_options child = o.picker.calendar;
    child.range = false;
    child.disabled = child.disabled || o.picker.disabled;
    cui_calendar_submit_ex(ui, root, &s->actions.picker.calendar, s->actions.calendar_value.dates,
                           child, o.calendar.presentation);
    cui_picker_actions_paint(ui, root, t, &s->actions.picker.calendar,
                             &s->actions.calendar_value.dates, child, o.calendar.presentation);
    cui_text(ui, o.time_label.length ? o.time_label : cui_string("Time"), t->font_size, t->muted);
    cui_date_time_picker_submit_time(ui, cui_date_time_picker_time_id(trigger), s, v, o);
    cui_picker_time_paint(ui, cui_date_time_picker_time_id(trigger), t, &v->time,
                          (cui_time_options){.seconds = o.precision == CUI_DATE_TIME_SECOND,
                                             .twelve_hour = o.twelve_hour,
                                             .disabled = o.picker.disabled});
    cui_date_time_picker_submit_presets(ui, s, o);
    for (size_t i = 0; i < o.preset_count; i++) {
        if (view.responsive)
            cui_set_tab_stop(ui, o.presets[i].id, true);
        cui_button_paint(ui, o.presets[i].id, t, o.presets[i].label,
                         (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                              .width = extent.width - 2 * t->padding,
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
    if (scroll_state) {
        cui_end_box(ui);
        cui_scrollable_end_ex(ui, body, t, &scroll_state->scroll, scroll);
    }
    cui_end_box(ui);
    cui_overlay_end(ui);
    return r;
}

cui_date_time_picker_result cui_date_time_picker(cui_context *ui, cui_id trigger,
                                                 const cui_theme *t, cui_str name,
                                                 cui_date_time_picker_state *s,
                                                 cui_date_time_value *v,
                                                 cui_date_time_picker_options o) {
    return cui_datetime_styled(ui, trigger, t, name, s, v, o, NULL, NULL,
                               (cui_date_picker_presentation_v1){0}, false,
                               (cui_datetime_viewport_options){0}, NULL);
}

static cui_date_time_picker_event_result cui_date_time_picker_present_common(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, cui_date_time_picker_handlers handlers,
    bool track_anchor, cui_datetime_viewport_options view,
    cui_date_picker_popup_result *popup_result) {
    uint64_t frame = o.picker.disabled ? 0 : cui_frame_sequence(ui);
    cui_date_time_value before_input = {0};
    cui_picker_popup_trace trace = {0};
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
    result.selection = cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, presentation, handlers, true,
        (cui_datetime_viewport_options){0}, &result.popup);
    return result;
}

cui_date_time_picker_present_result cui_date_time_picker_present_scrollable_v1(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, const cui_scrollbar_style *style,
    cui_date_time_picker_handlers handlers) {
    cui_date_time_picker_present_result result = {0};
    result.selection = cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, presentation, handlers, true,
        (cui_datetime_viewport_options){style, true}, &result.popup);
    return result;
}

cui_date_time_picker_event_result cui_date_time_picker_present_v1(
    cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
    cui_date_time_picker_state *s, cui_date_time_value *v, cui_date_time_picker_options o,
    cui_date_picker_presentation_v1 presentation, cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, presentation,
        (cui_date_time_picker_handlers){.selection = handler}, true,
        (cui_datetime_viewport_options){0}, NULL);
}
cui_date_time_picker_event_result
cui_date_time_picker_present(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                             cui_date_time_picker_state *s, cui_date_time_value *v,
                             cui_date_time_picker_options o, cui_str pattern,
                             cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present_common(
        ui, trigger, t, name, s, v, o, (cui_date_picker_presentation_v1){.pattern = pattern},
        (cui_date_time_picker_handlers){.selection = handler}, false,
        (cui_datetime_viewport_options){0}, NULL);
}

cui_date_time_picker_event_result
cui_date_time_picker_events(cui_context *ui, cui_id trigger, const cui_theme *t, cui_str name,
                            cui_date_time_picker_state *s, cui_date_time_value *v,
                            cui_date_time_picker_options o, cui_date_time_picker_handler handler) {
    return cui_date_time_picker_present(ui, trigger, t, name, s, v, o, (cui_str){0}, handler);
}
