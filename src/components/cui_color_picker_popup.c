/* SPDX-License-Identifier: MIT */
#include "../base/cui_base_slider_model_internal.h"
#include "../base/cui_color_hsla_entry_internal.h"
#include "../core/cui_focus_entry_internal.h"
#include "../core/cui_scroll_focus_internal.h"
#include "cui/cui_choice.h"
#include "cui_button_paint_internal.h"
#include "cui_color_picker_popup_internal.h"
#include "cui_input_private.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static cui_id cui_color_popup_part(cui_id id, size_t part) {
    cui_id key = UINT64_C(0x7a9834713a2c2d17) + part * UINT64_C(0x9e3779b97f4a7c15);
    return id == key ? ~key : id ^ key;
}

static bool cui_color_popup_equal(cui_color_hsla_value selected, cui_color_hsla color) {
    cui_color_hsla current = selected.color;
    return selected.present && current.h == color.h && current.s == color.s &&
           current.l == color.l && current.a == color.a;
}

static void cui_color_popup_chip(cui_context *ui, void *user) {
    const cui_color *fill = user;
    cui_begin_box(ui, 0,
                  (cui_box){.width = 16,
                            .height = 16,
                            .radius = 4,
                            .background = *fill,
                            .border = {128, 128, 128, 192},
                            .border_width = 1});
    cui_end_box(ui);
}

static cui_str cui_color_popup_trigger_label(cui_str name, cui_str placeholder,
                                             cui_color_hsla_value value, bool round_bytes,
                                             char hex[10], cui_color *fill) {
    if (value.present && cui_color_hsla_entry_private_format(value.color, round_bytes, hex)) {
        if (fill)
            *fill = cui_color_hsla_entry_private_color(value.color, round_bytes);
        return cui_string(hex);
    }
    return placeholder.length ? placeholder : name;
}

bool cui_color_picker_popup_preferred_height(cui_context *ui, const cui_theme *theme, cui_str name,
                                             cui_color_hsla_value value,
                                             cui_color_picker_popup_options options,
                                             bool round_bytes, cui_text_defaults_v2 defaults,
                                             float *height) {
    char hex[10];
    const cui_str label =
        cui_color_popup_trigger_label(name, options.placeholder, value, round_bytes, hex, NULL);
    return cui_button_preferred_height(ui, theme, label, options.design_size, defaults, height);
}

static void cui_color_popup_trigger(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_str name, cui_color_hsla_value value,
                                    cui_color_picker_popup_options options, bool open,
                                    bool round_bytes) {
    char hex[10];
    cui_color fill = {0};
    const cui_str label =
        cui_color_popup_trigger_label(name, options.placeholder, value, round_bytes, hex, &fill);
    cui_button_paint(ui, id, theme, label,
                     (cui_button_options){.variant = CUI_BUTTON_OUTLINE,
                                          .disabled = options.disabled,
                                          .width = options.width,
                                          .design_size = options.design_size,
                                          .dropdown_caret = true,
                                          .open = open,
                                          .leading_content = cui_color_popup_chip,
                                          .leading_user = &fill});
}

static bool cui_color_popup_activation(cui_context *ui, size_t index,
                                       cui_component_event_metadata *target,
                                       cui_component_event_kind kind) {
    cui_activation_snapshot activation;
    return !cui_event_consumed(ui, index) &&
           cui_event_activation_snapshot(ui, index, &activation) &&
           cui_component_event_from_activation(target, kind, &activation);
}

static cui_color_picker_popup_open_event
cui_color_popup_dismissal(cui_context *ui, const cui_overlay *overlay, bool inline_popup) {
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        if (cui_event_consumed(ui, i))
            continue;
        const cui_event *e = &events[i];
        cui_color_picker_popup_open_event close = {0};
        cui_id target = cui_event_target(ui, i);
        if (inline_popup && cui_event_accepted_activation(ui, i) == overlay->trigger &&
            cui_color_popup_activation(ui, i, &close.event, CUI_COMPONENT_EVENT_LIFECYCLE)) {
            close.cause = CUI_COLOR_PICKER_POPUP_TRIGGER;
            (void)cui_consume_event(ui, i);
            return close;
        }
        cui_component_event_source source;
        if (target == overlay->id && e->type == CUI_EVENT_KEY_DOWN && e->key == CUI_KEY_ESCAPE &&
            !e->repeat) {
            close.cause = CUI_COLOR_PICKER_POPUP_ESCAPE;
            source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
        } else if (e->type == CUI_EVENT_POINTER_DOWN && e->pointer_button == CUI_POINTER_PRIMARY &&
                   (inline_popup ? target != overlay->trigger : target == overlay->id) &&
                   overlay->has_bounds && isfinite(e->x) && isfinite(e->y)) {
            cui_rect b = overlay->bounds;
            if (e->x >= b.x && e->x < b.x + b.w && e->y >= b.y && e->y < b.y + b.h)
                continue;
            close.cause = CUI_COLOR_PICKER_POPUP_OUTSIDE;
            close.has_pointer_down = true;
            close.pointer_down = (cui_pointer_activation_sample){e->x,
                                                                 e->y,
                                                                 e->modifiers,
                                                                 e->click_count,
                                                                 e->pointer_type,
                                                                 e->pointer_button,
                                                                 e->pointer_id,
                                                                 e->pointer_device};
            source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
        } else
            continue;
        (void)cui_component_event_init(&close.event, CUI_COMPONENT_EVENT_LIFECYCLE, overlay->id,
                                       source);
        (void)cui_component_event_set_frame_index(&close.event, cui_frame_sequence(ui), i);
        if (!inline_popup || close.cause != CUI_COLOR_PICKER_POPUP_OUTSIDE)
            (void)cui_consume_event(ui, i);
        return close;
    }
    return (cui_color_picker_popup_open_event){0};
}

