/* SPDX-License-Identifier: MIT */
#include "cui/cui_software.h"
#if defined(CUI_TIME_FIELD_DISTRIBUTION)
#define CUI_TIME_FIELD_V1_IMPLEMENTATION
#if defined(CUI_TIME_FIELD_UMBRELLA)
#include "cui_all.h"
#else
#include "cui_time_field_v1.h"
#endif
#else
#include "cui/cui_time_field_v1.h"
#endif
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_context *ui;
    cui_theme theme;
    cui_time time;
    cui_time_field_options_v1 options;
    cui_time_field_state_v1 state;
    cui_draw_list draw;
    cui_text_defaults_v2 typography;
    cui_design_size design;
    size_t calls, measurements;
    bool styled, inert, layout, omit, handler, modal, following_button_activated;
    cui_time_change copy;
    cui_id raw_targets[16];
    size_t raw_count;
    uint32_t consume_mask;
    cui_id composing;
    cui_rect hour_bounds;
    size_t preedit_length;
    char preedit[CUI_TIME_TEXT_MAX_BYTES_V1];
} fixture;
static bool same(cui_time a, cui_time b) {
    return a.hour == b.hour && a.minute == b.minute && a.second == b.second;
}
static cui_size measure(void *user, cui_str text, float font) {
    fixture *f = user;
    f->measurements++;
    float width = 0;
    for (size_t i = 0; i < text.length; i++)
        if (((unsigned char)text.data[i] & 0xc0) != 0x80)
            width += font * (text.data[i] == '1' ? .4f : .6f);
    return (cui_size){width, font};
}
static cui_size measure_styled(void *user, cui_str text, float font, cui_text_style style) {
    cui_size size = measure(user, text, font);
    if (style.family == 7)
        size.width *= 1.5f;
    return size;
}
static void observe(void *user, const cui_time_change *event) {
    fixture *f = user;
    assert(same(event->value, f->time));
    assert(!same(event->previous, event->value));
    assert(event->event.target == 20 && event->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(event->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME && event->event.frame_sequence);
    size_t n;
    const cui_semantic *semantics = cui_semantics(f->ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (semantics[i].id == cui_time_segment_id(20, 1)) {
            found = true;
            assert(semantics[i].value == f->time.minute);
        }
    assert(found);
    if (f->styled)
        assert(f->measurements);
    f->calls++;
    f->copy = *event;
}
static void init(fixture *f, bool styled) {
    memset(f, 0, sizeof(*f));
    f->styled = styled;
    f->handler = true;
    f->theme = cui_theme_light();
    f->time = (cui_time){9, 30, 0};
    assert(cui_time_field_options_init_v1(&f->options) == 0);
    assert(cui_time_field_state_init_v1(&f->state, f->time, &f->options) == 0);
    f->ui = cui_create((cui_config){
        .width = 1200, .height = 400, .measure_styled = measure_styled, .measure_user = f});
    assert(f->ui);
}
static bool neighbor(cui_context *ui, cui_id id) {
    cui_interaction interaction =
        cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string("Neighbor"), false, false, 0);
    cui_begin_box(ui, id, (cui_box){.width = 50, .height = 30});
    cui_end_box(ui);
    return interaction.activated;
}
static cui_time_field_result_v1 frame(fixture *f) {
    assert(cui_begin_frame(f->ui, 1200, 400, .016f));
    size_t event_count;
    (void)cui_frame_events(f->ui, &event_count);
    assert(event_count <= 16);
    f->raw_count = event_count;
    for (size_t i = 0; i < event_count; ++i) {
        f->raw_targets[i] = cui_event_target(f->ui, i);
        if (f->consume_mask & (UINT32_C(1) << i))
            assert(cui_consume_event(f->ui, i));
    }
    cui_begin_box(f->ui, 1000, (cui_box){.inert = f->inert, .layout_only = f->layout});
    if (f->typography.fields)
        assert(cui_set_text_defaults_v2(f->ui, f->typography));
    neighbor(f->ui, 10);
    if (f->modal) {
        assert(cui_begin_focus_scope(f->ui, 900, true));
        neighbor(f->ui, 900);
        cui_end_focus_scope(f->ui);
    }
    cui_time_field_result_v1 r = {0};
    f->composing = 0;
    f->preedit_length = 0;
    if (!f->omit) {
        cui_time_handler h = {.on_change = f->handler ? observe : NULL, .user = f};
        if (f->design)
            r = cui_time_field_with_size_v1(f->ui, 20, &f->theme, cui_string("Time"), &f->state,
                                            &f->time, &f->options, f->design, h);
        else if (f->styled)
            r = cui_time_field_v1(f->ui, 20, &f->theme, cui_string("Time"), &f->state, &f->time,
                                  &f->options, h);
        else
            r = cui_base_time_field_v1(f->ui, 20, cui_string("Time"), &f->state, &f->time,
                                       &f->options, h);
        assert(r.status == CUI_TIME_TEXT_OK);
        if (f->options.flags & CUI_TIME_FIELD_IME_V1) {
            cui_str preedit = cui_time_field_preedit_v1(f->ui, 20, &f->composing);
            f->preedit_length = preedit.length;
            if (preedit.length)
                memcpy(f->preedit, preedit.data, preedit.length);
            if (f->styled)
                assert(cui_track_bounds(f->ui, cui_time_segment_id(20, 0), &f->hour_bounds));
        }
        if (!f->styled) {
            cui_begin_box(f->ui, 20, (cui_box){.row = true});
            for (unsigned i = 0; i < 4; i++)
                if (i < 2 || (i == 2 && f->options.text.precision) ||
                    (i == 3 && f->options.text.cycle)) {
                    cui_begin_box(f->ui, cui_time_segment_id(20, i),
                                  (cui_box){.width = 60, .height = 30});
                    cui_end_box(f->ui);
                }
            cui_end_box(f->ui);
        }
    }
    /* The Core target accessor deliberately returns0 under current inert
     * ancestry. Outside that policy, routing evidence remains unchanged. */
    if (!f->inert && !f->layout)
        for (size_t i = 0; i < event_count; ++i)
            assert(f->raw_targets[i] == cui_event_target(f->ui, i));
    f->following_button_activated = neighbor(f->ui, 30);
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return r;
}
static void focus(fixture *f, unsigned segment) {
    cui_focus(f->ui, cui_time_segment_id(20, segment));
}
static void key(fixture *f, cui_key k, unsigned modifiers) {
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = k, .modifiers = modifiers}));
}
static void text(fixture *f, cui_str value) {
    assert(cui_queue_event(
        f->ui,
        (cui_event){.type = CUI_EVENT_TEXT, .text_data = value.data, .text_length = value.length}));
}
static void composition(fixture *f, cui_event_type type, cui_id target, cui_str value) {
    assert(cui_queue_event(f->ui, (cui_event){.type = type,
                                              .composition_target = target,
                                              .text_data = value.data,
                                              .text_length = value.length}));
}
static void warm(fixture *f) {
    frame(f);
    frame(f);
}
static void editing(bool styled) {
    fixture f;
    init(&f, styled);
    warm(&f);
    focus(&f, 1);
    f.measurements = 0;
    f.theme.font_size = 17; /* New font key proves Styled measurements precede callback. */
    text(&f, cui_string("7"));
    cui_time_field_result_v1 r = frame(&f);
    assert(r.changed && r.change_count == 1 && f.time.minute == 7 &&
           f.state.segment == 1); /* last visible stops */
    text(&f, cui_string("2"));
    frame(&f);
    assert(f.time.minute == 2 && f.state.digit_count == 1);
    text(&f, cui_string("9"));
    frame(&f);
    assert(f.time.minute == 29 && f.state.digit_count == 0);
    focus(&f, 0);
    text(&f, cui_string("2"));
    frame(&f);
    text(&f, cui_string("9"));
    frame(&f);
    assert(f.time.hour == 9 && f.state.segment == 1); /* invalid29 restarts9, completes */
    f.handler = false;
    focus(&f, 1);
    key(&f, CUI_KEY_UP, 0);
    r = frame(&f);
    assert(r.changed && r.change_count == 0);
    f.handler = true;
    size_t calls = f.calls;
    key(&f, CUI_KEY_UP, 0);
    key(&f, CUI_KEY_DOWN, 0);
    r = frame(&f);
    assert(!r.changed && !r.change_count && f.calls == calls);
    f.options.text.cycle = 1;
    f.time = (cui_time){23, 30, 0};
    frame(&f);
    focus(&f, 0);
    key(&f, CUI_KEY_UP, 0);
    frame(&f);
    assert(f.time.hour == 12);
    key(&f, CUI_KEY_DELETE, 0);
    frame(&f);
    assert(f.time.hour == 12);
    focus(&f, 3);
    text(&f, cui_string("a"));
    frame(&f);
    assert(f.time.hour == 0);
    f.options.flags = CUI_TIME_FIELD_READONLY_V1;
    key(&f, CUI_KEY_UP, 0);
    r = frame(&f);
    assert(!r.changed && f.time.hour == 0);
    f.options.flags = 0;
    frame(&f);
    frame(&f);
    focus(&f, 1);
    text(&f, cui_string("1"));
    frame(&f);
    assert(f.state.digit_count == 1);
    f.time = (cui_time){10, 42, 0};
    frame(&f);
    assert(f.state.digit_count == 0);
    f.omit = true;
    frame(&f);
    f.omit = false;
    text(&f, cui_string("5"));
    r = frame(&f);
    assert(!r.changed && f.time.minute == 42);
    cui_time_change saved = f.copy;
    cui_destroy(f.ui);
    assert(saved.event.target == 20);
}
static void original_order(bool styled) {
    fixture split, joined;
    init(&split, styled);
    init(&joined, styled);
    warm(&split);
    warm(&joined);
    focus(&split, 0);
    focus(&joined, 0);
    const char *digits[] = {"1", "2", "3", "4"};
    for (size_t i = 0; i < 4; ++i)
        text(&split, cui_string(digits[i]));
    text(&joined, cui_string("1234"));
    cui_time_field_result_v1 a = frame(&split), b = frame(&joined);
    assert(split.raw_count == 4 && joined.raw_count == 1);
    for (size_t i = 0; i < 4; ++i)
        assert(split.raw_targets[i] == cui_time_segment_id(20, 0));
    assert(joined.raw_targets[0] == cui_time_segment_id(20, 0));
    assert(same(split.time, (cui_time){12, 34, 0}) && same(split.time, joined.time));
    assert(a.changed && b.changed && a.change_count == 1 && b.change_count == 1);
    assert(!a.rejected_count && !b.rejected_count);
    assert(split.state.segment == 1 && joined.state.segment == 1);
    assert(cui_focused(split.ui) == cui_time_segment_id(20, 1));
    /* Foreign TEXT between genuine focus actions must not reset the draft. */
    focus(&split, 0);
    size_t calls = split.calls;
    text(&split, cui_string("1"));
    assert(cui_queue_accessibility_action(split.ui, 10, CUI_ACCESSIBILITY_FOCUS));
    text(&split, cui_string("9"));
    assert(cui_queue_accessibility_action(split.ui, cui_time_segment_id(20, 0),
                                          CUI_ACCESSIBILITY_FOCUS));
    text(&split, cui_string("2"));
    a = frame(&split);
    assert(split.raw_count == 5 && split.raw_targets[2] == 10);
    assert(split.raw_targets[0] == cui_time_segment_id(20, 0) &&
           split.raw_targets[4] == split.raw_targets[0]);
    assert(same(split.time, (cui_time){12, 34, 0}) && !a.changed && !a.change_count &&
           split.calls == calls);
    /* Consumed TEXT at another visible segment also leaves last target intact. */
    focus(&split, 0);
    text(&split, cui_string("1"));
    assert(cui_queue_accessibility_action(split.ui, cui_time_segment_id(20, 1),
                                          CUI_ACCESSIBILITY_FOCUS));
    text(&split, cui_string("9"));
    assert(cui_queue_accessibility_action(split.ui, cui_time_segment_id(20, 0),
                                          CUI_ACCESSIBILITY_FOCUS));
    text(&split, cui_string("2"));
    split.consume_mask = UINT32_C(1) << 2;
    a = frame(&split);
    split.consume_mask = 0;
    assert(split.raw_targets[2] == cui_time_segment_id(20, 1));
    assert(same(split.time, (cui_time){12, 34, 0}) && !a.changed && !a.change_count &&
           split.calls == calls);
    focus(&split, 0);
    text(&split, cui_string("1"));
    key(&split, CUI_KEY_TAB, 0);
    text(&split, cui_string("2"));
    frame(&split);
    assert(split.raw_count == 3 && split.raw_targets[0] == cui_time_segment_id(20, 0));
    assert(split.raw_targets[1] == cui_time_segment_id(20, 0));
    assert(split.raw_targets[2] == cui_time_segment_id(20, 1));
    assert(same(split.time, (cui_time){1, 2, 0}) && split.state.segment == 1);
    focus(&joined, 0);
    cui_rect minute = cui_bounds(joined.ui, cui_time_segment_id(20, 1));
    text(&joined, cui_string("1"));
    assert(cui_queue_event(joined.ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                  .x = minute.x + minute.w * .5f,
                                                  .y = minute.y + minute.h * .5f}));
    text(&joined, cui_string("2"));
    frame(&joined);
    assert(joined.raw_count == 3 && joined.raw_targets[0] == cui_time_segment_id(20, 0));
    assert(joined.raw_targets[1] == cui_time_segment_id(20, 1));
    assert(joined.raw_targets[2] == cui_time_segment_id(20, 1));
    assert(same(joined.time, (cui_time){1, 2, 0}) && joined.state.segment == 1);
    cui_destroy(split.ui);
    cui_destroy(joined.ui);
}
static void focus_transition(bool styled, bool accessibility) {
    fixture f;
    init(&f, styled);
    warm(&f);
    focus(&f, 1);
    text(&f, cui_string("1"));
    frame(&f);
    assert(f.time.minute == 1 && f.state.digit_count == 1 && f.state.segment == 1);
    if (accessibility)
        assert(cui_queue_accessibility_action(f.ui, cui_time_segment_id(20, 0),
                                              CUI_ACCESSIBILITY_FOCUS));
    else
        focus(&f, 0);
    text(&f, cui_string("2"));
    frame(&f);
    assert(same(f.time, (cui_time){2, 1, 0}) && f.state.digit_count == 1 && f.state.segment == 0);
    assert(f.raw_targets[f.raw_count - 1] == cui_time_segment_id(20, 0));
    cui_destroy(f.ui);

    init(&f, styled);
    cui_time_locale_v1 locale;
    cui_time_locale_init_v1(&locale);
    locale.digits[1] = (cui_str){"١", 2};
    f.options.text.locale = &locale;
    f.options.edit_generation++;
    cui_time_field_state_init_v1(&f.state, f.time, &f.options);
    warm(&f);
    focus(&f, 1);
    text(&f, (cui_str){"\xd9", 1});
    frame(&f);
    assert(f.state.pending_length == 1 && f.state.segment == 1);
    if (accessibility)
        assert(cui_queue_accessibility_action(f.ui, cui_time_segment_id(20, 0),
                                              CUI_ACCESSIBILITY_FOCUS));
    else
        focus(&f, 0);
    text(&f, (cui_str){"\xa1", 1});
    cui_time_field_result_v1 r = frame(&f);
    assert(!r.changed && r.rejected_count == 1 && r.validation == CUI_TIME_TEXT_INVALID_SYNTAX);
    assert(same(f.time, (cui_time){9, 30, 0}) && f.state.pending_length == 0);
    text(&f, cui_string("2"));
    frame(&f);
    assert(f.time.hour == 2);
    cui_destroy(f.ui);

    /* A transient host focus excursion that ends on the original segment does
     * not constitute a different active editor at the next reduction. */
    init(&f, styled);
    warm(&f);
    focus(&f, 1);
    text(&f, cui_string("1"));
    frame(&f);
    cui_focus(f.ui, 10);
    focus(&f, 1);
    text(&f, cui_string("2"));
    frame(&f);
    assert(f.time.minute == 12 && f.state.digit_count == 0);
    cui_destroy(f.ui);
}
static void tab_exit_draft(bool styled, bool prefix) {
    fixture f;
    init(&f, styled);
    cui_time_locale_v1 locale;
    if (prefix) {
        cui_time_locale_init_v1(&locale);
        locale.digits[1] = (cui_str){"١", 2};
        f.options.text.locale = &locale;
        f.options.edit_generation++;
        cui_time_field_state_init_v1(&f.state, f.time, &f.options);
    }
    warm(&f);
    focus(&f, 1);
    text(&f, prefix ? (cui_str){"\xd9", 1} : cui_string("1"));
    key(&f, CUI_KEY_TAB, 0);
    frame(&f);
    assert(f.raw_count == 2 && f.raw_targets[0] == cui_time_segment_id(20, 1));
    assert(f.raw_targets[1] == cui_time_segment_id(20, 1));
    assert(cui_focused(f.ui) == 30 && f.state.digit_count == 0 && f.state.pending_length == 0);
    cui_destroy(f.ui);
}
static void tab_routing_checkpoint(bool styled) {
    fixture f;
    init(&f, styled);
    warm(&f);
    cui_id hour = cui_time_segment_id(20, CUI_TIME_FIELD_HOUR_V1);
    cui_id minute = cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1);

    /* V1 traversal consults the focus that existed when the batch was routed.
     * The hour's auto-advance is only applied during widget submission. */
    focus(&f, 0);
    text(&f, cui_string("3"));
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_ENTER, 0);
    cui_time_field_result_v1 result = frame(&f);
    assert(f.raw_count == 3 && f.raw_targets[0] == hour && f.raw_targets[1] == hour);
    assert(f.raw_targets[2] == minute && cui_focused(f.ui) == minute);
    assert(!f.following_button_activated && result.changed && result.change_count == 1 &&
           same(f.time, (cui_time){3, 30, 0}));

    /* In the same trace, completing the edit before routing Tab lets Enter
     * reach the following real button. This is the source-order oracle. */
    f.time = (cui_time){9, 30, 0};
    focus(&f, 0);
    text(&f, cui_string("3"));
    result = frame(&f);
    assert(result.changed && result.change_count == 1 && cui_focused(f.ui) == minute);
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_ENTER, 0);
    result = frame(&f);
    assert(f.raw_targets[0] == minute && f.raw_targets[1] == 30);
    assert(f.following_button_activated && cui_focused(f.ui) == 30 && !result.changed &&
           !result.change_count);

    /* Existing composition may cancel the edit after the route was formed.
     * A projection that assumes all queued edits apply would skip the field. */
    f.time = (cui_time){9, 30, 0};
    focus(&f, 0);
    f.consume_mask = 1;
    text(&f, cui_string("3"));
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_ENTER, 0);
    result = frame(&f);
    assert(f.raw_targets[1] == hour && f.raw_targets[2] == minute);
    assert(cui_focused(f.ui) == minute && !f.following_button_activated);
    assert(!result.changed && !result.change_count && same(f.time, (cui_time){9, 30, 0}));

    /* A domain rejection differs from consumption before the reducer. V1
     * declines the value but still advances from a completed numeric segment. */
    f.consume_mask = 0;
    f.options.text.flags = CUI_TIME_TEXT_HAS_MINIMUM_V1;
    f.options.text.minimum = (cui_time){9, 0, 0};
    ++f.options.edit_generation;
    focus(&f, 0);
    text(&f, cui_string("3"));
    result = frame(&f);
    assert(result.rejected_count == 1 && result.validation == CUI_TIME_TEXT_OUT_OF_RANGE);
    assert(!result.changed && !result.change_count && same(f.time, (cui_time){9, 30, 0}));
    assert(cui_focused(f.ui) == minute && f.state.segment == CUI_TIME_FIELD_MINUTE_V1);
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_ENTER, 0);
    frame(&f);
    assert(f.following_button_activated && f.raw_targets[1] == 30);
    cui_destroy(f.ui);
}
static void tabs(bool styled) {
    fixture f;
    init(&f, styled);
    f.options.text.precision = 1;
    f.options.text.cycle = 1;
    cui_time_field_state_init_v1(&f.state, f.time, &f.options);
    warm(&f);
    cui_focus(f.ui, 10);
    const unsigned order[] = {0, 1, 2, 3};
    for (size_t i = 0; i < 4; i++) {
        key(&f, CUI_KEY_TAB, 0);
        frame(&f);
        assert(cui_focused(f.ui) == cui_time_segment_id(20, order[i]));
        assert(f.state.segment == order[i]);
    }
    key(&f, CUI_KEY_TAB, 0);
    frame(&f);
    assert(cui_focused(f.ui) == 30);
    for (unsigned i = 4; i > 0; i--) {
        key(&f, CUI_KEY_TAB, CUI_MOD_SHIFT);
        frame(&f);
        assert(cui_focused(f.ui) == cui_time_segment_id(20, i - 1));
        assert(f.state.segment == i - 1);
    }
    key(&f, CUI_KEY_TAB, CUI_MOD_SHIFT);
    frame(&f);
    assert(cui_focused(f.ui) == 10);
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_TAB, 0);
    frame(&f);
    assert(cui_focused(f.ui) == cui_time_segment_id(20, 1));
    cui_destroy(f.ui);
}
static void paste_and_bounds(bool styled) {
    fixture f;
    init(&f, styled);
    cui_time_locale_v1 locale;
    cui_time_locale_init_v1(&locale);
    char digit[10][16];
    for (unsigned i = 0; i < 10; i++) {
        memset(digit[i], 'a' + (int)i, 16);
        locale.digits[i] = (cui_str){digit[i], 16};
    }
    f.options.text.locale = &locale;
    f.options.text.precision = 1;
    f.options.edit_generation++;
    f.time = (cui_time){9, 30, 0};
    cui_time_field_state_init_v1(&f.state, f.time, &f.options);
    warm(&f);
    focus(&f, 0);
    char payload[161];
    size_t n;
    assert(cui_time_format_v1((cui_time){11, 22, 33}, &f.options.text, payload, sizeof payload,
                              &n) == 0 &&
           n > 64);
    text(&f, (cui_str){payload, n});
    memset(payload, '!', sizeof payload);
    cui_time_field_result_v1 r = frame(&f);
    assert(r.changed && r.change_count == 1 && same(f.time, (cui_time){11, 22, 33}));
    f.options.text.flags = 3;
    f.options.text.minimum = (cui_time){10, 0, 0};
    f.options.text.maximum = (cui_time){12, 0, 0};
    f.options.edit_generation++;
    frame(&f);
    /* Complete grammar takes precedence over a previously split locale token. */
    text(&f, (cui_str){"a", 1});
    r = frame(&f);
    assert(!r.changed && f.state.pending_length == 1);
    assert(cui_time_format_v1((cui_time){10, 11, 12}, &f.options.text, payload, sizeof payload,
                              &n) == 0);
    text(&f, (cui_str){payload, n});
    memset(payload, '!', sizeof payload);
    r = frame(&f);
    assert(r.changed && r.change_count == 1 && same(f.time, (cui_time){10, 11, 12}) &&
           f.state.pending_length == 0 && f.state.digit_count == 0);
    text(&f, (cui_str){"a", 1});
    r = frame(&f);
    assert(!r.changed && f.state.pending_length == 1);
    cui_time before = f.time;
    unsigned segment = f.state.segment;
    unsigned digit_count = f.state.digit_count, draft = f.state.draft;
    /* Formatting with unrestricted options creates an independently rejected paste. */
    cui_time_text_options_v1 free_options = f.options.text;
    free_options.flags = 0;
    assert(cui_time_format_v1((cui_time){13, 0, 0}, &free_options, payload, sizeof payload, &n) ==
           0);
    text(&f, (cui_str){payload, n});
    r = frame(&f);
    if (r.changed || r.rejected_count != 1 || r.validation != CUI_TIME_TEXT_OUT_OF_RANGE ||
        !same(f.time, before) || f.state.segment != segment)
        fprintf(stderr,
                "paste rejection: changed=%d rejected=%zu validation=%u value=%u:%u:%u segment=%u "
                "expected=%u\n",
                r.changed ? 1 : 0, r.rejected_count, (unsigned)r.validation, f.time.hour,
                f.time.minute, f.time.second, f.state.segment, segment);
    assert(!r.changed && r.rejected_count == 1 && r.validation == CUI_TIME_TEXT_OUT_OF_RANGE &&
           same(f.time, before) && f.state.segment == segment && f.state.pending_length == 0 &&
           f.state.digit_count == digit_count && f.state.draft == draft);
    assert(cui_time_field_clear_validation_v1(&f.state) == 0);
    frame(&f);
    assert(f.state.validation == 0);
    /* Split a multi-byte UTF8 digit token at a scalar byte boundary. */
    f.options.text.locale = NULL;
    f.options.text.flags = 0;
    f.options.text.precision = 0;
    f.options.edit_generation++;
    f.time.second = 0;
    frame(&f);
    cui_time_locale_init_v1(&locale);
    locale.digits[1] = (cui_str){"١", 2};
    f.options.text.locale = &locale;
    f.options.edit_generation++;
    frame(&f);
    focus(&f, 1);
    text(&f, (cui_str){"\xd9", 1});
    r = frame(&f);
    assert(!r.changed && f.state.pending_length == 1);
    text(&f, (cui_str){"\xa1", 1});
    frame(&f);
    assert(f.time.minute == 1 && f.state.pending_length == 0 && f.state.digit_count == 1);
    cui_destroy(f.ui);
}
static void inactive_and_generation(bool styled) {
    for (unsigned mode = 0; mode < 5; ++mode) {
        fixture f;
        init(&f, styled);
        warm(&f);
        focus(&f, 1);
        text(&f, cui_string("1"));
        frame(&f);
        unsigned char state[sizeof f.state];
        memcpy(state, &f.state, sizeof state);
        size_t calls = f.calls;
        if (mode == 0)
            f.options.flags = CUI_TIME_FIELD_DISABLED_V1;
        else if (mode == 1)
            f.options.flags = CUI_TIME_FIELD_READONLY_V1;
        else if (mode == 2)
            f.inert = true;
        else if (mode == 3)
            f.layout = true;
        else
            f.modal = true;
        key(&f, CUI_KEY_UP, 0);
        cui_time_field_result_v1 r = frame(&f);
        assert(!r.changed && !r.change_count && f.calls == calls && f.time.minute == 1);
        assert(!memcmp(state, &f.state, sizeof state));
        f.options.flags = 0;
        f.inert = false;
        f.layout = false;
        f.modal = false;
        frame(&f);
        frame(&f);
        focus(&f, 1);
        key(&f, CUI_KEY_UP, 0);
        r = frame(&f);
        assert(r.changed && r.change_count == 1 && f.time.minute == 2);
        cui_destroy(f.ui);
    }
    fixture f;
    init(&f, styled);
    warm(&f);
    focus(&f, 1);
    text(&f, cui_string("1"));
    frame(&f);
    assert(f.state.digit_count == 1);
    f.options.edit_generation++;
    f.options.segment_names[0] = cui_string("ساعة");
    text(&f, cui_string("2"));
    frame(&f);
    assert(f.time.minute == 2 && f.state.digit_count == 1);
    size_t n;
    const cui_semantic *semantics = cui_semantics(f.ui, &n);
    bool named = false;
    for (size_t i = 0; i < n; i++)
        if (semantics[i].id == cui_time_segment_id(20, 0)) {
            cui_str name = semantics[i].name;
            named = name.length == strlen("ساعة") && !memcmp(name.data, "ساعة", name.length);
        }
    assert(named);
    cui_destroy(f.ui);
}
static void readiness_recovery(bool styled) {
    fixture f;
    init(&f, styled);
    unsigned char initial[sizeof f.state];
    memcpy(initial, &f.state, sizeof initial);
    cui_time_field_result_v1 outside =
        cui_base_time_field_v1(f.ui, 20, cui_string("Time"), &f.state, &f.time, &f.options,
                               (cui_time_handler){observe, &f});
    assert(outside.status == CUI_TIME_TEXT_INVALID_ARGUMENT &&
           !memcmp(initial, &f.state, sizeof initial));
    key(&f, CUI_KEY_UP, 0);
    frame(&f);
    assert(f.time.minute == 30 && !f.calls);
    frame(&f);
    focus(&f, 1);
    key(&f, CUI_KEY_UP, 0);
    assert(cui_begin_frame(f.ui, 1200, 400, .016f));
    cui_begin_portal(f.ui, 999, (cui_box){0}, (cui_rect){.w = -1}, 1);
    cui_end_box(f.ui);
    assert(cui_last_error(f.ui) == CUI_ERROR_LAYOUT);
    cui_clear_error(f.ui);
    assert(!cui_frame_input_snapshot_ready(f.ui));
    cui_time_field_result_v1 r =
        styled ? cui_time_field_v1(f.ui, 20, &f.theme, cui_string("Time"), &f.state, &f.time,
                                   &f.options, (cui_time_handler){observe, &f})
               : cui_base_time_field_v1(f.ui, 20, cui_string("Time"), &f.state, &f.time, &f.options,
                                        (cui_time_handler){observe, &f});
    assert(!r.changed && !r.change_count && f.time.minute == 30 && !f.calls &&
           !cui_event_consumed(f.ui, 0));
    cui_end_frame(f.ui);
    cui_clear_error(f.ui);
    key(&f, CUI_KEY_UP, 0);
    r = frame(&f);
    assert(!r.changed && !r.change_count && f.time.minute == 30);
    focus(&f, 1);
    key(&f, CUI_KEY_UP, 0);
    r = frame(&f);
    assert(r.changed && r.change_count == 1 && f.time.minute == 31);
    cui_destroy(f.ui);
}
static void atomic_preflight(void) {
    fixture f;
    init(&f, true);
    warm(&f);
    focus(&f, 0);
    key(&f, CUI_KEY_UP, 0);
    unsigned char state[sizeof f.state], value[sizeof f.time];
    memcpy(state, &f.state, sizeof state);
    memcpy(value, &f.time, sizeof value);
    f.options.reserved = 1;
    assert(cui_begin_frame(f.ui, 1200, 400, .016f));
    cui_time_field_result_v1 r =
        cui_time_field_v1(f.ui, 20, &f.theme, cui_string("Time"), &f.state, &f.time, &f.options,
                          (cui_time_handler){observe, &f});
    assert(r.status == CUI_TIME_TEXT_INVALID_CONFIG && !r.changed && !r.change_count);
    assert(!memcmp(state, &f.state, sizeof state) && !memcmp(value, &f.time, sizeof value));
    assert(!cui_event_consumed(f.ui, 0));
    cui_end_frame(f.ui);
    cui_destroy(f.ui);
}
static void poison_stack(void) {
    volatile unsigned char bytes[4096];
    for (size_t i = 0; i < sizeof bytes; i++)
        bytes[i] = 0xa5;
}
static void pixels_and_text(void) {
    fixture f;
    init(&f, true);
    f.theme.radius = 0;
    f.options.flags = CUI_TIME_FIELD_OWNER_INVALID_V1;
    warm(&f);
    poison_stack();
    bool saw_hour = false;
    size_t borders = 0;
    cui_draw_command border = {0};
    cui_rect root = cui_bounds(f.ui, 20);
    float initial_cell_width = cui_bounds(f.ui, cui_time_segment_id(20, 0)).w;
    for (size_t i = 0; i < f.draw.count; i++) {
        cui_draw_command c = f.draw.commands[i];
        if (c.type == CUI_DRAW_TEXT && c.text.length == 2 && !memcmp(c.text.data, "09", 2))
            saw_hour = true;
        if (c.type == CUI_DRAW_BORDER && c.bounds.x == root.x && c.bounds.y == root.y &&
            c.bounds.w == root.w) {
            border = c;
            borders++;
        }
    }
    assert(saw_hour && borders == 1 && border.color.r == f.theme.danger.r &&
           border.color.g == f.theme.danger.g);
    cui_software *renderer = cui_software_create(1200, 400, NULL);
    assert(renderer);
    cui_draw_list only = {.commands = &border, .count = 1};
    assert(cui_software_render(renderer, &only, (cui_color){0}));
    unsigned w, h;
    const unsigned char *pixels = cui_software_pixels(renderer, &w, &h);
    unsigned x = (unsigned)(root.x + root.w * .5f), y = (unsigned)root.y;
    assert(x < w && y < h);
    const unsigned char *p = pixels + ((size_t)y * w + x) * 4;
    assert(p[0] == f.theme.danger.r && p[1] == f.theme.danger.g && p[2] == f.theme.danger.b &&
           p[3] == 255);
    f.options.flags = 0;
    frame(&f);
    bool cleared = false;
    for (size_t i = 0; i < f.draw.count; i++)
        if (f.draw.commands[i].type == CUI_DRAW_BORDER && f.draw.commands[i].bounds.w == root.w) {
            cui_color c = f.draw.commands[i].color;
            cleared = c.r == f.theme.border.r && c.g == f.theme.border.g && c.b == f.theme.border.b;
        }
    assert(cleared);
    f.time.hour = 11;
    frame(&f);
    assert(fabsf(cui_bounds(f.ui, cui_time_segment_id(20, 0)).w - initial_cell_width) < .001f);
    cui_time_locale_v1 locale;
    cui_time_locale_init_v1(&locale);
    const char *digits[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
    for (unsigned i = 0; i < 10; i++)
        locale.digits[i] = cui_string(digits[i]);
    f.options.text.locale = &locale;
    f.options.edit_generation++;
    frame(&f);
    assert(fabsf(cui_bounds(f.ui, cui_time_segment_id(20, 0)).w - initial_cell_width) < .001f);
    cui_software_destroy(renderer);
    cui_destroy(f.ui);
}
static bool same_color(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
static const cui_draw_command *paint(const fixture *f, cui_draw_type type, cui_color color) {
    for (size_t i = 0; i < f->draw.count; i++)
        if (f->draw.commands[i].type == type && same_color(f->draw.commands[i].color, color))
            return &f->draw.commands[i];
    return NULL;
}
static void explicit_appearance(void) {
    fixture f;
    init(&f, true);
    cui_id hour = cui_time_segment_id(20, 0);
    float previous = 0;
    for (cui_design_size size = CUI_DESIGN_XS; size <= CUI_DESIGN_9XL; ++size) {
        f.design = size;
        frame(&f);
        cui_design_metrics metrics;
        assert(cui_design_measure(size, 1, &metrics));
        cui_rect root = cui_bounds(f.ui, 20);
        cui_rect cell = cui_bounds(f.ui, hour);
        assert(root.h == metrics.control_height && root.h >= previous);
        assert(cell.h == metrics.line_height &&
               fabsf(cell.y + cell.h / 2 - root.y - root.h / 2) < .01f);
        const cui_draw_command *digits = paint(&f, CUI_DRAW_TEXT, f.theme.text);
        assert(digits && digits->font_size == metrics.font_size);
        assert(fabsf(digits->bounds.x + digits->bounds.w / 2 - cell.x - cell.w / 2) < .01f);
        previous = root.h;
    }
    f.theme.font_size = 14;
    f.design = CUI_DESIGN_BASE;
    f.options.flags = CUI_TIME_FIELD_OWNER_INVALID_V1 | CUI_TIME_FIELD_IME_V1;
    focus(&f, 0);
    frame(&f);
    cui_rect root = cui_bounds(f.ui, 20);
    assert(root.h == 28);
    assert(paint(&f, CUI_DRAW_RECT, f.theme.input_background));
    const cui_draw_command *ring = paint(&f, CUI_DRAW_BORDER, f.theme.focus);
    const cui_draw_command *invalid = paint(&f, CUI_DRAW_BORDER, f.theme.danger);
    const cui_draw_command *selection = paint(&f, CUI_DRAW_RECT, f.theme.selection);
    assert(ring && ring->stroke == 2 && ring->bounds.w == root.w + 4 &&
           ring->bounds.y == root.y - 2);
    assert(invalid && invalid->stroke == 1 && invalid->bounds.w == root.w);
    assert(selection && selection->radius == f.theme.radius / 2);
    float stable_width = root.w;
    key(&f, CUI_KEY_UP, 0);
    assert(frame(&f).changed && f.calls == 1 && f.time.hour == 10);
    assert(cui_bounds(f.ui, 20).w == stable_width);

    f.theme.hide_focus_ring = true;
    frame(&f);
    assert(!paint(&f, CUI_DRAW_BORDER, f.theme.focus));
    assert(paint(&f, CUI_DRAW_BORDER, f.theme.danger));
    assert(paint(&f, CUI_DRAW_RECT, f.theme.selection));
    f.theme.hide_focus_ring = false;
    f.options.flags |= CUI_TIME_FIELD_DISABLED_V1;
    key(&f, CUI_KEY_UP, 0);
    assert(!frame(&f).changed && f.calls == 1 && f.time.hour == 10);
    assert(!paint(&f, CUI_DRAW_BORDER, f.theme.focus) &&
           !paint(&f, CUI_DRAW_RECT, f.theme.selection));
    cui_color dimmed_danger = f.theme.danger;
    dimmed_danger.a /= 2;
    assert(paint(&f, CUI_DRAW_BORDER, dimmed_danger));

    f.options.flags = 0;
    assert(cui_begin_frame(f.ui, 1200, 400, .016f));
    cui_time_field_state_v1 before = f.state;
    cui_time_field_result_v1 result = cui_time_field_with_size_v1(
        f.ui, 20, &f.theme, cui_string("Time"), &f.state, &f.time, &f.options,
        (cui_design_size)(CUI_DESIGN_9XL + 1), (cui_time_handler){observe, &f});
    assert(result.status == CUI_TIME_TEXT_INVALID_ARGUMENT && f.calls == 1);
    assert(f.state.last_frame_sequence == before.last_frame_sequence && f.time.hour == 10);
    assert(cui_end_frame(f.ui).count == 0);
    cui_destroy(f.ui);
}

typedef struct {
    cui_context *ui;
    cui_id id;
    cui_time *value;
    size_t calls;
} ordered_observer;

static void ordered_changed(void *user, const cui_time_change *event) {
    ordered_observer *observer = user;
    assert(event->event.target == observer->id && event->event.frame_sequence &&
           same(event->value, *observer->value));
    cui_id hour = cui_time_segment_id(observer->id, CUI_TIME_FIELD_HOUR_V1);
    size_t count;
    const cui_semantic *semantics = cui_semantics(observer->ui, &count);
    bool published = false;
    for (size_t i = 0; i < count; i++)
        if (semantics[i].id == hour) {
            unsigned display = event->value.hour;
            if (semantics[i].details.maximum == 12)
                display = (display + 11) % 12 + 1;
            published = semantics[i].value == (float)display;
        }
    assert(published);
    /* Teardown and recursive ordered submission are blocked during the call. */
    cui_destroy(observer->ui);
    assert(cui_base_time_field_from_frame_v1(observer->ui, observer->id, cui_string("Duplicate"),
                                             (cui_time_handler){0})
               .status == CUI_TIME_TEXT_INVALID_ARGUMENT);
    assert(cui_frame_is_submitting(observer->ui));
    observer->calls++;
}

static cui_time_field_result_v1 ordered_story(fixture *f, cui_id id, ordered_observer *observer) {
    if (id == 20)
        return cui_time_field_from_frame_v1(f->ui, id, &f->theme, cui_string("Start"),
                                            CUI_DESIGN_BASE,
                                            (cui_time_handler){ordered_changed, observer});
    cui_time_field_result_v1 result = cui_base_time_field_from_frame_v1(
        f->ui, id, cui_string("End"), (cui_time_handler){ordered_changed, observer});
    if (result.status == CUI_TIME_TEXT_OK) {
        cui_begin_box(f->ui, id, (cui_box){.row = true});
        for (unsigned i = 0; i < 2; i++) {
            cui_begin_box(f->ui, cui_time_segment_id(id, i), (cui_box){.width = 45, .height = 26});
            cui_end_box(f->ui);
        }
        cui_end_box(f->ui);
    }
    return result;
}

static void ordered_public(void) {
    fixture f;
    init(&f, true);
    cui_time other = {10, 45, 0};
    cui_time_field_state_v1 other_state;
    cui_time_field_options_v1 other_options = f.options;
    assert(cui_time_field_state_init_v1(&other_state, other, &other_options) == CUI_TIME_TEXT_OK);
    cui_time_field_frame_entry_v1 entries[] = {{20, &f.state, &f.time, &f.options},
                                               {25, &other_state, &other, &other_options}};
    ordered_observer first = {f.ui, 20, &f.time, 0}, second = {f.ui, 25, &other, 0};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, entries, 2) == CUI_TIME_TEXT_OK);
    neighbor(f.ui, 10);
    assert(ordered_story(&f, 20, &first).status == CUI_TIME_TEXT_OK);
    assert(ordered_story(&f, 25, &second).status == CUI_TIME_TEXT_OK);
    neighbor(f.ui, 30);
    cui_end_frame(f.ui);
    assert(!first.calls && !second.calls);

    cui_focus(f.ui, 10);
    key(&f, CUI_KEY_TAB, 0);
    text(&f, cui_string("3"));
    key(&f, CUI_KEY_TAB, 0);
    text(&f, cui_string("4"));
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_ENTER, 0);
    cui_time_field_frame_entry_v1 duplicate[] = {entries[0], entries[0]};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, duplicate, 2) ==
           CUI_TIME_TEXT_INVALID_CONFIG);
    f.options.reserved = 1;
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, entries, 2) ==
           CUI_TIME_TEXT_INVALID_CONFIG);
    f.options.reserved = 0;
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, entries, 2) == CUI_TIME_TEXT_OK);
    assert(f.time.hour == 9 && other.hour == 10 && !first.calls && !second.calls);
    assert(cui_event_target(f.ui, 1) == 20 && cui_event_target(f.ui, 3) == 25 &&
           cui_event_target(f.ui, 5) == 30);
    assert(cui_event_consumed(f.ui, 1) && cui_event_consumed(f.ui, 3));
    neighbor(f.ui, 10);
    cui_time_field_result_v1 a = ordered_story(&f, 25, &second);
    assert(a.changed && a.change_count == 1 && other.hour == 4 && second.calls == 1);
    assert(f.time.hour == 9 && !first.calls);
    a = ordered_story(&f, 20, &first);
    assert(a.changed && a.change_count == 1 && f.time.hour == 3 && first.calls == 1);
    assert(ordered_story(&f, 20, &first).status == CUI_TIME_TEXT_INVALID_ARGUMENT);
    assert(neighbor(f.ui, 30) && cui_event_accepted_activation(f.ui, 5) == 30);
    cui_end_frame(f.ui);

    /* Disabled and omitted fields are excluded at the next batch boundary. */
    cui_focus(f.ui, 10);
    key(&f, CUI_KEY_TAB, 0);
    key(&f, CUI_KEY_UP, 0);
    f.options.flags = CUI_TIME_FIELD_DISABLED_V1;
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, entries, 2) == CUI_TIME_TEXT_OK);
    assert(cui_event_target(f.ui, 1) == 25);
    assert(ordered_story(&f, 20, &first).status == CUI_TIME_TEXT_OK && first.calls == 1);
    assert(ordered_story(&f, 25, &second).changed && other.minute == 46 && second.calls == 2);
    neighbor(f.ui, 30);
    cui_end_frame(f.ui);
    assert(cui_focused(f.ui) == 25 && other_state.segment == CUI_TIME_FIELD_MINUTE_V1);
    key(&f, CUI_KEY_ENTER, 0);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, entries, 1) == CUI_TIME_TEXT_OK);
    assert(!cui_event_target(f.ui, 0) && !cui_event_activation(f.ui, 0));
    assert(ordered_story(&f, 20, &first).status == CUI_TIME_TEXT_OK);
    cui_end_frame(f.ui);
    assert(cui_last_error(f.ui) == CUI_OK && first.calls == 1 && second.calls == 2);
    cui_destroy(f.ui);
}

