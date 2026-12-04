/* SPDX-License-Identifier: MIT */
#include "cui/cui_description.h"
#include "../base/cui_design_metrics.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_description_layout_internal.h"
#include "cui_text_defaults_internal.h"
#include <math.h>

enum { CUI_DESCRIPTION_LABEL_CAP = 120, CUI_DESCRIPTION_SEPARATOR_HEIGHT = 8 };

typedef struct {
    float px, py, gap;
    cui_control_label_type label, value;
} cui_description_presentation;

static bool cui_description_resolve(cui_context *ui, cui_theme *theme, cui_description_options o,
                                    cui_text_defaults_v2 defaults,
                                    cui_description_presentation *p) {
    float px = 8, py = 4, gap = 4;
    if (o.size == CUI_DESCRIPTION_SMALL || o.size == CUI_DESCRIPTION_XSMALL) {
        px = 4;
        py = gap = 2;
    } else if (o.size == CUI_DESCRIPTION_LARGE) {
        px = 12;
        py = 6;
        gap = 8;
    }
    if (o.design_size) {
        cui_design_metrics d;
        if (!cui_design_resolve(o.design_size, theme->font_size / 16, &d))
            return false;
        theme->font_size = d.font_size;
        px = d.padding_x;
        py = d.padding_y;
        gap = d.gap;
    }
    if (o.unbordered)
        px = py = 0;
    const float font =
        !o.design_size && defaults.font_size > 0 ? defaults.font_size : theme->font_size;
    const float label = font * .875f;
    *p = (cui_description_presentation){
        .px = px,
        .py = py,
        .gap = gap,
        .label = cui_control_label_typography(ui, defaults, label, label * 1.618034f, false),
        .value = cui_control_label_typography(ui, defaults, font, font * 1.618034f, false),
    };
    return true;
}

static cui_box cui_description_label_box(const cui_theme *theme, cui_description_options o,
                                         size_t column) {
    cui_box box = {
        .width = o.vertical             ? -1
                 : o.custom_label_width ? o.label_width
                                        : .5f,
        .fixed_width = !o.vertical && o.custom_label_width,
        .width_percent = !o.vertical && (!o.custom_label_width || o.label_width_percent),
        .height = o.vertical ? 0 : -1,
        .background = !o.unbordered ? theme->description_list_label : (cui_color){0},
        .border = theme->border,
        .custom_border_edges = true,
    };
    if (!o.unbordered) {
        if (o.vertical)
            box.border_edges.bottom = 1;
        else {
            box.border_edges.right = 1;
            box.border_edges.left = column ? 1 : 0;
        }
    }
    return box;
}

static bool cui_description_measure_cell(cui_context *ui, const cui_theme *theme,
                                         const cui_description_item *item,
                                         cui_description_options o, cui_description_presentation p,
                                         size_t column, float width, float *height) {
    if (item->render_label || item->render_value)
        return false;
    const cui_box box = cui_description_label_box(theme, o, column);
    float label = o.vertical ? width : box.width_percent ? width * box.width : box.width;
    if (!o.vertical && !o.custom_label_width)
        label = fminf(label, CUI_DESCRIPTION_LABEL_CAP);
    const float label_lane = label - 2 * p.px - box.border_edges.left - box.border_edges.right;
    const float value_lane = (o.vertical ? width : width - label) - 2 * p.px;
    float lh, vh;
    if (!cui_core_measure_paragraph_height(ui, item->label, p.label.size, p.label.line_height,
                                           p.label.style, CUI_TEXT_WRAP_WORDS, label_lane, &lh) ||
        !cui_core_measure_paragraph_height(ui, item->value, p.value.size, p.value.line_height,
                                           p.value.style, CUI_TEXT_WRAP_WORDS, value_lane, &vh))
        return false;
    lh += 2 * p.py + box.border_edges.bottom;
    vh += 2 * p.py;
    *height = o.vertical ? lh + vh : fmaxf(lh, vh);
    return isfinite(*height);
}

bool cui_description_measure_height(cui_context *ui, const cui_theme *theme,
                                    const cui_description_item *items, size_t count,
                                    cui_description_options o, cui_text_defaults_v2 defaults,
                                    float *height) {
    if (!isfinite(o.width) || o.width <= 0)
        return false;
    const float frame = o.unbordered ? 0 : 2;
    const float inner = o.width - frame;
    cui_theme resolved = *theme;
    cui_description_presentation p;
    if (!cui_description_resolve(ui, &resolved, o, defaults, &p))
        return false;
    float extent = frame;
    size_t cursor = 0;
    cui_description_row row;
    while (cui_description_next_row(items, count, o.columns, &cursor, &row)) {
        float row_height = row.separator ? CUI_DESCRIPTION_SEPARATOR_HEIGHT : 0;
        if (!row.separator) {
            for (size_t col = 0; col < row.count; ++col) {
                const cui_description_item *item = &items[row.first + col];
                const float width = inner * cui_description_fraction(&row, item->span, o.columns);
                float cell;
                if (!cui_description_measure_cell(ui, &resolved, item, o, p, col, width, &cell))
                    return false;
                row_height = fmaxf(row_height, cell);
            }
        }
        extent += row_height + (cursor < count ? (o.unbordered ? truncf(p.gap) : 1) : 0);
    }
    *height = extent;
    return isfinite(extent);
}

