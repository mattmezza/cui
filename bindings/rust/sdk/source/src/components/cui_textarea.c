/* SPDX-License-Identifier: MIT */
#include "cui/cui_textarea.h"
#include "../base/cui_scroll_internal.h"
#include "../base/cui_textarea_geometry.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_edit_caret_internal.h"
#include "../core/cui_prepaint_bounds_internal.h"
#include "../core/cui_text_input_internal.h"
#include "cui/cui_base.h"
#include "cui/cui_multiline_events.h"
#include "cui/cui_scroll.h"
#include "cui_scroll_private.h"
#include "cui_text_defaults_internal.h"
#include "cui_textarea_layout_internal.h"
#include <math.h>
#include <string.h>
static cui_id cui_textarea_child(cui_id id, size_t row, unsigned part) {
    return cui_multiline_part_id(id, UINT64_C(0x7cf5d0e25db29861), row, part);
}
static size_t cui_textarea_visible_rows(cui_textarea_options options, size_t count) {
    if (!options.auto_grow)
        return options.rows ? options.rows : 1;
    size_t minimum = options.min_rows ? options.min_rows : 1;
    size_t maximum = options.max_rows ? options.max_rows : 10;
    if (maximum < minimum)
        maximum = minimum;
    return count < minimum ? minimum : count > maximum ? maximum : count;
}
static bool cui_textarea_styled_metrics(cui_context *ui, const cui_theme *theme,
                                        cui_text_defaults_v2 defaults,
                                        cui_textarea_options *options, cui_textarea_metrics *out) {
    if (!cui_textarea_measure(*options, theme->font_size, out))
        return false;
    if (options->design_size != CUI_DESIGN_INHERIT) {
        cui_design_metrics design;
        if (!cui_design_measure(options->design_size, theme->font_size / 16, &design))
            return false;
        *out = (cui_textarea_metrics){design.font_size, design.line_height, design.padding_x,
                                      design.padding_y};
    } else if (options->size == CUI_TEXTAREA_MEDIUM && defaults.font_size > 0) {
        out->line_height *= defaults.font_size / out->font_size;
        out->font_size = defaults.font_size;
    }
    options->text_style = cui_text_style_with_defaults(options->text_style, defaults.style);
    out->line_height = cui_text_default_line_height(ui, defaults, out->font_size,
                                                    options->text_style, out->line_height);
    return true;
}

bool cui_textarea_intrinsic_height(cui_context *ui, const cui_theme *theme, const cui_edit *edit,
                                   const cui_textarea_state *state, cui_textarea_options options,
                                   cui_text_defaults_v2 defaults, float parent_width,
                                   float *height) {
    cui_textarea_metrics metrics;
    if (!cui_textarea_styled_metrics(ui, theme, defaults, &options, &metrics))
        return false;
    const float border = !options.no_appearance && !options.no_border ? 1 : 0;
    size_t rows = 0;
    if (options.auto_grow) {
        const cui_edit_composition *composition = state->composition;
        const bool composing = composition && composition->active;
        if ((composing && !state->composition_owned) || state->fold_count)
            return false;
        const cui_edit_content content =
            composing ? (cui_edit_content){.text = cui_edit_composition_view(edit, composition)}
                      : cui_edit_get_content(edit);
        const float outer_width = options.width < 0   ? parent_width
                                  : options.width > 0 ? options.width
                                                      : 280;
        const float width = fmaxf(1, outer_width - 2 * (metrics.padding_x + border));
        const size_t limit = cui_textarea_visible_rows(options, SIZE_MAX);
        if (!cui_textarea_count_rows(ui, content, metrics, width, !options.no_wrap,
                                     options.text_style, limit, &rows))
            return false;
    }
    *height = cui_textarea_visible_rows(options, rows) * metrics.line_height +
              2 * (metrics.padding_y + border);
    return isfinite(*height) && *height <= 1000000;
}
static float cui_textarea_prefix(cui_context *ui, cui_str text, cui_textarea_line line,
                                 size_t offset, float font, cui_text_style style) {
    return cui_textarea_visual_x(ui, text, line, offset, font, style, CUI_TEXT_DOWNSTREAM);
}
typedef struct {
    cui_id thumb;
    float opacity;
    bool start_idle;
} cui_textarea_reflow_bar;