static void ordered_pointer_and_discard(void) {
    fixture f;
    init(&f, true);
    cui_time_field_frame_entry_v1 entry = {20, &f.state, &f.time, &f.options};
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(ordered_story(&f, 20, &observer).status == CUI_TIME_TEXT_OK);
    cui_end_frame(f.ui);

    cui_id minute = cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1);
    cui_rect bounds = cui_bounds(f.ui, minute);
    assert(bounds.w > 0 && bounds.h > 0);
    cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                         .pointer_button = CUI_POINTER_PRIMARY,
                         .x = bounds.x + bounds.w * .5f,
                         .y = bounds.y + bounds.h * .5f};
    assert(cui_queue_event(f.ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.ui, pointer));
    key(&f, CUI_KEY_UP, 0);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_target(f.ui, 0) == minute && cui_event_target(f.ui, 2) == 20 &&
           cui_focused(f.ui) == 20);
    assert(ordered_story(&f, 20, &observer).changed && f.time.minute == 31);
    assert(f.state.segment == CUI_TIME_FIELD_MINUTE_V1 && observer.calls == 1);
    cui_end_frame(f.ui);

    key(&f, CUI_KEY_UP, 0);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_consumed(f.ui, 0) && f.time.minute == 31);
    cui_begin_portal(f.ui, 999, (cui_box){0}, (cui_rect){.w = -1}, 1);
    cui_end_box(f.ui);
    assert(cui_last_error(f.ui) == CUI_ERROR_LAYOUT);
    cui_clear_error(f.ui);
    assert(ordered_story(&f, 20, &observer).status == CUI_TIME_TEXT_INVALID_ARGUMENT);
    cui_end_frame(f.ui);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(!ordered_story(&f, 20, &observer).changed && f.time.minute == 31 && observer.calls == 1);
    neighbor(f.ui, 30);
    cui_end_frame(f.ui);

    cui_focus(f.ui, 20);
    text(&f, cui_string("1"));
    assert(cui_queue_accessibility_action(f.ui, 30, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(f.ui, 20, CUI_ACCESSIBILITY_FOCUS));
    text(&f, cui_string("2"));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_target(f.ui, 1) == 30 && cui_event_target(f.ui, 2) == 20);
    assert(ordered_story(&f, 20, &observer).changed && f.time.minute == 2 && observer.calls == 2);
    assert(f.state.segment == CUI_TIME_FIELD_MINUTE_V1);
    cui_end_frame(f.ui);
    cui_destroy(f.ui);
}

