/* SPDX-License-Identifier: MIT */
#include "../core/cui_column_width_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_scroll_events.h"
#include "cui_scroll_private.h"
#include <math.h>
static float cui_scroll_component_positive(float value, float fallback) {
    return isfinite(value) && value > 0 ? value : fallback;
}
static cui_id cui_scroll_content_id(cui_id id) {
    return id ^ UINT64_C(0x2ebf107b4533ddf1);
}
static cui_id cui_scroll_viewport_id(cui_id id) {
    return id ^ UINT64_C(0x75b21b4d3cba0f89);
}
static bool cui_scroll_auto_axis(cui_scroll_options o, bool vertical) {
    float size = vertical ? o.content_height : o.content_width;
    return o.auto_measure_content && (vertical ? o.vertical : o.horizontal) &&
           (!isfinite(size) || size <= 0);
}
static cui_scroll_options cui_scroll_measured(cui_context *ui, cui_id id, cui_scroll_options o) {
    if (o.auto_measure_content) {
        cui_rect measured = cui_bounds(ui, cui_scroll_content_id(id));
        if (cui_scroll_auto_axis(o, false))
            o.content_width = measured.w;
        if (cui_scroll_auto_axis(o, true))
            o.content_height = measured.h;
    }
    return o;
}
static bool cui_scrollable_begin_layout(cui_context *ui, cui_id id, const cui_theme *t,
                                        cui_scroll_state *s, cui_scroll_options o, bool grow_width,
                                        bool fit_content_height, cui_scroll_key_route keys) {
    if (!ui || !id || !t || !s)
        return false;
    o = cui_scroll_resolve(t, o);
    cui_scroll_options measured = cui_scroll_measured(ui, id, o);
    cui_scroll_geometry g = cui_scroll_layout(measured);
    /* The private vertical layouts keep an explicit viewport height and
     * extent even when their content box is sized by the mounted children. */
    const bool vertical_only = grow_width || fit_content_height;
    bool reveal = !o.disabled && ((!vertical_only && g.maximum_x > 0) || g.maximum_y > 0);
    if (reveal)
        cui_core_apply_scroll_reveal(ui, id, &s->x, &s->y);
    cui_base_scrollable_internal(ui, id, s, measured, keys, false);
    const bool focus_ring =
        keys.target == id && reveal && cui_interaction_state(ui, id).focus_visible;
    cui_begin_box(ui, id,
                  (cui_box){.width = grow_width ? -1 : cui_scroll_component_positive(o.width, 320),
                            .height = cui_scroll_component_positive(o.height, 240),
                            .background = t->surface,
                            .border = t->focus,
                            .border_width = focus_ring ? 2 : 0});
    cui_begin_box(ui, 0, (cui_box){.width = -1, .height = g.viewport.height, .row = true});
    cui_begin_box(ui, cui_scroll_viewport_id(id),
                  (cui_box){.width = grow_width ? -1 : g.viewport.width,
                            .height = g.viewport.height,
                            .clip = true,
                            .offset_x = -s->x,
                            .offset_y = -s->y});
    if (reveal)
        cui_core_mark_scroll_reveal_viewport(ui, id, vertical_only);
    cui_begin_box(
        ui, o.auto_measure_content ? cui_scroll_content_id(id) : 0,
        (cui_box){
            .width = grow_width ? -1
                     : cui_scroll_auto_axis(o, false)
                         ? 0
                         : fmaxf(g.viewport.width,
                                 cui_scroll_component_positive(o.content_width, g.viewport.width)),
            .height = fit_content_height || cui_scroll_auto_axis(o, true)
                          ? 0
                          : fmaxf(g.viewport.height, cui_scroll_component_positive(
                                                         o.content_height, g.viewport.height)),
            .row = o.content_row,
            .gap = isfinite(o.gap) && o.gap > 0 ? o.gap : 0});
    return true;
}
bool cui_scrollable_begin(cui_context *ui, cui_id id, const cui_theme *t, cui_scroll_state *s,
                          cui_scroll_options o) {
    return cui_scrollable_begin_layout(ui, id, t, s, o, false, false, (cui_scroll_key_route){0});
}
bool cui_scroll_private_begin_with_keys(cui_context *ui, cui_id id, const cui_theme *theme,
                                        cui_scroll_state *state, cui_scroll_options options,
                                        cui_scroll_key_route keys) {
    return cui_scrollable_begin_layout(ui, id, theme, state, options, false, false, keys);
}
bool cui_scrollable_fit_width(cui_context *ui, cui_scroll_state *state,
                              cui_scroll_options *options) {
    if (!state || !options || !cui_frame_is_submitting(ui))
        return false;
    float width;
    if (!cui_core_query_column_inner_width(ui, &width))
        return true;
    if (width == 0) {
        state->dragging_x = state->dragging_y = false;
        return false;
    }
    options->width = width;
    return true;
}
bool cui_scroll_private_begin_vertical_grow(cui_context *ui, cui_id id, const cui_theme *t,
                                            cui_scroll_state *s, cui_scroll_options o) {
    return cui_scrollable_begin_layout(ui, id, t, s, o, true, false, (cui_scroll_key_route){0});
}
bool cui_scroll_private_begin_virtual(cui_context *ui, cui_id id, const cui_theme *t,
                                      cui_scroll_state *s, cui_scroll_options o) {
    return cui_scrollable_begin_layout(ui, id, t, s, o, false, true, (cui_scroll_key_route){0});
}
static void cui_scrollbar_paint_boxes(cui_context *ui, cui_id bar, const cui_theme *t,
                                      cui_scroll_options o, bool enabled, float opacity,
                                      cui_box *track, cui_box *thumb) {
    const cui_scrollbar_style *style = o.scrollbar_style;
    *track = (cui_box){
        .background = style && style->custom_track_color ? style->track_color : t->border,
        .radius = style && isfinite(style->track_radius) ? fmaxf(0, style->track_radius) : 0,
        .custom_opacity = true,
        .opacity = opacity};
    if (style && style->no_track)
        track->background.a = 0;
    *thumb = (cui_box){
        .background = style && style->custom_thumb_color ? style->thumb_color
                      : !enabled                         ? t->border
                      : cui_focused(ui) == bar           ? t->focus
                                                         : t->muted,
        .radius = style && isfinite(style->thumb_radius) ? fmaxf(0, style->thumb_radius) : 0};
}