typedef struct {
    cui_color_hsla_entry_state *entry;
    cui_color_hsla_entry_result entry_result;
    cui_color_picker_popup_commit_event commit;
    size_t end_index;
} cui_color_popup_text;

static void cui_color_popup_observe(void *user, const cui_component_text_event *event) {
    cui_color_popup_text *text = user;
    cui_color_hsla_value previous = text->entry->committed;
    cui_color_hsla_entry_observation observation = {text->entry, &text->entry_result};
    cui_color_hsla_entry_private_observe(&observation, event);
    if (text->entry_result.commit_count) {
        text->commit = (cui_color_picker_popup_commit_event){.event = event->event,
                                                             .cause = CUI_COLOR_PICKER_POPUP_HEX,
                                                             .swatch = SIZE_MAX,
                                                             .previous = previous,
                                                             .value = text->entry->committed};
        text->commit.event.kind = CUI_COMPONENT_EVENT_COMMIT;
        text->end_index = event->event.event_index + 1;
    }
}

typedef struct {
    cui_rect bounds;
    size_t columns;
    float cell, natural_height, tab_height, channel_height;
} cui_color_popup_geometry;

static cui_color_popup_geometry cui_color_popup_layout(cui_rect anchor, cui_rect viewport,
                                                       float text_height, size_t count, bool tabs,
                                                       bool hsla) {
    const float padding = 8, gap = 6;
    float width = fminf(viewport.w, fmaxf(282, anchor.w));
    float interior = width - 2 * padding;
    cui_color_popup_geometry geometry = {
        .columns = (size_t)fminf(6, fmaxf(1, floorf((interior + gap) / (30 + gap)))),
        .tab_height = tabs ? fmaxf(24, fminf(40, text_height)) : 0,
        .channel_height = fmaxf(28, fminf(40, text_height))};
    geometry.cell = fminf(40, (interior - (geometry.columns - 1) * gap) / geometry.columns);
    size_t rows = (count + geometry.columns - 1) / geometry.columns;
    geometry.natural_height =
        text_height + (tabs ? geometry.tab_height + gap : 0) +
        (hsla ? 4 * (geometry.channel_height + gap) : rows * (geometry.cell + gap));
    float height = fminf(viewport.h, geometry.natural_height + 2 * padding);
    geometry.bounds =
        cui_popup_place(anchor, (cui_size){width, height}, viewport, CUI_POPUP_BELOW, gap).bounds;
    return geometry;
}

static size_t cui_color_popup_swatch_slot(const cui_id *swatches, size_t count, cui_id id) {
    size_t i = 0;
    while (i < count && swatches[i] != id)
        ++i;
    return i;
}

static size_t cui_color_popup_swatch_step(size_t slot, size_t count, size_t columns, cui_key key) {
    switch (key) {
    case CUI_KEY_LEFT:
        return slot % columns ? slot - 1 : slot;
    case CUI_KEY_RIGHT:
        return slot + 1 < count && (slot + 1) % columns ? slot + 1 : slot;
    case CUI_KEY_UP:
        return slot >= columns ? slot - columns : slot;
    case CUI_KEY_DOWN:
        return slot + columns < count ? slot + columns : slot;
    case CUI_KEY_HOME:
        return 0;
    case CUI_KEY_END:
        return count - 1;
    default:
        return count;
    }
}

