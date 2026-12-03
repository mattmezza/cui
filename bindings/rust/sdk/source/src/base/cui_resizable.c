/* SPDX-License-Identifier: MIT */
#include "cui/cui_resizable.h"
#include "../core/cui_virtual_capture_internal.h"
#include <float.h>
#include <math.h>
#include <string.h>
bool cui_resizable_panel_valid(cui_resizable_panel p) {
    return p.id && (!p.accessibility_label.length || p.accessibility_label.data) &&
           (!p.has_initial_size || (isfinite(p.initial_size) && p.initial_size >= 0)) &&
           (!p.custom_range || (isfinite(p.minimum) && isfinite(p.maximum) && p.minimum >= 0 &&
                                p.maximum >= p.minimum));
}
cui_resizable_panel cui_resizable_panel_default(cui_id id) {
    return (cui_resizable_panel){.id = id};
}
bool cui_resizable_state_init(cui_resizable_state *s, cui_resizable_slot *slots, size_t capacity) {
    if (!s || !slots || !capacity || capacity > CUI_RESIZABLE_PANEL_LIMIT)
        return false;
    memset(slots, 0, capacity * sizeof(*slots));
    *s = (cui_resizable_state){.slots = slots, .capacity = capacity, .fit_constraints = true};
    return true;
}
static bool cui_resizable_valid(const cui_resizable_state *s) {
    return s && s->slots && s->capacity && s->capacity <= CUI_RESIZABLE_PANEL_LIMIT &&
           s->count <= s->capacity;
}
static float cui_resizable_clamp(float value, float lo, float hi) {
    return fmaxf(lo, fminf(hi, value));
}
static void cui_resizable_emit(cui_resizable_state *s) {
    if (s->on_resize)
        s->on_resize(s->resize_user, s);
}
static cui_resizable_error cui_resizable_fit(cui_resizable_state *s, bool proportion) {
    double sum = 0, minimum = 0, maximum = 0;
    for (size_t i = 0; i < s->count; i++)
        if (!s->slots[i].hidden) {
            sum += s->slots[i].size;
            minimum += s->slots[i].minimum;
            maximum += s->slots[i].maximum;
        }
    bool any_visible = false;
    for (size_t i = 0; i < s->count; i++)
        any_visible |= !s->slots[i].hidden;
    s->fit_constraints =
        !any_visible || (minimum <= s->extent + .001 && maximum >= s->extent - .001);
    if (proportion && sum > 0)
        for (size_t i = 0; i < s->count; i++)
            if (!s->slots[i].hidden)
                s->slots[i].size = (float)(s->slots[i].size / sum * s->extent);
    for (size_t i = 0; i < s->count; i++)
        s->slots[i].size =
            cui_resizable_clamp(s->slots[i].size, s->slots[i].minimum, s->slots[i].maximum);
    /* Equal-share water filling, bounded by the number of saturating slots. */
    for (size_t pass = 0; pass <= s->count; pass++) {
        sum = 0;
        size_t eligible = 0;
        for (size_t i = 0; i < s->count; i++)
            if (!s->slots[i].hidden)
                sum += s->slots[i].size;
        double delta = s->extent - sum;
        if (fabs(delta) < .001)
            break;
        for (size_t i = 0; i < s->count; i++)
            if (!s->slots[i].hidden && (delta > 0 ? s->slots[i].size < s->slots[i].maximum
                                                  : s->slots[i].size > s->slots[i].minimum))
                eligible++;
        if (!eligible)
            break;
        for (size_t i = 0; i < s->count; i++)
            if (!s->slots[i].hidden && (delta > 0 ? s->slots[i].size < s->slots[i].maximum
                                                  : s->slots[i].size > s->slots[i].minimum))
                s->slots[i].size = cui_resizable_clamp((float)(s->slots[i].size + delta / eligible),
                                                       s->slots[i].minimum, s->slots[i].maximum);
    }
    return s->fit_constraints ? CUI_RESIZABLE_OK : CUI_RESIZABLE_INFEASIBLE;
}
static cui_resizable_slot cui_resizable_new_slot(cui_resizable_panel p) {
    float lo = p.custom_range ? p.minimum : 100, hi = p.custom_range ? p.maximum : FLT_MAX;
    return (cui_resizable_slot){
        .id = p.id,
        .minimum = lo,
        .maximum = hi,
        .hidden = p.hidden,
        .size = cui_resizable_clamp(p.has_initial_size ? p.initial_size : lo, lo, hi)};
}
cui_resizable_error cui_resizable_sync(cui_resizable_state *s, const cui_resizable_panel *panels,
                                       size_t count, cui_resizable_axis axis, float extent) {
    if (!cui_resizable_valid(s) || (count && !panels) || !isfinite(extent) || extent < 0 ||
        axis < CUI_RESIZABLE_HORIZONTAL || axis > CUI_RESIZABLE_VERTICAL)
        return CUI_RESIZABLE_INVALID;
    if (count > s->capacity)
        return CUI_RESIZABLE_CAPACITY;
    for (size_t i = 0; i < count; i++) {
        if (!cui_resizable_panel_valid(panels[i]))
            return CUI_RESIZABLE_INVALID;
        for (size_t j = 0; j < i; j++)
            if (panels[j].id == panels[i].id)
                return CUI_RESIZABLE_INVALID;
    }
    /* Mark old slots that must survive; replacement then avoids cubic ID scans. */
    for (size_t j = 0; j < s->count; j++) {
        s->slots[j].scratch = 0;
        for (size_t i = 0; i < count; i++)
            if (s->slots[j].id == panels[i].id) {
                s->slots[j].scratch = 1;
                break;
            }
    }
    bool changed = count != s->count || axis != s->axis;
    bool first = s->count == 0;
    for (size_t i = 0; i < count; i++) {
        size_t found = i;
        while (found < s->count && s->slots[found].id != panels[i].id)
            found++;
        if (found == s->count) {
            if (s->count < s->capacity)
                s->count++;
            else {
                found = i;
                while (found < s->count && s->slots[found].scratch != 0)
                    found++;
            }
            s->slots[found] = cui_resizable_new_slot(panels[i]);
            changed = true;
        }
        if (found != i) {
            cui_resizable_slot temp = s->slots[i];
            s->slots[i] = s->slots[found];
            s->slots[found] = temp;
            changed = true;
        }
        cui_resizable_slot *slot = &s->slots[i];
        float lo = panels[i].custom_range ? panels[i].minimum : 100;
        float hi = panels[i].custom_range ? panels[i].maximum : FLT_MAX;
        changed |= slot->hidden != panels[i].hidden || slot->minimum != lo || slot->maximum != hi;
        slot->minimum = lo;
        slot->maximum = hi;
        slot->hidden = panels[i].hidden;
    }
    if (changed) {
        s->active_handle = 0;
        s->dragging = false;
    }
    s->count = count;
    s->axis = axis;
    bool extent_changed = s->extent != extent;
    s->extent = extent;
    if (first) {
        double fixed = 0;
        size_t flexible = 0;
        for (size_t i = 0; i < count; i++)
            if (!panels[i].hidden) {
                if (panels[i].has_initial_size)
                    fixed += s->slots[i].size;
                else
                    flexible++;
            }
        if (flexible)
            for (size_t i = 0; i < count; i++)
                if (!panels[i].hidden && !panels[i].has_initial_size)
                    s->slots[i].size = (float)fmax(0, (extent - fixed) / flexible);
    }
    cui_resizable_error error = cui_resizable_fit(s, !first && extent_changed);
    for (size_t i = 0; i < count; i++)
        s->slots[i].initialized = true;
    return error;
}
static size_t cui_resizable_next(const cui_resizable_state *s, size_t index) {
    do {
        index++;
    } while (index < s->count && s->slots[index].hidden);
    return index;
}
static bool cui_resizable_resize_at(cui_resizable_state *s, size_t index, float requested) {
    if (!cui_resizable_valid(s) || index >= s->count || s->slots[index].hidden ||
        !isfinite(requested))
        return false;
    size_t next = cui_resizable_next(s, index);
    if (next == s->count)
        return false;
    for (size_t i = 0; i < s->count; i++)
        s->slots[i].scratch = s->slots[i].size;
    double delta = requested - s->slots[index].size;
    if (delta > 0) {
        double available = 0;
        for (size_t i = next; i < s->count; i++)
            if (!s->slots[i].hidden)
                available += fmaxf(0, s->slots[i].size - s->slots[i].minimum);
        delta = fmin(delta, fmin(available, s->slots[index].maximum - s->slots[index].size));
        s->slots[index].size += (float)delta;
        for (size_t i = next; i < s->count && delta > 0; i++)
            if (!s->slots[i].hidden) {
                float take = (float)fmin(delta, fmaxf(0, s->slots[i].size - s->slots[i].minimum));
                s->slots[i].size -= take;
                delta -= take;
            }
    } else if (delta < 0) {
        double available = 0, capacity = 0;
        for (size_t i = 0; i <= index; i++)
            if (!s->slots[i].hidden)
                available += fmaxf(0, s->slots[i].size - s->slots[i].minimum);
        for (size_t i = next; i < s->count; i++)
            if (!s->slots[i].hidden)
                capacity += fmaxf(0, s->slots[i].maximum - s->slots[i].size);
        double transfer = fmin(-delta, fmin(available, capacity)), remainder = transfer;
        for (size_t i = index + 1; i > 0 && remainder > 0;) {
            i--;
            if (s->slots[i].hidden)
                continue;
            float take = (float)fmin(remainder, fmaxf(0, s->slots[i].size - s->slots[i].minimum));
            s->slots[i].size -= take;
            remainder -= take;
        }
        for (size_t i = next; i < s->count && transfer > 0; i++)
            if (!s->slots[i].hidden) {
                float add = (float)fmin(transfer, fmaxf(0, s->slots[i].maximum - s->slots[i].size));
                s->slots[i].size += add;
                transfer -= add;
            }
    }
    bool changed = false;
    for (size_t i = 0; i < s->count; i++)
        changed |= s->slots[i].size != s->slots[i].scratch;
    return changed;
}
bool cui_resizable_resize_panel(cui_resizable_state *s, size_t index, float size) {
    if (!cui_resizable_valid(s) || index >= s->count || !isfinite(size) || size < 0 ||
        s->slots[index].hidden)
        return false;
    bool changed = false;
    if (cui_resizable_next(s, index) < s->count)
        changed = cui_resizable_resize_at(s, index, size);
    else {
        size_t previous = index;
        while (previous > 0) {
            previous--;
            if (!s->slots[previous].hidden) {
                changed = cui_resizable_resize_at(
                    s, previous, s->slots[previous].size + s->slots[index].size - size);
                break;
            }
        }
    }
    s->dragging = false;
    s->active_handle = 0;
    cui_resizable_emit(s);
    return changed;
}
cui_resizable_error cui_resizable_insert(cui_resizable_state *s, size_t index,
                                         cui_resizable_panel panel) {
    if (!cui_resizable_valid(s) || index > s->count || !cui_resizable_panel_valid(panel))
        return CUI_RESIZABLE_INVALID;
    if (s->count == s->capacity)
        return CUI_RESIZABLE_CAPACITY;
    for (size_t i = 0; i < s->count; i++)
        if (s->slots[i].id == panel.id)
            return CUI_RESIZABLE_INVALID;
    cui_resizable_slot new_slot = cui_resizable_new_slot(panel);
    float size = panel.hidden ? 0 : new_slot.size;
    double available = fmax(1, s->extent - size);
    for (size_t i = 0; i < s->count; i++)
        if (!s->slots[i].hidden)
            s->slots[i].size = (float)(s->slots[i].size / fmax(1, s->extent) * available);
    memmove(s->slots + index + 1, s->slots + index, (s->count - index) * sizeof(*s->slots));
    s->slots[index] = new_slot;
    s->count++;
    s->active_handle = 0;
    s->dragging = false;
    return cui_resizable_fit(s, false);
}
bool cui_resizable_remove(cui_resizable_state *s, size_t index) {
    if (!cui_resizable_valid(s) || index >= s->count)
        return false;
    memmove(s->slots + index, s->slots + index + 1, (s->count - index - 1) * sizeof(*s->slots));
    s->count--;
    s->active_handle = 0;
    s->dragging = false;
    cui_resizable_fit(s, true);
    return true;
}
bool cui_resizable_reset(cui_resizable_state *s, size_t index) {
    if (!cui_resizable_valid(s) || index >= s->count)
        return false;
    cui_resizable_slot *slot = &s->slots[index];

    slot->phase = CUI_RESIZE_IDLE;
    slot->indicator_initialized = false;
    slot->indicator_length = slot->indicator_opacity = slot->start_length = slot->start_opacity =
        slot->target_length = slot->target_opacity = slot->transition_start = 0;
    s->active_handle = 0;
    s->dragging = false;
    return true;
}
void cui_resizable_clear(cui_resizable_state *s) {
    if (cui_resizable_valid(s)) {
        s->count = 0;
        s->active_handle = 0;
        s->dragging = false;
    }
}
bool cui_resizable_save(const cui_resizable_state *s, float *output, size_t capacity) {
    if (!cui_resizable_valid(s) || !output || capacity < s->count)
        return false;
    for (size_t i = 0; i < s->count; i++)
        output[i] = s->slots[i].size;
    return true;
}
cui_resizable_error cui_resizable_restore(cui_resizable_state *s, const float *sizes,
                                          size_t count) {
    if (!cui_resizable_valid(s) || count != s->count || (count && !sizes))
        return CUI_RESIZABLE_INVALID;
    for (size_t i = 0; i < count; i++)
        if (!isfinite(sizes[i]) || sizes[i] < 0)
            return CUI_RESIZABLE_INVALID;
    for (size_t i = 0; i < count; i++)
        s->slots[i].size = sizes[i];
    cui_resizable_error error = cui_resizable_fit(s, true);
    s->active_handle = 0;
    s->dragging = false;
    cui_resizable_emit(s);
    return error;
}
bool cui_resize_handle_rectangles(cui_resizable_axis axis, cui_resize_edge edge, cui_size container,
                                  cui_rect *band, cui_rect *line) {
    if (!band || !line || axis < CUI_RESIZABLE_HORIZONTAL || axis > CUI_RESIZABLE_VERTICAL ||
        edge < CUI_RESIZE_STRADDLE || edge > CUI_RESIZE_TRAILING || !isfinite(container.width) ||
        !isfinite(container.height) || container.width < 0 || container.height < 0)
        return false;
    float extent = axis == CUI_RESIZABLE_HORIZONTAL ? container.width : container.height;
    float cross = axis == CUI_RESIZABLE_HORIZONTAL ? container.height : container.width;
    float size = edge == CUI_RESIZE_STRADDLE ? 9 : 5;
    float start = edge == CUI_RESIZE_STRADDLE ? -4 : edge == CUI_RESIZE_LEADING ? 0 : extent - 5;
    float seam = edge == CUI_RESIZE_TRAILING ? extent - 1 : 0;
    *band = axis == CUI_RESIZABLE_HORIZONTAL ? (cui_rect){start, 0, size, cross}
                                             : (cui_rect){0, start, cross, size};
    *line = axis == CUI_RESIZABLE_HORIZONTAL ? (cui_rect){seam, 0, 1, cross}
                                             : (cui_rect){0, seam, cross, 1};
    return true;
}
cui_id cui_resizable_handle_id(cui_id group, cui_id panel) {
    uint64_t x = group ^ (panel + UINT64_C(0x9e3779b97f4a7c15));
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    x ^= x >> 31;
    return x ? x : 1;
}