cui_color cui_scroll_private_projected_overlay(cui_context *ui, cui_id owner, cui_id thumb_id,
                                               const cui_theme *theme, cui_scroll_options options,
                                               bool vertical, float opacity) {
    cui_id bar = cui_scrollbar_id(owner, vertical);
    cui_box track, thumb;
    cui_scrollbar_paint_boxes(ui, bar, theme, options, !options.disabled, opacity, &track, &thumb);
    cui_begin_absolute_box(ui, bar, track, (cui_rect){0, 0, 1, 1});
    cui_begin_absolute_box(ui, thumb_id, thumb, (cui_rect){0, 0, 1, 1});
    cui_end_box(ui);
    cui_end_box(ui);
    return thumb.background;
}

float cui_scroll_private_flow_viewport_width(cui_scroll_options options) {
    if (options.hide_scrollbars || !options.vertical)
        return options.width;
    return options.width -
           fminf(cui_scroll_component_positive(options.bar_thickness, 10), options.width * .5f);
}

static float cui_scroll_flow_horizontal_gutter(cui_scroll_options options) {
    return options.horizontal && !options.hide_scrollbars
               ? fminf(cui_scroll_component_positive(options.bar_thickness, 10), options.width * .5f)
               : 0;
}

static cui_scroll_geometry cui_scroll_flow_geometry(cui_scroll_options options) {
    const cui_size viewport = {cui_scroll_private_flow_viewport_width(options),
                               options.height - fminf(cui_scroll_flow_horizontal_gutter(options),
                                                       options.height * .5f)};
    return (cui_scroll_geometry){
        .viewport = viewport,
        .maximum_x = options.horizontal ? fmaxf(0, options.content_width - viewport.width) : 0,
        .maximum_y = options.vertical ? fmaxf(0, options.content_height - viewport.height) : 0,
    };
}