static cui_color_picker_popup_commit_event
cui_color_popup_swatch_input(cui_context *ui, const cui_id *swatches, size_t count, size_t columns,
                             cui_id *focus) {
    size_t events_count;
    const cui_event *events = cui_frame_events(ui, &events_count);
    size_t routed = count, cursor = count, space_press = count;
    for (size_t i = 0; i < events_count; ++i) {
        if (cui_event_consumed(ui, i))
            continue;
        const cui_event e = events[i];
        const bool keyboard = e.type == CUI_EVENT_KEY_DOWN || e.type == CUI_EVENT_KEY_UP;
        const size_t target = cui_color_popup_swatch_slot(swatches, count, cui_event_target(ui, i));
        if ((keyboard && (target != routed || e.key == CUI_KEY_TAB)) ||
            (e.type == CUI_EVENT_POINTER_DOWN && e.pointer_button == CUI_POINTER_PRIMARY) ||
            (e.type == CUI_EVENT_ACCESSIBILITY_ACTION &&
             (e.accessibility_action == CUI_ACCESSIBILITY_FOCUS ||
              e.accessibility_action == CUI_ACCESSIBILITY_ACTIVATE)) ||
            e.type == CUI_EVENT_CANCEL) {
            routed = cursor = count;
            space_press = count;
        }
        if (keyboard && (e.ime_composing || e.prefer_character_input))
            continue;
        if (e.type == CUI_EVENT_KEY_DOWN && target < count && !e.modifiers) {
            const size_t start = routed == target ? cursor : target;
            const size_t next = cui_color_popup_swatch_step(start, count, columns, e.key);
            if (next < count) {
                routed = target;
                cursor = next;
                if (next != start)
                    space_press = SIZE_MAX;
                (void)cui_consume_event(ui, i);
                continue;
            }
        }
        if (e.type == CUI_EVENT_KEY_DOWN && e.key == CUI_KEY_SPACE && !e.repeat && target < count)
            space_press = routed == target ? cursor : target;
        cui_color_picker_popup_commit_event commit = {0};
        if (!cui_color_popup_activation(ui, i, &commit.event, CUI_COMPONENT_EVENT_COMMIT))
            continue;
        size_t slot = cui_color_popup_swatch_slot(swatches, count, commit.event.target);
        if (slot == count)
            continue;
        if (keyboard && slot == routed) {
            const size_t pressed = space_press != count ? space_press : slot;
            if (e.key == CUI_KEY_SPACE && pressed != cursor) {
                (void)cui_cancel_event_activation(ui, i);
                (void)cui_consume_event(ui, i);
                continue;
            }
            slot = cursor;
            commit.event.target = swatches[slot];
        }
        commit.swatch = slot;
        commit.cause = CUI_COLOR_PICKER_POPUP_SWATCH;
        return commit;
    }
    if (routed < count && swatches[routed] == cui_focused(ui)) {
        if (cursor != routed || space_press == SIZE_MAX)
            cui_core_retarget_space_capture(ui, swatches[routed],
                                            space_press == cursor ? swatches[cursor] : 0);
        if (cursor != routed)
            *focus = swatches[cursor];
    }
    return (cui_color_picker_popup_commit_event){0};
}

static void cui_color_popup_reveal_swatch(cui_context *ui, cui_color_picker_popup_state *state,
                                          cui_color_popup_geometry geometry, const cui_id *swatches,
                                          size_t count, bool moved) {
    const float inner_height = geometry.bounds.h - 16;
    if (geometry.natural_height <= inner_height)
        return;
    const size_t slot = cui_color_popup_swatch_slot(swatches, count, cui_focused(ui));
    cui_rect previous;
    if (slot == count || (!moved && !cui_core_new_focus_bounds(
                                        ui, cui_color_popup_part(state->overlay.id, 1), &previous)))
        return;
    const size_t rows = (count + geometry.columns - 1) / geometry.columns;
    const float stride = geometry.cell + 6;
    const float top = geometry.natural_height - (rows - slot / geometry.columns) * stride + 6;
    state->scroll.y = fminf(top, fmaxf(state->scroll.y, top + geometry.cell - inner_height));
}

static cui_id cui_color_popup_tabs(cui_context *ui, cui_color_picker_popup_state *state,
                                   cui_choice_item items[2]) {
    cui_id owner = state->overlay.id;
    cui_id list = cui_color_popup_part(owner, 32);
    items[0] =
        (cui_choice_item){.id = cui_color_popup_part(owner, 33), .label = cui_string("Palette")};
    items[1] =
        (cui_choice_item){.id = cui_color_popup_part(owner, 34), .label = cui_string("HSLA")};
    cui_id selected = items[state->tab].id;
    cui_interact(ui, list, CUI_ROLE_TABLIST, cui_string("Color format"), false, false, 0);
    cui_base_tabs(ui, items, 2, &selected, (cui_tabs_options){0});
    if (selected != items[state->tab].id) {
        state->tab = selected == items[1].id ? CUI_COLOR_PICKER_HSLA : CUI_COLOR_PICKER_PALETTE;
        state->scroll = (cui_scroll_state){0};
        state->hovered_slot = 0;
        memset(state->channels, 0, sizeof state->channels);
    }
    for (size_t i = 0; i < 2; ++i) {
        bool active = items[i].id == selected;
        cui_set_semantic_details(
            ui, items[i].id,
            (cui_semantic_details){.parent = list,
                                   .pos_in_set = (unsigned)i + 1,
                                   .set_size = 2,
                                   .selected = active,
                                   .controls = active ? cui_color_popup_part(owner, 35 + i) : 0,
                                   .pointer_activatable = true,
                                   .cursor = CUI_CURSOR_POINTER});
        cui_set_tab_index(ui, items[i].id, -1);
    }
    cui_id body = cui_color_popup_part(owner, 35 + state->tab);
    cui_interact(ui, body, CUI_ROLE_TABPANEL, items[state->tab].label, false, false, 0);
    cui_set_semantic_details(ui, body, (cui_semantic_details){.labelled_by = selected});
    return body;
}

