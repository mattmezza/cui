/* SPDX-License-Identifier: MIT */
#include "../base/cui_number_input_internal.h"
#include "../base/cui_pagination_internal.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_choice.h"
#include "cui/cui_components.h"
#include "cui/cui_content.h"
#include "cui/cui_icon.h"
#include "cui/cui_number_events.h"
#include "cui_button_paint_internal.h"
#include "cui_control_width_internal.h"
#include "cui_input_private.h"
#include "cui_menu_paint_internal.h"
#include "cui_pagination_paint_internal.h"
#include "cui_rating_presentation_internal.h"
#include "cui_text_defaults_internal.h"
#include <math.h>
#include <stdio.h>
static void cui_numeric_paint_button(cui_context *ui, cui_id id, const cui_theme *t, cui_str text,
                                     bool disabled) {
    cui_begin_box(ui, id,
                  (cui_box){.height = t->control_height,
                            .padding = t->padding,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .radius = t->radius,
                            .background = disabled ? t->surface : t->primary,
                            .border = cui_focused(ui) == id ? t->focus : t->border,
                            .border_width = 1});
    cui_text(ui, text, t->font_size, disabled ? t->muted : t->on_primary);
    cui_end_box(ui);
}
bool cui_number_measure(cui_number_options options, float root_font_size,
                        cui_number_metrics *metrics) {
    if (!metrics || options.size < CUI_NUMBER_MEDIUM || options.size > CUI_NUMBER_CUSTOM)
        return false;
    cui_input_metrics input;
    if (!cui_input_measure((cui_input_options){.size = (cui_input_size)options.size,
                                               .custom_size = options.custom_size,
                                               .density = options.density,
                                               .design_size = options.design_size},
                           root_font_size, &input))
        return false;
    float d = options.density > 0 ? options.density : root_font_size / 16;
    float width = options.size == CUI_NUMBER_XSMALL || options.size == CUI_NUMBER_SMALL ? 24 : 32;
    float icon = options.size == CUI_NUMBER_XSMALL  ? 12
                 : options.size == CUI_NUMBER_SMALL ? 14
                 : options.size == CUI_NUMBER_LARGE ? 24
                                                    : 16;
    if (options.design_size != CUI_DESIGN_INHERIT) {
        width = input.height / d;
        icon = input.font_size / d;
    } else if (options.size == CUI_NUMBER_CUSTOM) {
        width = options.custom_size / d;
        icon = options.custom_size / d;
    }
    *metrics =
        (cui_number_metrics){input.height,    input.font_size, input.line_height, input.padding_x,
                             input.padding_y, width * d,       icon * d};
    return true;
}

enum { CUI_NUMBER_DEFAULT_WIDTH = 200 };

static float cui_number_automatic_width(cui_design_size size, const cui_number_metrics *metrics,
                                        float sides, float border) {
    if (size == CUI_DESIGN_INHERIT)
        return CUI_NUMBER_DEFAULT_WIDTH;
    return fmaxf(CUI_NUMBER_DEFAULT_WIDTH,
                 sides + 2 * (metrics->padding_x + border) + 4 * metrics->font_size);
}

bool cui_number_preferred_width(const cui_theme *theme, cui_design_size size, float *width) {
    cui_number_metrics metrics;
    const cui_number_options options = {.design_size = size};
    if (!cui_number_measure(options, theme->font_size, &metrics))
        return false;
    *width = cui_number_automatic_width(size, &metrics, 2 * metrics.step_width, 1);
    return true;
}

static cui_input_presentation cui_number_input_type(cui_context *ui, const cui_theme *theme,
                                                    cui_input_options field,
                                                    cui_number_metrics metrics,
                                                    cui_text_defaults_v2 defaults) {
    cui_input_presentation type = {.metrics = {.height = metrics.height,
                                               .font_size = metrics.font_size,
                                               .line_height = metrics.line_height,
                                               .padding_x = metrics.padding_x,
                                               .padding_y = metrics.padding_y},
                                   .foreground = theme->text};
    cui_input_private_apply_typography(ui, field, defaults, &type);
    return type;
}

bool cui_number_preferred_height(cui_context *ui, const cui_theme *theme,
                                 cui_number_options options, cui_text_defaults_v2 defaults,
                                 float *height) {
    cui_number_metrics metrics;
    if (!cui_number_measure(options, theme->font_size, &metrics))
        return false;
    const cui_input_options field = {.size = (cui_input_size)options.size,
                                     .design_size = options.design_size};
    *height = cui_number_input_type(ui, theme, field, metrics, defaults).metrics.height;
    return true;
}

