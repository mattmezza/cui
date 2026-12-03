/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_hover_card_extended.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#ifdef NDEBUG
#error Assertions must be enabled
#endif
typedef struct {
    cui_context *ui;
    cui_hover_state state;
    cui_hover_card_contact contact;
    cui_hover_card_policy policy;
    cui_hover_card_release_policy release;
    const cui_hover_card_presentation_v1 *presentation;
    bool with_release, mouse, no_contact;
    cui_hover_options options;
    cui_hover_card_extended_result result;
    cui_hover_lifecycle_event saved;
    cui_draw_list draw;
    unsigned calls, children, passive;
    bool omit, missing, consume_before, consume_after, disabled_trigger, legacy, no_handler;
    bool keyboard, fill_resource, modal;
    bool scoped, routed, portaled_child, overlapping_outsider;
    cui_id focus_at_change;
} fixture;
static cui_semantic semantic(cui_context *ui, cui_id id) {
    size_t n;
    const cui_semantic *s = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; ++i)
        if (s[i].id == id)
            return s[i];
    return (cui_semantic){0};
}
static bool trigger_expandable(cui_context *ui) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == 41)
            return cui_semantic_expandable_v1(ui, i);
    return false;
}
static void changed(void *user, const cui_hover_lifecycle_event *e) {
    fixture *f = user;
    assert(!f->children && e->previous_open != e->open && e->open == f->state.open);
    assert(e->event.target == 42 && e->event.kind == CUI_COMPONENT_EVENT_LIFECYCLE);
    assert(e->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    assert(e->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(e->event.frame_sequence == cui_frame_sequence(f->ui));
    if (f->policy.relationship && !f->missing) {
        cui_semantic t = semantic(f->ui, 41);
        bool admitted = semantic(f->ui, 42).id != 0;
        assert(t.details.expanded == admitted && t.details.controls == (admitted ? 42 : 0));
    }
    f->calls++;
    f->saved = *e;
    f->focus_at_change = cui_focused(f->ui);
}
static fixture create(void) {
    fixture f;
    memset(&f, 0, sizeof(f));
    f.ui = cui_create((cui_config){.width = 300, .height = 220});
    assert(f.ui);
    f.policy = (cui_hover_card_policy){
        .mode = CUI_HOVER_CARD_TAP_TOGGLE, .relationship = true, .outside_tap = true};
    f.options = (cui_hover_options){.trigger = 41,
                                    .viewport = {0, 0, 300, 220},
                                    .side = CUI_POPUP_BELOW,
                                    .width = 140,
                                    .height = 70,
                                    .open_delay = 10,
                                    .close_delay = 10,
                                    .dt = .1f};
    return f;
}
static void frame(fixture *f) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(f->ui, 300, 220, .016f));
    if (f->consume_before)
        assert(cui_consume_event(f->ui, 0));
    cui_begin_box(
        f->ui, 1,
        (cui_box){
            .width = 300, .height = 220, .inert = f->passive == 1, .layout_only = f->passive == 2});
    if (f->modal) {
        assert(cui_begin_focus_scope(f->ui, 99, true));
        cui_begin_box(f->ui, 99, (cui_box){.width = 20, .height = 20});
        cui_interact(f->ui, 99, CUI_ROLE_GROUP, cui_string("Modal"), false, false, 0);
        cui_end_box(f->ui);
        cui_end_focus_scope(f->ui);
    }
    bool accepted = false;
    if (!f->missing) {
        accepted = cui_button(f->ui, 41, &theme, cui_string("Trigger"), f->disabled_trigger);
        cui_set_semantic_details(f->ui, 41,
                                 (cui_semantic_details){.required = true,
                                                        .readonly = true,
                                                        .description = cui_string("Preserve me"),
                                                        .focus_target = 41,
                                                        .release_key_activation = !f->keyboard});
    }
    if (f->consume_after)
        assert(cui_consume_event(f->ui, 0));
    f->children = 0;
    if (f->fill_resource)
        assert(cui_resource_get(f->ui, 99, 99, 1, NULL, NULL));
    if (!f->omit) {
        cui_hover_handler handler = {f->no_handler ? NULL : changed, f};
        if (f->legacy)
            f->result.lifecycle = cui_begin_hover_card_events(
                f->ui, 42, &theme, &f->state, cui_string("Details"), f->options, handler);
        else {
            f->policy.accepted_trigger_activation = accepted;
            if (f->presentation || f->scoped) {
                cui_hover_card_presentation_v1 presentation =
                    f->presentation ? *f->presentation : (cui_hover_card_presentation_v1){0};
                presentation.input = f->policy;
                presentation.release = f->release;
                if (f->routed)
                    f->result = cui_begin_hover_card_routed_focus_v1(
                        f->ui, 42, &theme, &f->state, cui_string("Details"), f->options,
                        &presentation, f->no_contact ? NULL : &f->contact, handler);
                else if (f->scoped)
                    f->result = cui_begin_hover_card_focus_v1(
                        f->ui, 42, &theme, &f->state, cui_string("Details"), f->options,
                        &presentation, f->no_contact ? NULL : &f->contact, handler);
                else
                    f->result = cui_begin_hover_card_present_v1(
                        f->ui, 42, &theme, &f->state, cui_string("Details"), f->options,
                        &presentation, f->no_contact ? NULL : &f->contact, handler);
            } else if (f->with_release)
                f->result = cui_begin_hover_card_with_release(
                    f->ui, 42, &theme, &f->state, cui_string("Details"), f->options, &f->policy,
                    f->no_contact ? NULL : &f->contact, f->release, handler);
            else
                f->result = cui_begin_hover_card_extended(f->ui, 42, &theme, &f->state,
                                                          cui_string("Details"), f->options,
                                                          &f->policy, &f->contact, handler);
            assert(f->result.lifecycle.valid);
        }
        if (f->result.lifecycle.control_result) {
            f->children++;
            if (f->portaled_child)
                cui_begin_portal(f->ui, 71, (cui_box){0}, (cui_rect){210, 145, 85, 40}, 120);
            (void)cui_button(f->ui, 43, &theme, cui_string("Child"), false);
            if (f->portaled_child)
                cui_end_box(f->ui);
            if (f->presentation)
                cui_label(f->ui, &theme, cui_string("Card text"));
            if (f->scoped)
                cui_end_hover_card_focus_v1(f->ui);
            else
                cui_end_hover_card(f->ui);
        }
    }
    if (f->scoped || f->overlapping_outsider) {
        if (f->overlapping_outsider)
            cui_begin_portal(f->ui, 72, (cui_box){0}, (cui_rect){5, 42, 95, 40}, 121);
        (void)cui_button(f->ui, 44, &theme, cui_string("Outside"), false);
        if (f->overlapping_outsider)
            cui_end_box(f->ui);
    }
    if (f->presentation)
        cui_label(f->ui, &theme, cui_string("Outside text"));
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) ==
           (f->fill_resource && f->state.open ? CUI_ERROR_CAPACITY : CUI_OK));
}
static void event(fixture *f, cui_event_type type, float x, float y, uint64_t contact) {
    assert(cui_queue_event(
        f->ui, (cui_event){.type = type,
                           .x = x,
                           .y = y,
                           .pointer_type = f->mouse ? CUI_POINTER_MOUSE : CUI_POINTER_TOUCH,
                           .pointer_id = contact,
                           .pointer_device = 2}));
}
static void tap(fixture *f, cui_id id) {
    cui_rect b = cui_bounds(f->ui, id);
    assert(b.w > 0 && b.h > 0);
    event(f, CUI_EVENT_POINTER_DOWN, b.x + b.w / 2, b.y + b.h / 2, 1);
    event(f, CUI_EVENT_POINTER_UP, b.x + b.w / 2, b.y + b.h / 2, 1);
    frame(f);
}
static void opened(fixture *f) {
    frame(f);
    tap(f, 41);
    assert(f->state.open && f->result.lifecycle.control_result && f->result.relationship_applied);
    assert(f->result.lifecycle.changed && f->result.lifecycle.change_count == 1);
    cui_semantic t = semantic(f->ui, 41), c = semantic(f->ui, 42);
    assert(t.details.required && t.details.readonly && t.details.focus_target == 41);
    assert(t.details.release_key_activation && t.details.description.length == 11);
    assert(t.details.expanded && t.details.controls == 42 && c.details.parent == 41);
    assert(c.role == CUI_ROLE_GROUP && c.name.length == 7);
}
static void mobile(void) {
    fixture f = create();
    frame(&f);
    assert(trigger_expandable(f.ui) && !semantic(f.ui, 41).details.expanded);
    cui_focus(f.ui, 41);
    event(&f, CUI_EVENT_POINTER_MOVE, 2, 2, 0);
    f.options.dt = 100;
    frame(&f);
    assert(!f.state.open && !f.state.pending);
    tap(&f, 41);
    assert(f.state.open);
    assert(trigger_expandable(f.ui) && semantic(f.ui, 41).details.expanded);
    tap(&f, 43);
    assert(f.state.open && !f.result.lifecycle.changed);
    tap(&f, 41);
    assert(!f.state.open && f.result.lifecycle.changed);
    assert(!semantic(f.ui, 41).details.expanded && !semantic(f.ui, 41).details.controls);
    assert(trigger_expandable(f.ui));
    f.omit = true;
    frame(&f);
    assert(semantic(f.ui, 41).id && !trigger_expandable(f.ui));
    f.omit = false;
    f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
    f.policy.outside_tap = false;
    f.options.open_delay = 0;
    cui_focus(f.ui, 41);
    frame(&f);
    assert(f.state.open && semantic(f.ui, 41).details.controls == 42);
    assert(!trigger_expandable(f.ui));
    cui_destroy(f.ui);
}
static void outside_cases(void) {
    for (unsigned mode = 0; mode < 11; ++mode) {
        fixture f = create();
        opened(&f);
        unsigned before = f.calls;
        event(&f, CUI_EVENT_POINTER_DOWN, 280, 200, 1);
        frame(&f);
        assert(f.contact.active && f.contact.pending);
        switch (mode) {
        case 1:
            event(&f, CUI_EVENT_CANCEL, 0, 0, 1);
            break;
        case 2:
            event(&f, CUI_EVENT_POINTER_MOVE, 288, 200, 1);
            event(&f, CUI_EVENT_POINTER_MOVE, 280, 200, 1);
            break;
        case 3:
            f.consume_before = true;
            break;
        case 4:
            event(&f, CUI_EVENT_POINTER_UP, 280, 200, 99);
            break;
        case 5:
            event(&f, CUI_EVENT_POINTER_DOWN, 281, 200, 2);
            break;
        case 6:
            event(&f, CUI_EVENT_SCROLL, 280, 200, 1);
            break;
        case 7:
            f.omit = true;
            frame(&f);
            f.omit = false;
            break;
        case 8:
            f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
            f.policy.outside_tap = false;
            frame(&f);
            f.policy.mode = CUI_HOVER_CARD_TAP_TOGGLE;
            f.policy.outside_tap = true;
            break;
        case 9:
            event(&f, CUI_EVENT_GESTURE, 280, 200, 1);
            break;
        case 10:
            f.options.disabled = true;
            break;
        default:
            break;
        }
        if (mode != 4)
            event(&f, CUI_EVENT_POINTER_UP, 280, 200, 1);
        frame(&f);
        assert(f.state.open == (mode != 0 && mode != 10));
        assert(f.calls == before + (mode == 0 || mode == 10));
        cui_destroy(f.ui);
    }
    fixture f = create();
    opened(&f);
    cui_rect b = cui_bounds(f.ui, 43);
    event(&f, CUI_EVENT_POINTER_DOWN, b.x + 2, b.y + 2, 1);
    frame(&f);
    event(&f, CUI_EVENT_POINTER_UP, 280, 200, 1);
    frame(&f);
    assert(f.state.open);
    event(&f, CUI_EVENT_POINTER_DOWN, 280, 200, 1);
    event(&f, CUI_EVENT_POINTER_UP, 280, 200, 1);
    frame(&f);
    assert(!f.state.open);
    cui_destroy(f.ui);
}
static void acceptance_and_escape(void) {
    for (unsigned mode = 0; mode < 4; ++mode) {
        fixture f = create();
        f.keyboard = mode >= 2;
        frame(&f);
        if (mode < 2) {
            assert(cui_queue_event(
                f.ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                  .accessibility_target = 41,
                                  .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
            f.consume_before = mode == 0;
            f.consume_after = mode == 1;
        } else {
            cui_focus(f.ui, 41);
            assert(cui_queue_event(f.ui,
                                   (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
            assert(
                cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_ENTER}));
            f.disabled_trigger = mode == 3;
        }
        frame(&f);
        assert(f.state.open == (mode == 1 || mode == 2));
        cui_destroy(f.ui);
    }
    fixture f = create();
    opened(&f);
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                             .key = CUI_KEY_ESCAPE,
                                             .repeat = true,
                                             .modifiers = CUI_MOD_CTRL}));
    f.consume_before = true;
    frame(&f);
    assert(!f.state.open && f.state.suppressed && f.calls == 2);
    cui_hover_lifecycle_event copy = f.saved;
    cui_destroy(f.ui);
    assert(!copy.open && copy.previous_open && copy.event.frame_sequence);
}
static void relationships_and_protection(void) {
    fixture f = create();
    opened(&f);
    f.options.viewport.w = 0;
    frame(&f);
    assert(!f.state.open && !f.result.lifecycle.control_result && f.result.relationship_applied);
    assert(!semantic(f.ui, 41).details.expanded);
    f.missing = true;
    frame(&f);
    assert(!f.result.relationship_applied);
    cui_destroy(f.ui);
    for (unsigned scoped = 0; scoped < 2; ++scoped) {
        f = create();
        cui_destroy(f.ui);
        f.ui = cui_create((cui_config){.width = 300, .height = 220, .max_resources = 1});
        assert(f.ui);
        f.scoped = scoped != 0;
        f.fill_resource = true;
        f.options.height = 0;
        frame(&f);
        tap(&f, 41);
        assert(f.state.open && !f.result.lifecycle.control_result && f.result.relationship_applied);
        assert(f.result.lifecycle.changed && !semantic(f.ui, 41).details.expanded);
        assert(!semantic(f.ui, 43).id && !cui_focus_within(f.ui, 42));
        cui_destroy(f.ui);
    }
    for (unsigned mode = 0; mode < 3; ++mode) {
        f = create();
        opened(&f);
        f.passive = mode;
        f.no_handler = mode == 0;
        f.options.disabled = true;
        unsigned before = f.calls;
        frame(&f);
        assert(!f.state.open && f.result.lifecycle.changed && !f.result.lifecycle.change_count);
        assert(f.calls == before && f.result.relationship_applied == (mode == 0));
        cui_destroy(f.ui);
    }
}
static void routed_input_and_validation(void) {
    fixture f = create();
    frame(&f);
    cui_rect b = cui_bounds(f.ui, 41);
    /* A cancelled real trigger contact does not become the caller assertion. */
    event(&f, CUI_EVENT_POINTER_DOWN, b.x + 2, b.y + 2, 1);
    event(&f, CUI_EVENT_CANCEL, 0, 0, 1);
    event(&f, CUI_EVENT_POINTER_UP, b.x + 2, b.y + 2, 1);
    frame(&f);
    assert(!f.state.open && !f.policy.accepted_trigger_activation);
    /* Desktop primary pointer can explicitly use tap mode too. */
    assert(cui_queue_event(
        f.ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = b.x + 2, .y = b.y + 2}));
    assert(cui_queue_event(f.ui,
                           (cui_event){.type = CUI_EVENT_POINTER_UP, .x = b.x + 2, .y = b.y + 2}));
    frame(&f);
    assert(f.state.open && f.policy.accepted_trigger_activation);
    event(&f, CUI_EVENT_POINTER_DOWN, 280, 200, 1);
    frame(&f);
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                             .x = 280,
                                             .y = 200,
                                             .pointer_type = CUI_POINTER_TOUCH,
                                             .pointer_id = 1,
                                             .pointer_device = 9}));
    frame(&f);
    assert(f.state.open);
    cui_hover_state before = f.state;
    cui_hover_card_contact old_contact = f.contact;
    cui_theme theme = cui_theme_light();
    cui_hover_card_policy invalid = {.mode = (cui_hover_card_mode)99};
    cui_hover_card_extended_result invalid_result =
        cui_begin_hover_card_extended(f.ui, 42, &theme, &f.state, cui_string("Details"), f.options,
                                      &invalid, &f.contact, (cui_hover_handler){changed, &f});
    assert(!invalid_result.lifecycle.valid);
    assert(!memcmp(&before, &f.state, sizeof(before)) &&
           !memcmp(&old_contact, &f.contact, sizeof(old_contact)));
    cui_destroy(f.ui);
    f = create();
    opened(&f);
    f.modal = true;
    frame(&f);
    event(&f, CUI_EVENT_POINTER_DOWN, 280, 200, 1);
    event(&f, CUI_EVENT_POINTER_UP, 280, 200, 1);
    frame(&f);
    assert(f.state.open && !f.result.lifecycle.changed);
    cui_destroy(f.ui);
}
static void independent_cards(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 300});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_hover_state state[2] = {{0}};
    cui_hover_card_contact contact[2] = {{0}};
    for (unsigned step = 0; step < 4; ++step) {
        if (step == 1)
            for (unsigned i = 0; i < 2; ++i)
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                    .accessibility_target = 10 + 10 * i,
                                    .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
        if (step == 2)
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                                   .pointer_button = CUI_POINTER_PRIMARY,
                                                   .x = 490,
                                                   .y = 290}));
        if (step == 3)
            assert(cui_queue_event(ui,
                                   (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
        assert(cui_begin_frame(ui, 500, 300, .016f));
        bool accepted[2];
        for (unsigned i = 0; i < 2; ++i)
            accepted[i] = cui_button(ui, 10 + 10 * i, &theme, cui_string("Trigger"), false);
        for (unsigned i = 0; i < 2; ++i) {
            cui_hover_card_policy policy = {.mode = CUI_HOVER_CARD_TAP_TOGGLE,
                                            .accepted_trigger_activation = accepted[i],
                                            .outside_tap = true,
                                            .relationship = true};
            cui_hover_card_extended_result r = cui_begin_hover_card_with_release(
                ui, 11 + 10 * i, &theme, &state[i], cui_string("Details"),
                (cui_hover_options){.trigger = 10 + 10 * i,
                                    .viewport = {0, 0, 500, 300},
                                    .width = 140,
                                    .height = 70},
                &policy, &contact[i],
                i ? CUI_HOVER_CARD_RELEASE_RAW_PRIMARY : CUI_HOVER_CARD_RELEASE_LEGACY,
                (cui_hover_handler){0});
            assert(r.lifecycle.valid && r.relationship_applied);
            const bool expected = step == 1 || (step == 2 && i == 0);
            assert(r.lifecycle.control_result == expected);
            if (r.lifecycle.control_result)
                cui_end_hover_card(ui);
            assert(semantic(ui, 10 + 10 * i).details.controls == (expected ? 11 + 10 * i : 0));
        }
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
}
static void desktop_parity(void) {
    fixture a = create(), b = create();
    a.legacy = true;
    a.policy.relationship = false;
    b.policy = (cui_hover_card_policy){0};
    b.with_release = true;
    for (unsigned step = 0; step < 6; ++step) {
        if (step == 1) {
            cui_focus(a.ui, 41);
            cui_focus(b.ui, 41);
            a.options.open_delay = b.options.open_delay = 0;
        }
        if (step == 3) {
            assert(cui_queue_event(a.ui,
                                   (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
            assert(cui_queue_event(b.ui,
                                   (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
            a.consume_before = b.consume_before = true;
        }
        if (step == 4) {
            a.consume_before = b.consume_before = false;
            cui_focus(a.ui, 0);
            cui_focus(b.ui, 0);
        }
        frame(&a);
        frame(&b);
        assert(a.state.open == b.state.open && a.state.pending == b.state.pending &&
               a.state.suppressed == b.state.suppressed && a.state.target == b.state.target &&
               a.state.elapsed == b.state.elapsed);
        assert(a.result.lifecycle.control_result == b.result.lifecycle.control_result);
        assert(a.result.lifecycle.changed == b.result.lifecycle.changed && a.calls == b.calls);
        cui_rect x = cui_bounds(a.ui, 42), y = cui_bounds(b.ui, 42);
        assert(!memcmp(&x, &y, sizeof(x)) && !semantic(b.ui, 41).details.controls);
        assert(a.draw.count == b.draw.count);
        for (size_t i = 0; i < a.draw.count; ++i) {
            const cui_draw_command *p = &a.draw.commands[i], *q = &b.draw.commands[i];
            assert(p->type == q->type && !memcmp(&p->bounds, &q->bounds, sizeof(p->bounds)));
            assert(!memcmp(&p->color, &q->color, sizeof(p->color)) && p->font_size == q->font_size);
            if (p->type == CUI_DRAW_TEXT)
                assert(p->text.length == q->text.length &&
                       !memcmp(p->text.data, q->text.data, p->text.length));
        }
    }
    cui_destroy(a.ui);
    cui_destroy(b.ui);
}
static void raw_release(void) {
    /* An entry-open model without previous panel geometry cannot be dismissed. */
    fixture fresh = create();
    fresh.with_release = true;
    fresh.no_contact = true;
    fresh.release = CUI_HOVER_CARD_RELEASE_RAW_PRIMARY;
    frame(&fresh); /* Establish trigger geometry, with no submitted panel. */
    fresh.state.open = fresh.state.target = true;
    event(&fresh, CUI_EVENT_POINTER_UP, 280, 200, 1);
    frame(&fresh);
    assert(fresh.state.open && !fresh.calls);
    cui_destroy(fresh.ui);
    for (unsigned mode = 0; mode < 18; ++mode) {
        fixture f = create();
        f.with_release = true;
        f.mouse = true;
        f.release = CUI_HOVER_CARD_RELEASE_RAW_PRIMARY;
        opened(&f);
        const unsigned before = f.calls;
        cui_rect panel = cui_bounds(f.ui, 42), trigger = cui_bounds(f.ui, 41);
        float x = 280, y = 200;
        if (mode == 1) { /* Inside press, arbitrarily long drag, unmatched release. */
            event(&f, CUI_EVENT_POINTER_DOWN, panel.x + 2, panel.y + 2, 1);
            event(&f, CUI_EVENT_POINTER_MOVE, 299, 219, 1);
        }
        if (mode == 2) {
            x = panel.x + 2;
            y = panel.y + 2;
        }
        if (mode == 3)
            f.consume_before = true;
        if (mode == 4)
            event(&f, CUI_EVENT_CANCEL, 0, 0, 1);
        if (mode == 5)
            event(&f, CUI_EVENT_GESTURE, 0, 0, 1);
        if (mode == 6)
            f.options.disabled = true;
        if (mode == 7) { /* Trigger region is outside content, rejected activation closes. */
            x = trigger.x + 2;
            y = trigger.y + 2;
            f.disabled_trigger = true;
        }
        if (mode == 8)
            f.modal = true;
        if (mode == 9) {
            event(&f, CUI_EVENT_POINTER_UP, panel.x + 2, panel.y + 2, 1);
            event(&f, CUI_EVENT_POINTER_UP, 280, 200, 2);
        }
        if (mode == 10) {
            event(&f, CUI_EVENT_POINTER_UP, 280, 200, 2);
            x = panel.x + 2;
            y = panel.y + 2;
        }
        if (mode == 11)
            x = NAN;
        if (mode == 13)
            f.no_contact = true;
        if (mode == 14)
            event(&f, CUI_EVENT_SCROLL, 0, 0, 1);
        if (mode == 15 || mode == 16)
            f.passive = mode - 14;
        if (mode == 17)
            f.policy.outside_tap = false; /* Raw policy overrides the legacy flag. */
        assert(
            cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                              .x = x,
                                              .y = y,
                                              .pointer_type = CUI_POINTER_MOUSE,
                                              .pointer_id = 99,
                                              .pointer_button = mode == 12 ? CUI_POINTER_SECONDARY
                                                                           : CUI_POINTER_PRIMARY}));
        frame(&f);
        bool remains = mode == 2 || mode == 3 || mode == 8 || mode == 11 || mode == 12 ||
                       mode == 15 || mode == 16;
        assert(f.state.open == remains && f.calls == before + !remains);
        assert(!f.contact.context && !f.contact.active);
        cui_destroy(f.ui);
    }
    fixture f = create();
    f.with_release = true;
    f.release = CUI_HOVER_CARD_RELEASE_RAW_PRIMARY;
    frame(&f);
    tap(&f, 41); /* Closed entry activation opens despite outside release. */
    assert(f.state.open);
    tap(&f, 41);
    assert(!f.state.open && f.calls == 2);
    cui_hover_state before = f.state;
    f.contact.active = true;
    cui_hover_card_contact saved_contact = f.contact;
    cui_theme theme = cui_theme_light();
    cui_hover_card_extended_result r = cui_begin_hover_card_with_release(
        f.ui, 42, &theme, &f.state, cui_string("Details"), f.options, &f.policy, &f.contact,
        (cui_hover_card_release_policy)99, (cui_hover_handler){changed, &f});
    assert(!r.lifecycle.valid && !memcmp(&before, &f.state, sizeof(before)));
    assert(!memcmp(&saved_contact, &f.contact, sizeof(saved_contact)));
    f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
    r = cui_begin_hover_card_with_release(
        f.ui, 42, &theme, &f.state, cui_string("Details"), f.options, &f.policy, NULL,
        CUI_HOVER_CARD_RELEASE_RAW_PRIMARY, (cui_hover_handler){0});
    assert(!r.lifecycle.valid && !memcmp(&before, &f.state, sizeof(before)));
    cui_destroy(f.ui);
}
static bool same_color(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
static bool same_rect(cui_rect a, cui_rect b) {
    return fabsf(a.x - b.x) < .001f && fabsf(a.y - b.y) < .001f && fabsf(a.w - b.w) < .001f &&
           fabsf(a.h - b.h) < .001f;
}
static float check_panel(const fixture *f, cui_color fill, cui_color foreground, float padding,
                         float radius, size_t drop_count, size_t inset_count, bool border) {
    cui_rect panel = cui_bounds(f->ui, 42);
    unsigned fill_count = 0, border_count = 0, clip_count = 0, inner_text = 0, outside_text = 0;
    for (size_t i = 0; i < f->draw.count; ++i) {
        const cui_draw_command *command = &f->draw.commands[i];
        if (same_rect(command->bounds, panel)) {
            if (command->type == CUI_DRAW_RECT) {
                assert(same_color(command->color, fill));
                assert(command->custom_corners && command->corner_radii.top_left == radius);
                fill_count++;
            }
            border_count += command->type == CUI_DRAW_BORDER;
            clip_count += command->type == CUI_DRAW_CLIP_PUSH;
        }
        if (command->type == CUI_DRAW_DROP_SHADOW || command->type == CUI_DRAW_INSET_SHADOW) {
            assert(same_rect(command->shadow.caster, panel));
            assert(command->shadow.radii.top_left == radius);
            if (command->type == CUI_DRAW_DROP_SHADOW) {
                assert(drop_count);
                drop_count--;
            } else {
                assert(inset_count && command->shadow.layer.sigma == 1);
                inset_count--;
            }
        }
        if (command->type != CUI_DRAW_TEXT)
            continue;
        if (command->text.length == 9 && !memcmp(command->text.data, "Card text", 9)) {
            assert(same_color(command->color, foreground));
            assert(command->bounds.x == panel.x + padding);
            inner_text++;
        } else if (command->text.length == 12 && !memcmp(command->text.data, "Outside text", 12)) {
            assert(same_color(command->color, cui_theme_light().text));
            outside_text++;
        }
    }
    assert(fill_count == (fill.a != 0) && border_count == border && clip_count == 1);
    assert(!drop_count && !inset_count && inner_text == 1 && outside_text == 1);
    return panel.h;
}
static void styled_panel(void) {
    fixture f = create();
    cui_theme theme = cui_theme_light();
    cui_hover_card_presentation_v1 presentation = {.appearance = CUI_POPOVER_APPEARANCE_SOURCE};
    f.presentation = &presentation;
    f.options.height = 0;
    f.release = CUI_HOVER_CARD_RELEASE_RAW_PRIMARY;
    f.no_contact = true;
    opened(&f);
    frame(&f);
    float themed =
        check_panel(&f, theme.popover, theme.popover_foreground, 12, theme.radius, 3, 0, false);
    presentation.appearance = CUI_POPOVER_APPEARANCE_NONE;
    frame(&f);
    frame(&f);
    float bare = check_panel(&f, (cui_color){0}, theme.text, 0, 0, 0, 0, false);
    assert(fabsf(themed - bare - 24) < .001f && f.calls == 1 && !f.result.lifecycle.changed);

    presentation.panel = (cui_popover_refinement){
        .flags = CUI_POPOVER_REFINE_BACKGROUND | CUI_POPOVER_REFINE_FOREGROUND |
                 CUI_POPOVER_REFINE_BORDER | CUI_POPOVER_REFINE_RADIUS |
                 CUI_POPOVER_REFINE_PADDING | CUI_POPOVER_REFINE_SHADOWS,
        .background = {19, 50, 72, 255},
        .foreground = {240, 230, 203, 255},
        .border = {73, 92, 122, 255},
        .border_width = 2,
        .radius = 9,
        .padding = 16,
        .shadow_count = 1};
    assert(cui_box_shadow_from_css(0, 0, 2, 1, (cui_color){0, 0, 0, 70}, CUI_BOX_SHADOW_INSET,
                                   &presentation.panel.shadows[0]));
    frame(&f);
    frame(&f);
    float custom = check_panel(&f, presentation.panel.background, presentation.panel.foreground, 16,
                               9, 0, 1, true);
    /* Border is paint-only and does not alter Clay padding. */
    assert(fabsf(custom - bare - 32) < .001f && f.calls == 1);
    tap(&f, 41);
    assert(!f.state.open && f.calls == 2 && !semantic(f.ui, 41).details.expanded);

    presentation.input = f.policy;
    presentation.input.accepted_trigger_activation = true;
    presentation.panel.padding = NAN;
    f.contact.active = true;
    const cui_hover_state prior = f.state;
    const cui_hover_card_contact contact = f.contact;
    assert(cui_begin_frame(f.ui, 300, 220, .016f));
    cui_hover_card_extended_result result = cui_begin_hover_card_present_v1(
        f.ui, 42, &theme, &f.state, cui_string("Details"), f.options, &presentation, &f.contact,
        (cui_hover_handler){changed, &f});
    assert(!result.lifecycle.valid && f.calls == 2);
    assert(!memcmp(&f.state, &prior, sizeof(prior)));
    assert(!memcmp(&f.contact, &contact, sizeof(contact)));
    cui_end_frame(f.ui);
    cui_destroy(f.ui);
}
typedef struct {
    cui_context *ui;
    cui_hover_state state;
    cui_hover_options options;
    cui_hover_card_presentation_v1 presentation;
    cui_rect trigger;
    bool wrapped, omit_trigger;
} anchor_fixture;

static cui_hover_card_extended_result anchor_frame(anchor_fixture *f) {
    cui_theme t = cui_theme_light();
    assert(cui_begin_frame(f->ui, 320, 240, .016f));
    cui_begin_box(f->ui, 1, (cui_box){.width = 320, .height = 240});
    if (!f->omit_trigger) {
        cui_begin_absolute_box(f->ui, 41, (cui_box){0}, f->trigger);
        cui_interact(f->ui, 41, CUI_ROLE_BUTTON, cui_string("Profile"), false, false, 0);
        cui_end_box(f->ui);
    }
    cui_hover_card_extended_result result =
        cui_begin_hover_card_present_v1(f->ui, 42, &t, &f->state, cui_string("Details"), f->options,
                                        &f->presentation, NULL, (cui_hover_handler){0});
    if (result.lifecycle.control_result) {
        cui_label(f->ui, &t,
                  cui_string(f->wrapped ? "This card uses its wrapped height to position the panel "
                                          "without moving the trigger."
                                        : "Profile"));
        cui_end_hover_card(f->ui);
    }
    cui_end_box(f->ui);
    cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return result;
}

static void anchored_panel(void) {
    anchor_fixture f = {
        .ui = cui_create((cui_config){.width = 320, .height = 240}),
        .options = {.trigger = 41,
                    .viewport = {0, 0, 320, 240},
                    .width = 90,
                    .height = 50,
                    .gap = 4,
                    .side = CUI_POPUP_BELOW},
        .presentation = {.input = {.mode = CUI_HOVER_CARD_TAP_TOGGLE}, .anchored = true},
        .trigger = {110, 100, 64, 26}};
    assert(f.ui && !anchor_frame(&f).lifecycle.control_result);
    f.presentation.input.accepted_trigger_activation = true;
    assert(anchor_frame(&f).lifecycle.control_result);
    f.presentation.input.accepted_trigger_activation = false;
    const cui_rect expected[] = {{110, 130, 90, 50}, {97, 130, 90, 50}, {84, 130, 90, 50},
                                 {110, 46, 90, 50},  {97, 46, 90, 50},  {84, 46, 90, 50},
                                 {178, 88, 90, 50},  {16, 88, 90, 50}};
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        f.presentation.anchor = (cui_popover_anchor)i;
        assert(anchor_frame(&f).lifecycle.control_result);
        assert(same_rect(cui_bounds(f.ui, 42), expected[i]));
        assert(!cui_needs_redraw(f.ui));
    }

    f.options.gap = -5;
    f.presentation.anchor = CUI_POPOVER_TOP_CENTER;
    assert(anchor_frame(&f).lifecycle.control_result);
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){97, 121, 90, 50}));
    f.options.gap = 0;
    assert(anchor_frame(&f).lifecycle.control_result);
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){97, 126, 90, 50}));
    f.trigger = (cui_rect){150, 207, 64, 26};
    assert(anchor_frame(&f).lifecycle.control_result && cui_needs_redraw(f.ui));
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){97, 126, 90, 50}));
    assert(anchor_frame(&f).lifecycle.control_result && !cui_needs_redraw(f.ui));
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){137, 182, 90, 50}));

    f.presentation.anchored = false;
    f.presentation.anchor = (cui_popover_anchor)99;
    assert(anchor_frame(&f).lifecycle.control_result);
    cui_rect legacy = cui_bounds(f.ui, 42);
    assert(legacy.y + legacy.h <= f.trigger.y);

    f.presentation.anchored = true;
    assert(!anchor_frame(&f).lifecycle.valid && f.state.open);
    f.presentation.anchor = CUI_POPOVER_TOP_CENTER;
    f.options.gap = NAN;
    assert(!anchor_frame(&f).lifecycle.valid && f.state.open);
    f.options.gap = 4;
    f.options.width = 700;
    f.options.height = 500;
    assert(anchor_frame(&f).lifecycle.control_result);
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){8, 8, 304, 224}));
    f.options.viewport = (cui_rect){100, 125, 16, 20};
    assert(anchor_frame(&f).lifecycle.control_result);
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){104, 129, 8, 12}));

    f.options.viewport = (cui_rect){0, 0, 320, 240};
    f.options.width = 100;
    f.options.height = 0;
    f.options.max_height = 86;
    assert(anchor_frame(&f).lifecycle.control_result);
    assert(anchor_frame(&f).lifecycle.control_result && !cui_needs_redraw(f.ui));
    const cui_rect compact = cui_bounds(f.ui, 42);
    assert(compact.h > 0 && compact.h < 86 && fabsf(compact.y + compact.h - 232) < .01f);
    f.wrapped = true;
    assert(anchor_frame(&f).lifecycle.control_result && cui_needs_redraw(f.ui));
    assert(anchor_frame(&f).lifecycle.control_result && !cui_needs_redraw(f.ui));
    assert(same_rect(cui_bounds(f.ui, 42), (cui_rect){132, 146, 100, 86}));

    f.omit_trigger = true;
    assert(anchor_frame(&f).lifecycle.control_result && cui_needs_redraw(f.ui));
    cui_hover_card_extended_result closed = anchor_frame(&f);
    assert(!closed.lifecycle.control_result && closed.lifecycle.changed && !f.state.open);
    assert(!anchor_frame(&f).lifecycle.control_result && !cui_needs_redraw(f.ui));
    cui_destroy(f.ui);
}

