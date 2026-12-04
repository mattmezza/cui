/* SPDX-License-Identifier: MIT */
#include "../base/cui_table_internal.h"
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_icon.h"
#include "cui/cui_table_events.h"
#include "cui_data_table_internal.h"
#include "cui_scroll_private.h"
#include "cui_text_defaults_internal.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
static cui_id style_id(cui_id id, unsigned part) {
    return id ^ (UINT64_C(0x09153d4ea892181d) + part * UINT64_C(0x9e3779b97f4a7c15));
}
static cui_align align(cui_table_align a) {
    return a == CUI_TABLE_ALIGN_RIGHT    ? CUI_ALIGN_END
           : a == CUI_TABLE_ALIGN_CENTER ? CUI_ALIGN_CENTER
                                         : CUI_ALIGN_START;
}
static bool table_dimension_valid(float value) {
    return isfinite(value) && value >= 0 && value <= 65536;
}
static bool table_name_valid(cui_str name) {
    return !name.length || name.data;
}
static void table_apply_style(cui_box *, const cui_table_cell_style_v1 *);

bool cui_table_begin_ex(cui_context *ui, cui_id id, const cui_theme *t, cui_table_basic_options o) {
    return cui_table_begin_styled_v1(ui, id, t, o, NULL);
}
bool cui_table_begin_styled_v1(cui_context *ui, cui_id id, const cui_theme *t,
                               cui_table_basic_options o, const cui_table_part_style_v1 *style) {
    if (!ui || !t || !id || !table_dimension_valid(o.width) ||
        !table_name_valid(o.accessible_name) || o.row_count > INT_MAX || o.column_count > INT_MAX ||
        !cui_table_part_style_valid_v1(style))
        return false;
    cui_interact(ui, id, CUI_ROLE_TABLE,
                 o.accessible_name.length ? o.accessible_name : cui_string("Table"), false, false,
                 0);
    cui_set_tab_stop(ui, id, false);
    cui_set_semantic_details(
        ui, id, (cui_semantic_details){.row_count = o.row_count, .column_count = o.column_count});
    cui_box box = {.width = o.width,
                   .background = t->surface,
                   .border = t->border,
                   .border_width = 1,
                   .radius = t->radius};
    table_apply_style(&box, style);
    cui_begin_box(ui, id, box);
    return true;
}
bool cui_table_begin_cell_ex(cui_context *ui, cui_id id, const cui_theme *t,
                             cui_table_cell_options o) {
    return cui_table_begin_cell_spanning_v1(ui, id, t, o, 1);
}
bool cui_table_begin_cell_spanning_v1(cui_context *ui, cui_id id, const cui_theme *t,
                                      cui_table_cell_options o, unsigned column_span) {
    return cui_table_begin_cell_styled_v1(ui, id, t, o, column_span, NULL);
}

bool cui_table_cell_style_valid_v1(const cui_table_cell_style_v1 *style) {
    if (!style)
        return true;
    const uint32_t known = CUI_TABLE_CELL_STYLE_PADDING_V1 | CUI_TABLE_CELL_STYLE_BACKGROUND_V1 |
                           CUI_TABLE_CELL_STYLE_BORDER_V1 | CUI_TABLE_CELL_STYLE_CORNERS_V1;
    return !(style->fields & ~known) &&
           (!(style->fields & CUI_TABLE_CELL_STYLE_PADDING_V1) ||
            cui_table_column_padding_valid_internal(style->padding)) &&
           (!(style->fields & CUI_TABLE_CELL_STYLE_BORDER_V1) ||
            cui_table_column_padding_valid_internal(style->border_widths)) &&
           (!(style->fields & CUI_TABLE_CELL_STYLE_CORNERS_V1) ||
            cui_table_column_padding_valid_internal(
                (cui_border_edges){style->corners.top_left, style->corners.top_right,
                                   style->corners.bottom_left, style->corners.bottom_right}));
}

bool cui_table_part_style_valid_v1(const cui_table_part_style_v1 *style) {
    return (!style || !(style->fields & CUI_TABLE_CELL_STYLE_PADDING_V1)) &&
           cui_table_cell_style_valid_v1(style);
}

static void table_apply_style(cui_box *box, const cui_table_cell_style_v1 *style) {
    if (!style || !style->fields)
        return;
    /* Zero dimensions use FIT. Leave room for both maximum edges on that axis. */
    const float fit_limit = 2 * 4096.0f + 1;
    float width = box->width > 0 ? box->width : fit_limit;
    float height = box->height > 0 ? box->height : fit_limit;
    if (style->fields & CUI_TABLE_CELL_STYLE_PADDING_V1) {
        box->custom_padding = true;
        box->padding_edges = cui_table_fit_padding_internal(style->padding, fmaxf(0, width - 1),
                                                            fmaxf(0, height - 1));
    }
    if (style->fields & CUI_TABLE_CELL_STYLE_BACKGROUND_V1)
        box->background = style->background;
    if (style->fields & CUI_TABLE_CELL_STYLE_BORDER_V1) {
        box->custom_border_edges = true;
        box->border_edges = cui_table_fit_padding_internal(style->border_widths, width, height);
        box->border = style->border;
    }
    if (style->fields & CUI_TABLE_CELL_STYLE_CORNERS_V1) {
        box->custom_corners = true;
        box->corner_radii = style->corners;
    }
}