static void cui_number_step_paint(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_number_metrics metrics, bool increment, bool disabled,
                                  float height, float radius) {
    cui_color background = {0};
    if (!disabled && (cui_hovered(ui, id) || cui_pressed(ui, id))) {
        background = theme->input;
        background.a = (uint8_t)lroundf(background.a * (cui_pressed(ui, id) ? .6f : .4f));
    }
    cui_begin_box(
        ui, id,
        (cui_box){.width = metrics.step_width,
                  .height = height,
                  .fixed_height = true,
                  .align_x = CUI_ALIGN_CENTER,
                  .align_y = CUI_ALIGN_CENTER,
                  .background = background,
                  .custom_corners = true,
                  .corner_radii =
                      increment ? (cui_corner_radii){.top_right = radius, .bottom_right = radius}
                                : (cui_corner_radii){.top_left = radius, .bottom_left = radius}});
    cui_color color = theme->secondary_foreground;
    cui_icon_named(ui, id ^ UINT64_C(0xf753713882a65049), theme,
                   increment ? cui_string("plus") : cui_string("minus"),
                   (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                      .custom_size = metrics.icon_size,
                                      .custom_color = true,
                                      .color = color});
    cui_end_box(ui);
}
static void cui_number_adornment(cui_context *ui, cui_str text, const cui_input_presentation *type,
                                 float width, bool squeeze) {
    if (!text.length)
        return;
    if (squeeze) {
        cui_begin_box(ui, 0, (cui_box){.width = width, .fixed_width = true, .clip = true});
        cui_text_line(ui, text, type->metrics.font_size, type->foreground,
                      type->metrics.line_height, type->style);
        cui_end_box(ui);
        return;
    }
    cui_text_ex(ui, text, type->metrics.font_size, type->foreground, type->metrics.line_height,
                type->style);
}
static cui_number_result cui_number_input_common(cui_context *ui, cui_id id, const cui_theme *t,
                                                 cui_str name, cui_number_state *s, double *value,
                                                 cui_number_options o,
                                                 const cui_number_event_handler *handler,
                                                 size_t *change_count) {
    cui_number_metrics metrics;
    if (!ui || !id || !t || !cui_number_input_valid(s, value, o) ||
        !cui_number_measure(o, t->font_size, &metrics) || !isfinite(o.width) ||
        (o.prefix.length && !o.prefix.data) || (o.suffix.length && !o.suffix.data) ||
        (o.placeholder.length && !o.placeholder.data))
        return (cui_number_result){.invalid = true, .error = CUI_EDIT_INVALID_ARGUMENT};
    const float border = o.no_appearance ? 0 : 1;
    float width = o.width ? o.width : CUI_NUMBER_DEFAULT_WIDTH;
    const bool allocated = o.width == -1 && cui_core_query_column_inner_width(ui, &width);
    if ((allocated || o.width > 0) && width <= 2 * border) {
        /* This allocation leaves no edit surface. Suppress stale input for its
         * previous hit regions, keep the draft, and let core retire focus. */
        s->was_focused = false;
        if (s->composition_owned) {
            /* The frame resource can already have been collected. */
            s->composition_stale = true;
            s->composition = NULL;
        } else if (s->composition && s->composition->active) {
            s->composition_stale = true;
            (void)cui_edit_composition_event(
                s->edit, s->composition, (cui_event){.type = CUI_EVENT_COMPOSITION_CANCEL}, false);
        }
        return (cui_number_result){.invalid = s->invalid};
    }
    cui_number_result result;
    if (handler) {
        cui_number_event_result notification =
            cui_base_number_input_events(ui, id, name, s, value, o, *handler);
        result = notification.control;
        *change_count = notification.change_count;
    } else
        result = cui_base_number_input(ui, id, name, s, value, o);
    bool editable = !o.disabled && !o.readonly;
    cui_input_options field = {.size = (cui_input_size)o.size,
                               .design_size = o.design_size,
                               .no_appearance = true,
                               .no_border = true,
                               .hide_focus_ring = true,
                               .disabled = o.disabled,
                               .readonly = o.readonly,
                               .invalid = s->invalid,
                               .placeholder = o.placeholder,
                               .text_align = CUI_ALIGN_CENTER};
    cui_input_presentation type =
        cui_number_input_type(ui, t, field, metrics, cui_get_text_defaults_v2(ui));
    const float font = type.metrics.font_size;
    float prefix = 0, suffix = 0;
    if (width > 0) {
        if (o.prefix.length)
            prefix = cui_measure_text_ex(ui, o.prefix, font, type.style).width;
        if (o.suffix.length)
            suffix = cui_measure_text_ex(ui, o.suffix, font, type.style).width;
    }
    const float sides = 2 * metrics.step_width + prefix + suffix;
    if (!o.width)
        width = cui_number_automatic_width(o.design_size, &metrics, sides, border);
    const float height = type.metrics.height;
    const float inner = fmaxf(0, height - 2 * border);
    float field_width = -1;
    bool squeeze = false;
    if (width > 0) {
        const float space = width - 2 * border;
        const float edit_min = fminf(space / 2, 2 * type.metrics.padding_x + font);
        const float side_space = space - edit_min;
        /* Fixed widths keep the named step geometry whenever it fits.
         * A responsive width also reserves a useful share for the draft. */
        squeeze = sides > (allocated ? side_space : space - 1);
        if (squeeze) {
            const float scale = side_space / sides;
            metrics.step_width *= scale;
            metrics.icon_size *= scale;
            prefix *= scale;
            suffix *= scale;
        }
        field_width = space - (squeeze ? side_space : sides);
        if (allocated || squeeze)
            type.metrics.padding_x = fminf(type.metrics.padding_x, field_width / 4);
    }
    cui_color frame_border = t->input;
    if (o.disabled)
        frame_border.a = (uint8_t)lroundf(frame_border.a * .5f);
    else if (s->invalid)
        frame_border = t->danger;
    else if (cui_focused(ui) == id && !o.hide_focus_ring)
        frame_border = t->focus;
    cui_color background = t->input_background;
    if (o.disabled) {
        background = t->input;
        background.a = (uint8_t)lroundf(background.a * .2f);
    }
    cui_begin_box(ui, cui_numeric_part_id(id, 0),
                  (cui_box){.width = width,
                            .height = height,
                            .fixed_width = allocated,
                            .fixed_height = true,
                            .row = true,
                            .padding = border,
                            .gap = 0,
                            .align_y = CUI_ALIGN_CENTER,
                            .radius = t->radius,
                            .clip = true,
                            .background = o.no_appearance ? (cui_color){0} : background,
                            .border = frame_border,
                            .border_width = border,
                            .custom_opacity = o.disabled,
                            .opacity = .5f});
    float radius = o.no_appearance ? t->radius : fmaxf(0, t->radius - 1);
    cui_number_step_paint(ui, cui_numeric_part_id(id, 1), t, metrics, false, !editable, inner,
                          radius);
    cui_number_adornment(ui, o.prefix, &type, prefix, squeeze);
    field.width = field_width;
    type.metrics.height = inner;
    cui_input_state input = {.behavior = {.composition = s->composition}, .scroll_x = s->scroll_x};
    cui_input_private_paint(ui, id, t, s->edit, &input, field, &type);
    s->scroll_x = input.scroll_x;
    cui_number_adornment(ui, o.suffix, &type, suffix, squeeze);
    cui_number_step_paint(ui, cui_numeric_part_id(id, 2), t, metrics, true, !editable, inner,
                          radius);
    cui_end_box(ui);
    return result;
}
cui_number_result cui_number_input(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                                   cui_number_state *state, double *value,
                                   cui_number_options options) {
    return cui_number_input_common(ui, id, theme, name, state, value, options, NULL, NULL);
}
cui_number_event_result cui_number_input_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                                cui_str name, cui_number_state *state,
                                                double *value, cui_number_options options,
                                                cui_number_event_handler handler) {
    cui_number_event_result result = {0};
    result.control = cui_number_input_common(ui, id, theme, name, state, value, options, &handler,
                                             &result.change_count);
    return result;
}
static bool cui_pagination_follow_anchor(const cui_prepaint_info *info, const void *payload,
                                         cui_prepaint_writer *writer) {
    const cui_rect *before = payload;
    cui_rect after = info->bounds;
    if (before->x != after.x || before->y != after.y || before->w != after.w ||
        before->h != after.h)
        cui_prepaint_request_frame(writer);
    return true;
}
typedef struct {
    const cui_theme *theme;
    const cui_design_metrics *metrics;
    cui_control_label_type type;
    float available_width, occupied;
    cui_id popup_trigger;
    bool row_open;
} cui_pagination_layout;
static void cui_pagination_paint_icon(cui_context *ui, cui_id id, const cui_theme *theme,
                                      const char *icon, float size, cui_color color) {
    cui_icon_named(
        ui, cui_numeric_part_id(id, 0), theme, cui_string(icon),
        (cui_icon_options){
            .size = CUI_ICON_CUSTOM, .custom_size = size, .custom_color = true, .color = color});
}
static void cui_pagination_paint_item(cui_context *ui, cui_pagination_layout *layout, cui_id id,
                                      cui_str label, bool disabled, bool current,
                                      const char *leading_icon, const char *trailing_icon) {
    const cui_theme *t = layout->theme;
    const cui_design_metrics *m = layout->metrics;
    cui_color text = disabled ? t->muted : t->text;
    if (!m) {
        if (id)
            cui_numeric_paint_button(ui, id, t, label, disabled || current);
        else
            cui_text(ui, label, t->font_size, text);
        return;
    }
    float width = m->control_height;
    float icon_size = fminf(m->indicator_size, m->control_height);
    bool has_icon = leading_icon || trailing_icon;
    if (label.length) {
        width = ceilf(cui_measure_text_ex(ui, label, layout->type.size, layout->type.style).width);
        if (id)
            width += 2 * ceilf(m->padding_x);
        if (has_icon)
            width += ceilf(icon_size) + ceilf(m->gap);
    }
    if (layout->available_width > 0) {
        float occupied = layout->occupied + ceilf(m->gap) + width;
        if (layout->row_open && occupied > layout->available_width) {
            cui_end_box(ui);
            layout->row_open = false;
        }
        if (!layout->row_open) {
            cui_begin_box(ui, 0,
                          (cui_box){.row = true, .gap = m->gap, .align_y = CUI_ALIGN_CENTER});
            layout->row_open = true;
            occupied = width;
        }
        layout->occupied = occupied;
    }
    if (id) {
        cui_interaction state = {0};
        if (!disabled && !current) {
            cui_set_cursor(ui, id, CUI_CURSOR_POINTER);
            state.hovered = cui_hovered(ui, id);
            state.pressed = cui_pressed(ui, id);
            state.focus_visible =
                cui_focused(ui) == id && cui_interaction_state(ui, id).focus_visible;
        }
        cui_button_style_paint paint = cui_button_default_paint(
            (cui_box){.row = has_icon,
                      .gap = has_icon ? m->gap : 0,
                      .width = width,
                      .height = m->control_height,
                      .fixed_width = true,
                      .fixed_height = true,
                      .align_x = CUI_ALIGN_CENTER,
                      .align_y = CUI_ALIGN_CENTER,
                      .radius = t->radius,
                      .border_width = 1},
            t,
            (cui_button_options){.variant = current ? CUI_BUTTON_OUTLINE : CUI_BUTTON_GHOST,
                                 .disabled = disabled,
                                 .open = id == layout->popup_trigger},
            state, NULL);
        cui_begin_box(ui, id, paint.root);
        text = paint.foreground;
    }
    if (id && id == layout->popup_trigger) {
        cui_rect anchor = cui_bounds(ui, id);
        cui_set_prepaint(ui, (cui_prepaint_options){.callback = cui_pagination_follow_anchor,
                                                    .payload = &anchor,
                                                    .payload_bytes = sizeof(anchor),
                                                    .command_budget = 1});
    }
    if (leading_icon)
        cui_pagination_paint_icon(ui, id, t, leading_icon, icon_size, text);
    if (label.length)
        cui_text_line(ui, label, layout->type.size, text, layout->type.line_height,
                      layout->type.style);
    if (trailing_icon)
        cui_pagination_paint_icon(ui, id, t, trailing_icon, icon_size, text);
    if (id)
        cui_end_box(ui);
}
enum { CUI_PAGINATION_MENU_MAX = 100 };
#define CUI_PAGINATION_MENU_RESOURCE UINT64_C(0xf570525ef9572f4f)
typedef struct {
    size_t first, last;
} cui_pagination_gap;
typedef struct {
    cui_menu_tree_state menu;
    cui_pagination_gap gap;
    size_t total, count, owner_page;
    unsigned side, budget;
    cui_menu_entry entries[CUI_PAGINATION_MENU_MAX];
    char labels[CUI_PAGINATION_MENU_MAX][32];
} cui_pagination_menu;

