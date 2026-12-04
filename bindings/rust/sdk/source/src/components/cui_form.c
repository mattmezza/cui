/* SPDX-License-Identifier: MIT */
#include "../base/cui_form_private.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_form_events.h"
#include "cui/cui_icon.h"
#include "cui_button_paint_internal.h"
#include "cui_form_layout_internal.h"
#include "cui_input_group_internal.h"
#include "cui_input_private.h"
#include "cui_text_defaults_internal.h"
#include <float.h>
#include <math.h>
static float cui_form_private_form_gap(cui_form_options o) {
    return o.size == CUI_FORM_LARGE                                ? 12
           : o.size == CUI_FORM_SMALL || o.size == CUI_FORM_XSMALL ? 6
                                                                   : 8;
}
const cui_theme *cui_form_layout_theme(const cui_theme *t, cui_form_options *o, cui_theme *scaled) {
    if (o->design_size == CUI_DESIGN_INHERIT)
        return t;
    cui_design_metrics design;
    if (!cui_design_measure(o->design_size, t->font_size / 16, &design))
        return NULL;
    *scaled = *t;
    scaled->font_size = design.font_size;
    scaled->control_height = design.control_height;
    scaled->padding = design.padding_x;
    scaled->gap = design.gap;
    if (o->gap_x == 0)
        o->gap_x = design.gap * 3;
    if (o->gap_y == 0)
        o->gap_y = design.gap;
    return scaled;
}
float cui_form_layout_row_gap(cui_form_options o) {
    return o.gap_y > 0 ? o.gap_y : cui_form_private_form_gap(o);
}
cui_form_field_geometry cui_form_layout_field(const cui_theme *t, cui_form_options o, float width,
                                              bool has_label) {
    const float gap =
        o.design_size == CUI_DESIGN_INHERIT ? (o.size == CUI_FORM_LARGE ? 8 : 4) : t->gap;
    const float inner_gap = o.horizontal_labels ? gap : gap / 2;
    const float label_width = o.horizontal_labels ? fminf(o.label_width > 0 ? o.label_width : 140,
                                                          fmaxf(0, width - inner_gap - 1))
                                                  : width;
    const float control_width = width - (o.horizontal_labels && has_label ? label_width + gap : 0);
    return (cui_form_field_geometry){label_width, control_width, inner_gap, gap / 2};
}
static bool cui_form_wraps_builtin_text(cui_text_defaults_v2 type) {
    return (type.fields & ~CUI_TEXT_DEFAULT_COLOR) != 0;
}
static float cui_form_label_size(cui_form_options o, cui_text_defaults_v2 type) {
    return o.label_text_size > 0 ? o.label_text_size : type.font_size * .875f;
}
static bool cui_form_measure_text(cui_context *ui, cui_str text, float size, float width,
                                  cui_text_defaults_v2 type, float *height) {
    if (!text.length) {
        *height = 0;
        return true;
    }
    if (cui_form_wraps_builtin_text(type))
        return cui_core_measure_paragraph_height(ui, text, size, type.line_height, type.style,
                                                 CUI_TEXT_WRAP_WORDS, width, height);
    return cui_core_measure_fitting_text_height(ui, text, size, 0, (cui_text_style){0}, width,
                                                height);
}
bool cui_form_measure_builtin_field(cui_context *ui, cui_form_options o,
                                    cui_form_field_geometry field, cui_text_defaults_v2 type,
                                    cui_str label, cui_str description, float control_height,
                                    float *height) {
    float heading, help;
    /* The legacy clipped label Row gives its text its intrinsic width. The
     * description lives in the control lane and wraps to that lane's width. */
    const float label_width = cui_form_wraps_builtin_text(type) ? field.label_width : FLT_MAX;
    if (!cui_form_measure_text(ui, label, cui_form_label_size(o, type), label_width, type,
                               &heading) ||
        !cui_form_measure_text(ui, description, type.font_size * .75f, field.control_width, type,
                               &help))
        return false;
    const float body = o.horizontal_labels ? fmaxf(heading, control_height)
                                           : heading + truncf(field.inner_gap) + control_height;
    *height = body + (description.length ? truncf(field.field_gap) + help : 0);
    return isfinite(*height);
}
static void cui_form_private_label(cui_context *ui, const cui_theme *t, const cui_form_field *f,
                                   cui_form_options o, float width, cui_text_defaults_v2 type) {
    const cui_str marker = cui_string("*");
    const bool required = f->required && (f->label.length || f->render_label);
    const bool wrap = cui_form_wraps_builtin_text(type);
    const float size = cui_form_label_size(o, type);
    float gap = o.design_size == CUI_DESIGN_INHERIT ? 4 : t->gap / 2;
    float marker_width = 0;
    if (wrap && required && !f->render_label) {
        marker_width = fminf(width, cui_measure_text_ex(ui, marker, size, type.style).width);
        gap = floorf(fminf(fmaxf(0, gap), width - marker_width));
    }
    cui_begin_box(
        ui, cui_form_label_id(f->id),
        (cui_box){.width = width,
                  .fixed_width = wrap,
                  .row = true,
                  .gap = gap,
                  .align_y = wrap && !f->render_label ? CUI_ALIGN_START : CUI_ALIGN_CENTER,
                  .clip = true});
    if (f->render_label) {
        f->render_label(ui, t, f->user, width);
    } else if (f->label.length && wrap) {
        float label_width = width;
        if (required)
            label_width = fminf(cui_measure_text_ex(ui, f->label, size, type.style).width,
                                width - marker_width - gap);
        cui_begin_box(ui, 0, (cui_box){.width = label_width, .fixed_width = true});
        if (label_width > 0)
            (void)cui_text_paragraph_colored(ui, f->label, size, t->text, type.line_height,
                                             type.style, true, NULL, 0);
        cui_end_box(ui);
    } else if (f->label.length) {
        cui_text(ui, f->label, size, t->text);
    }
    if (required)
        cui_text_line(ui, marker, size, t->danger, type.line_height, type.style);
    cui_end_box(ui);
}
static void cui_form_private_field(cui_context *ui, const cui_theme *t, const cui_form_field *f,
                                   cui_form_cell cell, cui_form_options o,
                                   cui_text_defaults_v2 type) {
    const bool has_label = !f->no_label_indent;
    const cui_form_field_geometry field = cui_form_layout_field(t, o, cell.width, has_label);
    const float control_width = field.control_width;
    cui_begin_box(ui, f->id, (cui_box){.width = cell.width, .gap = field.field_gap});
    cui_begin_box(
        ui, f->id ^ UINT64_C(0x77f9cf130c3825ba),
        (cui_box){
            .width = -1, .row = o.horizontal_labels, .gap = field.inner_gap, .align_y = f->align});
    if (has_label)
        cui_form_private_label(ui, t, f, o, field.label_width, type);
    cui_begin_box(ui, f->id ^ UINT64_C(0x6d83e029ab908f21), (cui_box){.width = control_width});
    if (f->render_control)
        f->render_control(ui, t, f->user, control_width);
    cui_end_box(ui);
    cui_end_box(ui);
    if (f->render_description || f->description.length || (f->invalid && f->error.length)) {
        cui_begin_box(ui, cui_form_description_id(f->id),
                      (cui_box){.width = -1, .row = o.horizontal_labels, .gap = field.inner_gap});
        if (has_label && o.horizontal_labels) {
            cui_begin_box(ui, 0, (cui_box){.width = field.label_width});
            cui_end_box(ui);
        }
        cui_begin_box(ui, f->id ^ UINT64_C(0x51e73c496a39c41b), (cui_box){.width = control_width});
        if (f->render_description && !(f->invalid && f->error.length)) {
            f->render_description(ui, t, f->user, control_width);
        } else {
            const bool error = f->invalid && f->error.length;
            cui_str text = error ? f->error : f->description;
            cui_color color = error ? t->danger : t->muted;
            if (cui_form_wraps_builtin_text(type))
                (void)cui_text_paragraph_colored(ui, text, type.font_size * .75f, color,
                                                 type.line_height, type.style, true, NULL, 0);
            else
                cui_text(ui, text, type.font_size * .75f, color);
        }
        cui_end_box(ui);
        cui_end_box(ui);
    }
    cui_form_associate_control(ui, f);
    cui_end_box(ui);
}
cui_form_error cui_form(cui_context *ui, cui_id id, const cui_theme *t, const cui_form_field *f,
                        size_t count, cui_form_options o) {
    if (!ui || !id || !t || o.design_size < CUI_DESIGN_INHERIT || o.design_size > CUI_DESIGN_9XL)
        return CUI_FORM_INVALID;
    if (o.width == -1) {
        if (!cui_core_query_column_inner_width(ui, &o.width))
            return CUI_FORM_INVALID;
        if (o.width == 0)
            return CUI_FORM_OK;
    }
    cui_theme scaled;
    t = cui_form_layout_theme(t, &o, &scaled);
    if (!t)
        return CUI_FORM_INVALID;
    cui_form_cell cells[256];
    size_t rows;
    cui_form_error e = cui_form_plan(f, count, o, cells, 256, &rows);
    if (e != CUI_FORM_OK)
        return e;
    for (size_t i = 0; i < count; i++)
        if (f[i].id == id)
            return CUI_FORM_DUPLICATE_ID;
    float width = o.width > 0 ? o.width : 480;
    float gx = o.gap_x > 0 ? o.gap_x : cui_form_private_form_gap(o) * 3;
    float gy = cui_form_layout_row_gap(o);
    float unit = (width - gx * ((o.columns ? o.columns : 1) - 1)) / (o.columns ? o.columns : 1);
    cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
    if (!type.font_size)
        type.font_size = t->font_size;
    cui_begin_box(ui, id, (cui_box){.width = width, .gap = gy});
    e = cui_base_form(ui, id, f, count, o);
    for (size_t row = 0; row < rows; row++) {
        cui_begin_box(ui, id ^ (UINT64_C(0x514d63acb48d9587) + row),
                      (cui_box){.width = -1, .row = true, .align_y = CUI_ALIGN_START});
        size_t cursor = 0;
        for (size_t i = 0; i < count; i++)
            if (cells[i].visible && cells[i].row == row) {
                float spacer = (cells[i].column - cursor) * (unit + gx) + (cursor ? gx : 0);
                if (spacer > 0) {
                    cui_begin_box(ui, 0, (cui_box){.width = spacer});
                    cui_end_box(ui);
                }
                cui_form_private_field(ui, t, &f[i], cells[i], o, type);
                cursor = cells[i].column + cells[i].span;
            }
        cui_end_box(ui);
    }
    if (o.render_footer) {
        cui_begin_box(ui, id ^ UINT64_C(0x21782c34a96dc151),
                      (cui_box){.width = -1, .row = true, .align_x = CUI_ALIGN_END});
        o.render_footer(ui, t, o.footer_user, width);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return e;
}
/* Styled groups reuse the editor's reducer and paint-only control. */
#include "cui/cui_components.h"
static void cui_form_private_addon(cui_context *ui, const cui_theme *t,
                                   const cui_input_group_addon *a, cui_input_group_options o,
                                   const cui_input_presentation *presentation, float rem_size,
                                   bool bound_width, bool scoped_geometry) {
    bool disabled = o.input.disabled || a->disabled || a->loading;
    cui_box box = {.width = a->width,
                   .fixed_width = bound_width,
                   .height = presentation->metrics.height,
                   .clip = bound_width,
                   .row = true,
                   .align_y = CUI_ALIGN_CENTER,
                   .align_x = CUI_ALIGN_CENTER};
    cui_color ink = disabled ? t->muted : t->text;
    if (a->kind == CUI_INPUT_GROUP_BUTTON) {
        box.radius = t->radius * .5f;
        if (a->variant == CUI_INPUT_GROUP_PRIMARY) {
            box.background = t->primary;
            ink = t->on_primary;
        } else if (a->variant == CUI_INPUT_GROUP_DANGER) {
            box.background = t->danger;
            ink = t->on_primary;
        } else if (a->variant == CUI_INPUT_GROUP_SECONDARY)
            box.background = t->background;
        else if (a->variant == CUI_INPUT_GROUP_OUTLINE) {
            box.border = t->border;
            box.border_width = 1;
        }
        if (!disabled) {
            const cui_interaction state = {.pressed = cui_pressed(ui, a->id),
                                           .hovered = cui_hovered(ui, a->id)};
            if (state.pressed || state.hovered) {
                static const cui_button_variant variants[] = {
                    [CUI_INPUT_GROUP_GHOST] = CUI_BUTTON_GHOST,
                    [CUI_INPUT_GROUP_PRIMARY] = CUI_BUTTON_PRIMARY,
                    [CUI_INPUT_GROUP_SECONDARY] = CUI_BUTTON_SECONDARY,
                    [CUI_INPUT_GROUP_OUTLINE] = CUI_BUTTON_OUTLINE,
                    [CUI_INPUT_GROUP_DANGER] = CUI_BUTTON_DANGER};
                const cui_button_style_paint paint = cui_button_default_paint(
                    box, t, (cui_button_options){.variant = variants[a->variant]}, state, NULL);
                box.background = paint.root.background;
            }
            if (cui_focused(ui) == a->id) {
                box.border = t->focus;
                box.border_width = 2;
            }
        }
    }
    cui_begin_box(ui, a->id, box);
    if (a->render)
        a->render(ui, t, a->user, disabled, o.input.readonly, a->width);
    else if (a->loading)
        (void)cui_icon_spinner(
            ui, a->id ^ UINT64_C(0x9cd0876164b3fe2a), t,
            (cui_icon_options){.size = CUI_ICON_CUSTOM,
                               .custom_size = o.design_size != CUI_DESIGN_INHERIT
                                                  ? t->font_size
                                                  : (o.size == CUI_FORM_XSMALL  ? 12
                                                     : o.size == CUI_FORM_SMALL ? 14
                                                     : o.size == CUI_FORM_LARGE ? 24
                                                                                : 16) *
                                                        rem_size / 16,
                               .custom_color = true,
                               .color = a->kind == CUI_INPUT_GROUP_TEXT ? t->muted : ink});
    else if (scoped_geometry)
        cui_text_line(ui, a->label, t->font_size, a->kind == CUI_INPUT_GROUP_TEXT ? t->muted : ink,
                      presentation->metrics.line_height, presentation->style);
    else
        cui_text(ui, a->label, t->font_size, a->kind == CUI_INPUT_GROUP_TEXT ? t->muted : ink);
    cui_end_box(ui);
}
static void cui_form_private_addons(cui_context *ui, const cui_theme *t,
                                    const cui_input_group_addon *a, size_t count,
                                    cui_input_group_options o, cui_input_group_alignment alignment,
                                    const cui_input_presentation *presentation, float rem_size,
                                    bool bound_width, bool scoped_geometry) {
    for (size_t i = 0; i < count; i++)
        if (a[i].alignment == alignment)
            cui_form_private_addon(ui, t, &a[i], o, presentation, rem_size, bound_width,
                                   scoped_geometry);
}
typedef struct {
    const cui_theme *theme;
    cui_input_group_state *state;
    cui_input_options *paint;
    const cui_input_presentation *presentation;
} cui_form_private_secure;
static cui_input_event_result
cui_form_private_secure_input(void *user, cui_context *ui, cui_id id, cui_str name, cui_edit *edit,
                              cui_input_behavior_state *behavior, cui_base_input_options options,
                              bool synthetic_hit, cui_component_text_handler handler) {
    cui_form_private_secure *secure = user;
    cui_input_state temporary = {.behavior = *behavior, .scroll_x = secure->state->scroll_x};
    cui_input_event_result result = cui_input_private_reduce(
        ui, id, secure->theme, name, edit, &temporary, behavior, secure->paint, &options,
        secure->state->viewport, synthetic_hit, handler, secure->presentation);
    secure->state->scroll_x = temporary.scroll_x;
    return result;
}
static bool cui_input_group_type(cui_context *ui, const cui_theme *theme, cui_input_group_options o,
                                 cui_text_defaults_v2 scope, bool multiline,
                                 cui_input_options *paint_options,
                                 cui_input_presentation *presentation, bool *scoped_geometry) {
    if (!theme || o.design_size < CUI_DESIGN_INHERIT || o.design_size > CUI_DESIGN_9XL)
        return false;
    cui_input_size input_size = o.size == CUI_FORM_XSMALL  ? CUI_INPUT_XSMALL
                                : o.size == CUI_FORM_SMALL ? CUI_INPUT_SMALL
                                : o.size == CUI_FORM_LARGE ? CUI_INPUT_LARGE
                                                           : CUI_INPUT_MEDIUM;
    float nominal_font = o.size == CUI_FORM_XSMALL ? 12 : o.size == CUI_FORM_LARGE ? 16 : 14;
    *paint_options = (cui_input_options){.width = -1,
                                         .size = input_size,
                                         .design_size = o.design_size,
                                         .density = o.font_size > 0 ? o.font_size / nominal_font
                                                                    : theme->font_size / 16,
                                         .no_appearance = true,
                                         .disabled = o.input.disabled,
                                         .readonly = o.input.readonly,
                                         .required = o.input.required,
                                         .placeholder = o.placeholder};
    if (o.design_size != CUI_DESIGN_INHERIT) {
        cui_design_metrics design;
        if (!isfinite(o.font_size) || o.font_size < 0 ||
            !cui_design_measure(o.design_size, theme->font_size / 16, &design))
            return false;
        paint_options->density = theme->font_size / 16;
        if (o.font_size > 0) {
            paint_options->density *= o.font_size / design.font_size;
            paint_options->custom_height = true;
            paint_options->height = design.control_height;
            paint_options->custom_padding = true;
            paint_options->padding_x = design.padding_x;
            paint_options->padding_y = design.padding_y;
        }
    }
    *presentation = (cui_input_presentation){.foreground = theme->text};
    if (!cui_input_measure(*paint_options, theme->font_size, &presentation->metrics))
        return false;
    const cui_input_metrics preset = presentation->metrics;
    if (!multiline) {
        if (o.font_size > 0)
            scope.font_size = 0;
        cui_input_private_apply_typography(ui, *paint_options, scope, presentation);
    }
    if (scoped_geometry)
        *scoped_geometry = presentation->metrics.font_size != preset.font_size ||
                           presentation->metrics.line_height != preset.line_height ||
                           !cui_text_style_matches(presentation->style, (cui_text_style){0});
    return true;
}

bool cui_input_group_preferred_height(cui_context *ui, const cui_theme *theme,
                                      cui_input_group_options options,
                                      cui_text_defaults_v2 defaults, unsigned block_rows,
                                      float *height) {
    cui_input_options paint_options;
    cui_input_presentation presentation;
    if (!cui_input_group_type(ui, theme, options, defaults, false, &paint_options, &presentation,
                              NULL))
        return false;
    *height = (1 + block_rows) * presentation.metrics.height;
    return true;
}

static cui_input_group_result
cui_form_private_styled_group(cui_context *ui, cui_id group, cui_id input, const cui_theme *theme,
                              cui_edit *edit, cui_input_group_state *state,
                              const cui_input_group_addon *a, size_t count,
                              cui_input_group_options o, cui_input_group_handler handler,
                              cui_input_group_event_result *notifications, bool fit_width) {
    const bool multiline = edit && cui_edit_get_state(edit).multiline;
    cui_input_options paint_options;
    cui_input_presentation presentation;
    bool scoped_geometry;
    if (!ui || !edit || !state ||
        !cui_input_group_type(ui, theme, o, cui_get_text_defaults_v2(ui), multiline, &paint_options,
                              &presentation, &scoped_geometry))
        return (cui_input_group_result){.error = CUI_FORM_INVALID,
                                        .input.error = CUI_EDIT_INVALID_ARGUMENT};
    cui_input_metrics *metrics = &presentation.metrics;
    const bool bound_width = fit_width || o.design_size != CUI_DESIGN_INHERIT || scoped_geometry;
    cui_theme t = *theme;
    t.control_height = metrics->height;
    t.font_size = metrics->font_size;
    t.padding = metrics->padding_x;
    t.text = presentation.foreground;
    o.font_size = t.font_size;
    cui_input_group_addon bounded[64];
    if (bound_width) {
        if (count > 64 || (count && !a) || !isfinite(o.width) || o.width < 0)
            return (cui_input_group_result){.error = CUI_FORM_INVALID,
                                            .input.error = CUI_EDIT_INVALID_ARGUMENT};
        float group_width = o.width > 0 ? o.width : 280;
        float available = group_width - 2;
        if (available <= 0)
            return (cui_input_group_result){.error = CUI_FORM_INVALID,
                                            .input.error = CUI_EDIT_INVALID_ARGUMENT};
        for (size_t i = 0; i < count; ++i) {
            if ((a[i].label.length && !a[i].label.data) || !isfinite(a[i].width) ||
                a[i].width < 0 || a[i].alignment < CUI_INPUT_GROUP_INLINE_START ||
                a[i].alignment > CUI_INPUT_GROUP_BLOCK_END)
                return (cui_input_group_result){.error = CUI_FORM_INVALID,
                                                .input.error = CUI_EDIT_INVALID_ARGUMENT};
            bounded[i] = a[i];
            if (!a[i].width) {
                float content = a[i].loading
                                    ? metrics->font_size
                                    : cui_measure_text_ex(ui, a[i].label, metrics->font_size,
                                                          presentation.style)
                                          .width;
                bounded[i].width = fminf(available, content + metrics->padding_x * 2);
            }
        }
        /* Inline addons share one row; block-start/end each have their own row.
         * Preserve explicit widths, fit inferred widths, reserve usable editor space. */
        for (unsigned row = 0; row < 3; ++row) {
            float explicit_width = 0, inferred_width = 0;
            for (size_t i = 0; i < count; ++i) {
                unsigned addon_row = a[i].alignment <= CUI_INPUT_GROUP_INLINE_END    ? 0
                                     : a[i].alignment == CUI_INPUT_GROUP_BLOCK_START ? 1
                                                                                     : 2;
                if (addon_row == row) {
                    if (a[i].width > 0)
                        explicit_width += a[i].width;
                    else
                        inferred_width += bounded[i].width;
                }
            }
            float budget = row == 0 ? available - fminf(available / 2, metrics->height) : available;
            if (explicit_width > budget)
                return (cui_input_group_result){.error = CUI_FORM_INVALID,
                                                .input.error = CUI_EDIT_INVALID_ARGUMENT};
            float factor =
                inferred_width > 0 ? fminf(1, (budget - explicit_width) / inferred_width) : 1;
            for (size_t i = 0; i < count; ++i) {
                unsigned addon_row = a[i].alignment <= CUI_INPUT_GROUP_INLINE_END    ? 0
                                     : a[i].alignment == CUI_INPUT_GROUP_BLOCK_START ? 1
                                                                                     : 2;
                if (addon_row == row && !a[i].width)
                    bounded[i].width *= factor;
            }
        }
        float inline_width = 0;
        for (size_t i = 0; i < count; ++i)
            if (bounded[i].alignment <= CUI_INPUT_GROUP_INLINE_END)
                inline_width += bounded[i].width;
        paint_options.width = group_width - inline_width;
        if (paint_options.width <= metrics->padding_x * 2 + 1) {
            metrics->padding_x = fmaxf(0, (paint_options.width - 1) / 2);
        }
        a = bounded;
    }
    paint_options.masked = o.input.masked;
    paint_options.content_type = o.input.content_type;
    paint_options.format = o.input.format;
    paint_options.format_workspace = o.input.format_workspace;
    paint_options.clipboard = o.input.clipboard;
    paint_options.validate = o.input.validate;
    paint_options.validate_user = o.input.validate_user;
    paint_options.normalization = o.input.normalization;
    paint_options.matcher = o.input.matcher;
    cui_form_private_secure secure = {&t, state, &paint_options, &presentation};
    cui_input_group_result result = cui_form_private_input_group(
        ui, group, input, edit, state, a, count, o, handler, notifications,
        o.input.masked ? cui_form_private_secure_input : NULL, &secure,
        cui_input_viewport_id(input), presentation.style);
    if (result.error != CUI_FORM_OK)
        return result;
    bool focused = cui_focused(ui) == input;
    cui_color border = o.input.invalid || result.input.error != CUI_EDIT_OK ? t.danger
                       : focused                                            ? t.focus
                                                                            : t.border;
    float h = t.control_height;
    cui_begin_box(ui, group,
                  (cui_box){.width = o.width > 0 ? o.width : 280,
                            .radius = t.radius,
                            .border = border,
                            .border_width = focused ? 2 : 1,
                            .background = o.input.disabled ? t.background : t.surface,
                            .clip = true});
    for (unsigned side = 0; side < 2; side++) {
        cui_input_group_alignment align =
            side == 0 ? CUI_INPUT_GROUP_BLOCK_START : CUI_INPUT_GROUP_BLOCK_END;
        if (side == 1) {
            cui_begin_box(ui, group ^ UINT64_C(0x6138a725bd65061b),
                          (cui_box){.width = -1,
                                    .row = true,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .height = multiline ? 0 : h});
            cui_form_private_addons(ui, &t, a, count, o, CUI_INPUT_GROUP_INLINE_START,
                                    &presentation, theme->font_size, bound_width, scoped_geometry);
            cui_theme frameless = t;
            frameless.border = frameless.focus = frameless.surface = frameless.background =
                (cui_color){0};
            cui_input_state paint_state = {.behavior = state->behavior,
                                           .scroll_x = state->scroll_x};
            cui_input_private_paint(ui, input, &frameless, edit, &paint_state, paint_options,
                                    &presentation);
            state->scroll_x = paint_state.scroll_x;
            (void)cui_track_bounds(ui, cui_input_viewport_id(input), &state->viewport);
            cui_form_private_addons(ui, &t, a, count, o, CUI_INPUT_GROUP_INLINE_END, &presentation,
                                    theme->font_size, bound_width, scoped_geometry);
            cui_end_box(ui);
        }
        bool any = false;
        for (size_t i = 0; i < count; i++)
            any |= a[i].alignment == align;
        if (any) {
            cui_begin_box(ui, group ^ (UINT64_C(0x4871b368093d6ade) + side),
                          (cui_box){.width = -1, .row = true, .align_y = CUI_ALIGN_CENTER});
            cui_form_private_addons(ui, &t, a, count, o, align, &presentation, theme->font_size,
                                    bound_width, scoped_geometry);
            cui_end_box(ui);
        }
    }
    cui_end_box(ui);
    return result;
}

cui_input_group_result cui_input_group(cui_context *ui, cui_id group, cui_id input,
                                       const cui_theme *theme, cui_edit *edit,
                                       cui_input_group_state *state,
                                       const cui_input_group_addon *addons, size_t count,
                                       cui_input_group_options options) {
    return cui_form_private_styled_group(ui, group, input, theme, edit, state, addons, count,
                                         options, (cui_input_group_handler){0}, NULL, false);
}
cui_input_group_event_result cui_input_group_events(cui_context *ui, cui_id group, cui_id input,
                                                    const cui_theme *theme, cui_edit *edit,
                                                    cui_input_group_state *state,
                                                    const cui_input_group_addon *addons,
                                                    size_t count, cui_input_group_options options,
                                                    cui_input_group_handler handler) {
    cui_input_group_event_result result = {0};
    result.control = cui_form_private_styled_group(ui, group, input, theme, edit, state, addons,
                                                   count, options, handler, &result, false);
    return result;
}

cui_input_group_result cui_input_group_bounded_internal(
    cui_context *ui, cui_id group, cui_id input, const cui_theme *theme, cui_edit *edit,
    cui_input_group_state *state, const cui_input_group_addon *addons, size_t count,
    cui_input_group_options options, cui_component_text_handler text_handler) {
    cui_input_group_event_result observed = {0};
    return cui_form_private_styled_group(
        ui, group, input, theme, edit, state, addons, count, options,
        (cui_input_group_handler){.on_text = text_handler.callback, .user = text_handler.user},
        text_handler.callback ? &observed : NULL, true);
}
