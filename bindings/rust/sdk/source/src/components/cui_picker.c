/* SPDX-License-Identifier: MIT */
#include "cui/cui_picker.h"
#include "../base/cui_picker_composition_internal.h"
#include "../core/cui_prepaint_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_calendar_behavior.h"
#include "cui/cui_calendar_presentation.h"
#include "cui/cui_components.h"
#include "cui/cui_date_picker_calendar.h"
#include "cui/cui_icon.h"
#include "cui_picker_paint_internal.h"
#include "cui_text_defaults_internal.h"
#include "cui_text_overflow_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
enum {
    CUI_PICKER_CELL_GAP = 2,
    CUI_PICKER_DAY_ROWS = 6,
    CUI_PICKER_MONTH_ROWS = 3,
    CUI_PICKER_YEAR_ROWS = 5
};
static cui_id cui_picker_style_id(cui_id id, unsigned index) {
    return id ^ (UINT64_C(0x713d9902fd4b5a97) + UINT64_C(0x9e3779b97f4a7c15) * index);
}
static unsigned cui_picker_style_months(cui_calendar_options o) {
    return o.months < 1 ? 1 : o.months > 3 ? 3 : o.months;
}
static float cui_picker_cell(cui_calendar_options o) {
    return isfinite(o.cell_size) && o.cell_size >= 20 ? fminf(o.cell_size, 128) : 32;
}
static float cui_picker_layout_spacing(float value) {
    return isfinite(value) ? truncf(fminf(fmaxf(value, 0), 65535)) : 0;
}
static float cui_picker_calendar_weekday_height(float cell) {
    return cell * .7f;
}
static unsigned cui_picker_calendar_selector_rows(cui_calendar_view view) {
    return view == CUI_CALENDAR_YEARS ? CUI_PICKER_YEAR_ROWS : CUI_PICKER_MONTH_ROWS;
}
static float cui_picker_calendar_selector_height(float cell) {
    return cell * 1.2f;
}
float cui_picker_calendar_month_width(cui_calendar_options o) {
    return cui_picker_cell(o) * 7 + CUI_PICKER_CELL_GAP * 6;
}
float cui_picker_calendar_height(const cui_theme *t, cui_calendar_options o,
                                 cui_calendar_view view) {
    const float cell = cui_picker_cell(o);
    const float header = cell + 2 * cui_picker_layout_spacing(t->padding);
    if (view == CUI_CALENDAR_DAYS)
        return header + cui_picker_calendar_weekday_height(cell) + CUI_PICKER_DAY_ROWS * cell +
               (CUI_PICKER_DAY_ROWS + 1) * CUI_PICKER_CELL_GAP;
    const unsigned rows = cui_picker_calendar_selector_rows(view);
    return header + rows * (cui_picker_calendar_selector_height(cell) + CUI_PICKER_CELL_GAP);
}
static bool cui_picker_style_selected(cui_date d, cui_date_selection s, bool range) {
    if (!cui_date_valid(s.start))
        return false;
    if (!range || !cui_date_valid(s.end))
        return !cui_date_compare(d, s.start);
    return cui_date_compare(d, s.start) >= 0 && cui_date_compare(d, s.end) <= 0;
}

typedef struct {
    cui_context *ui;
    cui_control_label_type type;
} cui_calendar_measurement;

static float cui_calendar_label_width(void *user, cui_str text) {
    const cui_calendar_measurement *m = user;
    return cui_measure_text_ex(m->ui, text, m->type.size, m->type.style).width;
}

static bool cui_calendar_scoped_type(cui_text_defaults_v2 defaults) {
    return (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) != 0;
}

static float cui_calendar_font(cui_text_defaults_v2 defaults, const cui_theme *theme) {
    return defaults.font_size > 0 ? defaults.font_size : theme->font_size;
}

/* Keep the date target fixed when a nearby label uses a larger face or line
 * height. Fit both ellipsis runs inside one centered line. */
static void cui_calendar_paint_label(cui_context *ui, cui_str label, cui_text_defaults_v2 defaults,
                                     float font, cui_size extent, cui_color color) {
    if (!cui_calendar_scoped_type(defaults)) {
        cui_text(ui, label, font, color);
        return;
    }
    const cui_control_label_type type = cui_control_label_typography(ui, defaults, font, 0, false);
    const float line = fminf(extent.height, cui_control_label_line_extent(ui, type));
    cui_calendar_measurement measure = {ui, type};
    const float width = cui_calendar_label_width(&measure, label);
    if (width <= extent.width) {
        cui_text_line(ui, label, font, color, line, type.style);
        return;
    }
    const cui_str tail = cui_string("…");
    const cui_ellipsis_fit fit =
        cui_text_fit_ellipsis(label, extent.width, width, tail, cui_calendar_label_width, &measure);
    if (!fit.show_tail)
        return;
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER});
    if (fit.prefix)
        cui_text_line(ui, (cui_str){label.data, fit.prefix}, font, color, line, type.style);
    cui_text_line(ui, tail, font, color, line, type.style);
    cui_end_box(ui);
}

