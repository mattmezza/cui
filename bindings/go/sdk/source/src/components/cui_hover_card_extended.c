/* SPDX-License-Identifier: MIT */
#include "cui/cui_hover_card_extended.h"
#include "cui_hover_card_internal.h"
#include <math.h>
#include <string.h>
static bool cui_hover_card_ext_rect_valid(cui_rect r) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h) && r.w > 0 && r.h > 0;
}
static bool cui_hover_card_ext_contains(cui_rect r, float x, float y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
static bool cui_hover_card_ext_same_contact(const cui_hover_card_contact *c, cui_event e) {
    return c->type == e.pointer_type && c->contact == e.pointer_id && c->device == e.pointer_device;
}
static bool cui_hover_card_ext_outside_release(cui_context *ui, cui_id id, cui_id trigger,
                                               cui_hover_card_contact *c, const cui_event *events,
                                               size_t n) {
    const cui_rect panel = cui_bounds(ui, id), anchor = cui_bounds(ui, trigger);
    bool dismissed = false;
    for (size_t i = 0; i < n; ++i) {
        const cui_event e = events[i];
        if (e.type == CUI_EVENT_CANCEL) {
            if (e.pointer_type != CUI_POINTER_TOUCH || !c->active ||
                cui_hover_card_ext_same_contact(c, e)) {
                c->active = c->pending = c->ambiguous = false;
            }
            continue;
        }
        if (e.type == CUI_EVENT_SCROLL || e.type == CUI_EVENT_GESTURE) {
            c->pending = false;
            continue;
        }
        if (e.type != CUI_EVENT_POINTER_DOWN && e.type != CUI_EVENT_POINTER_MOVE &&
            e.type != CUI_EVENT_POINTER_UP)
            continue;
        if (e.type == CUI_EVENT_POINTER_DOWN) {
            if (c->active) {
                c->ambiguous = true;
                c->pending = false;
                continue;
            }
            if (c->ambiguous || e.pointer_button != CUI_POINTER_PRIMARY)
                continue;
            c->active = true;
            c->type = e.pointer_type;
            c->contact = e.pointer_id;
            c->device = e.pointer_device;
            c->start_x = e.x;
            c->start_y = e.y;
            c->pending =
                !cui_event_consumed(ui, i) && isfinite(e.x) && isfinite(e.y) &&
                cui_hover_card_ext_rect_valid(panel) && cui_hover_card_ext_rect_valid(anchor) &&
                !cui_hover_card_ext_contains(panel, e.x, e.y) &&
                !cui_hover_card_ext_contains(anchor, e.x, e.y) && cui_pointer_scope_allowed(ui, id);
            continue;
        }
        if (!c->active || !cui_hover_card_ext_same_contact(c, e))
            continue;
        double dx = (double)e.x - c->start_x, dy = (double)e.y - c->start_y;
        if (!isfinite(e.x) || !isfinite(e.y) || dx * dx + dy * dy >= 64 ||
            cui_event_consumed(ui, i))
            c->pending = false;
        if (e.type == CUI_EVENT_POINTER_UP) {
            if (c->pending && !c->ambiguous && e.pointer_button == CUI_POINTER_PRIMARY &&
                cui_hover_card_ext_rect_valid(panel) && cui_hover_card_ext_rect_valid(anchor) &&
                !cui_hover_card_ext_contains(panel, e.x, e.y) &&
                !cui_hover_card_ext_contains(anchor, e.x, e.y) && cui_pointer_scope_allowed(ui, id))
                dismissed = true;
            c->active = c->pending = false;
        }
    }
    return dismissed;
}
static bool cui_hover_card_ext_relationship(cui_context *ui, cui_id trigger, cui_id card,
                                            bool admitted, bool tap_toggle) {
    size_t n = 0;
    const cui_semantic *semantics = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; ++i) {
        if (semantics[i].id != trigger)
            continue;
        cui_semantic_details details = semantics[i].details;
        details.controls = admitted ? card : 0;
        details.expanded = admitted;
        cui_set_semantic_details(ui, trigger, details);
        if (tap_toggle)
            (void)cui_set_semantic_expandable_v1(ui, trigger, true);
        return true;
    }
    return false;
}
static void cui_hover_card_restore_trigger(cui_context *ui, cui_id trigger) {
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (sem[i].id == trigger && !sem[i].disabled && !sem[i].details.no_focus) {
            (void)cui_focus_restore(ui, trigger);
            return;
        }
    (void)cui_focus_restore(ui, 0);
}
static cui_hover_card_extended_result
cui_hover_card_ext_begin(cui_context *ui, cui_id id, const cui_theme *theme, cui_hover_state *state,
                         cui_str name, cui_hover_options options,
                         const cui_hover_card_policy *policy, cui_hover_card_contact *contact,
                         cui_hover_card_release_policy release, cui_hover_handler handler,
                         const cui_popover_style *panel, bool text_override,
                         const cui_hover_card_placement *placement, cui_hover_card_scope scope) {
    cui_hover_card_extended_result result;
    memset(&result, 0, sizeof(result));
    cui_hover_card_policy p = {0};
    if (policy)
        p = *policy;
    const bool focus_scope = scope != CUI_HOVER_CARD_UNSCOPED;
    if (!ui || !id || !theme || !state || (name.length && !name.data) ||
        (focus_scope &&
         (!options.trigger || options.trigger == id || !cui_frame_is_submitting(ui))) ||
        p.mode < CUI_HOVER_CARD_DESKTOP_HOVER || p.mode > CUI_HOVER_CARD_TAP_TOGGLE ||
        (release != CUI_HOVER_CARD_RELEASE_LEGACY &&
         release != CUI_HOVER_CARD_RELEASE_RAW_PRIMARY) ||
        (release == CUI_HOVER_CARD_RELEASE_RAW_PRIMARY && p.mode != CUI_HOVER_CARD_TAP_TOGGLE) ||
        (release == CUI_HOVER_CARD_RELEASE_LEGACY && p.outside_tap &&
         (p.mode != CUI_HOVER_CARD_TAP_TOGGLE || !contact)))
        return result;
    if (release == CUI_HOVER_CARD_RELEASE_RAW_PRIMARY && contact)
        memset(contact, 0, sizeof(*contact));
    const cui_hover_handler observer = handler;
    const uint64_t frame = cui_frame_sequence(ui);
    const bool previous = state->open;
    const bool focused_inside = focus_scope && frame && previous && cui_focus_within(ui, id);
    result.lifecycle.valid = true;
    if (p.mode == CUI_HOVER_CARD_DESKTOP_HOVER) {
        if (contact)
            memset(contact, 0, sizeof(*contact));
        result.lifecycle.control_result = cui_content_begin_hover_card_model(
            ui, id, theme, state, name, options, true, panel, text_override, placement, scope);
    } else {
        if (contact && (!frame || contact->context != ui || contact->card != id ||
                        contact->frame == UINT64_MAX || contact->frame + 1 != frame || !previous))
            memset(contact, 0, sizeof(*contact));
        size_t n = 0;
        const cui_event *events = cui_frame_events(ui, &n);
        bool escape = cui_content_hover_escape(ui, id, events, n, scope);
        bool outside = false;
        if (frame && previous && !options.disabled) {
            if (release == CUI_HOVER_CARD_RELEASE_RAW_PRIMARY) {
                const cui_rect panel = cui_bounds(ui, id);
                if (cui_hover_card_ext_rect_valid(panel) && cui_pointer_scope_allowed(ui, id))
                    for (size_t i = 0; i < n; ++i) {
                        const cui_event e = events[i];
                        if (e.type == CUI_EVENT_POINTER_UP &&
                            e.pointer_button == CUI_POINTER_PRIMARY && !cui_event_consumed(ui, i) &&
                            isfinite(e.x) && isfinite(e.y) &&
                            !cui_hover_card_ext_contains(panel, e.x, e.y))
                            outside = true;
                    }
            } else if (p.outside_tap)
                outside =
                    cui_hover_card_ext_outside_release(ui, id, options.trigger, contact, events, n);
        }
        /* Protected work does not accept caller asserted input or outside taps. */
        bool open = previous;
        if (frame && outside)
            open = false;
        if (frame && p.accepted_trigger_activation)
            open = !previous;
        if (options.disabled || escape)
            open = false;
        *state = (cui_hover_state){
            .open = open, .target = open, .suppressed = escape || (state->suppressed && !open)};
        if (contact) {
            if (!open || options.disabled || escape || !p.outside_tap ||
                release == CUI_HOVER_CARD_RELEASE_RAW_PRIMARY)
                memset(contact, 0, sizeof(*contact));
            if (release == CUI_HOVER_CARD_RELEASE_LEGACY) {
                contact->context = ui;
                contact->card = id;
                contact->frame = frame;
            }
        }
        if (previous != open)
            cui_invalidate(ui);
        result.lifecycle.control_result = cui_content_begin_hover_card_model(
            ui, id, theme, state, name, options, false, panel, text_override, placement, scope);
        if (contact && !state->open)
            memset(contact, 0, sizeof(*contact));
    }
    if (focused_inside && !state->open)
        cui_hover_card_restore_trigger(ui, options.trigger);
    if (p.relationship && frame && frame == cui_frame_sequence(ui))
        result.relationship_applied = cui_hover_card_ext_relationship(
            ui, options.trigger, id, result.lifecycle.control_result,
            p.mode == CUI_HOVER_CARD_TAP_TOGGLE);
    result.lifecycle.changed = previous != state->open;
    if (result.lifecycle.changed && frame && frame == cui_frame_sequence(ui) &&
        observer.on_change) {
        cui_hover_lifecycle_event event;
        memset(&event, 0, sizeof(event));
        (void)cui_component_event_init(&event.event, CUI_COMPONENT_EVENT_LIFECYCLE, id,
                                       CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        event.event.flags = CUI_COMPONENT_EVENT_HAS_FRAME;
        event.event.frame_sequence = frame;
        event.previous_open = previous;
        event.open = state->open;
        result.lifecycle.change_count = 1;
        observer.on_change(observer.user, &event);
    }
    return result;
}

cui_hover_card_extended_result cui_begin_hover_card_with_release(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_hover_state *state, cui_str name,
    cui_hover_options options, const cui_hover_card_policy *policy, cui_hover_card_contact *contact,
    cui_hover_card_release_policy release, cui_hover_handler handler) {
    return cui_hover_card_ext_begin(ui, id, theme, state, name, options, policy, contact, release,
                                    handler, NULL, false, NULL, CUI_HOVER_CARD_UNSCOPED);
}

cui_hover_card_extended_result
cui_begin_hover_card_extended(cui_context *ui, cui_id id, const cui_theme *theme,
                              cui_hover_state *state, cui_str name, cui_hover_options options,
                              const cui_hover_card_policy *policy, cui_hover_card_contact *contact,
                              cui_hover_handler handler) {
    return cui_begin_hover_card_with_release(ui, id, theme, state, name, options, policy, contact,
                                             CUI_HOVER_CARD_RELEASE_LEGACY, handler);
}

static cui_hover_card_extended_result cui_hover_card_present(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_hover_state *state, cui_str name,
    cui_hover_options options, const cui_hover_card_presentation_v1 *presentation,
    cui_hover_card_contact *contact, cui_hover_handler handler, cui_hover_card_scope scope) {
    cui_hover_card_placement placement;
    const cui_hover_card_placement *placement_override = NULL;
    if (presentation && presentation->anchored) {
        placement = (cui_hover_card_placement){.position = {.mode = CUI_POPOVER_POSITION_ANCHOR,
                                                            .anchor = presentation->anchor,
                                                            .custom_offset = true,
                                                            .offset = options.gap},
                                               .resolve = cui_popover_position_resolve};
        cui_rect checked;
        if (!options.trigger ||
            !placement.resolve((cui_rect){0}, (cui_size){1, 1}, options.viewport, 0,
                               placement.position, &checked))
            return (cui_hover_card_extended_result){0};
        placement_override = &placement;
    }
    cui_popover_style style;
    const cui_popover_style *panel = NULL;
    bool text_override = false;
    if (presentation && (presentation->appearance != CUI_POPOVER_APPEARANCE_LEGACY ||
                         presentation->panel.flags || presentation->panel.shadow_count)) {
        if (!cui_popover_style_resolve(theme, presentation->appearance, presentation->panel,
                                       &style))
            return (cui_hover_card_extended_result){0};
        panel = &style;
        text_override = presentation->appearance == CUI_POPOVER_APPEARANCE_SOURCE ||
                        (presentation->panel.flags & CUI_POPOVER_REFINE_FOREGROUND) != 0;
    }
    return cui_hover_card_ext_begin(
        ui, id, theme, state, name, options, presentation ? &presentation->input : NULL, contact,
        presentation ? presentation->release : CUI_HOVER_CARD_RELEASE_LEGACY, handler, panel,
        text_override, placement_override, scope);
}
cui_hover_card_extended_result
cui_begin_hover_card_present_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                cui_hover_state *state, cui_str name, cui_hover_options options,
                                const cui_hover_card_presentation_v1 *presentation,
                                cui_hover_card_contact *contact, cui_hover_handler handler) {
    return cui_hover_card_present(ui, id, theme, state, name, options, presentation, contact,
                                  handler, CUI_HOVER_CARD_UNSCOPED);
}
cui_hover_card_extended_result
cui_begin_hover_card_focus_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                              cui_hover_state *state, cui_str name, cui_hover_options options,
                              const cui_hover_card_presentation_v1 *presentation,
                              cui_hover_card_contact *contact, cui_hover_handler handler) {
    return cui_hover_card_present(ui, id, theme, state, name, options, presentation, contact,
                                  handler, CUI_HOVER_CARD_FOCUS_SCOPE);
}
cui_hover_card_extended_result cui_begin_hover_card_routed_focus_v1(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_hover_state *state, cui_str name,
    cui_hover_options options, const cui_hover_card_presentation_v1 *presentation,
    cui_hover_card_contact *contact, cui_hover_handler handler) {
    return cui_hover_card_present(ui, id, theme, state, name, options, presentation, contact,
                                  handler, CUI_HOVER_CARD_ROUTED_SCOPE);
}
void cui_end_hover_card_focus_v1(cui_context *ui) {
    cui_end_hover_card(ui);
    cui_end_focus_scope(ui);
}