typedef struct {
    double position, minimum, maximum;
} cui_resizable_range;

static cui_resizable_range cui_resizable_handle_range(const cui_resizable_state *s, size_t index) {
    double position = 0, leading_shrink = 0, trailing_shrink = 0, trailing_growth = 0;
    for (size_t i = 0; i < s->count; i++) {
        const cui_resizable_slot *slot = &s->slots[i];
        if (slot->hidden)
            continue;
        double shrink = fmax(0, (double)slot->size - slot->minimum);
        if (i <= index) {
            position += slot->size;
            leading_shrink += shrink;
        } else {
            trailing_shrink += shrink;
            trailing_growth += fmax(0, (double)slot->maximum - slot->size);
        }
    }
    const cui_resizable_slot *leading = &s->slots[index];
    const double leading_growth = fmax(0, (double)leading->maximum - leading->size);
    return (cui_resizable_range){.position = position,
                                 .minimum =
                                     fmax(0, position - fmin(leading_shrink, trailing_growth)),
                                 .maximum = position + fmin(leading_growth, trailing_shrink)};
}

static void cui_resizable_publish_range(cui_context *ui, cui_id id, const cui_resizable_state *s,
                                        size_t index, cui_semantic_details details) {
    cui_resizable_range range = cui_resizable_handle_range(s, index);
    details.minimum = (float)fmin(range.minimum, FLT_MAX);
    details.maximum = (float)fmin(range.maximum, FLT_MAX);
    cui_update_semantic(ui, id, false, (float)fmin(range.position, FLT_MAX));
    cui_set_semantic_details(ui, id, details);
}