static void cui_pagination_gaps(size_t page, size_t total, unsigned budget,
                                cui_pagination_gap out[2]) {
    out[0] = out[1] = (cui_pagination_gap){0};
    cui_page_item items[CUI_PAGINATION_MAX_ITEMS];
    size_t count = cui_pagination_visible_items(page, total, budget, items);
    for (size_t i = 1; i + 1 < count; ++i) {
        if (!items[i].ellipsis)
            continue;
        size_t first = items[i - 1].page + 1, last = items[i + 1].page - 1;
        unsigned side = last < page ? 0 : 1;
        out[side] = (cui_pagination_gap){first, last};
    }
}
static cui_id cui_pagination_gap_id(cui_id id, unsigned side) {
    return cui_numeric_part_id(id, 5 + side);
}
static cui_id cui_pagination_popup_id(cui_id id, unsigned side) {
    return cui_numeric_part_id(id, 7 + side);
}
static cui_str cui_pagination_gap_name(const cui_pagination_labels *labels, unsigned side) {
    return side ? labels->later_pages : labels->earlier_pages;
}
static void cui_pagination_open_menu(cui_context *ui, cui_pagination_menu *state, cui_id id,
                                     unsigned side, cui_pagination_gap gap, cui_rect anchor) {
    cui_menu_tree_init(&state->menu, cui_pagination_popup_id(id, side));
    state->side = side;
    state->gap = gap;
    size_t first = gap.first, last = gap.last;
    if (last - first >= CUI_PAGINATION_MENU_MAX) {
        if (side)
            last = first + CUI_PAGINATION_MENU_MAX - 1;
        else
            first = last - CUI_PAGINATION_MENU_MAX + 1;
    }
    state->count = last - first + 1;
    for (size_t i = 0; i < state->count; ++i) {
        snprintf(state->labels[i], sizeof(state->labels[i]), "%zu", first + i);
        state->entries[i] =
            (cui_menu_entry){.id = cui_numeric_part_id(state->menu.overlay.id, 100 + (unsigned)i),
                             .label = cui_string(state->labels[i]),
                             .kind = CUI_MENU_ACTION};
    }
    state->menu.drag_scroll = true;
    cui_context_menu_open(ui, &state->menu, cui_pagination_gap_id(id, side), anchor);
}
static void cui_pagination_menu_activated(void *user, const cui_menu_command *event) {
    *(cui_menu_command *)user = *event;
}
static cui_pagination_menu *cui_pagination_reduce_menu(cui_context *ui, cui_id id, size_t page,
                                                       size_t total, cui_pagination_options options,
                                                       const cui_pagination_labels *labels,
                                                       cui_pagination_jump *jump) {
    if (!id || !cui_frame_sequence(ui))
        return NULL;
    size_t current = !total ? 0 : page > total ? total : page < 1 ? 1 : page;
    cui_pagination_gap gaps[2];
    cui_pagination_gaps(current, total, options.visible_pages, gaps);
    cui_pagination_menu *state = cui_resource_find(ui, id, CUI_PAGINATION_MENU_RESOURCE);
    bool interactive = !options.disabled && cui_frame_input_snapshot_ready(ui);
    if (state && state->menu.overlay.open &&
        (!interactive || page != state->owner_page || total != state->total ||
         options.visible_pages != state->budget))
        cui_overlay_close(ui, &state->menu.overlay);
    if (!interactive || (!gaps[0].first && !gaps[1].first))
        return state;

    size_t n;
    const cui_event *events = cui_frame_events(ui, &n);
    for (size_t e = 0; e < n; ++e) {
        if (cui_event_consumed(ui, e))
            continue;
        bool arrow = events[e].type == CUI_EVENT_KEY_DOWN &&
                     (events[e].key == CUI_KEY_DOWN || events[e].key == CUI_KEY_UP);
        cui_id activation = arrow ? cui_event_target(ui, e) : cui_event_activation(ui, e);
        unsigned side = activation == cui_pagination_gap_id(id, 1);
        if (!gaps[side].first || activation != cui_pagination_gap_id(id, side))
            continue;
        if (state && state->menu.overlay.open) {
            if (!arrow && side == state->side) {
                cui_overlay_close(ui, &state->menu.overlay);
                cui_consume_event(ui, e);
            }
            continue;
        }
        cui_rect anchor = cui_bounds(ui, activation);
        if (anchor.w <= 0 || anchor.h <= 0)
            continue;
        if (!state)
            state =
                cui_resource_get(ui, id, CUI_PAGINATION_MENU_RESOURCE, sizeof(*state), NULL, NULL);
        if (!state)
            return NULL;
        cui_pagination_open_menu(ui, state, id, side, gaps[side], anchor);
        state->owner_page = page;
        state->total = total;
        state->budget = options.visible_pages;
        cui_consume_event(ui, e);
        /* The Menu detects Up from the trigger and focuses the last row. */
        break;
    }
    if (state && state->menu.overlay.open) {
        cui_id action = 0;
        cui_menu_command command = {0};
        cui_base_menu_tree_events(
            ui, cui_pagination_gap_id(id, state->side),
            cui_pagination_gap_name(labels, state->side), state->entries, state->count, &action,
            &state->menu, false, cui_frame_delta(ui), false,
            (cui_menu_command_handler){cui_pagination_menu_activated, &command});
        if (action && command.command == action &&
            (command.event.flags & CUI_COMPONENT_EVENT_HAS_INDEX)) {
            size_t first = state->side ? state->gap.first : state->gap.last - (state->count - 1);
            for (size_t i = 0; i < state->count; ++i)
                if (state->entries[i].id == action)
                    *jump = (cui_pagination_jump){first + i, command.event.event_index};
        }
    }
    return state;
}
static void cui_pagination_paint_menu(cui_context *ui, cui_id id, const cui_theme *theme,
                                      cui_pagination_menu *state, cui_rect viewport,
                                      const cui_pagination_labels *labels) {
    if (!state || !state->menu.overlay.open)
        return;
    cui_id trigger = cui_pagination_gap_id(id, state->side);
    cui_rect anchor = cui_bounds(ui, trigger);
    cui_menu_tree_options options = {.popup = {.viewport = viewport, .side = CUI_POPUP_BELOW},
                                     .size = CUI_MENU_SMALL,
                                     .max_height = 240};
    const float labels_width =
        cui_choice_menu_label_width_internal(ui, theme, options, state->entries, state->count);
    options.popup.width = fmaxf(88, labels_width + 12);
    cui_menu_popup_paint(ui, theme, cui_pagination_gap_name(labels, state->side), state->entries,
                         state->count, &state->menu, anchor, options);
}
typedef struct {
    cui_id trigger;
    cui_hover_state hover;
} cui_pagination_tooltip_state;