static void ordered_touch_pan_and_tap(void) {
    fixture f;
    init(&f, true);
    cui_time_field_frame_entry_v1 entry = {20, &f.state, &f.time, &f.options};
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(ordered_story(&f, 20, &observer).status == CUI_TIME_TEXT_OK);
    cui_end_frame(f.ui);

    const cui_id minute = cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1);
    const cui_rect bounds = cui_bounds(f.ui, minute);
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = bounds.x + bounds.w * .5f,
                       .y = bounds.y + bounds.h * .5f,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 8};
    const float start_y = touch.y;
    const cui_event_type pan[] = {CUI_EVENT_POINTER_DOWN, CUI_EVENT_POINTER_MOVE,
                                  CUI_EVENT_POINTER_UP};
    for (size_t i = 0; i < sizeof pan / sizeof *pan; ++i) {
        touch.type = pan[i];
        touch.y = i == 1 ? start_y + 24 : start_y;
        assert(cui_queue_event(f.ui, touch));
        assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
        assert(!cui_event_consumed(f.ui, 0) && !cui_event_activation(f.ui, 0));
        cui_time_field_result_v1 result = ordered_story(&f, 20, &observer);
        assert(result.status == CUI_TIME_TEXT_OK && !result.changed);
        assert(f.state.segment == CUI_TIME_FIELD_HOUR_V1 && cui_focused(f.ui) == 20);
        cui_end_frame(f.ui);
    }
    assert(observer.calls == 0 && f.time.minute == 30);

    touch.type = CUI_EVENT_POINTER_DOWN;
    assert(cui_queue_event(f.ui, touch));
    cui_event other = touch;
    other.pointer_id++;
    assert(cui_queue_event(f.ui, other));
    other.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.ui, other));
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.ui, touch));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    size_t count;
    (void)cui_frame_events(f.ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(!cui_event_activation(f.ui, i));
    assert(!ordered_story(&f, 20, &observer).changed && observer.calls == 0);
    assert(f.state.segment == CUI_TIME_FIELD_HOUR_V1);
    cui_end_frame(f.ui);

    touch.type = CUI_EVENT_POINTER_DOWN;
    assert(cui_queue_event(f.ui, touch));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(!cui_event_consumed(f.ui, 0) && !cui_event_activation(f.ui, 0));
    assert(!ordered_story(&f, 20, &observer).changed && observer.calls == 0);
    assert(f.state.segment == CUI_TIME_FIELD_HOUR_V1);
    cui_end_frame(f.ui);

    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.ui, touch));
    key(&f, CUI_KEY_UP, 0);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_consumed(f.ui, 0) && cui_event_consumed(f.ui, 1));
    assert(cui_event_activation(f.ui, 0) == minute && cui_event_target(f.ui, 1) == 20);
    cui_time_field_result_v1 result = ordered_story(&f, 20, &observer);
    assert(result.status == CUI_TIME_TEXT_OK && result.changed && observer.calls == 1);
    assert(f.state.segment == CUI_TIME_FIELD_MINUTE_V1 && f.time.hour == 9 && f.time.minute == 31);
    cui_end_frame(f.ui);
    assert(cui_last_error(f.ui) == CUI_OK);
    cui_destroy(f.ui);
}