bool cui_table_begin_cell_styled_v1(cui_context *ui, cui_id id, const cui_theme *t,
                                    cui_table_cell_options o, unsigned column_span,
                                    const cui_table_cell_style_v1 *style) {
    if (!ui || !t || !id || !table_dimension_valid(o.width) || !table_dimension_valid(o.height) ||
        !isfinite(o.padding) || o.padding < 0 || o.padding > 4096 || !table_name_valid(o.name) ||
        o.align < CUI_TABLE_ALIGN_LEFT || o.align > CUI_TABLE_ALIGN_RIGHT ||
        o.design_size < CUI_DESIGN_INHERIT || o.design_size > CUI_DESIGN_9XL ||
        o.row_index > INT_MAX || o.column_index > INT_MAX || o.parent == id || !column_span ||
        (column_span > 1 && (!o.column_index || column_span - 1 > INT_MAX - o.column_index)) ||
        !cui_table_cell_style_valid_v1(style))
        return false;
    float padding = o.custom_padding ? o.padding : 4;
    if (o.design_size != CUI_DESIGN_INHERIT) {
        cui_design_metrics metrics;
        if (!cui_design_measure(o.design_size, t->font_size / 16, &metrics))
            return false;
        if (!o.height)
            o.height = metrics.control_height;
        if (!o.custom_padding)
            padding = metrics.padding_y;
    }
    cui_interact(ui, id, o.header ? CUI_ROLE_COLUMNHEADER : CUI_ROLE_CELL,
                 o.name.length ? o.name : cui_string(o.header ? "Column" : "Cell"), false, false,
                 0);
    cui_set_tab_stop(ui, id, false);
    cui_set_semantic_details(ui, id,
                             (cui_semantic_details){.parent = o.parent,
                                                    .row_index = o.row_index,
                                                    .column_index = o.column_index,
                                                    .readonly = o.header});
    if (column_span > 1)
        (void)cui_set_semantic_column_span_v1(ui, id, column_span);
    cui_box box = {.width = o.width,
                   .height = o.height,
                   .padding = padding,
                   .clip = true,
                   .align_x = align(o.align),
                   .align_y = CUI_ALIGN_CENTER};
    table_apply_style(&box, style);
    cui_begin_box(ui, id, box);
    return true;
}
void cui_table_begin(cui_context *ui, cui_id id, const cui_theme *t, float width) {
    if (!ui || !t)
        return;
    cui_interact(ui, id, CUI_ROLE_TABLE, cui_string("Table"), false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .background = t->surface,
                            .border = t->border,
                            .border_width = 1,
                            .radius = t->radius});
}
void cui_table_begin_row(cui_context *ui, cui_id id, const cui_theme *t, float height,
                         bool header) {
    cui_table_begin_row_ex(ui, id, t, (cui_table_row_options){.height = height, .header = header});
}
static void table_begin_row_paint(cui_context *ui, cui_id id, const cui_theme *t,
                                  cui_table_row_options o, const cui_table_part_style_v1 *style) {
    if (!ui || !t)
        return;
    cui_interact(ui, id, CUI_ROLE_ROW,
                 o.name.length && o.name.data ? o.name : cui_string(o.header ? "Header" : "Row"),
                 false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_set_semantic_details(
        ui, id,
        (cui_semantic_details){.parent = o.parent,
                               .row_index = o.row_index <= INT_MAX ? o.row_index : 0});
    if (!o.height && o.design_size > CUI_DESIGN_INHERIT && o.design_size <= CUI_DESIGN_9XL) {
        cui_design_metrics metrics;
        if (cui_design_measure(o.design_size, t->font_size / 16, &metrics))
            o.height = metrics.control_height;
    }
    cui_box box = {.height = o.height,
                   .row = true,
                   .background = o.custom_background ? o.background
                                 : o.header          ? t->background
                                                     : t->surface};
    table_apply_style(&box, style);
    cui_begin_box(ui, id, box);
}
void cui_table_begin_row_ex(cui_context *ui, cui_id id, const cui_theme *t,
                            cui_table_row_options o) {
    table_begin_row_paint(ui, id, t, o, NULL);
}
bool cui_table_begin_row_checked(cui_context *ui, cui_id id, const cui_theme *t,
                                 cui_table_row_options o) {
    return cui_table_begin_row_styled_v1(ui, id, t, o, NULL);
}
bool cui_table_begin_row_styled_v1(cui_context *ui, cui_id id, const cui_theme *t,
                                   cui_table_row_options o, const cui_table_part_style_v1 *style) {
    if (!ui || !t || !id || !table_dimension_valid(o.height) || !table_name_valid(o.name) ||
        o.row_index > INT_MAX || o.design_size < CUI_DESIGN_INHERIT ||
        o.design_size > CUI_DESIGN_9XL || o.parent == id || !cui_table_part_style_valid_v1(style))
        return false;
    if (o.design_size != CUI_DESIGN_INHERIT) {
        cui_design_metrics metrics;
        if (!cui_design_measure(o.design_size, t->font_size / 16, &metrics))
            return false;
    }
    table_begin_row_paint(ui, id, t, o, style);
    return true;
}
void cui_table_begin_cell(cui_context *ui, cui_id id, float width, float height,
                          cui_table_align a) {
    cui_interact(ui, id, CUI_ROLE_CELL, cui_string("Cell"), false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = height,
                            .padding = 4,
                            .clip = true,
                            .align_x = align(a),
                            .align_y = CUI_ALIGN_CENTER});
}
void cui_table_end(cui_context *ui) {
    cui_end_box(ui);
}
static void table_begin_section_paint(cui_context *ui, cui_id id, const cui_theme *t,
                                      cui_table_section section,
                                      const cui_table_part_style_v1 *style) {
    if (!ui || !t)
        return;
    cui_interact(ui, id, CUI_ROLE_ROWGROUP,
                 cui_string(section == CUI_TABLE_SECTION_HEADER   ? "Table header"
                            : section == CUI_TABLE_SECTION_FOOTER ? "Table footer"
                                                                  : "Table body"),
                 false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_box box = {.background = section == CUI_TABLE_SECTION_HEADER ? t->background : t->surface,
                   .border = t->border,
                   .border_width = section == CUI_TABLE_SECTION_FOOTER ? 1 : 0};
    table_apply_style(&box, style);
    cui_begin_box(ui, id, box);
}
void cui_table_begin_section(cui_context *ui, cui_id id, const cui_theme *t,
                             cui_table_section section) {
    table_begin_section_paint(ui, id, t, section, NULL);
}
bool cui_table_begin_section_styled_v1(cui_context *ui, cui_id id, const cui_theme *t,
                                       cui_table_section section,
                                       const cui_table_part_style_v1 *style) {
    if (!ui || !t || !id || section < CUI_TABLE_SECTION_HEADER ||
        section > CUI_TABLE_SECTION_FOOTER || !cui_table_part_style_valid_v1(style))
        return false;
    table_begin_section_paint(ui, id, t, section, style);
    return true;
}
void cui_table_begin_head_cell(cui_context *ui, cui_id id, float width, float height,
                               cui_table_align a, cui_str name) {
    cui_interact(ui, id, CUI_ROLE_COLUMNHEADER, name, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_set_semantic_details(ui, id, (cui_semantic_details){.readonly = true});
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = height,
                            .padding = 4,
                            .clip = true,
                            .align_x = align(a),
                            .align_y = CUI_ALIGN_CENTER});
}
bool cui_table_begin_cell_span(cui_context *ui, cui_id id, const float *widths, size_t count,
                               size_t start, size_t span, float height, cui_table_align a) {
    float width;
    if (!ui || !cui_table_span_width(widths, count, start, span, &width))
        return false;
    cui_table_begin_cell(ui, id, width, height, a);
    return true;
}
static void table_caption_paint(cui_context *ui, cui_id id, const cui_theme *t, cui_str text,
                                const cui_table_part_style_v1 *style) {
    if (!ui || !t)
        return;
    cui_interact(ui, id, CUI_ROLE_LABEL, text, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_control_label_type type =
        cui_control_label_typography(ui, defaults, t->font_size, 0, true);
    cui_box box = {.height = t->font_size + 12, .padding = 4};
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        box.height = fmaxf(box.height, cui_control_label_line_extent(ui, type) + 2 * box.padding);
        box.align_y = CUI_ALIGN_CENTER;
    }
    table_apply_style(&box, style);
    cui_begin_box(ui, id, box);
    cui_text_ex(ui, text, type.size, t->muted, type.line_height, type.style);
    cui_end_box(ui);
}
void cui_table_caption(cui_context *ui, cui_id id, const cui_theme *t, cui_str text) {
    table_caption_paint(ui, id, t, text, NULL);
}
bool cui_table_caption_styled_v1(cui_context *ui, cui_id id, const cui_theme *t, cui_str text,
                                 const cui_table_part_style_v1 *style) {
    if (!ui || !t || !id || !table_name_valid(text) || !cui_table_part_style_valid_v1(style))
        return false;
    table_caption_paint(ui, id, t, text, style);
    return true;
}
static void header_cell(cui_context *ui, cui_id id, const cui_theme *t, cui_table_model *m,
                        cui_table_state *s, cui_table_options o, size_t c, float header,
                        cui_id parent, unsigned row_index, cui_control_label_type type) {
    cui_table_column col;
    if (!cui_table_get_column(m, c, &col))
        return;
    cui_id cid = cui_table_header_id(id, col.key);
    float grip = col.resizable ? 8 : 0;
    float sort_size = fmaxf(1, fminf(header - 8, t->font_size));
    float width = col.width - 8 - grip, height = header - 8;
    cui_border_edges edges = {0};
    bool custom = cui_table_get_column_padding(m, c, &edges);
    if (custom) {
        float grip_lane = col.resizable ? grip + 2 : 0;
        float sort_lane = col.sortable ? sort_size + 4 : 0;
        edges =
            cui_table_fit_padding_internal(edges, fmaxf(0, col.width - grip_lane - sort_lane - 1),
                                           fmaxf(0, header - (col.sortable ? sort_size : 1)));
        width = col.width - grip_lane - edges.left - edges.right;
        height = header - edges.top - edges.bottom;
    }
    cui_begin_box(ui, cid,
                  (cui_box){.width = col.width,
                            .height = header,
                            .row = true,
                            .padding = 4,
                            .custom_padding = custom,
                            .padding_edges = edges,
                            .gap = 2,
                            .clip = true,
                            .background = t->background,
                            .border = t->focus,
                            .border_width = cui_focused(ui) == cid ? 2 : 0});
    cui_table_submit_header_internal(ui, id, m, s, o, c, parent, row_index,
                                     row_index && o.row_header);
    cui_begin_box(ui, style_id(cid, 1),
                  (cui_box){.width = fmaxf(1, width),
                            .height = fmaxf(1, height),
                            .row = true,
                            .gap = 4,
                            .align_x = align(col.align),
                            .align_y = CUI_ALIGN_CENTER});
    cui_begin_box(ui, style_id(cid, 2),
                  (cui_box){.width = -1,
                            .height = -1,
                            .clip = true,
                            .align_x = align(col.align),
                            .align_y = CUI_ALIGN_CENTER});
    if (o.render_header)
        o.render_header(ui, t, o.render_userdata, col.key);
    else
        cui_data_table_text_internal(ui, col.label, t->font_size,
                                     col.disabled || o.disabled ? t->muted : t->text, type);
    cui_end_box(ui);
    if (col.sortable) {
        bool sorted = s->sort_column == col.key && s->sort != CUI_TABLE_SORT_DEFAULT;
        cui_str icon = cui_string(!sorted                               ? "chevrons-up-down"
                                  : s->sort == CUI_TABLE_SORT_ASCENDING ? "arrow-up"
                                                                        : "arrow-down");
        cui_icon_named(ui, style_id(cid, 3), t, icon,
                       (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                          .custom_size = sort_size,
                                          .custom_color = true,
                                          .color = col.disabled || o.disabled ? t->muted
                                                   : sorted                   ? t->primary
                                                                              : t->muted});
    }
    cui_end_box(ui);
    if (col.resizable) {
        cui_begin_box(ui, cui_table_resize_id(id, col.key),
                      (cui_box){.width = 8,
                                .height = fmaxf(1, height),
                                .background = cui_focused(ui) == cui_table_resize_id(id, col.key)
                                                  ? t->focus
                                                  : t->border});
        cui_end_box(ui);
    }
    cui_end_box(ui);
}
static cui_str cached_cell_label(void *user, size_t row, cui_id column) {
    (void)row;
    (void)column;
    return *(const cui_str *)user;
}
static cui_color table_stripe_color(const cui_theme *t) {
    cui_color base = t->surface, stripe = t->background;
    if (base.r == stripe.r && base.g == stripe.g && base.b == stripe.b && base.a == stripe.a)
        return t->muted_background;
    return stripe;
}
static void body_cell(cui_context *ui, cui_id id, const cui_theme *t, cui_table_model *m,
                      cui_table_state *s, cui_table_options o, size_t r, size_t c, float row,
                      cui_color background, cui_table_label_fn label, cui_table_cell_fn render,
                      void *data, unsigned row_offset, cui_control_label_type type) {
    cui_table_row rr;
    cui_table_column col;
    if (!cui_table_get_row(m, r, &rr))
        return;
    if (!cui_table_get_column(m, c, &col))
        return;
    cui_id cid = cui_table_cell_id(id, rr.key, col.key);
    bool selected = (o.selection_mode == CUI_TABLE_SELECT_ROW || !col.nonselectable) &&
                    cui_table_is_selected(s, o, rr.key, col.key);
    cui_border_edges edges;
    bool custom = cui_table_body_padding_internal(m, c, col.width, row, &edges);
    cui_begin_box(ui, cid,
                  (cui_box){.width = col.width,
                            .height = row,
                            .padding = CUI_TABLE_BODY_CELL_PADDING,
                            .custom_padding = custom,
                            .padding_edges = edges,
                            .clip = true,
                            .align_x = align(col.align),
                            .align_y = CUI_ALIGN_CENTER,
                            .background = selected ? t->primary : background,
                            .border = cui_focused(ui) == cid ? t->focus : t->border,
                            .border_width = cui_focused(ui) == cid ? 2
                                            : o.bordered           ? 1
                                                                   : 0});
    cui_str name = label ? label(data, r, col.key) : rr.label;
    cui_table_submit_cell_internal(ui, id, m, s, o, r, c, cached_cell_label, &name, row_offset);
    if (render)
        render(ui, t, data, r, col.key);
    else
        cui_data_table_text_internal(ui, name, t->font_size,
                                     o.disabled || rr.disabled || col.disabled ? t->muted
                                     : selected                                ? t->on_primary
                                                                               : t->text,
                                     type);
    cui_end_box(ui);
}
static float component_trailing_width(cui_table_options o) {
    if (!o.render_trailing)
        return 0;
    return isfinite(o.trailing_width) && o.trailing_width > 0 ? fminf(o.trailing_width, 4096) : 12;
}
static float group_width(cui_table_model *m, size_t start, size_t span) {
    float width = 0;
    cui_table_column column;
    for (size_t c = start; c < start + span; c++) {
        if (!cui_table_get_column(m, c, &column))
            return 0;
        width += column.width;
    }
    return width;
}
static void group_cell(cui_context *ui, cui_id id, const cui_theme *t, cui_table_options o,
                       size_t level, size_t group, size_t column, cui_table_column_group spec,
                       float width, cui_id parent, unsigned row_index,
                       cui_control_label_type type) {
    cui_id gid = cui_table_group_header_id(id, level, group);
    cui_interact(ui, gid, CUI_ROLE_COLUMNHEADER, spec.label, o.disabled || o.loading, false, 0);
    cui_set_tab_stop(ui, gid, false);
    cui_set_semantic_details(
        ui, gid,
        (cui_semantic_details){.parent = parent,
                               .readonly = true,
                               .row_index = row_index,
                               .column_index = (unsigned)column + 1 + (row_index && o.row_header)});
    if (row_index && spec.span > 1)
        cui_set_semantic_column_span_v1(ui, gid, (unsigned)spec.span);
    cui_begin_box(
        ui, gid,
        (cui_box){.width = width,
                  .height = isfinite(o.header_height) && o.header_height > 0 ? o.header_height : 32,
                  .padding = 4,
                  .clip = true,
                  .align_x = CUI_ALIGN_CENTER,
                  .align_y = CUI_ALIGN_CENTER,
                  .background = t->background,
                  .border = t->border,
                  .border_width = 1});
    if (o.render_group_header)
        o.render_group_header(ui, t, o.render_userdata, level, group, spec.label, spec.span, width);
    else
        cui_data_table_text_internal(ui, spec.label, t->font_size, o.disabled ? t->muted : t->text,
                                     type);
    cui_end_box(ui);
}
static void trailing_cell(cui_context *ui, cui_id id, const cui_theme *t, cui_table_options o,
                          bool header, size_t row, cui_id row_key, float height) {
    float width = component_trailing_width(o);
    if (width <= 0)
        return;
    cui_id tid = cui_table_trailing_id(id, header, row_key);
    cui_begin_box(ui, tid,
                  (cui_box){.width = width,
                            .height = height,
                            .clip = true,
                            .background = header ? t->background : t->surface});
    o.render_trailing(ui, t, o.render_userdata, header, row);
    cui_end_box(ui);
}
static void table_structure(cui_context *ui, cui_id id, cui_role role, cui_id parent, cui_str label,
                            bool disabled, unsigned row_index) {
    cui_interact(ui, id, role, label, disabled, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_set_semantic_details(ui, id,
                             (cui_semantic_details){.parent = parent, .row_index = row_index});
}

static void group_header_row(cui_context *ui, cui_id id, const cui_theme *t, cui_table_model *m,
                             cui_table_state *s, cui_table_options o, size_t level, float width,
                             float header, float row_header, size_t fixed, float pin,
                             float available, cui_id header_group, cui_control_label_type type,
                             bool horizontal_reveal) {
    const cui_table_group_row *groups = o.group_headers + level;
    cui_id row_id = style_id(id, 20 + (unsigned)level);
    unsigned row_index = header_group ? (unsigned)level + 1 : 0;
    if (header_group)
        table_structure(ui, row_id, CUI_ROLE_ROW, header_group, (cui_str){0},
                        o.disabled || o.loading, row_index);
    cui_begin_box(ui, row_id,
                  (cui_box){.width = width,
                            .height = header,
                            .row = true,
                            .clip = true,
                            .background = t->background});
    if (row_header) {
        cui_begin_box(ui, 0, (cui_box){.width = row_header, .height = header});
        cui_end_box(ui);
    }
    for (unsigned pane = 0; pane < 2; pane++) {
        size_t pane_begin = pane ? fixed : 0, pane_end = pane ? cui_table_columns(m) : fixed;
        if (pane_begin == pane_end)
            continue;
        float pane_width = pane ? available : pin;
        cui_begin_box(ui, style_id(id, 40 + (unsigned)level * 2 + pane),
                      (cui_box){.width = pane_width,
                                .height = header,
                                .clip = true,
                                .offset_x = pane ? -s->scroll_x : 0});
        if (pane && horizontal_reveal)
            cui_core_mark_scroll_reveal_viewport(ui, id, false);
        cui_begin_box(ui, 0, (cui_box){.height = header, .row = true});
        size_t column = 0;
        for (size_t group = 0; group < groups->count; group++) {
            cui_table_column_group spec = groups->groups[group];
            if (column >= pane_begin && column + spec.span <= pane_end)
                group_cell(ui, id, t, o, level, group, column, spec,
                           group_width(m, column, spec.span), header_group ? row_id : id, row_index,
                           type);
            column += spec.span;
        }
        if (pane && pane_end == cui_table_columns(m))
            trailing_cell(ui, id, t, o, true, SIZE_MAX, (cui_id)level + 1, header);
        cui_end_box(ui);
        cui_end_box(ui);
    }
    cui_end_box(ui);
}
static void table_summary(cui_context *ui, cui_id id, const cui_theme *t, cui_table_options o,
                          const cui_data_table_parts_v1 *parts, float width, unsigned row_index,
                          unsigned column_count, cui_control_label_type type) {
    cui_id group = style_id(id, 75), row = style_id(id, 76), cell = style_id(id, 77);
    bool disabled = o.disabled || o.loading;
    float height = parts->footer_height;
    cui_begin_box(ui, group, (cui_box){.width = width, .height = height});
    table_structure(ui, group, CUI_ROLE_ROWGROUP, id, cui_string("Table footer"), disabled, 0);
    cui_begin_box(ui, row, (cui_box){.width = width, .height = height});
    table_structure(ui, row, CUI_ROLE_ROW, group, (cui_str){0}, disabled, row_index);
    cui_begin_box(ui, cell,
                  (cui_box){.width = width,
                            .height = height,
                            .padding = 4,
                            .align_y = CUI_ALIGN_CENTER,
                            .background = t->background,
                            .border = t->border,
                            .border_width = 1,
                            .clip = true});
    cui_interact(ui, cell, CUI_ROLE_GRIDCELL, parts->footer_label, disabled, false, 0);
    cui_set_tab_stop(ui, cell, false);
    cui_set_semantic_details(
        ui, cell,
        (cui_semantic_details){
            .parent = row, .readonly = true, .row_index = row_index, .column_index = 1});
    if (column_count > 1)
        cui_set_semantic_column_span_v1(ui, cell, column_count);
    if (parts->render_footer)
        parts->render_footer(ui, t, o.render_userdata);
    else
        cui_data_table_text_internal(ui, parts->footer_label, t->font_size,
                                     disabled ? t->muted : t->text, type);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_box(ui);
}

typedef struct {
    const cui_table_event_handler *handler;
    cui_table_event_result *events;
    const cui_table_set_event_handler *set_handler;
    cui_table_selection_workspace workspace;
    cui_table_set_event_result *set_events;
    const cui_table_event_handler_v2 *handler_v2;
    cui_table_event_result_v2 *events_v2;
    cui_data_table_fit_y fit;
} cui_data_table_reduction;

static cui_table_result cui_data_table_common(cui_context *ui, cui_id id, const cui_theme *t,
                                              cui_table_model *m, cui_table_state *s,
                                              cui_table_options o,
                                              const cui_data_table_parts_v1 *parts,
                                              cui_table_label_fn label, cui_table_cell_fn render,
                                              void *data, cui_data_table_reduction observers) {
    if (!ui || !t || !m || !s ||
        (parts && (!isfinite(parts->footer_height) || parts->footer_height < 0 ||
                   parts->footer_height > 4096 ||
                   (parts->footer_height > 0 &&
                    (!parts->footer_label.length || !table_name_valid(parts->footer_label))))))
        return (cui_table_result){.error = CUI_TABLE_INVALID};
    if (observers.handler_v2) {
        observers.events_v2->preflight =
            cui_table_events_preflight_v2_internal(ui, id, m, s, o, observers.handler_v2);
        if (observers.events_v2->preflight != CUI_TABLE_SET_PREFLIGHT_OK)
            return (cui_table_result){.error = CUI_TABLE_INVALID};
    }
    if (!o.scrollbar_style)
        o.scrollbar_style = &t->scrollbar;
    if (o.scrollbar_style->visibility == CUI_SCROLLBAR_HIDDEN)
        o.scrollbars = false;
    else if (o.scrollbar_style->visibility == CUI_SCROLLBAR_VISIBLE ||
             o.scrollbar_style->visibility == CUI_SCROLLBAR_AUTO_HIDE)
        o.scrollbars = true;
    const bool fitting = observers.fit.body != NULL;
    const bool reveal_enabled = !o.disabled && !o.loading;
    const cui_id body = cui_table_body_id(id);
    if (reveal_enabled) {
        cui_core_apply_scroll_reveal(ui, id, &s->scroll_x, &s->scroll_y);
        cui_core_apply_scroll_reveal(ui, body, &s->scroll_x, &s->scroll_y);
    }
    cui_table_result result;
    if (observers.handler_v2) {
        *observers.events_v2 = cui_table_reduce_events_v2(ui, id, m, s, o, *observers.handler_v2);
        result = observers.events_v2->events.control;
    } else if (observers.set_handler) {
        *observers.set_events = cui_table_reduce_set_events_internal(
            ui, id, m, s, o, observers.workspace, *observers.set_handler, fitting);
        result = observers.set_events->events.control;
    } else if (observers.handler) {
        *observers.events =
            cui_table_reduce_events_internal(ui, id, m, s, o, *observers.handler, fitting);
        result = observers.events->control;
    } else if (fitting)
        result =
            cui_table_reduce_events_internal(ui, id, m, s, o, (cui_table_event_handler){0}, true)
                .control;
    else
        result = cui_table_reduce(ui, id, m, s, o);
    if (result.error != CUI_TABLE_OK && result.error != CUI_TABLE_CAPACITY)
        return result;
    const cui_control_label_type type =
        cui_data_table_typography_internal(ui, cui_get_text_defaults_v2(ui), t->font_size);
    cui_table_options original = o;
    cui_scroll_geometry geometry = cui_table_scroll_layout_internal(m, o, fitting);
    if (o.scrollbars) {
        o.width = geometry.viewport.width;
        o.height = geometry.viewport.height;
        o.scrollbars = false;
    }
    float width = isfinite(o.width) && o.width > 0 ? o.width : 480,
          h = isfinite(o.height) && o.height > 0 ? o.height : 240;
    float row = isfinite(o.row_height) && o.row_height > 0 ? fminf(o.row_height, 4096) : 32,
          header = isfinite(o.header_height) && o.header_height > 0 ? o.header_height : 32;
    size_t fixed = cui_table_fixed_columns(m);
    float pin = cui_table_fixed_width(m), row_header = cui_table_row_header_width(o),
          available = fmaxf(1, width - pin - row_header);
    bool groups_valid = cui_table_group_headers_valid(m, o);
    cui_table_view cols = cui_table_column_viewport(m, s->scroll_x, width - row_header,
                                                    o.column_overscan),
                   rows = cui_table_viewport(
                       m, s->scroll_y, fitting ? observers.fit.height_limit : h, row, o.overscan);
    float span = cols.total - cols.before - cols.after;
    const bool horizontal_reveal =
        reveal_enabled && cols.total + component_trailing_width(o) > available;
    const bool vertical_reveal = reveal_enabled && (fitting || rows.total > h);
    cui_color stripe = table_stripe_color(t);
    float table_width = isfinite(original.width) && original.width > 0 ? original.width : 480;
    unsigned header_rows = parts ? 1 + (groups_valid ? (unsigned)o.group_header_count : 0) : 0;
    unsigned column_offset = parts && o.row_header;
    bool footer = parts && parts->footer_height > 0;
    cui_id header_group = parts ? style_id(id, 74) : 0;
    cui_id leaf_row = style_id(id, 1);
    cui_theme styled_header;
    const cui_theme *header_theme = t;
    if (parts && parts->custom_header_background) {
        styled_header = *t;
        styled_header.background = parts->header_background;
        header_theme = &styled_header;
    }
    const size_t table_start = fitting ? cui_core_scroll_window_cursor(ui) : 0;
    cui_begin_box(ui, id,
                  (cui_box){.width = table_width,
                            .height = fitting ? -1 : 0,
                            .clip = fitting,
                            .background = t->surface,
                            .border = t->border,
                            .border_width = 1,
                            .radius = t->radius});
    if (fitting)
        cui_begin_box(ui, 0, (cui_box){.width = table_width, .height = 1, .height_percent = true});
    cui_table_submit_root_internal(ui, id, m, s, o, header_rows + footer, column_offset);
    if (header_group) {
        cui_begin_box(ui, header_group, (cui_box){.width = width});
        table_structure(ui, header_group, CUI_ROLE_ROWGROUP, id, cui_string("Column headings"),
                        o.disabled || o.loading, 0);
    }
    if (groups_valid)
        for (size_t level = 0; level < o.group_header_count; level++)
            group_header_row(ui, id, header_theme, m, s, o, level, width, header, row_header, fixed,
                             pin, available, header_group, type, horizontal_reveal);
    if (header_group)
        table_structure(ui, leaf_row, CUI_ROLE_ROW, header_group, (cui_str){0},
                        o.disabled || o.loading, header_rows);
    cui_begin_box(ui, leaf_row,
                  (cui_box){.width = width,
                            .height = header,
                            .row = true,
                            .clip = true,
                            .background = header_theme->background});
    if (row_header) {
        cui_begin_box(ui, style_id(id, 5),
                      (cui_box){.width = row_header,
                                .height = header,
                                .background = header_theme->background});
        cui_end_box(ui);
    }
    if (fixed) {
        cui_begin_box(ui, style_id(id, 3),
                      (cui_box){.width = pin, .height = header, .row = true, .clip = true});
        for (size_t c = 0; c < fixed; c++)
            header_cell(ui, id, header_theme, m, s, o, c, header, header_group ? leaf_row : id,
                        header_rows, type);
        cui_end_box(ui);
    }
    cui_begin_box(ui, style_id(id, 4),
                  (cui_box){.width = available,
                            .height = header,
                            .clip = true,
                            .offset_x = cols.before - s->scroll_x});
    if (horizontal_reveal)
        cui_core_mark_scroll_reveal_viewport(ui, id, false);
    cui_begin_box(ui, style_id(id, 2), (cui_box){.width = span, .height = header, .row = true});
    for (size_t c = cols.begin; c < cols.end; c++)
        header_cell(ui, id, header_theme, m, s, o, c, header, header_group ? leaf_row : id,
                    header_rows, type);
    if (cols.end == cui_table_columns(m))
        trailing_cell(ui, id, header_theme, o, true, SIZE_MAX, 0, header);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_box(ui);
    if (header_group)
        cui_end_box(ui);
    const cui_id body_shell = style_id(id, 6), body_content = style_id(id, 7);
    if (original.scrollbars || fitting)
        cui_begin_box(ui, body_shell,
                      (cui_box){.width = table_width, .height = fitting ? -1 : h, .row = true});
    cui_begin_box(ui, body,
                  (cui_box){.width = width,
                            .height = fitting ? 1 : h,
                            .height_percent = fitting,
                            .clip = true,
                            .offset_y = fitting || o.loading ? 0 : rows.before - rows.scroll,
                            .background = t->surface});
    if (vertical_reveal)
        cui_core_mark_scroll_reveal_viewport(ui, body, true);
    cui_table_submit_body_root(ui, id, m, s, o);
    if (fitting)
        cui_begin_box(ui, body_content,
                      (cui_box){.width = width,
                                .height = o.loading || !cui_table_rows(m) ? 1 : 0,
                                .height_percent = o.loading || !cui_table_rows(m)});
    if (o.loading || !cui_table_rows(m)) {
        cui_id placeholder = cui_table_body_id(id) ^ UINT64_C(0x790416281c39bdd1);
        cui_begin_box(ui, placeholder,
                      (cui_box){.width = width,
                                .height = fitting ? 1 : h,
                                .height_percent = fitting,
                                .align_x = CUI_ALIGN_CENTER,
                                .align_y = CUI_ALIGN_CENTER});
        cui_interact(ui, placeholder, CUI_ROLE_STATUS,
                     cui_string(o.loading ? "Loading rows" : "No rows"), false, false, 0);
        cui_set_tab_stop(ui, placeholder, false);
        cui_set_semantic_details(
            ui, placeholder,
            (cui_semantic_details){.parent = cui_table_body_id(id), .busy = o.loading});
        cui_table_placeholder_fn placeholder_render = o.loading ? o.render_loading : o.render_empty;
        if (placeholder_render)
            placeholder_render(ui, t, o.render_userdata);
        else
            cui_data_table_text_internal(ui, cui_string(o.loading ? "Loading rows" : "No rows"),
                                         t->font_size, t->muted, type);
        cui_end_box(ui);
    }
    size_t loaded = 0;
    if (fitting && !o.loading)
        for (size_t r = cui_table_next_loaded_row_internal(m, rows.begin, rows.end); r < rows.end;
             r = cui_table_next_loaded_row_internal(m, r + 1, rows.end))
            ++loaded;
    cui_scroll_y_window_row *window = cui_core_scroll_window_reserve(ui, loaded);
    if (loaded && !window) {
        cui_end_box(ui); /* fitted content */
        cui_end_box(ui); /* body */
        cui_end_box(ui); /* body shell */
        cui_end_box(ui); /* percentage wrapper */
        cui_end_box(ui); /* table */
        return (cui_table_result){.error = CUI_TABLE_CAPACITY};
    }
    size_t mounted = 0;
    for (size_t r = rows.begin; r < rows.end && !o.loading;) {
        cui_table_row rr;
        if (!cui_table_get_row(m, r, &rr)) {
            size_t next = cui_table_next_loaded_row_internal(m, r, rows.end);
            cui_begin_box(ui, 0,
                          (cui_box){.width = width,
                                    .height = (float)(next - r) * row,
                                    .background = t->muted_background});
            cui_end_box(ui);
            r = next;
            continue;
        }
        const size_t first_box = fitting ? cui_core_scroll_window_cursor(ui) : 0;
        cui_id rid = cui_table_row_id(id, rr.key);
        cui_color background = o.striped && (r & 1) ? stripe : t->surface;
        cui_begin_box(ui, rid, (cui_box){.width = width, .height = row, .row = true});
        cui_table_submit_row_internal(ui, id, m, s, o, r, header_rows);
        if (o.render_row) {
            cui_begin_box(ui, style_id(rid, 8), (cui_box){.width = 0, .height = row});
            o.render_row(ui, t, o.render_userdata, r);
            cui_end_box(ui);
        }
        if (row_header) {
            cui_id row_id = cui_table_row_header_id(id, rr.key);
            cui_begin_box(ui, row_id,
                          (cui_box){.width = row_header,
                                    .height = row,
                                    .padding = 4,
                                    .clip = true,
                                    .align_y = type.size > 0 ? CUI_ALIGN_CENTER : CUI_ALIGN_START,
                                    .background = t->background,
                                    .border = t->focus,
                                    .border_width = cui_focused(ui) == row_id ? 2 : 0});
            char number[32];
            snprintf(number, sizeof(number), "%zu", r + 1);
            if (o.render_row_header)
                o.render_row_header(ui, t, o.render_userdata, r);
            else
                cui_data_table_text_internal(ui, cui_string(number), t->font_size,
                                             o.disabled || rr.disabled ? t->muted : t->text, type);
            cui_end_box(ui);
        }
        if (fixed) {
            cui_begin_box(ui, style_id(rid, 3),
                          (cui_box){.width = pin, .height = row, .row = true, .clip = true});
            for (size_t c = 0; c < fixed; c++)
                body_cell(ui, id, t, m, s, o, r, c, row, background, label, render, data,
                          header_rows, type);
            cui_end_box(ui);
        }
        cui_begin_box(ui, style_id(rid, 4),
                      (cui_box){.width = available,
                                .height = row,
                                .clip = true,
                                .offset_x = cols.before - s->scroll_x});
        if (horizontal_reveal)
            cui_core_mark_scroll_reveal_viewport(ui, id, false);
        cui_begin_box(ui, style_id(rid, 2), (cui_box){.width = span, .height = row, .row = true});
        for (size_t c = cols.begin; c < cols.end; c++)
            body_cell(ui, id, t, m, s, o, r, c, row, background, label, render, data, header_rows,
                      type);
        if (cols.end == cui_table_columns(m))
            trailing_cell(ui, id, t, o, false, r, rr.key, row);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        if (fitting) {
            const size_t over = o.overscan, count = cui_table_rows(m);
            const size_t first = r > over ? r - over : 0;
            const size_t past = over > count - r - 1 ? count : r + 1 + over;
            window[mounted++] =
                (cui_scroll_y_window_row){.begin = (double)first * row,
                                          .end = (double)past * row,
                                          .first_box = first_box,
                                          .past_box = cui_core_scroll_window_cursor(ui)};
        }
        ++r;
    }
    if (fitting)
        cui_end_box(ui);
    cui_end_box(ui);
    cui_scroll_y_projection projection = {0};
    float horizontal_gutter = 0;
    if (original.scrollbars) {
        cui_scroll_options bars = {
            .width = table_width,
            .height = isfinite(original.height) && original.height > 0 ? original.height : 240,
            .bar_thickness = original.bar_thickness,
            .scrollbar_style = original.scrollbar_style,
            .disabled = o.disabled || o.loading};
        if (fitting && table_width > width) {
            projection.bar = cui_scrollbar_id(id, true);
            projection.thumb = projection.bar ^ UINT64_C(0xfa4a79484ce8ec8d);
            projection.thickness = table_width - width;
            const cui_scrollbar_style *style = bars.scrollbar_style;
            projection.min_thumb =
                isfinite(style->min_thumb) && style->min_thumb > 0 ? style->min_thumb : 12;
            const float opacity = cui_scrollbar_opacity(ui, id, projection.bar, style, s->scroll_y,
                                                        s->scrollbar.dragging_y);
            projection.show_bar = opacity > 0;
            projection.bar_requires_range = true;
            projection.inactive_thumb = style->custom_thumb_color ? style->thumb_color : t->border;
            projection.active_thumb = cui_scroll_private_projected_overlay(ui, id, projection.thumb,
                                                                           t, bars, true, opacity);
        } else if (!fitting && geometry.maximum_y > 0)
            cui_scrollbar(ui, id, t, &s->scrollbar, geometry, bars, true);
        cui_end_box(ui);
        if (geometry.maximum_x > 0) {
            if (fitting && fixed < cui_table_columns(m)) {
                horizontal_gutter = cui_table_scrollbar_thickness_internal(original, true);
                bars.height = h + horizontal_gutter;
            }
            cui_scrollbar(ui, id, t, &s->scrollbar, geometry, bars, false);
        }
    } else if (fitting)
        cui_end_box(ui);
    if (footer)
        table_summary(ui, id, t, o, parts, table_width,
                      (unsigned)cui_table_rows(m) + header_rows + 1,
                      (unsigned)cui_table_columns(m) + column_offset, type);
    if (fitting)
        cui_end_box(ui);
    cui_end_box(ui);
    if (fitting) {
        projection.owner = body_shell;
        projection.allocation = id;
        projection.reserved_height = header * (1 + (groups_valid ? o.group_header_count : 0)) +
                                     (footer ? parts->footer_height : 0) + horizontal_gutter;
        projection.semantic_owner = projection.viewport = body;
        projection.content = body_content;
        projection.offset = &s->scroll_y;
        projection.requested_offset = s->scroll_y;
        projection.disabled = o.disabled || o.loading;
        projection.in_flow = true;
        projection.content_height = rows.total;
        projection.content_origin = o.loading ? s->scroll_y : rows.before;
        projection.last_viewport = observers.fit.body;
        projection.rows = window;
        projection.row_count = mounted;
        projection.omit_first_box = table_start;
        projection.omit_past_box = cui_core_scroll_window_cursor(ui);
        if (!projection.bar)
            projection.thickness = projection.min_thumb = 1;
        if (!cui_core_project_scroll_y(ui, projection))
            return (cui_table_result){.error = CUI_TABLE_CAPACITY};
    }
    return result;
}

cui_table_result cui_data_table_render_internal(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_table_model *model,
    cui_table_state *state, cui_table_options options, const cui_data_table_parts_v1 *parts,
    cui_table_label_fn label, cui_table_cell_fn render, void *user,
    const cui_table_event_handler *handler, const cui_table_set_event_handler *set_handler,
    cui_table_selection_workspace workspace, cui_data_table_fit_y fit) {
    cui_table_event_result events;
    cui_table_set_event_result set_events;
    return cui_data_table_common(ui, id, theme, model, state, options, parts, label, render, user,
                                 (cui_data_table_reduction){.handler = handler,
                                                            .events = &events,
                                                            .set_handler = set_handler,
                                                            .set_events = &set_events,
                                                            .workspace = workspace,
                                                            .fit = fit});
}

cui_table_result cui_data_table(cui_context *ui, cui_id id, const cui_theme *theme,
                                cui_table_model *model, cui_table_state *state,
                                cui_table_options options, cui_table_label_fn label,
                                cui_table_cell_fn render, void *user) {
    return cui_data_table_with_parts_v1(ui, id, theme, model, state, options, NULL, label, render,
                                        user);
}

cui_table_result cui_data_table_with_parts_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_table_model *model, cui_table_state *state,
                                              cui_table_options options,
                                              const cui_data_table_parts_v1 *parts,
                                              cui_table_label_fn label, cui_table_cell_fn render,
                                              void *user) {
    return cui_data_table_common(ui, id, theme, model, state, options, parts, label, render, user,
                                 (cui_data_table_reduction){0});
}