static bool cui_pagination_tooltip_input(cui_context *ui, cui_id trigger, bool *moved) {
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = count; i > 0; --i) {
        const cui_event *event = &events[i - 1];
        switch (event->type) {
        case CUI_EVENT_POINTER_MOVE:
            *moved = (event->pointer_type == CUI_POINTER_MOUSE ||
                      event->pointer_type == CUI_POINTER_PEN) &&
                     cui_event_hovered(ui, i - 1, trigger);
            return *moved;
        case CUI_EVENT_POINTER_DOWN:
        case CUI_EVENT_POINTER_UP:
        case CUI_EVENT_POINTER_LEAVE:
        case CUI_EVENT_CANCEL:
        case CUI_EVENT_SCROLL:
        case CUI_EVENT_GESTURE:
        case CUI_EVENT_KEY_DOWN:
        case CUI_EVENT_ACCESSIBILITY_ACTION:
            return false;
        default:
            break;
        }
    }
    return true;
}

static void cui_pagination_paint_tooltip(cui_context *ui, cui_id id, const cui_theme *theme,
                                         size_t page, size_t total, cui_rect viewport,
                                         const cui_pagination_labels *labels) {
    if (!isfinite(viewport.x) || !isfinite(viewport.y) || !isfinite(viewport.w) ||
        !isfinite(viewport.h) || viewport.w <= 0 || viewport.h <= 0 ||
        !cui_frame_input_snapshot_ready(ui))
        return;
    cui_id previous = cui_numeric_part_id(id, 2), next = cui_numeric_part_id(id, 3);
    bool previous_hovered = page > 1 && cui_hovered(ui, previous);
    bool next_hovered = page < total && cui_hovered(ui, next);
    if (!previous_hovered && !next_hovered)
        return;
    cui_id trigger = previous_hovered ? previous : next;
    bool moved = false;
    if (cui_pressed(ui, trigger) || !cui_pagination_tooltip_input(ui, trigger, &moved))
        return;

    const cui_id resource = UINT64_C(0x697b02c76a514cf1);
    cui_pagination_tooltip_state *state = cui_resource_find(ui, id, resource);
    if (!state && moved)
        state = cui_resource_get(ui, id, resource, sizeof(*state), NULL, NULL);
    if (!state)
        return;
    bool entered = state->trigger != trigger;
    if (entered) {
        if (!moved) {
            *state = (cui_pagination_tooltip_state){0};
            return;
        }
        *state = (cui_pagination_tooltip_state){.trigger = trigger};
    }
    cui_str text = previous_hovered ? labels->previous : labels->next;
    float width = cui_measure_text(ui, text, theme->font_size).width + 2 * theme->padding;
    cui_tooltip(ui, cui_numeric_part_id(id, previous_hovered ? 7 : 8), theme, &state->hover, text,
                (cui_hover_options){.trigger = trigger,
                                    .viewport = viewport,
                                    .side = CUI_POPUP_BELOW,
                                    .width = width,
                                    .gap = theme->gap,
                                    .dt = entered ? 0 : cui_frame_delta(ui),
                                    .open_delay = .4f});
}