static cui_time_field_result_v1 ordered_ime_frame(fixture *f, ordered_observer *observer,
                                                  const char *expected) {
    cui_time_field_frame_entry_v1 entry = {20, &f->state, &f->time, &f->options};
    assert(cui_begin_time_field_frame_v1(f->ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    if (f->typography.fields) {
        cui_begin_box(f->ui, 1000, (cui_box){0});
        assert(cui_set_text_defaults_v2(f->ui, f->typography));
    }
    cui_time_field_result_v1 result = ordered_story(f, 20, observer);
    assert(result.status == CUI_TIME_TEXT_OK);
    cui_id composing;
    cui_str preedit = cui_time_field_preedit_v1(f->ui, 20, &composing);
    if (expected) {
        assert(composing == cui_time_segment_id(20, f->state.segment));
        assert(preedit.length == strlen(expected) &&
               !memcmp(preedit.data, expected, preedit.length));
    } else
        assert(!composing && !preedit.length);
    if (f->typography.fields)
        cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    size_t count;
    const cui_semantic *semantics = cui_semantics(f->ui, &count);
    char committed[CUI_TIME_TEXT_MAX_BYTES_V1 + 1];
    size_t length;
    cui_time_text_options_v1 display = f->options.text;
    display.flags = 0;
    assert(cui_time_format_v1(f->time, &display, committed, sizeof committed, &length) ==
           CUI_TIME_TEXT_OK);
    assert(count >= 3 && semantics[0].id == 20 && semantics[0].role == CUI_ROLE_TIME_INPUT);
    cui_str exposed = cui_semantic_text_value_v1(f->ui, 0);
    assert(exposed.length == length && !memcmp(exposed.data, committed, length));
    for (size_t i = 1; i < count; ++i) {
        assert(semantics[i].role == CUI_ROLE_SPINBUTTON);
        assert(semantics[i].details.selected ==
               (semantics[i].id == cui_time_segment_id(20, f->state.segment)));
        assert(!semantics[i].focused && semantics[i].tab_stop_disabled);
        assert(cui_semantic_text_value_v1(f->ui, i).length);
    }
    if (expected) {
        bool painted = false;
        for (size_t i = 0; i < f->draw.count; ++i) {
            cui_draw_command c = f->draw.commands[i];
            if (c.type == CUI_DRAW_TEXT && c.text.length == strlen(expected) &&
                !memcmp(c.text.data, expected, c.text.length))
                painted = true;
        }
        assert(painted);
    }
    return result;
}

static void ordered_localized_semantics(bool styled) {
    fixture f;
    init(&f, styled);
    cui_time_locale_v1 locale;
    assert(cui_time_locale_init_v1(&locale) == CUI_TIME_TEXT_OK);
    static const char *const digits[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
    for (size_t i = 0; i < 10; ++i)
        locale.digits[i] = cui_string(digits[i]);
    locale.pm = cui_string("م");
    f.options.text.locale = &locale;
    f.options.text.cycle = CUI_TIME_TEXT_H12;
    f.options.text.precision = CUI_TIME_TEXT_SECOND;
    f.options.text.flags = CUI_TIME_TEXT_HAS_MAXIMUM_V1;
    f.options.text.maximum = (cui_time){17, 0, 0};
    f.options.flags = CUI_TIME_FIELD_DISABLED_V1 | CUI_TIME_FIELD_READONLY_V1;
    f.time = (cui_time){21, 5, 7};
    assert(cui_time_field_state_init_v1(&f.state, f.time, &f.options) == CUI_TIME_TEXT_OK);
    cui_id id = styled ? 20 : 30;
    cui_time_field_frame_entry_v1 entry = {id, &f.state, &f.time, &f.options};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    ordered_observer observer = {f.ui, id, &f.time, 0};
    assert(ordered_story(&f, id, &observer).status == CUI_TIME_TEXT_OK);
    cui_end_frame(f.ui);
    size_t count;
    const cui_semantic *s = cui_semantics(f.ui, &count);
    assert(count == 5 && s[0].disabled && s[0].details.readonly && s[0].details.invalid);
    assert(!strcmp(cui_semantic_text_value_v1(f.ui, 0).data, "٠٩:٠٥:٠٧ م"));
    assert(!strcmp(cui_semantic_text_value_v1(f.ui, 4).data, "م"));
    assert(s[4].value == 1 && s[4].details.minimum == 0 && s[4].details.maximum == 1);
    assert(!cui_accessibility_action_supported(f.ui, id, CUI_ACCESSIBILITY_FOCUS));
    cui_destroy(f.ui);
}

static bool offer(fixture *f, cui_text_input_state input, cui_event_type type, cui_str text,
                  bool empty_clear) {
    return cui_queue_text_input_event_v1(f->ui, input.generation,
                                         (cui_event){.type = type,
                                                     .composition_target = input.owner,
                                                     .text_data = text.data,
                                                     .text_length = text.length,
                                                     .ime_composing = empty_clear});
}

static void ordered_accessibility_focus(void) {
    fixture f;
    init(&f, true);
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    f.options.text.precision = CUI_TIME_TEXT_SECOND;
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    cui_id hour = cui_time_segment_id(20, CUI_TIME_FIELD_HOUR_V1);
    cui_id minute = cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1);
    cui_id second = cui_time_segment_id(20, CUI_TIME_FIELD_SECOND_V1);
    assert(cui_accessibility_action_supported(f.ui, 20, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_SET_VALUE));
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_INCREMENT));
    cui_focus(f.ui, minute);
    assert(cui_focused(f.ui) == 0);
    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    key(&f, CUI_KEY_UP, 0);
    cui_time_field_frame_entry_v1 entry = {20, &f.state, &f.time, &f.options};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_focused(f.ui) == 20 && cui_event_target(f.ui, 0) == minute &&
           !cui_event_consumed(f.ui, 0));
    assert(cui_event_target(f.ui, 1) == 20 && cui_event_consumed(f.ui, 1));
    assert(ordered_story(&f, 20, &observer).changed && f.state.segment == CUI_TIME_FIELD_MINUTE_V1);
    cui_end_frame(f.ui);
    assert(cui_focused(f.ui) == 20 && cui_event_target(f.ui, 0) == minute &&
           !cui_event_consumed(f.ui, 0));
    assert(f.time.hour == 9 && f.time.minute == 31 && observer.calls == 1);

    cui_text_input_state input;
    assert(cui_get_text_input_config(f.ui, &input) && input.owner == minute);
    assert(offer(&f, input, CUI_EVENT_COMPOSITION_UPDATE, cui_string("43"), false));
    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(!ordered_ime_frame(&f, &observer, "43").changed);
    assert(cui_queue_accessibility_action(f.ui, hour, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(offer(&f, input, CUI_EVENT_COMPOSITION_COMMIT, cui_string("43"), false));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    cui_text_input_state fresh;
    assert(cui_get_text_input_config(f.ui, &fresh) && fresh.owner == minute &&
           fresh.generation != input.generation && f.time.minute == 31);

    assert(cui_queue_accessibility_action(f.ui, second, CUI_ACCESSIBILITY_FOCUS));
    f.options.text.precision = CUI_TIME_TEXT_MINUTE;
    f.time.second = 0;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && cui_event_target(f.ui, 0) == 0 &&
           cui_event_consumed(f.ui, 0));
    assert(!cui_accessibility_action_supported(f.ui, second, CUI_ACCESSIBILITY_FOCUS));
    f.options.flags |= CUI_TIME_FIELD_READONLY_V1;
    assert(cui_queue_accessibility_action(f.ui, hour, CUI_ACCESSIBILITY_FOCUS));
    key(&f, CUI_KEY_UP, 0);
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && cui_focused(f.ui) == 20 &&
           f.state.segment == CUI_TIME_FIELD_HOUR_V1 && observer.calls == 1);
    assert(!cui_get_text_input_config(f.ui, &fresh));

    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_target(f.ui, 0) == minute && !cui_event_consumed(f.ui, 0));
    cui_end_frame(f.ui); /* Admitted but omitted during submission. */
    assert(!cui_focused(f.ui) && !cui_event_target(f.ui, 0) && cui_event_consumed(f.ui, 0));
    assert(f.state.segment == CUI_TIME_FIELD_HOUR_V1 && observer.calls == 1);
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    f.options.flags |= CUI_TIME_FIELD_DISABLED_V1;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && !cui_focused(f.ui));
    assert(!cui_event_target(f.ui, 0) && cui_event_consumed(f.ui, 0));
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));

    f.options.flags = CUI_TIME_FIELD_IME_V1;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_event_target(f.ui, 0) == minute && !cui_event_consumed(f.ui, 0));
    assert(!ordered_story(&f, 20, &observer).changed);
    assert(cui_begin_focus_scope(f.ui, 90, true));
    cui_begin_box(f.ui, 91, (cui_box){.width = 100, .height = 30});
    (void)cui_interact(f.ui, 91, CUI_ROLE_BUTTON, cui_string("Close"), false, false, 0);
    cui_end_box(f.ui);
    cui_end_focus_scope(f.ui);
    cui_end_frame(f.ui);
    assert(cui_focused(f.ui) == 91 && !cui_event_target(f.ui, 0) && cui_event_consumed(f.ui, 0));
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
    assert(observer.calls == 1);
    cui_destroy(f.ui);
}

