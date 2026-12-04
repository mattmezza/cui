/* SPDX-License-Identifier: MIT */
#define main message_legacy_main
#include "test_message.c"
#undef main
#include "cui/cui_message_events.h"
#include "cui/cui_software.h"
#include <stdio.h>
typedef struct {
    size_t offsets, tails, order;
    cui_message_offset_change offset;
    cui_message_tail_change tail;
    rows *rendered;
} event_probe;
static void offset_observed(void *user, const cui_message_offset_change *event) {
    event_probe *p = user;
    if (p->rendered)
        assert(p->rendered->calls > 0);
    assert(p->order == 0);
    p->order = 1;
    ++p->offsets;
    p->offset = *event;
    assert(event->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(event->event.target == 22 && event->event.kind == CUI_COMPONENT_EVENT_CHANGE);
}
static void tail_observed(void *user, const cui_message_tail_change *event) {
    event_probe *p = user;
    assert(p->order <= 1);
    p->order = 2;
    ++p->tails;
    p->tail = *event;
    assert(event->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME && event->event.target == 22);
}
static void result_equal(cui_message_scroller_result a, cui_message_scroller_result b) {
#define EQ(field) assert(a.field == b.field)
    EQ(valid);
    EQ(changed);
    EQ(jumped);
    EQ(jump_disabled);
    EQ(jump_opacity);
    EQ(fade_opacity);
    EQ(next_wake_seconds);
    EQ(view.begin);
    EQ(view.end);
    EQ(view.scroll);
    EQ(view.total);
    EQ(view.before);
    EQ(view.following_tail);
    EQ(view.scrolled_up);
#undef EQ
}
static void paired(bool styled) {
    cui_context *a = cui_create((cui_config){.width = 600, .height = 400});
    cui_context *b = cui_create((cui_config){.width = 600, .height = 400});
    cui_message_scroller_state *sa =
        cui_message_scroller_create((cui_message_scroller_config){100, 40, 50});
    cui_message_scroller_state *sb =
        cui_message_scroller_create((cui_message_scroller_config){100, 40, 50});
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.height = 200;
    o.scrollbar = false;
    cui_theme theme = cui_theme_light();
    rows ra = {0}, rb = {0};
    ra.height = rb.height = 35;
    event_probe p = {.rendered = styled ? &rb : NULL};
    cui_message_scroller_handler handler = {offset_observed, tail_observed, &p};
    double prior_scroll = 0;
    for (unsigned step = 0; step < 12; step++) {
        o.now_seconds = step * .1;
        if (step == 1) {
            assert(cui_message_scroller_scroll(sa, 100.25));
            assert(cui_message_scroller_scroll(sb, 100.25));
        }
        if (step == 2) {
            assert(cui_message_scroller_prepend(sa, 2));
            assert(cui_message_scroller_prepend(sb, 2));
        }
        if (step == 3) {
            o.width -= 40;
        }
        if (step == 4) {
            o.row_gap += 7;
            o.padding_top += 3;
        }
        if (step == 5) {
            cui_focus(a, 22);
            cui_focus(b, 22);
            assert(cui_queue_event(a, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
            assert(cui_queue_event(b, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
        }
        if (step == 6) {
            assert(cui_queue_event(
                a,
                (cui_event){
                    .type = CUI_EVENT_SCROLL, .x = 5, .y = 5, .dy = .5f, .scroll_precise = true}));
            assert(cui_queue_event(
                b,
                (cui_event){
                    .type = CUI_EVENT_SCROLL, .x = 5, .y = 5, .dy = .5f, .scroll_precise = true}));
        }
        if (step == 7) {
            assert(cui_message_scroller_reset(sa, 2));
            assert(cui_message_scroller_reset(sb, 2));
            assert(cui_message_scroller_to_item(sa, 0));
            assert(cui_message_scroller_to_item(sb, 0));
            cui_focus(a, 22);
            cui_focus(b, 22);
            assert(cui_queue_event(a, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
            assert(cui_queue_event(b, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
        }
        if (step == 8) {
            assert(cui_message_scroller_append(sa, 10));
            assert(cui_message_scroller_append(sb, 10));
        }
        if (step == 9) {
            o.height = 180;
        }
        p.order = 0;
        ra.calls = rb.calls = 0;
        size_t offsets = p.offsets, tails = p.tails;
        assert(cui_begin_frame(a, 600, 400, .016f));
        assert(cui_begin_frame(b, 600, 400, .016f));
        cui_message_scroller_result old = styled
                                              ? cui_message_scroller(a, 22, &theme, sa, row, &ra, o)
                                              : cui_base_message_scroller(a, 22, sa, o);
        cui_message_scroller_handler h = step == 9 ? (cui_message_scroller_handler){0} : handler;
        cui_message_scroller_event_result r =
            styled ? cui_message_scroller_events(b, 22, &theme, sb, row, &rb, o, h)
                   : cui_base_message_scroller_events(b, 22, sb, o, h);
        result_equal(old, r.control_result);
        assert(r.valid && !r.count_overflow);
        assert(ra.calls == rb.calls && r.offset_change_count == p.offsets - offsets &&
               r.tail_change_count == p.tails - tails);
        assert(r.offset_change_count <= 1 && r.tail_change_count <= 1);
        if (step == 3 && styled)
            assert(r.offset_changed && p.offset.previous == prior_scroll);
        if (step == 5)
            assert(r.offset_changed && r.tail_changed && p.order == 2);
        if (step == 7) {
            assert(!r.offset_changed && r.tail_changed && r.tail_change_count == 1);
            assert(!p.tail.previous && p.tail.value);
        }
        if (step == 9)
            assert(!r.offset_change_count && !r.tail_change_count);
        if (!styled && (step == 10 || step == 11))
            assert(!r.offset_changed && !r.tail_changed);
        prior_scroll = r.control_result.view.scroll;
        size_t ac, bc;
        (void)cui_frame_events(a, &ac);
        (void)cui_frame_events(b, &bc);
        assert(ac == bc);
        for (size_t i = 0; i < ac; i++)
            assert(cui_event_consumed(a, i) == cui_event_consumed(b, i));
        if (!styled) {
            cui_begin_box(a, 22, (cui_box){.width = o.width, .height = o.height});
            cui_end_box(a);
            cui_begin_box(b, 22, (cui_box){.width = o.width, .height = o.height});
            cui_end_box(b);
        }
        cui_end_frame(a);
        cui_end_frame(b);
        assert(cui_last_error(a) == CUI_OK && cui_last_error(b) == CUI_OK);
    }
    size_t count = p.offsets + p.tails;
    assert(!cui_base_message_scroller_events(b, 22, sb, o, handler).valid);
    assert(cui_begin_frame(b, 600, 400, .016f));
    assert(!cui_base_message_scroller_events(b, 0, sb, o, handler).valid);
    cui_message_scroller_options invalid = o;
    invalid.height = NAN;
    assert(!cui_base_message_scroller_events(b, 22, sb, invalid, handler).valid);
    cui_end_frame(b);
    assert(p.offsets + p.tails == count); /* omitted work retains no handler */
    cui_message_offset_change retained = p.offset;
    cui_destroy(a);
    cui_destroy(b);
    cui_message_scroller_destroy(sa);
    cui_message_scroller_destroy(sb);
    assert(retained.event.target == 22 && retained.event.frame_sequence > 0);
}
static void precision_and_passive(void) {
    for (unsigned styled = 0; styled < 2; styled++)
        for (unsigned passive = 0; passive < 3; passive++) {
            cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
            cui_message_scroller_state *s =
                cui_message_scroller_create((cui_message_scroller_config){100, 100, 1000000});
            cui_message_scroller_view view;
            assert(cui_message_scroller_layout(s, (cui_message_scroller_metrics){200, 8, 8, 32},
                                               &view));
            assert(cui_message_scroller_scroll(s, 16777216.25));
            cui_message_scroller_options o = cui_message_scroller_options_default();
            o.height = 200;
            o.scrollbar = false;
            /* Change top padding inside observed layout: anchor restoration is double. */
            o.padding_top = 8.5f;
            event_probe p = {0};
            rows r = {.height = 100};
            cui_theme t = cui_theme_light();
            assert(cui_begin_frame(ui, 600, 400, .016f));
            cui_begin_box(ui, 1,
                          (cui_box){.width = 550,
                                    .height = 350,
                                    .inert = passive == 1,
                                    .layout_only = passive == 2});
            cui_message_scroller_event_result result =
                styled ? cui_message_scroller_events(
                             ui, 22, &t, s, row, &r, o,
                             (cui_message_scroller_handler){offset_observed, tail_observed, &p})
                       : cui_base_message_scroller_events(
                             ui, 22, s, o,
                             (cui_message_scroller_handler){offset_observed, tail_observed, &p});
            assert(result.valid && result.offset_changed && !result.tail_changed);
            assert(result.control_result.view.scroll == 16777216.75);
            assert(p.offsets == (passive == 0 ? 1U : 0U));
            if (!passive)
                assert(p.offset.previous == 16777216.25 && p.offset.value == 16777216.75);
            cui_end_box(ui);
            cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            cui_destroy(ui);
            cui_message_scroller_destroy(s);
        }
}
static void animation_only(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_message_scroller_state *state =
        cui_message_scroller_create((cui_message_scroller_config){50, 40, 50});
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.height = 200;
    o.scrollbar = false;
    event_probe p = {0};
    cui_message_scroller_handler h = {offset_observed, tail_observed, &p};
    bool animation = false;
    for (unsigned step = 0; step < 5; step++) {
        if (step == 1)
            assert(cui_message_scroller_scroll(state, 0));
        o.now_seconds = step * .05;
        p.order = 0;
        assert(cui_begin_frame(ui, 600, 400, .016f));
        cui_message_scroller_event_result result =
            cui_base_message_scroller_events(ui, 22, state, o, h);
        if (step >= 2) {
            assert(!result.offset_changed && !result.tail_changed && !result.offset_change_count &&
                   !result.tail_change_count);
            animation |=
                result.control_result.changed && result.control_result.next_wake_seconds > 0;
        }
        cui_end_frame(ui);
    }
    assert(animation);
    cui_destroy(ui);
    cui_message_scroller_destroy(state);
}
static void styled_jump_frame(cui_context *ui, cui_message_scroller_state *state,
                              cui_message_scroller_options options,
                              const cui_message_scroller_jump_style *style,
                              const cui_frame_v2_options *frame_options, rows *rendered,
                              event_probe *probe, cui_message_scroller_event_result *result,
                              cui_draw_list_v2 *draw) {
    const cui_theme theme = cui_theme_light();
    probe->order = 0;
    rendered->calls = 0;
    assert(cui_begin_frame_v2(ui, 600, 400, .016f, frame_options));
    *result = cui_message_scroller_events_with_jump_style(
        ui, 22, &theme, state, row, rendered, options, style,
        (cui_message_scroller_handler){offset_observed, tail_observed, probe});
    assert(result->valid && cui_end_frame_v2(ui, draw));
}

static void styled_jump_draw(const cui_draw_list_v2 *draw, unsigned red, float opacity) {
    unsigned fills = 0, labels = 0, icons = 0;
    for (size_t i = 0; i < draw->count; ++i) {
        const cui_draw_command_v2 *cmd = &draw->commands[i];
        if (cmd->kind == CUI_DRAW_V2_BACKGROUND) {
            const cui_background_draw_v2 *fill = &cmd->payload.background;
            cui_color color;
            assert(fill->bounds.w == 136 && fill->bounds.h == 34 && fill->opacity == opacity);
            assert(cui_background_sample_srgba8(&fill->brush, fill->bounds, fill->bounds.x,
                                                fill->bounds.y, &color));
            if (color.r != red)
                fprintf(stderr, "jump fill red %u, expected %u\n", color.r, red);
            assert(color.r == red);
            ++fills;
        } else if (cmd->kind == CUI_DRAW_IMAGE) {
            ++icons;
        } else if (cmd->kind == CUI_DRAW_TEXT && cmd->payload.legacy.text.length == 6 &&
                   !memcmp(cmd->payload.legacy.text.data, "Latest", 6)) {
            ++labels;
        }
    }
    if (fills != 1 || labels != 1 || icons != 1)
        fprintf(stderr, "jump fill color %u opacity %.3f: %u fills, %u labels, %u icons\n", red,
                opacity, fills, labels, icons);
    assert(fills == 1 && labels == 1 && icons == 1);
}

static void styled_jump_focus(void *user, const cui_button_style_info *info,
                              const cui_button_surface_paint *current,
                              cui_button_surface_patch *out) {
    (void)user;
    (void)current;
    assert(info->phase == CUI_BUTTON_STYLE_FOCUS && info->focus_visible);
    out->fields = CUI_BUTTON_SURFACE_SHADOWS;
    out->value.shadow_count = 1;
    assert(cui_box_shadow_from_css(0, 2, 5, 0, (cui_color){0, 0, 0, 112}, CUI_BOX_SHADOW_DROP,
                                   &out->value.shadows[0]));
}

static void styled_jump(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_software *software = cui_software_create(600, 400, NULL);
    cui_message_scroller_state *state =
        cui_message_scroller_create((cui_message_scroller_config){60, 40, 50});
    assert(ui && software && state);
    cui_software_v2_info support = {.size = sizeof support};
    assert(cui_software_query_v2(software, &support) == CUI_OK);
    const cui_frame_v2_options frame = {.size = sizeof frame,
                                        .support = support.draw,
                                        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    const cui_id jump = cui_message_scroller_jump_id(22);
    cui_background normal, hover, pressed, disabled, focused;
    assert(cui_background_make_solid(cui_background_color_from_srgba8((cui_color){21, 0, 0, 255}),
                                     &normal));
    assert(cui_background_make_solid(cui_background_color_from_srgba8((cui_color){32, 0, 0, 255}),
                                     &hover));
    assert(cui_background_make_solid(cui_background_color_from_srgba8((cui_color){43, 0, 0, 255}),
                                     &pressed));
    assert(cui_background_make_solid(cui_background_color_from_srgba8((cui_color){54, 0, 0, 255}),
                                     &disabled));
    assert(cui_background_make_solid(cui_background_color_from_srgba8((cui_color){65, 0, 0, 255}),
                                     &focused));
    const cui_message_scroller_jump_style style = {
        .surface = {.focus_mode = CUI_BUTTON_FOCUS_OUTER_RING,
                    .styles = {.focused = styled_jump_focus},
                    .backgrounds = {.normal = &normal,
                                    .hovered = &hover,
                                    .pressed = &pressed,
                                    .disabled = &disabled,
                                    .focused = &focused}},
        .icon = cui_string("arrow-down"),
        .font_size = 15,
        .custom_cursor = true,
        .cursor = CUI_CURSOR_CROSSHAIR,
    };
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.height = 200;
    o.scrollbar = false;
    o.jump_width = 136;
    o.jump_height = 34;
    o.jump_content.text = cui_string("Latest");
    o.jump_label = cui_string("Return to latest message");
    rows rendered = {.height = 50};
    event_probe probe = {.rendered = &rendered};
    cui_message_scroller_event_result result;
    cui_draw_list_v2 draw;
    assert(cui_message_scroller_layout(state, (cui_message_scroller_metrics){200, 8, 8, 32},
                                       &result.control_result.view));
    assert(cui_message_scroller_scroll(state, 0));
    /* The first submission records the viewport used by the jump portal. */
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    styled_jump_draw(&draw, 21, 1);
    size_t count, matched = 0;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == jump) {
            ++matched;
            assert(semantics[i].role == CUI_ROLE_BUTTON && !semantics[i].disabled &&
                   semantics[i].name.length == o.jump_label.length &&
                   memcmp(semantics[i].name.data, o.jump_label.data, o.jump_label.length) == 0);
        }
    assert(matched == 1);
    cui_rect box = cui_bounds(ui, jump);
    const float x = box.x + box.w / 2, y = box.y + box.h / 2;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    styled_jump_draw(&draw, 32, 1);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_CROSSHAIR);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    styled_jump_draw(&draw, 43, 1);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    assert(result.control_result.jumped && result.control_result.view.following_tail);
    assert(result.offset_change_count == 1 && result.tail_change_count == 1 && probe.order == 2);
    styled_jump_draw(&draw, 54, 1);

    o.now_seconds = .1;
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    assert(!result.control_result.jumped && !probe.order && result.control_result.jump_disabled);
    float opacity = result.control_result.jump_opacity;
    assert(opacity > 0 && opacity < 1 && result.control_result.next_wake_seconds > .1);
    styled_jump_draw(&draw, 54, opacity);
    o.now_seconds = .25;
    styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
    assert(!cui_bounds(ui, jump).w && !result.control_result.next_wake_seconds && !probe.order);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 1, .y = 1}));
    o.reduced_motion = true;
    for (unsigned activation = 0; activation < 2; ++activation) {
        cui_focus(ui, 22);
        assert(cui_message_scroller_scroll(state, 0));
        styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
        styled_jump_draw(&draw, 21, 1);
        if (activation) {
            assert(cui_queue_accessibility_action(ui, jump, CUI_ACCESSIBILITY_ACTIVATE));
        } else {
            cui_focus(ui, jump);
            styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
            styled_jump_draw(&draw, 65, 1);
            unsigned shadows = 0;
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].kind == CUI_DRAW_DROP_SHADOW)
                    ++shadows;
            assert(shadows == 1);
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_ENTER}));
        }
        styled_jump_frame(ui, state, o, &style, &frame, &rendered, &probe, &result, &draw);
        assert(result.control_result.jumped && !result.control_result.jump_opacity &&
               result.offset_change_count == 1 && result.tail_change_count == 1 &&
               probe.order == 2);
    }
    cui_message_scroller_destroy(state);
    cui_software_destroy(software);
    cui_destroy(ui);
}