static bool cui_pagination_common(cui_context *ui, cui_id id, const cui_theme *t, size_t *page,
                                  size_t total, cui_pagination_options options, bool legacy,
                                  float width, const cui_pagination_event_handler *handler,
                                  size_t *change_count) {
    float custom_size = options.custom_size;
    if (!t || !page || !isfinite(options.available_width) || options.available_width < 0 ||
        options.design_size < CUI_DESIGN_INHERIT || options.design_size > CUI_DESIGN_9XL ||
        !isfinite(custom_size) ||
        (custom_size != 0 && (custom_size < CUI_PAGINATION_MIN_CUSTOM_SIZE ||
                              custom_size > CUI_PAGINATION_MAX_CUSTOM_SIZE)))
        return false;
    cui_design_metrics metrics = {.font_size = t->font_size,
                                  .control_height = t->control_height,
                                  .padding_x = t->padding,
                                  .gap = t->gap,
                                  .indicator_size = t->font_size};
    cui_design_size size = options.design_size;
    float density = t->font_size / 16;
    if (custom_size > 0) {
        size = CUI_DESIGN_BASE;
        /* BASE is 32 logical pixels high at density 1. */
        density = custom_size / 32;
    }
    if (size != CUI_DESIGN_INHERIT && !cui_design_measure(size, density, &metrics))
        return false;
    bool icon = options.icon_only, disabled = options.disabled;
    bool ends = cui_pagination_has_end_buttons(options);
    bool chevrons = icon || options.navigation == CUI_PAGINATION_NAV_CHEVRONS;
    cui_pagination_labels labels = cui_pagination_resolve_labels(options.labels);
    cui_rect viewport = options.ellipsis_viewport;
    bool menus = !icon && !options.compact && (viewport.w != 0 || viewport.h != 0);
    if (menus && (!isfinite(viewport.x) || !isfinite(viewport.y) || !isfinite(viewport.w) ||
                  !isfinite(viewport.h) || viewport.w <= 0 || viewport.h <= 8))
        return false;
    cui_pagination_jump jump = {0};
    cui_pagination_menu *menu =
        menus ? cui_pagination_reduce_menu(ui, id, *page, total, options, &labels, &jump) : NULL;
    bool changed;
    if (handler) {
        cui_numeric_selection_event_result result =
            cui_base_pagination_observe_internal(ui, id, page, total, options, jump, *handler);
        changed = result.control;
        *change_count = result.change_count;
    } else
        changed = cui_base_pagination_reduce_internal(ui, id, page, total, options, jump);
    cui_pagination_gap gaps[2] = {0};
    if (menus)
        cui_pagination_gaps(*page, total, options.visible_pages, gaps);
    if (menu) {
        if (*page != menu->owner_page && menu->menu.overlay.open)
            cui_overlay_close(ui, &menu->menu.overlay);
        if (!gaps[menu->side].first && cui_focused(ui) == cui_pagination_gap_id(id, menu->side))
            cui_focus_restore(ui, cui_numeric_part_id(id, menu->side ? 3 : 2));
    }
    bool wrap = options.available_width > 0;
    cui_control_label_type label_type = {.size = metrics.font_size};
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (!legacy && !icon && (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR)) {
        label_type = cui_control_label_typography(ui, defaults, metrics.font_size, 0,
                                                  size == CUI_DESIGN_INHERIT);
        const float line = cui_control_label_line_extent(ui, label_type);
        if (line > metrics.control_height) {
            if (custom_size > 0)
                label_type.line_height = metrics.control_height;
            else
                metrics.control_height = line;
        }
    }
    cui_pagination_layout layout = {.theme = t,
                                    .metrics = legacy ? NULL : &metrics,
                                    .type = label_type,
                                    .available_width = options.available_width,
                                    .popup_trigger = menu && menu->menu.overlay.open
                                                         ? cui_pagination_gap_id(id, menu->side)
                                                         : 0};
    cui_begin_box(ui, id,
                  (cui_box){.row = !wrap,
                            .width = width,
                            .gap = metrics.gap,
                            .align_y = CUI_ALIGN_CENTER,
                            .clip = width > 0});
    if (width > 0)
        cui_core_clip_semantic_descendants(ui, id, false);
    if (ends)
        cui_pagination_paint_item(ui, &layout, cui_numeric_part_id(id, 1), labels.first,
                                  disabled || *page <= 1, false, NULL, NULL);
    cui_pagination_paint_item(ui, &layout, cui_numeric_part_id(id, 2),
                              icon ? (cui_str){0} : labels.previous, disabled || *page <= 1, false,
                              chevrons ? "chevron-left" : NULL, NULL);
    if (!icon && options.compact) {
        char label[64];
        snprintf(label, sizeof(label), "%zu / %zu", *page, total);
        cui_pagination_paint_item(ui, &layout, 0, cui_string(label), false, false, NULL, NULL);
    } else if (!icon) {
        cui_page_item items[CUI_PAGINATION_MAX_ITEMS];
        size_t n = cui_pagination_visible_items(*page, total, options.visible_pages, items);
        for (size_t i = 0; i < n; ++i) {
            if (items[i].ellipsis && menus) {
                unsigned side = items[i + 1].page > *page;
                cui_id trigger = cui_pagination_gap_id(id, side);
                bool open = menu && menu->side == side && menu->menu.overlay.open;
                cui_interact(ui, trigger, CUI_ROLE_BUTTON, cui_pagination_gap_name(&labels, side),
                             disabled, open, 0);
                cui_set_semantic_details(
                    ui, trigger,
                    (cui_semantic_details){.parent = id,
                                           .expanded = open,
                                           .controls = cui_pagination_popup_id(id, side)});
                cui_pagination_paint_item(ui, &layout, trigger, (cui_str){0}, disabled, false,
                                          "ellipsis", NULL);
            } else if (items[i].ellipsis)
                cui_pagination_paint_item(ui, &layout, 0, cui_string("..."), true, false, NULL,
                                          NULL);
            else {
                char label[32];
                snprintf(label, sizeof(label), "%zu", items[i].page);
                cui_pagination_paint_item(ui, &layout, cui_numeric_part_id(id, 10 + (unsigned)i),
                                          cui_string(label), disabled, items[i].page == *page, NULL,
                                          NULL);
            }
        }
    }
    cui_pagination_paint_item(
        ui, &layout, cui_numeric_part_id(id, 3), icon ? (cui_str){0} : labels.next,
        disabled || !total || *page >= total, false, NULL, chevrons ? "chevron-right" : NULL);
    if (ends)
        cui_pagination_paint_item(ui, &layout, cui_numeric_part_id(id, 4), labels.last,
                                  disabled || !total || *page >= total, false, NULL, NULL);
    if (layout.row_open)
        cui_end_box(ui);
    cui_end_box(ui);
    cui_pagination_paint_menu(ui, id, t, menu, viewport, &labels);
    if (chevrons && !disabled && (!menu || !menu->menu.overlay.open))
        cui_pagination_paint_tooltip(ui, id, t, *page, total, options.tooltip_viewport, &labels);
    return changed;
}
bool cui_pagination(cui_context *ui, cui_id id, const cui_theme *theme, size_t *page, size_t total,
                    bool compact, bool disabled) {
    return cui_pagination_common(ui, id, theme, page, total,
                                 (cui_pagination_options){.compact = compact, .disabled = disabled},
                                 true, 0, NULL, NULL);
}
bool cui_pagination_ex(cui_context *ui, cui_id id, const cui_theme *theme, size_t *page,
                       size_t total, cui_pagination_options options) {
    return cui_pagination_common(ui, id, theme, page, total, options, false, 0, NULL, NULL);
}
bool cui_pagination_in_width(cui_context *ui, cui_id id, const cui_theme *theme, size_t *page,
                             size_t total, cui_pagination_options options, float width) {
    options.available_width =
        options.available_width > 0 ? fminf(options.available_width, width) : width;
    return cui_pagination_common(ui, id, theme, page, total, options, false, width, NULL, NULL);
}
cui_numeric_selection_event_result cui_pagination_events(cui_context *ui, cui_id id,
                                                         const cui_theme *theme, size_t *page,
                                                         size_t total, bool compact, bool disabled,
                                                         cui_pagination_event_handler handler) {
    cui_numeric_selection_event_result result = {0};
    result.control =
        cui_pagination_common(ui, id, theme, page, total,
                              (cui_pagination_options){.compact = compact, .disabled = disabled},
                              true, 0, &handler, &result.change_count);
    return result;
}
cui_numeric_selection_event_result cui_pagination_events_ex(cui_context *ui, cui_id id,
                                                            const cui_theme *theme, size_t *page,
                                                            size_t total,
                                                            cui_pagination_options options,
                                                            cui_pagination_event_handler handler) {
    cui_numeric_selection_event_result result = {0};
    result.control = cui_pagination_common(ui, id, theme, page, total, options, false, 0, &handler,
                                           &result.change_count);
    return result;
}
typedef struct {
    cui_icon_state outline, fill;
    unsigned hovered_slot;
    bool initialized;
} cui_rating_icons;
static void cui_rating_icons_collect(void *payload) {
    cui_rating_icons *icons = payload;
    cui_icon_state_collect(&icons->outline);
    cui_icon_state_collect(&icons->fill);
}
static void cui_rating_icons_destroy(void *payload) {
    cui_rating_icons *icons = payload;
    cui_icon_state_destroy(&icons->outline);
    cui_icon_state_destroy(&icons->fill);
}
static cui_rating_icons *cui_rating_icons_get(cui_context *ui, cui_id id) {
    cui_rating_icons *icons = cui_resource_get(ui, id, UINT64_C(0x929f4a4758cf0103), sizeof(*icons),
                                               cui_rating_icons_collect, cui_rating_icons_destroy);
    if (!icons)
        return NULL;
    if (!icons->initialized) {
        const char *outline = "<svg width='24' height='24' viewBox='0 0 24 24' "
                              "xmlns='http://www.w3.org/2000/svg'><path d='M12 2 L15 8.2 L22 9.2 "
                              "L17 14 L18.2 21 L12 17.7 L5.8 21 L7 14 L2 9.2 L9 8.2 Z' fill='none' "
                              "stroke='white' stroke-width='1.6' stroke-linejoin='round'/></svg>";
        const char *fill =
            "<svg width='24' height='24' viewBox='0 0 24 24' "
            "xmlns='http://www.w3.org/2000/svg'><path d='M12 2 L15 8.2 L22 9.2 L17 14 L18.2 21 L12 "
            "17.7 L5.8 21 L7 14 L2 9.2 L9 8.2 Z' fill='white'/></svg>";
        if (!cui_icon_set_data(&icons->outline, cui_string(outline)) ||
            !cui_icon_set_data(&icons->fill, cui_string(fill)))
            return NULL;
        icons->initialized = true;
    }
    return icons;
}
static cui_bitmap cui_rating_mask(cui_icon_state *custom, cui_icon_state *fallback, float size) {
    if (custom && cui_icon_prepare(custom, size, size, cui_icon_identity()) == CUI_ICON_OK) {
        cui_bitmap mask = cui_icon_state_bitmap(custom);
        if (cui_bitmap_valid(mask))
            return mask;
    }
    if (cui_icon_prepare(fallback, size, size, cui_icon_identity()) == CUI_ICON_OK)
        return cui_icon_state_bitmap(fallback);
    return (cui_bitmap){0};
}
static unsigned cui_rating_hover_slot(cui_context *ui, cui_id id, unsigned maximum,
                                      unsigned previous) {
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = count; i > 0; --i) {
        const cui_event *event = &events[i - 1];
        switch (event->type) {
        case CUI_EVENT_POINTER_MOVE:
            if (event->pointer_type == CUI_POINTER_TOUCH || !cui_hovered(ui, id))
                return 0;
            for (unsigned slot = 1; slot <= maximum; ++slot) {
                cui_id part = cui_numeric_part_id(id, 9 + slot);
                if (cui_hovered(ui, part) && cui_event_hovered(ui, i - 1, part))
                    return slot;
            }
            return 0;
        case CUI_EVENT_POINTER_DOWN:
        case CUI_EVENT_POINTER_UP:
        case CUI_EVENT_POINTER_LEAVE:
        case CUI_EVENT_CANCEL:
        case CUI_EVENT_SCROLL:
        case CUI_EVENT_GESTURE:
        case CUI_EVENT_KEY_DOWN:
        case CUI_EVENT_ACCESSIBILITY_ACTION:
            return 0;
        default:
            break;
        }
    }
    return previous && previous <= maximum && cui_hovered(ui, cui_numeric_part_id(id, 9 + previous))
               ? previous
               : 0;
}
typedef struct {
    cui_design_metrics metrics;
    unsigned marks;
    float width, padding, gap;
} cui_rating_geometry;