void cui_base_resize_handle_refresh_semantics(cui_context *ui, cui_id id,
                                              const cui_resizable_state *s, size_t index) {
    if (!cui_frame_paint_enabled(ui) || !id || !cui_resizable_valid(s) || index >= s->count ||
        s->slots[index].hidden || cui_resizable_next(s, index) >= s->count)
        return;
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (nodes[i].id == id && nodes[i].role == CUI_ROLE_SEPARATOR &&
            nodes[i].details.controls == s->slots[index].id) {
            cui_resizable_publish_range(ui, id, s, index, nodes[i].details);
            break;
        }
}

static cui_resize_event cui_resize_event_copy(const cui_context *ui, cui_id id,
                                              const cui_resizable_state *state, size_t index,
                                              size_t event_index, const cui_event *input,
                                              cui_component_event_kind kind) {
    cui_resize_event event = {.leading_panel = state->slots[index].id,
                              .trailing_panel = state->slots[cui_resizable_next(state, index)].id,
                              .axis = state->axis,
                              .has_previous_position = kind == CUI_COMPONENT_EVENT_CHANGE,
                              .modifiers = input->modifiers};
    for (size_t i = 0; i <= index; i++) {
        const cui_resizable_slot *slot = &state->slots[i];
        if (slot->hidden)
            continue;
        event.position += slot->size;
        if (event.has_previous_position)
            event.previous_position += slot->scratch;
    }
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
    if (input->type == CUI_EVENT_KEY_DOWN) {
        source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
        event.key = input->key;
        event.key_repeat = input->repeat;
    } else if (input->type != CUI_EVENT_ACCESSIBILITY_ACTION) {
        source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
        event.has_pointer = true;
        event.pointer = (cui_pointer_activation_sample){.x = input->x,
                                                        .y = input->y,
                                                        .modifiers = input->modifiers,
                                                        .click_count = input->click_count,
                                                        .type = input->pointer_type,
                                                        .button = input->pointer_button,
                                                        .contact = input->pointer_id,
                                                        .device = input->pointer_device};
    }
    cui_activation_snapshot activation;
    if (cui_event_activation_snapshot(ui, event_index, &activation) && activation.target == id &&
        cui_component_event_from_activation(&event.metadata, kind, &activation))
        return event;
    cui_component_event_init(&event.metadata, kind, id, source);
    cui_component_event_set_frame_index(&event.metadata, cui_frame_sequence(ui), event_index);
    return event;
}