static float *cui_color_popup_axis(cui_color_hsla *color, unsigned axis) {
    switch (axis) {
    case CUI_COLOR_PICKER_HUE:
        return &color->h;
    case CUI_COLOR_PICKER_SATURATION:
        return &color->s;
    case CUI_COLOR_PICKER_LIGHTNESS:
        return &color->l;
    default:
        return &color->a;
    }
}

enum { CUI_COLOR_POPUP_RAMP_SIZE = 256 };
typedef struct {
    cui_color_hsla basis;
    uint64_t revision;
    cui_color pixels[CUI_COLOR_POPUP_RAMP_SIZE];
} cui_color_popup_ramp;

static cui_bitmap cui_color_popup_gradient(cui_context *ui, cui_id id, cui_color_hsla color,
                                           unsigned axis) {
    cui_color_popup_ramp *ramp =
        cui_resource_get(ui, id, UINT64_C(0x927425fa5043bcb3), sizeof *ramp, NULL, NULL);
    if (!ramp)
        return (cui_bitmap){0};
    if (axis == CUI_COLOR_PICKER_HUE)
        color = (cui_color_hsla){0, 1, .5f, 1};
    else if (axis != CUI_COLOR_PICKER_ALPHA)
        color.a = 1;
    float *value = cui_color_popup_axis(&color, axis);
    *value = 0;
    if (!ramp->revision ||
        !cui_color_popup_equal((cui_color_hsla_value){true, ramp->basis}, color)) {
        ramp->basis = color;
        for (unsigned x = 0; x < CUI_COLOR_POPUP_RAMP_SIZE; ++x) {
            *value = x / (float)(CUI_COLOR_POPUP_RAMP_SIZE - 1);
            (void)cui_color_hsla_to_color(color, &ramp->pixels[x]);
        }
        ramp->revision = cui_frame_sequence(ui);
    }
    return (cui_bitmap){(const unsigned char *)ramp->pixels, CUI_COLOR_POPUP_RAMP_SIZE, 1,
                        sizeof ramp->pixels, ramp->revision};
}

typedef struct {
    cui_color_hsla color;
    unsigned axis;
    cui_color_picker_channels_change change;
    const cui_theme *theme;
} cui_color_popup_channel_edit;

static void cui_color_popup_channel_update(void *user, const cui_slider_model_request_v1 *event) {
    if (event->phase != CUI_SLIDER_MODEL_UPDATE)
        return;
    cui_color_popup_channel_edit *edit = user;
    *cui_color_popup_axis(&edit->color, edit->axis) = (float)event->requested.end;
    cui_color_picker_channels_change *change = &edit->change;
    if (!change->applied_count || change->event.event_index <= event->event.event_index) {
        change->event = event->event;
        change->event.kind = CUI_COMPONENT_EVENT_CHANGE;
        change->input = event->input;
        change->last_channel = edit->axis;
    }
    change->channel_mask |= edit->axis;
    ++change->applied_count;
}

static void cui_color_popup_channel_paint(cui_context *ui, const cui_id ids[5],
                                          cui_slider_model_value_v1 paint,
                                          const cui_slider_model_options_v1 *options,
                                          const cui_base_slider_model_layout_v1 *layout,
                                          void *user) {
    (void)paint;
    (void)options;
    cui_color_popup_channel_edit *edit = user;
    float value = *cui_color_popup_axis(&edit->color, edit->axis);
    float travel = layout->length - layout->axis_inset * 2;
    float center = layout->cross_extent * .5f, radius = layout->track_extent * .5f;
    cui_id track = ids[CUI_SLIDER_MODEL_TRACK], thumb = ids[CUI_SLIDER_MODEL_END_THUMB];
    cui_bitmap gradient = cui_color_popup_gradient(ui, track, edit->color, edit->axis);
    cui_begin_absolute_box(
        ui, track, (cui_box){.background = edit->theme->input_background, .radius = radius},
        (cui_rect){layout->axis_inset, center - radius, travel, layout->track_extent});
    if (gradient.pixels)
        (void)cui_set_bitmap_underlay(
            ui, (cui_underlay_layout){.grow_width = true, .grow_height = true},
            (cui_bitmap_paint){.bitmap = gradient, .opacity = 1},
            (cui_corner_radii){radius, radius, radius, radius});
    cui_end_box(ui);
    float half = layout->thumb_extent * .5f;
    bool focused = cui_focused(ui) == thumb;
    cui_begin_absolute_box(ui, thumb,
                           (cui_box){.background = edit->theme->popover,
                                     .border = focused ? edit->theme->focus : edit->theme->text,
                                     .border_width = 2,
                                     .radius = half},
                           (cui_rect){layout->axis_inset + value * travel - half, center - half,
                                      layout->thumb_extent, layout->thumb_extent});
    cui_end_box(ui);
}

