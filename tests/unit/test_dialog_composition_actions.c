/* SPDX-License-Identifier: MIT */
#include "dialog_composition_helpers.h"
static void wheel(dialog_fixture *f, float dy) {
    cui_rect b = f->layout.completed[5];
    assert(b.w > 0 && b.h > 0);
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = b.x + 20, .y = b.y + 20}));
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = b.x + 20, .y = b.y + 20, .dy = dy}));
}
static void actions_and_reopen(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.action_footer = true;
    f.observe_close = styled;
    f.metric[CUI_DIALOG_BODY] = 800;
    f.composition.present = (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER);
    dialog_fixture_frame(&f);
    const cui_semantic *action = dialog_semantic(&f, 101);
    assert(action && !action->disabled); /* first publication is enabled */
    float published_maximum = dialog_semantic(&f, cui_surface_part_id(50, 6))->details.scroll_max_y;
    assert(published_maximum > 0);
    wheel(&f, -2);
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_maximum, published_maximum, "admitted prior input maximum");
    assert(f.surface.body_scroll > 0);
    f.veto = true;
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(f.decisions == 1 && f.closes == 0 && f.surface.overlay.open);
    assert(f.decision == CUI_SURFACE_ACCEPTED);
    f.veto = false;
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(f.decisions == 2 && f.closes == 1 && !f.surface.overlay.open);
    assert(f.closed_reason == CUI_SURFACE_ACCEPTED);
    assert(f.close_evidence.cause == CUI_DIALOG_CLOSE_CAUSE_NONE);
    assert(f.focus_closed == 1);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    assert(f.surface.body_scroll == 0);
    dialog_fixture_frame(&f);
    assert(f.surface.overlay.open);
    /* Close/open between frames, with pointer+wheel routed against the old
     * snapshot. Neither may become an action/scroll in the new lifetime. */
    dialog_fixture_pointer(&f, 101);
    wheel(&f, -2);
    /* Explicit controlled-state closure uses the existing between-frame-safe
     * overlay helper; surface_request_close retains deferred policy timing. */
    cui_overlay_close(f.ui, &f.surface.overlay);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    f.metric[CUI_DIALOG_BODY] = 1200;
    unsigned before = f.decisions;
    dialog_fixture_frame(&f);
    assert(f.surface.overlay.open && f.decisions == before);
    dialog_equal(f.surface.body_scroll, 0, "reopen stale wheel");
    action = dialog_semantic(&f, 101);
    assert(action && !action->disabled);
    wheel(&f, -2);
    dialog_fixture_frame(&f);
    assert(f.surface.body_scroll > 0);
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(!f.surface.overlay.open && f.decisions == before + 1);
    /* Owned storage is removed only after the completed frame. */
    dialog_fixture_destroy(&f);
}
static void deferred_request(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.observe_close = styled;
    f.composition.present = 1u << CUI_DIALOG_BODY;
    f.metric[CUI_DIALOG_BODY] = 500;
    dialog_fixture_frame(&f);
    cui_surface_request_close(f.ui, &f.surface, CUI_SURFACE_CANCELLED);
    assert(f.surface.overlay.open && f.closes == 0 && f.decisions == 0);
    dialog_fixture_frame(&f);
    assert(!f.surface.overlay.open && f.closes == 1 && f.decisions == 1);
    assert(f.closed_reason == CUI_SURFACE_CANCELLED && f.focus_closed == 1);
    assert(f.close_evidence.cause ==
           (styled ? CUI_DIALOG_CLOSE_CAUSE_REQUEST : CUI_DIALOG_CLOSE_CAUSE_NONE));
    assert(!f.close_evidence.has_event);
    dialog_fixture_destroy(&f);
}

static void held_across_reopen(bool styled, cui_surface_kind kind, cui_event down) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    cui_overlay_close(f.ui, &f.surface.overlay);
    cui_surface_init(&f.surface, 50, kind);
    assert(cui_dialog_layout_init_v1(&f.layout, &f.surface));
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    f.action_footer = true;
    f.composition.present = 1u << CUI_DIALOG_FOOTER;
    dialog_fixture_frame(&f);
    cui_rect bounds = cui_bounds(f.ui, 101);
    assert(bounds.w > 0 && bounds.h > 0);
    down.x = bounds.x + 2;
    down.y = bounds.y + 2;
    cui_event up = down;
    up.type = down.type == CUI_EVENT_KEY_DOWN ? CUI_EVENT_KEY_UP : CUI_EVENT_POINTER_UP;
    assert(cui_focused(f.ui) == 101);
    assert(cui_queue_event(f.ui, down));
    dialog_fixture_frame(&f);
    assert(cui_pressed(f.ui, 101) && f.actions == 0 && f.decisions == 0 && f.closes == 0);

    cui_overlay_close(f.ui, &f.surface.overlay);
    assert(cui_focused(f.ui) == 1);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    dialog_fixture_frame(&f);
    assert(cui_focused(f.ui) == 101 && !cui_pressed(f.ui, 101));
    assert(cui_queue_event(f.ui, up));
    dialog_fixture_frame(&f);
    assert(f.surface.overlay.open && f.actions == 0 && f.decisions == 0 && f.closes == 0 &&
           f.click_callbacks == 0);

    assert(cui_queue_event(f.ui, down));
    assert(cui_queue_event(f.ui, up));
    dialog_fixture_frame(&f);
    assert(!f.surface.overlay.open && f.actions == 1 && f.decisions == 1 && f.closes == 1);
    assert(f.closed_reason == CUI_SURFACE_ACCEPTED && f.focus_closed == 1);
    assert(f.click_callbacks == (styled ? 1u : 0u));
    dialog_fixture_destroy(&f);
}