static void queue_numeric_time(fixture *f, cui_id segment, double value) {
    const cui_accessibility_set_value_v1 request = {.version = 1, .value = value};
    assert(cui_queue_accessibility_set_value_v1(f->ui, segment, sizeof request, &request));
}

static void ordered_accessibility_value(void) {
    fixture f;
    init(&f, true);
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    const cui_id hour = cui_time_segment_id(20, CUI_TIME_FIELD_HOUR_V1);
    const cui_id minute = cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1);
    const cui_id period = cui_time_segment_id(20, CUI_TIME_FIELD_PERIOD_V1);
    warm(&f);
    assert(!cui_accessibility_action_supported(f.ui, hour, CUI_ACCESSIBILITY_SET_VALUE));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(!cui_accessibility_action_supported(f.ui, 20, CUI_ACCESSIBILITY_SET_VALUE));
    assert(!cui_accessibility_action_supported(f.ui, period, CUI_ACCESSIBILITY_SET_VALUE));
    assert(cui_queue_accessibility_action(f.ui, hour, CUI_ACCESSIBILITY_FOCUS));
    queue_numeric_time(&f, hour, 19.4);
    key(&f, CUI_KEY_UP, 0);
    queue_numeric_time(&f, minute, 17.6);
    cui_time_field_frame_entry_v1 entry = {20, &f.state, &f.time, &f.options};
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_focused(f.ui) == 20 && observer.calls == 0 && f.time.hour == 9);
    assert(cui_event_target(f.ui, 1) == hour && cui_event_consumed(f.ui, 1) &&
           !cui_event_activation(f.ui, 1));
    assert(cui_event_target(f.ui, 2) == 20 && cui_event_consumed(f.ui, 2));
    assert(cui_event_target(f.ui, 3) == minute && cui_event_consumed(f.ui, 3) &&
           !cui_event_activation(f.ui, 3));
    assert(ordered_story(&f, 20, &observer).changed);
    cui_end_frame(f.ui);
    assert(cui_event_target(f.ui, 3) == minute && cui_focused(f.ui) == 20 &&
           f.state.segment == CUI_TIME_FIELD_HOUR_V1 && observer.calls == 1 &&
           same(f.time, (cui_time){20, 18, 0}));

    f.options.text.flags = CUI_TIME_TEXT_HAS_MINIMUM_V1;
    f.options.text.minimum = (cui_time){20, 0, 0};
    queue_numeric_time(&f, hour, 18);
    cui_time_field_result_v1 rejected = ordered_ime_frame(&f, &observer, NULL);
    assert(!rejected.changed && rejected.rejected_count == 1 &&
           rejected.validation == CUI_TIME_TEXT_OUT_OF_RANGE && observer.calls == 1);
    assert(cui_event_target(f.ui, 0) == hour && cui_event_consumed(f.ui, 0));

    cui_text_input_state ime;
    assert(cui_get_text_input_config(f.ui, &ime) && ime.owner == hour);
    assert(offer(&f, ime, CUI_EVENT_COMPOSITION_UPDATE, cui_string("23"), false));
    assert(!ordered_ime_frame(&f, &observer, "23").changed);
    queue_numeric_time(&f, minute, 200);
    assert(offer(&f, ime, CUI_EVENT_COMPOSITION_COMMIT, cui_string("23"), false));
    assert(ordered_ime_frame(&f, &observer, NULL).changed && observer.calls == 2 &&
           same(f.time, (cui_time){20, 59, 0}));
    cui_text_input_state fresh;
    assert(cui_get_text_input_config(f.ui, &fresh) && fresh.owner == hour &&
           fresh.generation != ime.generation);

    queue_numeric_time(&f, hour, 5);
    f.options.text.flags = 0;
    f.options.text.cycle = CUI_TIME_TEXT_H12;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(cui_event_target(f.ui, 0) == 0 && cui_event_consumed(f.ui, 0));
    queue_numeric_time(&f, period, .2);
    assert(ordered_ime_frame(&f, &observer, NULL).changed && observer.calls == 3 &&
           f.state.segment == CUI_TIME_FIELD_HOUR_V1 && same(f.time, (cui_time){8, 59, 0}));

    queue_numeric_time(&f, minute, 2);
    f.options.flags |= CUI_TIME_FIELD_READONLY_V1;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && cui_event_consumed(f.ui, 0) &&
           !cui_event_target(f.ui, 0) && f.time.minute == 59);
    assert(!cui_accessibility_action_supported(f.ui, minute, CUI_ACCESSIBILITY_SET_VALUE));
    f.options.flags = 0;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    queue_numeric_time(&f, minute, 2);
    f.options.flags = CUI_TIME_FIELD_DISABLED_V1;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && cui_event_consumed(f.ui, 0) &&
           !cui_event_target(f.ui, 0) && f.time.minute == 59);

    f.options.flags = 0;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    queue_numeric_time(&f, minute, 2);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(f.time.minute == 59 && cui_event_target(f.ui, 0) == minute);
    cui_end_frame(f.ui); /* Omitted field does not apply the staged value. */
    assert(!cui_event_target(f.ui, 0) && cui_event_consumed(f.ui, 0) && observer.calls == 3 &&
           f.time.minute == 59);
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(!cui_focused(f.ui));
    queue_numeric_time(&f, minute, 2);
    assert(ordered_ime_frame(&f, &observer, NULL).changed && f.time.minute == 2 &&
           observer.calls == 4 && !cui_focused(f.ui));

    queue_numeric_time(&f, minute, 7);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    cui_begin_box(f.ui, 1000, (cui_box){.inert = true});
    assert(ordered_story(&f, 20, &observer).status == CUI_TIME_TEXT_INVALID_ARGUMENT);
    cui_end_box(f.ui);
    cui_end_frame(f.ui);
    assert(!cui_event_target(f.ui, 0) && f.time.minute == 2 && observer.calls == 4);
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);

    queue_numeric_time(&f, minute, 7);
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) == CUI_TIME_TEXT_OK);
    assert(cui_begin_focus_scope(f.ui, 90, true));
    neighbor(f.ui, 91);
    cui_end_focus_scope(f.ui);
    assert(ordered_story(&f, 20, &observer).status == CUI_TIME_TEXT_INVALID_ARGUMENT);
    cui_end_frame(f.ui);
    assert(!cui_event_target(f.ui, 0) && f.time.minute == 2 && observer.calls == 4);
    cui_destroy(f.ui);
}