static void cui_color_popup_channels(cui_context *ui, const cui_theme *theme,
                                     cui_color_picker_popup_state *state, float width, float height,
                                     cui_color_picker_popup_result *result, bool round_bytes) {
    const char *names[] = {"Hue", "Saturation", "Lightness", "Alpha"};
    const char *short_names[] = {"H", "S", "L", "A"};
    bool wide = width >= 190;
    float label_width = wide ? 78 : width >= 80 ? 16 : 0;
    float track_width = width - label_width - (label_width ? 6 : 0) - (wide ? 37 : 0);
    cui_color_popup_channel_edit edit = {.theme = theme,
                                         .color = state->entry.preview.present
                                                      ? state->entry.preview.color
                                                      : (cui_color_hsla){0, 1, .5f, 1}};
    for (unsigned i = 0; i < 4; ++i) {
        edit.axis = 1u << i;
        cui_id id = cui_color_popup_part(state->overlay.id, 38 + i);
        cui_str name = cui_string(names[i]);
        cui_slider_model_state_v1 *slider = &state->channels[i];
        if (!slider->version)
            (void)cui_slider_model_state_init_v1(sizeof *slider, slider);
        float thumb = fminf(16, track_width * .5f);
        cui_base_slider_model_layout_v1 layout = {.version = 1,
                                                  .struct_size = sizeof layout,
                                                  .length = track_width,
                                                  .cross_extent = height,
                                                  .axis_inset = thumb * .5f,
                                                  .thumb_extent = thumb,
                                                  .track_extent = 10};
        cui_slider_model_options_v1 options = {.version = 1,
                                               .struct_size = sizeof options,
                                               .domain = {.maximum = 1, .step = .01},
                                               .name = name};
        cui_slider_model_presentation_internal presentation = {.root = {.width = track_width,
                                                                        .height = height,
                                                                        .fixed_width = true,
                                                                        .fixed_height = true},
                                                               .compose =
                                                                   cui_color_popup_channel_paint,
                                                               .user = &edit};
        cui_begin_box(
            ui, 0, (cui_box){.width = width, .row = true, .gap = 6, .align_y = CUI_ALIGN_CENTER});
        if (label_width) {
            cui_begin_box(ui, 0,
                          (cui_box){.width = label_width, .fixed_width = true, .clip = true});
            cui_text(ui, wide ? name : cui_string(short_names[i]), fminf(14, theme->font_size),
                     theme->popover_foreground);
            cui_end_box(ui);
        }
        (void)cui_base_slider_model_present_internal(
            ui, id,
            (cui_slider_model_value_v1){.end = *cui_color_popup_axis(&edit.color, edit.axis)},
            slider, &options, &layout,
            (cui_slider_model_handler_v1){cui_color_popup_channel_update, &edit}, &presentation);
        cui_set_tab_index(ui, cui_base_slider_model_part_id_v1(id, CUI_SLIDER_MODEL_END_THUMB),
                          (int)i + 1);
        if (wide) {
            char display[5];
            unsigned percent =
                (unsigned)lroundf(100 * *cui_color_popup_axis(&edit.color, edit.axis));
            snprintf(display, sizeof display, "%u%%", percent);
            cui_text(ui, cui_string(display), fminf(12, theme->font_size),
                     theme->popover_foreground);
        }
        cui_end_box(ui);
    }
    if (edit.change.applied_count) {
        edit.change.previous = state->entry.committed;
        result->outcome = cui_color_hsla_entry_private_replace(
            &state->entry, (cui_color_hsla_value){true, edit.color}, true, round_bytes);
        if (result->outcome == CUI_COLOR_HSLA_ENTRY_OK) {
            edit.change.value = state->entry.committed;
            result->channels = edit.change;
            for (unsigned i = 0; i < 4; ++i) {
                cui_id id = cui_color_popup_part(state->overlay.id, 38 + i);
                cui_update_semantic(
                    ui, cui_base_slider_model_part_id_v1(id, CUI_SLIDER_MODEL_END_THUMB), false,
                    *cui_color_popup_axis(&edit.color, 1u << i));
            }
        }
        cui_invalidate(ui);
    }
}