cui_table_event_result cui_data_table_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                             cui_table_model *model, cui_table_state *state,
                                             cui_table_options options, cui_table_label_fn label,
                                             cui_table_cell_fn render, void *user,
                                             cui_table_event_handler handler) {
    return cui_data_table_events_with_parts_v1(ui, id, theme, model, state, options, NULL, label,
                                               render, user, handler);
}

cui_table_event_result
cui_data_table_events_with_parts_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_table_model *model, cui_table_state *state,
                                    cui_table_options options, const cui_data_table_parts_v1 *parts,
                                    cui_table_label_fn label, cui_table_cell_fn render, void *user,
                                    cui_table_event_handler handler) {
    cui_table_event_result result = {0};
    result.control =
        cui_data_table_common(ui, id, theme, model, state, options, parts, label, render, user,
                              (cui_data_table_reduction){.handler = &handler, .events = &result});
    return result;
}

cui_table_set_event_result
cui_data_table_set_events(cui_context *ui, cui_id id, const cui_theme *theme,
                          cui_table_model *model, cui_table_state *state, cui_table_options options,
                          cui_table_label_fn label, cui_table_cell_fn render, void *user,
                          cui_table_selection_workspace workspace,
                          cui_table_set_event_handler handler) {
    return cui_data_table_set_events_with_parts_v1(ui, id, theme, model, state, options, NULL,
                                                   label, render, user, workspace, handler);
}