static void scoped_composition_typography(bool ordered) {
    fixture f;
    init(&f, true);
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    if (ordered)
        assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    else
        warm(&f);
    const cui_id hour = cui_time_segment_id(20, 0);
    const float natural_width = cui_bounds(f.ui, hour).w;
    cui_focus(f.ui, ordered ? 20 : hour);
    if (ordered) {
        assert(!ordered_ime_frame(&f, &observer, NULL).changed);
        cui_text_input_state entry;
        assert(cui_get_text_input_config(f.ui, &entry));
        assert(offer(&f, entry, CUI_EVENT_COMPOSITION_UPDATE, cui_string("1"), false));
    } else
        composition(&f, CUI_EVENT_COMPOSITION_UPDATE, hour, cui_string("1"));
    f.typography = (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
        .font_size = 24,
        .line_height = 38,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_BOLD},
    };
    cui_design_metrics named;
    assert(cui_design_measure(CUI_DESIGN_BASE, 1, &named));
    const float font = ordered ? named.font_size : f.typography.font_size;
    cui_rect cell = {0};
    for (unsigned changed_scope = 0; changed_scope < 2; ++changed_scope) {
        if (changed_scope) {
            f.typography.style.family = 2;
            f.typography.line_height = 30;
        }
        cui_time_field_result_v1 result =
            ordered ? ordered_ime_frame(&f, &observer, "1") : frame(&f);
        assert(!result.changed && !result.rejected_count && !f.calls && !observer.calls &&
               f.time.hour == 9);
        cui_rect previous = cell;
        cell = cui_bounds(f.ui, hour);
        assert(changed_scope ? cell.w < previous.w : cell.w > natural_width);
        cui_rect caret;
        assert(cui_text_input_rect(f.ui, &caret));
        assert(caret.h == f.typography.line_height && caret.x > cell.x &&
               caret.x < cell.x + cell.w);
        size_t labels = 0;
        for (size_t i = 0; i < f.draw.count; ++i) {
            const cui_draw_command *draw = &f.draw.commands[i];
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            assert(draw->text_style.family == f.typography.style.family);
            assert(draw->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
            assert(draw->font_size == font && draw->bounds.h == caret.h);
            if (draw->text.length == 1 && draw->text.data[0] == '1') {
                assert(fabsf(caret.x - (draw->bounds.x + draw->bounds.w)) < .01f);
                assert(fabsf(caret.y + caret.h / 2 - (draw->bounds.y + font / 2)) < .01f);
            }
            ++labels;
        }
        assert(labels == 3);
    }
    const cui_str long_preedit = cui_string("12345678");
    if (ordered) {
        cui_text_input_state entry;
        assert(cui_get_text_input_config(f.ui, &entry));
        assert(offer(&f, entry, CUI_EVENT_COMPOSITION_UPDATE, long_preedit, false));
        assert(!ordered_ime_frame(&f, &observer, long_preedit.data).changed);
    } else {
        composition(&f, CUI_EVENT_COMPOSITION_UPDATE, hour, long_preedit);
        assert(!frame(&f).changed);
    }
    cui_rect clipped_anchor;
    assert(cui_text_input_rect(f.ui, &clipped_anchor));
    assert(clipped_anchor.x > cell.x + cell.w / 2 && clipped_anchor.x < cell.x + cell.w);
    assert(cui_measure_text_ex(f.ui, long_preedit, font, f.typography.style).width > cell.w);
    assert(!f.calls && !observer.calls && f.time.hour == 9);
    if (ordered) {
        cui_text_input_state entry;
        assert(cui_get_text_input_config(f.ui, &entry));
        assert(offer(&f, entry, CUI_EVENT_COMPOSITION_COMMIT, cui_string("01"), false));
        assert(ordered_ime_frame(&f, &observer, NULL).change_count == 1 && observer.calls == 1);
    } else {
        composition(&f, CUI_EVENT_COMPOSITION_COMMIT, hour, cui_string("01"));
        assert(frame(&f).change_count == 1 && f.calls == 1);
    }
    assert(f.time.hour == 1);
    cui_destroy(f.ui);
}