static void cui_color_popup_panel(cui_context *ui, const cui_theme *theme,
                                  cui_color_popup_geometry geometry,
                                  cui_color_picker_popup_state *state, cui_id hex,
                                  cui_input_options input, const cui_color_hsla *palette,
                                  const cui_id *swatches, size_t count, float preview_size,
                                  int16_t layer, cui_id body, const cui_choice_item tabs[2],
                                  cui_color_picker_popup_result *result, bool round_bytes) {
    const float padding = 8, gap = 6;
    cui_rect panel = geometry.bounds;
    cui_begin_portal(ui, state->overlay.id,
                     (cui_box){.padding = padding,
                               .gap = gap,
                               .clip = true,
                               .background = theme->popover,
                               .border = theme->border,
                               .border_width = 1,
                               .radius = theme->radius},
                     panel, layer ? layer : 101);
    cui_id scroll_id = cui_color_popup_part(state->overlay.id, 1);
    cui_scroll_options scroll = {.width = panel.w - 2 * padding,
                                 .height = panel.h - 2 * padding,
                                 .content_height = geometry.natural_height,
                                 .vertical = true,
                                 .hide_scrollbars = true,
                                 .gap = gap};
    bool scrolling = geometry.natural_height > scroll.height;
    if (scrolling && !cui_scrollable_begin(ui, scroll_id, theme, &state->scroll, scroll)) {
        cui_end_box(ui);
        return;
    }
    if (body) {
        cui_begin_box(ui, cui_color_popup_part(state->overlay.id, 32),
                      (cui_box){.row = true, .gap = gap});
        for (unsigned i = 0; i < 2; ++i)
            cui_button_paint(ui, tabs[i].id, theme, tabs[i].label,
                             (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                                  .selected = i == (unsigned)state->tab,
                                                  .width = (scroll.width - gap) * .5f,
                                                  .height = geometry.tab_height,
                                                  .font_size = fminf(14, theme->font_size)});
        cui_end_box(ui);
        cui_begin_box(ui, body, (cui_box){.gap = gap});
    }
    if (state->tab == CUI_COLOR_PICKER_HSLA)
        cui_color_popup_channels(ui, theme, state, scroll.width, geometry.channel_height, result,
                                 round_bytes);
    (void)cui_set_semantic_text_value_v1(ui, hex, cui_edit_get_text(state->entry.edit));
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = gap});
    if (preview_size > 0) {
        cui_color fill = theme->surface;
        if (state->entry.preview.present)
            fill = cui_color_hsla_entry_private_color(state->entry.preview.color, round_bytes);
        cui_begin_box(ui, 0,
                      (cui_box){.width = preview_size,
                                .height = preview_size,
                                .background = fill,
                                .border = theme->border,
                                .border_width = 1,
                                .radius = theme->radius});
        cui_end_box(ui);
    }
    cui_input_paint(ui, hex, theme, cui_string("Hex color"), state->entry.edit, &state->entry.input,
                    input);
    cui_end_box(ui);
    size_t columns = geometry.columns;
    float cell = geometry.cell;
    bool checked = false;
    for (size_t start = 0; start < count; start += columns) {
        cui_begin_box(ui, 0, (cui_box){.row = true, .gap = gap});
        for (size_t i = start; i < count && i < start + columns; ++i) {
            cui_color fill = cui_color_hsla_entry_private_color(palette[i], round_bytes);
            bool selected = !checked && cui_color_popup_equal(state->entry.committed, palette[i]);
            checked |= selected;
            bool highlighted = selected || state->hovered_slot == i + 1;
            bool focused = cui_focused(ui) == swatches[i];
            cui_begin_box(ui, swatches[i],
                          (cui_box){.width = cell,
                                    .height = cell,
                                    .radius = theme->radius,
                                    .background = theme->surface,
                                    .border = focused       ? theme->focus
                                              : highlighted ? theme->text
                                                            : theme->border,
                                    .border_width = focused || highlighted ? 2 : 1,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER});
            cui_begin_box(ui, 0,
                          (cui_box){.width = cell - 8,
                                    .height = cell - 8,
                                    .radius = fmaxf(0, theme->radius - 2),
                                    .background = fill});
            cui_end_box(ui);
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    if (body)
        cui_end_box(ui);
    if (scrolling)
        cui_scrollable_end_ex(ui, scroll_id, theme, &state->scroll, scroll);
    cui_end_box(ui);
}

static void cui_color_popup_contents(cui_context *ui, const cui_theme *theme, cui_str name,
                                     cui_color_picker_popup_state *state,
                                     cui_color_picker_popup_options options,
                                     cui_input_options input, cui_input_metrics metrics, bool fresh,
                                     cui_color_picker_popup_result *result, bool round_bytes) {
    cui_id panel_id = state->overlay.id, hex = cui_color_popup_part(panel_id, 2);
    cui_interact(ui, panel_id, CUI_ROLE_DIALOG, name, false, false, 0);
    cui_set_semantic_details(ui, panel_id,
                             (cui_semantic_details){.labelled_by = state->overlay.trigger});
    if (fresh) {
        (void)cui_discard_previous_scope_input(ui, panel_id);
        cui_focus(ui, hex);
    }
    if (!options.hsla_tab)
        state->tab = CUI_COLOR_PICKER_PALETTE;
    cui_choice_item tabs[2] = {0};
    cui_id body = options.hsla_tab ? cui_color_popup_tabs(ui, state, tabs) : 0;
    cui_color theme_colors[] = {theme->primary, theme->info,      theme->success, theme->warning,
                                theme->danger,  theme->secondary, theme->text,    theme->surface};
    cui_color_hsla defaults[sizeof theme_colors / sizeof *theme_colors];
    size_t count = options.palette_count;
    const cui_color_hsla *palette = options.palette;
    if (!palette) {
        palette = defaults;
        count = sizeof defaults / sizeof *defaults;
        for (size_t i = 0; i < count; ++i)
            (void)cui_color_hsla_from_color(theme_colors[i], &defaults[i]);
    }
    if (state->tab == CUI_COLOR_PICKER_HSLA)
        count = 0;
    cui_id swatches[CUI_COLOR_PICKER_POPUP_MAX_SWATCHES];
    size_t hovered = 0;
    bool checked = false;
    for (size_t i = 0; i < count; ++i) {
        swatches[i] = cui_color_popup_part(panel_id, 3 + i);
        char label[10] = {0};
        (void)cui_color_hsla_entry_private_format(palette[i], round_bytes, label);
        const bool selected = !checked && cui_color_popup_equal(state->entry.committed, palette[i]);
        checked |= selected;
        cui_interact(ui, swatches[i], CUI_ROLE_RADIO, cui_string(label), false, selected, 0);
        cui_set_semantic_details(ui, swatches[i],
                                 (cui_semantic_details){.parent = body ? body : panel_id,
                                                        .pos_in_set = (unsigned)(i + 1),
                                                        .set_size = (unsigned)count,
                                                        .cursor = CUI_CURSOR_POINTER});
        cui_set_tab_index(ui, swatches[i], (int)i + 1);
        if (!fresh && cui_hovered(ui, swatches[i]))
            hovered = i + 1;
    }
    cui_color_popup_geometry geometry = cui_color_popup_layout(
        cui_bounds(ui, state->overlay.trigger), options.viewport, metrics.height, count, body != 0,
        state->tab == CUI_COLOR_PICKER_HSLA);
    size_t event_count;
    (void)cui_frame_events(ui, &event_count);
    cui_color_popup_text text = {.entry = &state->entry, .end_index = fresh ? 0 : event_count};
    cui_id focus = 0;
    cui_color_picker_popup_commit_event swatch = {0};
    if (!fresh && count) {
        swatch = cui_color_popup_swatch_input(ui, swatches, count, geometry.columns, &focus);
        if (swatch.cause)
            text.end_index = swatch.event.event_index;
    }
    input.width = geometry.bounds.w - 16;
    float preview_size = input.width >= 120 ? fminf(36, metrics.height) : 0;
    if (preview_size > 0)
        input.width -= preview_size + 6;
    result->edit_error =
        cui_input_private_reduce_until(
            ui, hex, theme, cui_string("Hex color"), state->entry.edit, &state->entry.input, &input,
            (cui_component_text_handler){cui_color_popup_observe, &text}, &text.end_index)
            .control.error;
    result->rejected_submits = text.entry_result.rejected_commit_count;
    result->commit = text.commit;
    if (!result->commit.cause && swatch.cause) {
        (void)cui_consume_event(ui, swatch.event.event_index);
        swatch.previous = state->entry.committed;
        result->outcome = cui_color_hsla_entry_private_replace(
            &state->entry, (cui_color_hsla_value){true, palette[swatch.swatch]}, true, round_bytes);
        if (result->outcome == CUI_COLOR_HSLA_ENTRY_OK) {
            swatch.value = state->entry.committed;
            result->commit = swatch;
        }
    }
    if (result->commit.cause) {
        result->transition = (cui_color_picker_popup_open_event){.event = result->commit.event,
                                                                 .cause = result->commit.cause};
        result->transition.event.kind = CUI_COMPONENT_EVENT_LIFECYCLE;
        return;
    }
    if (hovered && hovered != state->hovered_slot && !text.entry_result.draft_changed &&
        !result->rejected_submits)
        result->outcome = cui_color_hsla_entry_private_replace(
            &state->entry, (cui_color_hsla_value){true, palette[hovered - 1]}, false, round_bytes);
    state->hovered_slot = hovered;
    if (focus)
        cui_focus(ui, focus);
    cui_color_popup_reveal_swatch(ui, state, geometry, swatches, count, focus != 0);
    cui_color_popup_panel(ui, theme, geometry, state, hex, input, palette, swatches, count,
                          preview_size, options.layer, body, tabs, result, round_bytes);
}

cui_color_picker_popup_result cui_color_picker_popup_private(cui_context *ui, cui_id id,
                                                             const cui_theme *theme, cui_str name,
                                                             cui_color_picker_popup_state *state,
                                                             cui_color_picker_popup_options options,
                                                             cui_color_picker_popup_handler handler,
                                                             cui_color_picker_popup_policy policy) {
    bool round_bytes = policy.round_bytes;
    cui_input_options input = {.design_size = options.design_size,
                               .placeholder = cui_string("#RRGGBB"),
                               .clipboard = options.clipboard,
                               .validate = cui_color_hsla_entry_private_admit};
    cui_input_metrics metrics;
    cui_rect viewport = options.viewport;
    uint64_t frame = cui_frame_sequence(ui);
    cui_id panel_id = cui_color_popup_part(id, 0);
    if (!cui_frame_is_submitting(ui) || !id || !theme || !name.data || !name.length || !state ||
        !state->entry.edit || (frame && state->last_frame == frame) ||
        (state->overlay.id && state->overlay.id != panel_id) ||
        (!options.placeholder.data && options.placeholder.length) ||
        (!options.palette && options.palette_count) ||
        options.palette_count > CUI_COLOR_PICKER_POPUP_MAX_SWATCHES || !isfinite(options.width) ||
        !isfinite(viewport.x) || !isfinite(viewport.y) || !isfinite(viewport.w) ||
        !isfinite(viewport.h) || viewport.w < 28 || viewport.h < 28 || options.layer < 0 ||
        !cui_input_measure(input, theme->font_size, &metrics))
        return (cui_color_picker_popup_result){.outcome = CUI_COLOR_HSLA_ENTRY_INVALID_ARGUMENT};
    for (size_t i = 0; i < options.palette_count; ++i)
        if (!cui_color_hsla_valid(options.palette[i]))
            return (cui_color_picker_popup_result){.outcome =
                                                       CUI_COLOR_HSLA_ENTRY_INVALID_ARGUMENT};

    cui_color_picker_popup_result result = {.value = state->entry.committed,
                                            .preview = state->entry.preview};
    if (!frame) {
        cui_color_popup_trigger(ui, id, theme, name, result.value, options, false, round_bytes);
        return result;
    }
    if (!state->overlay.id || (state->last_frame && state->last_frame != frame - 1))
        cui_overlay_init(&state->overlay, panel_id, !policy.inline_popup);
    state->last_frame = frame;

    if (options.disabled)
        cui_overlay_close(ui, &state->overlay);
    cui_interact(ui, id, CUI_ROLE_BUTTON, name, options.disabled, false, 0);
    bool fresh = false;
    if (!state->overlay.open && !options.disabled && cui_pointer_scope_allowed(ui, panel_id)) {
        size_t count;
        (void)cui_frame_events(ui, &count);
        for (size_t i = 0; i < count; ++i) {
            if (cui_event_accepted_activation(ui, i) != id ||
                !cui_color_popup_activation(ui, i, &result.transition.event,
                                            CUI_COMPONENT_EVENT_LIFECYCLE))
                continue;
            (void)cui_consume_event(ui, i);
            result.outcome = cui_color_hsla_entry_private_replace(
                &state->entry, state->entry.committed, false, round_bytes);
            if (result.outcome == CUI_COLOR_HSLA_ENTRY_OK) {
                cui_overlay_open(ui, &state->overlay, id);
                state->scroll = (cui_scroll_state){0};
                state->hovered_slot = 0;
                state->tab = CUI_COLOR_PICKER_PALETTE;
                memset(state->channels, 0, sizeof state->channels);
                fresh = true;
            }
            break;
        }
    }
    if (cui_overlay_begin(ui, &state->overlay)) {
        if (fresh) {
            result.transition.open = true;
            result.transition.cause = CUI_COLOR_PICKER_POPUP_TRIGGER;
        } else {
            cui_rect prior = cui_bounds(ui, panel_id);
            if (prior.w > 0 && prior.h > 0)
                cui_overlay_set_bounds(&state->overlay, prior);
            if (cui_pointer_scope_allowed(ui, panel_id))
                result.transition =
                    cui_color_popup_dismissal(ui, &state->overlay, policy.inline_popup);
        }
        if (!result.transition.cause || result.transition.open)
            cui_color_popup_contents(ui, theme, name, state, options, input, metrics, fresh,
                                     &result, round_bytes);
        if (result.transition.cause && !result.transition.open) {
            (void)cui_discard_previous_scope_input(ui, panel_id);
            if (policy.inline_popup && result.transition.cause == CUI_COLOR_PICKER_POPUP_OUTSIDE)
                (void)cui_core_withdraw_focus_scope(ui, panel_id);
            else
                (void)cui_dismiss_focus_scope(ui, panel_id, id);
            state->overlay.open = false;
            cui_invalidate(ui);
        }
        cui_overlay_end(ui);
    } else if (state->overlay.open) {
        cui_overlay_close(ui, &state->overlay);
        result.outcome = CUI_COLOR_HSLA_ENTRY_ALLOCATION_FAILED;
    }

    result.open = state->overlay.open;
    result.tab = state->tab;
    result.value = state->entry.committed;
    result.preview = state->entry.preview;
    cui_set_semantic_details(ui, id,
                             (cui_semantic_details){.expanded = result.open,
                                                    .controls = result.open ? panel_id : 0,
                                                    .cursor = CUI_CURSOR_POINTER});
    (void)cui_set_semantic_popup_v1(ui, id, CUI_SEMANTIC_POPUP_DIALOG);
    if (result.value.present) {
        char hex[10];
        (void)cui_color_hsla_entry_private_format(result.value.color, round_bytes, hex);
        (void)cui_set_semantic_text_value_v1(ui, id, cui_string(hex));
    }
    cui_color_popup_trigger(ui, id, theme, name, result.value, options, result.open, round_bytes);
    if (result.transition.cause && handler.on_open_change)
        handler.on_open_change(handler.user, &result.transition);
    if (result.commit.cause && handler.on_commit)
        handler.on_commit(handler.user, &result.commit);
    if (result.channels.applied_count && handler.on_channels_change)
        handler.on_channels_change(handler.user, &result.channels);
    return result;
}

cui_color_picker_popup_result cui_color_picker_popup(cui_context *ui, cui_id id,
                                                     const cui_theme *theme, cui_str name,
                                                     cui_color_picker_popup_state *state,
                                                     cui_color_picker_popup_options options,
                                                     cui_color_picker_popup_handler handler) {
    return cui_color_picker_popup_private(ui, id, theme, name, state, options, handler,
                                          (cui_color_picker_popup_policy){0});
}