cui_table_set_event_result cui_data_table_set_events_with_parts_v1(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_table_model *model,
    cui_table_state *state, cui_table_options options, const cui_data_table_parts_v1 *parts,
    cui_table_label_fn label, cui_table_cell_fn render, void *user,
    cui_table_selection_workspace workspace, cui_table_set_event_handler handler) {
    cui_table_set_event_result result = {0};
    result.preflight = CUI_TABLE_SET_PREFLIGHT_INVALID;
    result.events.control = cui_data_table_common(
        ui, id, theme, model, state, options, parts, label, render, user,
        (cui_data_table_reduction){
            .set_handler = &handler, .workspace = workspace, .set_events = &result});
    return result;
}

cui_table_event_result_v2
cui_data_table_events_v2(cui_context *ui, cui_id id, const cui_theme *theme, cui_table_model *model,
                         cui_table_state *state, cui_table_options options,
                         const cui_data_table_parts_v1 *parts, cui_table_label_fn label,
                         cui_table_cell_fn render, void *user, cui_table_event_handler_v2 handler) {
    cui_table_event_result_v2 result = {.preflight = CUI_TABLE_SET_PREFLIGHT_INVALID};
    result.events.control = cui_data_table_common(
        ui, id, theme, model, state, options, parts, label, render, user,
        (cui_data_table_reduction){.handler_v2 = &handler, .events_v2 = &result});
    return result;
}