static void scoped_key(fixture *f, cui_key key, unsigned modifiers) {
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key, .modifiers = modifiers}));
    frame(f);
}
static void focus_scope(void) {
    fixture f = create();
    f.scoped = true;
    f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
    f.policy.outside_tap = false;
    f.options.open_delay = f.options.close_delay = 0;
    frame(&f);
    assert(!semantic(f.ui, 43).id && !cui_focus_within(f.ui, 42));
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 41 && f.state.open && f.calls == 1);
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 43 && f.state.open && cui_focus_within(f.ui, 42));
    scoped_key(&f, CUI_KEY_TAB, CUI_MOD_SHIFT);
    assert(cui_focused(f.ui) == 41 && !cui_focus_within(f.ui, 42));
    scoped_key(&f, CUI_KEY_TAB, 0);
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 44 && !f.state.open && !semantic(f.ui, 43).id && f.calls == 2);

    f.portaled_child = true;
    cui_focus(f.ui, 41);
    frame(&f);
    assert(cui_bounds(f.ui, 43).x >= cui_bounds(f.ui, 42).x + cui_bounds(f.ui, 42).w);
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 43 && cui_focus_within(f.ui, 42) && f.state.open);
    scoped_key(&f, CUI_KEY_ESCAPE, 0);
    assert(!f.state.open && cui_focused(f.ui) == 41 && f.focus_at_change == 41);
    assert(!semantic(f.ui, 41).details.expanded && f.result.lifecycle.change_count == 1);
    frame(&f);
    assert(!f.state.open && !f.result.lifecycle.change_count);

    cui_focus(f.ui, 44);
    frame(&f);
    cui_focus(f.ui, 41);
    frame(&f);
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 43);
    f.options.disabled = true;
    f.disabled_trigger = true;
    frame(&f);
    assert(!f.state.open && !cui_focused(f.ui) && !f.focus_at_change);

    f.options.disabled = false;
    f.disabled_trigger = false;
    cui_focus(f.ui, 41);
    frame(&f);
    scoped_key(&f, CUI_KEY_TAB, 0);
    assert(cui_focused(f.ui) == 43 && f.state.open);
    unsigned calls = f.calls;
    f.omit = true;
    frame(&f);
    assert(!cui_focus_within(f.ui, 42) && !semantic(f.ui, 43).id && f.calls == calls);
    cui_destroy(f.ui);
}
static void overlap_focus(void) {
    for (unsigned mode = 0; mode < 2; mode++) {
        fixture f = create();
        f.scoped = mode != 0;
        f.overlapping_outsider = true;
        f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
        f.policy.outside_tap = false;
        f.options.open_delay = f.options.close_delay = 0;
        frame(&f);
        cui_focus(f.ui, 41);
        frame(&f);
        assert(f.state.open);
        cui_rect panel = cui_bounds(f.ui, 42), outsider = cui_bounds(f.ui, 44);
        assert(outsider.x >= panel.x && outsider.y >= panel.y &&
               outsider.x + outsider.w <= panel.x + panel.w &&
               outsider.y + outsider.h <= panel.y + panel.h);
        cui_focus(f.ui, 44);
        frame(&f);
        assert(cui_focused(f.ui) == 44 && !cui_focus_within(f.ui, 42));
        assert(f.state.open == !f.scoped);
        cui_destroy(f.ui);
    }
}
static void routed_escape(void) {
    for (unsigned tap_mode = 0; tap_mode < 2; tap_mode++) {
        fixture f = create();
        f.scoped = f.routed = true;
        if (tap_mode)
            opened(&f);
        else {
            f.policy.mode = CUI_HOVER_CARD_DESKTOP_HOVER;
            f.policy.outside_tap = false;
            f.options.open_delay = 0;
            frame(&f);
            cui_focus(f.ui, 41);
            frame(&f);
            assert(f.state.open && f.calls == 1);
        }
        cui_focus(f.ui, 43);
        const cui_event escape = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE};
        const cui_event ignored[] = {
            escape,
            {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE, .repeat = true},
            {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE, .ime_composing = true},
            {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE, .prefer_character_input = true}};
        for (size_t i = 0; i < sizeof ignored / sizeof ignored[0]; ++i) {
            f.consume_before = i == 0;
            assert(cui_queue_event(f.ui, ignored[i]));
            frame(&f);
            assert(f.state.open && cui_focused(f.ui) == 43 && f.calls == 1);
        }
        assert(cui_queue_event(f.ui, escape) && cui_queue_event(f.ui, escape));
        frame(&f);
        assert(!f.state.open && cui_focused(f.ui) == 41 && f.focus_at_change == 41 && f.calls == 2);
        assert(!cui_event_consumed(f.ui, 0) && !cui_event_consumed(f.ui, 1));
        assert(!semantic(f.ui, 41).details.expanded && !semantic(f.ui, 43).id);
        frame(&f);
        assert(!f.state.open && f.calls == 2);
        cui_destroy(f.ui);
    }
}
int main(void) {
    anchored_panel();
    styled_panel();
    raw_release();
    mobile();
    outside_cases();
    acceptance_and_escape();
    relationships_and_protection();
    routed_input_and_validation();
    independent_cards();
    desktop_parity();
    focus_scope();
    overlap_focus();
    routed_escape();
    return 0;
}