static void cui_scroll_measure_flow_height(float height, const void *payload,
                                           cui_core_vertical_slot *slots, size_t count) {
    (void)count;
    const float gutter = fminf(*(const float *)payload, height * .5f);
    slots[0] = (cui_core_vertical_slot){.height = height - gutter};
    slots[1] = (cui_core_vertical_slot){.height = gutter};
}

void cui_scroll_private_begin_flow_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                     cui_scroll_state *state, cui_scroll_options options,
                                     cui_scroll_key_route keys, bool fill_parent) {
    options = cui_scroll_resolve(theme, options);
    const cui_scroll_geometry estimate = cui_scroll_flow_geometry(options);
    const bool reveal = !options.disabled && (estimate.maximum_x > 0 || estimate.maximum_y > 0);
    if (reveal)
        cui_core_apply_scroll_reveal(ui, id, &state->x, &state->y);
    cui_base_scrollable_geometry(ui, id, state, options, estimate, keys, false);
    cui_scroll_private_begin_flow_shell_y(ui, id, theme, state, options, fill_parent);
}

void cui_scroll_private_begin_flow_shell_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                           const cui_scroll_state *state,
                                           cui_scroll_options options, bool fill_parent) {
    const float width = cui_scroll_private_flow_viewport_width(options);
    const bool reserve_bottom = cui_scroll_flow_horizontal_gutter(options) > 0;
    /* The clip's height comes from the shell. The content minimum does not
     * contribute to the shell's height. */
    cui_begin_box(ui, id,
                  (cui_box){.width = options.width,
                            .height = fill_parent ? 1 : -1,
                            .height_percent = fill_parent,
                            .row = !reserve_bottom,
                            .background = theme->surface,
                            .border = theme->focus});
    cui_begin_box(ui, cui_scroll_viewport_id(id),
                  (cui_box){.width = width,
                            .height = reserve_bottom ? 0 : 1,
                            .fixed_height = reserve_bottom,
                            .height_percent = !reserve_bottom,
                            .clip = true,
                            .offset_x = -state->x,
                            .offset_y = -state->y});
    if (!options.disabled)
        cui_core_mark_scroll_reveal_viewport(ui, id, !options.horizontal);
    cui_begin_box(ui, cui_scroll_content_id(id),
                  (cui_box){.width = fmaxf(width, options.content_width),
                            .height = -1,
                            .row = options.content_row,
                            .gap = options.gap});
    cui_core_set_grow_min_height(ui, options.content_height);
}

