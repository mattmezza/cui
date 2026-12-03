/* SPDX-License-Identifier: MIT */
#include "cui/cui_surface.h"
#include "../core/cui_focus_entry_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_scoped_numeric_internal.h"
#include "../core/cui_scroll_focus_internal.h"
#include "../core/cui_scroll_reveal_internal.h"
#include "../core/cui_virtual_capture_internal.h"
#include "cui_dialog_internal.h"
#include <float.h>
#include <math.h>
static bool cui_popover_float(double value) {
    return isfinite(value) && value >= -FLT_MAX && value <= FLT_MAX;
}
static bool cui_popover_rect(cui_rect r, bool positive) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h) &&
           (positive ? r.w > 0 && r.h > 0 : r.w >= 0 && r.h >= 0) &&
           cui_popover_float((double)r.x + r.w) && cui_popover_float((double)r.y + r.h);
}
static bool cui_popover_anchor_valid(cui_popover_anchor a) {
    return a >= CUI_POPOVER_TOP_LEFT && a <= CUI_POPOVER_RIGHT_CENTER;
}
static double cui_popover_clamp(double value, double minimum, double maximum) {
    return fmax(minimum, fmin(maximum, value));
}
bool cui_popover_position_resolve(cui_rect trigger, cui_size popup, cui_rect viewport, float margin,
                                  cui_popover_position p, cui_rect *out) {
    if (!out || p.mode != CUI_POPOVER_POSITION_ANCHOR || !cui_popover_anchor_valid(p.anchor) ||
        !cui_popover_rect(trigger, false) || !cui_popover_rect(viewport, true) ||
        !isfinite(popup.width) || !isfinite(popup.height) || popup.width <= 0 ||
        popup.height <= 0 || !isfinite(margin) || margin < 0 || !isfinite(p.reference_rem) ||
        p.reference_rem < 0 || (p.custom_offset && !isfinite(p.offset)))
        return false;
    double rem = p.reference_rem == 0 ? 16 : p.reference_rem;
    double gap = (p.custom_offset ? p.offset : rem * .25) + (p.arrow ? rem * .375 : 0);
    double x = trigger.x, y = trigger.y;
    if (p.anchor <= CUI_POPOVER_BOTTOM_RIGHT) {
        unsigned align = (unsigned)p.anchor % 3;
        x += align == 0   ? 0
             : align == 1 ? ((double)trigger.w - popup.width) / 2
                          : (double)trigger.w - popup.width;
        y += p.anchor <= CUI_POPOVER_TOP_RIGHT ? (double)trigger.h + gap
                                               : -(double)popup.height - gap;
    } else {
        x += p.anchor == CUI_POPOVER_LEFT_CENTER ? (double)trigger.w + gap
                                                 : -(double)popup.width - gap;
        y += ((double)trigger.h - popup.height) / 2;
    }
    double min_x = (double)viewport.x + margin, min_y = (double)viewport.y + margin;
    double max_x = fmax(min_x, (double)viewport.x + viewport.w - margin);
    double max_y = fmax(min_y, (double)viewport.y + viewport.h - margin);
    if (!cui_popover_float(gap) || !cui_popover_float(x) || !cui_popover_float(y) ||
        !cui_popover_float(x + popup.width) || !cui_popover_float(y + popup.height) ||
        !cui_popover_float(min_x) || !cui_popover_float(min_y) || !cui_popover_float(max_x) ||
        !cui_popover_float(max_y))
        return false;
    x = fmax(min_x, fmin(x, max_x - popup.width));
    y = fmax(min_y, fmin(y, max_y - popup.height));
    cui_rect next = {(float)x, (float)y, popup.width, popup.height};
    if (!cui_popover_rect(next, true))
        return false;
    *out = next;
    return true;
}
bool cui_popover_arrow_resolve(cui_rect surface, cui_rect trigger, cui_popover_anchor anchor,
                               float depth, float radius, cui_popover_arrow_geometry *out) {
    if (!out || !cui_popover_anchor_valid(anchor) || !cui_popover_rect(surface, true) ||
        !cui_popover_rect(trigger, false) || !isfinite(depth) || depth < 0 || !isfinite(radius) ||
        radius < 0)
        return false;
    bool horizontal = anchor >= CUI_POPOVER_LEFT_CENTER;
    double start = horizontal ? surface.y : surface.x;
    double span = horizontal ? surface.h : surface.w;
    double target;
    if (horizontal)
        target = (double)trigger.y + trigger.h / 2.0;
    else {
        unsigned align = (unsigned)anchor % 3;
        target = (double)trigger.x + (align == 0 ? 0 : align == 1 ? trigger.w / 2.0 : trigger.w);
    }
    double half = fmin(depth, span * .5);
    double inset = fmin((double)radius + half, span * .5);
    double center = cui_popover_clamp(target, start + inset, start + span - inset);
    double base = horizontal ? surface.x : surface.y;
    bool far = anchor >= CUI_POPOVER_BOTTOM_LEFT && anchor <= CUI_POPOVER_BOTTOM_RIGHT;
    far |= anchor == CUI_POPOVER_RIGHT_CENTER;
    if (far)
        base += horizontal ? surface.w : surface.h;
    double tip = base + (far ? depth : -(double)depth);
    double seam = fmin(1, half);
    double coords[6] = {center - half, base, center, tip, center + half, base};
    double join[4] = {center - half + seam, base - 1, 2 * (half - seam), 2};
    if (horizontal) {
        for (unsigned i = 0; i < 6; i += 2) {
            double swap = coords[i];
            coords[i] = coords[i + 1];
            coords[i + 1] = swap;
        }
        double swap = join[0];
        join[0] = join[1];
        join[1] = swap;
        swap = join[2];
        join[2] = join[3];
        join[3] = swap;
    }
    for (unsigned i = 0; i < 6; ++i)
        if (!cui_popover_float(coords[i]))
            return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!cui_popover_float(join[i]))
            return false;
    cui_popover_arrow_geometry next = {
        .points = {{(float)coords[0], (float)coords[1]},
                   {(float)coords[2], (float)coords[3]},
                   {(float)coords[4], (float)coords[5]}},
        .join = {(float)join[0], (float)join[1], (float)join[2], (float)join[3]},
        .side = horizontal ? (far ? CUI_POPUP_LEFT : CUI_POPUP_RIGHT)
                           : (far ? CUI_POPUP_ABOVE : CUI_POPUP_BELOW)};
    if (!cui_popover_rect(next.join, false))
        return false;
    *out = next;
    return true;
}
bool cui_popover_refinement_valid(cui_popover_appearance appearance, cui_popover_refinement r) {
    if (appearance < CUI_POPOVER_APPEARANCE_LEGACY || appearance > CUI_POPOVER_APPEARANCE_NONE ||
        (r.flags & ~63u) || r.shadow_count > CUI_BOX_SHADOW_MAX)
        return false;
    if (((r.flags & CUI_POPOVER_REFINE_RADIUS) &&
         (!isfinite(r.radius) || r.radius < 0 || r.radius > 4096)) ||
        ((r.flags & CUI_POPOVER_REFINE_PADDING) &&
         (!isfinite(r.padding) || r.padding < 0 || r.padding > 4096)) ||
        ((r.flags & CUI_POPOVER_REFINE_BORDER) &&
         (!isfinite(r.border_width) || r.border_width < 0 || r.border_width > 4096)))
        return false;
    if (r.flags & CUI_POPOVER_REFINE_SHADOWS) {
        float radius = r.flags & CUI_POPOVER_REFINE_RADIUS ? r.radius : 0;
        cui_corner_radii radii = {radius, radius, radius, radius};
        for (size_t i = 0; i < r.shadow_count; ++i) {
            cui_rect bounds;
            if ((r.shadows[i].kind != CUI_BOX_SHADOW_DROP &&
                 r.shadows[i].kind != CUI_BOX_SHADOW_INSET) ||
                !cui_drop_shadow_bounds((cui_drop_shadow_paint){.caster = {0, 0, 1, 1},
                                                                .radii = radii,
                                                                .layer = r.shadows[i].layer},
                                        &bounds))
                return false;
        }
    }
    return true;
}
static bool cui_surface_popover_valid(const cui_surface_state *s, cui_surface_options o) {
    return s->kind != CUI_SURFACE_POPOVER ||
           cui_popover_refinement_valid(o.popover_appearance, o.popover_refinement);
}
static float cui_surface_positive(float value, float fallback) {
    return isfinite(value) && value > 0 ? value : fallback;
}
void cui_surface_init(cui_surface_state *s, cui_id id, cui_surface_kind kind) {
    if (!s)
        return;
    *s = (cui_surface_state){.kind = kind >= CUI_SURFACE_DIALOG && kind <= CUI_SURFACE_POPOVER
                                         ? kind
                                         : CUI_SURFACE_DIALOG};
    cui_overlay_init(&s->overlay, id, s->kind != CUI_SURFACE_POPOVER);
}
void cui_surface_open(cui_context *ui, cui_surface_state *s, cui_id trigger) {
    if (!s)
        return;
    if (s->kind != CUI_SURFACE_POPOVER && (!s->overlay.open || s->sheet_closing))
        cui_core_discard_scope_scroll_reveals(ui, s->overlay.id);
    s->sheet_motion_from = s->sheet_closing ? s->sheet_progress : 0;
    s->sheet_progress = s->sheet_motion_from;
    s->sheet_motion_start = cui_frame_time(ui);
    s->sheet_closing = false;
    s->sheet_close_result = CUI_SURFACE_NONE;
    s->result = CUI_SURFACE_NONE;
    s->pending_close = CUI_SURFACE_NONE;
    cui_overlay_open(ui, &s->overlay, trigger);
}
static void cui_surface_finish_close(cui_context *ui, cui_surface_state *s,
                                     cui_surface_result result, bool restore_trigger,
                                     cui_dialog_close_evidence *out,
                                     const cui_dialog_close_evidence *evidence) {
    if (!ui || !s || !s->overlay.open)
        return;
    s->result = result;
    s->sheet_closing = false;
    s->sheet_progress = 0;
    s->resizing = false;
    bool leaving_trap =
        s->kind == CUI_SURFACE_SHEET && cui_core_previous_trap_within(ui, s->overlay.id);
    if (restore_trigger && leaving_trap) {
        (void)cui_core_withdraw_focus_scope(ui, s->overlay.id);
        (void)cui_core_restore_after_trap(ui, s->overlay.id, s->overlay.trigger);
        s->overlay.open = false;
        cui_invalidate(ui);
    } else if (restore_trigger) {
        cui_dismiss_focus_scope(ui, s->overlay.id, s->overlay.trigger);
        cui_overlay_close(ui, &s->overlay);
    } else {
        if (s->kind == CUI_SURFACE_SHEET)
            (void)cui_core_withdraw_focus_scope(ui, s->overlay.id);
        s->overlay.open = false;
        cui_invalidate(ui);
    }
    if (out && evidence && (s->kind == CUI_SURFACE_DIALOG || s->kind == CUI_SURFACE_ALERT)) {
        *out = *evidence;
        out->result = result;
    }
    if (s->on_close)
        s->on_close(s->close_user, result);
}
static bool cui_surface_restore_on_close(cui_context *ui, const cui_surface_state *s) {
    return s->kind != CUI_SURFACE_SHEET || s->overlay.modal ||
           cui_focus_within(ui, s->overlay.id) ||
           (!cui_focused(ui) && cui_core_previous_trap_within(ui, s->overlay.id));
}
static void cui_surface_block_input(cui_context *ui) {
    size_t count;
    cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; i++) {
        /* Core may have routed a press to an action before the Sheet submits.
         * An exiting Sheet rejects that activation as well as the input. */
        (void)cui_cancel_event_activation(ui, i);
        (void)cui_consume_event(ui, i);
    }
}
void cui_surface_close_observed(cui_context *ui, cui_surface_state *s, cui_surface_result result,
                                cui_dialog_close_evidence *out,
                                const cui_dialog_close_evidence *evidence) {
    if (!ui || !s || !s->overlay.open || s->sheet_closing)
        return;
    if (s->kind == CUI_SURFACE_SHEET && s->sheet_motion_enabled && s->sheet_progress > 0) {
        s->sheet_closing = true;
        s->sheet_close_result = result;
        s->sheet_motion_from = s->sheet_progress;
        s->sheet_motion_start = cui_frame_time(ui);
        s->resizing = false;
        if (s->overlay.modal)
            cui_surface_block_input(ui);
        else
            (void)cui_discard_previous_scope_input(ui, s->overlay.id);
        cui_invalidate(ui);
    } else
        cui_surface_finish_close(ui, s, result, cui_surface_restore_on_close(ui, s), out, evidence);
}
void cui_surface_close(cui_context *ui, cui_surface_state *s, cui_surface_result result) {
    cui_surface_close_observed(ui, s, result, NULL, NULL);
}
cui_surface_result cui_sheet_finish_replacement(cui_context *ui, cui_surface_state *s) {
    cui_surface_result result = s->sheet_closing ? s->sheet_close_result : CUI_SURFACE_CLOSED;
    s->pending_close = CUI_SURFACE_NONE;
    cui_surface_finish_close(ui, s, result, false, NULL, NULL);
    return result;
}
void cui_surface_request_close(cui_context *ui, cui_surface_state *s, cui_surface_result result) {
    if (!ui || !s || !s->overlay.open || s->sheet_closing)
        return;
    s->pending_close = result >= CUI_SURFACE_ACCEPTED && result <= CUI_SURFACE_CLOSED
                           ? result
                           : CUI_SURFACE_CLOSED;
    cui_invalidate(ui);
}
cui_surface_result cui_surface_take_result(cui_surface_state *s) {
    if (!s)
        return CUI_SURFACE_NONE;
    cui_surface_result result = s->result;
    s->result = CUI_SURFACE_NONE;
    return result;
}
cui_id cui_surface_part_id(cui_id id, unsigned part) {
    return id ^ (UINT64_C(0x7e361f4b2da50813) + part * UINT64_C(0x9e3779b97f4a7c15));
}
bool cui_sheet_insets_valid_v1(cui_sheet_insets_v1 insets) {
    return insets.top >= 0 && insets.top <= 4096 && insets.right >= 0 && insets.right <= 4096 &&
           insets.bottom >= 0 && insets.bottom <= 4096 && insets.left >= 0 && insets.left <= 4096;
}
static void cui_sheet_inset_axis(float origin, float extent, float before, float after,
                                 float *out_origin, float *out_extent) {
    double total = (double)before + after;
    double available = fmax(0, (double)extent - 1);
    double reserved = fmin(total, available);
    double offset = total > available ? (double)before * reserved / total : before;
    *out_origin = (float)((double)origin + offset);
    *out_extent = (float)((double)extent - reserved);
}
bool cui_sheet_inset_viewport_v1(cui_rect viewport, cui_sheet_insets_v1 insets, cui_rect *out) {
    if (!out || !cui_popover_rect(viewport, true) || !cui_sheet_insets_valid_v1(insets))
        return false;
    cui_rect inset;
    cui_sheet_inset_axis(viewport.x, viewport.w, insets.left, insets.right, &inset.x, &inset.w);
    cui_sheet_inset_axis(viewport.y, viewport.h, insets.top, insets.bottom, &inset.y, &inset.h);
    if (!cui_popover_rect(inset, true))
        return false;
    *out = inset;
    return true;
}
cui_rect cui_surface_geometry(cui_surface_kind kind, cui_surface_options o) {
    cui_rect v = o.viewport;
    if (!isfinite(v.x) || !isfinite(v.y) || !isfinite(v.w) || !isfinite(v.h) || v.w <= 0 ||
        v.h <= 0)
        return (cui_rect){0};
    float margin = isfinite(o.margin) && o.margin >= 0 ? o.margin : 0;
    margin = fminf(margin, fminf(v.w, v.h) * .49f);
    cui_rect area = {v.x + margin, v.y + margin, v.w - 2 * margin, v.h - 2 * margin};
    float width =
        fminf(area.w, cui_surface_positive(o.width, kind == CUI_SURFACE_SHEET ? 350 : 420));
    float height = fminf(area.h, cui_surface_positive(o.height, 260));
    if (kind == CUI_SURFACE_POPOVER)
        return cui_popup_place(o.anchor, (cui_size){width, height}, area, o.side, 6).bounds;
    if (kind == CUI_SURFACE_SHEET) {
        if (o.edge == CUI_SHEET_TOP || o.edge == CUI_SHEET_BOTTOM)
            return (cui_rect){area.x, o.edge == CUI_SHEET_TOP ? area.y : area.y + area.h - height,
                              area.w, height};
        return (cui_rect){o.edge == CUI_SHEET_LEFT ? area.x : area.x + area.w - width, area.y,
                          width, area.h};
    }
    return (cui_rect){area.x + (area.w - width) / 2, area.y + (area.h - height) / 2, width, height};
}
bool cui_popover_surface_geometry(cui_surface_options o, cui_popover_position p, cui_rect *out) {
    if (!out)
        return false;
    if (p.mode == CUI_POPOVER_POSITION_LEGACY) {
        cui_rect next = cui_surface_geometry(CUI_SURFACE_POPOVER, o);
        if (!cui_popover_rect(next, true))
            return false;
        *out = next;
        return true;
    }
    if (!isfinite(o.width) || !isfinite(o.height))
        return false;
    return cui_popover_position_resolve(
        o.anchor, (cui_size){o.width > 0 ? o.width : 420, o.height > 0 ? o.height : 260},
        o.viewport, o.margin, p, out);
}
static bool cui_surface_vertical_sheet(cui_surface_options o) {
    return o.edge == CUI_SHEET_TOP || o.edge == CUI_SHEET_BOTTOM;
}
static void cui_surface_sheet_limits(cui_surface_options o, float *minimum, float *maximum) {
    cui_surface_options full = o;
    full.width = o.viewport.w;
    full.height = o.viewport.h;
    cui_rect area = cui_surface_geometry(CUI_SURFACE_SHEET, full);
    float extent = cui_surface_vertical_sheet(o) ? area.h : area.w;
    *maximum = fminf(extent, cui_surface_positive(o.sheet_maximum, extent));
    *minimum = fminf(*maximum, cui_surface_positive(o.sheet_minimum, 120));
}
cui_rect cui_surface_current_geometry(const cui_surface_state *s, cui_surface_options o) {
    if (!s)
        return (cui_rect){0};
    if (s->kind == CUI_SURFACE_SHEET && isfinite(s->sheet_size) && s->sheet_size > 0) {
        float minimum, maximum;
        cui_surface_sheet_limits(o, &minimum, &maximum);
        float size = fminf(maximum, fmaxf(minimum, s->sheet_size));
        if (cui_surface_vertical_sheet(o))
            o.height = size;
        else
            o.width = size;
    }
    cui_rect b = cui_surface_geometry(s->kind, o);
    if (s->kind == CUI_SURFACE_SHEET && s->sheet_motion_enabled) {
        float hidden = 1 - fminf(1, fmaxf(0, s->sheet_progress));
        if (o.edge == CUI_SHEET_LEFT)
            b.x -= (b.x + b.w - o.viewport.x) * hidden;
        else if (o.edge == CUI_SHEET_RIGHT)
            b.x += (o.viewport.x + o.viewport.w - b.x) * hidden;
        else if (o.edge == CUI_SHEET_TOP)
            b.y -= (b.y + b.h - o.viewport.y) * hidden;
        else
            b.y += (o.viewport.y + o.viewport.h - b.y) * hidden;
    }
    return b;
}
cui_rect cui_surface_resize_bounds(const cui_surface_state *s, cui_surface_options o) {
    if (!s || s->kind != CUI_SURFACE_SHEET || o.no_sheet_resize || s->sheet_closing ||
        (s->sheet_motion_enabled && s->sheet_progress < 1))
        return (cui_rect){0};
    cui_rect b = cui_surface_current_geometry(s, o);
    if (cui_surface_vertical_sheet(o)) {
        float size = fminf(6, b.h);
        if (o.edge == CUI_SHEET_TOP)
            b.y += b.h - size;
        b.h = size;
    } else {
        float size = fminf(6, b.w);
        if (o.edge == CUI_SHEET_LEFT)
            b.x += b.w - size;
        b.w = size;
    }
    return b;
}
static void cui_surface_resize_event(cui_context *ui, cui_surface_state *s, cui_surface_options o,
                                     cui_event e, size_t i, float minimum, float maximum) {
    if (e.type == CUI_EVENT_CANCEL)
        s->resizing = false;
    if (cui_event_target(ui, i) != cui_surface_part_id(s->overlay.id, 5))
        return;
    if (cui_event_consumed(ui, i)) {
        if (e.type == CUI_EVENT_POINTER_UP && e.pointer_button == CUI_POINTER_PRIMARY)
            s->resizing = false;
        return;
    }
    bool vertical = cui_surface_vertical_sheet(o);
    float pointer = vertical ? e.y : e.x;
    cui_rect b = cui_surface_current_geometry(s, o);
    float size = vertical ? b.h : b.w;
    float direction = o.edge == CUI_SHEET_RIGHT || o.edge == CUI_SHEET_BOTTOM ? -1 : 1;
    bool change = false;
    if (e.type == CUI_EVENT_POINTER_DOWN && e.pointer_button == CUI_POINTER_PRIMARY &&
        isfinite(pointer)) {
        s->resizing = true;
        s->resize_origin = pointer;
        s->resize_size = size;
    } else if (s->resizing && isfinite(pointer) &&
               (e.type == CUI_EVENT_POINTER_MOVE ||
                (e.type == CUI_EVENT_POINTER_UP && e.pointer_button == CUI_POINTER_PRIMARY))) {
        size = s->resize_size + (pointer - s->resize_origin) * direction;
        change = true;
        if (e.type == CUI_EVENT_POINTER_UP)
            s->resizing = false;
    } else if (e.type == CUI_EVENT_KEY_DOWN) {
        if (e.key == CUI_KEY_HOME)
            size = minimum;
        else if (e.key == CUI_KEY_END)
            size = maximum;
        else if ((!vertical && e.key == CUI_KEY_LEFT) || (vertical && e.key == CUI_KEY_UP))
            size -= 10 * direction;
        else if ((!vertical && e.key == CUI_KEY_RIGHT) || (vertical && e.key == CUI_KEY_DOWN))
            size += 10 * direction;
        else
            return;
        change = true;
    }
    if (change) {
        s->sheet_size = fminf(maximum, fmaxf(minimum, size));
        cui_invalidate(ui);
    }
}
static void cui_sheet_resize_set_value(cui_context *ui, cui_surface_state *s, cui_surface_options o,
                                       cui_core_scoped_numeric_target target, size_t i,
                                       float minimum, float maximum) {
    double requested;
    if (s->resizing || !cui_core_claim_scoped_set_value(ui, target, cui_surface_resize_bounds(s, o),
                                                        i, &requested))
        return;
    const float size = (float)fmax(minimum, fmin(maximum, requested));
    const cui_rect bounds = cui_surface_current_geometry(s, o);
    const float previous = cui_surface_vertical_sheet(o) ? bounds.h : bounds.w;
    if (size != previous) {
        s->sheet_size = size;
        cui_invalidate(ui);
    }
}
static bool cui_surface_approve_close(cui_context *ui, const cui_surface_state *s,
                                      const cui_surface_options *o,
                                      cui_popover_control_submission *control,
                                      const cui_dialog_close_observer *observer,
                                      cui_dialog_close_evidence evidence, const cui_event *input) {
    if (!control)
        return (!o->decide || o->decide(o->decision_user, evidence.result)) &&
               (!observer || !observer->decide || observer->decide(observer->user, &evidence));
    if (!control->policy.on_dismiss)
        return false;
    cui_popover_dismiss_request_v1 request = {.close_result = evidence.result,
                                              .current_open = true};
    switch (evidence.cause) {
    case CUI_DIALOG_CLOSE_CAUSE_ICON:
        request.cause = CUI_POPOVER_DISMISS_CLOSE_BUTTON_V1;
        break;
    case CUI_DIALOG_CLOSE_CAUSE_ESCAPE:
        request.cause = CUI_POPOVER_DISMISS_ESCAPE_V1;
        break;
    case CUI_DIALOG_CLOSE_CAUSE_OUTSIDE_PRESS:
        request.cause = CUI_POPOVER_DISMISS_OUTSIDE_PRESS_V1;
        break;
    case CUI_DIALOG_CLOSE_CAUSE_REQUEST:
        request.cause = CUI_POPOVER_DISMISS_REQUEST_V1;
        break;
    default:
        return false;
    }
    cui_component_event_source source = CUI_COMPONENT_EVENT_SOURCE_PROGRAMMATIC;
    if (input) {
        request.event_type = input->type;
        switch (input->type) {
        case CUI_EVENT_POINTER_DOWN:
        case CUI_EVENT_POINTER_UP:
            source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            request.modifiers = input->modifiers;
            request.pointer = (cui_pointer_activation_sample){.x = input->x,
                                                              .y = input->y,
                                                              .modifiers = input->modifiers,
                                                              .click_count = input->click_count,
                                                              .type = input->pointer_type,
                                                              .button = input->pointer_button,
                                                              .contact = input->pointer_id,
                                                              .device = input->pointer_device};
            break;
        case CUI_EVENT_KEY_DOWN:
        case CUI_EVENT_KEY_UP:
            source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
            request.key = input->key;
            request.modifiers = input->modifiers;
            break;
        case CUI_EVENT_ACCESSIBILITY_ACTION:
            source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
            request.accessibility_action = input->accessibility_action;
            break;
        default:
            source = CUI_COMPONENT_EVENT_SOURCE_UNKNOWN;
            break;
        }
    }
    (void)cui_component_event_init(&request.event, CUI_COMPONENT_EVENT_REQUEST, s->overlay.id,
                                   source);
    if (input)
        (void)cui_component_event_set_frame_index(&request.event, cui_frame_sequence(ui),
                                                  evidence.event_index);
    control->result.request_count++;
    if (!control->policy.on_dismiss(control->policy.user, &request))
        return false;
    control->result.accepted_close = evidence.result;
    return true;
}
static bool cui_surface_update_route(cui_context *ui, cui_surface_state *s, cui_surface_options o,
                                     bool composed, cui_popover_outside_focus outside_focus,
                                     cui_dialog_close_evidence *out,
                                     cui_popover_control_submission *control,
                                     const cui_dialog_close_observer *observer,
                                     cui_sheet_input_v1 sheet_input,
                                     const cui_core_scoped_numeric_target *resize_target) {
    bool nonmodal_sheet = sheet_input != CUI_SHEET_INPUT_MODAL_V1;
    if (!ui || !s || !cui_surface_popover_valid(s, o))
        return false;
    s->sheet_animation_seconds =
        isfinite(o.sheet_animation_seconds) && o.sheet_animation_seconds > 0
            ? fminf(o.sheet_animation_seconds, 10)
            : 0;
    s->sheet_motion_enabled =
        s->kind == CUI_SURFACE_SHEET && s->sheet_animation_seconds > 0 && !o.reduced_motion;
    if (!s->overlay.open)
        return false;
    if (s->kind == CUI_SURFACE_SHEET)
        s->overlay.modal = !nonmodal_sheet;
    s->on_close = o.on_close;
    s->close_user = o.close_user;
    if (s->sheet_motion_enabled) {
        double elapsed = fmax(0, cui_frame_time(ui) - s->sheet_motion_start);
        float phase = (float)fmin(1, elapsed / s->sheet_animation_seconds);
        float eased = phase * phase * (3 - 2 * phase);
        float target = s->sheet_closing ? 0 : 1;
        s->sheet_progress = s->sheet_motion_from + (target - s->sheet_motion_from) * eased;
        if (phase < 1)
            cui_invalidate(ui);
        else if (s->sheet_closing) {
            cui_surface_finish_close(ui, s, s->sheet_close_result,
                                     cui_surface_restore_on_close(ui, s), NULL, NULL);
            return true;
        }
    } else {
        s->sheet_progress = 1;
        if (s->sheet_closing) {
            cui_surface_finish_close(ui, s, s->sheet_close_result,
                                     cui_surface_restore_on_close(ui, s), NULL, NULL);
            return true;
        }
    }
    if (s->sheet_closing) {
        if (s->overlay.modal)
            cui_surface_block_input(ui);
        return false;
    }
    bool dispatch = !control || (cui_frame_sequence(ui) && cui_last_error(ui) == CUI_OK);
    if (dispatch && s->pending_close != CUI_SURFACE_NONE) {
        cui_surface_result reason = s->pending_close;
        s->pending_close = CUI_SURFACE_NONE;
        const cui_dialog_close_evidence evidence = {.cause = CUI_DIALOG_CLOSE_CAUSE_REQUEST,
                                                    .result = reason};
        if (cui_surface_approve_close(ui, s, &o, control, observer, evidence, NULL)) {
            cui_surface_close_observed(ui, s, reason, out, &evidence);
            return !s->overlay.open;
        }
    }
    s->overlay.modal = !nonmodal_sheet && (s->kind != CUI_SURFACE_POPOVER || o.modal_popover);
    float resize_minimum = 0, resize_maximum = 0;
    if (s->kind == CUI_SURFACE_SHEET && !o.no_sheet_resize &&
        (!s->sheet_motion_enabled || s->sheet_progress >= 1))
        cui_surface_sheet_limits(o, &resize_minimum, &resize_maximum);
    const bool resize_available = resize_maximum > resize_minimum;
    /* Targets come from the previous frame. The current range may already be
     * fixed, including when a smaller viewport collapses the effective limits. */
    if (!resize_available)
        s->resizing = false;
    cui_rect previous = cui_bounds(ui, s->overlay.id);
    if (previous.w > 0 && previous.h > 0)
        cui_overlay_set_bounds(&s->overlay, previous);
    cui_rect viewport = s->body_viewport;
    cui_rect content = s->body_content;
    float previous_maximum = s->body_maximum;
    s->body_maximum = fmaxf(0, content.h - viewport.h);
    s->body_scroll =
        isfinite(s->body_scroll) ? fminf(s->body_maximum, fmaxf(0, s->body_scroll)) : 0;
    if (previous_maximum != s->body_maximum)
        cui_invalidate(ui);
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    if (control && (!dispatch || !cui_pointer_scope_allowed(ui, s->overlay.id)))
        return false;
    for (size_t i = 0; i < count && s->overlay.open && !s->sheet_closing; ++i) {
        cui_event e = events[i];
        if (resize_available) {
            if (resize_target && e.type == CUI_EVENT_ACCESSIBILITY_ACTION &&
                e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE)
                cui_sheet_resize_set_value(ui, s, o, *resize_target, i, resize_minimum,
                                           resize_maximum);
            else
                cui_surface_resize_event(ui, s, o, e, i, resize_minimum, resize_maximum);
        }
        if (cui_event_consumed(ui, i))
            continue;
        if (!composed && e.type == CUI_EVENT_SCROLL && isfinite(e.dy) &&
            cui_event_target(ui, i) == cui_surface_part_id(s->overlay.id, 6)) {
            s->body_scroll = fminf(s->body_maximum,
                                   fmaxf(0, s->body_scroll - e.dy * (e.scroll_precise ? 1 : 48)));
            cui_invalidate(ui);
        }
        cui_id activation = cui_event_activation(ui, i);
        cui_surface_result reason = CUI_SURFACE_NONE;
        cui_dialog_close_evidence evidence = {
            .event_type = e.type, .event_index = i, .has_event = true};
        bool keep_pointer_focus = false;
        if (!composed && s->kind == CUI_SURFACE_ALERT &&
            activation == cui_surface_part_id(s->overlay.id, 2)) {
            reason = CUI_SURFACE_ACCEPTED;
            evidence.cause = CUI_DIALOG_CLOSE_CAUSE_CONFIRM;
        } else if (!composed && s->kind == CUI_SURFACE_ALERT &&
                   activation == cui_surface_part_id(s->overlay.id, 3)) {
            reason = CUI_SURFACE_CANCELLED;
            evidence.cause = CUI_DIALOG_CLOSE_CAUSE_CANCEL;
        } else if (!composed && !o.hide_close &&
                   (s->kind != CUI_SURFACE_ALERT || o.show_alert_close) &&
                   activation == cui_surface_part_id(s->overlay.id, 1)) {
            reason = CUI_SURFACE_CLOSED;
            evidence.cause = CUI_DIALOG_CLOSE_CAUSE_ICON;
        } else if (!o.no_escape_dismiss && e.type == CUI_EVENT_KEY_DOWN &&
                   e.key == CUI_KEY_ESCAPE && !e.repeat &&
                   cui_event_target(ui, i) == s->overlay.id) {
            reason = CUI_SURFACE_CANCELLED;
            evidence.cause = CUI_DIALOG_CLOSE_CAUSE_ESCAPE;
        } else if (!nonmodal_sheet && !o.no_outside_dismiss &&
                   (s->kind != CUI_SURFACE_ALERT || o.alert_outside_dismiss) &&
                   e.type == CUI_EVENT_POINTER_DOWN && e.pointer_button == CUI_POINTER_PRIMARY &&
                   s->overlay.has_bounds && cui_pointer_scope_allowed(ui, s->overlay.id) &&
                   (!s->overlay.modal || cui_event_target(ui, i) == s->overlay.id)) {
            cui_rect b = s->overlay.bounds;
            const bool outside = e.x < b.x || e.y < b.y || e.x >= b.x + b.w || e.y >= b.y + b.h;
            /* A descendant portal can own this hit beyond the panel's bounds. */
            if (outside && (s->overlay.modal ||
                            !cui_core_previous_event_target_in_scope(ui, i, s->overlay.id))) {
                reason = CUI_SURFACE_CANCELLED;
                evidence.cause = CUI_DIALOG_CLOSE_CAUSE_OUTSIDE_PRESS;
                keep_pointer_focus = s->kind == CUI_SURFACE_POPOVER && !s->overlay.modal &&
                                     outside_focus == CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER;
            }
        }
        evidence.result = reason;
        if (reason != CUI_SURFACE_NONE &&
            cui_surface_approve_close(ui, s, &o, control, observer, evidence, &e)) {
            if (nonmodal_sheet && evidence.cause == CUI_DIALOG_CLOSE_CAUSE_ESCAPE)
                (void)cui_consume_event(ui, i);
            if (keep_pointer_focus)
                cui_surface_finish_close(ui, s, reason, false, NULL, NULL);
            else
                cui_surface_close_observed(ui, s, reason, out, &evidence);
        }
    }
    /* Core has finished routing the batch. Apply earlier admitted moves
     * before reconciling the remaining drag with the final pointer capture. */
    if (s->resizing && cui_frame_sequence(ui) &&
        !cui_core_has_pointer_capture(ui, cui_surface_part_id(s->overlay.id, 5)))
        s->resizing = false;
    return !s->overlay.open;
}
bool cui_base_surface_update(cui_context *ui, cui_surface_state *s, cui_surface_options o) {
    return cui_surface_update_route(ui, s, o, false, CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER,
                                    NULL, NULL, NULL, CUI_SHEET_INPUT_MODAL_V1, NULL);
}
bool cui_dialog_surface_update(cui_context *ui, cui_surface_state *s, cui_surface_options o,
                               const cui_dialog_close_observer *observer) {
    return cui_surface_update_route(ui, s, o, true, CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER,
                                    observer ? observer->completed : NULL, NULL, observer,
                                    CUI_SHEET_INPUT_MODAL_V1, NULL);
}
bool cui_base_surface_begin(cui_context *ui, cui_surface_state *s, cui_str title,
                            cui_str description, cui_surface_options o) {
    return cui_base_surface_begin_with_outside_focus(ui, s, title, description, o,
                                                     CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER);
}
bool cui_base_surface_begin_with_outside_focus(cui_context *ui, cui_surface_state *s, cui_str title,
                                               cui_str description, cui_surface_options o,
                                               cui_popover_outside_focus outside_focus) {
    return cui_base_surface_begin_routed(ui, s, title, description, o, outside_focus, NULL, NULL,
                                         CUI_SHEET_INPUT_MODAL_V1, false, false);
}
bool cui_base_sheet_begin_nonmodal_v1(cui_context *ui, cui_surface_state *s, cui_str title,
                                      cui_str description, cui_surface_options o) {
    return cui_base_sheet_begin_with_input_v1(ui, s, title, description, o,
                                              CUI_SHEET_INPUT_NONMODAL_V1);
}
bool cui_base_sheet_begin_with_input_v1(cui_context *ui, cui_surface_state *s, cui_str title,
                                        cui_str description, cui_surface_options o,
                                        cui_sheet_input_v1 sheet_input) {
    return s && s->kind == CUI_SURFACE_SHEET &&
           cui_base_surface_begin_routed(ui, s, title, description, o,
                                         CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER, NULL, NULL,
                                         sheet_input, false, false);
}
void cui_base_popover_sync_open(cui_context *ui, cui_surface_state *s,
                                cui_popover_control_v1 control) {
    if (control.open) {
        if (!s->overlay.open)
            cui_surface_open(ui, s, control.trigger);
    } else if (s->overlay.open) {
        if (cui_focus_within(ui, s->overlay.id))
            (void)cui_focus_restore(ui, s->overlay.trigger);
        s->overlay.open = false;
        s->overlay.has_bounds = false;
        s->pending_close = CUI_SURFACE_NONE;
        cui_invalidate(ui);
    }
}
bool cui_base_surface_begin_routed(cui_context *ui, cui_surface_state *s, cui_str title,
                                   cui_str description, cui_surface_options o,
                                   cui_popover_outside_focus outside_focus,
                                   const cui_dialog_close_observer *observer,
                                   cui_popover_control_submission *control,
                                   cui_sheet_input_v1 sheet_input, bool custom_header,
                                   bool managed_resize) {
    if (!ui || !s || !cui_surface_popover_valid(s, o) || sheet_input < CUI_SHEET_INPUT_MODAL_V1 ||
        sheet_input > CUI_SHEET_INPUT_TRAPPED_FOCUS_V1 ||
        (outside_focus != CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER &&
         outside_focus != CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER))
        return false;
    const cui_core_scoped_numeric_target target = {
        .handle = cui_surface_part_id(s->overlay.id, 5),
        .scope = s->overlay.id,
        .label = custom_header ? 0 : cui_surface_part_id(s->overlay.id, 4),
        .orientation =
            cui_surface_vertical_sheet(o) ? CUI_ORIENTATION_VERTICAL : CUI_ORIENTATION_HORIZONTAL,
        .modal = sheet_input == CUI_SHEET_INPUT_MODAL_V1,
        .trap_focus = sheet_input == CUI_SHEET_INPUT_TRAPPED_FOCUS_V1};
    cui_surface_update_route(ui, s, o, false, outside_focus, observer ? observer->completed : NULL,
                             control, observer, sheet_input,
                             managed_resize && s->kind == CUI_SURFACE_SHEET ? &target : NULL);
    bool nonmodal_sheet = sheet_input != CUI_SHEET_INPUT_MODAL_V1;
    cui_focus_scope_options_v1 scope = {.modal = s->overlay.modal};
    if (s->kind == CUI_SURFACE_POPOVER && !scope.modal && s->overlay.trigger != s->overlay.id)
        scope.escape_trigger = s->overlay.trigger;
    if (!s->overlay.open)
        return false;
    bool began = sheet_input == CUI_SHEET_INPUT_TRAPPED_FOCUS_V1
                     ? cui_core_begin_trapped_focus_scope(ui, s->overlay.id)
                     : cui_begin_focus_scope_v1(ui, s->overlay.id, scope);
    if (!began)
        return false;
    if (nonmodal_sheet && s->sheet_closing)
        (void)cui_discard_previous_scope_input(ui, s->overlay.id);
    cui_interact(ui, s->overlay.id,
                 s->kind == CUI_SURFACE_ALERT ? CUI_ROLE_ALERTDIALOG : CUI_ROLE_DIALOG, title,
                 false, false, 0);
    cui_set_semantic_details(
        ui, s->overlay.id,
        (cui_semantic_details){.description = description,
                               .labelled_by =
                                   custom_header ? 0 : cui_surface_part_id(s->overlay.id, 4),
                               .blocks_pointer_activation = nonmodal_sheet});
    if (!custom_header)
        cui_interact(ui, cui_surface_part_id(s->overlay.id, 4), CUI_ROLE_LABEL, title, false, false,
                     0);
    return true;
}
void cui_base_surface_end(cui_context *ui) {
    cui_overlay_end(ui);
}