typedef struct {
    cui_context *ui;
    cui_id id;
    cui_textarea_state *state;
    cui_str text;
    const cui_edit_token_span *tokens;
    const cui_textarea_fold *folds;
    size_t token_count, fold_count;
    size_t first, last, preedit_start, preedit_end, min_rows, max_rows;
    size_t byte_offset, first_row, last_row;
    cui_color foreground, muted, selection, caret;
    float px, py, fixed_height, unwrapped_caret_x;
    cui_size previous_viewport;
    cui_textarea_reflow_bar bars[2];
    float scrollbar_thickness, scrollbar_min_thumb;
    bool disabled, placeholder, focused, reveal, keep_caret;
} cui_textarea_reflow;

static void cui_textarea_reflow_viewport(const cui_textarea_reflow *flow, cui_rect bounds) {
    const bool resized =
        bounds.w != flow->previous_viewport.width || bounds.h != flow->previous_viewport.height;
    cui_textarea_project_viewport(flow->state, bounds,
                                  flow->reveal || (resized && flow->keep_caret),
                                  flow->unwrapped_caret_x);
}

static bool cui_textarea_reflow_bars(const cui_textarea_reflow *flow, float width, float height) {
    const cui_textarea_state *state = flow->state;
    const float bar = fminf(flow->scrollbar_thickness, fminf(width, height) * .5f);
    const float maximum[] = {state->maximum_x, state->maximum_y};
    const float offset[] = {state->scroll_x, state->scroll_y};
    const bool show_horizontal = flow->bars[0].opacity > 0 && bar > 0 && maximum[0] > 0;
    const bool show_vertical = flow->bars[1].opacity > 0 && bar > 0 && maximum[1] > 0;
    const cui_rect tracks[] = {
        {0, height - bar, show_horizontal ? width - (show_vertical ? bar : 0) : 0, bar},
        {width - bar, 0, bar, show_vertical ? height - (show_horizontal ? bar : 0) : 0},
    };
    for (unsigned axis = 0; axis < 2; ++axis) {
        if (!flow->bars[axis].thumb)
            continue;
        const bool vertical = axis != 0;
        const float extent = vertical ? height : width;
        const cui_rect track = tracks[axis];
        const cui_rect thumb =
            cui_scrollbar_thumb_ex((cui_rect){0, 0, track.w, track.h}, offset[axis], extent,
                                   extent + maximum[axis], vertical, flow->scrollbar_min_thumb);
        if (!cui_core_project_scrollbar(flow->ui, cui_scrollbar_id(flow->id, vertical),
                                        flow->bars[axis].thumb, track, thumb, offset[axis],
                                        maximum[axis], flow->disabled, vertical))
            return false;
    }
    return true;
}

static float cui_textarea_measure_reflow(cui_context *ui, float width, const void *payload) {
    cui_textarea_reflow *flow = *(cui_textarea_reflow *const *)payload;
    cui_textarea_state *state = flow->state;
    const float inner_w = fmaxf(0, width - 2 * flow->px);
    const cui_edit_content display = {.text = flow->placeholder ? (cui_str){0} : flow->text,
                                      .tokens = flow->tokens,
                                      .token_count = flow->token_count};
    if (cui_textarea_project_width(ui, state, display, flow->folds, flow->fold_count,
                                   fmaxf(1, inner_w)) != CUI_TEXTAREA_OK)
        return NAN;
    size_t rows = state->count < flow->min_rows ? flow->min_rows : state->count;
    if (rows > flow->max_rows)
        rows = flow->max_rows;
    float height =
        flow->fixed_height > 0 ? flow->fixed_height : rows * state->line_height + 2 * flow->py;
    if (flow->bars[0].thumb || flow->bars[1].thumb) {
        const float inner_h = fmaxf(0, height - 2 * flow->py);
        cui_textarea_reflow_viewport(
            flow, (cui_rect){state->viewport.x, state->viewport.y, inner_w, inner_h});
        if (!cui_textarea_reflow_bars(flow, inner_w, inner_h))
            return NAN;
    }
    return height;
}

static bool cui_textarea_reflow_rect(cui_prepaint_writer *writer, cui_rect bounds,
                                     cui_color color) {
    return bounds.w <= 0 || bounds.h <= 0 ||
           cui_prepaint_emit(
               writer, &(cui_draw_command){.type = CUI_DRAW_RECT, .bounds = bounds, .color = color},
               false);
}

static size_t cui_textarea_reflow_row(const cui_textarea_state *state, double y) {
    const double row = fmax(0, floor(y / state->line_height));
    return row >= (double)state->count ? state->count : (size_t)row;
}

static size_t cui_textarea_reflow_offset(size_t offset, size_t base) {
    return offset < base ? 0 : offset - base;
}

/* Without wrapping, width cannot change vertical coverage. Copy just those
 * rows and their complete shaping paragraphs before the edit may change. */