bool cui_scroll_private_end_flow_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                   cui_scroll_state *state, cui_scroll_options options,
                                   cui_scroll_y_projection geometry) {
    options = cui_scroll_resolve(theme, options);
    const cui_scroll_geometry estimate = cui_scroll_flow_geometry(options);
    if (cui_base_scrollable_finish_geometry(ui, id, state, options, estimate))
        (void)cui_set_box_scroll_offset(ui, cui_scroll_viewport_id(id), -state->x, -state->y);
    cui_end_box(ui);
    cui_end_box(ui);
    geometry.owner = id;
    geometry.viewport = cui_scroll_viewport_id(id);
    geometry.content = cui_scroll_content_id(id);
    geometry.offset = &state->y;
    geometry.in_flow = true;
    geometry.focus_visible =
        geometry.focus_target && cui_interaction_state(ui, geometry.focus_target).focus_visible;
    geometry.content_height = options.vertical ? options.content_height : 0;
    geometry.horizontal_offset = state->x;
    geometry.horizontal_maximum = estimate.maximum_x;
    const float gutter = cui_scroll_flow_horizontal_gutter(options);
    if (gutter > 0) {
        cui_begin_box(ui, 0, (cui_box){.fixed_height = true});
        cui_end_box(ui);
        geometry.horizontal_bar = cui_scrollbar_id(id, false);
        geometry.horizontal_thumb = geometry.horizontal_bar ^ UINT64_C(0xfa4a79484ce8ec8d);
        const float opacity = cui_scrollbar_opacity(ui, id, geometry.horizontal_bar,
                                                    options.scrollbar_style, state->x,
                                                    state->dragging_x);
        geometry.show_horizontal_bar = opacity > 0;
        cui_scroll_options paint = options;
        paint.disabled |= estimate.maximum_x <= 0;
        (void)cui_scroll_private_projected_overlay(ui, id, geometry.horizontal_thumb, theme, paint,
                                                    false, opacity);
    }
    const bool ok = cui_scroll_private_project_y(ui, theme, state, options, geometry);
    cui_end_box(ui);
    return ok && (gutter <= 0 || cui_core_fit_vertical_children(
                                    ui, id, cui_scroll_measure_flow_height, &gutter, sizeof gutter,
                                    &(const cui_id){0}, 2));
}

void cui_scroll_private_begin_fitted_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                       cui_scroll_state *state, cui_scroll_options options,
                                       bool reserve_track) {
    options = cui_scroll_measured(ui, id, cui_scroll_resolve(theme, options));
    cui_core_apply_scroll_reveal(ui, id, &state->x, &state->y);
    cui_base_scrollable_internal(ui, id, state, options, (cui_scroll_key_route){0}, reserve_track);
    /* Keep the viewport out of intrinsic height calculation. The current
     * header and column set its height after wrapping. */
    cui_begin_box(ui, id,
                  (cui_box){.width = options.width,
                            .fixed_height = true,
                            .row = true,
                            .clip = true,
                            .background = theme->surface});
    cui_begin_box(
        ui, cui_scroll_viewport_id(id),
        (cui_box){.width = -1, .fixed_height = true, .clip = true, .offset_y = -state->y});
    if (!options.disabled)
        cui_core_mark_scroll_reveal_viewport(ui, id, true);
    if (reserve_track)
        cui_core_clip_semantic_descendants(ui, cui_scroll_viewport_id(id), true);
    cui_begin_box(ui, cui_scroll_content_id(id), (cui_box){.width = -1, .gap = options.gap});
}

bool cui_scroll_private_end_fitted_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                     cui_scroll_state *state, cui_scroll_options options,
                                     bool align_virtual_end, cui_scroll_y_projection geometry) {
    options = cui_scroll_measured(ui, id, cui_scroll_resolve(theme, options));
    if (align_virtual_end || options.auto_measure_content)
        cui_base_scrollable_finish(ui, id, state, options);
    /* A measured final group can shift the end relative to the virtual model. */
    const float estimated_range = options.content_height - options.height;
    geometry.align_end = align_virtual_end && estimated_range > 0 && state->y >= estimated_range;
    cui_end_box(ui);
    cui_end_box(ui);
    if (!options.hide_scrollbars) {
        const float thickness = fminf(options.bar_thickness, options.width * .5f);
        cui_begin_box(ui, 0, (cui_box){.width = thickness});
        cui_end_box(ui);
    }
    geometry.owner = id;
    geometry.viewport = cui_scroll_viewport_id(id);
    geometry.content = cui_scroll_content_id(id);
    const bool ok = cui_scroll_private_project_y(ui, theme, state, options, geometry);
    cui_end_box(ui);
    return ok;
}