static void consumed_scroll(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_message_scroller_state *state =
        cui_message_scroller_create((cui_message_scroller_config){20, 20, 50});
    assert(ui && state);
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.jump_button = o.scrollbar = false;
    event_probe probe = {0};
    cui_message_scroller_handler handler = {offset_observed, tail_observed, &probe};
    assert(cui_begin_frame(ui, 600, 400, .016f));
    const cui_message_scroller_result initial = cui_base_message_scroller(ui, 22, state, o);
    cui_begin_box(ui, 22, (cui_box){.width = o.width, .height = o.height});
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(initial.view.following_tail && initial.view.scroll > 20);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 20, .y = 20, .dy = 1}));
    assert(cui_begin_frame(ui, 600, 400, .016f));
    assert(cui_event_target(ui, 0) == 22);
    cui_consume_event(ui, 0);
    const cui_message_scroller_event_result result =
        cui_base_message_scroller_events(ui, 22, state, o, handler);
    cui_begin_box(ui, 22, (cui_box){.width = o.width, .height = o.height});
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(result.valid && !result.offset_changed && !result.tail_changed);
    assert(result.control_result.view.scroll == initial.view.scroll &&
           result.control_result.view.following_tail);
    assert(!probe.offsets && !probe.tails);
    cui_message_scroller_destroy(state);
    cui_destroy(ui);
}

int main(void) {
    animation_only();
    styled_jump();
    assert(message_legacy_main() == 0);
    paired(false);
    paired(true);
    precision_and_passive();
    consumed_scroll();
    puts("message events ok");
    return 0;
}