static cui_str cui_textarea_reflow_unwrapped(cui_textarea_reflow *flow, cui_str display) {
    cui_textarea_state *state = flow->state;
    if (flow->focused)
        flow->unwrapped_caret_x = cui_textarea_caret_x(flow->ui, display, state);
    if (flow->keep_caret) {
        const float x = flow->unwrapped_caret_x - state->scroll_x;
        flow->keep_caret = x + 1 > 0 && x < state->viewport.w;
    }
    cui_textarea_project_viewport(state, state->viewport, flow->reveal, flow->unwrapped_caret_x);
    const float scroll_x = state->scroll_x, scroll_y = state->scroll_y;
    if (flow->keep_caret)
        cui_textarea_project_viewport(state, state->viewport, true, flow->unwrapped_caret_x);
    size_t first = cui_textarea_reflow_row(state, fminf(scroll_y, state->scroll_y));
    if (first)
        --first;
    const size_t last = cui_textarea_reflow_row(state, (double)fmaxf(scroll_y, state->scroll_y) +
                                                           state->viewport.h);
    state->scroll_x = scroll_x;
    state->scroll_y = scroll_y;
    const cui_textarea_line end = state->lines[last < state->count ? last : state->count - 1];
    const size_t offset = state->lines[first].paragraph_start;
    const size_t limit = end.next > end.paragraph_end ? end.next : end.paragraph_end;
    flow->first_row = first;
    flow->last_row = last;
    flow->byte_offset = offset;
    flow->first = cui_textarea_reflow_offset(flow->first, offset);
    flow->last = cui_textarea_reflow_offset(flow->last, offset);
    flow->preedit_start = cui_textarea_reflow_offset(flow->preedit_start, offset);
    flow->preedit_end = cui_textarea_reflow_offset(flow->preedit_end, offset);
    return (cui_str){display.data ? display.data + offset : "", limit - offset};
}

static bool cui_textarea_reflow_range(cui_prepaint_writer *writer, const cui_textarea_reflow *flow,
                                      cui_textarea_line line, size_t first, size_t last,
                                      cui_rect band, cui_color color, bool selected) {
    const float font = flow->state->font_size;
    const cui_text_style style = flow->state->text_style;
    if (first >= last || first >= line.next || last <= line.start)
        return true;
    cui_text_selection_rect rects[CUI_TEXTAREA_SELECTION_RECTS];
    size_t count = 0;
    if (cui_textarea_visual_selection(flow->ui, flow->text, line, first, last, font, style, rects,
                                      &count)) {
        for (size_t i = 0; i < count; ++i) {
            cui_rect rect = {band.x + rects[i].bounds.x, band.y, rects[i].bounds.w, band.h};
            if (!cui_textarea_reflow_rect(writer, rect, color))
                return false;
        }
        return true;
    }
    float left = cui_textarea_prefix(flow->ui, flow->text, line, first, font, style);
    float right = cui_textarea_prefix(flow->ui, flow->text, line, last, font, style);
    if (selected && line.hard_break && last > line.end)
        right += cui_prepaint_measure(writer, cui_string(" "), font, style).width;
    return cui_textarea_reflow_rect(writer, (cui_rect){band.x + left, band.y, right - left, band.h},
                                    color);
}