bool cui_scroll_private_project_y(cui_context *ui, const cui_theme *theme,
                                  const cui_scroll_state *state, cui_scroll_options options,
                                  cui_scroll_y_projection geometry) {
    const cui_scrollbar_style *style = options.scrollbar_style;
    geometry.thickness = geometry.in_flow ? cui_scroll_component_positive(options.bar_thickness, 10)
                                          : options.bar_thickness;
    geometry.min_thumb = cui_scroll_component_positive(style ? style->min_thumb : 0, 12);
    geometry.requested_offset = state->y;
    geometry.disabled = options.disabled;
    geometry.inactive_thumb =
        style && style->custom_thumb_color ? style->thumb_color : theme->border;
    if (!options.hide_scrollbars && (!geometry.in_flow || options.vertical)) {
        geometry.bar = cui_scrollbar_id(geometry.owner, true);
        geometry.thumb = geometry.bar ^ UINT64_C(0xfa4a79484ce8ec8d);
        const float opacity = cui_scrollbar_opacity(ui, geometry.owner, geometry.bar, style,
                                                    state->y, state->dragging_y);
        geometry.show_bar = opacity > 0;
        geometry.active_thumb = cui_scroll_private_projected_overlay(
            ui, geometry.owner, geometry.thumb, theme, options, true, opacity);
    }
    return cui_core_project_scroll_y(ui, geometry);
}

void cui_scrollbar(cui_context *ui, cui_id id, const cui_theme *t, const cui_scroll_state *s,
                   cui_scroll_geometry g, cui_scroll_options o, bool vertical) {
    if (!ui || !id || !t || !s)
        return;
    o = cui_scroll_resolve(t, o);
    if (o.hide_scrollbars)
        return;
    float width = cui_scroll_component_positive(o.width, 320);
    float height = cui_scroll_component_positive(o.height, 240);
    float bar = vertical ? width - g.viewport.width : height - g.viewport.height;
    float length = vertical ? g.viewport.height : g.viewport.width;
    float value = vertical ? s->y : s->x;
    float maximum = vertical ? g.maximum_y : g.maximum_x;
    cui_rect thumb = cui_scrollbar_thumb_ex(
        (cui_rect){0, 0, vertical ? bar : length, vertical ? length : bar}, value, length,
        length + maximum, vertical, o.scrollbar_style ? o.scrollbar_style->min_thumb : 0);
    float start = vertical ? thumb.y : thumb.x;
    cui_id bar_id = cui_scrollbar_id(id, vertical);
    const cui_scrollbar_style *style = o.scrollbar_style;
    float opacity = cui_scrollbar_opacity(ui, id, bar_id, style, value,
                                          vertical ? s->dragging_y : s->dragging_x);
    cui_box track, fill;
    cui_scrollbar_paint_boxes(ui, bar_id, t, o, !o.disabled && maximum > 0, opacity, &track, &fill);
    track.width = vertical ? bar : length;
    track.height = vertical ? length : bar;
    track.row = !vertical;
    cui_begin_box(ui, bar_id, track);
    if (start > 0) {
        cui_begin_box(ui, 0,
                      (cui_box){.width = vertical ? bar : start, .height = vertical ? start : bar});
        cui_end_box(ui);
    }
    fill.width = thumb.w;
    fill.height = thumb.h;
    cui_begin_box(ui, 0, fill);
    cui_end_box(ui);
    cui_end_box(ui);
}
void cui_scrollable_end(cui_context *ui, cui_id id, const cui_theme *t, const cui_scroll_state *s,
                        cui_scroll_options o) {
    o = cui_scroll_measured(ui, id, cui_scroll_resolve(t, o));
    cui_scroll_geometry g = cui_scroll_layout(o);
    cui_end_box(ui); /* content */
    cui_end_box(ui); /* viewport */
    if (o.vertical && !o.hide_scrollbars)
        cui_scrollbar(ui, id, t, s, g, o, true);
    cui_end_box(ui); /* body row */
    if (o.horizontal && !o.hide_scrollbars)
        cui_scrollbar(ui, id, t, s, g, o, false);
    cui_end_box(ui); /* root */
}