static void cui_resize_complete(cui_context *ui, cui_id id, cui_resizable_state *state,
                                size_t index, size_t event_index, const cui_event *input,
                                bool changed, cui_resize_handler handler) {
    if (!handler.fn) {
        cui_resizable_emit(state);
        return;
    }
    cui_resize_event event =
        cui_resize_event_copy(ui, id, state, index, event_index, input,
                              changed ? CUI_COMPONENT_EVENT_CHANGE : CUI_COMPONENT_EVENT_COMMIT);
    cui_resizable_emit(state);
    if (changed) {
        handler.fn(handler.user, &event);
        event.metadata.kind = CUI_COMPONENT_EVENT_COMMIT;
        event.has_previous_position = false;
        event.previous_position = 0;
    }
    handler.fn(handler.user, &event);
}

cui_resize_result cui_base_resize_handle_observe(cui_context *ui, cui_id id, cui_resizable_state *s,
                                                 size_t index, bool disabled, float step,
                                                 cui_resize_handler handler) {
    cui_resize_result result = {0};
    if (!ui || !id || !cui_resizable_valid(s) || index >= s->count || s->slots[index].hidden ||
        cui_resizable_next(s, index) >= s->count || !isfinite(step) || step < 0)
        return result;
    cui_resizable_slot *slot = &s->slots[index];
    size_t before_count = 0;
    cui_semantics(ui, &before_count);
    cui_interact(ui, id, CUI_ROLE_SEPARATOR, cui_string("Resize panels"), disabled, false, 0);
    size_t after_count = 0;
    const cui_semantic *submitted = cui_semantics(ui, &after_count);
    if (after_count != before_count + 1 || submitted[after_count - 1].id != id) {
        if (s->active_handle == id) {
            s->active_handle = 0;
            s->dragging = false;
        }
        slot->phase = CUI_RESIZE_IDLE;
        return result;
    }
    disabled |= !cui_pointer_scope_allowed(ui, id);
    cui_resizable_publish_range(
        ui, id, s, index,
        (cui_semantic_details){
            .focusable = true,
            .orientation = s->axis == CUI_RESIZABLE_HORIZONTAL ? CUI_ORIENTATION_VERTICAL
                                                               : CUI_ORIENTATION_HORIZONTAL,
            .cursor = s->axis == CUI_RESIZABLE_HORIZONTAL ? CUI_CURSOR_RESIZE_HORIZONTAL
                                                          : CUI_CURSOR_RESIZE_VERTICAL,
            .controls = slot->id});
    if (!disabled && !s->awaiting_measure)
        (void)cui_set_accessibility_numeric_actions(ui, id, CUI_ACCESSIBILITY_NUMERIC_SET_VALUE);
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    bool active = s->active_handle == id;
    if (disabled && active) {
        s->active_handle = 0;
        s->dragging = false;
        active = false;
    }
    for (size_t i = 0; i < count; i++) {
        cui_event e = events[i];
        if (disabled)
            continue;
        bool targeted = cui_event_target(ui, i) == id;
        bool consumed = cui_event_consumed(ui, i);
        bool released =
            targeted && e.type == CUI_EVENT_POINTER_UP && e.pointer_button == CUI_POINTER_PRIMARY;
        if (active && (released || e.type == CUI_EVENT_CANCEL ||
                       (e.type == CUI_EVENT_KEY_DOWN && e.key == CUI_KEY_ESCAPE))) {
            s->active_handle = 0;
            s->dragging = false;
            active = false;
            if (released && !consumed) {
                result.completed = true;
                cui_resize_complete(ui, id, s, index, i, &e, false, handler);
            }
            continue;
        }
        if (consumed)
            continue;
        if (targeted && e.type == CUI_EVENT_POINTER_DOWN &&
            e.pointer_button == CUI_POINTER_PRIMARY) {
            s->active_handle = id;
            s->active_index = index;
            s->dragging = false;
            active = true;
        } else if (active && targeted && e.type == CUI_EVENT_POINTER_MOVE) {
            float at = s->axis == CUI_RESIZABLE_HORIZONTAL ? e.x : e.y;
            s->dragging = true;
            float origin = s->axis == CUI_RESIZABLE_HORIZONTAL ? s->bounds.x : s->bounds.y;
            for (size_t j = 0; j < s->count; j++)
                if (!s->slots[j].hidden && s->slots[j].bounds.w > 0 && s->slots[j].bounds.h > 0) {
                    origin = s->axis == CUI_RESIZABLE_HORIZONTAL ? s->slots[j].bounds.x
                                                                 : s->slots[j].bounds.y;
                    break;
                }
            for (size_t j = 0; j < index; j++)
                if (!s->slots[j].hidden)
                    origin += s->slots[j].size;
            if (cui_resizable_resize_at(s, index, at - origin)) {
                result.changed = true;
                if (handler.fn) {
                    cui_resize_event event =
                        cui_resize_event_copy(ui, id, s, index, i, &e, CUI_COMPONENT_EVENT_CHANGE);
                    handler.fn(handler.user, &event);
                }
            }
        } else if (!s->active_handle && targeted && e.type == CUI_EVENT_ACCESSIBILITY_ACTION &&
                   e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE) {
            cui_accessibility_numeric_input_v1 input;
            if (cui_claim_accessibility_numeric_input_v1(ui, id, i, sizeof input, &input)) {
                cui_resizable_range range = cui_resizable_handle_range(s, index);
                double position = fmax(range.minimum, fmin(range.maximum, input.value));
                double requested = slot->size + (position - range.position);
                float target = (float)fmax(-FLT_MAX, fmin(FLT_MAX, requested));
                bool changed = cui_resizable_resize_at(s, index, target);
                result.changed |= changed;
                result.completed = true;
                cui_resize_complete(ui, id, s, index, i, &e, changed, handler);
            }
        } else if (!active && targeted && e.type == CUI_EVENT_KEY_DOWN) {
            float delta = 0;
            bool resize = false;
            float target = slot->size;
            if (e.key == CUI_KEY_HOME) {
                double available = 0;
                for (size_t j = 0; j <= index; j++)
                    if (!s->slots[j].hidden)
                        available += fmaxf(0, s->slots[j].size - s->slots[j].minimum);
                target = (float)(slot->size - available);
                resize = true;
            } else if (e.key == CUI_KEY_END) {
                target = FLT_MAX;
                resize = true;
            } else if (s->axis == CUI_RESIZABLE_HORIZONTAL &&
                       (e.key == CUI_KEY_LEFT || e.key == CUI_KEY_RIGHT)) {
                delta = e.key == CUI_KEY_LEFT ? -1 : 1;
                resize = true;
            } else if (s->axis == CUI_RESIZABLE_VERTICAL &&
                       (e.key == CUI_KEY_UP || e.key == CUI_KEY_DOWN)) {
                delta = e.key == CUI_KEY_UP ? -1 : 1;
                resize = true;
            }
            if (resize) {
                if (delta)
                    target += delta * (step ? step : 10) * (e.modifiers & CUI_MOD_SHIFT ? 10 : 1);
                bool changed = cui_resizable_resize_at(s, index, target);
                result.changed |= changed;
                result.completed = true;
                cui_resize_complete(ui, id, s, index, i, &e, changed, handler);
            }
        }
    }
    if (active && !cui_core_has_pointer_capture(ui, id)) {
        s->active_handle = 0;
        s->dragging = false;
        active = false;
    }
    result.phase = active
                       ? (s->dragging ? CUI_RESIZE_DRAGGING : CUI_RESIZE_PRESSED)
                       : (!disabled && cui_hovered(ui, id) ? CUI_RESIZE_HOVERED : CUI_RESIZE_IDLE);
    slot->phase = result.phase;
    if (result.changed)
        cui_base_resize_handle_refresh_semantics(ui, id, s, index);
    return result;
}

cui_resize_result cui_base_resize_handle(cui_context *ui, cui_id id, cui_resizable_state *state,
                                         size_t index, bool disabled, float step) {
    return cui_base_resize_handle_observe(ui, id, state, index, disabled, step,
                                          (cui_resize_handler){0});
}