static void cui_picker_paint_cell(cui_context *ui, cui_id id, const cui_theme *t, cui_str label,
                                  float size, bool disabled, bool selected, bool today,
                                  bool neighboring, cui_text_defaults_v2 type) {
    cui_begin_box(ui, id,
                  (cui_box){.width = size,
                            .height = size,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .clip = cui_calendar_scoped_type(type),
                            .radius = t->radius,
                            .background = selected ? t->primary
                                          : today  ? t->accent
                                                   : t->surface,
                            .border = cui_focused(ui) == id ? t->focus : t->border,
                            .border_width = cui_focused(ui) == id ? 2 : 0});
    cui_calendar_paint_label(ui, label, type, fminf(cui_calendar_font(type, t), size * .625f),
                             (cui_size){size, size},
                             disabled      ? t->muted
                             : selected    ? t->on_primary
                             : today       ? t->accent_foreground
                             : neighboring ? t->muted
                                           : t->text);
    cui_end_box(ui);
}
static void cui_picker_paint_navigation(cui_context *ui, cui_id id, const cui_theme *t, float size,
                                        bool disabled, bool previous, bool year) {
    cui_begin_box(ui, id,
                  (cui_box){.width = size,
                            .height = size,
                            .row = true,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .radius = t->radius,
                            .background = t->surface,
                            .border = cui_focused(ui) == id ? t->focus : t->border,
                            .border_width = cui_focused(ui) == id ? 2 : 0});
    for (unsigned i = 0; i < (year ? 2u : 1u); i++)
        cui_icon_named(ui, cui_picker_style_id(id, i), t,
                       cui_string(previous ? "chevron-left" : "chevron-right"),
                       (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                          .custom_size = size * (year ? .3f : .5f),
                                          .custom_color = true,
                                          .color = disabled ? t->muted : t->text});
    cui_end_box(ui);
}
static bool cui_picker_style_year_page(int page, cui_calendar_options o) {
    if (page < 1 || page > 9999)
        return false;
    for (unsigned year = (unsigned)page; year < (unsigned)page + 20 && year <= 9999; year++)
        if (cui_calendar_year_enabled(year, o))
            return true;
    return false;
}
static void cui_picker_paint_calendar_headers(cui_context *ui, cui_id id, const cui_theme *t,
                                              const cui_calendar_state *s, cui_calendar_options o,
                                              float cell, float width, cui_text_defaults_v2 type) {
    const cui_date_locale *locale = o.locale;
    const char *month = locale ? locale->months[s->month.month - 1] : NULL;
    if (!month)
        month = cui_date_locale_builtin(CUI_DATE_LOCALE_EN_US)->months[s->month.month - 1];
    char year[16];
    snprintf(year, sizeof year, "%04d", s->month.year);
    for (unsigned part = 0; part < 2; part++) {
        cui_id header = part ? cui_calendar_navigation_id(id, 5) : cui_calendar_month_toggle_id(id);
        bool active = s->view == (part ? CUI_CALENDAR_YEARS : CUI_CALENDAR_MONTHS);
        cui_begin_box(ui, header,
                      (cui_box){.width = -1,
                                .height = cell,
                                .align_x = CUI_ALIGN_CENTER,
                                .align_y = CUI_ALIGN_CENTER,
                                .clip = cui_calendar_scoped_type(type),
                                .radius = t->radius,
                                .background = active ? t->accent : t->surface,
                                .border = t->focus,
                                .border_width = cui_focused(ui) == header ? 2 : 0});
        cui_calendar_paint_label(ui, cui_string(part ? year : month), type,
                                 fminf(cui_calendar_font(type, t), cell * .4f),
                                 (cui_size){width / 2, cell},
                                 o.disabled ? t->muted
                                 : active   ? t->accent_foreground
                                            : t->text);
        cui_end_box(ui);
    }
}
static void cui_picker_paint_calendar(cui_context *ui, cui_id id, const cui_theme *t,
                                      cui_calendar_state *s, cui_date_selection *selection,
                                      cui_calendar_options o,
                                      cui_calendar_presentation_options presentation) {
    if (!t || !s || !selection)
        return;
    float cell = cui_picker_cell(o), gap = CUI_PICKER_CELL_GAP;
    float width = cui_picker_calendar_month_width(o);
    unsigned months = cui_picker_style_months(o);
    bool month_toggle = presentation.month_toggle && months == 1;
    const cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
    const bool scoped = cui_calendar_scoped_type(type);
    const float font = cui_calendar_font(type, t);
    const char *weekday[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
    cui_begin_box(ui, id,
                  (cui_box){.row = true,
                            .gap = t->gap,
                            .padding = t->padding,
                            .radius = t->radius,
                            .background = t->surface});
    if (s->view != CUI_CALENDAR_DAYS) {
        bool years = s->view == CUI_CALENDAR_YEARS;
        const float header_width = width - (years ? 2 * cell : 0);
        cui_begin_box(ui, cui_picker_style_id(id, 800), (cui_box){.width = width, .gap = gap});
        cui_begin_box(
            ui, 0,
            (cui_box){.row = true, .width = -1, .height = cell, .align_y = CUI_ALIGN_CENTER});
        if (years)
            cui_picker_paint_navigation(
                ui, cui_calendar_navigation_id(id, 1), t, cell,
                o.disabled || !cui_picker_style_year_page((int)s->year_page - 20, o), true, true);
        if (month_toggle)
            cui_picker_paint_calendar_headers(ui, id, t, s, o, cell, header_width, type);
        else {
            char heading[40];
            unsigned last = s->year_page + 19;
            if (last > 9999)
                last = 9999;
            if (years)
                snprintf(heading, sizeof heading, "%u–%u", s->year_page, last);
            else
                snprintf(heading, sizeof heading, "%04d", s->month.year);
            cui_begin_box(ui, cui_calendar_navigation_id(id, 5),
                          (cui_box){.width = -1,
                                    .height = cell,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .clip = scoped});
            cui_calendar_paint_label(ui, cui_string(heading), type,
                                     scoped ? fminf(font, cell * .625f) : font,
                                     (cui_size){header_width, cell}, t->text);
            cui_end_box(ui);
        }
        if (years)
            cui_picker_paint_navigation(
                ui, cui_calendar_navigation_id(id, 4), t, cell,
                o.disabled || !cui_picker_style_year_page((int)s->year_page + 20, o), false, true);
        cui_end_box(ui);
        const unsigned first = years ? s->year_page : 1;
        const unsigned rows = cui_picker_calendar_selector_rows(s->view);
        const cui_size item_size = {(width - gap * 3) / 4,
                                    cui_picker_calendar_selector_height(cell)};
        for (unsigned row = 0; row < rows; row++) {
            cui_begin_box(ui, 0, (cui_box){.row = true, .gap = gap});
            for (unsigned col = 0; col < 4; col++) {
                unsigned item = first + row * 4 + col;
                cui_id child =
                    years ? cui_calendar_year_id(id, item) : cui_calendar_month_id(id, item);
                char number[16];
                snprintf(number, sizeof number, "%u", item);
                const cui_date_locale *locale =
                    o.locale ? o.locale : cui_date_locale_builtin(CUI_DATE_LOCALE_EN_US);
                const char *label = years ? number : locale->months[item - 1];
                if (!label)
                    label = cui_date_locale_builtin(CUI_DATE_LOCALE_EN_US)->months[item - 1];
                bool enabled = years ? cui_calendar_year_enabled(item, o)
                                     : cui_calendar_month_enabled((unsigned)s->month.year, item, o);
                cui_begin_box(ui, child,
                              (cui_box){.width = item_size.width,
                                        .height = item_size.height,
                                        .align_x = CUI_ALIGN_CENTER,
                                        .align_y = CUI_ALIGN_CENTER,
                                        .clip = scoped,
                                        .radius = t->radius,
                                        .background = t->surface,
                                        .border = cui_focused(ui) == child ? t->focus : t->border,
                                        .border_width = cui_focused(ui) == child ? 2 : 0});
                if (!years || item <= 9999)
                    cui_calendar_paint_label(ui, cui_string(label), type, fminf(font, cell * .4f),
                                             item_size, enabled ? t->text : t->muted);
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_end_box(ui);
        return;
    }
    for (unsigned m = 0; m < months; ++m) {
        cui_date month = cui_date_add_months(s->month, (int)m), grid[42];
        if (!cui_date_valid(month))
            continue;
        cui_calendar_grid(month, cui_calendar_first_weekday(o), grid);
        cui_begin_box(ui, cui_picker_style_id(id, 10 + m), (cui_box){.width = width, .gap = gap});
        cui_begin_box(
            ui, cui_picker_style_id(id, 20 + m),
            (cui_box){
                .row = true, .gap = gap, .width = -1, .height = cell, .align_y = CUI_ALIGN_CENTER});
        if (m == 0) {
            cui_picker_paint_navigation(ui, cui_calendar_navigation_id(id, 1), t, cell, o.disabled,
                                        true, true);
            cui_picker_paint_navigation(ui, cui_calendar_navigation_id(id, 2), t, cell, o.disabled,
                                        true, false);
        }
        const float header_width = width - (m == 0 ? 4 * (cell + gap) : 0);
        if (month_toggle)
            cui_picker_paint_calendar_headers(ui, id, t, s, o, cell, header_width - gap, type);
        else {
            char title[24];
            snprintf(title, sizeof(title), "%04d-%02d", month.year, month.month);
            cui_begin_box(
                ui, m == 0 ? cui_calendar_navigation_id(id, 5) : cui_picker_style_id(id, 40 + m),
                (cui_box){.width = -1,
                          .height = cell,
                          .align_x = CUI_ALIGN_CENTER,
                          .align_y = CUI_ALIGN_CENTER,
                          .clip = scoped});
            if (o.locale) {
                const char *month_label = o.locale->months[month.month - 1];
                if (!month_label)
                    month_label =
                        cui_date_locale_builtin(CUI_DATE_LOCALE_EN_US)->months[month.month - 1];
                const cui_size line = {header_width, cell / 2};
                cui_calendar_paint_label(ui, cui_string(month_label), type, fminf(font, cell * .4f),
                                         line, t->text);
                snprintf(title, sizeof title, "%04d", month.year);
                cui_calendar_paint_label(ui, cui_string(title), type, fminf(font, cell * .4f), line,
                                         t->text);
            } else
                cui_calendar_paint_label(ui, cui_string(title), type, fminf(font, cell * .625f),
                                         (cui_size){header_width, cell}, t->text);
            cui_end_box(ui);
        }
        if (m == 0) {
            cui_picker_paint_navigation(ui, cui_calendar_navigation_id(id, 3), t, cell, o.disabled,
                                        false, false);
            cui_picker_paint_navigation(ui, cui_calendar_navigation_id(id, 4), t, cell, o.disabled,
                                        false, true);
        }
        cui_end_box(ui);
        const float weekday_height = cui_picker_calendar_weekday_height(cell);
        cui_begin_box(ui, cui_picker_style_id(id, 30 + m), (cui_box){.row = true, .gap = gap});
        for (unsigned w = 0; w < 7; ++w) {
            cui_begin_box(ui, cui_picker_style_id(id, 100 + m * 7 + w),
                          (cui_box){.width = cell,
                                    .height = weekday_height,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .clip = scoped});
            const unsigned index = (cui_calendar_first_weekday(o) + w) % 7;
            const char *label = o.locale ? o.locale->weekdays[index] : NULL;
            cui_calendar_paint_label(ui, cui_string(label ? label : weekday[index]), type,
                                     scoped ? fminf(font * .8f, cell * .5f) : font * .8f,
                                     (cui_size){cell, weekday_height}, t->muted);
            cui_end_box(ui);
        }
        cui_end_box(ui);
        for (unsigned row = 0; row < CUI_PICKER_DAY_ROWS; ++row) {
            cui_begin_box(ui, cui_picker_style_id(id, 200 + m * CUI_PICKER_DAY_ROWS + row),
                          (cui_box){.row = true, .gap = gap});
            for (unsigned col = 0; col < 7; ++col) {
                unsigned index = row * 7 + col;
                cui_calendar_cell_info info = {0};
                bool visible =
                    presentation.neighboring_days
                        ? cui_calendar_cell_resolve(id, s->month, cui_calendar_first_weekday(o), m,
                                                    index, &info)
                        : cui_date_valid(grid[index]) && grid[index].month == month.month &&
                              grid[index].year == month.year;
                if (visible) {
                    char label[16];
                    snprintf(label, sizeof(label), "%d", grid[index].day);
                    cui_picker_paint_cell(
                        ui,
                        presentation.neighboring_days ? info.id
                                                      : cui_calendar_day_id(id, grid[index]),
                        t, cui_string(label), cell, !cui_calendar_date_enabled(grid[index], o),
                        cui_picker_style_selected(grid[index], *selection, o.range),
                        cui_date_valid(presentation.today) &&
                            !cui_date_compare(grid[index], presentation.today),
                        presentation.neighboring_days && info.neighboring, type);
                } else {
                    cui_begin_box(ui, cui_picker_style_id(id, 400 + m * 42 + index),
                                  (cui_box){.width = cell, .height = cell});
                    cui_end_box(ui);
                }
            }
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
}
cui_calendar_result cui_calendar(cui_context *ui, cui_id id, const cui_theme *t,
                                 cui_calendar_state *s, cui_date_selection *selection,
                                 cui_calendar_options o) {
    if (!t)
        return (cui_calendar_result){0};
    cui_calendar_result result = cui_base_calendar(ui, id, s, selection, o);
    cui_picker_paint_calendar(ui, id, t, s, selection, o, (cui_calendar_presentation_options){0});
    return result;
}
cui_calendar_result cui_calendar_ex(cui_context *ui, cui_id id, const cui_theme *t,
                                    cui_calendar_state *s, cui_date_selection *selection,
                                    cui_calendar_options o,
                                    cui_calendar_presentation_options presentation) {
    if (!t)
        return (cui_calendar_result){0};
    cui_calendar_result result = cui_base_calendar_ex(ui, id, s, selection, o, presentation);
    cui_picker_paint_calendar(ui, id, t, s, selection, o, presentation);
    return result;
}
cui_calendar_result cui_calendar_with_behavior(cui_context *ui, cui_id id, const cui_theme *t,
                                               cui_calendar_state *s, cui_date_selection *selection,
                                               cui_calendar_options o,
                                               cui_calendar_presentation_options presentation,
                                               cui_calendar_behavior_options behavior) {
    if (!t)
        return (cui_calendar_result){0};
    cui_calendar_result result =
        cui_base_calendar_with_behavior(ui, id, s, selection, o, presentation, behavior);
    cui_picker_paint_calendar(ui, id, t, s, selection, o, presentation);
    return result;
}
/* Private action facade paint seam; never reduces or submits semantics. */
void cui_picker_actions_paint(cui_context *ui, cui_id id, const cui_theme *t, cui_calendar_state *s,
                              cui_date_selection *value, cui_calendar_options o,
                              cui_calendar_presentation_options presentation) {
    cui_picker_paint_calendar(ui, id, t, s, value, o, presentation);
}
void cui_picker_paint_date_button(cui_context *ui, cui_id id, const cui_theme *t, cui_str label,
                                  float width, bool disabled, bool clear,
                                  cui_date_picker_presentation_v1 presentation) {
    cui_button_paint(ui, id, t, label,
                     (cui_button_options){.variant = presentation.minimal ? CUI_BUTTON_GHOST
                                                                          : CUI_BUTTON_OUTLINE,
                                          .design_size = presentation.design_size,
                                          .hide_focus_ring = presentation.hide_focus_ring,
                                          .width = width,
                                          .disabled = disabled,
                                          .icon = clear ? (cui_str){0} : cui_string("calendar")});
}
typedef struct {
    cui_id trigger;
    cui_rect previous;
} cui_picker_anchor_watch;

static bool cui_picker_date_anchor_changed(const cui_prepaint_info *info, const void *data,
                                           cui_prepaint_writer *writer) {
    (void)info;
    const cui_picker_anchor_watch *watch = data;
    cui_rect current;
    if (cui_core_prepaint_layout_bounds(writer, watch->trigger, &current) &&
        (current.x != watch->previous.x || current.y != watch->previous.y ||
         current.w != watch->previous.w || current.h != watch->previous.h))
        cui_prepaint_request_frame(writer);
    return true;
}
void cui_picker_watch_date_anchor(cui_context *ui, cui_id trigger, cui_rect previous) {
    const cui_picker_anchor_watch watch = {trigger, previous};
    (void)cui_set_prepaint(ui, (cui_prepaint_options){.callback = cui_picker_date_anchor_changed,
                                                      .payload = &watch,
                                                      .payload_bytes = sizeof watch,
                                                      .command_budget = 1});
}

typedef struct {
    cui_scroll_state scroll;
    cui_rect content;
    uint64_t frame;
    cui_id focus;
    float height;
} cui_picker_popup_scroll_state;

static cui_size cui_picker_popup_content(const cui_theme *t, cui_calendar_options calendar,
                                         float minimum_width, float extra_height) {
    float cell = cui_picker_cell(calendar);
    unsigned months = cui_picker_style_months(calendar);
    float width =
        cui_picker_calendar_month_width(calendar) * months + t->padding * 2 + t->gap * (months - 1);
    return (cui_size){fmaxf(width, minimum_width),
                      cell * 7.7f + 14 + t->padding * 2 + extra_height};
}

static void cui_picker_popup_fit_width(const cui_theme *t, cui_calendar_options *calendar,
                                       float width) {
    unsigned months = cui_picker_style_months(*calendar);
    float available = (width - 2 * t->padding - (months - 1) * t->gap) / months;
    calendar->cell_size = fmaxf(
        20, fminf(cui_picker_cell(*calendar), floorf((available - CUI_PICKER_CELL_GAP * 6) / 7)));
}

cui_picker_popup_layout cui_picker_popup_resolve(const cui_theme *t, cui_date_picker_options *o,
                                                 cui_picker_popup_view view, float minimum_width,
                                                 float extra_height) {
    cui_picker_popup_layout layout = {0};
    cui_rect viewport = o->viewport;
    bool valid_viewport = isfinite(viewport.x) && isfinite(viewport.y) && isfinite(viewport.w) &&
                          isfinite(viewport.h) && viewport.w > 0 && viewport.h > 0;
    bool fit_calendar = view.responsive && valid_viewport && isfinite(o->calendar.cell_size) &&
                        o->calendar.cell_size >= 0;
    if (fit_calendar)
        cui_picker_popup_fit_width(t, &o->calendar, viewport.w);
    layout.content = cui_picker_popup_content(t, o->calendar, minimum_width, extra_height);
    layout.minimum_height = fmaxf(48, 2 * t->font_size);
    if (view.responsive && valid_viewport && layout.content.height > viewport.h &&
        viewport.h >= layout.minimum_height) {
        layout.overflow = true;
        layout.scroll = cui_scroll_resolve(t, (cui_scroll_options){.width = viewport.w,
                                                                   .height = viewport.h,
                                                                   .vertical = true,
                                                                   .axis_lock = true,
                                                                   .scrollbar_style = view.style});
        layout.gutter = viewport.w - cui_scroll_layout(layout.scroll).viewport.width;
        if (fit_calendar)
            cui_picker_popup_fit_width(t, &o->calendar, viewport.w - layout.gutter);
        layout.content = cui_picker_popup_content(t, o->calendar, minimum_width, extra_height);
    }
    layout.usable = valid_viewport && isfinite(layout.content.width) &&
                    isfinite(layout.content.height) &&
                    layout.content.width + layout.gutter <= viewport.w &&
                    (layout.overflow || layout.content.height <= viewport.h);
    return layout;
}

static void cui_picker_popup_reveal_focus(cui_context *ui, cui_id popup, cui_id body,
                                          cui_picker_popup_scroll_state *s, float height) {
    cui_id focus = cui_focused(ui);
    if (!focus || focus == cui_scrollbar_id(body, true) || !cui_focus_within(ui, popup)) {
        s->focus = 0;
        return;
    }
    if (focus == s->focus && height == s->height)
        return;
    cui_rect target = cui_bounds(ui, focus);
    if (target.h <= 0 || s->content.h <= 0)
        return;
    float top = target.y - s->content.y;
    s->scroll.y = fminf(top, fmaxf(s->scroll.y, top + target.h - height));
    s->focus = focus;
}

bool cui_picker_popup_begin(cui_context *ui, cui_id trigger, const cui_theme *t,
                            cui_overlay *overlay, cui_str name, cui_rect viewport,
                            cui_picker_popup_layout layout, bool track_anchor, bool was_open,
                            cui_picker_popup_scope *scope) {
    *scope = (cui_picker_popup_scope){0};
    (void)cui_set_semantic_popup_v1(ui, trigger, CUI_SEMANTIC_POPUP_DIALOG);
    if (!overlay->open)
        return false;
    cui_rect anchor = cui_bounds(ui, trigger);
    cui_size panel = layout.content;
    if (layout.overflow) {
        float above = anchor.y - viewport.y - 4;
        float below = viewport.y + viewport.h - anchor.y - anchor.h - 4;
        float side = fminf(viewport.h, fmaxf(above, below));
        panel.height = side >= layout.minimum_height ? side : viewport.h;
        panel.width += layout.gutter;
    }
    cui_popup_result placement = cui_popup_place(anchor, panel, viewport, CUI_POPUP_BELOW, 4);
    cui_overlay_set_bounds(overlay, placement.bounds);
    if (!cui_overlay_begin(ui, overlay))
        return false;
    cui_begin_portal(ui, overlay->id,
                     (cui_box){.background = t->surface,
                               .border = t->border,
                               .border_width = 1,
                               .radius = t->radius,
                               .align_x = CUI_ALIGN_CENTER,
                               .align_y = CUI_ALIGN_CENTER,
                               .clip = true},
                     placement.bounds, 100);
    cui_interact(ui, overlay->id, CUI_ROLE_DIALOG, name, false, false, 0);
    if (track_anchor)
        cui_picker_watch_date_anchor(ui, trigger, anchor);
    if (!layout.overflow)
        return true;

    cui_picker_popup_scroll_state *s =
        cui_resource_get(ui, overlay->id, UINT64_C(0x25a6323d8f5c14be), sizeof *s, NULL, NULL);
    if (!s)
        return true;
    uint64_t frame = cui_frame_sequence(ui);
    if (!was_open || s->frame + 1 != frame)
        *s = (cui_picker_popup_scroll_state){0};
    s->frame = frame;
    cui_id body = overlay->id ^ UINT64_C(0x19401103ef2cd125);
    cui_id content = overlay->id ^ UINT64_C(0xb4871edd8583f6a9);
    cui_scroll_options scroll = layout.scroll;
    scroll.width = panel.width;
    scroll.height = panel.height;
    scroll.content_height = s->content.h > 0 ? s->content.h : layout.content.height;
    cui_picker_popup_reveal_focus(ui, overlay->id, body, s, scroll.height);
    s->height = scroll.height;
    if (cui_scrollable_begin(ui, body, t, &s->scroll, scroll)) {
        cui_begin_box(ui, content, (cui_box){.width = -1, .align_x = CUI_ALIGN_CENTER});
        cui_track_bounds(ui, content, &s->content);
        *scope = (cui_picker_popup_scope){.state = &s->scroll, .options = scroll, .body = body};
    }
    return true;
}

void cui_picker_popup_end(cui_context *ui, const cui_theme *t, cui_picker_popup_scope *scope) {
    if (scope->state) {
        cui_end_box(ui);
        cui_scrollable_end_ex(ui, scope->body, t, scope->state, scope->options);
    }
    cui_end_box(ui);
    cui_overlay_end(ui);
}

void cui_picker_popup_viewport_reason(cui_picker_popup_trace *trace, bool disabled_by_viewport) {
    if (disabled_by_viewport && trace && trace->reason == CUI_DATE_PICKER_POPUP_DISABLED)
        trace->reason = CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT;
}

cui_str cui_picker_date_caption(cui_date_selection selection, cui_date_picker_options options,
                                cui_str formatted, char text[200]) {
    if (formatted.length)
        return formatted;
    if (!cui_date_valid(selection.start))
        return options.placeholder.length ? options.placeholder : cui_string("Select date");
    cui_date_format_locale(selection.start, options.calendar.locale, text, 200);
    if (options.calendar.range && cui_date_valid(selection.end)) {
        char end[96];
        cui_date_format_locale(selection.end, options.calendar.locale, end, sizeof end);
        const size_t length = strlen(text);
        snprintf(text + length, 200 - length, " / %s", end);
    }
    return cui_string(text);
}

bool cui_picker_date_picker_styled(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                                   cui_date_picker_state *s, cui_date_selection *selection,
                                   cui_date_picker_options o,
                                   cui_date_picker_calendar_options extension,
                                   cui_picker_trigger_format *format,
                                   cui_date_picker_presentation_v1 presentation, bool track_anchor,
                                   cui_picker_popup_view view, cui_picker_popup_trace *popup) {
    if (!ui || !t || !s || !selection)
        return false;
    cui_picker_popup_layout layout = cui_picker_popup_resolve(t, &o, view, 0, 0);
    bool viewport_disabled =
        view.responsive && !layout.usable && !o.disabled && !o.calendar.disabled;
    o.disabled |= view.responsive && !layout.usable;
    bool was_open = s->overlay.open;
    cui_calendar_result result = cui_picker_date_reduce_present(
        ui, id, cui_picker_style_id(id, 900), name, s, selection, o, extension, format, popup);
    cui_picker_popup_viewport_reason(popup, viewport_disabled);
    char value[200];
    cui_str description = cui_picker_trigger_text(format);
    cui_str label = cui_picker_date_caption(*selection, o, description, value);
    cui_picker_paint_date_button(ui, id, t, label, isfinite(o.width) && o.width > 0 ? o.width : 240,
                                 o.disabled, false, presentation);
    if (s->overlay.open &&
        (!isfinite(o.viewport.x) || !isfinite(o.viewport.y) || !isfinite(o.viewport.w) ||
         !isfinite(o.viewport.h) || o.viewport.w <= 0 || o.viewport.h <= 0)) {
        cui_overlay_close(ui, &s->overlay);
        cui_set_semantic_details(
            ui, id, (cui_semantic_details){.description = description, .controls = s->overlay.id});
        (void)cui_set_semantic_popup_v1(ui, id, CUI_SEMANTIC_POPUP_DIALOG);
        cui_picker_trace_popup(popup, CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT, SIZE_MAX);
        return false;
    }
    cui_picker_popup_scope scope;
    const cui_str popup_name = name.length ? name : cui_string("Select date");
    if (!cui_picker_popup_begin(ui, id, t, &s->overlay, popup_name, o.viewport, layout,
                                track_anchor, was_open, &scope))
        return !s->overlay.open && result.changed;
    cui_calendar_options calendar = o.calendar;
    calendar.disabled = calendar.disabled || o.disabled;
    cui_calendar_submit_ex(ui, cui_picker_style_id(id, 900), &s->calendar, *selection, calendar,
                           extension.presentation);
    cui_picker_paint_calendar(ui, cui_picker_style_id(id, 900), t, &s->calendar, selection,
                              calendar, extension.presentation);
    if (!was_open) {
        cui_id calendar_id = cui_picker_style_id(id, 900);
        cui_id focus = s->calendar.view == CUI_CALENDAR_YEARS
                           ? (cui_calendar_year_enabled(s->calendar.year_cursor, calendar)
                                  ? cui_calendar_year_id(calendar_id, s->calendar.year_cursor)
                                  : cui_calendar_navigation_id(calendar_id, 5))
                       : s->calendar.view == CUI_CALENDAR_MONTHS
                           ? cui_calendar_month_id(calendar_id, s->calendar.month_cursor)
                           : cui_calendar_day_id(calendar_id, s->calendar.cursor);
        cui_focus(ui, focus);
    }
    cui_picker_popup_end(ui, t, &scope);
    return result.changed;
}
bool cui_date_picker_ex(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                        cui_date_picker_state *s, cui_date_selection *selection,
                        cui_date_picker_options o, cui_date_picker_calendar_options extension) {
    return cui_picker_date_picker_styled(ui, id, t, name, s, selection, o, extension, NULL,
                                         (cui_date_picker_presentation_v1){0}, false,
                                         (cui_picker_popup_view){0}, NULL);
}
bool cui_date_picker(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                     cui_date_picker_state *s, cui_date_selection *selection,
                     cui_date_picker_options o) {
    return cui_date_picker_ex(ui, id, t, name, s, selection, o,
                              (cui_date_picker_calendar_options){0});
}
enum { CUI_PICKER_TIME_GAP = 4, CUI_PICKER_TIME_PADDING = 2 };

static float cui_picker_time_segment_width(const cui_theme *theme) {
    return theme->font_size * 2;
}

bool cui_picker_time_preferred_width(cui_context *ui, const cui_theme *theme,
                                     cui_time_options options, cui_text_defaults_v2 defaults,
                                     float *out) {
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        *out = cui_picker_time_prepare(ui, theme, options, defaults).size.width;
        return isfinite(*out);
    }
    const unsigned separators = options.seconds ? 2 : 1;
    const unsigned segments = separators + 1 + options.twelve_hour;
    float separator;
    if (!cui_core_preferred_text_width(ui, cui_string(":"), theme->font_size, 0,
                                       (cui_text_style){0}, &separator))
        return false;
    *out = 2 * truncf(theme->padding) + segments * cui_picker_time_segment_width(theme) +
           separators * separator + (segments + separators - 1) * CUI_PICKER_TIME_GAP;
    return isfinite(*out);
}

static cui_str cui_picker_time_label(cui_time time, cui_time_options options, unsigned segment,
                                     char text[4]) {
    if (segment == 3)
        return cui_string(time.hour >= 12 ? "PM" : "AM");
    unsigned value = segment == 0 ? time.hour : segment == 1 ? time.minute : time.second;
    if (segment == 0 && options.twelve_hour)
        value = (value + 11) % 12 + 1;
    snprintf(text, 4, "%02u", value);
    return cui_string(text);
}

static float cui_picker_time_line_height(cui_context *ui, cui_control_label_type type) {
    return fmaxf(1, cui_control_label_line_extent(ui, type));
}

bool cui_picker_time_preferred_height(cui_context *ui, const cui_theme *theme, cui_time time,
                                      cui_time_options options, cui_text_defaults_v2 defaults,
                                      float *out) {
    const float inset = 2 * cui_picker_layout_spacing(theme->padding);
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        const cui_control_label_type type =
            cui_control_label_typography(ui, defaults, theme->font_size, 0, true);
        *out = inset + cui_picker_time_line_height(ui, type) + 2 * CUI_PICKER_TIME_PADDING;
        return isfinite(*out);
    }
    if (!cui_time_valid(time))
        return false;
    const cui_text_style plain = {0};
    float tallest;
    if (!cui_core_measure_fitting_text_height(ui, cui_string(":"), theme->font_size, 0, plain,
                                              FLT_MAX, &tallest))
        return false;
    const float width =
        fmaxf(1, cui_picker_time_segment_width(theme) - 2 * CUI_PICKER_TIME_PADDING);
    for (unsigned i = 0; i < 4; ++i) {
        if ((i == 2 && !options.seconds) || (i == 3 && !options.twelve_hour))
            continue;
        char text[4];
        const cui_str label = cui_picker_time_label(time, options, i, text);
        float height;
        if (!cui_core_measure_fitting_text_height(ui, label, theme->font_size, 0, plain, width,
                                                  &height))
            return false;
        tallest = fmaxf(tallest, height + 2 * CUI_PICKER_TIME_PADDING);
    }
    *out = inset + tallest;
    return isfinite(*out);
}

cui_picker_time_presentation cui_picker_time_prepare(cui_context *ui, const cui_theme *theme,
                                                     cui_time_options options,
                                                     cui_text_defaults_v2 defaults) {
    const cui_control_label_type type =
        cui_control_label_typography(ui, defaults, theme->font_size, 0, true);
    float number = 2 * type.size, period = number;
    /* One fixed width covers each valid hour, minute and second. */
    for (unsigned i = 0; i < 60; i++) {
        const char digits[] = {(char)('0' + i / 10), (char)('0' + i % 10)};
        const cui_size measured =
            cui_measure_text_ex(ui, (cui_str){digits, 2}, type.size, type.style);
        number = fmaxf(number, ceilf(measured.width) + 2 * CUI_PICKER_TIME_PADDING);
    }
    if (options.twelve_hour) {
        const cui_size am = cui_measure_text_ex(ui, cui_string("AM"), type.size, type.style);
        const cui_size pm = cui_measure_text_ex(ui, cui_string("PM"), type.size, type.style);
        period = fmaxf(period, ceilf(fmaxf(am.width, pm.width)) + 2 * CUI_PICKER_TIME_PADDING);
    }
    const float separator =
        ceilf(cui_measure_text_ex(ui, cui_string(":"), type.size, type.style).width);
    const unsigned separators = options.seconds ? 2 : 1;
    const float pad = 2 * cui_picker_layout_spacing(theme->padding);
    const float line = cui_picker_time_line_height(ui, type);
    return (cui_picker_time_presentation){
        .size = {pad + (separators + 1) * number + separators * separator +
                     2 * separators * CUI_PICKER_TIME_GAP +
                     (options.twelve_hour ? period + CUI_PICKER_TIME_GAP : 0),
                 pad + line + 2 * CUI_PICKER_TIME_PADDING},
        .style = type.style,
        .font = type.size,
        .line_height = line,
        .number_width = number,
        .period_width = period,
        .separator_width = separator};
}

void cui_picker_time_paint_prepared(cui_context *ui, cui_id id, const cui_theme *t,
                                    const cui_time *time, cui_time_options options,
                                    const cui_picker_time_presentation *type) {
    if (!ui || !t || !time || !cui_time_valid(*time))
        return;
    cui_begin_box(ui, id,
                  (cui_box){.row = true,
                            .gap = CUI_PICKER_TIME_GAP,
                            .align_y = type ? CUI_ALIGN_CENTER : CUI_ALIGN_START,
                            .padding = t->padding,
                            .radius = t->radius,
                            .background = t->surface,
                            .border = t->border,
                            .border_width = 1});
    for (unsigned i = 0; i < 4; ++i) {
        if ((i == 2 && !options.seconds) || (i == 3 && !options.twelve_hour))
            continue;
        char text[4];
        const cui_str label = cui_picker_time_label(*time, options, i, text);
        cui_id segment = cui_time_segment_id(id, i);
        const bool focused = cui_focused(ui) == segment;
        cui_box cell = {.width = cui_picker_time_segment_width(t),
                        .padding = CUI_PICKER_TIME_PADDING,
                        .radius = t->radius,
                        .background = focused ? t->primary : t->surface};
        if (type) {
            cell.width = i == 3 ? type->period_width : type->number_width;
            cell.height = type->line_height + 2 * CUI_PICKER_TIME_PADDING;
            cell.fixed_width = cell.fixed_height = true;
            cell.align_x = cell.align_y = CUI_ALIGN_CENTER;
            cell.clip = true;
        }
        cui_begin_box(ui, segment, cell);
        const cui_color ink = options.disabled ? t->muted : focused ? t->on_primary : t->text;
        if (type)
            cui_text_line(ui, label, type->font, ink, type->line_height, type->style);
        else
            cui_text(ui, label, t->font_size, ink);
        cui_end_box(ui);
        if (i == 0 || (i == 1 && options.seconds)) {
            if (type) {
                cui_begin_box(ui, 0,
                              (cui_box){.width = type->separator_width,
                                        .height = type->line_height,
                                        .fixed_width = true,
                                        .fixed_height = true});
                cui_text_line(ui, cui_string(":"), type->font, t->muted, type->line_height,
                              type->style);
                cui_end_box(ui);
            } else
                cui_text(ui, cui_string(":"), t->font_size, t->muted);
        }
    }
    cui_end_box(ui);
}
void cui_picker_time_paint(cui_context *ui, cui_id id, const cui_theme *t, const cui_time *time,
                           cui_time_options options) {
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        const cui_picker_time_presentation type = cui_picker_time_prepare(ui, t, options, defaults);
        cui_picker_time_paint_prepared(ui, id, t, time, options, &type);
    } else
        cui_picker_time_paint_prepared(ui, id, t, time, options, NULL);
}
bool cui_time_field(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                    cui_time_state *state, cui_time *time, cui_time_options options) {
    if (!t || !state || !time || !cui_time_valid(*time))
        return false;
    bool changed = cui_base_time_field(ui, id, name, state, time, options);
    cui_picker_time_paint(ui, id, t, time, options);
    return changed;
}
float cui_picker_color_content_width(float requested) {
    return isfinite(requested) && requested >= 120 ? fminf(requested, 1000) : 240;
}

enum { CUI_COLOR_TRACK_HEIGHT = 20, CUI_COLOR_CHANNEL_HEIGHT = 40, CUI_COLOR_SWATCH_SIZE = 24 };

static float cui_picker_color_plane_height(float width) {
    return width * .6f;
}

bool cui_picker_color_preferred_height(cui_context *ui, const cui_theme *t, cui_color color,
                                       cui_color_picker_options options, float *height) {
    char hex[10];
    cui_color_format_hex(color, options.alpha, hex, sizeof hex);
    const float width = cui_picker_color_content_width(options.width);
    float label_height;
    if (!cui_core_measure_fitting_text_height(ui, cui_string(hex), t->font_size, 0,
                                              (cui_text_style){0}, width, &label_height))
        return false;
    const unsigned tracks = options.alpha ? 2 : 1;
    const unsigned channels = options.alpha ? 4 : 3;
    const unsigned gaps = 1 + tracks + channels + (options.palette_count > 0);
    *height = cui_picker_color_plane_height(width) + tracks * CUI_COLOR_TRACK_HEIGHT +
              channels * CUI_COLOR_CHANNEL_HEIGHT + fmaxf(CUI_COLOR_SWATCH_SIZE, label_height) +
              (options.palette_count ? CUI_COLOR_SWATCH_SIZE : 0) +
              gaps * cui_picker_layout_spacing(t->gap) + 2 * cui_picker_layout_spacing(t->padding);
    return isfinite(*height);
}

bool cui_color_picker(cui_context *ui, cui_id id, const cui_theme *t, cui_color_state *state,
                      cui_color *color, cui_color_picker_options options) {
    if (!t || !state || !color || (!options.palette && options.palette_count) ||
        options.palette_count > 64)
        return false;
    bool changed = cui_base_color_picker(ui, id, state, color, options);
    const float width = cui_picker_color_content_width(options.width);
    const float plane_height = cui_picker_color_plane_height(width);
    cui_begin_box(
        ui, id,
        (cui_box){
            .gap = t->gap, .padding = t->padding, .radius = t->radius, .background = t->surface});
    cui_begin_box(ui, cui_color_part_id(id, 2), (cui_box){.width = width, .height = plane_height});
    for (unsigned y = 0; y < 8; ++y) {
        cui_begin_box(ui, cui_picker_style_id(id, 1000 + y),
                      (cui_box){.row = true, .height = plane_height / 8});
        for (unsigned x = 0; x < 12; ++x) {
            cui_hsv hsv = {state->hsv.hue, x / 11.f, 1 - y / 7.f, 1};
            bool marker = (unsigned)lroundf(state->hsv.saturation * 11) == x &&
                          (unsigned)lroundf((1 - state->hsv.value) * 7) == y;
            cui_begin_box(ui, cui_picker_style_id(id, 1100 + y * 12 + x),
                          (cui_box){.width = width / 12,
                                    .height = plane_height / 8,
                                    .background = cui_color_from_hsv(hsv),
                                    .border = marker ? t->focus : (cui_color){0},
                                    .border_width = marker ? 2 : 0});
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
    cui_begin_box(ui, cui_color_part_id(id, 1),
                  (cui_box){.row = true, .width = width, .height = CUI_COLOR_TRACK_HEIGHT});
    for (unsigned x = 0; x < 24; ++x) {
        cui_begin_box(ui, cui_picker_style_id(id, 1300 + x),
                      (cui_box){.width = width / 24,
                                .height = CUI_COLOR_TRACK_HEIGHT,
                                .background = cui_color_from_hsv((cui_hsv){x * 15.f, 1, 1, 1})});
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (options.alpha) {
        cui_begin_box(ui, cui_color_part_id(id, 3),
                      (cui_box){.row = true,
                                .width = width,
                                .height = CUI_COLOR_TRACK_HEIGHT,
                                .background = t->border});
        for (unsigned x = 0; x < 16; ++x) {
            cui_color c = *color;
            c.a = (uint8_t)(x * 17);
            cui_begin_box(
                ui, cui_picker_style_id(id, 1400 + x),
                (cui_box){.width = width / 16, .height = CUI_COLOR_TRACK_HEIGHT, .background = c});
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    const char *names[] = {"R", "G", "B", "A"};
    unsigned channels[] = {color->r, color->g, color->b, color->a};
    for (unsigned i = 0; i < (options.alpha ? 4u : 3u); ++i) {
        char label[24];
        snprintf(label, sizeof(label), "%s %u", names[i], channels[i]);
        cui_id part = cui_color_part_id(id, 20 + i);
        cui_begin_box(ui, part,
                      (cui_box){.width = width,
                                .height = CUI_COLOR_CHANNEL_HEIGHT,
                                .gap = 4,
                                .radius = t->radius,
                                .border = cui_focused(ui) == part ? t->focus : t->border,
                                .border_width = 1});
        cui_text(ui, cui_string(label), t->font_size, options.disabled ? t->muted : t->text);
        if (channels[i]) {
            cui_begin_box(ui, cui_picker_style_id(id, 1500 + i),
                          (cui_box){.width = width * channels[i] / 255.f,
                                    .height = 4,
                                    .background = t->primary});
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    char hex[10];
    cui_color_format_hex(*color, options.alpha, hex, sizeof(hex));
    cui_begin_box(ui, cui_picker_style_id(id, 1600),
                  (cui_box){.row = true, .gap = t->gap, .width = width, .clip = true});
    cui_begin_box(ui, cui_picker_style_id(id, 1601),
                  (cui_box){.width = CUI_COLOR_SWATCH_SIZE,
                            .height = CUI_COLOR_SWATCH_SIZE,
                            .background = *color,
                            .border = t->border,
                            .border_width = 1});
    cui_end_box(ui);
    cui_text(ui, cui_string(hex), t->font_size, t->text);
    cui_end_box(ui);
    if (options.palette_count) {
        cui_begin_box(ui, cui_picker_style_id(id, 1700), (cui_box){.row = true, .gap = 4});
        for (size_t i = 0; i < options.palette_count; ++i) {
            cui_begin_box(ui, cui_color_part_id(id, 100 + (unsigned)i),
                          (cui_box){.width = CUI_COLOR_SWATCH_SIZE,
                                    .height = CUI_COLOR_SWATCH_SIZE,
                                    .background = options.palette[i],
                                    .border = t->border,
                                    .border_width = 1,
                                    .radius = t->radius});
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return changed;
}