void cui_scrollable_end_ex(cui_context *ui, cui_id id, const cui_theme *t, cui_scroll_state *s,
                           cui_scroll_options o) {
    if (!ui || !id || !t || !s)
        return;
    o = cui_scroll_measured(ui, id, cui_scroll_resolve(t, o));
    cui_base_scrollable_finish(ui, id, s, o);
    cui_set_box_scroll_offset(ui, cui_scroll_viewport_id(id), -s->x, -s->y);
    cui_scrollable_end(ui, id, t, s, o);
}
void cui_scrollable_end_reveal_y(cui_context *ui, cui_id id, const cui_theme *t,
                                 cui_scroll_state *s, cui_scroll_options o, cui_id target) {
    cui_scrollable_end_ex(ui, id, t, s, o);
    if (!ui || !id || !t || !s || !target || o.disabled || o.horizontal ||
        !cui_scroll_auto_axis(o, true))
        return;
    cui_scroll_clamp_v1 clamp = {.struct_size = sizeof clamp,
                                 .version = CUI_SCROLL_LAYOUT_VERSION_1,
                                 .axes = CUI_SCROLL_CLAMP_Y,
                                 .viewport = cui_scroll_viewport_id(id),
                                 .content = cui_scroll_content_id(id)};
    (void)cui_core_layout_scroll_clamp_reveal(ui, &clamp, &s->y, target, id);
}
void cui_scrollbar_overlay_paint(cui_context *ui, cui_id id, const cui_theme *theme, float x,
                                 float y, cui_rect viewport, cui_size content,
                                 cui_scroll_options o) {
    if (!ui || !id || !theme || !isfinite(x) || !isfinite(y) || !isfinite(viewport.x) ||
        !isfinite(viewport.y) || !isfinite(viewport.w) || !isfinite(viewport.h) ||
        viewport.w <= 0 || viewport.h <= 0 || !isfinite(content.width) ||
        !isfinite(content.height) || content.width < 0 || content.height < 0)
        return;
    o = cui_scroll_resolve(theme, o);
    if (!cui_scroll_overlay_enabled(o))
        return;
    cui_scroll_state *state =
        cui_resource_get(ui, id, CUI_SCROLL_OVERLAY_STATE, sizeof(*state), NULL, NULL);
    if (!state)
        return;
    float bar = fminf(cui_scroll_component_positive(o.bar_thickness, 10),
                      fminf(viewport.w, viewport.h) * .5f);
    cui_scroll_geometry g = {.viewport = {viewport.w, viewport.h},
                             .maximum_x = o.horizontal ? fmaxf(0, content.width - viewport.w) : 0,
                             .maximum_y = o.vertical ? fmaxf(0, content.height - viewport.h) : 0};
    state->x = fminf(fmaxf(0, x), g.maximum_x);
    state->y = fminf(fmaxf(0, y), g.maximum_y);
    o.width = viewport.w + bar;
    o.height = viewport.h + bar;
    if (o.vertical && g.maximum_y > 0) {
        cui_begin_absolute_box(
            ui, 0, (cui_box){0},
            (cui_rect){viewport.x + viewport.w - bar, viewport.y, bar, viewport.h});
        cui_scrollbar(ui, id, theme, state, g, o, true);
        cui_end_box(ui);
    }
    if (o.horizontal && g.maximum_x > 0) {
        cui_begin_absolute_box(
            ui, 0, (cui_box){0},
            (cui_rect){viewport.x, viewport.y + viewport.h - bar, viewport.w, bar});
        cui_scrollbar(ui, id, theme, state, g, o, false);
        cui_end_box(ui);
    }
}
bool cui_scrollbar_overlay(cui_context *ui, cui_id id, const cui_theme *theme, float *x, float *y,
                           cui_rect viewport, cui_size content, cui_scroll_options o) {
    o = cui_scroll_resolve(theme, o);
    bool changed = cui_base_scrollbar_overlay(ui, id, x, y, viewport, content, o);
    if (x && y)
        cui_scrollbar_overlay_paint(ui, id, theme, *x, *y, viewport, content, o);
    return changed;
}