static void direct_action_across_reopen(void) {
    dialog_fixture f;
    dialog_fixture_init(&f, true, NULL);
    f.action_footer = true;
    f.direct_footer = true;
    f.composition.present = 1u << CUI_DIALOG_FOOTER;
    dialog_fixture_frame(&f);
    dialog_fixture_pointer(&f, 101);
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                             .accessibility_target = 101,
                                             .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
    cui_overlay_close(f.ui, &f.surface.overlay);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    dialog_fixture_frame(&f);
    assert(f.actions == 0 && f.surface.overlay.open);
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(f.actions == 1 && f.surface.overlay.open);
    dialog_fixture_destroy(&f);
}

static void touch_scroll_across_reopen(void) {
    dialog_fixture f;
    dialog_fixture_init(&f, true, NULL);
    f.metric[CUI_DIALOG_BODY] = 800;
    f.composition.present = 1u << CUI_DIALOG_BODY;
    dialog_fixture_frame(&f);
    cui_rect body = f.layout.completed[5];
    assert(body.w > 30 && body.h > 64);
    cui_event down = {.type = CUI_EVENT_POINTER_DOWN,
                      .pointer_type = CUI_POINTER_TOUCH,
                      .pointer_id = 8,
                      .x = body.x + 24,
                      .y = body.y + 60};
    cui_event move = down;
    move.type = CUI_EVENT_POINTER_MOVE;
    move.y -= 48;
    cui_event up = move;
    up.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.ui, down));
    dialog_fixture_frame(&f);
    cui_overlay_close(f.ui, &f.surface.overlay);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    dialog_fixture_frame(&f);
    assert(cui_queue_event(f.ui, move));
    dialog_fixture_frame(&f);
    assert(cui_queue_event(f.ui, up));
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 0, "old contact after reopen");
    assert(cui_queue_event(f.ui, down));
    assert(cui_queue_event(f.ui, move));
    assert(cui_queue_event(f.ui, up));
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 48, "new contact after reopen");
    dialog_fixture_destroy(&f);
}

static void reveal_body(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    const float gap = *(const float *)user;
    cui_begin_box(ui, 110, (cui_box){.width = 100, .height = 24, .fixed_height = true});
    assert(!cui_interact(ui, 110, CUI_ROLE_BUTTON, cui_string("First setting"), false, false, 0)
                .activated);
    cui_end_box(ui);
    cui_begin_box(ui, 0, (cui_box){.height = gap, .fixed_height = true});
    cui_end_box(ui);
    cui_begin_box(ui, 111, (cui_box){.width = 100, .height = 24, .fixed_height = true});
    assert(!cui_interact(ui, 111, CUI_ROLE_BUTTON, cui_string("Final setting"), false, false, 0)
                .activated);
    cui_end_box(ui);
}