bool cui_popover_take_secondary_press(cui_context *ui, cui_id trigger) {
    if (!trigger || !cui_frame_sequence(ui) || !cui_pointer_scope_allowed(ui, 0))
        return false;
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    const cui_semantic *opener = NULL;
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == trigger) {
            opener = &nodes[i];
            break;
        }
    if (!opener || opener->disabled || opener->details.blocks_pointer_activation)
        return false;
    bool pressed = false;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        if (e->type == CUI_EVENT_POINTER_DOWN && e->pointer_button == CUI_POINTER_SECONDARY &&
            !cui_event_consumed(ui, i) && cui_event_target(ui, i) == trigger)
            pressed |= cui_consume_event(ui, i);
    }
    return pressed;
}

bool cui_popover_link_trigger(cui_context *ui, const cui_surface_state *s, cui_id trigger,
                              bool admitted) {
    if (!cui_frame_sequence(ui) || !s || s->kind != CUI_SURFACE_POPOVER || !s->overlay.id ||
        !trigger || trigger == s->overlay.id)
        return false;
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    const cui_semantic *opener = NULL;
    bool has_panel = false;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == trigger)
            opener = &nodes[i];
        if (nodes[i].id == s->overlay.id && nodes[i].role == CUI_ROLE_DIALOG)
            has_panel = true;
    }
    if (!opener)
        return false;
    bool linked = admitted && has_panel && s->overlay.open && s->overlay.trigger == trigger;
    cui_semantic_details details = opener->details;
    details.controls = linked ? s->overlay.id : 0;
    details.expanded = linked;
    cui_set_semantic_details(ui, trigger, details);
    (void)cui_set_semantic_popup_v1(ui, trigger, CUI_SEMANTIC_POPUP_DIALOG);
    return true;
}