static void ordered_composition(void) {
    fixture f;
    init(&f, true);
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    ordered_observer observer = {f.ui, 20, &f.time, 0};
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    cui_focus(f.ui, 20);
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    cui_text_input_state hour, minute, refreshed;
    assert(cui_get_text_input_config(f.ui, &hour) &&
           hour.owner == cui_time_segment_id(20, CUI_TIME_FIELD_HOUR_V1));
    cui_rect anchor;
    assert(cui_text_input_rect(f.ui, &anchor));
    cui_rect cell = cui_bounds(f.ui, hour.owner);
    assert(anchor.x >= cell.x && anchor.x < cell.x + cell.w && cui_focused(f.ui) == 20);

    char copied[] = "03";
    assert(offer(&f, hour, CUI_EVENT_COMPOSITION_UPDATE, (cui_str){copied, 2}, false));
    memset(copied, 'z', sizeof copied);
    assert(!ordered_ime_frame(&f, &observer, "03").changed && f.time.hour == 9);
    assert(offer(&f, hour, CUI_EVENT_COMPOSITION_CANCEL, (cui_str){0}, true));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed);
    assert(offer(&f, hour, CUI_EVENT_COMPOSITION_COMMIT, cui_string("03"), false));
    cui_time_field_result_v1 result = ordered_ime_frame(&f, &observer, NULL);
    assert(result.changed && result.change_count == 1 && f.time.hour == 3 && observer.calls == 1);
    assert(cui_focused(f.ui) == 20 && cui_get_text_input_config(f.ui, &minute) &&
           minute.owner == cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1) &&
           minute.generation != hour.generation);
    assert(!offer(&f, hour, CUI_EVENT_COMPOSITION_COMMIT, cui_string("23"), false));
    assert(!offer(&f, hour, CUI_EVENT_TEXT, cui_string("3"), false));

    /* Old offers accepted before dispatch are dropped after an away/back transition. */
    key(&f, CUI_KEY_LEFT, 0);
    key(&f, CUI_KEY_RIGHT, 0);
    assert(offer(&f, minute, CUI_EVENT_COMPOSITION_UPDATE, cui_string("44"), false));
    assert(offer(&f, minute, CUI_EVENT_COMPOSITION_COMMIT, cui_string("44"), false));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && f.time.minute == 30);
    assert(cui_get_text_input_config(f.ui, &refreshed) && refreshed.owner == minute.owner &&
           refreshed.generation != minute.generation && cui_focused(f.ui) == 20);
    assert(!offer(&f, minute, CUI_EVENT_COMPOSITION_UPDATE, cui_string("44"), false));
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, refreshed.owner, cui_string("44"));
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, refreshed.owner, cui_string("44"));
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && f.time.minute == 30);

    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_UPDATE, cui_string("99"), false));
    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_COMMIT, cui_string("99"), false));
    result = ordered_ime_frame(&f, &observer, NULL);
    assert(!result.changed && result.rejected_count == 1 &&
           result.validation == CUI_TIME_TEXT_INVALID_VALUE && observer.calls == 1);

    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_UPDATE, cui_string("42"), false));
    assert(!ordered_ime_frame(&f, &observer, "42").changed);
    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_COMMIT, cui_string("42"), false));
    ++f.options.edit_generation;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && f.time.minute == 30);
    assert(cui_get_text_input_config(f.ui, &refreshed) && refreshed.owner == minute.owner);
    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_UPDATE, cui_string("42"), false));
    assert(offer(&f, refreshed, CUI_EVENT_COMPOSITION_COMMIT, cui_string("42"), false));
    assert(ordered_ime_frame(&f, &observer, NULL).change_count == 1 && f.time.minute == 42 &&
           observer.calls == 2);
    f.options.flags |= CUI_TIME_FIELD_READONLY_V1;
    assert(!ordered_ime_frame(&f, &observer, NULL).changed && cui_focused(f.ui) == 20);
    assert(!cui_get_text_input_config(f.ui, &refreshed));
    cui_destroy(f.ui);
}

