/* SPDX-License-Identifier: MIT */
#include "cui/cui_text_overflow.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_text_overflow_internal.h"
#include <math.h>
#include <string.h>
typedef struct {
    cui_text_ellipsis_options options;
    size_t length;
    float line_height;
    cui_text_align alignment;
    bool force_tail, rtl;
} cui_ellipsis_payload;
typedef struct {
    cui_ellipsis_payload label;
    cui_text_paint paint;
    cui_text_gradient_stop stops[8];
} cui_ellipsis_gradient_payload;
typedef struct {
    cui_prepaint_writer *writer;
    cui_text_ellipsis_options options;
} cui_ellipsis_prepaint_measurement;
static float cui_ellipsis_prepaint_width(void *user, cui_str text) {
    const cui_ellipsis_prepaint_measurement *measurement = user;
    return cui_prepaint_measure(measurement->writer, text, measurement->options.font_size,
                                measurement->options.text_style)
        .width;
}
static bool cui_ellipsis_draw(const cui_prepaint_info *info, cui_prepaint_writer *writer,
                              cui_str text, cui_ellipsis_payload label, cui_text_paint paint) {
    if ((!text.length && !label.force_tail) || info->bounds.w <= 0)
        return true;
    const cui_text_ellipsis_options o = label.options;
    const cui_str tail = CUI_STR("…");
    cui_size natural = cui_prepaint_measure(writer, text, o.font_size, o.text_style);
    if (!text.length)
        natural.height = cui_prepaint_measure(writer, tail, o.font_size, o.text_style).height;
    const float height = label.line_height > 0 ? label.line_height : natural.height;
    const float text_y = info->bounds.y + (height - natural.height) * .5f;
    cui_ellipsis_prepaint_measurement measurement = {writer, o};
    const cui_ellipsis_fit fit =
        cui_text_fit_ellipsis_marker(text, info->bounds.w, natural.width, tail,
                                     cui_ellipsis_prepaint_width, &measurement, label.force_tail);
    const float width = fit.prefix_width + fit.tail_width;
    const float free_width = fmaxf(0, info->bounds.w - width);
    const bool right = label.alignment == CUI_TEXT_ALIGN_RIGHT ||
                       (label.alignment == CUI_TEXT_ALIGN_START && label.rtl) ||
                       (label.alignment == CUI_TEXT_ALIGN_END && !label.rtl);
    const float x = info->bounds.x + (label.alignment == CUI_TEXT_ALIGN_CENTER ? free_width / 2
                                      : right                                  ? free_width
                                                                               : 0);
    cui_color color = {255, 255, 255, 255};
    if (paint.kind == CUI_TEXT_PAINT_LINEAR) {
        paint = cui_text_paint_resolve_axis(paint, (cui_rect){x, info->bounds.y, width, height});
    } else {
        color = paint.color;
    }
    cui_draw_command command = {
        .type = CUI_DRAW_TEXT,
        .bounds = {x + (label.rtl ? fit.tail_width : 0), text_y, fit.prefix_width, height},
        .color = color,
        .font_size = o.font_size,
        .text_style = o.text_style,
        .text = {text.data, fit.prefix},
        .text_paint = paint.kind == CUI_TEXT_PAINT_LINEAR ? paint : (cui_text_paint){0}};
    if (fit.prefix && !cui_prepaint_emit(writer, &command, false))
        return false;
    if (fit.show_tail) {
        command.bounds.x = x + (label.rtl ? 0 : fit.prefix_width);
        command.bounds.w = fit.tail_width;
        command.text = tail;
        return cui_prepaint_emit(writer, &command, false);
    }
    return true;
}
static bool cui_ellipsis_paint(const cui_prepaint_info *info, const void *data,
                               cui_prepaint_writer *writer) {
    const cui_ellipsis_payload *label = data;
    const cui_str text = {(const char *)(label + 1), label->length};
    return cui_ellipsis_draw(info, writer, text, *label,
                             (cui_text_paint){.color = label->options.color});
}
static bool cui_ellipsis_paint_gradient(const cui_prepaint_info *info, const void *data,
                                        cui_prepaint_writer *writer) {
    const cui_ellipsis_gradient_payload *payload = data;
    const cui_str text = {(const char *)(payload + 1), payload->label.length};
    cui_text_paint paint = payload->paint;
    paint.stops = payload->stops;
    return cui_ellipsis_draw(info, writer, text, payload->label, paint);
}
static bool cui_text_ellipsis_submit(cui_context *ui, cui_id id, cui_str text,
                                     cui_ellipsis_payload label, bool semantic,
                                     cui_prepaint_fn draw, const void *payload,
                                     size_t payload_bytes) {
    const cui_text_ellipsis_options o = label.options;
    if (ui && !id) {
        cui_diagnostic diagnostic = {.error = CUI_ERROR_INVALID_ACTION,
                                     .detail = CUI_DIAGNOSTIC_ZERO_ID,
                                     .operation = "cui_text_ellipsis",
                                     .id = id};
        cui_report_diagnostic(ui, &diagnostic);
        return false;
    }
    if (!ui || (text.length && !text.data) || !isfinite(o.width) || o.width == 0 ||
        !isfinite(o.font_size) || o.font_size <= 0 ||
        (label.length &&
         (memchr(text.data, '\n', label.length) || memchr(text.data, '\r', label.length))))
        return false;
    const cui_str line = {text.data, label.length};
    const cui_str measured = !line.length && label.force_tail ? cui_string("…") : line;
    const float height = label.line_height > 0
                             ? label.line_height
                             : cui_measure_text_ex(ui, measured, o.font_size, o.text_style).height;
    cui_begin_box(ui, id,
                  (cui_box){.width = o.width,
                            .fixed_width = o.width > 0,
                            .height = height,
                            .fixed_height = true,
                            .clip = semantic});
    if (semantic) {
        cui_interact(ui, id, CUI_ROLE_LABEL, text, false, false, 0);
        cui_set_tab_stop(ui, id, false);
    }
    bool ok = cui_set_prepaint_parts(ui,
                                     (cui_prepaint_options){.callback = draw,
                                                            .payload = payload,
                                                            .payload_bytes = payload_bytes,
                                                            .command_budget = 4},
                                     line.data, line.length);
    cui_end_box(ui);
    return ok;
}