static cui_id cui_description_part(cui_id id, unsigned part) {
    return id ^ (UINT64_C(0x918c45e73f120a61) * (part + 1));
}
static void cui_description_spacer(cui_context *ui, cui_id id, float width, float height) {
    cui_begin_box(
        ui, id,
        (cui_box){.width = width, .height = height, .fixed_width = true, .fixed_height = true});
    cui_end_box(ui);
}
static void cui_description_content(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_str text, cui_description_render_fn render, void *user,
                                    cui_box box, float width_cap, float px, float py, bool label,
                                    cui_control_label_type type) {
    cui_begin_box(ui, id, box);
    if (width_cap > 0)
        cui_core_cap_percent_width(ui, width_cap);
    cui_description_spacer(ui, cui_description_part(id, 0), 0, py + box.border_edges.top);
    cui_begin_box(ui, cui_description_part(id, 1), (cui_box){.width = -1, .row = true});
    cui_description_spacer(ui, cui_description_part(id, 2), px + box.border_edges.left, 0);
    cui_id body = cui_description_part(id, 3);
    cui_begin_box(ui, body, (cui_box){.width = -1, .clip = !render});
    cui_theme content = *theme;
    if (label) {
        content.font_size *= .875f;
        content.text = theme->description_list_label_foreground;
    }
    if (render)
        render(ui, &content, body, user);
    else {
        cui_interact(ui, body, CUI_ROLE_LABEL, text, false, false, 0);
        cui_set_tab_stop(ui, body, false);
        const cui_text_paint paint = {.kind = CUI_TEXT_PAINT_SOLID, .color = content.text};
        (void)cui_core_text_paragraph_painted(ui, text, type.size, type.line_height, type.style,
                                              CUI_TEXT_WRAP_WORDS, CUI_TEXT_ALIGN_LEFT, paint,
                                              true);
    }
    cui_end_box(ui);
    cui_description_spacer(ui, cui_description_part(id, 4), px + box.border_edges.right, 0);
    cui_end_box(ui);
    cui_description_spacer(ui, cui_description_part(id, 5), 0, py + box.border_edges.bottom);
    cui_end_box(ui);
}
bool cui_description_list(cui_context *ui, cui_id id, const cui_theme *theme,
                          const cui_description_item *items, size_t count,
                          cui_description_options options) {
    if (!ui || !id || !theme || !cui_design_valid(options.design_size) || (!items && count) ||
        !isfinite(options.width) || options.width < -1 || !isfinite(theme->font_size) ||
        theme->font_size <= 0 ||
        (options.custom_label_width && (!isfinite(options.label_width) || options.label_width < 0)))
        return false;
    for (size_t i = 0; i < count; ++i) {
        if (!items[i].id || items[i].id == id)
            return false;
        for (size_t j = 0; j < i; ++j)
            if (items[j].id == items[i].id)
                return false;
    }
    float width = options.width;
    const bool definite = width > 0 || cui_core_query_column_inner_width(ui, &width);
    if (definite && width == 0)
        return true;
    const bool bordered = !options.unbordered;
    cui_theme resolved = *theme;
    cui_description_presentation p;
    if (!cui_description_resolve(ui, &resolved, options, cui_get_text_defaults_v2(ui), &p))
        return false;
    theme = &resolved;
    const bool default_horizontal_label = !options.vertical && !options.custom_label_width;
    cui_begin_box(ui, id,
                  (cui_box){.width = definite ? width : -1,
                            .padding = bordered ? 1 : 0,
                            .gap = bordered ? 0 : p.gap,
                            .border = theme->border,
                            .border_width = bordered ? 1 : 0,
                            .radius = bordered ? theme->radius : 0,
                            .clip = true});
    cui_interact(ui, id, CUI_ROLE_GROUP, options.name, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    size_t cursor = 0;
    cui_description_row row;
    while (cui_description_next_row(items, count, options.columns, &cursor, &row)) {
        cui_id row_id = cui_description_part(items[row.first].id, 17);
        cui_begin_box(ui, row_id, (cui_box){.width = -1, .row = true});
        if (row.separator) {
            cui_begin_box(
                ui, items[row.first].id,
                (cui_box){.width = -1,
                          .height = CUI_DESCRIPTION_SEPARATOR_HEIGHT,
                          .background = bordered ? theme->description_list_label : (cui_color){0}});
            cui_end_box(ui);
        } else {
            for (size_t col = 0; col < row.count; ++col) {
                const cui_description_item *item = &items[row.first + col];
                float fraction = cui_description_fraction(&row, item->span, options.columns);
                cui_begin_box(ui, item->id,
                              (cui_box){.width = fraction,
                                        .width_percent = true,
                                        .row = !options.vertical,
                                        .height = options.vertical ? 0 : -1});
                const cui_box label = cui_description_label_box(theme, options, col);
                cui_description_content(ui, cui_description_part(item->id, 10), theme, item->label,
                                        item->render_label, item->label_user, label,
                                        default_horizontal_label ? CUI_DESCRIPTION_LABEL_CAP : 0,
                                        p.px, p.py, true, p.label);
                cui_description_content(ui, cui_description_part(item->id, 11), theme, item->value,
                                        item->render_value, item->value_user,
                                        (cui_box){.width = -1}, 0, p.px, p.py, false, p.value);
                cui_end_box(ui);
            }
        }
        cui_end_box(ui);
        if (bordered && cursor < count) {
            cui_begin_box(ui, cui_description_part(row_id, 18),
                          (cui_box){.width = -1, .height = 1, .background = theme->border});
            cui_end_box(ui);
        }
    }
    cui_end_box(ui);
    return true;
}