static void accessibility_reveal(bool styled, cui_surface_kind kind) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.surface.kind = kind;
    f.action_footer = f.direct_footer = true;
    f.composition.present =
        (1u << CUI_DIALOG_HEADER) | (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER);
    f.metric[CUI_DIALOG_HEADER] = 24;
    float gap = 520;
    f.composition.slots[CUI_DIALOG_BODY] = (cui_dialog_slot){reveal_body, &gap};
    dialog_fixture_frame(&f);
    cui_focus(f.ui, 101);
    dialog_fixture_frame(&f);
    const float header = cui_bounds(f.ui, 200 + CUI_DIALOG_HEADER).y;
    const float footer = cui_bounds(f.ui, 101).y;
    const float body_bottom = f.layout.completed[5].y + f.layout.completed[5].h;
    assert(cui_focused(f.ui) == 101 && cui_bounds(f.ui, 111).y > body_bottom);
    assert(!cui_accessibility_action_supported(f.ui, 101, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

    assert(cui_queue_accessibility_scroll_into_view_v1(f.ui, 111,
                                                       CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE));
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 0, "reveal stages after layout");
    dialog_fixture_frame(&f);
    cui_rect last = cui_bounds(f.ui, 111);
    assert(f.surface.body_scroll > 0 && last.y >= f.layout.completed[5].y);
    dialog_equal(last.y + last.h, body_bottom, "target at body bottom");
    dialog_equal(cui_bounds(f.ui, 200 + CUI_DIALOG_HEADER).y, header, "stationary header");
    dialog_equal(cui_bounds(f.ui, 101).y, footer, "stationary footer");
    assert(cui_focused(f.ui) == 101 && f.actions == 0 && f.decisions == 0);

    assert(cui_queue_accessibility_action(f.ui, 110, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    dialog_fixture_frame(&f);
    f.surface.body_scroll = 32;
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 32, "explicit owner offset wins");

    assert(cui_queue_accessibility_action(f.ui, 111, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    dialog_fixture_frame(&f);
    gap = 0;
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 0, "shortened body clamps staged reveal");
    dialog_fixture_frame(&f);
    assert(!cui_accessibility_action_supported(f.ui, 111, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));

    gap = 520;
    dialog_fixture_frame(&f);
    dialog_fixture_frame(&f);
    assert(cui_queue_accessibility_action(f.ui, 111, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    dialog_fixture_frame(&f);
    cui_overlay_close(f.ui, &f.surface.overlay);
    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    dialog_fixture_frame(&f);
    dialog_fixture_frame(&f);
    dialog_equal(f.surface.body_scroll, 0, "reopened body drops old reveal");
    dialog_fixture_destroy(&f);
}

static void observed_builtin(void) {
    dialog_fixture f;
    dialog_fixture_init(&f, true, NULL);
    f.observe_close = f.action_footer = f.builtin_footer = true;
    f.options.hide_close = false;
    f.composition.present = 1u << CUI_DIALOG_FOOTER;
    dialog_fixture_frame(&f);

    /* Two accepted clicks and an owner veto leave the result and observation empty. */
    f.veto = true;
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(f.actions == 1 && f.decisions == 1 && f.closes == 0 && f.surface.overlay.open);
    assert(!f.close_evidence.cause && cui_surface_take_result(&f.surface) == CUI_SURFACE_NONE);

    f.veto = false;
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_pointer(&f, 101);
    dialog_fixture_frame(&f);
    assert(f.actions == 2 && f.decisions == 2 && f.closes == 1 && !f.surface.overlay.open);
    assert(f.close_evidence.cause == CUI_DIALOG_CLOSE_CAUSE_CONFIRM && !f.close_evidence.has_event);
    assert(cui_surface_take_result(&f.surface) == CUI_SURFACE_ACCEPTED && f.focus_closed == 1);

    assert(cui_dialog_open_v1(f.ui, &f.layout, 1));
    dialog_fixture_frame(&f);
    assert(!f.close_evidence.cause && f.surface.overlay.open);
    cui_id close = cui_surface_part_id(50, 1);
    dialog_fixture_pointer(&f, close);
    dialog_fixture_frame(&f);
    assert(f.close_evidence.cause == CUI_DIALOG_CLOSE_CAUSE_ICON && f.close_evidence.has_event);
    assert(f.close_evidence.event_type == CUI_EVENT_POINTER_UP &&
           f.close_evidence.event_index == 1 && f.close_evidence.result == CUI_SURFACE_CLOSED);
    assert(f.closes == 2 && f.focus_closed == 1);
    assert(cui_surface_take_result(&f.surface) == CUI_SURFACE_CLOSED);
    assert(cui_surface_take_result(&f.surface) == CUI_SURFACE_NONE);
    dialog_fixture_destroy(&f);
}

int main(void) {
    actions_and_reopen(false);
    actions_and_reopen(true);
    deferred_request(false);
    deferred_request(true);
    observed_builtin();
    accessibility_reveal(false, CUI_SURFACE_DIALOG);
    accessibility_reveal(true, CUI_SURFACE_DIALOG);
    accessibility_reveal(true, CUI_SURFACE_ALERT);
    direct_action_across_reopen();
    touch_scroll_across_reopen();
    const cui_event presses[] = {
        {.type = CUI_EVENT_POINTER_DOWN},
        {.type = CUI_EVENT_POINTER_DOWN, .pointer_type = CUI_POINTER_TOUCH, .pointer_id = 8},
        {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_SPACE},
    };
    for (unsigned styled = 0; styled <= 1; ++styled)
        for (size_t i = 0; i < sizeof presses / sizeof presses[0]; ++i) {
            held_across_reopen(styled != 0, CUI_SURFACE_DIALOG, presses[i]);
            held_across_reopen(styled != 0, CUI_SURFACE_ALERT, presses[i]);
        }
    puts("Dialog owner actions/veto/focus/deferred close passed");
    return 0;
}