bool cui_text_ellipsis(cui_context *ui, cui_id id, cui_str text, cui_text_ellipsis_options o) {
    return cui_text_ellipsis_line(ui, id, text, o, 0);
}

bool cui_text_ellipsis_line(cui_context *ui, cui_id id, cui_str text, cui_text_ellipsis_options o,
                            float line_height) {
    const cui_ellipsis_payload payload = {
        .options = o, .length = text.length, .line_height = line_height};
    return cui_text_ellipsis_submit(ui, id, text, payload, true, cui_ellipsis_paint, &payload,
                                    sizeof payload);
}

bool cui_text_ellipsis_passive(cui_context *ui, cui_id id, cui_str text,
                               cui_text_ellipsis_options o, float line_height) {
    const cui_ellipsis_payload payload = {
        .options = o, .length = text.length, .line_height = line_height};
    return cui_text_ellipsis_submit(ui, id, text, payload, false, cui_ellipsis_paint, &payload,
                                    sizeof payload);
}

static bool cui_text_ellipsis_submit_painted(cui_context *ui, cui_id id, cui_str text,
                                             cui_ellipsis_payload label, cui_text_paint paint,
                                             bool semantic) {
    if (!cui_text_paint_valid(paint, false))
        return false;
    if (paint.kind == CUI_TEXT_PAINT_SOLID) {
        label.options.color = paint.color;
        return cui_text_ellipsis_submit(ui, id, text, label, semantic, cui_ellipsis_paint, &label,
                                        sizeof label);
    }
    cui_ellipsis_gradient_payload payload = {.label = label, .paint = paint};
    memcpy(payload.stops, paint.stops, paint.stop_count * sizeof(*paint.stops));
    payload.paint.stops = NULL;
    return cui_text_ellipsis_submit(ui, id, text, payload.label, semantic,
                                    cui_ellipsis_paint_gradient, &payload, sizeof payload);
}

bool cui_text_ellipsis_painted(cui_context *ui, cui_id id, cui_str text,
                               cui_text_ellipsis_options o, cui_text_paint paint) {
    const cui_ellipsis_payload label = {.options = o, .length = text.length};
    return cui_text_ellipsis_submit_painted(ui, id, text, label, paint, true);
}

bool cui_text_ellipsis_passive_painted(cui_context *ui, cui_id id, cui_str text,
                                       cui_text_ellipsis_options o, float line_height,
                                       cui_text_paint paint) {
    const cui_ellipsis_payload label = {
        .options = o, .length = text.length, .line_height = line_height};
    return cui_text_ellipsis_submit_painted(ui, id, text, label, paint, false);
}

bool cui_text_ellipsis_height(cui_context *ui, cui_str text, cui_text_ellipsis_options_v2 options,
                              float *height) {
    cui_str line;
    if (!cui_core_first_visual_line(text, &line, NULL))
        return false;
    if (!line.length && text.length)
        line = cui_string("…");
    *height = options.line_height > 0
                  ? options.line_height
                  : cui_measure_text_ex(ui, line, options.font_size, options.style).height;
    return true;
}

bool cui_text_ellipsis_v2(cui_context *ui, cui_id id, cui_str text,
                          cui_text_ellipsis_options_v2 options) {
    cui_str line, paragraph;
    if (!ui || options.alignment < CUI_TEXT_ALIGN_LEFT || options.alignment > CUI_TEXT_ALIGN_END ||
        !isfinite(options.line_height) || options.line_height < 0 ||
        !cui_text_weight_number(options.style.weight) || !isfinite(options.style.letter_spacing) ||
        (options.style.letter_spacing != 0 &&
         !(cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING)) ||
        !cui_core_first_visual_line(text, &line, &paragraph))
        return false;
    const cui_ellipsis_payload label = {.options = {.width = options.width,
                                                    .font_size = options.font_size,
                                                    .text_style = options.style},
                                        .length = line.length,
                                        .line_height = options.line_height,
                                        .alignment = options.alignment,
                                        .force_tail = line.length < text.length,
                                        .rtl = cui_core_paragraph_rtl(paragraph)};
    return cui_text_ellipsis_submit_painted(ui, id, text, label, options.paint, true);
}