static bool cui_textarea_paint_reflow(const cui_prepaint_info *info, const void *payload,
                                      cui_prepaint_writer *writer) {
    const cui_textarea_reflow *flow = *(cui_textarea_reflow *const *)payload;
    cui_textarea_state *state = flow->state;
    const float line_height = state->line_height;
    cui_textarea_reflow_viewport(flow, info->bounds);
    if (state->layout_wrap && flow->focused && info->bounds.w > 0)
        cui_textarea_publish_lines(flow->ui, flow->id,
                                   flow->placeholder ? (cui_str){0} : flow->text, state);
    if (info->bounds.w > 0 && info->bounds.h > 0 &&
        ((flow->bars[0].start_idle && state->maximum_x > 0) ||
         (flow->bars[1].start_idle && state->maximum_y > 0)))
        cui_prepaint_request_frame(writer);
    cui_core_prepaint_text_scroll(writer, flow->id, (cui_size){state->scroll_x, state->scroll_y},
                                  (cui_size){state->maximum_x, state->maximum_y});
    const float x = info->bounds.x - state->scroll_x;
    const double y = (double)info->bounds.y - state->scroll_y;
    cui_rect caret = {0};
    bool draw_caret = false;
    if (flow->focused && info->bounds.w > 0 && info->bounds.h > 0) {
        float offset = flow->unwrapped_caret_x;
        if (state->layout_wrap) {
            offset = cui_textarea_caret_x(flow->ui, flow->placeholder ? (cui_str){0} : flow->text,
                                          state);
            offset = fminf(offset, fmaxf(0, info->bounds.w - 1));
        }
        caret = (cui_rect){x + offset, y + (double)state->caret_line * line_height, 1, line_height};
        draw_caret = cui_core_prepaint_edit_caret(writer, flow->id, caret);
    }
    if (info->visible_bounds.w <= 0 || info->visible_bounds.h <= 0)
        return true;
    const size_t start = cui_textarea_reflow_row(state, info->visible_bounds.y - y);
    const double bottom = (double)info->visible_bounds.y + info->visible_bounds.h;
    for (size_t row = start; row < state->count && y + (double)row * line_height < bottom; ++row) {
        cui_rect band = {x, y + (double)row * line_height, info->bounds.w, line_height};
        cui_textarea_line line = state->lines[row];
        if (!state->layout_wrap && !flow->placeholder) {
            if (row < flow->first_row || row > flow->last_row)
                return false;
            line.start -= flow->byte_offset;
            line.end -= flow->byte_offset;
            line.next -= flow->byte_offset;
            line.paragraph_start -= flow->byte_offset;
            line.paragraph_end -= flow->byte_offset;
        }
        if (!cui_textarea_reflow_range(writer, flow, line, flow->first, flow->last, band,
                                       flow->selection, true))
            return false;
        if (flow->placeholder || line.end > line.start) {
            cui_str visible = flow->placeholder
                                  ? flow->text
                                  : (cui_str){flow->text.data + line.start, line.end - line.start};
            cui_text_line_source source = flow->placeholder
                                              ? (cui_text_line_source){0}
                                              : cui_textarea_line_source(flow->text, line);
            if (source.paragraph.length && !cui_text_line_source_valid(source))
                source = (cui_text_line_source){0};
            cui_size natural =
                cui_prepaint_measure(writer, visible, state->font_size, state->text_style);
            cui_draw_command command = {
                .type = CUI_DRAW_TEXT,
                .bounds = {x, band.y + (line_height - natural.height) * .5f, natural.width,
                           line_height},
                .color = flow->placeholder ? flow->muted : flow->foreground,
                .font_size = state->font_size,
                .text_style = state->text_style,
                .text = visible,
                .text_source = source,
            };
            if (!cui_core_prepaint_frame_text(writer, &command))
                return false;
            if (flow->focused && !state->layout_composing && !state->layout_fold_count &&
                !state->layout_token_count && source.paragraph.data)
                cui_core_track_text_input_row(
                    flow->ui, flow->id,
                    (cui_core_text_input_row){.source = source,
                                              .start = line.start + flow->byte_offset,
                                              .next = line.next + flow->byte_offset,
                                              .band = band,
                                              .font_size = state->font_size,
                                              .style = state->text_style});
        }
        cui_rect underline = {x, band.y + line_height - 1, band.w, 1};
        if (!cui_textarea_reflow_range(writer, flow, line, flow->preedit_start, flow->preedit_end,
                                       underline, flow->caret, false) ||
            (draw_caret && row == state->caret_line &&
             !cui_textarea_reflow_rect(writer, caret, flow->caret)))
            return false;
    }
    return true;
}