static bool cui_rating_resolve_geometry(const cui_theme *theme, cui_rating_options options,
                                        cui_design_size size, bool presented,
                                        cui_rating_geometry *geometry) {
    if (!theme)
        return false;
    const bool named_size = size != CUI_DESIGN_INHERIT;
    cui_design_metrics metrics = {.font_size = theme->font_size,
                                  .control_height = theme->control_height,
                                  .padding_x = theme->padding,
                                  .gap = theme->gap,
                                  .indicator_size = theme->font_size * 1.3f};
    if (named_size && !cui_design_measure(size, theme->font_size / 16, &metrics))
        return false;
    unsigned marks = options.maximum ? options.maximum : 5;
    if (marks > 100)
        marks = 100;
    const float default_slot = named_size ? metrics.control_height : 36;
    const float width =
        isfinite(options.width) && options.width > 0 ? options.width : marks * default_slot;
    const float padding = presented ? fminf(metrics.padding_x, width / 8) : metrics.padding_x;
    const float gap = presented ? fminf(metrics.gap, width / (3 * marks)) : metrics.gap;
    *geometry = (cui_rating_geometry){metrics, marks, width, padding, gap};
    return true;
}

bool cui_rating_preferred_width(cui_context *ui, const cui_theme *theme, cui_rating_options options,
                                cui_design_size size, float *width) {
    cui_rating_geometry geometry;
    if (!width || !cui_rating_resolve_geometry(theme, options, size, false, &geometry))
        return false;
    float total = geometry.width;
    if (options.clearable) {
        const cui_design_metrics metrics = geometry.metrics;
        float label_width;
        if (!(metrics.padding_x >= 0 && metrics.padding_x <= UINT16_MAX && metrics.gap >= 0 &&
              metrics.gap <= UINT16_MAX) ||
            !cui_core_preferred_text_width(ui, cui_string("Clear"), metrics.font_size, 0,
                                           (cui_text_style){0}, &label_width))
            return false;
        total += truncf(metrics.gap) + 2 * truncf(metrics.padding_x) + label_width;
    }
    *width = total;
    return true;
}