static void ordered_cleared_preedit_after_navigation(void) {
    for (unsigned split = 0; split < 2; ++split) {
        fixture f;
        init(&f, true);
        f.options.flags = CUI_TIME_FIELD_IME_V1;
        f.state.segment = CUI_TIME_FIELD_MINUTE_V1;
        ordered_observer observer = {f.ui, 20, &f.time, 0};
        assert(!ordered_ime_frame(&f, &observer, NULL).changed);
        cui_focus(f.ui, 20);
        assert(!ordered_ime_frame(&f, &observer, NULL).changed);
        cui_text_input_state minute, hour;
        assert(cui_get_text_input_config(f.ui, &minute) &&
               minute.owner == cui_time_segment_id(20, CUI_TIME_FIELD_MINUTE_V1));

        assert(offer(&f, minute, CUI_EVENT_COMPOSITION_UPDATE, cui_string("55"), false));
        assert(offer(&f, minute, CUI_EVENT_COMPOSITION_CANCEL, (cui_str){0}, true));
        if (split)
            assert(!ordered_ime_frame(&f, &observer, NULL).changed);
        key(&f, CUI_KEY_LEFT, 0);
        assert(offer(&f, minute, CUI_EVENT_COMPOSITION_COMMIT, cui_string("55"), false));
        cui_time_field_result_v1 result = ordered_ime_frame(&f, &observer, NULL);
        assert(!result.changed && !result.rejected_count && !observer.calls && f.time.hour == 9 &&
               f.time.minute == 30);
        assert(cui_focused(f.ui) == 20 && cui_get_text_input_config(f.ui, &hour) &&
               hour.owner == cui_time_segment_id(20, CUI_TIME_FIELD_HOUR_V1) &&
               hour.generation != minute.generation);
        assert(!offer(&f, minute, CUI_EVENT_COMPOSITION_COMMIT, cui_string("55"), false));

        assert(offer(&f, hour, CUI_EVENT_COMPOSITION_UPDATE, cui_string("08"), false));
        assert(offer(&f, hour, CUI_EVENT_COMPOSITION_COMMIT, cui_string("08"), false));
        result = ordered_ime_frame(&f, &observer, NULL);
        assert(result.changed && result.change_count == 1 && !result.rejected_count &&
               observer.calls == 1 && f.time.hour == 8 && f.time.minute == 30);
        cui_destroy(f.ui);
    }
}

static void ordered_budget(void) {
    fixture f;
    init(&f, true);
    cui_destroy(f.ui);
    f.ui = cui_create((cui_config){.width = 1200, .height = 400, .resource_bytes = 1});
    assert(f.ui);
    cui_time_field_frame_entry_v1 entry = {20, &f.state, &f.time, &f.options};
    text(&f, cui_string("3"));
    assert(cui_begin_time_field_frame_v1(f.ui, 1200, 400, 0, &entry, 1) ==
           CUI_TIME_TEXT_INVALID_ARGUMENT);
    assert(cui_begin_frame(f.ui, 1200, 400, 0));
    size_t count;
    cui_frame_events(f.ui, &count);
    assert(count == 1 && f.time.hour == 9);
    (void)cui_end_frame(f.ui);
    cui_destroy(f.ui);
}

static void composition_edits(bool styled, cui_design_size size) {
    fixture f;
    init(&f, styled);
    f.design = size;
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    cui_time_locale_v1 locale;
    cui_time_locale_init_v1(&locale);
    const char *digits[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
    for (unsigned i = 0; i < 10; i++)
        locale.digits[i] = cui_string(digits[i]);
    f.options.text.locale = &locale;
    f.options.text.cycle = CUI_TIME_TEXT_H12;
    warm(&f);
    focus(&f, 0);
    cui_id hour = cui_time_segment_id(20, 0);
    cui_id minute = cui_time_segment_id(20, 1);
    const cui_str displayed = cui_string("٠١");
    char queued[] = "٠١";
    composition(&f, CUI_EVENT_COMPOSITION_START, hour, (cui_str){0});
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, hour, (cui_str){queued, sizeof(queued) - 1});
    memset(queued, 'x', sizeof(queued));
    text(&f, cui_string("٢"));
    assert(!frame(&f).changed && f.calls == 0 && f.time.hour == 9);
    assert(f.composing == hour && f.preedit_length == displayed.length &&
           !memcmp(f.preedit, displayed.data, displayed.length));
    if (styled) {
        bool painted = false;
        for (size_t i = 0; i < f.draw.count; i++) {
            cui_draw_command c = f.draw.commands[i];
            if (c.type == CUI_DRAW_TEXT && c.text.length == displayed.length &&
                !memcmp(c.text.data, displayed.data, displayed.length))
                painted = true;
        }
        assert(painted);
        cui_rect caret;
        assert(cui_text_input_rect(f.ui, &caret));
        cui_rect cell = cui_bounds(f.ui, hour);
        cui_design_metrics design;
        float height = cui_design_measure(size, f.theme.font_size / 16, &design)
                           ? design.font_size
                           : f.theme.font_size;
        assert(caret.x > cell.x && caret.x < cell.x + cell.w && caret.h == height);
        assert(cell.x == f.hour_bounds.x && cell.w == f.hour_bounds.w);
    }
    assert(!frame(&f).changed && f.composing == hour);
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, hour, displayed);
    cui_time_field_result_v1 r = frame(&f);
    assert(r.changed && r.change_count == 1 && f.calls == 1 && f.time.hour == 1 &&
           f.time.minute == 30 && !f.composing && cui_focused(f.ui) == minute);

    /* Invalid multi-token and complete out-of-bounds candidates are atomic. */
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, cui_string("٩٩"));
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("٩٩"));
    r = frame(&f);
    assert(!r.changed && r.rejected_count == 1 && r.validation == CUI_TIME_TEXT_INVALID_VALUE &&
           f.calls == 1 && f.time.minute == 30);
    char oversized[CUI_TIME_TEXT_MAX_BYTES_V1 + 1];
    memset(oversized, '9', sizeof(oversized));
    composition(&f, CUI_EVENT_COMPOSITION_START, minute, (cui_str){0});
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, (cui_str){oversized, sizeof(oversized)});
    assert(!frame(&f).changed && f.composing == minute && f.preedit_length == 0);
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, (cui_str){oversized, sizeof(oversized)});
    r = frame(&f);
    assert(!r.changed && r.rejected_count == 1 && r.validation == CUI_TIME_TEXT_INVALID_SYNTAX &&
           f.calls == 1 && f.time.minute == 30);
    f.options.text.flags = CUI_TIME_TEXT_HAS_MAXIMUM_V1;
    f.options.text.maximum = (cui_time){11, 0, 0};
    ++f.options.edit_generation;
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, cui_string("٠٢:٠٥ PM"));
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("٠٢:٠٥ PM"));
    r = frame(&f);
    assert(!r.changed && r.rejected_count == 1 && r.validation == CUI_TIME_TEXT_OUT_OF_RANGE &&
           f.calls == 1 && f.time.hour == 1 && f.time.minute == 30);
    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, cui_string("٠٢:٠٥ AM"));
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("٠٢:٠٥ AM"));
    r = frame(&f);
    assert(r.changed && r.change_count == 1 && f.calls == 2 && same(f.time, (cui_time){2, 5, 0}));

    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, cui_string("٤٢"));
    composition(&f, CUI_EVENT_COMPOSITION_CANCEL, minute, (cui_str){0});
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("٤٢"));
    assert(!frame(&f).changed && !f.composing && f.calls == 2 && f.time.minute == 5);
    for (unsigned mode = 0; mode < 7; mode++) {
        focus(&f, 1);
        composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, cui_string("٤٢"));
        frame(&f);
        assert(f.composing == minute);
        switch (mode) {
        case 0:
            f.options.flags |= CUI_TIME_FIELD_DISABLED_V1;
            break;
        case 1:
            f.options.flags |= CUI_TIME_FIELD_READONLY_V1;
            break;
        case 2:
            f.inert = true;
            break;
        case 3:
            f.omit = true;
            break;
        case 4:
            ++f.options.edit_generation;
            break;
        case 5:
            focus(&f, 0);
            break;
        case 6:
            f.options.flags = 0;
            break;
        }
        frame(&f);
        assert(!f.composing);
        f.options.flags = CUI_TIME_FIELD_IME_V1;
        f.inert = f.omit = false;
        warm(&f);
        focus(&f, 1);
        composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("٤٢"));
        assert(!frame(&f).changed && !f.composing && f.calls == 2 && f.time.minute == 5);
    }
    cui_destroy(f.ui);
}
static void composition_handoff(bool styled) {
    fixture f;
    init(&f, styled);
    f.options.flags = CUI_TIME_FIELD_IME_V1;
    warm(&f);
    focus(&f, 1);
    cui_id minute = cui_time_segment_id(20, 1);
    cui_event clear = {
        .type = CUI_EVENT_COMPOSITION_CANCEL, .composition_target = minute, .ime_composing = true};
    cui_str candidate = cui_string("42");

    composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, candidate);
    assert(cui_queue_event(f.ui, clear));
    assert(!frame(&f).changed && !f.composing && f.time.minute == 30);
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, 0, candidate);
    assert(!frame(&f).changed && !f.composing && f.time.minute == 30);
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, candidate);
    assert(frame(&f).change_count == 1 && !f.composing && f.time.minute == 42);
    composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("39"));
    assert(!frame(&f).changed && f.calls == 1);

    for (unsigned mode = 0; mode < 3; ++mode) {
        composition(&f, CUI_EVENT_COMPOSITION_UPDATE, minute, candidate);
        assert(cui_queue_event(f.ui, clear));
        assert(!frame(&f).changed && !f.composing);
        if (mode == 0)
            key(&f, CUI_KEY_ESCAPE, 0);
        else if (mode == 1)
            composition(&f, CUI_EVENT_COMPOSITION_CANCEL, minute, (cui_str){0});
        else {
            assert(cui_queue_accessibility_action(f.ui, cui_time_segment_id(20, 0),
                                                  CUI_ACCESSIBILITY_FOCUS));
            assert(cui_queue_accessibility_action(f.ui, minute, CUI_ACCESSIBILITY_FOCUS));
        }
        composition(&f, CUI_EVENT_COMPOSITION_COMMIT, minute, cui_string("39"));
        assert(!frame(&f).changed && !f.composing && f.calls == 1 && f.time.minute == 42);
    }
    cui_destroy(f.ui);
}
int main(void) {
    for (unsigned styled = 0; styled < 2; styled++) {
        editing(styled != 0);
        original_order(styled != 0);
        focus_transition(styled != 0, false);
        focus_transition(styled != 0, true);
        tab_exit_draft(styled != 0, false);
        tab_exit_draft(styled != 0, true);
        tab_routing_checkpoint(styled != 0);
        tabs(styled != 0);
        paste_and_bounds(styled != 0);
        inactive_and_generation(styled != 0);
        readiness_recovery(styled != 0);
        composition_edits(styled != 0, CUI_DESIGN_INHERIT);
        composition_handoff(styled != 0);
        ordered_localized_semantics(styled != 0);
    }
    atomic_preflight();
    pixels_and_text();
    explicit_appearance();
    ordered_public();
    ordered_pointer_and_discard();
    ordered_touch_pan_and_tap();
    ordered_composition();
    scoped_composition_typography(false);
    scoped_composition_typography(true);
    ordered_cleared_preedit_after_navigation();
    ordered_accessibility_focus();
    ordered_accessibility_value();
    ordered_budget();
    composition_edits(true, CUI_DESIGN_XL);
    printf("localized TimeField: PASS state=%zu options=%zu result=%zu\n",
           sizeof(cui_time_field_state_v1), sizeof(cui_time_field_options_v1),
           sizeof(cui_time_field_result_v1));
    return 0;
}