static cui_textarea_result cui_textarea_common(cui_context *ui, cui_id id, const cui_theme *theme,
                                               cui_str name, cui_edit *edit,
                                               cui_textarea_state *state,
                                               cui_textarea_options options,
                                               cui_component_text_handler handler,
                                               cui_multiline_event_result *events, bool reflow) {
    cui_textarea_result result = {.error = CUI_TEXTAREA_INVALID};
    cui_textarea_metrics metrics;
    if (!ui || !id || !theme || !edit || !state ||
        (cui_edit_get_content(edit).token_count &&
         !cui_edit_content_valid(cui_edit_get_content(edit))) ||
        !isfinite(options.width) || !isfinite(options.height) || options.height < 0 ||
        options.height > 1000000 || options.rows > 65536 || options.min_rows > 65536 ||
        options.max_rows > 65536 || (options.placeholder.length && !options.placeholder.data))
        return result;
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (!cui_textarea_styled_metrics(ui, theme, defaults, &options, &metrics))
        return result;
    float border = !options.no_appearance && !options.no_border ? 1 : 0;
    float px = metrics.padding_x + border, py = metrics.padding_y + border;
    const cui_size previous_viewport = {state->viewport.w, state->viewport.h};
    const float previous_maximum[] = {state->maximum_x, state->maximum_y};
    const float default_width = 280;
    float outer_width = options.width != 0 ? options.width : default_width;
    float available_width =
        outer_width < 0 ? cui_core_definite_column_inner_width(ui) : outer_width;
    float width = (available_width > 0 ? available_width : default_width) - 2 * px;
    if (available_width == 0 && state->viewport.w > 0)
        width = state->viewport.w;
    width = fmaxf(1, width);
    float height =
        options.height > 0
            ? options.height
            : cui_textarea_visible_rows(options, state->count) * metrics.line_height + 2 * py;
    if (!isfinite(height) || height > 1000000)
        return result;
    state->composition =
        cui_base_composition(ui, id, state->composition, &state->composition_owned);
    if (state->composition && state->composition_owned)
        state->composition->grow_view = true;
    cui_textarea_view_intent intent = CUI_TEXTAREA_KEEP_VISIBLE_CARET;
    const bool defer_rows =
        reflow && outer_width < 0 && available_width == 0 && cui_frame_paint_enabled(ui);
    cui_multiline_event_result input = cui_base_textarea_events_in_viewport(
        ui, id, name, edit, state, options, metrics, handler,
        (cui_size){width, fmaxf(0, height - 2 * py)}, reflow ? &intent : NULL, defer_rows);
    if (events)
        *events = input;
    result = input.control;
    if (result.error != CUI_TEXTAREA_OK)
        return result;
    height = options.height > 0
                 ? options.height
                 : cui_textarea_visible_rows(options, state->count) * metrics.line_height + 2 * py;
    if (!isfinite(height) || height > 1000000)
        return (cui_textarea_result){.error = CUI_TEXTAREA_INVALID};
    state->viewport.h = fmaxf(0, height - 2 * py);
    result.error = cui_textarea_layout_ex(ui, edit, state, metrics, width, !options.no_wrap,
                                          options.text_style);
    if (result.error != CUI_TEXTAREA_OK)
        return result;
    cui_scroll_options bars =
        cui_scroll_resolve(theme, (cui_scroll_options){.horizontal = options.no_wrap,
                                                       .vertical = true,
                                                       .disabled = options.disabled,
                                                       .wheel_step = metrics.line_height,
                                                       .scrollbar_style = options.scrollbar_style});
    cui_rect bar_viewport = {0, 0, width, state->viewport.h};
    cui_size bar_content = {width + state->maximum_x, state->viewport.h + state->maximum_y};
    cui_edit_state committed = cui_edit_get_state(edit);
    cui_edit_caret_activity caret = {.revision = committed.revision,
                                     .cursor = committed.cursor,
                                     .anchor = committed.anchor,
                                     .affinity = state->upstream_affinity,
                                     .changed = result.changed || result.selection_changed,
                                     .composing = state->composition && state->composition->active};
    cui_color background = theme->input_background;
    if (options.disabled) {
        background = theme->input;
        background.a = (uint8_t)(background.a * .2f);
    }
    cui_color foreground = options.disabled                           ? theme->muted
                           : defaults.fields & CUI_TEXT_DEFAULT_COLOR ? defaults.color
                                                                      : theme->text;
    size_t min_rows = cui_textarea_visible_rows(options, 0);
    size_t max_rows = cui_textarea_visible_rows(options, SIZE_MAX);
    reflow = defer_rows;
    cui_str display = reflow ? cui_edit_composition_view(edit, state->composition) : (cui_str){0};
    bool placeholder = !display.length && options.placeholder.length;
    reflow = reflow && (!placeholder ||
                        (!memchr(options.placeholder.data, '\r', options.placeholder.length) &&
                         !memchr(options.placeholder.data, '\n', options.placeholder.length)));
    bool project_scrollbar = reflow && cui_scroll_overlay_enabled(bars);
    cui_textarea_reflow_bar projected[2] = {0};
    if (project_scrollbar) {
        for (unsigned axis = options.no_wrap ? 0 : 1; axis < 2; ++axis) {
            const bool vertical = axis != 0;
            float *offset = vertical ? &state->scroll_y : &state->scroll_x;
            projected[axis].thumb = cui_textarea_child(id, 0, vertical ? 14 : 15);
            projected[axis].start_idle =
                bars.scrollbar_style->visibility == CUI_SCROLLBAR_AUTO_HIDE &&
                (previous_maximum[axis] <= 0 || previous_viewport.width <= 0 ||
                 previous_viewport.height <= 0);
            if (cui_base_scrollbar_prepare_projection(ui, id, offset, previous_viewport,
                                                      previous_maximum[axis], bars, vertical,
                                                      &projected[axis].opacity)) {
                result.scrolled = true;
                intent = CUI_TEXTAREA_PRESERVE_SCROLL;
            }
        }
    } else {
        result.scrolled |= cui_base_scrollbar_overlay(ui, id, &state->scroll_x, &state->scroll_y,
                                                      bar_viewport, bar_content, bars);
    }
    bool focused = cui_focused(ui) == id && !options.disabled;
    state->focused = focused;
    cui_textarea_reflow *flow = NULL;
    if (reflow) {
        cui_edit_state selection = cui_edit_composition_selection(edit, state->composition);
        const float caret_y = state->caret_line * metrics.line_height - state->scroll_y;
        cui_textarea_reflow snapshot = {
            .ui = ui,
            .id = id,
            .state = state,
            .first = selection.anchor < selection.cursor ? selection.anchor : selection.cursor,
            .last = selection.anchor < selection.cursor ? selection.cursor : selection.anchor,
            .min_rows = min_rows,
            .max_rows = max_rows,
            .foreground = foreground,
            .muted = theme->muted,
            .selection = theme->selection,
            .caret = theme->caret,
            .px = px,
            .py = py,
            .fixed_height = options.height,
            .previous_viewport = previous_viewport,
            .bars = {projected[0], projected[1]},
            .scrollbar_thickness = bars.bar_thickness > 0 ? bars.bar_thickness : 10,
            .scrollbar_min_thumb = project_scrollbar ? bars.scrollbar_style->min_thumb : 0,
            .disabled = options.disabled,
            .placeholder = placeholder,
            .focused = focused,
            .reveal = focused && intent == CUI_TEXTAREA_REVEAL_CARET,
            .keep_caret = focused && intent == CUI_TEXTAREA_KEEP_VISIBLE_CARET &&
                          caret_y < state->viewport.h && caret_y + metrics.line_height > 0,
        };
        if (caret.composing) {
            snapshot.preedit_start = state->composition->start;
            snapshot.preedit_end = state->composition->start + state->composition->length;
        }
        if (!options.no_wrap && !caret.composing) {
            /* The row builder reads only the byte endpoints in the token
             * snapshot. Token strings and live folds remain caller-owned. */
            const cui_edit_content content = cui_edit_get_content(edit);
            if (content.token_count) {
                snapshot.tokens = cui_core_copy_layout_payload(
                    ui, content.tokens, content.token_count * sizeof *content.tokens, NULL, 0);
                if (!snapshot.tokens)
                    return (cui_textarea_result){.error = CUI_TEXTAREA_CAPACITY};
                snapshot.token_count = content.token_count;
            }
            if (state->fold_count) {
                snapshot.folds = cui_core_copy_layout_payload(
                    ui, state->folds, state->fold_count * sizeof *state->folds, NULL, 0);
                if (!snapshot.folds)
                    return (cui_textarea_result){.error = CUI_TEXTAREA_CAPACITY};
                snapshot.fold_count = state->fold_count;
            }
        }
        cui_str bytes = placeholder ? options.placeholder : display;
        if (options.no_wrap && !placeholder)
            bytes = cui_textarea_reflow_unwrapped(&snapshot, display);
        flow =
            cui_core_copy_layout_payload(ui, &snapshot, sizeof snapshot, bytes.data, bytes.length);
        if (!flow)
            return (cui_textarea_result){.error = CUI_TEXTAREA_CAPACITY};
        flow->text = (cui_str){(const char *)(flow + 1), bytes.length};
        height = options.height > 0 ? options.height : min_rows * metrics.line_height + 2 * py;
    }
    cui_begin_box(ui, id,
                  (cui_box){.width = outer_width,
                            .height = height,
                            .fixed_height = true,
                            .clip = true,
                            .radius = options.no_appearance ? 0 : theme->radius,
                            .background = options.no_appearance ? (cui_color){0} : background,
                            .border = options.invalid ? theme->danger
                                      : focused       ? theme->focus
                                                      : theme->input,
                            .border_width = border});
    if (flow && !cui_core_measure_box_height(ui, cui_textarea_measure_reflow, &flow, sizeof flow)) {
        cui_end_box(ui);
        return (cui_textarea_result){.error = CUI_TEXTAREA_INVALID};
    }
    cui_begin_box(ui, cui_textarea_child(id, 0, 1), (cui_box){.height = py, .fixed_height = true});
    cui_end_box(ui);
    /* Bound the viewport to the actual frame even if the text was wrapped at
     * a larger width. A clipping parent preserves natural child widths. */
    cui_begin_box(ui, cui_textarea_child(id, 0, 2),
                  (cui_box){.width = 1,
                            .width_percent = true,
                            .row = true,
                            .height = flow ? -1 : state->viewport.h,
                            .fixed_height = !flow});
    cui_begin_box(ui, cui_textarea_child(id, 0, 3), (cui_box){.width = px, .fixed_width = true});
    cui_end_box(ui);
    cui_begin_box(ui, cui_textarea_viewport_id(id),
                  (cui_box){.width = -1,
                            .height = flow ? -1 : state->viewport.h,
                            .fixed_height = !flow,
                            .clip = true,
                            .offset_x = flow ? 0 : -state->scroll_x,
                            .offset_y = flow ? 0 : -state->scroll_y});
    if (flow) {
        if (focused && !options.readonly)
            cui_core_mark_edit_caret(ui, id, caret, &state->blink_started);
        if (!cui_core_set_prepaint_shared(ui, cui_textarea_paint_reflow, &flow, sizeof flow))
            result.error = CUI_TEXTAREA_CAPACITY;
        if (project_scrollbar)
            for (unsigned axis = options.no_wrap ? 0 : 1; axis < 2; ++axis)
                cui_scroll_private_projected_overlay(ui, id, flow->bars[axis].thumb, theme, bars,
                                                     axis != 0, flow->bars[axis].opacity);
    } else {
        cui_track_bounds(ui, cui_textarea_viewport_id(id), &state->viewport);
        float content_width = width + state->maximum_x;
        cui_begin_box(ui, cui_textarea_child(id, 0, 4),
                      (cui_box){.width = content_width,
                                .fixed_width = true,
                                .height = state->count * metrics.line_height,
                                .fixed_height = true});
        cui_str text = cui_edit_composition_view(edit, state->composition);
        cui_edit_state selection = cui_edit_composition_selection(edit, state->composition);
        size_t first = selection.anchor < selection.cursor ? selection.anchor : selection.cursor;
        size_t last = selection.anchor > selection.cursor ? selection.anchor : selection.cursor;
        float caret_x = 0;
        if (focused && state->count) {
            cui_textarea_line caret_row = state->lines[state->caret_line];
            caret_x = cui_textarea_visual_x(
                ui, text, caret_row, selection.cursor, metrics.font_size, options.text_style,
                state->visual_affinity_valid && state->visual_caret_byte == selection.cursor
                    ? state->visual_affinity
                    : CUI_TEXT_DOWNSTREAM);
            /* A full-width wrapped row has no horizontal scroll space for the caret. */
            if (!options.no_wrap)
                caret_x = fminf(caret_x, state->viewport.w - 1);
            cui_set_text_input_rect(ui, id,
                                    (cui_rect){state->viewport.x + caret_x - state->scroll_x,
                                               state->viewport.y +
                                                   state->caret_line * metrics.line_height -
                                                   state->scroll_y,
                                               1, metrics.line_height});
        }
        size_t begin = (size_t)floorf(state->scroll_y / metrics.line_height);
        if (begin >= state->count)
            begin = state->count - 1;
        size_t visible = (size_t)ceilf(state->viewport.h / metrics.line_height) + 2;
        size_t end = visible > state->count - begin ? state->count : begin + visible;
        if (begin) {
            cui_begin_box(ui, cui_textarea_child(id, begin, 5),
                          (cui_box){.height = begin * metrics.line_height, .fixed_height = true});
            cui_end_box(ui);
        }
        for (size_t row = begin; row < end; row++) {
            cui_textarea_line line = state->lines[row];
            cui_text_geometry owned_geometry = {0};
            const cui_text_geometry *line_geometry = NULL;
            cui_text_layout_status visual_status =
                cui_textarea_visual_geometry(ui, text, line, metrics.font_size, options.text_style,
                                             &owned_geometry, &line_geometry);
            if (visual_status != CUI_TEXT_LAYOUT_OK && result.visual_error == CUI_TEXT_LAYOUT_OK)
                result.visual_error = visual_status;
            const cui_text_geometry *cached =
                line_geometry != &owned_geometry ? line_geometry : NULL;
            cui_release_text_geometry(&owned_geometry);
            cui_begin_box(ui, cui_textarea_child(id, row, 10),
                          (cui_box){.width = content_width,
                                    .fixed_width = true,
                                    .height = metrics.line_height,
                                    .fixed_height = true});
            if (first < line.next && last > line.start &&
                !cui_textarea_visual_paint_range(ui, cui_textarea_child(id, row, 61), text, line,
                                                 first, last, metrics.font_size, options.text_style,
                                                 theme->selection, 0, metrics.line_height)) {
                float left = cui_textarea_prefix(ui, text, line, first, metrics.font_size,
                                                 options.text_style);
                float right = cui_textarea_prefix(ui, text, line, last, metrics.font_size,
                                                  options.text_style);
                if (line.hard_break && last > line.end)
                    right += cui_measure_text_ex(ui, cui_string(" "), metrics.font_size,
                                                 options.text_style)
                                 .width;
                if (right > left)
                    cui_set_underlay(ui, (cui_rect){left, 0, right - left, metrics.line_height},
                                     theme->selection, (cui_corner_radii){0});
            }
            if (!text.length && options.placeholder.length)
                cui_text_line(ui, options.placeholder, metrics.font_size, theme->muted,
                              metrics.line_height, options.text_style);
            else if (line.end > line.start) {
                const cui_text_line_source source = cui_textarea_line_source(text, line);
                if (cui_text_context_line(ui, source, metrics.font_size, foreground,
                                          metrics.line_height, options.text_style) &&
                    focused && !state->layout_composing && !state->layout_fold_count &&
                    !state->layout_token_count)
                    cui_core_track_text_input_row(
                        ui, id,
                        (cui_core_text_input_row){.source = source,
                                                  .start = line.start,
                                                  .next = line.next,
                                                  .geometry = cached,
                                                  .font_size = metrics.font_size,
                                                  .style = options.text_style});
            }
            if (state->composition && state->composition->active) {
                cui_edit_composition *c = state->composition;
                size_t a = c->start > line.start ? c->start : line.start;
                size_t b = c->start + c->length < line.end ? c->start + c->length : line.end;
                if (a < b && !cui_textarea_visual_paint_range(ui, cui_textarea_child(id, row, 62),
                                                              text, line, a, b, metrics.font_size,
                                                              options.text_style, theme->caret,
                                                              metrics.line_height - 1, 1)) {
                    float left = cui_textarea_prefix(ui, text, line, a, metrics.font_size,
                                                     options.text_style);
                    float right = cui_textarea_prefix(ui, text, line, b, metrics.font_size,
                                                      options.text_style);
                    cui_set_underlay(ui, (cui_rect){left, metrics.line_height - 1, right - left, 1},
                                     theme->caret, (cui_corner_radii){0});
                }
            }
            if (focused && row == state->caret_line) {
                cui_begin_absolute_box(
                    ui, cui_textarea_child(id, row, 11),
                    (cui_box){.background = options.readonly ? (cui_color){0} : theme->caret},
                    (cui_rect){caret_x, 0, 1, metrics.line_height});
                if (!options.readonly)
                    cui_core_mark_edit_caret(ui, id, caret, &state->blink_started);
                cui_set_text_input_geometry_rect(ui, id, cui_textarea_child(id, row, 11),
                                                 metrics.line_height);
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
        if (end < state->count) {
            cui_begin_box(ui, cui_textarea_child(id, end, 12),
                          (cui_box){.height = (state->count - end) * metrics.line_height,
                                    .fixed_height = true});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_scrollbar_overlay_paint(ui, id, theme, state->scroll_x, state->scroll_y, bar_viewport,
                                    bar_content, bars);
    }
    cui_end_box(ui);
    cui_begin_box(ui, cui_textarea_child(id, 0, 6), (cui_box){.width = px, .fixed_width = true});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_begin_box(ui, cui_textarea_child(id, 0, 7), (cui_box){.height = py, .fixed_height = true});
    cui_end_box(ui);
    cui_end_box(ui);
    return result;
}

cui_textarea_result cui_textarea(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                                 cui_edit *edit, cui_textarea_state *state,
                                 cui_textarea_options options) {
    return cui_textarea_common(ui, id, theme, name, edit, state, options,
                               (cui_component_text_handler){0}, NULL, false);
}
cui_multiline_event_result cui_textarea_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                               cui_str name, cui_edit *edit,
                                               cui_textarea_state *state,
                                               cui_textarea_options options,
                                               cui_component_text_handler handler) {
    cui_multiline_event_result result = {0};
    result.control =
        cui_textarea_common(ui, id, theme, name, edit, state, options, handler, &result, false);
    return result;
}

cui_multiline_event_result cui_textarea_reflow_v1(cui_context *ui, cui_id id,
                                                  const cui_theme *theme, cui_str name,
                                                  cui_edit *edit, cui_textarea_state *state,
                                                  cui_textarea_options options,
                                                  cui_component_text_handler handler) {
    cui_multiline_event_result result = {0};
    result.control =
        cui_textarea_common(ui, id, theme, name, edit, state, options, handler, &result, true);
    return result;
}
