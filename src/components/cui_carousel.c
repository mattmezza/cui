/* SPDX-License-Identifier: MIT */
#include "../base/cui_carousel_observation_internal.h"
#include "cui/cui_scroll.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
static cui_id cui_carousel_part(cui_id root, unsigned part) {
    uint64_t v = root ^ (UINT64_C(0x9e3779b97f4a7c15) * (part + 1));
    v ^= v >> 30;
    v *= UINT64_C(0xbf58476d1ce4e5b9);
    v ^= v >> 27;
    return v ? v : 1;
}
cui_carousel_options cui_carousel_default(void) {
    return (cui_carousel_options){.width = -1, .height = 200, .gap = 16};
}
static bool cui_carousel_string_valid(cui_str s) {
    return s.data || !s.length;
}
static bool cui_carousel_valid(cui_id id, const cui_carousel_item *items, size_t count,
                               cui_carousel_options o) {
    if (!id || count > CUI_CAROUSEL_ITEM_LIMIT || (count && !items) || !isfinite(o.width) ||
        !isfinite(o.height) || !isfinite(o.gap) || o.width < -1 || o.height <= 0 || o.gap < 0 ||
        !isfinite(o.now_seconds) || !cui_carousel_string_valid(o.label))
        return false;
    for (size_t i = 0; i < count; ++i) {
        if (!items[i].id || !items[i].render || !isfinite(items[i].extent) || items[i].extent < 0 ||
            !cui_carousel_string_valid(items[i].label) || items[i].id == id ||
            items[i].id == cui_carousel_part(id, 0))
            return false;
        for (size_t j = 0; j < i; ++j)
            if (items[j].id == items[i].id)
                return false;
    }
    return true;
}
static const cui_carousel_observation *
cui_carousel_observe_input(cui_context *ui, cui_id id, cui_carousel_selection_handler handler,
                           cui_carousel_selection_cause cause, size_t index, const cui_event *input,
                           cui_carousel_observation *storage) {
    if (!id || !handler.fn)
        return NULL;
    *storage = (cui_carousel_observation){.handler = handler, .event.cause = cause};
    cui_carousel_selection_event *event = &storage->event;
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN;
    if (input) {
        event->trigger = cui_event_target(ui, index);
        event->modifiers = input->modifiers;
        if (input->type == CUI_EVENT_KEY_DOWN || input->type == CUI_EVENT_KEY_UP) {
            source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
            event->key = input->key;
            event->key_repeat = input->repeat;
        } else if (input->type == CUI_EVENT_POINTER_UP) {
            source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            event->has_pointer = true;
            event->pointer = (cui_pointer_activation_sample){.x = input->x,
                                                             .y = input->y,
                                                             .modifiers = input->modifiers,
                                                             .click_count = input->click_count,
                                                             .type = input->pointer_type,
                                                             .button = input->pointer_button,
                                                             .contact = input->pointer_id,
                                                             .device = input->pointer_device};
        } else if (input->type == CUI_EVENT_ACCESSIBILITY_ACTION)
            source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
        else if (input->type == CUI_EVENT_SCROLL) {
            if (input->pointer_type == CUI_POINTER_TOUCH)
                source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            event->scroll_precise = input->scroll_precise;
            event->scroll_phase = input->scroll_phase;
            event->scroll_dx = input->dx;
            event->scroll_dy = input->dy;
        }
        cui_activation_snapshot activation;
        if (cause == CUI_CAROUSEL_SELECTION_CONTROL &&
            cui_event_activation_snapshot(ui, index, &activation) &&
            cui_component_event_from_activation(&event->metadata, CUI_COMPONENT_EVENT_CHANGE,
                                                &activation)) {
            event->metadata.target = id;
            event->trigger = activation.target;
            return storage;
        }
    }
    cui_component_event_init(&event->metadata, CUI_COMPONENT_EVENT_CHANGE, id, source);
    uint64_t frame = cui_frame_sequence(ui);
    if (input)
        cui_component_event_set_frame_index(&event->metadata, frame, index);
    else if (frame) {
        event->metadata.frame_sequence = frame;
        event->metadata.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    }
    return storage;
}
static void cui_carousel_pointer_events(cui_context *ui, cui_id id, cui_carousel_state *s,
                                        cui_carousel_options o,
                                        cui_carousel_selection_handler handler,
                                        const cui_carousel_observation *settle) {
    if (!cui_pointer_scope_allowed(ui, id)) {
        cui_carousel_cancel(s);
        return;
    }
    size_t count = 0;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        if (cui_event_consumed(ui, i) && e->type != CUI_EVENT_SCROLL)
            continue;
        if (e->type == CUI_EVENT_CANCEL) {
            cui_carousel_cancel(s);
            continue;
        }
        if (e->type == CUI_EVENT_POINTER_DOWN && e->pointer_button == CUI_POINTER_PRIMARY &&
            cui_event_within_scope(ui, i, id) && e->x >= s->frame_bounds.x &&
            e->y >= s->frame_bounds.y && e->x < s->frame_bounds.x + s->frame_bounds.w &&
            e->y < s->frame_bounds.y + s->frame_bounds.h) {
            if (cui_event_target(ui, i) == id)
                s->focus_ring_suppressed = true;
            if (cui_carousel_begin_drag(s, e->x, e->y))
                cui_invalidate(ui);
        } else if (e->type == CUI_EVENT_POINTER_MOVE && s->dragging &&
                   cui_pointer_scope_allowed(ui, id)) {
            if (cui_carousel_update_drag(s, e->x, e->y))
                cui_consume_event(ui, i);
            cui_invalidate(ui);
        } else if (e->type == CUI_EVENT_POINTER_UP && e->pointer_button == CUI_POINTER_PRIMARY &&
                   (s->dragging || s->suppress_click)) {
            bool suppress = s->axis_locked || s->suppress_click;
            cui_carousel_observation input;
            cui_carousel_finish_drag_input(
                s, cui_carousel_observe_input(ui, id, handler, CUI_CAROUSEL_SELECTION_DRAG, i, e,
                                              &input));
            if (suppress) {
                cui_cancel_event_activation(ui, i);
                cui_consume_event(ui, i);
            }
            cui_invalidate(ui);
        } else if (e->type == CUI_EVENT_SCROLL) {
            bool routed = cui_event_target(ui, i) == id;
            bool raw = cui_event_hit_within_scope(ui, i, id);
            bool edge = raw && !cui_event_within_scope(ui, i, id);
            bool ending = e->scroll_precise && (e->scroll_phase == CUI_SCROLL_PHASE_ENDED ||
                                                e->scroll_phase == CUI_SCROLL_PHASE_CANCELLED);
            if (e->dx == 0 && e->dy == 0 && !ending)
                continue;
            if (!routed && !s->scrolling && !(s->scroll_deferred && ending) && !edge)
                continue;
            bool matching = s->axis == CUI_ORIENTATION_HORIZONTAL ? fabsf(e->dx) > fabsf(e->dy)
                                                                  : fabsf(e->dy) >= fabsf(e->dx);
            if (!matching && !s->scrolling && !ending)
                continue;
            bool owned_burst = s->wheel_owned && o.now_seconds >= s->last_scroll &&
                               o.now_seconds - s->last_scroll < .028;
            if (edge && !s->scrolling && !owned_burst && !ending) {
                s->scroll_deferred = e->scroll_precise;
                s->wheel_owned = false;
                s->scroll_seen = true;
                s->last_scroll = o.now_seconds;
                continue;
            }
            if (cui_event_consumed(ui, i))
                continue;
            cui_carousel_observation input;
            const cui_carousel_observation *observe = cui_carousel_observe_input(
                ui, id, handler,
                e->scroll_precise ? CUI_CAROUSEL_SELECTION_SCROLL : CUI_CAROUSEL_SELECTION_WHEEL, i,
                e, &input);
            bool handled;
            if (e->scroll_precise)
                handled = cui_carousel_scroll_input(s, e->dx, e->dy, e->scroll_phase, o.now_seconds,
                                                    e->pointer_type == CUI_POINTER_TOUCH, observe,
                                                    settle);
            else {
                float delta = fabsf(e->dx) > fabsf(e->dy) ? e->dx : e->dy;
                handled = cui_carousel_wheel_input(s, delta, o.now_seconds, observe);
            }
            if (handled) {
                cui_consume_event(ui, i);
                cui_invalidate(ui);
            } else if (routed)
                cui_defer_scroll_event(ui, i, id);
        }
    }
}
static void cui_carousel_keys(cui_context *ui, cui_id id, cui_carousel_state *s,
                              cui_carousel_selection_handler handler) {
    size_t count = 0;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        if (e->type != CUI_EVENT_KEY_DOWN || cui_event_consumed(ui, i) ||
            !cui_event_within_scope(ui, i, id))
            continue;
        size_t target;
        if (e->key == CUI_KEY_HOME)
            target = 0;
        else if (e->key == CUI_KEY_END)
            target = s->count ? s->count - 1 : CUI_CAROUSEL_NO_SELECTION;
        else if ((s->axis == CUI_ORIENTATION_HORIZONTAL && e->key == CUI_KEY_LEFT) ||
                 (s->axis == CUI_ORIENTATION_VERTICAL && e->key == CUI_KEY_UP))
            target = cui_carousel_navigation(s, false);
        else if ((s->axis == CUI_ORIENTATION_HORIZONTAL && e->key == CUI_KEY_RIGHT) ||
                 (s->axis == CUI_ORIENTATION_VERTICAL && e->key == CUI_KEY_DOWN))
            target = cui_carousel_navigation(s, true);
        else
            continue;
        cui_carousel_observation input;
        if (cui_carousel_select_input(s, target,
                                      cui_carousel_observe_input(ui, id, handler,
                                                                 CUI_CAROUSEL_SELECTION_KEY, i, e,
                                                                 &input))) {
            cui_consume_event(ui, i);
            cui_invalidate(ui);
        }
    }
}
static void cui_carousel_semantics(cui_context *ui, cui_id id, cui_carousel_state *s,
                                   cui_carousel_options o) {
    bool owned = s->wheel_owned && o.now_seconds - s->last_scroll < .028;
    cui_set_semantic_details(
        ui, id,
        (cui_semantic_details){
            .focusable = true,
            .scrollable = !o.disabled,
            .orientation = s->axis,
            .scroll_axis_lock = true,
            .scroll_x =
                s->axis == CUI_ORIENTATION_HORIZONTAL
                    ? -s->offset + ((owned || s->scrolling || s->runtime_looping) ? s->viewport : 0)
                    : 0,
            .scroll_y =
                s->axis == CUI_ORIENTATION_VERTICAL
                    ? -s->offset + ((owned || s->scrolling || s->runtime_looping) ? s->viewport : 0)
                    : 0,
            .scroll_max_x =
                s->axis == CUI_ORIENTATION_HORIZONTAL
                    ? s->maximum +
                          ((owned || s->scrolling || s->runtime_looping) ? 2 * s->viewport : 0)
                    : 0,
            .scroll_max_y =
                s->axis == CUI_ORIENTATION_VERTICAL
                    ? s->maximum +
                          ((owned || s->scrolling || s->runtime_looping) ? 2 * s->viewport : 0)
                    : 0});
    cui_update_semantic(ui, id, false, s->count ? (float)s->selected : -1);
}
static bool cui_carousel_build_geometry(cui_carousel_geometry *geometry,
                                        const cui_carousel_item *items, size_t count,
                                        cui_carousel_layout layout, cui_orientation axis,
                                        float viewport, float gap) {
    if (!isfinite(viewport) || viewport <= gap)
        return false;
    double edge = 0;
    for (size_t i = 0; i < count; ++i) {
        float ratio = layout.basis ? layout.basis[i] : 0;
        if (!isfinite(ratio) || ratio < 0 || ratio > 1)
            return false;
        cui_carousel_fit *fit = layout.fit ? layout.fit[i] : NULL;
        double requested = ratio > 0             ? fmax((double)viewport * ratio, (double)gap + 1)
                           : items[i].extent > 0 ? items[i].extent
                                                 : viewport;
        if (fit) {
            if (ratio > 0 || items[i].extent > 0)
                return false;
            for (size_t j = 0; j < i; ++j)
                if (fit == layout.fit[j])
                    return false;
            if (fit->slide == items[i].id && fit->axis == axis) {
                float content = axis == CUI_ORIENTATION_HORIZONTAL ? fit->bounds.w : fit->bounds.h;
                if (isfinite(content) && content >= 0)
                    requested = (double)gap + fmaxf(1, fminf(viewport - gap, content));
            }
        }
        float start = (float)edge;
        edge += requested;
        if (requested <= gap || edge > FLT_MAX)
            return false;
        float extent = (float)requested;
        if (layout.basis || layout.fit) {
            /* Round shared edges once so different extents do not overlap. */
            float end = (float)edge;
            extent = end - start;
            if ((double)start + extent > end)
                extent = nextafterf(extent, 0);
        }
        if (extent <= gap)
            return false;
        geometry[i] = (cui_carousel_geometry){.id = items[i].id, .start = start, .extent = extent};
    }
    return true;
}
static void cui_carousel_gap(cui_context *ui, bool horizontal, float gap) {
    cui_begin_box(ui, 0, horizontal ? (cui_box){.width = gap} : (cui_box){.height = gap});
    cui_end_box(ui);
}
static void cui_carousel_measure_slide(cui_context *ui, const cui_theme *theme,
                                       const cui_carousel_item *item, size_t index, cui_box box,
                                       cui_carousel_fit *fit, cui_orientation axis, float primary) {
    bool horizontal = axis == CUI_ORIENTATION_HORIZONTAL;
    box.width = horizontal ? 0 : -1;
    box.height = horizontal ? -1 : 0;
    box.fixed_width = box.fixed_height = box.width_percent = box.height_percent = false;
    float *maximum = horizontal ? &box.max_width : &box.max_height;
    *maximum = isfinite(*maximum) && *maximum > 0 ? fminf(*maximum, primary) : primary;
    if (fit->slide != item->id || fit->axis != axis) {
        fit->slide = item->id;
        fit->axis = axis;
        fit->bounds = (cui_rect){.w = -1, .h = -1};
    }
    cui_id measure = cui_carousel_part(item->id, 1);
    cui_begin_box(ui, measure, box);
    cui_track_bounds(ui, measure, &fit->bounds);
    item->render(ui, theme, index, item->user);
    cui_end_box(ui);
}
bool cui_carousel_with_layout_observe(cui_context *ui, cui_id id, const cui_theme *theme,
                                      cui_carousel_state *s, const cui_carousel_item *items,
                                      size_t count, cui_carousel_options o,
                                      cui_carousel_layout layout,
                                      cui_carousel_selection_handler handler) {
    if (!ui || !theme || !s || !s->items || count > s->capacity ||
        !cui_carousel_valid(id, items, count, o))
        return false;
    bool horizontal = s->axis == CUI_ORIENTATION_HORIZONTAL;
    float primary = horizontal ? (o.width > 0 ? o.width : s->frame_bounds.w) : o.height;
    if (primary <= 0)
        primary = horizontal ? 300 : o.height;
    float track_viewport = primary + o.gap;
    cui_carousel_geometry geometry[CUI_CAROUSEL_ITEM_LIMIT];
    if (!cui_carousel_build_geometry(geometry, items, count, layout, s->axis, track_viewport,
                                     o.gap) ||
        !cui_carousel_set_count(s, count) ||
        !cui_carousel_set_geometry(s, geometry, count, track_viewport))
        return false;
    s->frame_width = o.width > 0 ? o.width : s->frame_bounds.w > 0 ? s->frame_bounds.w : 300;
    s->frame_height = o.height;
    if (cui_focused(ui) != id)
        s->focus_ring_suppressed = false;
    if (!cui_begin_focus_scope_v1(ui, id, (cui_focus_scope_options_v1){.pass_escape = true}))
        return false;
    cui_interact(ui, id, CUI_ROLE_REGION, o.label.length ? o.label : cui_string("Carousel"),
                 o.disabled, false, (float)s->selected);
    cui_carousel_semantics(ui, id, s, o);
    cui_carousel_observation clock;
    const cui_carousel_observation *settle = cui_carousel_observe_input(
        ui, id, handler, CUI_CAROUSEL_SELECTION_SCROLL_SETTLED, SIZE_MAX, NULL, &clock);
    if (o.disabled)
        cui_carousel_cancel(s);
    else
        cui_carousel_pointer_events(ui, id, s, o, handler, settle);
    s->response = theme->spring_move.response;
    s->damping = theme->spring_move.damping;
    if (cui_carousel_tick_input(s, o.now_seconds, o.reduced_motion || !theme->spring_move.travel,
                                settle) ||
        (s->wheel_owned && o.now_seconds - s->last_scroll < .028))
        cui_invalidate(ui);
    cui_carousel_semantics(ui, id, s, o);
    cui_box root = o.custom_box ? o.box : (cui_box){.gap = 16};
    cui_scroll_options bars = cui_scroll_resolve(
        theme, (cui_scroll_options){.horizontal = s->axis == CUI_ORIENTATION_HORIZONTAL,
                                    .vertical = s->axis == CUI_ORIENTATION_VERTICAL,
                                    .disabled = o.disabled,
                                    .scrollbar_style = o.scrollbar_style});
    cui_scrollbar_style skin = *bars.scrollbar_style;
    skin.reduced_motion |= o.reduced_motion;
    bars.scrollbar_style = &skin;
    cui_rect bar_viewport = {0, 0, s->frame_width, s->frame_height};
    cui_size bar_content = {bar_viewport.w + (bars.horizontal ? s->maximum : 0),
                            bar_viewport.h + (bars.vertical ? s->maximum : 0)};
    float bar_x = bars.horizontal ? fmaxf(0, -s->offset) : 0;
    float bar_y = bars.vertical ? fmaxf(0, -s->offset) : 0;
    if (!s->runtime_looping &&
        cui_base_scrollbar_overlay(ui, id, &bar_x, &bar_y, bar_viewport, bar_content, bars)) {
        float offset = -(bars.horizontal ? bar_x : bar_y);
        cui_carousel_observation scrollbar;
        cui_carousel_select_input(s, cui_carousel_nearest(s, offset),
                                  cui_carousel_observe_input(ui, id, handler,
                                                             CUI_CAROUSEL_SELECTION_SCROLLBAR,
                                                             SIZE_MAX, NULL, &scrollbar));
        s->offset = offset;
        s->velocity = 0;
        cui_invalidate(ui);
    }
    root.width = o.width;
    cui_begin_box(ui, id, root);
    cui_id frame = cui_carousel_part(id, 0);
    cui_box frame_box = {.width = -1, .height = o.height, .clip = true};
    if (!o.hide_focus_ring && !s->focus_ring_suppressed && cui_focused(ui) == id) {
        frame_box.border = theme->focus;
        frame_box.border_width = 1;
        frame_box.radius = theme->radius;
    }
    cui_begin_box(ui, frame, frame_box);
    cui_track_bounds(ui, frame, &s->frame_bounds);
    for (size_t i = 0; i < count; ++i) {
        float position = cui_carousel_item_position(s, i) - o.gap;
        cui_box item = items[i].custom_box ? items[i].box : (cui_box){0};
        cui_box content = {.width = -1, .height = -1};
        cui_carousel_fit *fit = layout.fit ? layout.fit[i] : NULL;
        if (!fit)
            item.row = horizontal;
        /* Content may retain its natural minimum size inside a small basis.
         * Keep that paint and interaction inside the slide's own extent. */
        if (layout.basis && layout.basis[i] > 0) {
            item.clip = true;
            if (item.row)
                content.max_width = geometry[i].extent - o.gap;
            else
                content.max_height = geometry[i].extent - o.gap;
        }
        cui_rect bounds = horizontal ? (cui_rect){.x = position, .w = geometry[i].extent, .h = -1}
                                     : (cui_rect){.y = position, .w = -1, .h = geometry[i].extent};
        char label[80];
        snprintf(label, sizeof(label), "Slide %zu of %zu", i + 1, count);
        cui_interact(ui, items[i].id, CUI_ROLE_GROUP,
                     items[i].label.length ? items[i].label : cui_string(label), false, false, 0);
        cui_set_semantic_details(
            ui, items[i].id,
            (cui_semantic_details){.pos_in_set = (unsigned)i + 1, .set_size = (unsigned)count});
        cui_box outer = fit ? (cui_box){.row = horizontal, .clip = true} : item;
        cui_begin_absolute_box(ui, items[i].id, outer, bounds);
        cui_carousel_gap(ui, horizontal, o.gap);
        if (fit) {
            cui_carousel_measure_slide(ui, theme, &items[i], i, item, fit, s->axis, primary);
        } else {
            cui_begin_box(ui, 0, content);
            items[i].render(ui, theme, i, items[i].user);
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    if (!s->runtime_looping)
        cui_scrollbar_overlay_paint(ui, id, theme, bars.horizontal ? fmaxf(0, -s->offset) : 0,
                                    bars.vertical ? fmaxf(0, -s->offset) : 0, bar_viewport,
                                    bar_content, bars);
    cui_end_box(ui);
    if (o.controls)
        o.controls(ui, theme, s, id, o.controls_user);
    if (o.pagination)
        o.pagination(ui, theme, s, id, o.pagination_user);
    if (!o.disabled)
        cui_carousel_keys(ui, id, s, handler);
    cui_carousel_semantics(ui, id, s, o);
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    return true;
}
bool cui_carousel_with_layout(cui_context *ui, cui_id id, const cui_theme *theme,
                              cui_carousel_state *s, const cui_carousel_item *items, size_t count,
                              cui_carousel_options o, cui_carousel_layout layout) {
    return cui_carousel_with_layout_observe(ui, id, theme, s, items, count, o, layout,
                                            (cui_carousel_selection_handler){0});
}
bool cui_carousel_with_basis(cui_context *ui, cui_id id, const cui_theme *theme,
                             cui_carousel_state *s, const cui_carousel_item *items, size_t count,
                             cui_carousel_options o, const float *basis) {
    return cui_carousel_with_layout(ui, id, theme, s, items, count, o,
                                    (cui_carousel_layout){.basis = basis});
}
bool cui_carousel(cui_context *ui, cui_id id, const cui_theme *theme, cui_carousel_state *s,
                  const cui_carousel_item *items, size_t count, cui_carousel_options o) {
    return cui_carousel_with_basis(ui, id, theme, s, items, count, o, NULL);
}
static bool cui_carousel_root_disabled(cui_context *ui, cui_id root) {
    size_t count;
    const cui_semantic *items = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (items[i].id == root)
            return items[i].disabled;
    return false;
}
static bool cui_carousel_button(cui_context *ui, cui_id id, const cui_theme *theme,
                                cui_carousel_state *s, cui_id root, size_t index, bool next,
                                bool pagination, bool in_flow, cui_carousel_control_options o,
                                cui_carousel_selection_handler handler) {
    if (!ui || !id || !theme || !s || !isfinite(o.custom_size) || o.custom_size < 0 ||
        o.size < CUI_CAROUSEL_CONTROL_DEFAULT || o.size > CUI_CAROUSEL_CONTROL_CUSTOM ||
        (o.size == CUI_CAROUSEL_CONTROL_CUSTOM && o.custom_size <= 0) ||
        !cui_carousel_string_valid(o.label))
        return false;
    /* The root is submitted before these controls, including on the first disabled frame. */
    bool unavailable = pagination ? index >= s->count
                                  : cui_carousel_navigation(s, next) == CUI_CAROUSEL_NO_SELECTION;
    bool disabled = unavailable || cui_carousel_root_disabled(ui, root);
    char pagination_name[48];
    snprintf(pagination_name, sizeof(pagination_name), "Go to slide %zu", index + 1);
    cui_str name = o.label.length ? o.label
                   : pagination   ? cui_string("Select slide")
                   : next         ? cui_string("Next slide")
                                  : cui_string("Previous slide");
    cui_interaction interaction = cui_interact(ui, id, CUI_ROLE_BUTTON, name, disabled,
                                               pagination && s->selected == index, 0);
    cui_set_semantic_details(
        ui, id,
        (cui_semantic_details){.selected = pagination && s->selected == index, .controls = root});
    cui_carousel_control_size variant = o.size;
    if (variant == CUI_CAROUSEL_CONTROL_DEFAULT)
        variant = pagination ? CUI_CAROUSEL_CONTROL_XSMALL : CUI_CAROUSEL_CONTROL_MEDIUM;
    float size = variant == CUI_CAROUSEL_CONTROL_CUSTOM   ? o.custom_size
                 : variant == CUI_CAROUSEL_CONTROL_XSMALL ? 20
                 : variant == CUI_CAROUSEL_CONTROL_SMALL  ? 24
                                                          : 32;
    float icon_size = variant == CUI_CAROUSEL_CONTROL_CUSTOM   ? size * .75f
                      : variant == CUI_CAROUSEL_CONTROL_XSMALL ? 12
                      : variant == CUI_CAROUSEL_CONTROL_SMALL  ? 14
                      : variant == CUI_CAROUSEL_CONTROL_LARGE  ? 24
                                                               : 16;
    cui_theme_button_colors palette = theme->buttons[CUI_THEME_BUTTON_DEFAULT];
    bool selected = pagination && s->selected == index;
    cui_color background = pagination            ? selected              ? palette.active
                                                   : interaction.hovered ? palette.hover
                                                                         : palette.normal
                           : interaction.hovered ? palette.outline_hover
                                                 : palette.outline_normal;
    cui_color foreground = disabled     ? theme->muted
                           : pagination ? palette.foreground
                                        : palette.outline_foreground;
    cui_box box = o.custom_box ? o.box
                               : (cui_box){.width = size,
                                           .height = size,
                                           .radius = pagination ? theme->radius : size / 2,
                                           .background = background,
                                           .border = theme->border,
                                           .border_width = pagination ? 0 : 1,
                                           .align_x = CUI_ALIGN_CENTER,
                                           .align_y = CUI_ALIGN_CENTER};
    if (interaction.focused) {
        box.border = theme->focus;
        box.border_width = 1;
    }
    if (in_flow)
        cui_begin_box(ui, id, box);
    else {
        float width = s->frame_width, height = s->frame_height;
        cui_rect bounds = {.w = size, .h = size};
        if (s->axis == CUI_ORIENTATION_HORIZONTAL) {
            bounds.x = next ? width + 16 : -size - 16;
            bounds.y = (height - size) / 2;
        } else {
            bounds.x = (width - size) / 2;
            bounds.y = next ? height + 16 : -size - 16;
        }
        cui_begin_absolute_box(ui, id, box, bounds);
    }
    cui_theme inherited = *theme;
    inherited.text = foreground;
    if (o.content)
        o.content(ui, &inherited, pagination ? index : s->selected, o.user);
    else if (!pagination) {
        const char *icon = s->axis == CUI_ORIENTATION_HORIZONTAL
                               ? next ? "chevron-right" : "chevron-left"
                           : next ? "chevron-down"
                                  : "chevron-up";
        cui_icon_named(ui, cui_carousel_part(id, 0), theme, cui_string(icon),
                       (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                          .custom_size = icon_size,
                                          .custom_color = true,
                                          .color = foreground});
    }
    cui_end_box(ui);
    if (!pagination && o.tooltip) {
        cui_hover_options tooltip = o.tooltip_options;
        tooltip.trigger = id;
        if (tooltip.dt <= 0)
            tooltip.dt = .016f;
        if (tooltip.open_delay <= 0)
            tooltip.open_delay = .5f;
        cui_tooltip(ui, cui_carousel_part(id, 2), theme, o.tooltip, name, tooltip);
    }
    bool changed = false;
    if (!disabled && interaction.activated) {
        size_t count = 0;
        const cui_event *events = cui_frame_events(ui, &count);
        for (size_t i = 0; i < count; ++i) {
            if (cui_event_activation(ui, i) != id)
                continue;
            size_t target = pagination ? index : cui_carousel_navigation(s, next);
            cui_carousel_observation input;
            changed |= cui_carousel_select_input(
                s, target,
                cui_carousel_observe_input(ui, root, handler, CUI_CAROUSEL_SELECTION_CONTROL, i,
                                           &events[i], &input));
            if (events[i].type == CUI_EVENT_POINTER_UP) {
                cui_focus(ui, root);
                s->focus_ring_suppressed = true;
            }
        }
        cui_invalidate(ui);
    }
    return changed;
}
bool cui_carousel_control(cui_context *ui, cui_id id, const cui_theme *theme, cui_carousel_state *s,
                          cui_id root, bool next, cui_carousel_control_options o) {
    return cui_carousel_control_observe(ui, id, theme, s, root, next, o,
                                        (cui_carousel_selection_handler){0});
}
bool cui_carousel_control_inline(cui_context *ui, cui_id id, const cui_theme *theme,
                                 cui_carousel_state *s, cui_id root, bool next,
                                 cui_carousel_control_options o) {
    return cui_carousel_control_inline_observe(ui, id, theme, s, root, next, o,
                                               (cui_carousel_selection_handler){0});
}
bool cui_carousel_pagination_item(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_carousel_state *s, cui_id root, size_t index,
                                  cui_carousel_control_options o) {
    return cui_carousel_pagination_item_observe(ui, id, theme, s, root, index, o,
                                                (cui_carousel_selection_handler){0});
}
bool cui_carousel_control_observe(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_carousel_state *s, cui_id root, bool next,
                                  cui_carousel_control_options o,
                                  cui_carousel_selection_handler handler) {
    return cui_carousel_button(ui, id, theme, s, root, 0, next, false, false, o, handler);
}
bool cui_carousel_control_inline_observe(cui_context *ui, cui_id id, const cui_theme *theme,
                                         cui_carousel_state *s, cui_id root, bool next,
                                         cui_carousel_control_options o,
                                         cui_carousel_selection_handler handler) {
    return cui_carousel_button(ui, id, theme, s, root, 0, next, false, true, o, handler);
}
bool cui_carousel_pagination_item_observe(cui_context *ui, cui_id id, const cui_theme *theme,
                                          cui_carousel_state *s, cui_id root, size_t index,
                                          cui_carousel_control_options o,
                                          cui_carousel_selection_handler handler) {
    return cui_carousel_button(ui, id, theme, s, root, index, false, true, true, o, handler);
}

bool cui_carousel_pagination_begin(cui_context *ui, cui_id id, cui_str label,
                                   const cui_box *custom_box) {
    if (!ui || !id || !cui_carousel_string_valid(label))
        return false;
    cui_interact(ui, id, CUI_ROLE_GROUP, label.length ? label : cui_string("Carousel pagination"),
                 false, false, 0);
    cui_begin_box(ui, id,
                  custom_box ? *custom_box
                             : (cui_box){.width = -1,
                                         .row = true,
                                         .gap = 8,
                                         .align_x = CUI_ALIGN_CENTER,
                                         .align_y = CUI_ALIGN_CENTER});
    return true;
}
void cui_carousel_pagination_end(cui_context *ui) {
    if (ui)
        cui_end_box(ui);
}