static void cui_surface_submit_resize(cui_context *ui, const cui_surface_state *s,
                                      cui_surface_options o, bool managed) {
    if (!ui || !s || !s->overlay.open)
        return;
    if (s->kind == CUI_SURFACE_SHEET && !o.no_sheet_resize) {
        cui_id resize = cui_surface_part_id(s->overlay.id, 5);
        bool vertical = cui_surface_vertical_sheet(o);
        float minimum, maximum;
        cui_surface_sheet_limits(o, &minimum, &maximum);
        cui_rect b = cui_surface_current_geometry(s, o);
        cui_interact(ui, resize, CUI_ROLE_SLIDER,
                     vertical ? cui_string("Sheet height") : cui_string("Sheet width"),
                     maximum <= minimum, false, vertical ? b.h : b.w);
        cui_set_semantic_details(
            ui, resize,
            (cui_semantic_details){.parent = s->overlay.id,
                                   .controls = s->overlay.id,
                                   .minimum = minimum,
                                   .maximum = maximum,
                                   .orientation = vertical ? CUI_ORIENTATION_VERTICAL
                                                           : CUI_ORIENTATION_HORIZONTAL});
        if (managed && maximum > minimum && cui_core_has_paint_box(ui, resize))
            (void)cui_set_accessibility_numeric_actions(ui, resize,
                                                        CUI_ACCESSIBILITY_NUMERIC_SET_VALUE);
    }
}
void cui_base_surface_submit_resize(cui_context *ui, const cui_surface_state *s,
                                    cui_surface_options o) {
    cui_surface_submit_resize(ui, s, o, false);
}
void cui_base_sheet_submit_managed_resize(cui_context *ui, const cui_surface_state *s,
                                          cui_surface_options o) {
    cui_surface_submit_resize(ui, s, o, true);
}

void cui_base_surface_submit_body(cui_context *ui, cui_surface_state *s) {
    if (!ui || !s || !s->overlay.open)
        return;
    cui_id body = cui_surface_part_id(s->overlay.id, 6);
    if (s->kind == CUI_SURFACE_SHEET && !s->sheet_closing &&
        cui_core_reveal_body_focus(ui, body, s->body_content, s->body_viewport.h, s->body_maximum,
                                   &s->body_scroll))
        cui_invalidate(ui);
    cui_track_bounds(ui, body, &s->body_viewport);
    cui_track_bounds(ui, cui_surface_part_id(s->overlay.id, 7), &s->body_content);
    cui_interact(ui, body, CUI_ROLE_GROUP, cui_string("Surface content"), false, false, 0);
    cui_set_semantic_details(ui, body,
                             (cui_semantic_details){.parent = s->overlay.id,
                                                    .scrollable = true,
                                                    .scroll_y = s->body_scroll,
                                                    .scroll_max_y = s->body_maximum});
}