static bool cui_scrollable_begin_observed(cui_context *ui, cui_id id, const cui_theme *theme,
                                          cui_scroll_state *state, cui_scroll_options options,
                                          cui_scroll_event_scope *scope, bool keyboard) {
    if (!ui || !id || !theme || !state || !scope || scope->private_active ||
        !cui_frame_is_submitting(ui))
        return false;
    cui_scroll_event_scope admitted;
    memset(&admitted, 0, sizeof(admitted));
    admitted.private_context = ui;
    admitted.private_state = state;
    admitted.private_owner = id;
    admitted.private_frame = cui_frame_sequence(ui);
    admitted.private_entry = (cui_scroll_offset){state->x, state->y};
    admitted.private_active = admitted.private_styled = true;
    if (!cui_scroll_private_begin_with_keys(ui, id, theme, state, options,
                                            (cui_scroll_key_route){.target = keyboard ? id : 0}))
        return false;
    *scope = admitted;
    return true;
}

bool cui_scrollable_begin_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                 cui_scroll_state *state, cui_scroll_options options,
                                 cui_scroll_event_scope *scope) {
    return cui_scrollable_begin_observed(ui, id, theme, state, options, scope, false);
}
bool cui_scrollable_begin_keyboard_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                      cui_scroll_state *state, cui_scroll_options options,
                                      cui_scroll_event_scope *scope) {
    if (!scope)
        return cui_scroll_private_begin_with_keys(ui, id, theme, state, options,
                                                  (cui_scroll_key_route){.target = id});
    return cui_scrollable_begin_observed(ui, id, theme, state, options, scope, true);
}

cui_scroll_event_result cui_scrollable_end_events(cui_context *ui, cui_id id,
                                                  const cui_theme *theme, cui_scroll_state *state,
                                                  cui_scroll_options options,
                                                  cui_scroll_event_scope *scope,
                                                  cui_scroll_handler handler) {
    cui_scroll_event_result result;
    memset(&result, 0, sizeof(result));
    if (!ui || !id || !theme || !state || !scope || !scope->private_active ||
        !scope->private_styled || scope->private_context != ui || scope->private_owner != id ||
        scope->private_state != state || !cui_frame_is_submitting(ui) ||
        scope->private_frame != cui_frame_sequence(ui))
        return result;
    cui_scrollable_end_ex(ui, id, theme, state, options);
    /* Same aggregate policy as Base, after Styled translation/paint/closure.
     * Do not call the Base event finalizer here: it would reduce finish twice. */
    cui_scroll_change change;
    memset(&change, 0, sizeof(change));
    change.has_previous = isfinite(scope->private_entry.x) && isfinite(scope->private_entry.y);
    if (change.has_previous)
        change.previous = scope->private_entry;
    change.value = (cui_scroll_offset){state->x, state->y};
    uint64_t frame = scope->private_frame;
    scope->private_active = false;
    if (!isfinite(change.value.x) || !isfinite(change.value.y))
        return result;
    result.valid = true;
    result.changed = !change.has_previous || change.previous.x != change.value.x ||
                     change.previous.y != change.value.y;
    if (result.changed && frame && handler.on_change) {
        (void)cui_component_event_init(&change.event, CUI_COMPONENT_EVENT_CHANGE, id,
                                       CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        change.event.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
        change.event.frame_sequence = frame;
        result.change_count = 1;
        handler.on_change(handler.user, &change);
    }
    return result;
}