bool cui_rating_preferred_height(const cui_theme *theme, cui_rating_options options,
                                 cui_design_size size, bool presented, float *height) {
    cui_rating_geometry geometry;
    if (!cui_rating_resolve_geometry(theme, options, size, presented, &geometry))
        return false;
    const float padding = geometry.padding;
    const float inset = isfinite(padding) ? truncf(fminf(fmaxf(padding, 0), UINT16_MAX)) : 0;
    *height = geometry.metrics.control_height + 2 * inset;
    return isfinite(*height) && *height > 0;
}

static bool cui_rating_common(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                              float *value, cui_rating_options o, cui_design_size size,
                              const cui_rating_presentation *presentation,
                              const cui_rating_event_handler *handler, size_t *change_count) {
    if (!ui || !t || !value)
        return false;
    cui_rating_selection selection =
        presentation ? presentation->selection : CUI_RATING_SELECT_VALUE;
    cui_rating_geometry geometry;
    if ((selection != CUI_RATING_SELECT_VALUE && selection != CUI_RATING_STEP_DOWN_FILLED) ||
        !cui_rating_resolve_geometry(t, o, size, presentation != NULL, &geometry))
        return false;
    bool changed;
    if (handler) {
        cui_numeric_selection_event_result result =
            cui_base_rating_events_ex(ui, id, name, value, o, selection, *handler);
        changed = result.control;
        *change_count = result.change_count;
    } else
        changed = cui_base_rating_ex(ui, id, name, value, o, selection);
    const cui_design_metrics metrics = geometry.metrics;
    const unsigned maximum = geometry.marks;
    const bool named_size = size != CUI_DESIGN_INHERIT;
    const float width = geometry.width;
    const float padding = geometry.padding, gap = geometry.gap;
    float slot = fmaxf(1, (width - padding * 2 - gap * (maximum - 1)) / maximum);
    bool focus = presentation && !o.disabled && cui_interaction_state(ui, id).focus_visible;
    cui_begin_box(ui, cui_numeric_part_id(id, 0),
                  (cui_box){.row = true,
                            .gap = named_size ? metrics.gap : t->gap,
                            .align_y = named_size ? CUI_ALIGN_CENTER : CUI_ALIGN_START});
    cui_begin_box(ui, id,
                  (cui_box){.row = true,
                            .width = width,
                            .padding = padding,
                            .gap = gap,
                            .radius = t->radius,
                            .background = t->surface,
                            .border = focus ? t->focus : (cui_color){0},
                            .border_width = focus ? 1 : 0});
    float side = fminf(slot, fminf(metrics.control_height, metrics.indicator_size));
    cui_rating_icons *icons = side > 0 ? cui_rating_icons_get(ui, id) : NULL;
    cui_bitmap outline = {0}, fill = {0};
    cui_color active = o.disabled ? t->muted : t->primary;
    cui_color inactive = active, preview = active;
    bool interactive = presentation && !o.disabled && !o.readonly;
    if (presentation && !o.disabled) {
        active = presentation->custom_fill ? presentation->fill : t->warning;
        inactive = presentation->custom_outline ? presentation->outline : t->muted;
        preview = presentation->custom_preview ? presentation->preview : active;
    }
    unsigned hovered = 0;
    if (icons) {
        outline = cui_rating_mask(presentation ? presentation->outline_icon : NULL, &icons->outline,
                                  side);
        fill = cui_rating_mask(presentation ? presentation->fill_icon : NULL, &icons->fill, side);
        if (interactive && presentation->hover_preview)
            hovered = cui_rating_hover_slot(ui, id, maximum, icons->hovered_slot);
        icons->hovered_slot = hovered;
    }
    for (unsigned i = 0; i < maximum; ++i) {
        cui_id part = cui_numeric_part_id(id, 10 + i);
        if (interactive)
            cui_set_cursor(ui, part, CUI_CURSOR_POINTER);
        cui_begin_box(ui, part,
                      (cui_box){.width = slot,
                                .height = metrics.control_height,
                                .align_x = CUI_ALIGN_CENTER,
                                .align_y = CUI_ALIGN_CENTER});
        cui_begin_box(ui, 0, (cui_box){.width = side, .height = side});
        float fraction = fmaxf(0, fminf(1, *value - (float)i));
        cui_color outline_tint = fraction >= 1 ? active : i < hovered ? preview : inactive;
        if (cui_bitmap_valid(outline))
            cui_set_bitmap_underlay(
                ui, (cui_underlay_layout){.bounds = {0, 0, side, side}},
                (cui_bitmap_paint){
                    .bitmap = outline, .opacity = 1, .custom_tint = true, .tint = outline_tint},
                (cui_corner_radii){0});
        if (fraction > 0 && cui_bitmap_valid(fill)) {
            cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){0, 0, side * fraction, side});
            cui_paint_bitmap(
                ui, 0,
                (cui_bitmap_paint){.bitmap = fill,
                                   .source = {0, 0, fill.width * fraction, fill.height},
                                   .opacity = 1,
                                   .custom_tint = true,
                                   .tint = active},
                (cui_box){.width = side * fraction, .height = side});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (o.clearable) {
        cui_theme clear_theme = *t;
        if (named_size) {
            clear_theme.control_height = metrics.control_height;
            clear_theme.font_size = metrics.font_size;
            clear_theme.padding = metrics.padding_x;
        }
        cui_numeric_paint_button(ui, cui_numeric_part_id(id, 1), &clear_theme, cui_string("Clear"),
                                 o.disabled || o.readonly);
    }
    cui_end_box(ui);
    return changed;
}
bool cui_rating_sized_internal(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                               float *value, cui_rating_options options, cui_design_size size) {
    return cui_rating_common(ui, id, theme, name, value, options, size, NULL, NULL, NULL);
}

