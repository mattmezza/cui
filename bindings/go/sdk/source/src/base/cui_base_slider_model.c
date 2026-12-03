/* SPDX-License-Identifier: MIT */
#include "cui_base_slider_model_internal.h"
#include <math.h>
#include <string.h>
static const cui_id cui_slider_ui_salts[4] = {
    UINT64_C(0x375dfbd2d0c9e417), UINT64_C(0x483ac2569bfde032), UINT64_C(0x5f6e9231a8b7cd04),
    UINT64_C(0x6a2d71c3f985be40)};
cui_id cui_base_slider_model_part_id_v1(cui_id owner, uint32_t part) {
    if (!owner || part > CUI_SLIDER_MODEL_END_THUMB)
        return 0;
    if (!part)
        return owner;
    cui_id salt = cui_slider_ui_salts[part - 1], id = owner ^ salt;
    return id ? id : ~salt;
}
static bool cui_slider_ui_number(float x) {
    return isfinite(x) && x >= 0;
}
static bool cui_slider_ui_box_valid(cui_box b) {
    if (b.custom_corners) {
        if (!cui_slider_ui_number(b.corner_radii.top_left) ||
            !cui_slider_ui_number(b.corner_radii.top_right) ||
            !cui_slider_ui_number(b.corner_radii.bottom_left) ||
            !cui_slider_ui_number(b.corner_radii.bottom_right))
            return false;
    } else if (!cui_slider_ui_number(b.radius))
        return false;
    if (b.custom_border_edges) {
        if (!cui_slider_ui_number(b.border_edges.left) ||
            !cui_slider_ui_number(b.border_edges.right) ||
            !cui_slider_ui_number(b.border_edges.top) ||
            !cui_slider_ui_number(b.border_edges.bottom))
            return false;
    } else if (!cui_slider_ui_number(b.border_width))
        return false;
    return !b.custom_opacity || (cui_slider_ui_number(b.opacity) && b.opacity <= 1);
}
static cui_box cui_slider_ui_appearance(cui_box b) {
    return (cui_box){.background = b.background,
                     .border = b.border,
                     .border_width = b.border_width,
                     .radius = b.radius,
                     .corner_radii = b.corner_radii,
                     .custom_corners = b.custom_corners,
                     .border_edges = b.border_edges,
                     .custom_border_edges = b.custom_border_edges,
                     .opacity = b.opacity,
                     .custom_opacity = b.custom_opacity};
}
static bool cui_slider_ui_layout_valid(const cui_base_slider_model_layout_v1 *l, uint32_t kind) {
    return l && l->version == 1 && l->struct_size == sizeof(*l) && !l->reserved &&
           isfinite(l->length) && l->length > 0 && isfinite(l->cross_extent) &&
           l->cross_extent > 0 && isfinite(l->track_extent) && l->track_extent > 0 &&
           isfinite(l->thumb_extent) && l->thumb_extent > 0 &&
           cui_slider_ui_number(l->axis_inset) && l->axis_inset < l->length * .5f &&
           l->cross_extent >= l->track_extent && l->cross_extent >= l->thumb_extent &&
           cui_slider_ui_box_valid(l->root) && cui_slider_ui_box_valid(l->track) &&
           cui_slider_ui_box_valid(l->fill) &&
           (kind == CUI_SLIDER_MODEL_SINGLE || cui_slider_ui_box_valid(l->start_thumb)) &&
           cui_slider_ui_box_valid(l->end_thumb);
}
static bool cui_slider_ui_string(cui_str s) {
    return !s.length || s.data;
}
static bool cui_slider_ui_domain_equal(cui_slider_model_domain_v1 a, cui_slider_model_domain_v1 b) {
    return a.minimum == b.minimum && a.maximum == b.maximum && a.step == b.step &&
           a.scale == b.scale;
}
static bool cui_slider_ui_state_valid(const cui_slider_model_state_v1 *s) {
    if (!s || s->version != 1 || s->struct_size != sizeof(*s) ||
        (s->flags & ~CUI_SLIDER_MODEL_DRAGGING))
        return false;
    if (!(s->flags & CUI_SLIDER_MODEL_DRAGGING))
        return true;
    if (s->active_thumb > CUI_SLIDER_MODEL_END || !s->owner || !s->captured_target ||
        s->pointer_type > CUI_POINTER_PEN || s->gesture_orientation > CUI_SLIDER_MODEL_VERTICAL ||
        !cui_slider_model_value_valid_v1(s->gesture_domain, s->start) ||
        !cui_slider_model_value_valid_v1(s->gesture_domain, s->preview) ||
        s->start.kind != s->preview.kind ||
        (s->start.kind == CUI_SLIDER_MODEL_SINGLE && s->active_thumb != CUI_SLIDER_MODEL_END))
        return false;
    return s->captured_target == s->owner ||
           s->captured_target ==
               cui_base_slider_model_part_id_v1(s->owner, CUI_SLIDER_MODEL_END_THUMB) ||
           (s->start.kind == CUI_SLIDER_MODEL_RANGE &&
            s->captured_target ==
                cui_base_slider_model_part_id_v1(s->owner, CUI_SLIDER_MODEL_START_THUMB));
}
static bool cui_slider_ui_dragging(const cui_slider_model_state_v1 *s) {
    return (s->flags & CUI_SLIDER_MODEL_DRAGGING) != 0;
}
static double cui_slider_ui_value(cui_slider_model_value_v1 v, uint32_t thumb) {
    return thumb == CUI_SLIDER_MODEL_START ? v.start : v.end;
}
static double cui_slider_ui_fraction(cui_slider_model_domain_v1 d, double value) {
    double fraction = 0;
    (void)cui_slider_model_to_fraction_v1(d, value, &fraction);
    return fraction;
}
static cui_rect cui_slider_ui_rect(uint32_t orientation, float axis, float cross, float length,
                                   float width) {
    return orientation == CUI_SLIDER_MODEL_HORIZONTAL ? (cui_rect){axis, cross, length, width}
                                                      : (cui_rect){cross, axis, width, length};
}
static void cui_slider_ui_part(cui_context *ui, cui_id id, cui_box style, cui_rect rect) {
    cui_begin_absolute_box(ui, id, cui_slider_ui_appearance(style), rect);
    cui_end_box(ui);
}
static void cui_slider_ui_paint(cui_context *ui, const cui_id ids[5],
                                cui_slider_model_value_v1 value, cui_slider_model_options_v1 o,
                                cui_base_slider_model_layout_v1 l) {
    float travel = l.length - 2 * l.axis_inset, mid = l.cross_extent * .5f;
    double start =
        value.kind == CUI_SLIDER_MODEL_RANGE ? cui_slider_ui_fraction(o.domain, value.start) : 0;
    double end = cui_slider_ui_fraction(o.domain, value.end);
    float a = l.axis_inset + (float)start * travel, b = l.axis_inset + (float)end * travel;
    float fill_a =
        value.kind == CUI_SLIDER_MODEL_SINGLE && (o.flags & CUI_SLIDER_MODEL_REVERSE_FILL_BIT) ? b
                                                                                               : a;
    float fill_b =
        value.kind == CUI_SLIDER_MODEL_SINGLE && (o.flags & CUI_SLIDER_MODEL_REVERSE_FILL_BIT)
            ? l.length - l.axis_inset
            : b;
    float physical_a = o.orientation == CUI_SLIDER_MODEL_VERTICAL ? l.length - fill_b : fill_a;
    cui_slider_ui_part(ui, ids[CUI_SLIDER_MODEL_TRACK], l.track,
                       cui_slider_ui_rect(o.orientation, l.axis_inset, mid - l.track_extent * .5f,
                                          travel, l.track_extent));
    cui_slider_ui_part(ui, ids[CUI_SLIDER_MODEL_FILL], l.fill,
                       cui_slider_ui_rect(o.orientation, physical_a, mid - l.track_extent * .5f,
                                          fill_b - fill_a, l.track_extent));
    cui_box styles[2] = {l.start_thumb, l.end_thumb};
    for (uint32_t thumb = value.kind == CUI_SLIDER_MODEL_SINGLE ? 1u : 0u; thumb < 2; ++thumb) {
        float center = thumb ? b : a;
        if (o.orientation == CUI_SLIDER_MODEL_VERTICAL)
            center = l.length - center;
        cui_box style = o.flags & CUI_SLIDER_MODEL_DISABLED_BIT ? (cui_box){0} : styles[thumb];
        cui_slider_ui_part(ui, ids[CUI_SLIDER_MODEL_START_THUMB + thumb], style,
                           cui_slider_ui_rect(o.orientation, center - l.thumb_extent * .5f,
                                              mid - l.thumb_extent * .5f, l.thumb_extent,
                                              l.thumb_extent));
    }
}
typedef struct {
    cui_context *ui;
    cui_id owner;
    cui_slider_model_value_v1 current;
    cui_slider_model_options_v1 options;
    cui_slider_model_state_v1 *state;
    cui_slider_model_handler_v1 handler;
    cui_slider_model_result_v1 *result;
} cui_slider_ui_dispatch;
static bool cui_slider_ui_emit(cui_slider_ui_dispatch *d, uint32_t phase, uint32_t reason,
                               uint32_t thumb, cui_slider_model_value_v1 requested,
                               const cui_event *input, size_t index, double numeric_value) {
    if (!d->handler.callback)
        return true;
    if (!cui_frame_input_snapshot_ready(d->ui) || cui_last_error(d->ui) != CUI_OK)
        return false;
    cui_slider_model_request_v1 request;
    memset(&request, 0, sizeof request);
    request.version = 1;
    request.struct_size = sizeof request;
    request.phase = phase;
    request.reason = reason;
    request.thumb = thumb;
    request.submission_frame = d->result->submission_frame;
    request.request_sequence = ++d->state->request_sequence;
    request.source_generation = d->options.source_generation;
    request.current = d->current;
    request.requested = requested;
    if (requested.kind == CUI_SLIDER_MODEL_SINGLE)
        request.requested.start = 0;
    request.domain = d->options.domain;
    request.gesture_domain = d->state->gesture_domain;
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN;
    cui_id target = d->owner;
    if (input) {
        request.input.flags = CUI_SLIDER_MODEL_HAS_INPUT;
        request.input.type = input->type;
        target = cui_event_target(d->ui, index);
        if (input->type == CUI_EVENT_ACCESSIBILITY_ACTION) {
            source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
            request.input.accessibility_action = input->accessibility_action;
            request.input.accessibility_target = input->accessibility_target;
            if (input->accessibility_action == CUI_ACCESSIBILITY_SET_VALUE) {
                request.input.flags |= CUI_SLIDER_MODEL_HAS_NUMERIC_VALUE;
                request.input.accessibility_value = numeric_value;
            }
        } else if (input->type == CUI_EVENT_KEY_DOWN) {
            source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
            request.input.key = input->key;
            request.input.modifiers = input->modifiers;
            request.input.repeat = input->repeat;
        } else {
            if (input->type != CUI_EVENT_CANCEL)
                source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            request.input.x = input->x;
            request.input.y = input->y;
            request.input.modifiers = input->modifiers;
            request.input.pointer_type = input->pointer_type;
            request.input.pointer_button = input->pointer_button;
            request.input.pointer_id = input->pointer_id;
            request.input.pointer_device = input->pointer_device;
        }
    }
    cui_component_event_kind kind = phase == CUI_SLIDER_MODEL_UPDATE ? CUI_COMPONENT_EVENT_REQUEST
                                    : phase == CUI_SLIDER_MODEL_COMMIT
                                        ? CUI_COMPONENT_EVENT_COMMIT
                                        : CUI_COMPONENT_EVENT_LIFECYCLE;
    (void)cui_component_event_init(&request.event, kind, target, source);
    if (input)
        (void)cui_component_event_set_frame_index(&request.event, request.submission_frame, index);
    uint64_t *count = phase == CUI_SLIDER_MODEL_BEGIN    ? &d->result->begin_count
                      : phase == CUI_SLIDER_MODEL_UPDATE ? &d->result->request_count
                      : phase == CUI_SLIDER_MODEL_COMMIT ? &d->result->commit_count
                                                         : &d->result->cancel_count;
    if (*count == UINT64_MAX)
        d->result->flags |= CUI_SLIDER_MODEL_COUNT_OVERFLOW;
    else
        ++*count;
    d->handler.callback(d->handler.user, &request);
    return cui_frame_input_snapshot_ready(d->ui) && cui_last_error(d->ui) == CUI_OK;
}
static bool cui_slider_ui_caps(cui_context *ui, const cui_id ids[5], uint32_t kind, bool enabled) {
    for (uint32_t thumb = kind == CUI_SLIDER_MODEL_SINGLE ? 1u : 0u; thumb < 2; ++thumb)
        if (!cui_set_accessibility_numeric_actions(ui, ids[CUI_SLIDER_MODEL_START_THUMB + thumb],
                                                   enabled ? 7u : 0u))
            return false;
    return true;
}
static void cui_slider_ui_cancel(cui_slider_ui_dispatch *d, uint32_t reason,
                                 cui_slider_model_value_v1 *intention, const cui_event *input,
                                 size_t index) {
    cui_slider_model_state_v1 *s = d->state;
    cui_slider_model_value_v1 captured = s->start;
    s->flags &= ~CUI_SLIDER_MODEL_DRAGGING;
    s->preview = captured;
    (void)cui_slider_ui_emit(d, CUI_SLIDER_MODEL_CANCEL, reason, s->active_thumb, captured, input,
                             index, 0);
    *intention = captured.kind == d->current.kind &&
                         cui_slider_model_value_valid_v1(d->options.domain, captured)
                     ? captured
                     : d->current;
}
static bool cui_slider_ui_pointer_matches(const cui_slider_model_state_v1 *s, cui_event e) {
    return s->pointer_type == (uint32_t)e.pointer_type && s->pointer_id == e.pointer_id &&
           s->pointer_device == e.pointer_device;
}
static double cui_slider_ui_pointer_fraction(cui_rect track, uint32_t axis, cui_event e) {
    double value = axis == CUI_SLIDER_MODEL_HORIZONTAL
                       ? ((double)e.x - track.x) / track.w
                       : ((double)track.y + track.h - e.y) / track.h;
    return fmax(0, fmin(1, value));
}
static bool cui_slider_ui_command(cui_slider_ui_dispatch *d, uint32_t thumb, double requested,
                                  cui_slider_model_value_v1 *intention, const cui_event *e,
                                  size_t index, double raw_numeric) {
    cui_slider_model_value_v1 before = *intention, next;
    if (!cui_slider_model_value_constrain_v1(d->options.domain, before, thumb, requested, &next))
        return false;
    *intention = next;
    d->state->active_thumb = thumb;
    d->state->gesture_domain = d->options.domain;
    return cui_slider_ui_emit(d, CUI_SLIDER_MODEL_BEGIN, CUI_SLIDER_MODEL_INPUT, thumb, before, e,
                              index, raw_numeric) &&
           cui_slider_ui_emit(d, CUI_SLIDER_MODEL_UPDATE, CUI_SLIDER_MODEL_INPUT, thumb, next, e,
                              index, raw_numeric) &&
           cui_slider_ui_emit(d, CUI_SLIDER_MODEL_COMMIT, CUI_SLIDER_MODEL_INPUT, thumb, next, e,
                              index, raw_numeric);
}
static double cui_slider_ui_increment(cui_slider_model_domain_v1 d, double current, bool increase) {
    double amount = d.step > 0 ? d.step : (d.maximum - d.minimum) / 100;
    if (increase)
        return amount >= d.maximum - current ? d.maximum : current + amount;
    return amount >= current - d.minimum ? d.minimum : current - amount;
}
static uint32_t cui_slider_ui_nearest(cui_context *ui, const cui_id ids[5],
                                      cui_slider_model_value_v1 confirmed,
                                      cui_slider_model_options_v1 o, cui_rect track, cui_event e) {
    if (confirmed.kind == CUI_SLIDER_MODEL_SINGLE)
        return CUI_SLIDER_MODEL_END;
    double centers[2];
    for (uint32_t thumb = 0; thumb < 2; ++thumb) {
        cui_id id = ids[CUI_SLIDER_MODEL_START_THUMB + thumb];
        cui_rect bounds = cui_bounds(ui, id);
        if (bounds.w > 0 && bounds.h > 0) {
            centers[thumb] = o.orientation == CUI_SLIDER_MODEL_HORIZONTAL
                                 ? (double)bounds.x + bounds.w * .5
                                 : (double)bounds.y + bounds.h * .5;
        } else {
            /* A newly introduced Range thumb has no previous semantic. Root
             * track input may still select its entry fraction on the prior axis. */
            double u = cui_slider_ui_fraction(o.domain, cui_slider_ui_value(confirmed, thumb));
            centers[thumb] = o.orientation == CUI_SLIDER_MODEL_HORIZONTAL
                                 ? track.x + u * track.w
                                 : track.y + (1 - u) * track.h;
        }
    }
    double point = o.orientation == CUI_SLIDER_MODEL_HORIZONTAL ? e.x : e.y;
    return fabs(point - centers[0]) < fabs(point - centers[1]) ? CUI_SLIDER_MODEL_START
                                                               : CUI_SLIDER_MODEL_END;
}
static bool cui_slider_ui_register(cui_context *ui, const cui_id ids[5],
                                   cui_slider_model_value_v1 value, cui_slider_model_options_v1 o,
                                   bool readonly, bool writable, bool phase, bool capabilities) {
    bool disabled = (o.flags & CUI_SLIDER_MODEL_DISABLED_BIT) != 0;
    (void)cui_interact(ui, ids[0], CUI_ROLE_GROUP, o.name, disabled, false, 0);
    cui_set_semantic_details(
        ui, ids[0], (cui_semantic_details){.focusable = true, .touch_drag_priority = writable});
    cui_set_tab_stop(ui, ids[0], false);
    for (uint32_t thumb = value.kind == CUI_SLIDER_MODEL_SINGLE ? 1u : 0u; thumb < 2; ++thumb) {
        cui_id id = ids[CUI_SLIDER_MODEL_START_THUMB + thumb];
        cui_str name = thumb ? o.end_name : o.start_name;
        if (!name.length)
            name = o.name;
        cui_slider_model_domain_v1 linear = o.domain;
        linear.scale = CUI_SLIDER_MODEL_LINEAR;
        float numeric = (float)cui_slider_ui_fraction(linear, cui_slider_ui_value(value, thumb));
        (void)cui_interact(ui, id, CUI_ROLE_SLIDER, name, disabled, false, numeric);
        cui_set_semantic_details(
            ui, id,
            (cui_semantic_details){.parent = ids[0],
                                   .orientation = o.orientation == CUI_SLIDER_MODEL_VERTICAL
                                                      ? CUI_ORIENTATION_VERTICAL
                                                      : CUI_ORIENTATION_HORIZONTAL,
                                   .minimum = 0,
                                   .maximum = 1,
                                   .readonly = readonly || o.domain.minimum == o.domain.maximum,
                                   .description = thumb ? o.end_description : o.start_description,
                                   .touch_drag_priority = writable});
    }
    return cui_last_error(ui) == CUI_OK &&
           (!phase || cui_slider_ui_caps(ui, ids, value.kind, capabilities));
}
cui_slider_model_result_v1 cui_base_slider_model_validate_internal(
    cui_context *ui, cui_id owner, cui_slider_model_value_v1 confirmed,
    const cui_slider_model_state_v1 *state, const cui_slider_model_options_v1 *options,
    const cui_base_slider_model_layout_v1 *layout, cui_slider_model_handler_v1 handler,
    cui_id ids[5]) {
    cui_slider_model_result_v1 result = {
        .version = 1, .struct_size = sizeof result, .status = CUI_SLIDER_MODEL_INVALID_ARGUMENT};
    if (!ui || !owner || !options || !state || !layout || options->version != 1 ||
        options->struct_size != sizeof(*options) || state->version != 1 ||
        state->struct_size != sizeof(*state) || (options->flags & ~UINT32_C(7)) ||
        options->orientation > CUI_SLIDER_MODEL_VERTICAL ||
        !cui_slider_model_value_valid_v1(options->domain, confirmed) ||
        !cui_slider_ui_layout_valid(layout, confirmed.kind) ||
        !cui_slider_ui_string(options->name) || !cui_slider_ui_string(options->start_name) ||
        !cui_slider_ui_string(options->end_name) ||
        !cui_slider_ui_string(options->start_description) ||
        !cui_slider_ui_string(options->end_description))
        return result;
    result.status = CUI_SLIDER_MODEL_INVALID_STATE;
    if (!cui_frame_is_submitting(ui) || !cui_slider_ui_state_valid(state) ||
        (state->owner && state->owner != owner) ||
        (!state->owner && (state->last_painted_frame || state->request_sequence)))
        return result;
    uint64_t frame = cui_frame_sequence(ui);
    if (frame && state->owner && state->last_painted_frame == frame)
        return result;
    if (frame) {
        size_t semantic_count;
        const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
        for (size_t i = 0; i < semantic_count; ++i)
            if (semantics[i].id == owner)
                return result; /* Also catches repeated geometry-only recovery. */
    }
    size_t count = 0;
    (void)cui_frame_events(ui, &count);
    const uint64_t event_count = (uint64_t)count;
    if (frame && handler.callback &&
        (event_count > (UINT64_MAX - 1) / 3 ||
         state->request_sequence > UINT64_MAX - (3 * event_count + 1))) {
        result.status = CUI_SLIDER_MODEL_SEQUENCE_EXHAUSTED;
        return result;
    }
    for (uint32_t part = 0; part < 5; ++part) {
        ids[part] = cui_base_slider_model_part_id_v1(owner, part);
        for (uint32_t other = 0; other < part; ++other)
            if (!ids[part] || ids[part] == ids[other]) {
                result.status = CUI_SLIDER_MODEL_INVALID_ARGUMENT;
                return result;
            }
    }
    result.flags = CUI_SLIDER_MODEL_VALID;
    result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
    if (cui_last_error(ui) != CUI_OK)
        return result;
    result.status = CUI_SLIDER_MODEL_OK;
    return result;
}
cui_slider_model_result_v1 cui_base_slider_model_present_internal(
    cui_context *ui, cui_id owner, cui_slider_model_value_v1 confirmed,
    cui_slider_model_state_v1 *state, const cui_slider_model_options_v1 *options,
    const cui_base_slider_model_layout_v1 *layout, cui_slider_model_handler_v1 handler,
    const cui_slider_model_presentation_internal *presentation) {
    cui_id ids[5];
    cui_slider_model_result_v1 result = cui_base_slider_model_validate_internal(
        ui, owner, confirmed, state, options, layout, handler, ids);
    if (result.status != CUI_SLIDER_MODEL_OK)
        return result;
    /* Private policy is snapshotted before any application callback. */
    cui_slider_model_presentation_internal policy = {0};
    if (presentation)
        policy = *presentation;
    cui_slider_model_options_v1 o = *options;
    cui_base_slider_model_layout_v1 l = *layout;
    if (confirmed.kind == CUI_SLIDER_MODEL_SINGLE)
        confirmed.start = 0;
    uint64_t frame = cui_frame_sequence(ui);
    size_t count = 0;
    const cui_event *events = cui_frame_events(ui, &count);
    result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
    bool phase = frame != 0, ready = cui_frame_input_snapshot_ready(ui);
    bool modal = phase && cui_pointer_scope_allowed(ui, 0);
    bool readonly = (o.flags & CUI_SLIDER_MODEL_READONLY_BIT) || !handler.callback;
    bool writable = !(o.flags & CUI_SLIDER_MODEL_DISABLED_BIT) && !readonly &&
                    o.domain.minimum != o.domain.maximum;
    cui_rect prior_track = cui_bounds(ui, ids[CUI_SLIDER_MODEL_TRACK]);
    bool prior_owner = state->owner == owner;
    cui_box root = cui_slider_ui_appearance(l.root);
    root.width = o.orientation == CUI_SLIDER_MODEL_HORIZONTAL ? l.length : l.cross_extent;
    root.height = o.orientation == CUI_SLIDER_MODEL_HORIZONTAL ? l.cross_extent : l.length;
    root.fixed_width = root.fixed_height = true;
    if (presentation)
        root = policy.root;
    cui_begin_box(ui, owner, root);
    result.flags |= CUI_SLIDER_MODEL_SUBMITTED;
    result.submission_frame = frame;
    if (!cui_slider_ui_register(ui, ids, confirmed, o, readonly, writable, phase,
                                phase && modal && writable && !cui_slider_ui_dragging(state)))
        goto finish;
    result.status = CUI_SLIDER_MODEL_OK;
    /* Geometry-only recovery never renews an existing state-frame/gesture. */
    if (!phase || !modal || (!ready && state->owner))
        goto finish;
    if (!ready) { /* Initial healthy geometry/ownership, not input admission. */
        state->owner = owner;
        state->last_painted_frame = frame;
        if (state->active_thumb > CUI_SLIDER_MODEL_END || confirmed.kind == CUI_SLIDER_MODEL_SINGLE)
            state->active_thumb = CUI_SLIDER_MODEL_END;
        goto finish;
    }
    cui_slider_model_value_v1 intention =
        cui_slider_ui_dragging(state) ? state->preview : confirmed;
    cui_slider_ui_dispatch dispatch = {ui, owner, confirmed, o, state, handler, &result};
    bool adjacent =
        !state->last_painted_frame ||
        frame == (state->last_painted_frame == UINT64_MAX ? 1 : state->last_painted_frame + 1);
    uint32_t cancel = UINT32_MAX;
    if (cui_slider_ui_dragging(state)) {
        if (o.flags & CUI_SLIDER_MODEL_DISABLED_BIT)
            cancel = CUI_SLIDER_MODEL_DISABLED;
        else if (readonly)
            cancel = CUI_SLIDER_MODEL_READONLY;
        else if (o.domain.minimum == o.domain.maximum)
            cancel = CUI_SLIDER_MODEL_ZERO_SPAN;
        else if (o.source_generation != state->source_generation)
            cancel = CUI_SLIDER_MODEL_SOURCE_REPLACED;
        else if (confirmed.kind != state->preview.kind)
            cancel = CUI_SLIDER_MODEL_MODE_CHANGED;
        else if (!cui_slider_ui_domain_equal(o.domain, state->gesture_domain))
            cancel = CUI_SLIDER_MODEL_DOMAIN_CHANGED;
        else if (o.orientation != state->gesture_orientation)
            cancel = CUI_SLIDER_MODEL_AXIS_CHANGED;
        else if (!adjacent)
            cancel = CUI_SLIDER_MODEL_OMITTED;
    }
    state->owner = owner;
    state->last_painted_frame = frame;
    if (cancel != UINT32_MAX)
        cui_slider_ui_cancel(&dispatch, cancel, &intention, NULL, SIZE_MAX);
    if (confirmed.kind == CUI_SLIDER_MODEL_SINGLE || state->active_thumb > CUI_SLIDER_MODEL_END)
        state->active_thumb = CUI_SLIDER_MODEL_END;
    if (!writable || !prior_owner)
        goto reduced;
    for (size_t i = 0; i < count && cui_frame_input_snapshot_ready(ui); ++i) {
        if (!cui_slider_ui_caps(ui, ids, confirmed.kind, !cui_slider_ui_dragging(state)))
            break;
        cui_event e = events[i];
        cui_id target = cui_event_target(ui, i);
        bool start =
            confirmed.kind == CUI_SLIDER_MODEL_RANGE && target == ids[CUI_SLIDER_MODEL_START_THUMB];
        bool end = target == ids[CUI_SLIDER_MODEL_END_THUMB];
        if (cui_event_consumed(ui, i) || (!start && !end && target != owner))
            continue;
        uint32_t thumb = start ? CUI_SLIDER_MODEL_START
                         : end ? CUI_SLIDER_MODEL_END
                               : state->active_thumb;
        if (e.type == CUI_EVENT_ACCESSIBILITY_ACTION) {
            if ((!start && !end) || e.accessibility_target != target ||
                (e.accessibility_action != CUI_ACCESSIBILITY_INCREMENT &&
                 e.accessibility_action != CUI_ACCESSIBILITY_DECREMENT &&
                 e.accessibility_action != CUI_ACCESSIBILITY_SET_VALUE))
                continue;
            cui_accessibility_numeric_input_v1 numeric;
            if (cui_slider_ui_dragging(state)) {
                /* An unconsumed own-target numeric event already passed the
                 * Core begin dispatch's prior role/capability/modal admission.
                 * Current writable/modal registration is checked above; mask0
                 * deliberately rejects its typed claim while locally busy. */
                if (!cui_claim_accessibility_numeric_input_v1(ui, target, i, sizeof numeric,
                                                              &numeric))
                    (void)cui_consume_event(ui, i); /* Explicit busy rejection, not acceptance. */
                continue;
            }
            if (!cui_claim_accessibility_numeric_input_v1(ui, target, i, sizeof numeric, &numeric))
                continue;
            double proposed;
            if (e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE) {
                cui_slider_model_domain_v1 linear = o.domain;
                linear.scale = CUI_SLIDER_MODEL_LINEAR;
                if (!cui_slider_model_from_fraction_v1(linear, fmax(0, fmin(1, numeric.value)),
                                                       &proposed)) {
                    result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
                    break;
                }
            } else
                proposed =
                    cui_slider_ui_increment(o.domain, cui_slider_ui_value(intention, thumb),
                                            e.accessibility_action == CUI_ACCESSIBILITY_INCREMENT);
            (void)cui_slider_ui_command(&dispatch, thumb, proposed, &intention, &e, i,
                                        numeric.value);
        } else if (e.type == CUI_EVENT_KEY_DOWN && !e.ime_composing && !e.prefer_character_input) {
            if (cui_slider_ui_dragging(state)) {
                if (e.key == CUI_KEY_ESCAPE && cui_consume_event(ui, i))
                    cui_slider_ui_cancel(&dispatch, CUI_SLIDER_MODEL_INPUT, &intention, &e, i);
                continue;
            }
            double proposed;
            if (e.key == CUI_KEY_HOME)
                proposed = o.domain.minimum;
            else if (e.key == CUI_KEY_END)
                proposed = o.domain.maximum;
            else if (e.key == CUI_KEY_LEFT || e.key == CUI_KEY_DOWN || e.key == CUI_KEY_RIGHT ||
                     e.key == CUI_KEY_UP)
                proposed = cui_slider_ui_increment(o.domain, cui_slider_ui_value(intention, thumb),
                                                   e.key == CUI_KEY_RIGHT || e.key == CUI_KEY_UP);
            else
                continue;
            if (!cui_consume_event(ui, i))
                continue;
            if (target == owner)
                cui_focus(ui, ids[CUI_SLIDER_MODEL_START_THUMB + thumb]);
            (void)cui_slider_ui_command(&dispatch, thumb, proposed, &intention, &e, i, 0);
        } else if (e.type == CUI_EVENT_CANCEL && cui_slider_ui_dragging(state)) {
            if (cui_consume_event(ui, i))
                cui_slider_ui_cancel(&dispatch, CUI_SLIDER_MODEL_INPUT, &intention, &e, i);
        } else if (e.type == CUI_EVENT_POINTER_DOWN || e.type == CUI_EVENT_POINTER_MOVE ||
                   e.type == CUI_EVENT_POINTER_UP) {
            if ((e.type != CUI_EVENT_POINTER_MOVE && e.pointer_button != CUI_POINTER_PRIMARY) ||
                (o.orientation == CUI_SLIDER_MODEL_HORIZONTAL ? prior_track.w <= 0
                                                              : prior_track.h <= 0))
                continue;
            if (e.type == CUI_EVENT_POINTER_DOWN) {
                if (cui_slider_ui_dragging(state))
                    continue;
                thumb = target == owner
                            ? cui_slider_ui_nearest(ui, ids, confirmed, o, prior_track, e)
                            : thumb;
                state->flags |= CUI_SLIDER_MODEL_DRAGGING;
                state->active_thumb = thumb;
                state->captured_target = target;
                state->start = state->preview = intention;
                state->gesture_domain = o.domain;
                state->gesture_orientation = o.orientation;
                state->source_generation = o.source_generation;
                state->pointer_type = e.pointer_type;
                state->pointer_id = e.pointer_id;
                state->pointer_device = e.pointer_device;
                if (target == owner)
                    cui_focus(ui, ids[CUI_SLIDER_MODEL_START_THUMB + thumb]);
                if (!cui_consume_event(ui, i) ||
                    !cui_slider_ui_emit(&dispatch, CUI_SLIDER_MODEL_BEGIN, CUI_SLIDER_MODEL_INPUT,
                                        thumb, intention, &e, i, 0))
                    break;
            } else if (!cui_slider_ui_dragging(state) || target != state->captured_target ||
                       !cui_slider_ui_pointer_matches(state, e))
                continue;
            double proposed;
            if (!cui_slider_model_from_fraction_v1(
                    o.domain, cui_slider_ui_pointer_fraction(prior_track, o.orientation, e),
                    &proposed)) {
                result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
                break;
            }
            cui_slider_model_value_v1 next;
            if (!cui_slider_model_value_constrain_v1(o.domain, intention, state->active_thumb,
                                                     proposed, &next))
                continue;
            intention = state->preview = next;
            (void)cui_consume_event(ui, i);
            if (!cui_slider_ui_emit(&dispatch, CUI_SLIDER_MODEL_UPDATE, CUI_SLIDER_MODEL_INPUT,
                                    state->active_thumb, next, &e, i, 0))
                break;
            if (e.type == CUI_EVENT_POINTER_UP) {
                state->flags &= ~CUI_SLIDER_MODEL_DRAGGING;
                if (!cui_slider_ui_emit(&dispatch, CUI_SLIDER_MODEL_COMMIT, CUI_SLIDER_MODEL_INPUT,
                                        state->active_thumb, next, &e, i, 0))
                    break;
            }
        }
    }
    if (cui_frame_input_snapshot_ready(ui) && cui_slider_ui_dragging(state) &&
        !cui_pressed(ui, state->captured_target))
        cui_slider_ui_cancel(&dispatch, CUI_SLIDER_MODEL_CAPTURE_LOST, &intention, NULL, SIZE_MAX);
reduced:
    if (cui_last_error(ui) != CUI_OK || !cui_frame_input_snapshot_ready(ui) ||
        !cui_slider_ui_caps(ui, ids, confirmed.kind, writable && !cui_slider_ui_dragging(state)))
        result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
finish:
    {
        cui_slider_model_value_v1 paint = confirmed;
        if (phase && modal && ready && state->owner == owner && cui_slider_ui_dragging(state) &&
            cui_slider_model_value_valid_v1(o.domain, state->preview) &&
            state->preview.kind == confirmed.kind)
            paint = state->preview;
        if (presentation && policy.compose)
            policy.compose(ui, ids, paint, &o, &l, policy.user);
        else
            cui_slider_ui_paint(ui, ids, paint, o, l);
    }
    cui_end_box(ui);
    if (cui_last_error(ui) != CUI_OK)
        result.status = CUI_SLIDER_MODEL_CORE_FAILURE;
    return result;
}

cui_slider_model_result_v1 cui_base_slider_model_events_v1(
    cui_context *ui, cui_id owner, cui_slider_model_value_v1 confirmed,
    cui_slider_model_state_v1 *state, const cui_slider_model_options_v1 *options,
    const cui_base_slider_model_layout_v1 *layout, cui_slider_model_handler_v1 handler) {
    return cui_base_slider_model_present_internal(ui, owner, confirmed, state, options, layout,
                                                  handler, NULL);
}