bool cui_rating(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name, float *value,
                cui_rating_options options) {
    return cui_rating_sized_internal(ui, id, theme, name, value, options, CUI_DESIGN_INHERIT);
}
bool cui_rating_present(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                        float *value, cui_rating_options options,
                        cui_rating_presentation presentation) {
    return cui_rating_common(ui, id, theme, name, value, options, presentation.design_size,
                             &presentation, NULL, NULL);
}
cui_numeric_selection_event_result cui_rating_events(cui_context *ui, cui_id id,
                                                     const cui_theme *theme, cui_str name,
                                                     float *value, cui_rating_options options,
                                                     cui_rating_event_handler handler) {
    cui_numeric_selection_event_result result = {0};
    result.control = cui_rating_common(ui, id, theme, name, value, options, CUI_DESIGN_INHERIT,
                                       NULL, &handler, &result.change_count);
    return result;
}
cui_numeric_selection_event_result
cui_rating_present_events(cui_context *ui, cui_id id, const cui_theme *theme, cui_str name,
                          float *value, cui_rating_options options,
                          cui_rating_presentation presentation, cui_rating_event_handler handler) {
    cui_numeric_selection_event_result result = {0};
    result.control =
        cui_rating_common(ui, id, theme, name, value, options, presentation.design_size,
                          &presentation, &handler, &result.change_count);
    return result;
}
/* Private shared paint seam; not part of the public API. */
void cui_numeric_stepper_paint(cui_context *, cui_id, const cui_theme *, const cui_step *, size_t,
                               size_t, bool, bool);
void cui_numeric_stepper_paint(cui_context *ui, cui_id id, const cui_theme *t,
                               const cui_step *steps, size_t count, size_t current, bool vertical,
                               bool disabled) {
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const float font = defaults.font_size > 0 ? defaults.font_size : t->font_size;
    const cui_control_label_type detail =
        cui_control_label_typography(ui, defaults, font * .8f, 0, false);
    cui_begin_box(ui, id, (cui_box){.row = !vertical, .gap = t->gap});
    for (size_t i = 0; i < count; ++i) {
        bool selected = i == current;
        const char *status = selected                               ? "Current"
                             : steps[i].status == CUI_STEP_ERROR    ? "Error"
                             : steps[i].status == CUI_STEP_COMPLETE ? "Complete"
                                                                    : "Pending";
        cui_begin_box(ui, cui_numeric_part_id(id, 100 + (unsigned)i), (cui_box){.gap = t->gap});
        cui_button_paint(
            ui, cui_numeric_part_id(id, 1 + (unsigned)i), t, steps[i].title,
            (cui_button_options){.variant = selected ? CUI_BUTTON_PRIMARY : CUI_BUTTON_OUTLINE,
                                 .disabled = disabled || steps[i].disabled,
                                 .selected = selected});
        cui_text_ex(ui, cui_string(status), detail.size,
                    steps[i].status == CUI_STEP_ERROR ? t->danger : t->muted, detail.line_height,
                    detail.style);
        if (steps[i].description.length)
            cui_text_ex(ui, steps[i].description, detail.size, t->muted, detail.line_height,
                        detail.style);
        cui_end_box(ui);
    }
    cui_end_box(ui);
}
static bool cui_stepper_common(cui_context *ui, cui_id id, const cui_theme *t,
                               const cui_step *steps, size_t count, size_t *current, bool vertical,
                               bool disabled, const cui_stepper_event_handler *handler,
                               size_t *change_count) {
    if (!t || !current || (!steps && count) || count > 100)
        return false;
    bool changed;
    if (handler) {
        cui_numeric_selection_event_result result =
            cui_base_stepper_events(ui, id, steps, count, current, disabled, *handler);
        changed = result.control;
        *change_count = result.change_count;
    } else
        changed = cui_base_stepper(ui, id, steps, count, current, disabled);
    cui_numeric_stepper_paint(ui, id, t, steps, count, *current, vertical, disabled);
    return changed;
}
bool cui_stepper(cui_context *ui, cui_id id, const cui_theme *theme, const cui_step *steps,
                 size_t count, size_t *current, bool vertical, bool disabled) {
    return cui_stepper_common(ui, id, theme, steps, count, current, vertical, disabled, NULL, NULL);
}
cui_numeric_selection_event_result cui_stepper_events(cui_context *ui, cui_id id,
                                                      const cui_theme *theme, const cui_step *steps,
                                                      size_t count, size_t *current, bool vertical,
                                                      bool disabled,
                                                      cui_stepper_event_handler handler) {
    cui_numeric_selection_event_result result = {0};
    result.control = cui_stepper_common(ui, id, theme, steps, count, current, vertical, disabled,
                                        &handler, &result.change_count);
    return result;
}
