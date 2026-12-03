#include "cui/cui.h"
#include "cui/cui_components.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static cui_context *make(void) {
    cui_context *ui = cui_create((cui_config){
        .width = 300, .height = 200, .max_elements = 64, .max_commands = 128, .frame_bytes = 2048});
    assert(ui);
    return ui;
}
static cui_interaction control(cui_context *ui, cui_id id, bool disabled) {
    cui_begin_box(ui, id, (cui_box){.width = 100, .height = 30, .background = {20, 30, 40, 255}});
    cui_interaction s =
        cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string("button"), disabled, false, 0);
    cui_end_box(ui);
    return s;
}
static void begin(cui_context *ui) {
    assert(cui_begin_frame(ui, 300, 200, 0.016f));
}
static cui_size styled_measure(void *user, cui_str text, float size, cui_text_style style) {
    float scale = *(float *)user;
    return (cui_size){text.length *
                          (10 + 3 * style.weight + 2 * style.italic + 7 * style.monospace) * scale,
                      size + style.weight};
}
typedef struct {
    cui_font_metrics value;
    cui_text_style style;
    float size;
    unsigned calls;
    bool ok;
} metrics_probe;
static bool font_metrics_probe(void *user, float size, cui_text_style style,
                               cui_font_metrics *out) {
    metrics_probe *p = user;
    p->calls++;
    p->size = size;
    p->style = style;
    *out = p->value;
    return p->ok;
}
static void test_font_metrics(void) {
    cui_font_metrics sentinel = {31, 7, 45}, out = sentinel;
    cui_context *plain = make();
    assert(!cui_measure_font_metrics(plain, 14, (cui_text_style){0}, &out));
    assert(out.ascent == 31 && out.descent == 7 && out.line_height == 45);
    cui_destroy(plain);
    metrics_probe p = {.value = {15, 4, 17.5f}, .ok = true};
    cui_context *ui = cui_create((cui_config){
        .width = 300, .height = 200, .measure_user = &p, .font_metrics = font_metrics_probe});
    assert(ui);
    cui_text_style style = {.weight = CUI_TEXT_WEIGHT_SEMIBOLD,
                            .italic = true,
                            .monospace = true,
                            .family = UINT32_MAX};
    assert(cui_measure_font_metrics(ui, 14.5f, style, &out));
    assert(p.calls == 1 && p.size == 14.5f && p.style.weight == style.weight && p.style.italic &&
           p.style.monospace && p.style.family == UINT32_MAX);
    /* Font line spacing can legitimately be smaller than ascent + descent. */
    assert(out.ascent == 15 && out.descent == 4 && out.line_height == 17.5f);
    out = sentinel;
    assert(!cui_measure_font_metrics(NULL, 14, style, &out));
    assert(!cui_measure_font_metrics(ui, 14, style, NULL));
    assert(!cui_measure_font_metrics(ui, NAN, style, &out));
    assert(!cui_measure_font_metrics(ui, INFINITY, style, &out));
    assert(!cui_measure_font_metrics(ui, 0, style, &out));
    assert(!cui_measure_font_metrics(ui, -1, style, &out));
    assert(
        !cui_measure_font_metrics(ui, 14, (cui_text_style){.weight = (cui_text_weight)99}, &out));
    assert(p.calls == 1 && out.ascent == 31);
    const cui_font_metrics invalid[] = {{NAN, 4, 20}, {15, INFINITY, 20}, {15, 4, NAN}, {-1, 4, 20},
                                        {15, -1, 20}, {15, 4, 0},         {0, 0, 20}};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        p.value = invalid[i];
        assert(!cui_measure_font_metrics(ui, 14, style, &out));
        assert(out.ascent == 31 && out.descent == 7 && out.line_height == 45);
    }
    p.value = (cui_font_metrics){15, 4, 20};
    p.ok = false;
    assert(!cui_measure_font_metrics(ui, 14, style, &out) && out.ascent == 31);
    p.ok = true;
    assert(cui_measure_font_metrics(ui, 70000, style, &out) && p.size == 65535);
    p.value = (cui_font_metrics){20, 5, 30};
    cui_text_metrics_changed(ui);
    assert(cui_measure_font_metrics(ui, 20, style, &out) && out.ascent == 20);
    cui_destroy(ui);
}
typedef struct {
    float family_width[3];
    unsigned calls[3];
} family_probe;
static cui_size family_measure(void *user, cui_str text, float size, cui_text_style style) {
    family_probe *p = user;
    unsigned family = style.family == 7 ? 1 : style.family == UINT32_MAX ? 2 : 0;
    ++p->calls[family];
    return (cui_size){text.length * p->family_width[family], size};
}
static void test_family_text_pipeline(void) {
    family_probe p = {{10, 17, 23}, {0}};
    cui_context *ui = cui_create((cui_config){
        .width = 300, .height = 200, .measure_styled = family_measure, .measure_user = &p});
    assert(ui);
    cui_text_style a = {.family = 7}, b = {.family = UINT32_MAX};
    assert(cui_measure_text_ex(ui, cui_string("abc"), 14, a).width == 51);
    assert(cui_measure_text_ex(ui, cui_string("abc"), 14, b).width == 69);
    assert(cui_measure_text(ui, cui_string("abc"), 14).width == 30);
    for (unsigned frame = 0; frame < 4; ++frame) {
        if (frame == 2) {
            p.family_width[1] = 19;
            p.family_width[2] = 29;
            cui_text_metrics_changed(ui);
        }
        assert(cui_begin_frame(ui, 300, 200, .016f));
        cui_begin_box(ui, 71, (cui_box){.width = 300});
        cui_text_style first = frame % 2 ? b : a, second = frame % 2 ? a : b;
        cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 20, first);
        cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 20, second);
        cui_text(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255});
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        unsigned found = 0;
        float previous_y = -1;
        for (size_t i = 0; i < draw.count; ++i)
            if (draw.commands[i].type == CUI_DRAW_TEXT) {
                cui_draw_command c = draw.commands[i];
                unsigned family = c.text_style.family == 7            ? 1
                                  : c.text_style.family == UINT32_MAX ? 2
                                                                      : 0;
                assert(c.bounds.w == p.family_width[family] * 3 && c.font_size == 14 &&
                       c.bounds.y > previous_y);
                if (found < 2)
                    assert(c.text_style.family == (found == 0 ? first.family : second.family));
                else
                    assert(c.text_style.family == 0);
                previous_y = c.bounds.y;
                ++found;
            }
        assert(found == 3 && cui_last_error(ui) == CUI_OK);
    }
    assert(p.calls[0] && p.calls[1] && p.calls[2]);
    cui_destroy(ui);
    /* Hosts with only the legacy callback retain draw family metadata while
     * choosing their own fallback measurement. */
    ui = make();
    begin(ui);
    cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 0, a);
    cui_draw_list draw = cui_end_frame(ui);
    bool found = false;
    for (size_t i = 0; i < draw.count; ++i)
        if (draw.commands[i].type == CUI_DRAW_TEXT) {
            assert(draw.commands[i].text_style.family == 7);
            found = true;
        }
    assert(found);
    cui_destroy(ui);
}
static void test_styled_text_pipeline(void) {
    float scale = 1;
    cui_context *ui = cui_create((cui_config){
        .width = 300, .height = 200, .measure_styled = styled_measure, .measure_user = &scale});
    assert(ui);
    cui_text_style bold = {.weight = CUI_TEXT_WEIGHT_BOLD};
    cui_text_style mono = {.monospace = true, .italic = true};
    assert(cui_measure_text_ex(ui, cui_string("abc"), 14, bold).width == 57);
    assert(cui_measure_text_ex(ui, cui_string("abc"), 14, mono).width == 57);
    assert(cui_measure_text(ui, cui_string("abc"), 14).width == 30);
    assert(cui_measure_text_ex(ui, cui_string("abc"), 14,
                               (cui_text_style){.weight = (cui_text_weight)99})
               .width == 0);
    assert(cui_begin_frame(ui, 300, 200, .016f));
    cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 30, bold);
    cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 0, mono);
    cui_text(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255});
    cui_draw_list draw = cui_end_frame(ui);
    size_t seen = 0;
    for (size_t i = 0; i < draw.count; i++)
        if (draw.commands[i].type == CUI_DRAW_TEXT) {
            cui_draw_command c = draw.commands[i];
            if (seen == 0)
                assert(c.text_style.weight == CUI_TEXT_WEIGHT_BOLD && c.bounds.w == 57 &&
                       c.bounds.y > 0);
            else if (seen == 1)
                assert(c.text_style.monospace && c.text_style.italic && c.bounds.w == 57);
            else
                assert(c.text_style.weight == CUI_TEXT_WEIGHT_NORMAL && !c.text_style.italic &&
                       !c.text_style.monospace && c.bounds.w == 30);
            seen++;
        }
    assert(seen == 3 && cui_last_error(ui) == CUI_OK);
    scale = 2;
    cui_text_metrics_changed(ui);
    assert(cui_begin_frame(ui, 300, 200, .016f));
    cui_text_ex(ui, cui_string("abc"), 14, (cui_color){1, 2, 3, 255}, 0, bold);
    draw = cui_end_frame(ui);
    bool doubled = false;
    for (size_t i = 0; i < draw.count; i++)
        doubled |= draw.commands[i].type == CUI_DRAW_TEXT && draw.commands[i].bounds.w == 114;
    assert(doubled && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void queue(cui_context *ui, cui_event_type type, float x, float y, cui_key key,
                  unsigned mods) {
    assert(cui_queue_event(
        ui, (cui_event){.type = type, .x = x, .y = y, .key = key, .modifiers = mods}));
}
static void scope_event_scene(cui_context *ui, bool check) {
    assert(cui_begin_focus_scope(ui, 900, false));
    assert(cui_begin_focus_scope(ui, 901, false));
    if (check) {
        assert(cui_event_within_scope(ui, 0, 900));
        assert(cui_event_within_scope(ui, 0, 901));
        assert(cui_event_hit_within_scope(ui, 0, 901));
        assert(!cui_event_within_scope(ui, 0, 999));
        assert(!cui_event_within_scope(ui, 1, 900));
        assert(!cui_event_consumed(ui, 0));
    }
    control(ui, 1, false);
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    assert(cui_begin_focus_scope(ui, 902, false));
    if (check)
        assert(!cui_event_within_scope(ui, 0, 902));
    control(ui, 2, false);
    cui_end_focus_scope(ui);
}
static void test_event_scope(void) {
    cui_context *ui = make();
    begin(ui);
    scope_event_scene(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    assert(!cui_event_within_scope(ui, 0, 900)); /* Not yet submitted. */
    scope_event_scene(ui, true);
    cui_end_frame(ui);
    assert(!cui_event_within_scope(ui, 0, 900));
    cui_destroy(ui);
}

static void test_discard_previous_scope_input(void) {
    cui_context *ui = make();
    begin(ui);
    scope_event_scene(ui, false);
    cui_end_frame(ui);
    cui_rect sibling = cui_bounds(ui, 2);
    assert(sibling.w > 0 && sibling.h > 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, sibling.x + 10, sibling.y + 10, 0, 0);

    begin(ui);
    assert(cui_event_activation(ui, 1) == 1 && cui_pressed(ui, 2));
    assert(!cui_discard_previous_scope_input(ui, 900));
    assert(cui_begin_focus_scope(ui, 900, false));
    assert(!cui_discard_previous_scope_input(ui, 902));
    assert(cui_discard_previous_scope_input(ui, 900));
    assert(!cui_discard_previous_scope_input(ui, 900));
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1));
    assert(cui_event_target(ui, 1) == 1 && cui_event_activation(ui, 1) == 0);
    assert(!cui_event_consumed(ui, 2) && cui_event_target(ui, 2) == 2);
    assert(cui_focused(ui) == 2 && cui_pressed(ui, 2));
    assert(cui_begin_focus_scope(ui, 901, false));
    assert(!control(ui, 1, false).activated);
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    assert(cui_begin_focus_scope(ui, 902, false));
    assert(control(ui, 2, false).pressed);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);

    queue(ui, CUI_EVENT_POINTER_UP, sibling.x + 10, sibling.y + 10, 0, 0);
    begin(ui);
    assert(cui_begin_focus_scope(ui, 902, false));
    assert(control(ui, 2, false).activated);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);

    begin(ui);
    scope_event_scene(ui, false);
    cui_end_frame(ui);
    cui_focus(ui, 1);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ESCAPE, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 901);
    assert(cui_begin_focus_scope(ui, 900, false));
    assert(cui_discard_previous_scope_input(ui, 900));
    assert(cui_event_consumed(ui, 0) && cui_event_target(ui, 0) == 901);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_scroll_gesture_metadata(void) {
    cui_context *ui = make();
    for (unsigned phase = CUI_SCROLL_PHASE_STARTED; phase <= CUI_SCROLL_PHASE_CANCELLED; ++phase)
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .scroll_precise = true,
                                               .scroll_phase = (cui_scroll_phase)phase}));
    begin(ui);
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 4);
    for (size_t i = 0; i < count; ++i)
        assert(events[i].scroll_precise && events[i].scroll_phase == (cui_scroll_phase)(i + 1) &&
               events[i].dx == 0 && events[i].dy == 0);
    cui_begin_box(ui, 1, (cui_box){.width = 100, .height = 40});
    cui_interact(ui, 1, CUI_ROLE_GROUP, cui_string("Gallery"), false, false, 0);
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_REGION));
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_RADIOGROUP));
    assert(!cui_set_semantic_role(ui, 1, (cui_role)(CUI_ROLE_SPINBUTTON + 1)));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_semantics(ui, &count)[0].role == CUI_ROLE_RADIOGROUP && count == 1);
    cui_destroy(ui);
}
static void test_activation_cancellation(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    /* Cancel the second of two clicks without erasing the first. */
    for (unsigned i = 0; i < 2; ++i) {
        queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
        queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    }
    begin(ui);
    assert(!cui_cancel_event_activation(ui, 0));
    assert(!cui_cancel_event_activation(ui, 4));
    assert(cui_cancel_event_activation(ui, 3));
    assert(!cui_cancel_event_activation(ui, 3));
    assert(cui_event_target(ui, 3) == 1 && !cui_event_activation(ui, 3));
    assert(cui_event_activation(ui, 1) == 1);
    assert(control(ui, 1, false).activated);
    assert(!cui_cancel_event_activation(ui, 1));
    cui_end_frame(ui);
    assert(!cui_pressed(ui, 1));
    assert(!cui_cancel_event_activation(ui, 1));
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(cui_cancel_event_activation(ui, 1));
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(cui_cancel_event_activation(ui, 0));
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 1 && !cui_pressed(ui, 1));
    cui_destroy(ui);
}
static void test_input(void) {
    cui_context *ui = make();
    cui_id a = cui_id_from(ui, "a"), b = cui_id_from(ui, "b");
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(!control(ui, a, false).activated);
    control(ui, b, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_MOVE, 50, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 50, 10, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == a);
    assert(cui_event_target(ui, 1) == a);
    assert(cui_event_target(ui, 2) == a);
    assert(cui_event_activation(ui, 0) == 0);
    assert(cui_event_activation(ui, 1) == 0);
    assert(cui_event_activation(ui, 2) == a);
    assert(cui_event_activation(ui, 3) == 0);
    assert(!control(ui, b, false).activated);
    assert(control(ui, a, false).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == a);
    /* Event order uses previous regions, even after controls were reordered. */
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_CANCEL, 0, 0, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(!control(ui, b, false).activated);
    assert(!control(ui, a, false).activated);
    cui_end_frame(ui);
    cui_focus(ui, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(control(ui, b, false).activated);
    control(ui, a, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == b);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, CUI_MOD_SHIFT);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_SPACE, 0);
    queue(ui, CUI_EVENT_KEY_UP, 0, 0, CUI_KEY_SPACE, 0);
    begin(ui);
    control(ui, b, false);
    assert(control(ui, a, false).activated);
    assert(cui_event_activation(ui, 2) == a); /* Released Space, after Tab. */
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    control(ui, b, false);
    assert(!control(ui, a, true).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 0);
    cui_focus(ui, b);
    begin(ui);
    control(ui, a, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    assert(control(ui, a, false).pressed);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 250, 180, 0, 0);
    begin(ui);
    assert(!control(ui, a, false).activated);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_strings_and_draw(void) {
    cui_context *ui = make();
    begin(ui);
    char text[] = "copied text", name[] = "copied name";
    cui_id id = cui_id_from(ui, "clip");
    cui_begin_box(ui, id,
                  (cui_box){.width = 100,
                            .height = 50,
                            .clip = true,
                            .background = {1, 2, 3, 255},
                            .border = {4, 5, 6, 255},
                            .border_width = 2,
                            .radius = 3});
    cui_text(ui, cui_string(text), 12, (cui_color){255, 255, 255, 255});
    cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string(name), false, false, 0);
    cui_update_semantic(ui, id, true, 42);
    memset(text, 'x', sizeof(text) - 1);
    memset(name, 'y', sizeof(name) - 1);
    cui_end_box(ui);
    cui_draw_list dl = cui_end_frame(ui);
    bool txt = false, border = false, push = false, pop = false;
    for (size_t i = 0; i < dl.count; i++) {
        const cui_draw_command *d = &dl.commands[i];
        if (d->type == CUI_DRAW_TEXT) {
            assert(d->text.length == 11);
            assert(!memcmp(d->text.data, "copied text", 11));
            txt = true;
        }
        if (d->type == CUI_DRAW_BORDER) {
            border = true;
            assert(d->stroke == 2);
        }
        push |= d->type == CUI_DRAW_CLIP_PUSH;
        pop |= d->type == CUI_DRAW_CLIP_POP;
    }
    assert(txt && border && push && pop);
    size_t n;
    const cui_semantic *s = cui_semantics(ui, &n);
    assert(n == 1);
    assert(!memcmp(s[0].name.data, "copied name", 11));
    assert(s[0].checked && s[0].value == 42);
    assert(s[0].bounds.w == 100);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_contexts_errors(void) {
    cui_context *a = make(), *b = make();
    begin(a);
    cui_id id = cui_id_from(a, "same");
    control(a, id, false);
    begin(b);
    control(b, id, false);
    cui_end_frame(a);
    cui_end_frame(b);
    assert(cui_bounds(a, id).w == 100 && cui_bounds(b, id).w == 100);
    begin(a);
    assert(!cui_begin_frame(a, 300, 200, 0));
    assert(cui_last_error(a) == CUI_ERROR_LIFECYCLE);
    cui_clear_error(a);
    control(a, id, false);
    control(a, id, false);
    cui_end_frame(a);
    assert(cui_last_error(a) == CUI_ERROR_DUPLICATE_ID);
    cui_clear_error(a);
    begin(a);
    cui_id plain = cui_id_from(a, "x");
    assert(cui_push_id(a, "scope"));
    assert(cui_id_from(a, "x") != plain);
    cui_pop_id(a);
    assert(cui_id_from(a, "x") == plain);
    cui_end_frame(a);
    assert(cui_last_error(a) == CUI_OK);
    cui_end_frame(a);
    assert(cui_last_error(a) == CUI_ERROR_LIFECYCLE);
    cui_destroy(a);
    cui_destroy(b);
    cui_context *small =
        cui_create((cui_config){.max_elements = 1, .max_commands = 1, .frame_bytes = 4});
    assert(small);
    begin(small);
    cui_begin_box(small, 1, (cui_box){.width = 50, .height = 30});
    cui_text(small, cui_string("too long"), 12, (cui_color){0});
    cui_end_box(small);
    cui_end_frame(small);
    assert(cui_last_error(small) == CUI_ERROR_CAPACITY);
    cui_destroy(small);
    small = make();
    for (size_t i = 0; i < 256; i++)
        assert(cui_queue_event(small, (cui_event){0}));
    assert(!cui_queue_event(small, (cui_event){0}));
    assert(cui_last_error(small) == CUI_ERROR_CAPACITY);
    cui_destroy(small);
}

static void test_semantic_text_value(void) {
    cui_context *ui = make();
    begin(ui);
    char value[] = "午後";
    control(ui, 1, false);
    assert(cui_set_semantic_text_value_v1(ui, 1, cui_string(value)));
    memset(value, 'x', sizeof value - 1);
    assert(!cui_semantic_text_value_v1(ui, 0).length);
    assert(!cui_set_semantic_text_value_v1(ui, 1, (cui_str){"a\0b", 3}));
    assert(!cui_set_semantic_text_value_v1(ui, 99, cui_string("missing")));
    control(ui, 2, false);
    assert(cui_set_semantic_text_value_v1(ui, 2, cui_string("clear me")));
    cui_set_semantic_details(ui, 2, (cui_semantic_details){.secret = true});
    assert(!cui_set_semantic_text_value_v1(ui, 2, cui_string("blocked")));
    cui_set_semantic_details(ui, 2, (cui_semantic_details){0});
    control(ui, 3, false);
    assert(cui_set_semantic_text_value_v1(ui, 3, cui_string("clear me")));
    assert(cui_set_semantic_text_value_v1(ui, 3, (cui_str){0}));
    cui_end_frame(ui);
    cui_str actual = cui_semantic_text_value_v1(ui, 0);
    assert(actual.length == sizeof value - 1 && !strcmp(actual.data, "午後"));
    for (size_t i = 1; i <= 3; ++i)
        assert(!cui_semantic_text_value_v1(ui, i).length);

    begin(ui);
    control(ui, 2, false);
    assert(cui_set_semantic_text_value_v1(ui, 2, cui_string("new")));
    cui_interact(ui, 4, CUI_ROLE_TEXTBOX, cui_string("measured"), false, false, 0);
    assert(cui_set_semantic_text_value_v1(ui, 4, cui_string("discarded")));
    cui_begin_box(ui, 4, (cui_box){.layout_only = true});
    cui_end_box(ui);
    control(ui, 1, true);
    cui_end_frame(ui);
    assert(!strcmp(cui_semantic_text_value_v1(ui, 0).data, "new"));
    assert(!cui_semantic_text_value_v1(ui, 1).length);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    assert(count == 2 && semantics[1].id == 1);

    begin(ui);
    control(ui, 1, false);
    assert(cui_set_semantic_text_value_v1(ui, 1, cui_string("unpublished")));
    char overflow[2048];
    assert(!cui_set_semantic_text_value_v1(ui, 1, (cui_str){overflow, sizeof overflow}));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    assert(!cui_semantic_text_value_v1(ui, 0).length);
    cui_destroy(ui);

    ui = cui_create((cui_config){.width = 300, .height = 200, .resource_bytes = 1});
    assert(ui);
    begin(ui);
    control(ui, 1, false);
    assert(cui_set_semantic_text_value_v1(ui, 1, (cui_str){0}));
    assert(!cui_set_semantic_text_value_v1(ui, 1, cui_string("no index budget")));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    assert(!cui_semantic_text_value_v1(ui, 0).length);
    cui_destroy(ui);
}

static void test_clipped_hit_and_arena(void) {
    cui_context *ui = make();
    cui_id outer = cui_id_from(ui, "outer"), child = cui_id_from(ui, "child");
    begin(ui);
    cui_begin_box(ui, outer, (cui_box){.width = 50, .height = 20, .clip = true});
    control(ui, child, false);
    cui_end_box(ui);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 75, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 75, 10, 0, 0);
    begin(ui);
    cui_begin_box(ui, outer, (cui_box){.width = 50, .height = 20, .clip = true});
    assert(!control(ui, child, false).activated);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_event_target(ui, 0) == 0);
    cui_destroy(ui);
    ui = cui_create((cui_config){.max_elements = 10, .max_commands = 20, .frame_bytes = 4});
    assert(ui);
    begin(ui);
    cui_text(ui, cui_string("1234"), 10, (cui_color){0});
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
    ui = cui_create((cui_config){.max_elements = 10, .max_commands = 1});
    assert(ui);
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    assert(cui_end_frame(ui).count == 0);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
    ui = make();
    begin(ui);
    for (size_t i = 0; i < 258; i++)
        cui_begin_box(ui, (cui_id)(i + 1), (cui_box){.width = 10, .height = 10});
    for (size_t i = 0; i < 258; i++)
        cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_creation_overflow(void) {
    assert(!cui_create((cui_config){.max_elements = 1000001}));
    assert(!cui_create((cui_config){.max_elements = SIZE_MAX}));
    assert(!cui_create((cui_config){.max_commands = SIZE_MAX}));
    assert(!cui_create((cui_config){.frame_bytes = SIZE_MAX}));
    /* Rejected configurations must leave an existing Clay context usable. */
    cui_context *ui = make();
    begin(ui);
    assert(!cui_create((cui_config){.max_elements = SIZE_MAX}));
    control(ui, 1, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_numeric_id_text_domains(void) {
    cui_context *ui = make();
    for (size_t frame = 0; frame < 3; frame++) {
        begin(ui);
        for (cui_id id = 1; id <= 8; id++) {
            cui_begin_box(ui, id, (cui_box){.width = 100, .height = 20});
            if ((id % 2) == 0) {
                cui_begin_box(ui, 100 + id, (cui_box){.width = 10, .height = 10});
                cui_end_box(ui);
            }
            cui_text(ui, cui_string("OFF"), 10, (cui_color){0, 0, 0, 255});
            cui_interact(ui, id, CUI_ROLE_SWITCH, cui_string("switch"), false, false, 0);
            cui_end_box(ui);
        }
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
}

static void modal_frame(cui_context *ui, bool nested) {
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 100, true));
    control(ui, 2, false);
    control(ui, 3, false);
    if (nested) {
        assert(cui_begin_focus_scope(ui, 200, true));
        control(ui, 4, false);
        cui_end_focus_scope(ui);
    }
    cui_end_focus_scope(ui);
    control(ui, 5, false);
}
static void test_focus_scopes(void) {
    cui_context *ui = make();
    begin(ui);
    modal_frame(ui, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 2);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, CUI_MOD_SHIFT);
    begin(ui);
    modal_frame(ui, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 3);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ESCAPE, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 100);
    assert(cui_event_target(ui, 1) == 0);
    assert(cui_event_target(ui, 2) == 100);
    assert(!control(ui, 1, false).activated);
    assert(cui_begin_focus_scope(ui, 100, true));
    control(ui, 2, false);
    control(ui, 3, false);
    cui_end_focus_scope(ui);
    control(ui, 5, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 3);
    begin(ui);
    modal_frame(ui, true);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 4);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ESCAPE, 0);
    begin(ui);
    assert(cui_event_target(ui, 1) == 200);
    modal_frame(ui, true);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 4);
    begin(ui);
    assert(cui_focus_restore(ui, 1));
    control(ui, 1, false);
    control(ui, 5, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 1);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    control(ui, 1, false);
    control(ui, 5, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 5);
    begin(ui);
    assert(cui_focus_restore(ui, 1));
    control(ui, 1, true);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 0);
    begin(ui);
    assert(!cui_focus_restore(ui, 1));
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 300, false));
    control(ui, 2, false);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    cui_focus(ui, 2);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ESCAPE, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 300);
    control(ui, 1, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 0);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void portal_frame(cui_context *ui, bool *high, bool *low, bool *back) {
    cui_begin_box(ui, 90, (cui_box){.width = 40, .height = 40, .clip = true});
    /* Submit highest first: hit testing must follow paint layer, not source order. */
    cui_begin_portal(ui, 91, (cui_box){.background = {255, 0, 0, 255}}, (cui_rect){80, 70, 100, 30},
                     20);
    *high = cui_interact(ui, 91, CUI_ROLE_BUTTON, cui_string("high"), false, false, 0).activated;
    cui_end_box(ui);
    cui_begin_portal(ui, 92, (cui_box){.background = {0, 255, 0, 255}}, (cui_rect){80, 70, 100, 30},
                     10);
    *low = cui_interact(ui, 92, CUI_ROLE_BUTTON, cui_string("low"), false, false, 0).activated;
    cui_end_box(ui);
    cui_end_box(ui);
    cui_begin_portal(ui, 93, (cui_box){.background = {0, 0, 255, 255}}, (cui_rect){80, 70, 100, 30},
                     1);
    *back = cui_interact(ui, 93, CUI_ROLE_BUTTON, cui_string("back"), false, false, 0).activated;
    cui_end_box(ui);
}
static void test_portals(void) {
    cui_context *ui = make();
    bool high, low, back;
    begin(ui);
    portal_frame(ui, &high, &low, &back);
    cui_draw_list list = cui_end_frame(ui);
    int red = -1, green = -1, blue = -1;
    for (size_t i = 0; i < list.count; i++) {
        cui_draw_command c = list.commands[i];
        if (c.type != CUI_DRAW_RECT || c.bounds.w != 100)
            continue;
        assert(c.bounds.x == 80 && c.bounds.y == 70 && c.bounds.h == 30);
        if (c.color.r == 255)
            red = (int)i;
        if (c.color.g == 255)
            green = (int)i;
        if (c.color.b == 255)
            blue = (int)i;
    }
    assert(blue >= 0 && green > blue && red > green);
    queue(ui, CUI_EVENT_POINTER_DOWN, 90, 80, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 90, 80, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 91);
    assert(cui_hovered(ui, 91));
    assert(!cui_hovered(ui, 92));
    assert(!cui_hovered(ui, 93));
    portal_frame(ui, &high, &low, &back);
    cui_end_frame(ui);
    assert(high && !low && !back);
    assert(cui_last_error(ui) == CUI_OK);
    begin(ui);
    cui_begin_portal(ui, 100, (cui_box){0}, (cui_rect){0, 0, -1, 10}, 1);
    cui_text(ui, cui_string("suppressed"), 12, (cui_color){0});
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_ERROR_LAYOUT);
    cui_destroy(ui);
}
static void test_semantic_details_and_roving(void) {
    cui_context *ui = make();
    begin(ui);
    cui_begin_box(ui, 90, (cui_box){.width = 200, .height = 200});
    cui_interact(ui, 90, CUI_ROLE_GROUP, cui_string("group"), false, false, 0);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_set_tab_stop(ui, 1, false);
    char description[] = "description";
    cui_set_semantic_details(ui, 2,
                             (cui_semantic_details){.expanded = true,
                                                    .selected = true,
                                                    .multiselectable = true,
                                                    .orientation = CUI_ORIENTATION_VERTICAL,
                                                    .controls = 20,
                                                    .parent = 90,
                                                    .description = cui_string(description)});
    memset(description, 'X', sizeof(description) - 1);
    cui_end_box(ui);
    cui_end_frame(ui);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 3 && nodes[1].tab_index == -1);
    assert(nodes[2].details.expanded && nodes[2].details.selected);
    assert(nodes[2].details.multiselectable &&
           nodes[2].details.orientation == CUI_ORIENTATION_VERTICAL);
    assert(nodes[2].details.controls == 20 && nodes[2].details.parent == 90);
    assert(nodes[2].details.description.length == 11);
    assert(memcmp(nodes[2].details.description.data, "description", 11) == 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 2);
    control(ui, 1, false);
    cui_set_tab_stop(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    /* A roving item remains pointer focusable. */
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    assert(cui_focused(ui) == 1);
    control(ui, 1, false);
    cui_set_tab_stop(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_scope_dismissal(void) {
    cui_context *ui = make();
    begin(ui);
    modal_frame(ui, true);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 4);
    begin(ui);
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 100, true));
    control(ui, 2, false);
    assert(cui_begin_focus_scope(ui, 200, true));
    /* Register behavior, then dismiss before painting the closed popup. */
    cui_interact(ui, 4, CUI_ROLE_BUTTON, cui_string("popup item"), false, false, 0);
    assert(cui_dismiss_focus_scope(ui, 200, 2));
    assert(!cui_dismiss_focus_scope(ui, 200, 2));
    cui_interact(ui, 40, CUI_ROLE_BUTTON, cui_string("suppressed"), false, false, 0);
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 2);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 2 && nodes[0].id == 1 && nodes[1].id == 2);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ESCAPE, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 100);
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 100, true));
    cui_interact(ui, 2, CUI_ROLE_BUTTON, cui_string("popup item"), false, false, 0);
    assert(cui_dismiss_focus_scope(ui, 100, 1));
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 1);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_scope_dismissal_text_values(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    assert(cui_set_semantic_text_value_v1(ui, 1, cui_string("Before")));
    assert(cui_begin_focus_scope(ui, 100, true));
    control(ui, 2, false);
    assert(cui_set_semantic_text_value_v1(ui, 2, cui_string("Closed")));
    cui_end_focus_scope(ui);
    control(ui, 3, false);
    assert(cui_set_semantic_text_value_v1(ui, 3, cui_string("Kept")));
    control(ui, 4, false);
    assert(cui_dismiss_focus_scope(ui, 100, 0));
    cui_end_frame(ui);

    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 3 && nodes[0].id == 1 && nodes[1].id == 3 && nodes[2].id == 4);
    cui_str first = cui_semantic_text_value_v1(ui, 0);
    cui_str kept = cui_semantic_text_value_v1(ui, 1);
    assert(first.length == 6 && !memcmp(first.data, "Before", 6));
    assert(kept.length == 4 && !memcmp(kept.data, "Kept", 4));
    assert(!cui_semantic_text_value_v1(ui, 2).length);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_invalid_portal_at_depth_limit(void) {
    cui_context *ui = cui_create(
        (cui_config){.width = 200, .height = 200, .max_elements = 512, .max_commands = 1024});
    assert(ui && cui_begin_frame(ui, 200, 200, .016f));
    for (cui_id id = 1; id <= 256; id++)
        cui_begin_box(ui, id, (cui_box){.width = 200, .height = 200});
    cui_begin_portal(ui, 300, (cui_box){0}, (cui_rect){0, 0, -1, 10}, 1);
    cui_end_box(ui);
    cui_text(ui, cui_string("retained parent"), 12, (cui_color){255, 255, 255, 255});
    for (size_t i = 0; i < 256; i++)
        cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    bool retained = false;
    for (size_t i = 0; i < list.count; i++)
        if (list.commands[i].type == CUI_DRAW_TEXT && list.commands[i].text.length == 15)
            retained = true;
    assert(retained && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
}

static const cui_str literal_initializer = CUI_STR("a\0b");
static void test_padding_and_literal(void) {
    cui_str expression = (cui_str)CUI_STR("hello");
    assert(literal_initializer.length == 3 && literal_initializer.data[2] == 'b');
    assert(expression.length == 5 && memcmp(expression.data, "hello", 5) == 0);
    cui_context *ui = make();
    for (int custom = 0; custom < 2; custom++) {
        begin(ui);
        cui_begin_box(
            ui, 10,
            (cui_box){.padding = 9, .custom_padding = custom, .padding_edges = {0, 7, 3, 11}});
        cui_begin_box(ui, 11, (cui_box){.width = 20, .height = 10});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        cui_rect parent = cui_bounds(ui, 10), child = cui_bounds(ui, 11);
        assert(child.x == (custom ? 0 : 9) && child.y == (custom ? 3 : 9));
        assert(parent.w == (custom ? 27 : 38) && parent.h == (custom ? 24 : 28));
        assert(cui_last_error(ui) == CUI_OK);
    }
    begin(ui);
    cui_begin_box(ui, 10,
                  (cui_box){.custom_padding = true, .padding_edges = {-1, NAN, INFINITY, 0}});
    cui_begin_box(ui, 11, (cui_box){.width = 20, .height = 10});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
    cui_rect parent = cui_bounds(ui, 10);
    assert(parent.w == 20 && parent.h == 10);
    cui_destroy(ui);
}

static void test_percentage_size_after_gutters(void) {
    cui_context *ui = make();
    /* Cross the gap and padding thresholds independently, then reopen. */
    const float sizes[] = {100, 26.5f, 26, 22, 20, 12, 26, 100};
    for (int row = 0; row < 2; row++) {
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            const float size = sizes[i];
            begin(ui);
            cui_begin_box(ui, 10,
                          (cui_box){.width = size,
                                    .height = size,
                                    .row = row,
                                    .gap = 6,
                                    .custom_padding = true,
                                    .padding_edges = {12, 8, 12, 8}});
            cui_begin_box(
                ui, 11,
                (cui_box){
                    .width = .5f, .height = .5f, .width_percent = true, .height_percent = true});
            cui_begin_box(
                ui, 12,
                (cui_box){.width = 1, .height = 1, .width_percent = true, .height_percent = true});
            cui_end_box(ui);
            cui_end_box(ui);
            cui_begin_box(ui, 13, (cui_box){.width = 5, .height = 5});
            cui_end_box(ui);
            cui_end_box(ui);
            cui_end_frame(ui);

            const float main = fmaxf(0, size - 26) * .5f;
            const float cross = fmaxf(0, size - 20) * .5f;
            const cui_rect pane = cui_bounds(ui, 11), nested = cui_bounds(ui, 12);
            const cui_rect sibling = cui_bounds(ui, 13);
            assert(cui_last_error(ui) == CUI_OK);
            assert(pane.w == (row ? main : cross) && pane.h == (row ? cross : main));
            assert(nested.w == pane.w && nested.h == pane.h);
            assert(sibling.x == (row ? 18 + main : 12) && sibling.y == (row ? 12 : 18 + main));
        }
    }
    cui_destroy(ui);
}

static void test_child_alignment(void) {
    cui_context *ui = make();
    begin(ui);
    cui_begin_box(ui, 10, (cui_box){.width = 300, .height = 200, .row = true});
    for (unsigned i = 0; i < 3; i++) {
        cui_begin_box(
            ui, 20 + i,
            (cui_box){
                .width = 100, .height = 40, .align_x = (cui_align)i, .align_y = (cui_align)i});
        cui_begin_box(ui, 30 + i, (cui_box){.width = 20, .height = 10});
        cui_end_box(ui);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    cui_end_frame(ui);
    cui_rect start = cui_bounds(ui, 30), center = cui_bounds(ui, 31), end = cui_bounds(ui, 32);
    assert(start.x == 0 && start.y == 0);
    assert(center.x == 140 && center.y == 15);
    assert(end.x == 280 && end.y == 30);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_menu_check_radio_roles(void) {
    cui_context *ui = make();
    begin(ui);
    cui_interact(ui, 10, CUI_ROLE_MENU, cui_string("menu"), false, false, 0);
    cui_interact(ui, 11, CUI_ROLE_MENUITEMCHECKBOX, cui_string("check"), false, true, 0);
    cui_interact(ui, 12, CUI_ROLE_MENUITEMRADIO, cui_string("radio"), false, true, 0);
    cui_interact(ui, 13, CUI_ROLE_MENUITEMCHECKBOX, cui_string("disabled"), true, false, 0);
    cui_end_frame(ui);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    assert(count == 4 && nodes[1].checked && nodes[2].checked && nodes[3].disabled);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 11);
    cui_interact(ui, 11, CUI_ROLE_MENUITEMCHECKBOX, cui_string("check"), false, true, 0);
    cui_interact(ui, 12, CUI_ROLE_MENUITEMRADIO, cui_string("radio"), false, true, 0);
    cui_interact(ui, 13, CUI_ROLE_MENUITEMCHECKBOX, cui_string("disabled"), true, false, 0);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 12);
    cui_end_frame(ui);
    cui_destroy(ui);
}

static void test_secondary_pointer(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    cui_focus(ui, 2);
    for (unsigned button = CUI_POINTER_SECONDARY; button <= CUI_POINTER_MIDDLE; ++button) {
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .x = 10,
                                               .y = 10,
                                               .pointer_button = (cui_pointer_button)button}));
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                               .x = 10,
                                               .y = 10,
                                               .pointer_button = (cui_pointer_button)button}));
        begin(ui);
        assert(cui_focused(ui) == 2);
        assert(cui_event_target(ui, 0) == 1 && cui_event_target(ui, 1) == 1);
        assert(!cui_event_activation(ui, 0) && !cui_event_activation(ui, 1));
        cui_interaction first = control(ui, 1, false);
        assert(!first.activated && !first.pressed);
        control(ui, 2, false);
        cui_end_frame(ui);
    }
    cui_rect second_bounds = cui_bounds(ui, 2);
    /* Secondary release cannot terminate an in-progress primary drag. */
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = second_bounds.x + 10,
                                           .y = second_bounds.y + 10,
                                           .pointer_button = CUI_POINTER_SECONDARY}));
    queue(ui, CUI_EVENT_POINTER_MOVE, 20, 10, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 1) == 2 && cui_event_target(ui, 2) == 1);
    assert(control(ui, 1, false).pressed);
    control(ui, 2, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 20, 10, 0, 0);
    begin(ui);
    assert(control(ui, 1, false).activated);
    control(ui, 2, false);
    cui_end_frame(ui);
    cui_destroy(ui);
}

static void offset_scene(cui_context *ui) {
    cui_begin_box(
        ui, 10,
        (cui_box){.width = 80, .height = 50, .clip = true, .offset_x = -10, .offset_y = -15});
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_box(ui);
}
static void test_clipped_child_translation(void) {
    cui_context *ui = make();
    begin(ui);
    offset_scene(ui);
    cui_draw_list list = cui_end_frame(ui);
    cui_rect first = cui_bounds(ui, 1), second = cui_bounds(ui, 2);
    assert(first.x == -10 && first.y == -15 && second.x == -10 && second.y == 15);
    bool clip = false, painted = false;
    for (size_t i = 0; i < list.count; ++i) {
        if (list.commands[i].type == CUI_DRAW_CLIP_PUSH) {
            clip = true;
            assert(list.commands[i].bounds.w == 80 && list.commands[i].bounds.h == 50);
        }
        if (list.commands[i].type == CUI_DRAW_RECT && list.commands[i].bounds.y == -15)
            painted = true;
    }
    assert(clip && painted);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 25, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 2);
    offset_scene(ui);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_CANCEL, 0, 0, 0, 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, 85, 25, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 1) ==
           0); /* Shifted child exists beyond viewport, hit is clipped. */
    offset_scene(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_pointer_scope_guard(void) {
    cui_context *ui = make();
    assert(!cui_pointer_scope_allowed(ui, 0));
    begin(ui);
    assert(cui_pointer_scope_allowed(ui, 500));
    assert(cui_begin_focus_scope(ui, 100, true));
    assert(cui_pointer_scope_allowed(ui, 500));
    assert(cui_begin_focus_scope(ui, 200, false));
    assert(cui_pointer_scope_allowed(ui, 500));
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    assert(!cui_pointer_scope_allowed(ui, 500));
    cui_end_frame(ui);
    begin(ui);
    assert(!cui_pointer_scope_allowed(ui, 500));
    assert(cui_pointer_scope_allowed(ui, 100));
    assert(cui_begin_focus_scope(ui, 100, true));
    assert(cui_pointer_scope_allowed(ui, 500));
    assert(cui_begin_focus_scope(ui, 300, true));
    cui_end_focus_scope(ui);
    assert(!cui_pointer_scope_allowed(ui, 500));
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    begin(ui);
    assert(!cui_pointer_scope_allowed(ui, 100));
    assert(cui_pointer_scope_allowed(ui, 300));
    assert(cui_begin_focus_scope(ui, 300, true));
    assert(cui_pointer_scope_allowed(ui, 500));
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    cui_destroy(ui);
}

static void scroll_regions(cui_context *ui, float inner_scroll, bool portal) {
    cui_begin_box(ui, 10, (cui_box){.width = 200, .height = 160, .clip = true});
    cui_interact(ui, 10, CUI_ROLE_GROUP, cui_string("Outer"), false, false, 0);
    cui_set_semantic_details(
        ui, 10, (cui_semantic_details){.scrollable = true, .scroll_y = 50, .scroll_max_y = 300});
    assert(cui_begin_focus_scope(ui, 920, false));
    cui_begin_box(ui, 20, (cui_box){.width = 100, .height = 80, .clip = true});
    cui_interact(ui, 20, CUI_ROLE_GROUP, cui_string("Inner"), false, false, 0);
    cui_set_semantic_details(
        ui, 20,
        (cui_semantic_details){.scrollable = true, .scroll_y = inner_scroll, .scroll_max_y = 100});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    if (portal) {
        cui_begin_portal(ui, 30, (cui_box){0}, (cui_rect){0, 0, 100, 80}, 4);
        cui_interact(ui, 30, CUI_ROLE_BUTTON, cui_string("Popup"), false, false, 0);
        cui_end_box(ui);
    }
}
static void wheel(cui_context *ui, float x, float y, float dy) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = x, .y = y, .dy = dy}));
}
static void test_nested_wheel_routing(void) {
    cui_context *ui = make();
    begin(ui);
    scroll_regions(ui, 0, false);
    cui_end_frame(ui);
    wheel(ui, 20, 20, 1); /* Inner is already at its start: bubble upward. */
    wheel(ui, 20, 20, -1);
    wheel(ui, 120, 100, -1);
    wheel(ui, 250, 100, -1);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10 && cui_event_target(ui, 1) == 20);
    assert(cui_event_target(ui, 2) == 10 && !cui_event_target(ui, 3));
    scroll_regions(ui, 100, false);
    assert(cui_event_hit_within_scope(ui, 0, 920));
    assert(!cui_event_within_scope(ui, 0, 920));
    assert(!cui_event_hit_within_scope(ui, 2, 920));
    assert(!cui_event_hit_within_scope(ui, 3, 920));
    assert(!cui_defer_scroll_event(ui, 1, 999));
    assert(cui_defer_scroll_event(ui, 1, 20));
    assert(cui_event_target(ui, 1) == 10);
    assert(cui_event_hit_within_scope(ui, 1, 920));
    assert(!cui_defer_scroll_event(ui, 1, 20));
    assert(!cui_defer_scroll_event(ui, 1, 10));
    cui_end_frame(ui);
    wheel(ui, 20, 20, -1); /* Inner is at its end. */
    wheel(ui, 20, 20, 1);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10 && cui_event_target(ui, 1) == 20);
    scroll_regions(ui, 50, true);
    assert(cui_consume_event(ui, 1));
    assert(!cui_defer_scroll_event(ui, 1, 20));
    assert(cui_event_target(ui, 1) == 20);
    cui_end_frame(ui);
    wheel(ui, 20, 20, -1); /* An interactive higher portal blocks background scrolling. */
    begin(ui);
    assert(!cui_event_target(ui, 0));
    scroll_regions(ui, 50, false);
    assert(!cui_event_hit_within_scope(ui, 0, 920));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void focusable_log(cui_context *ui, bool enabled, bool disabled, bool tabstop) {
    cui_begin_box(ui, 40, (cui_box){.width = 200, .height = 150});
    cui_interact(ui, 40, CUI_ROLE_LOG, cui_string("Messages"), disabled, false, 0);
    cui_set_semantic_details(ui, 40, (cui_semantic_details){.focusable = enabled});
    cui_set_tab_stop(ui, 40, tabstop);
    control(ui, 41, disabled);
    cui_end_box(ui);
}
static void test_focusable_container(void) {
    cui_context *ui = make();
    begin(ui);
    focusable_log(ui, false, false, true);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 41); /* Passive log is skipped. */
    focusable_log(ui, true, false, true);
    cui_focus(ui, 0);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 40);
    focusable_log(ui, true, false, true);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    assert(cui_focused(ui) == 41); /* Child takes precedence over container. */
    focusable_log(ui, true, false, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, 150, 100, 0, 0);
    begin(ui);
    assert(cui_focused(ui) == 40); /* Blank region remains pointer focusable. */
    focusable_log(ui, true, false, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_END, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 40);
    focusable_log(ui, true, true, true);
    cui_end_frame(ui);
    assert(!cui_focused(ui));
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static bool pointer_card(cui_context *ui, bool disabled) {
    cui_begin_box(ui, 70, (cui_box){.width = 200, .height = 150});
    bool activated =
        cui_interact(ui, 70, CUI_ROLE_GROUP, cui_string("Card"), disabled, false, 0).activated;
    cui_set_semantic_details(ui, 70, (cui_semantic_details){.pointer_activatable = true});
    control(ui, 71, false);
    cui_end_box(ui);
    return activated;
}

static bool proxy_button_scene(cui_context *ui) {
    cui_begin_box(ui, 70, (cui_box){.width = 100, .height = 30});
    bool activated =
        cui_interact(ui, 70, CUI_ROLE_BUTTON, cui_string("Increment"), false, false, 0).activated;
    cui_set_semantic_details(
        ui, 70,
        (cui_semantic_details){.no_focus = true, .pointer_activatable = true, .focus_target = 71});
    cui_end_box(ui);
    control(ui, 71, false);
    return activated;
}
static void test_nonfocusable_proxy_button(void) {
    cui_context *ui = make();
    begin(ui);
    proxy_button_scene(ui);
    cui_end_frame(ui);
    cui_focus(ui, 70);
    assert(!cui_focused(ui));
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 71);
    assert(!proxy_button_scene(ui));
    cui_focus(ui, 70);
    assert(cui_focused(ui) == 71);
    cui_end_frame(ui);
    cui_focus(ui, 0);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    assert(cui_focused(ui) == 71 && cui_event_target(ui, 0) == 70);
    assert(!proxy_button_scene(ui));
    cui_end_frame(ui);
    assert(cui_pressed(ui, 70));
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(proxy_button_scene(ui));
    cui_end_frame(ui);
    assert(!cui_pressed(ui, 70) && cui_focused(ui) == 71);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(!proxy_button_scene(ui));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_pointer_only_container(void) {
    cui_context *ui = make();
    begin(ui);
    assert(!pointer_card(ui, false));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 71);
    pointer_card(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 150, 100, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 150, 100, 0, 0);
    begin(ui);
    assert(cui_focused(ui) == 71 && cui_event_target(ui, 0) == 70);
    assert(pointer_card(ui, false));
    cui_end_frame(ui);
    /* Passive pointer containers retain capture between event-loop frames. */
    queue(ui, CUI_EVENT_POINTER_DOWN, 150, 100, 0, 0);
    begin(ui);
    assert(!pointer_card(ui, false));
    cui_end_frame(ui);
    assert(cui_pressed(ui, 70));
    queue(ui, CUI_EVENT_POINTER_MOVE, 160, 100, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 70);
    pointer_card(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 160, 100, 0, 0);
    begin(ui);
    assert(pointer_card(ui, false));
    cui_end_frame(ui);
    assert(!cui_pressed(ui, 70));
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(!pointer_card(ui, false));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 71 && !pointer_card(ui, false));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 150, 100, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 250, 200, 0, 0);
    begin(ui);
    assert(!pointer_card(ui, false));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 150, 100, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 150, 100, 0, 0);
    begin(ui);
    assert(!pointer_card(ui, true));
    cui_end_frame(ui);
    assert(cui_focused(ui) == 71 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_outside_outline(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 32, .max_commands = 32});
    assert(ui && !cui_set_outline(ui, 3, (cui_color){0}, (cui_corner_radii){0}));
    for (int frame = 0; frame < 2; frame++) {
        float width = frame ? 120 : 80;
        assert(cui_begin_frame(ui, 200, 100, .016f));
        cui_begin_box(ui, 90,
                      (cui_box){.width = 200,
                                .height = 100,
                                .clip = true,
                                .padding = 10,
                                .custom_opacity = true,
                                .opacity = .5f});
        cui_begin_box(ui, 91,
                      (cui_box){.width = width, .height = 30, .background = {10, 20, 30, 100}});
        assert(
            cui_set_outline(ui, 3, (cui_color){40, 50, 60, 200}, (cui_corner_radii){1, 2, 3, 4}));
        assert(!cui_set_outline(ui, -1, (cui_color){0}, (cui_corner_radii){0}));
        if (frame)
            assert(cui_set_underlay(ui, (cui_rect){2, 2, 4, 4}, (cui_color){70, 80, 90, 255},
                                    (cui_corner_radii){0}));
        cui_end_box(ui);
        cui_begin_box(ui, 92, (cui_box){.width = 20, .height = 10});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        cui_rect card = cui_bounds(ui, 91), sibling = cui_bounds(ui, 92);
        assert(card.w == width && card.h == 30 && sibling.y == card.y + card.h);
        bool found = false, fill = false, underlay = false;
        int clips = 0;
        for (size_t i = 0; i < list.count; i++) {
            const cui_draw_command *d = &list.commands[i];
            if (d->type == CUI_DRAW_CLIP_PUSH)
                clips++;
            if (d->type == CUI_DRAW_CLIP_POP)
                clips--;
            if (d->type == CUI_DRAW_BORDER && d->color.r == 40) {
                assert(clips == 1 && d->color.a == 100 && d->stroke == 3);
                assert(d->bounds.x == card.x - 3 && d->bounds.y == card.y - 3);
                assert(d->bounds.w == width + 6 && d->bounds.h == 36);
                assert(d->corner_radii.top_left == 4 && d->corner_radii.bottom_right == 7);
                found = true;
            }
            if (d->type == CUI_DRAW_RECT && d->color.r == 10) {
                assert(d->color.a == 50 && d->bounds.w == width);
                fill = true;
            }
            if (d->type == CUI_DRAW_RECT && d->color.r == 70)
                underlay = true;
        }
        assert(found && fill && underlay == (frame != 0) && clips == 0);
    }
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
    ui = cui_create((cui_config){.max_elements = 16, .max_commands = 1});
    assert(ui && cui_begin_frame(ui, 100, 100, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = 50, .height = 20, .background = {1, 2, 3, 255}});
    assert(cui_set_outline(ui, 3, (cui_color){4, 5, 6, 255}, (cui_corner_radii){0}));
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
}
static void test_underlay_order_and_layout(void) {
    cui_context *ui = make();
    assert(!cui_set_underlay(ui, (cui_rect){0, 0, 20, 10}, (cui_color){0}, (cui_corner_radii){0}));
    begin(ui);
    cui_begin_box(
        ui, 80, (cui_box){.width = 100, .height = 40, .clip = true, .background = {1, 2, 3, 255}});
    assert(cui_set_underlay(ui, (cui_rect){-10, 5, 130, 20}, (cui_color){4, 5, 6, 255},
                            (cui_corner_radii){1, 2, 3, 4}));
    assert(!cui_set_underlay(ui, (cui_rect){0, 0, -1, 20}, (cui_color){0}, (cui_corner_radii){0}));
    cui_text(ui, cui_string("Above indicator"), 12, (cui_color){7, 8, 9, 255});
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    size_t background = SIZE_MAX, underlay = SIZE_MAX, label = SIZE_MAX;
    int clips = 0;
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command *c = &list.commands[i];
        if (c->type == CUI_DRAW_RECT && c->color.r == 1)
            background = i;
        if (c->type == CUI_DRAW_RECT && c->color.r == 4) {
            underlay = i;
            assert(clips > 0 && c->bounds.x == -10 && c->bounds.y == 5 && c->bounds.w == 130);
            assert(c->custom_corners && c->corner_radii.bottom_right == 4);
        }
        if (c->type == CUI_DRAW_TEXT)
            label = i;
        if (c->type == CUI_DRAW_CLIP_PUSH)
            clips++;
        if (c->type == CUI_DRAW_CLIP_POP)
            clips--;
        assert(clips >= 0);
    }
    assert(!clips && background < underlay && underlay < label);
    cui_rect box = cui_bounds(ui, 80);
    assert(box.w == 100 && box.h == 40 && cui_last_error(ui) == CUI_OK);
    size_t semantics;
    cui_semantics(ui, &semantics);
    assert(!semantics);
    cui_destroy(ui);
}

static void test_underlay_capacity_and_hidden(void) {
    cui_context *ui = cui_create((cui_config){.width = 100, .height = 100, .max_commands = 2});
    assert(ui && cui_begin_frame(ui, 100, 100, .016f));
    cui_begin_box(ui, 1, (cui_box){.width = 40, .height = 40});
    assert(cui_set_underlay(ui, (cui_rect){0, 0, 20, 20}, (cui_color){255, 0, 0, 255},
                            (cui_corner_radii){0}));
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
    ui = make();
    begin(ui);
    cui_begin_box(ui, 1, (cui_box){.width = 40, .height = 40, .layout_only = true});
    assert(cui_set_underlay(ui, (cui_rect){0, 0, 20, 20}, (cui_color){255, 0, 0, 255},
                            (cui_corner_radii){0}));
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_perceptual_color_mix(void) {
    cui_color black = {0, 0, 0, 255}, white = {255, 255, 255, 255};
    cui_color middle = cui_color_mix_oklab(black, white, .5f);
    /* Half Oklab lightness encodes approximately sRGB 0.389, not RGB 0.5. */
    assert(middle.r >= 98 && middle.r <= 100);
    assert(middle.r == middle.g && middle.g == middle.b && middle.a == 255);
    cui_color red = {255, 0, 0, 255}, transparent_white = {255, 255, 255, 0};
    cui_color faded = cui_color_mix_oklab(red, transparent_white, .75f);
    assert(faded.r == 255 && faded.g == 0 && faded.b == 0 && faded.a == 64);
    cui_color purple = cui_color_mix_oklab(red, (cui_color){0, 0, 255, 255}, .5f);
    assert(purple.r >= 139 && purple.r <= 141 && purple.g >= 82 && purple.g <= 84 &&
           purple.b >= 161 && purple.b <= 163);
    assert(cui_color_mix_oklab(red, white, -1).r == 255);
    assert(cui_color_mix_oklab(red, white, NAN).g == 0);
    assert(cui_color_mix_oklab(red, white, 2).g == 255);
    assert(cui_color_mix_oklab(transparent_white, (cui_color){255, 0, 0, 0}, .5f).a == 0);
}

static void test_dominant_axis_scroll(void) {
    cui_context *ui = make();
    for (int horizontal = 0; horizontal < 2; horizontal++) {
        begin(ui);
        scroll_regions(ui, 50, false);
        assert(cui_set_semantic_role(ui, 20, CUI_ROLE_LOG));
        cui_set_semantic_details(ui, 10,
                                 (cui_semantic_details){.scrollable = true,
                                                        .scroll_x = 50,
                                                        .scroll_y = 50,
                                                        .scroll_max_x = 100,
                                                        .scroll_max_y = 100});
        cui_set_semantic_details(
            ui, 20,
            (cui_semantic_details){.scrollable = true,
                                   .scroll_axis_lock = true,
                                   .orientation = horizontal ? CUI_ORIENTATION_HORIZONTAL
                                                             : CUI_ORIENTATION_VERTICAL,
                                   .scroll_x = 50,
                                   .scroll_y = 50,
                                   .scroll_max_x = 100,
                                   .scroll_max_y = 100});
        cui_end_frame(ui);
        const float dx[] = {-4, -1, -2, 0};
        const float dy[] = {-1, -4, -2, 0};
        for (size_t i = 0; i < 4; i++)
            assert(cui_queue_event(
                ui,
                (cui_event){.type = CUI_EVENT_SCROLL, .x = 20, .y = 20, .dx = dx[i], .dy = dy[i]}));
        begin(ui);
        assert(cui_event_target(ui, 0) == (horizontal ? 20 : 10));
        assert(cui_event_target(ui, 1) == (horizontal ? 10 : 20));
        assert(cui_event_target(ui, 2) == (horizontal ? 10 : 20));
        assert(!cui_event_target(ui, 3));
        scroll_regions(ui, 0, false);
        assert(cui_set_semantic_role(ui, 20, CUI_ROLE_LISTITEM));
        cui_set_semantic_details(ui, 20,
                                 (cui_semantic_details){.scrollable = true,
                                                        .scroll_axis_lock = true,
                                                        .orientation = CUI_ORIENTATION_VERTICAL,
                                                        .scroll_max_y = 100});
        cui_end_frame(ui);
        wheel(ui, 20, 20, 1);
        begin(ui);
        assert(cui_event_target(ui, 0) == 10); /* Axis lock preserves edge chaining. */
        cui_end_frame(ui);
    }
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void gesture_regions(cui_context *ui, bool reorder, bool portal, bool enabled) {
    if (reorder)
        cui_interact(ui, 99, CUI_ROLE_GROUP, cui_string("Unrelated"), false, false, 0);
    scroll_regions(ui, 50, portal);
    cui_set_semantic_details(ui, 20,
                             (cui_semantic_details){.scrollable = true,
                                                    .scroll_axis_lock = true,
                                                    .scroll_gesture_lock = enabled,
                                                    .scroll_trap_horizontal = true,
                                                    .orientation = CUI_ORIENTATION_HORIZONTAL,
                                                    .scroll_x = 50,
                                                    .scroll_max_x = 100});
}
static void gesture_event(cui_context *ui, float x, float dx, float dy, cui_scroll_phase phase,
                          bool precise) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = x,
                                           .y = 20,
                                           .dx = dx,
                                           .dy = dy,
                                           .scroll_phase = phase,
                                           .scroll_precise = precise}));
}
static void test_composition_activation(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    cui_focus(ui, 1);
    for (int preferred = 0; preferred < 2; preferred++) {
        const cui_key keys[] = {CUI_KEY_ENTER, CUI_KEY_TAB, CUI_KEY_SPACE};
        for (size_t i = 0; i < 3; i++) {
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                   .key = keys[i],
                                                   .ime_composing = !preferred,
                                                   .prefer_character_input = preferred}));
            begin(ui);
            assert(cui_focused(ui) == 1 && !control(ui, 1, false).activated);
            control(ui, 2, false);
            cui_end_frame(ui);
        }
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE}));
        begin(ui);
        assert(!control(ui, 1, false).activated);
        control(ui, 2, false);
        cui_end_frame(ui);
    }
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    begin(ui);
    assert(control(ui, 1, false).activated);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_live_pointer_position(void) {
    cui_context *ui = make();
    float x = 19, y = 37;
    assert(cui_pointer_position(ui, &x, &y) && x == 0 && y == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 27, .y = 83}));
    assert(cui_pointer_position(ui, &x, &y) && x == 0 && y == 0);
    begin(ui);
    assert(cui_pointer_position(ui, &x, &y) && x == 27 && y == 83);
    cui_end_frame(ui);
    begin(ui);
    assert(cui_pointer_position(ui, &x, &y) && x == 27 && y == 83);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 12, .y = 40}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 15, .y = 44}));
    begin(ui);
    assert(cui_pointer_position(ui, &x, &y) && x == 15 && y == 44);
    cui_end_frame(ui);
    assert(!cui_pointer_position(NULL, &x, &y) && x == 15 && y == 44);
    assert(!cui_pointer_position(ui, NULL, &y) && y == 44);
    assert(!cui_pointer_position(ui, &x, NULL) && x == 15);
    assert(!cui_pointer_position(ui, &x, &x) && x == 15);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = NAN, .y = 1}));
    begin(ui);
    assert(!cui_pointer_position(ui, &x, &y) && x == 15 && y == 44);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 9, .y = 11}));
    begin(ui);
    assert(cui_pointer_position(ui, &x, &y) && x == 9 && y == 11);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_shortcut_key_characters(void) {
    /* Existing host numeric key mappings retain their original identities. */
    assert(CUI_KEY_A == 13 && CUI_KEY_PAGEDOWN == 20);
    for (char c = 'A'; c <= 'Z'; c++) {
        cui_key k = cui_key_from_character(c);
        assert(k != CUI_KEY_NONE && cui_key_character(k) == c);
        assert(cui_key_from_character((char)(c - 'A' + 'a')) == k);
    }
    for (char c = '0'; c <= '9'; c++)
        assert(cui_key_character(cui_key_from_character(c)) == c);
    assert(cui_key_from_character('[') == CUI_KEY_LEFT_BRACKET);
    assert(cui_key_from_character(']') == CUI_KEY_RIGHT_BRACKET);
    assert(cui_key_character(CUI_KEY_LEFT_BRACKET) == '[');
    assert(cui_key_character(CUI_KEY_RIGHT_BRACKET) == ']');
    assert(cui_key_from_character('!') == CUI_KEY_NONE);
    assert(cui_key_from_character((char)0xff) == CUI_KEY_NONE);
    assert(!cui_key_character(CUI_KEY_ENTER));
    assert(!cui_key_character((cui_key)-1));
    assert(!cui_key_character((cui_key)999));
}
static void test_persistent_scroll_routing(void) {
    cui_context *ui = make();
    begin(ui);
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    gesture_event(ui, 20, -40, -10, CUI_SCROLL_PHASE_STARTED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 20);
    assert(cui_frame_events(ui, NULL)[0].dy == 0);
    gesture_regions(ui, true, false, true);
    cui_end_frame(ui);
    /* Inserting an unrelated semantic must not transfer the gesture to another ID. */
    gesture_event(ui, 20, -10, -15, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 20);
    assert(cui_frame_events(ui, NULL)[0].dy == 0);
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    gesture_event(ui, 20, -10, -25, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10);
    assert(cui_frame_events(ui, NULL)[0].dy == -25);
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    /* Ending the gesture permits a fresh horizontal lock in the same batch. */
    gesture_event(ui, 20, 0, 0, CUI_SCROLL_PHASE_ENDED, true);
    gesture_event(ui, 20, -40, -10, CUI_SCROLL_PHASE_MOVED, true);
    gesture_event(ui, 20, -10, -15, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(cui_event_target(ui, 2) == 20);
    gesture_regions(ui, false, true, true);
    cui_end_frame(ui);
    gesture_event(ui, 20, -10, -15, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(!cui_event_target(ui, 0));
    assert(cui_frame_events(ui, NULL)[0].dy == -15); /* Occluded owner cannot filter. */
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    gesture_event(ui, 120, -40, -10, CUI_SCROLL_PHASE_STARTED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10);
    assert(cui_frame_events(ui, NULL)[0].dy == -10); /* Outside child's clip. */
    gesture_regions(ui, false, false, false);
    cui_end_frame(ui);
    gesture_event(ui, 20, -10, -15, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10);
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    gesture_event(ui, 20, -10, -15, CUI_SCROLL_PHASE_MOVED, true);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10); /* Re-enabled owner starts fresh vertically. */
    assert(cui_frame_events(ui, NULL)[0].dx == 0);
    gesture_regions(ui, false, false, true);
    cui_end_frame(ui);
    gesture_event(ui, 20, -40, -10, CUI_SCROLL_PHASE_NONE, false);
    begin(ui);
    assert(cui_frame_events(ui, NULL)[0].dy == -10); /* Line wheels remain unfiltered. */
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_table_semantic_roles(void) {
    cui_context *ui = make();
    begin(ui);
    cui_interact(ui, 1, CUI_ROLE_ROWGROUP, cui_string("Body"), false, false, 0);
    cui_interact(ui, 2, CUI_ROLE_ROWHEADER, cui_string("Row 2"), false, false, 0);
    cui_interact(ui, 3, CUI_ROLE_COLUMNHEADER, cui_string("Name"), false, false, 0);
    cui_interact(ui, 4, CUI_ROLE_GRIDCELL, cui_string("Alice"), false, false, 0);
    cui_interact(ui, 5, CUI_ROLE_ALERTDIALOG, cui_string("Confirm"), false, false, 0);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 2);
    cui_interact(ui, 2, CUI_ROLE_ROWHEADER, cui_string("Row 2"), false, false, 0);
    cui_interact(ui, 3, CUI_ROLE_COLUMNHEADER, cui_string("Name"), false, false, 0);
    cui_interact(ui, 4, CUI_ROLE_GRIDCELL, cui_string("Alice"), false, false, 0);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 3);
    cui_end_frame(ui);
    cui_destroy(ui);
}

static void test_custom_shape_commands(void) {
    cui_context *ui = make();
    begin(ui);
    cui_begin_box(ui, 99,
                  (cui_box){.width = 80,
                            .height = 40,
                            .radius = 9,
                            .background = {10, 20, 30, 255},
                            .border = {255, 0, 0, 255},
                            .border_width = 3,
                            .custom_corners = true,
                            .corner_radii = {7, 0, 0, 11},
                            .custom_border_edges = true,
                            .border_edges = {0, 4, 2, 6}});
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    bool fill = false, border = false;
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command *c = &list.commands[i];
        if (c->type != CUI_DRAW_RECT && c->type != CUI_DRAW_BORDER)
            continue;
        assert(c->custom_corners && c->corner_radii.top_left == 7 &&
               c->corner_radii.top_right == 0 && c->corner_radii.bottom_left == 0 &&
               c->corner_radii.bottom_right == 11);
        if (c->type == CUI_DRAW_RECT)
            fill = true;
        else {
            border = true;
            assert(c->custom_border_edges && c->border_edges.left == 0 &&
                   c->border_edges.right == 4 && c->border_edges.top == 2 &&
                   c->border_edges.bottom == 6);
        }
    }
    assert(fill && border);
    cui_destroy(ui);
}

static void test_transient_clip_lifecycle(void) {
    cui_context *ui = make();
    for (unsigned frame = 0; frame < 240; frame++) {
        begin(ui);
        for (unsigned clip = 0; clip < 4; clip++) {
            cui_id parent = 1000 + frame * 8 + clip * 2;
            cui_begin_box(ui, parent,
                          (cui_box){.width = 80, .height = 30, .clip = true, .offset_y = -7});
            cui_begin_box(ui, parent + 1,
                          (cui_box){.width = 40, .height = 60, .background = {255, 0, 0, 255}});
            cui_end_box(ui);
            cui_end_box(ui);
        }
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && list.count > 0);
        cui_rect parent = cui_bounds(ui, 1000 + frame * 8);
        cui_rect child = cui_bounds(ui, 1001 + frame * 8);
        assert(child.y == parent.y - 7 && parent.h == 30 && child.h == 60);
    }
    cui_destroy(ui);
}

static void test_many_simultaneous_clips(void) {
    cui_context *ui = cui_create(
        (cui_config){.width = 300, .height = 200, .max_elements = 512, .max_commands = 1024});
    assert(ui);
    for (unsigned frame = 0; frame < 4; frame++) {
        assert(cui_begin_frame(ui, 300, 200, .016f));
        for (unsigned clip = 0; clip < 160; clip++) {
            cui_id id = 5000 + frame * 400 + clip * 2;
            cui_begin_box(ui, id,
                          (cui_box){.width = 80, .height = 1, .clip = true, .offset_y = -2});
            cui_begin_box(ui, id + 1,
                          (cui_box){.width = 40, .height = 8, .background = {255, 0, 0, 255}});
            cui_end_box(ui);
            cui_end_box(ui);
        }
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && list.count > 0);
        cui_rect parent = cui_bounds(ui, 5000 + frame * 400);
        cui_rect child = cui_bounds(ui, 5001 + frame * 400);
        assert(child.y == parent.y - 2);
    }
    cui_destroy(ui);
}

static void tracked_frame(cui_context *ui, cui_rect *bounds, float height, bool present) {
    begin(ui);
    assert(cui_track_bounds(ui, 77, bounds));
    assert(cui_track_bounds(ui, 77, bounds));
    if (present) {
        cui_begin_box(ui, 77, (cui_box){.width = 80, .height = height});
        cui_end_box(ui);
    }
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_bounds_tracking(void) {
    cui_context *ui = make();
    cui_rect bounds = {0}, other = {0};
    assert(!cui_track_bounds(NULL, 77, &bounds));
    assert(!cui_track_bounds(ui, 77, &bounds) && cui_last_error(ui) == CUI_ERROR_LIFECYCLE);
    cui_clear_error(ui);
    tracked_frame(ui, &bounds, 40, true);
    assert(bounds.w == 80 && bounds.h == 40 && cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 40, true);
    assert(!cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 90, true);
    assert(bounds.h == 90 && cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 90, true);
    assert(!cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 20, true);
    assert(bounds.h == 20 && cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 20, false);
    assert(bounds.w == 0 && bounds.h == 0 && cui_needs_redraw(ui));
    tracked_frame(ui, &bounds, 20, false);
    assert(!cui_needs_redraw(ui));
    begin(ui);
    assert(!cui_track_bounds(ui, 0, &bounds) && !cui_track_bounds(ui, 77, NULL));
    assert(cui_last_error(ui) == CUI_ERROR_INVALID_ACTION);
    cui_clear_error(ui);
    assert(cui_track_bounds(ui, 77, &bounds));
    assert(!cui_track_bounds(ui, 77, &other) && cui_last_error(ui) == CUI_ERROR_DUPLICATE_ID);
    cui_clear_error(ui);
    assert(!cui_track_bounds(ui, 78, &bounds) && cui_last_error(ui) == CUI_ERROR_DUPLICATE_ID);
    cui_clear_error(ui);
    cui_end_frame(ui);
    cui_destroy(ui);
    ui = cui_create((cui_config){.width = 300, .height = 200, .max_elements = 2});
    assert(ui);
    cui_rect slots[3] = {{0}};
    begin(ui);
    assert(cui_track_bounds(ui, 1, &slots[0]) && cui_track_bounds(ui, 2, &slots[1]));
    assert(!cui_track_bounds(ui, 3, &slots[2]) && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    cui_end_frame(ui);
    assert(!cui_needs_redraw(ui));
    cui_destroy(ui);
}

static void test_focused_text_value(void) {
    cui_context *ui = cui_create((cui_config){.resource_bytes = 32});
    assert(ui && cui_set_text_input_value_capacity_v1(ui, 8));
    assert(!cui_set_text_input_value_capacity_v1(ui, 33));
    assert(cui_last_error(ui) == CUI_OK);
    char text[] = "aéz";
    cui_text_input_value_v1 value = {{text, sizeof text - 1}, 3, 1}, actual = {0};
    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Editor"), false, false, 0);
    cui_focus(ui, 100);
    assert(cui_publish_text_input_value_v1(ui, 100, value));
    text[0] = 'x';
    assert(!cui_get_text_input_value_v1(ui, &actual));
    cui_end_frame(ui);
    assert(cui_get_text_input_value_v1(ui, &actual));
    assert(actual.value.length == 4 && !memcmp(actual.value.data, "aéz", 4));
    assert(actual.anchor == 3 && actual.cursor == 1);

    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Editor"), false, false, 0);
    assert(cui_publish_text_input_value_v1(ui, 100, value));
    assert(!cui_publish_text_input_value_v1(
        ui, 100, (cui_text_input_value_v1){{text, 4}, 2, 1})); /* Mid-scalar offset. */
    assert(!cui_publish_text_input_value_v1(
        ui, 100, (cui_text_input_value_v1){cui_string("123456789"), 9, 9}));
    assert(!cui_publish_text_input_value_v1(ui, 100, (cui_text_input_value_v1){{"\xff", 1}, 0, 0}));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && !cui_get_text_input_value_v1(ui, &actual));
    assert(actual.anchor == 3 && actual.cursor == 1);

    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Editor"), false, false, 0);
    assert(cui_publish_text_input_value_v1(ui, 100, value));
    assert(cui_set_text_input_config(
        ui, 100,
        (cui_text_input_config){CUI_TEXT_INPUT_PASSWORD_VISIBLE, CUI_TEXT_INPUT_PURPOSE_PASSWORD}));
    cui_end_frame(ui);
    assert(!cui_get_text_input_value_v1(ui, &actual));

    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Editor"), false, false, 0);
    assert(cui_set_text_input_config(
        ui, 100,
        (cui_text_input_config){CUI_TEXT_INPUT_PASSWORD_HIDDEN, CUI_TEXT_INPUT_PURPOSE_PASSWORD}));
    assert(!cui_publish_text_input_value_v1(ui, 100, value));
    cui_end_frame(ui);
    assert(!cui_get_text_input_value_v1(ui, &actual));

    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Editor"), false, false, 0);
    assert(cui_publish_text_input_value_v1(ui, 100, (cui_text_input_value_v1){0}));
    cui_end_frame(ui);
    assert(cui_get_text_input_value_v1(ui, &actual) && !actual.value.length);
    begin(ui);
    cui_end_frame(ui);
    assert(!cui_get_text_input_value_v1(ui, &actual));
    assert(cui_set_text_input_value_capacity_v1(ui, 0));
    assert(cui_set_text_input_value_capacity_v1(ui, 32));
    cui_destroy(ui);
}

static void test_ime_geometry_owner_transfer(void) {
    cui_context *ui = make();
    cui_rect retained = {0}, actual;
    begin(ui);
    cui_begin_box(ui, 11, (cui_box){.width = 1, .height = 7});
    cui_end_box(ui);
    cui_begin_box(ui, 12, (cui_box){.width = 1, .height = 9});
    cui_end_box(ui);
    cui_begin_box(ui, 13, (cui_box){.width = 1, .height = 11});
    cui_end_box(ui);
    assert(cui_set_text_input_geometry_rect(ui, 100, 11, 7));
    assert(cui_set_text_input_geometry_rect(ui, 100, 12, 9));
    assert(cui_set_text_input_geometry_rect(ui, 200, 13, 11));
    assert(!cui_set_text_input_geometry_rect(ui, 300, 0, 12));
    assert(!cui_set_text_input_geometry_rect(ui, 300, 12, NAN));
    assert(cui_track_bounds(ui, 14, &retained));
    assert(!cui_set_text_input_geometry_rect(ui, 300, 14, 12));
    assert(cui_last_error(ui) == CUI_ERROR_DUPLICATE_ID);
    cui_clear_error(ui);
    (void)cui_interact(ui, 200, CUI_ROLE_TEXTBOX, cui_string("Owner"), false, false, 0);
    cui_focus(ui, 200);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && cui_text_input_rect(ui, &actual));
    cui_rect final = cui_bounds(ui, 13);
    assert(actual.x == final.x && actual.y == final.y && actual.h == final.h);
    cui_destroy(ui);
    /* Replacing the private slot needs no additional tracking capacity. */
    ui = cui_create((cui_config){.max_elements = 2});
    assert(ui);
    begin(ui);
    assert(cui_set_text_input_geometry_rect(ui, 100, 1, 8));
    assert(cui_track_bounds(ui, 2, &retained));
    assert(cui_set_text_input_geometry_rect(ui, 200, 3, 9));
    assert(cui_last_error(ui) == CUI_OK);
    cui_end_frame(ui);
    cui_destroy(ui);
    /* Failed initial registration preserves an earlier explicit rectangle. */
    ui = cui_create((cui_config){.max_elements = 2});
    assert(ui);
    begin(ui);
    (void)cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Owner"), false, false, 0);
    cui_focus(ui, 100);
    cui_set_text_input_rect(ui, 100, (cui_rect){2, 3, 1, 8});
    cui_rect a = {0}, b = {0};
    assert(cui_track_bounds(ui, 1, &a) && cui_track_bounds(ui, 2, &b));
    assert(!cui_set_text_input_geometry_rect(ui, 200, 3, 10));
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    cui_end_frame(ui);
    assert(cui_text_input_rect(ui, &actual) && actual.x == 2 && actual.y == 3 && actual.h == 8);
    cui_destroy(ui);
}

static void test_layout_only_and_zero_size(void) {
    cui_context *ui = make();
    cui_rect body = {0}, zero = {0}, child = {0};
    begin(ui);
    control(ui, 31, false);
    cui_end_frame(ui);
    cui_focus(ui, 31);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    cui_track_bounds(ui, 30, &body);
    cui_track_bounds(ui, 32, &zero);
    cui_track_bounds(ui, 33, &child);
    cui_begin_box(
        ui, 30,
        (cui_box){.width = 100, .layout_only = true, .clip = true, .background = {255, 0, 0, 255}});
    assert(!cui_focused(ui));
    assert(!cui_event_target(ui, 0) && !cui_event_activation(ui, 0));
    cui_focus(ui, 99);
    assert(cui_begin_focus_scope(ui, 70, true));
    assert(!control(ui, 31, false).activated);
    cui_text(ui, cui_string("Measured, not painted"), 16, (cui_color){255, 255, 255, 255});
    cui_begin_portal(ui, 40, (cui_box){.background = {0, 255, 0, 255}}, (cui_rect){10, 10, 80, 30},
                     100);
    control(ui, 41, false);
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    cui_end_box(ui);
    cui_begin_box(ui, 32, (cui_box){.width = 100, .fixed_height = true, .clip = true});
    cui_begin_box(ui, 33, (cui_box){.width = 80, .height = 60});
    cui_end_box(ui);
    cui_end_box(ui);
    control(ui, 50, false);
    cui_draw_list dl = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(body.w == 100 && body.h > 30 && zero.h == 0 && child.h == 60);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    assert(count == 1 && sem[0].id == 50 && cui_focused(ui) == 0);
    int clips = 0;
    size_t paints = 0;
    for (size_t i = 0; i < dl.count; i++) {
        if (dl.commands[i].type == CUI_DRAW_CLIP_PUSH)
            clips++;
        else if (dl.commands[i].type == CUI_DRAW_CLIP_POP)
            clips--;
        else {
            paints++;
            assert(dl.commands[i].type == CUI_DRAW_RECT);
        }
        assert(clips >= 0);
    }
    assert(!clips && paints == 1);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    control(ui, 50, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 50);
    cui_destroy(ui);
}

static void test_inert_painted_subtree(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    cui_focus(ui, 1);
    queue(ui, CUI_EVENT_POINTER_MOVE, 10, 10, CUI_KEY_NONE, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(cui_begin_focus_scope(ui, 100, true));
    cui_begin_box(ui, 20, (cui_box){.inert = true, .width = 100});
    assert(!cui_hovered(ui, 1) && !cui_focused(ui) && !cui_event_target(ui, 1));
    assert(!cui_dismiss_focus_scope(ui, 100, 1));
    assert(!control(ui, 1, false).activated);
    cui_begin_portal(ui, 30, (cui_box){0}, (cui_rect){120, 0, 100, 30}, 10);
    assert(!control(ui, 2, false).activated);
    cui_end_box(ui);
    cui_end_box(ui);
    control(ui, 3, false);
    cui_end_focus_scope(ui);
    cui_draw_list dl = cui_end_frame(ui);
    size_t count, paints = 0;
    const cui_semantic *sem = cui_semantics(ui, &count);
    assert(count == 1 && sem[0].id == 3 && cui_focused(ui) == 3);
    for (size_t i = 0; i < dl.count; i++)
        paints += dl.commands[i].type == CUI_DRAW_RECT;
    assert(paints == 3 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_semantic_role_refinement(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_set_semantic_details(ui, 1,
                             (cui_semantic_details){.description = cui_string("destination")});
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_LINK));
    assert(!cui_set_semantic_role(ui, 2, CUI_ROLE_LINK));
    assert(!cui_set_semantic_role(ui, 1, (cui_role)999));
    cui_end_frame(ui);
    size_t n;
    const cui_semantic *s = cui_semantics(ui, &n);
    assert(n == 1 && s[0].role == CUI_ROLE_LINK && s[0].details.description.length == 11);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(control(ui, 1, false).activated);
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_LINK));
    cui_end_frame(ui);
    assert(cui_focused(ui) == 1);
    begin(ui);
    control(ui, 1, true);
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_LINK));
    cui_end_frame(ui);
    assert(!cui_focused(ui));
    cui_destroy(ui);
}

static void test_pressed_query(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, CUI_KEY_NONE, 0);
    begin(ui);
    assert(control(ui, 1, false).pressed && cui_pressed(ui, 1));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_MOVE, 250, 180, CUI_KEY_NONE, 0);
    begin(ui);
    assert(control(ui, 1, false).pressed && cui_pressed(ui, 1) && !cui_hovered(ui, 1));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_CANCEL, 0, 0, CUI_KEY_NONE, 0);
    begin(ui);
    control(ui, 1, false);
    assert(!cui_pressed(ui, 1));
    cui_end_frame(ui);
    cui_focus(ui, 1);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_SPACE, 0);
    begin(ui);
    assert(control(ui, 1, false).pressed && cui_pressed(ui, 1));
    cui_begin_box(ui, 2, (cui_box){.inert = true});
    assert(!cui_pressed(ui, 1));
    cui_end_box(ui);
    cui_end_frame(ui);
    begin(ui);
    control(ui, 1, true);
    assert(!cui_pressed(ui, 1));
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_UP, 0, 0, CUI_KEY_SPACE, 0);
    begin(ui);
    assert(!control(ui, 1, false).activated && !cui_pressed(ui, 1));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void proxy_scene(cui_context *ui, cui_id target, bool disabled) {
    control(ui, 1, false);
    assert(cui_set_semantic_role(ui, 1, CUI_ROLE_GROUP));
    cui_set_semantic_details(ui, 1, (cui_semantic_details){.focus_target = target});
    control(ui, 2, disabled);
}
static void test_pointer_focus_proxy(void) {
    cui_context *ui = make();
    begin(ui);
    proxy_scene(ui, 2, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, CUI_KEY_NONE, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, CUI_KEY_NONE, 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "abc"}));
    begin(ui);
    assert(cui_focused(ui) == 2 && cui_event_target(ui, 2) == 2);
    assert(cui_event_target(ui, 0) == 1 && !cui_pressed(ui, 1) && !cui_event_activation(ui, 1));
    proxy_scene(ui, 2, false);
    cui_end_frame(ui);
    begin(ui);
    proxy_scene(ui, 2, true);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, CUI_KEY_NONE, 0);
    begin(ui);
    assert(!cui_focused(ui));
    proxy_scene(ui, 999, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, CUI_KEY_NONE, 0);
    begin(ui);
    assert(!cui_focused(ui));
    proxy_scene(ui, 999, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_focus_within_scopes(void) {
    cui_context *ui = make();
    begin(ui);
    assert(cui_begin_focus_scope(ui, 100, false));
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 200, false));
    control(ui, 2, false);
    cui_focus(ui, 2);
    assert(cui_focus_within(ui, 100) && cui_focus_within(ui, 200));
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    control(ui, 3, false);
    cui_end_frame(ui);
    assert(cui_focus_within(ui, 100) && cui_focus_within(ui, 200) && !cui_focus_within(ui, 999));
    begin(ui);
    assert(cui_focus_within(ui, 200));
    assert(cui_begin_focus_scope(ui, 100, false));
    control(ui, 1, false);
    assert(cui_begin_focus_scope(ui, 200, false));
    control(ui, 2, false);
    cui_begin_box(ui, 4, (cui_box){.inert = true});
    assert(!cui_focus_within(ui, 200));
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    assert(cui_dismiss_focus_scope(ui, 200, 1));
    assert(cui_focus_within(ui, 100) && !cui_focus_within(ui, 200));
    cui_end_focus_scope(ui);
    control(ui, 3, false);
    cui_focus(ui, 3);
    assert(!cui_focus_within(ui, 100));
    cui_end_frame(ui);
    assert(!cui_focus_within(ui, 100) && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void test_box_maximum_axes(void) {
    cui_context *ui = make();
    for (int mode = 0; mode < 3; mode++) {
        cui_rect r = {0};
        begin(ui);
        cui_track_bounds(ui, 1, &r);
        cui_begin_box(ui, 1,
                      (cui_box){.width = mode == 0   ? 0
                                         : mode == 1 ? -1
                                                     : 100,
                                .max_width = 40,
                                .max_height = 20,
                                .clip = true});
        cui_begin_box(ui, 2, (cui_box){.width = 80, .height = 60});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(r.w == 40 && r.h == 20 && cui_last_error(ui) == CUI_OK);
    }
    cui_rect short_box = {0}, zero = {0};
    begin(ui);
    cui_track_bounds(ui, 1, &short_box);
    cui_track_bounds(ui, 3, &zero);
    cui_begin_box(ui, 1, (cui_box){.max_width = 100});
    cui_begin_box(ui, 2, (cui_box){.width = 20, .height = 10});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_begin_box(ui, 3, (cui_box){.fixed_width = true, .max_width = 40, .height = 10});
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(short_box.w == 20 && zero.w == 0);
    cui_destroy(ui);
}

static void hover_scope_frame(cui_context *ui, bool overlay) {
    assert(cui_begin_focus_scope(ui, 700, false));
    control(ui, 701, false);
    cui_begin_portal(ui, 702, (cui_box){0}, (cui_rect){120, 0, 30, 30}, 2);
    cui_interact(ui, 702, CUI_ROLE_BUTTON, cui_string("remove"), false, false, 0);
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    if (overlay) {
        cui_begin_portal(ui, 703, (cui_box){0}, (cui_rect){120, 0, 30, 30}, 3);
        cui_interact(ui, 703, CUI_ROLE_BUTTON, cui_string("other"), false, false, 0);
        cui_end_box(ui);
    }
}
static void test_hover_scope(void) {
    cui_context *ui = make();
    begin(ui);
    hover_scope_frame(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_MOVE, 125, 5, 0, 0);
    begin(ui);
    assert(cui_hover_within(ui, 700));
    hover_scope_frame(ui, true);
    cui_end_frame(ui);
    begin(ui);
    assert(!cui_hover_within(ui, 700));
    hover_scope_frame(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_MOVE, 250, 150, 0, 0);
    begin(ui);
    assert(!cui_hover_within(ui, 700));
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_anchored_underlay(void) {
    cui_context *ui = make();
    for (int width = 80; width <= 140; width += 60) {
        begin(ui);
        cui_begin_box(ui, 80, (cui_box){.width = (float)width, .height = 30});
        assert(cui_set_underlay_ex(ui,
                                   (cui_underlay_layout){.bounds = {0, 0, 0, 1},
                                                         .grow_width = true,
                                                         .vertical = CUI_ALIGN_END},
                                   (cui_color){17, 18, 19, 255}, (cui_corner_radii){0}));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(list.count == 3 && list.commands[1].type == CUI_DRAW_RECT);
        assert(list.commands[1].bounds.w == width && list.commands[1].bounds.y == 29 &&
               list.commands[1].bounds.h == 1);
    }
    cui_destroy(ui);
}
static void test_explicit_text_line_height(void) {
    cui_context *ui = make();
    begin(ui);
    cui_begin_box(ui, 55, (cui_box){.width = 100});
    cui_interact(ui, 55, CUI_ROLE_TOOLBAR, cui_string("Tools"), false, false, 0);
    cui_text_with_line_height(ui, cui_string("one\ntwo"), 10, (cui_color){1, 2, 3, 255}, 24);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    cui_rect bounds;
    bounds = cui_bounds(ui, 55);
    assert(bounds.h == 48);
    assert(list.count == 2 && list.commands[1].bounds.y - list.commands[0].bounds.y == 24);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_TAB, 0);
    begin(ui);
    assert(cui_focused(ui) == 0);
    cui_begin_box(ui, 55, (cui_box){.width = 100});
    cui_text_with_line_height(ui, cui_string("one\ntwo"), 10, (cui_color){1, 2, 3, 255}, 0);
    cui_end_box(ui);
    list = cui_end_frame(ui);
    bounds = cui_bounds(ui, 55);
    assert(bounds.h == 26);
    assert(list.count == 2 && list.commands[1].bounds.y - list.commands[0].bounds.y == 13);
    cui_destroy(ui);
}
static void test_unwrapped_text_line(void) {
    cui_context *ui = make();
    for (int nowrap = 0; nowrap < 2; nowrap++) {
        begin(ui);
        cui_begin_box(ui, 55, (cui_box){.width = 60, .fixed_width = true});
        cui_text_style style = {.weight = CUI_TEXT_WEIGHT_BOLD, .italic = true};
        if (nowrap)
            cui_text_line(ui, cui_string("second paragraph"), 14.5f, (cui_color){1, 2, 3, 255}, 22,
                          style);
        else
            cui_text_ex(ui, cui_string("second paragraph"), 14.5f, (cui_color){1, 2, 3, 255}, 22,
                        style);
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(list.count == (nowrap ? 1u : 2u));
        assert(cui_bounds(ui, 55).h == (nowrap ? 22 : 44));
        if (nowrap) {
            assert(list.commands[0].text.length == strlen("second paragraph"));
            assert(list.commands[0].bounds.w > 60);
        }
    }
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_bitmap_leaf(void) {
    unsigned char pixels[24] = {255};
    cui_context *ui = make();
    cui_bitmap_paint paint = {.bitmap = {pixels, 2, 2, 12, 7}, .opacity = .5f};
    assert(cui_bitmap_valid(paint.bitmap));
    assert(!cui_bitmap_valid((cui_bitmap){pixels, 2, 2, 7, 0}));
    begin(ui);
    cui_bitmap_paint bad = paint;
    bad.source = (cui_rect){1, 0, 2, 2};
    assert(!cui_paint_bitmap(ui, 11, bad, (cui_box){0}));
    assert(cui_paint_bitmap(ui, 11, paint, (cui_box){.radius = 1}));
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 1 && list.commands[0].type == CUI_DRAW_IMAGE);
    const cui_draw_command *d = &list.commands[0];
    assert(d->bitmap.bitmap.pixels == pixels && d->bitmap.bitmap.revision == 7);
    assert(d->bitmap.source.w == 2 && d->bitmap.source.h == 2);
    assert(d->bounds.w == 2 && d->bounds.h == 2 && d->corner_radii.top_left == 1);
    begin(ui);
    assert(cui_paint_bitmap(ui, 11, paint, (cui_box){.layout_only = true}));
    assert(cui_end_frame(ui).count == 0);
    begin(ui);
    paint.source = (cui_rect){1, 0, 1, 2};
    assert(cui_paint_bitmap(ui, 11, paint, (cui_box){.width = 20, .height = 30}));
    list = cui_end_frame(ui);
    assert(list.count == 1 && list.commands[0].bounds.w == 20 && list.commands[0].bounds.h == 30);
    cui_destroy(ui);
}
static void absolute_scene(cui_context *ui, bool overlay) {
    cui_begin_box(ui, 800, (cui_box){.width = 100, .height = 80, .clip = true});
    cui_begin_box(ui, 801, (cui_box){.width = 100, .height = 40});
    cui_end_box(ui);
    cui_begin_absolute_box(ui, 802, (cui_box){.background = {255, 0, 0, 255}},
                           (cui_rect){95, 10, 9, 40});
    cui_interact(ui, 802, CUI_ROLE_SEPARATOR, cui_string("Resize"), false, false, 50);
    cui_set_semantic_details(
        ui, 802, (cui_semantic_details){.focusable = true, .cursor = CUI_CURSOR_RESIZE_HORIZONTAL});
    cui_end_box(ui);
    cui_begin_box(ui, 803, (cui_box){.width = 100, .height = 40});
    cui_end_box(ui);
    cui_end_box(ui);
    if (overlay) {
        cui_begin_portal(ui, 804, (cui_box){.background = {0, 0, 255, 255}},
                         (cui_rect){90, 0, 20, 60}, 2);
        cui_interact(ui, 804, CUI_ROLE_BUTTON, cui_string("Overlay"), false, false, 0);
        cui_end_box(ui);
    }
}
static void test_absolute_boxes(void) {
    cui_context *ui = make();
    begin(ui);
    absolute_scene(ui, false);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_bounds(ui, 803).y == 40); /* Absolute child consumes no flow space. */
    cui_rect bounds = cui_bounds(ui, 802);
    assert(bounds.x == 95 && bounds.y == 10 && bounds.w == 9 && bounds.h == 40);
    bool clipped = false, painted = false;
    for (size_t i = 0; i < list.count; i++) {
        if (list.commands[i].type == CUI_DRAW_CLIP_PUSH)
            clipped = list.commands[i].bounds.w == 100;
        if (list.commands[i].type == CUI_DRAW_RECT && list.commands[i].color.r == 255) {
            assert(clipped);
            painted = true;
        }
    }
    assert(painted);
    queue(ui, CUI_EVENT_POINTER_DOWN, 102, 20, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 102, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 0); /* Clipped tail is not interactive. */
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_DEFAULT);
    absolute_scene(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 97, 20, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 97, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 802 && cui_focused(ui) == 802);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_RESIZE_HORIZONTAL);
    absolute_scene(ui, true);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 97, 20, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 97, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 804); /* Parent layer stays below portals. */
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_DEFAULT);
    absolute_scene(ui, true);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    begin(ui);
    cui_begin_box(ui, 901, (cui_box){.width = 160, .height = 120, .padding = 20});
    cui_begin_box(ui, 902, (cui_box){.width = -1, .height = -1, .clip = true});
    cui_begin_absolute_box(ui, 903, (cui_box){.background = {1, 2, 3, 255}},
                           (cui_rect){4, 0, 9, -1});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
    bounds = cui_bounds(ui, 903);
    assert(bounds.x == 24 && bounds.y == 20 && bounds.w == 9 && bounds.h == 80);
    assert(cui_last_error(ui) == CUI_OK);
    begin(ui);
    cui_begin_absolute_box(ui, 900, (cui_box){0}, (cui_rect){0, 0, 10, 10});
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0);
    assert(cui_last_error(ui) == CUI_ERROR_LAYOUT);
    cui_destroy(ui);
}
static void test_inherited_opacity(void) {
    cui_context *ui = make();
    unsigned char rgba[] = {255, 255, 255, 255};
    begin(ui);
    cui_begin_box(ui, 910,
                  (cui_box){.width = 200,
                            .height = 150,
                            .background = {1, 0, 0, 200},
                            .opacity = .5f,
                            .custom_opacity = true});
    cui_begin_box(ui, 911,
                  (cui_box){.width = 100,
                            .height = 70,
                            .background = {2, 0, 0, 200},
                            .border = {3, 0, 0, 200},
                            .border_width = 1,
                            .opacity = .5f,
                            .custom_opacity = true});
    assert(cui_set_underlay(ui, (cui_rect){0, 0, 5, 5}, (cui_color){4, 0, 0, 200},
                            (cui_corner_radii){0}));
    cui_text(ui, cui_string("Opacity"), 10, (cui_color){5, 0, 0, 200});
    assert(cui_paint_bitmap(ui, 912,
                            (cui_bitmap_paint){.bitmap = {rgba, 1, 1, 4, 1}, .opacity = .8f},
                            (cui_box){.width = 5, .height = 5}));
    cui_end_box(ui);
    cui_begin_portal(ui, 913, (cui_box){.background = {6, 0, 0, 200}}, (cui_rect){220, 10, 20, 20},
                     1);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    unsigned found = 0;
    for (size_t i = 0; i < list.count; i++) {
        cui_draw_command d = list.commands[i];
        if (d.type == CUI_DRAW_IMAGE) {
            assert(fabsf(d.bitmap.opacity - .2f) < .0001f);
            found |= 1u << 7;
        } else if (d.type == CUI_DRAW_RECT || d.type == CUI_DRAW_BORDER ||
                   d.type == CUI_DRAW_TEXT) {
            assert(d.color.r >= 1 && d.color.r <= 6);
            assert(d.color.a == (d.color.r == 1 || d.color.r == 6 ? 100 : 50));
            found |= 1u << d.color.r;
        }
    }
    assert(found == 254);
    begin(ui);
    cui_begin_box(
        ui, 920,
        (cui_box){.width = 20, .height = 20, .background = {1, 2, 3, 255}, .custom_opacity = true});
    cui_interact(ui, 920, CUI_ROLE_BUTTON, cui_string("Invisible"), false, false, 0);
    cui_end_box(ui);
    list = cui_end_frame(ui);
    assert(list.count == 1 && list.commands[0].color.a == 0);
    size_t count;
    assert(cui_semantics(ui, &count) && count == 1); /* Opacity does not imply inert. */
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_fractional_text_metrics(void) {
    cui_context *ui = make();
    cui_size measured = cui_measure_text(ui, cui_string("one"), 10.5f);
    assert(fabsf(measured.width - 18.9f) < .001f);
    for (unsigned frame = 0; frame < 140; frame++) {
        float height = frame % 3 == 0 ? 22.652476f : 20.25f + frame * .001f;
        begin(ui);
        cui_begin_box(ui, 930, (cui_box){.width = 100});
        cui_text_with_line_height(ui, cui_string("one\ntwo"), 10.5f, (cui_color){1, 2, 3, 255},
                                  height);
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(fabsf(cui_bounds(ui, 930).h - 2 * height) < .001f);
        assert(list.count == 2 && list.commands[0].font_size == 10.5f);
        assert(fabsf(list.commands[1].bounds.y - list.commands[0].bounds.y - height) < .001f);
        assert(fabsf(list.commands[0].bounds.y - (height - measured.height) * .5f) < .001f);
    }
    begin(ui);
    cui_begin_box(ui, 931, (cui_box){.width = 25});
    cui_text_with_line_height(ui, cui_string("one two"), 10.5f, (cui_color){1, 2, 3, 255}, 21.75f);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 2 && fabsf(cui_bounds(ui, 931).h - 43.5f) < .001f);
    assert(fabsf(list.commands[1].bounds.y - list.commands[0].bounds.y - 21.75f) < .001f);
    cui_destroy(ui);
}
static void ordered_absolute_scene(cui_context *ui, bool hidden) {
    cui_begin_box(ui, 940, (cui_box){.width = 100, .height = 60, .clip = true});
    /* Register handle behavior before children, but paint it as a floating child. */
    cui_interact(ui, 941, CUI_ROLE_GROUP, cui_string("Handle"), false, false, 0);
    cui_set_semantic_role(ui, 941, CUI_ROLE_SEPARATOR);
    cui_set_semantic_details(
        ui, 941, (cui_semantic_details){.focusable = true, .cursor = CUI_CURSOR_RESIZE_HORIZONTAL});
    cui_begin_absolute_box(ui, 941, (cui_box){.background = {1, 2, 3, 255}, .inert = hidden},
                           (cui_rect){95, 0, 9, -1});
    cui_end_box(ui);
    cui_begin_box(ui, 942, (cui_box){.width = 100, .height = 60});
    cui_interact(ui, 942, CUI_ROLE_BUTTON, cui_string("Pane child"), false, false, 0);
    cui_end_box(ui);
    cui_end_box(ui);
}
static void test_layout_hit_order(void) {
    cui_context *ui = make();
    begin(ui);
    ordered_absolute_scene(ui, false);
    cui_end_frame(ui);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    assert(count == 2 && sem[0].role == CUI_ROLE_SEPARATOR);
    queue(ui, CUI_EVENT_POINTER_DOWN, 97, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 941 && cui_pressed(ui, 941));
    assert(!cui_hovered(ui, 942));
    ordered_absolute_scene(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_MOVE, 200, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 941);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_RESIZE_HORIZONTAL);
    ordered_absolute_scene(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 200, 20, 0, 0);
    begin(ui);
    ordered_absolute_scene(ui, true);
    cui_end_frame(ui);
    sem = cui_semantics(ui, &count);
    assert(count == 1 && sem[0].id == 942); /* Paint-time inert applies to early behavior. */
    queue(ui, CUI_EVENT_POINTER_DOWN, 97, 20, 0, 0);
    queue(ui, CUI_EVENT_POINTER_UP, 97, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 942);
    ordered_absolute_scene(ui, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 102, 20, 0, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 0);
    ordered_absolute_scene(ui, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_percentage_dimensions(void) {
    cui_context *ui = make();
    for (unsigned frame = 0; frame < 2; frame++) {
        float width = frame ? 300 : 200;
        begin(ui);
        cui_begin_box(ui, 960,
                      (cui_box){.width = width, .height = 100, .padding = 10, .row = true});
        cui_begin_box(
            ui, 961,
            (cui_box){.width = .25f, .height = .5f, .width_percent = true, .height_percent = true});
        cui_end_box(ui);
        cui_begin_box(
            ui, 962,
            (cui_box){.width = .75f, .height = 1, .width_percent = true, .height_percent = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        cui_rect a = cui_bounds(ui, 961), b = cui_bounds(ui, 962);
        assert(a.x == 10 && a.y == 10 && a.w == (width - 20) * .25f && a.h == 40);
        assert(b.x == 10 + a.w && b.w == (width - 20) * .75f && b.h == 80);
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
}
static void test_scoped_focus_and_consumption(void) {
    cui_context *ui = make();
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_RIGHT, 0);
    begin(ui);
    assert(!cui_event_consumed(ui, 0));
    assert(cui_consume_event(ui, 0) && cui_event_consumed(ui, 0));
    assert(cui_consume_event(ui, 0) && !cui_consume_event(ui, 1));
    control(ui, 1000, false);
    assert(cui_begin_focus_scope(ui, 1100, false));
    control(ui, 1001, false);
    control(ui, 1002, true);
    control(ui, 1003, false);
    cui_set_tab_stop(ui, 1003, false);
    assert(cui_begin_focus_scope(ui, 1101, false));
    control(ui, 1004, false);
    cui_end_focus_scope(ui);
    cui_interact(ui, 1005, CUI_ROLE_BUTTON, cui_string("inert after behavior"), false, false, 0);
    cui_begin_box(ui, 1005, (cui_box){.inert = true});
    cui_end_box(ui);
    cui_focus(ui, 1001);
    assert(cui_focus_step_within(ui, 1100, true) && cui_focused(ui) == 1004);
    assert(cui_focus_step_within(ui, 1100, true) && cui_focused(ui) == 1001);
    assert(cui_focus_step_within(ui, 1100, false) && cui_focused(ui) == 1004);
    assert(cui_focus_step_within(ui, 1101, true) && cui_focused(ui) == 1004);
    cui_focus(ui, 1000);
    assert(!cui_focus_step_within(ui, 1100, true) && cui_focused(ui) == 1000);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    assert(!cui_consume_event(ui, 0) && !cui_focus_step_within(ui, 1100, true));
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_LEFT, 0);
    begin(ui);
    assert(!cui_event_consumed(ui, 0));
    assert(cui_begin_focus_scope(ui, 1100, false));
    control(ui, 1001, false);
    cui_focus(ui, 1001);
    assert(cui_begin_focus_scope(ui, 1102, true));
    control(ui, 1006, false);
    cui_end_focus_scope(ui);
    assert(cui_focus_step_within(ui, 1100, true) && cui_focused(ui) == 1006);
    cui_end_focus_scope(ui);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static unsigned resource_collects, resource_destroys;
static void resource_collect(void *payload) {
    unsigned *value = payload;
    assert(*value == 42);
    resource_collects++;
}
static void resource_destroy(void *payload) {
    unsigned *value = payload;
    assert(*value == 42);
    resource_destroys++;
}
static void test_context_resources(void) {
    cui_context *ui = cui_create(
        (cui_config){.width = 100, .height = 100, .max_resources = 2, .resource_bytes = 8});
    assert(ui);
    assert(!cui_resource_get(ui, 1, 1, 4, resource_collect, resource_destroy));
    cui_clear_error(ui);
    assert(cui_begin_frame(ui, 100, 100, .25f));
    assert(cui_frame_time(ui) == .25 && cui_frame_delta(ui) == .25f);
    assert(!cui_reduced_motion(ui));
    cui_set_reduced_motion(ui, true);
    assert(cui_reduced_motion(ui) && cui_needs_redraw(ui));
    unsigned *a = cui_resource_get(ui, 1, 1, sizeof(*a), resource_collect, resource_destroy);
    unsigned *b = cui_resource_get(ui, 1, 2, sizeof(*b), resource_collect, resource_destroy);
    assert(a && b && a != b && !*a && !*b);
    *a = *b = 42;
    assert(cui_resource_get(ui, 1, 1, sizeof(*a), resource_collect, resource_destroy) == a);
    assert(!resource_collects && !resource_destroys);
    assert(!cui_resource_get(ui, 2, 1, 1, NULL, NULL));
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_clear_error(ui);
    assert(!cui_resource_get(ui, 1, 1, 3, resource_collect, resource_destroy));
    assert(cui_last_error(ui) == CUI_ERROR_LIFECYCLE);
    cui_clear_error(ui);
    cui_end_frame(ui);
    /* Failed begin does not reclaim payloads or advance time. */
    assert(!cui_begin_frame(ui, 100, 100, NAN));
    assert(cui_frame_time(ui) == .25 && !resource_collects);
    cui_clear_error(ui);
    assert(cui_begin_frame(ui, 100, 100, .5f));
    assert(resource_collects == 2 && resource_destroys == 0 && cui_frame_time(ui) == .75);
    assert(cui_resource_get(ui, 1, 1, 4, resource_collect, resource_destroy) == a);
    cui_end_frame(ui);
    assert(cui_begin_frame(ui, 100, 100, 0));
    assert(resource_collects == 3 && resource_destroys == 1);
    /* Untouched previous-frame resource has released both slot and bytes. */
    unsigned *c = cui_resource_get(ui, 2, 1, 4, resource_collect, resource_destroy);
    assert(c && !*c);
    *c = 42;
    assert(cui_resource_get(ui, 1, 1, 4, resource_collect, resource_destroy) == a);
    cui_end_frame(ui);
    cui_destroy(ui);
    assert(resource_destroys == 3);
    assert(!cui_create((cui_config){.max_resources = SIZE_MAX}));
}
static void test_bitmap_underlay(void) {
    cui_context *ui = make();
    unsigned char pixels[] = {255, 0, 0, 255, 0, 0, 255, 128};
    cui_bitmap_paint paint = {.bitmap = {pixels, 1, 2, 4, 7}, .opacity = .8f};
    for (unsigned pass = 0; pass < 2; ++pass) {
        float width = pass ? 160 : 80;
        begin(ui);
        cui_begin_box(ui, 1200,
                      (cui_box){.width = width,
                                .height = 40,
                                .background = {10, 20, 30, 255},
                                .opacity = .5f,
                                .custom_opacity = true});
        assert(cui_set_bitmap_underlay(ui,
                                       (cui_underlay_layout){.bounds = {2, 3, -4, -6},
                                                             .grow_width = true,
                                                             .grow_height = true},
                                       paint, (cui_corner_radii){2, 3, 4, 5}));
        cui_bitmap_paint invalid = paint;
        invalid.source.w = 2;
        invalid.source.h = 2;
        assert(
            !cui_set_bitmap_underlay(ui, (cui_underlay_layout){0}, invalid, (cui_corner_radii){0}));
        cui_text(ui, cui_string("foreground"), 12, (cui_color){255, 255, 255, 255});
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        size_t image = SIZE_MAX, text = SIZE_MAX;
        for (size_t i = 0; i < draw.count; ++i) {
            if (draw.commands[i].type == CUI_DRAW_IMAGE)
                image = i;
            if (draw.commands[i].type == CUI_DRAW_TEXT)
                text = i;
        }
        assert(image != SIZE_MAX && image < text && image > 0);
        assert(draw.commands[image - 1].type == CUI_DRAW_CLIP_PUSH &&
               draw.commands[image + 1].type == CUI_DRAW_CLIP_POP);
        const cui_draw_command *d = &draw.commands[image];
        assert(d->bounds.x == 2 && d->bounds.y == 3 && d->bounds.w == width - 4 &&
               d->bounds.h == 34);
        assert(d->bitmap.bitmap.pixels == pixels && d->bitmap.source.h == 2 &&
               d->bitmap.bitmap.revision == 7 && fabsf(d->bitmap.opacity - .4f) < .001f);
        assert(d->custom_corners && d->corner_radii.bottom_right == 5);
    }
    begin(ui);
    cui_begin_box(ui, 1200, (cui_box){.width = 80, .height = 40});
    assert(cui_set_bitmap_underlay(ui, (cui_underlay_layout){.bounds = {0, 0, 20, 20}}, paint,
                                   (cui_corner_radii){0}));
    assert(cui_set_underlay(ui, (cui_rect){0, 0, 10, 10}, (cui_color){1, 2, 3, 255},
                            (cui_corner_radii){0}));
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    for (size_t i = 0; i < draw.count; ++i)
        assert(draw.commands[i].type != CUI_DRAW_IMAGE);
    cui_destroy(ui);
}
static void test_semantic_parent_query(void) {
    cui_context *ui = make();
    assert(!cui_semantic_parent(NULL, 1));
    for (unsigned frame = 0; frame < 2; frame++) {
        begin(ui);
        assert(!cui_semantic_parent(ui, 102));
        cui_id parent = frame ? 104 : 100;
        cui_begin_box(ui, parent, (cui_box){.width = 200, .height = 100});
        cui_interact(ui, parent, CUI_ROLE_GROUP, cui_string("Parent"), false, false, 0);
        cui_begin_box(ui, 101, (cui_box){.width = 100, .height = 60});
        cui_begin_box(ui, 102, (cui_box){.width = 40, .height = 20});
        cui_interact(ui, 102, CUI_ROLE_RADIO, cui_string("Child"), false, false, 0);
        cui_end_box(ui);
        cui_begin_box(ui, 103, (cui_box){.width = 40, .height = 20});
        cui_interact(ui, 103, CUI_ROLE_LABEL, cui_string("Explicit"), false, false, 0);
        cui_set_semantic_details(ui, 103, (cui_semantic_details){.parent = 999});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_semantic_parent(ui, 102) == parent);
        assert(cui_semantic_parent(ui, 103) == 999);
        assert(!cui_semantic_parent(ui, parent));
        assert(!cui_semantic_parent(ui, 555) && !cui_semantic_parent(ui, 0));
    }
    cui_destroy(ui);
}
static void test_semantic_popup(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 16, .resource_bytes = 16});
    assert(ui);
    for (unsigned frame = 0; frame < 3; ++frame) {
        begin(ui);
        cui_begin_box(ui, 90, (cui_box){.layout_only = true, .width = 10, .height = 10});
        cui_interact(ui, 90, CUI_ROLE_BUTTON, cui_string("Discard"), false, false, 0);
        assert(!cui_set_semantic_popup_v1(ui, 90, CUI_SEMANTIC_POPUP_LISTBOX));
        assert(!cui_set_semantic_expandable_v1(ui, 90, true));
        cui_end_box(ui);
        cui_begin_box(ui, 100, (cui_box){.width = 80, .height = 24});
        cui_interact(ui, 100, CUI_ROLE_BUTTON, cui_string("Options"), false, false, 0);
        cui_set_semantic_details(ui, 100,
                                 (cui_semantic_details){.controls = frame == 2 ? 100 : 101});
        assert(!cui_set_semantic_popup_v1(ui, 100, (cui_semantic_popup)99));
        assert(!cui_set_semantic_popup_v1(ui, 101, CUI_SEMANTIC_POPUP_MENU));
        assert(!cui_set_semantic_expandable_v1(ui, 101, true));
        if (frame != 1)
            assert(cui_set_semantic_popup_v1(ui, 100, CUI_SEMANTIC_POPUP_LISTBOX));
        assert(cui_set_semantic_expandable_v1(ui, 100, true));
        if (frame != 1)
            assert(cui_set_semantic_expandable_v1(ui, 100, false));
        assert(cui_semantic_popup_v1(ui, 0) == CUI_SEMANTIC_POPUP_NONE);
        assert(!cui_semantic_expandable_v1(ui, 0));
        cui_end_box(ui);
        cui_end_frame(ui);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        assert(count == 1 && nodes[0].id == 100 && !nodes[0].details.expanded);
        assert(cui_semantic_popup_v1(ui, 0) ==
               (frame == 0 ? CUI_SEMANTIC_POPUP_LISTBOX : CUI_SEMANTIC_POPUP_NONE));
        assert(cui_semantic_popup_v1(ui, 1) == CUI_SEMANTIC_POPUP_NONE);
        assert(cui_semantic_expandable_v1(ui, 0) == (frame != 2));
        assert(!cui_semantic_expandable_v1(ui, 1));
    }
    const struct {
        cui_id controls;
        bool expanded, published;
    } dialogs[] = {{0, false, true}, {101, true, true}, {0, true, false}, {100, false, false}};
    for (size_t j = 0; j < sizeof dialogs / sizeof *dialogs; ++j) {
        begin(ui);
        cui_begin_box(ui, 100, (cui_box){.width = 80, .height = 24});
        cui_interact(ui, 100, CUI_ROLE_LINK, cui_string("More details"), false, false, 0);
        cui_set_semantic_details(ui, 100,
                                 (cui_semantic_details){.controls = dialogs[j].controls,
                                                        .expanded = dialogs[j].expanded});
        assert(cui_set_semantic_popup_v1(ui, 100, CUI_SEMANTIC_POPUP_DIALOG));
        cui_end_box(ui);
        cui_begin_box(ui, 102, (cui_box){.width = 80, .height = 24});
        cui_interact(ui, 102, CUI_ROLE_TEXTBOX, cui_string("Search"), false, false, 0);
        assert(!cui_set_semantic_popup_v1(ui, 102, CUI_SEMANTIC_POPUP_DIALOG));
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_semantic_popup_v1(ui, 0) ==
               (dialogs[j].published ? CUI_SEMANTIC_POPUP_DIALOG : CUI_SEMANTIC_POPUP_NONE));
        assert(cui_semantic_expandable_v1(ui, 0) == dialogs[j].published);
        assert(cui_semantic_popup_v1(ui, 1) == CUI_SEMANTIC_POPUP_NONE);
    }
    cui_destroy(ui);

    ui = cui_create((cui_config){.max_elements = 16, .resource_bytes = 15});
    assert(ui);
    begin(ui);
    cui_begin_box(ui, 100, (cui_box){.width = 80, .height = 24});
    cui_interact(ui, 100, CUI_ROLE_LINK, cui_string("Actions"), false, false, 0);
    cui_set_semantic_details(ui, 100, (cui_semantic_details){.controls = 101});
    assert(!cui_set_semantic_popup_v1(ui, 100, CUI_SEMANTIC_POPUP_MENU));
    assert(!cui_set_semantic_expandable_v1(ui, 100, true));
    assert(cui_set_semantic_popup_v1(ui, 100, CUI_SEMANTIC_POPUP_NONE));
    assert(cui_set_semantic_expandable_v1(ui, 100, false));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && cui_semantic_popup_v1(ui, 0) == CUI_SEMANTIC_POPUP_NONE);
    assert(!cui_semantic_expandable_v1(ui, 0));
    cui_destroy(ui);
}
static void test_semantic_toggle_button(void) {
    for (size_t bytes = 15; bytes <= 16; ++bytes) {
        cui_context *ui = cui_create((cui_config){.max_elements = 16, .resource_bytes = bytes});
        assert(ui && !cui_semantic_toggle_button_v1(ui, 0));
        const bool available = bytes == 16;
        for (unsigned frame = 0; frame < 5; ++frame) {
            begin(ui);
            cui_begin_box(ui, 99, (cui_box){.inert = true, .width = 10, .height = 10});
            cui_interact(ui, 99, CUI_ROLE_BUTTON, cui_string("Inert"), false, false, 0);
            assert(!cui_set_semantic_toggle_button_v1(ui, 99, true));
            cui_end_box(ui);
            cui_begin_box(ui, 100, (cui_box){.width = 80, .height = 24});
            const bool disabled = frame == 1;
            const bool pressed = frame == 1 || frame == 2;
            cui_interact(ui, 100, CUI_ROLE_BUTTON, cui_string("Primary"), disabled, pressed, 0);
            cui_set_semantic_details(ui, 100, (cui_semantic_details){.controls = 102});
            if (frame != 2) {
                assert(cui_set_semantic_toggle_button_v1(ui, 100, true) == available);
                if (frame == 3)
                    assert(cui_set_semantic_toggle_button_v1(ui, 100, false));
                if (frame == 4)
                    assert(cui_set_semantic_role(ui, 100, CUI_ROLE_LINK));
            }
            assert(cui_set_semantic_popup_v1(ui, 100, CUI_SEMANTIC_POPUP_MENU) == available);
            assert(!cui_semantic_toggle_button_v1(ui, 0));
            cui_end_box(ui);
            cui_begin_box(ui, 101, (cui_box){.width = 80, .height = 24});
            cui_interact(ui, 101, CUI_ROLE_CHECKBOX, cui_string("Ordinary"), false, true, 0);
            assert(!cui_set_semantic_toggle_button_v1(ui, 101, true));
            assert(!cui_set_semantic_toggle_button_v1(ui, 102, true));
            cui_end_box(ui);
            cui_end_frame(ui);
            if (cui_last_error(ui) != CUI_OK) {
                cui_diagnostic detail = {0};
                (void)cui_first_diagnostic(ui, &detail);
                fprintf(stderr, "toggle case budget=%zu frame=%u error=%d operation=%s\n", bytes,
                        frame, cui_last_error(ui), detail.operation);
            }
            assert(cui_last_error(ui) == CUI_OK);
            size_t count;
            const cui_semantic *nodes = cui_semantics(ui, &count);
            assert(count == 2 && nodes[0].id == 100 && nodes[1].id == 101);
            assert(nodes[0].checked == pressed && nodes[0].disabled == disabled);
            assert(cui_semantic_toggle_button_v1(ui, 0) == (available && frame < 2));
            assert(!cui_semantic_toggle_button_v1(ui, 1) && !cui_semantic_toggle_button_v1(ui, 2));
            assert(cui_semantic_popup_v1(ui, 0) ==
                   (available ? CUI_SEMANTIC_POPUP_MENU : CUI_SEMANTIC_POPUP_NONE));
            assert(cui_semantic_expandable_v1(ui, 0) == available);
        }
        cui_destroy(ui);
    }
}
static void test_semantic_active_option(void) {
    cui_context *ui = make();
    const struct {
        cui_role owner;
        bool clip_option, disable_option, omit_option, wrong_parent, unfocused, clear;
        bool outside_group, no_proposal;
        cui_id active;
    } cases[] = {
        {.owner = CUI_ROLE_TEXTBOX, .active = 102},
        {.owner = CUI_ROLE_TEXTBOX, .clip_option = true},
        {.owner = CUI_ROLE_TEXTBOX, .disable_option = true},
        {.owner = CUI_ROLE_TEXTBOX, .omit_option = true},
        {.owner = CUI_ROLE_TEXTBOX, .wrong_parent = true},
        {.owner = CUI_ROLE_TEXTBOX, .unfocused = true},
        {.owner = CUI_ROLE_TEXTBOX, .clear = true},
        {.owner = CUI_ROLE_GROUP, .active = 102},
        {.owner = CUI_ROLE_GROUP, .wrong_parent = true},
        {.owner = CUI_ROLE_GROUP, .outside_group = true},
        {.owner = CUI_ROLE_TEXTBOX, .no_proposal = true},
        {.owner = CUI_ROLE_TEXTBOX, .active = 102},
    };
    assert(!cui_semantic_active_option_v1(ui, 0));
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        begin(ui);
        /* This semantic is discarded during finalization. The owner's sidecar
         * entry must follow its semantic index when Core compacts the snapshot. */
        cui_begin_box(ui, 90, (cui_box){.layout_only = true, .width = 10, .height = 10});
        cui_interact(ui, 90, CUI_ROLE_LABEL, cui_string("Discard"), false, false, 0);
        cui_end_box(ui);
        cui_begin_box(ui, 100, (cui_box){.width = 200, .height = 80});
        cui_interact(ui, 100, cases[i].owner, cui_string("Owner"), false, false, 0);
        cui_set_semantic_details(ui, 100,
                                 (cui_semantic_details){.controls = 101, .focusable = true});
        assert(!cui_set_semantic_active_option_v1(ui, 100, 100));
        if (!cases[i].no_proposal)
            assert(cui_set_semantic_active_option_v1(ui, 100, 102));
        if (cases[i].clear)
            assert(cui_set_semantic_active_option_v1(ui, 100, 0));
        const bool contains_list = cases[i].owner == CUI_ROLE_GROUP && !cases[i].outside_group;
        if (!contains_list)
            cui_end_box(ui);
        cui_begin_box(ui, 101, (cui_box){.width = 200, .height = 40, .clip = true});
        cui_interact(ui, 101, CUI_ROLE_LISTBOX, cui_string("Choices"), false, false, 0);
        if (cases[i].clip_option) {
            cui_begin_box(ui, 0, (cui_box){.height = 55});
            cui_end_box(ui);
        }
        if (!cases[i].omit_option) {
            cui_begin_box(ui, 102, (cui_box){.width = 80, .height = 24});
            cui_interact(ui, 102, CUI_ROLE_OPTION, cui_string("Option"), cases[i].disable_option,
                         false, 0);
            if (cases[i].wrong_parent)
                cui_set_semantic_details(ui, 102, (cui_semantic_details){.parent = 93});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        if (contains_list)
            cui_end_box(ui);
        cui_focus(ui, cases[i].unfocused ? 0 : 100);
        assert(!cui_semantic_active_option_v1(ui, 0));
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        for (size_t j = 0; j < count; ++j) {
            assert(nodes[j].id != 90);
            assert(cui_semantic_active_option_v1(ui, j) ==
                   (nodes[j].id == 100 ? cases[i].active : 0));
        }
        assert(cui_focused(ui) == (cases[i].unfocused ? 0 : 100));
    }
    cui_destroy(ui);

    ui = cui_create((cui_config){.max_elements = 16, .resource_bytes = 16});
    assert(ui);
    begin(ui);
    cui_begin_box(ui, 100, (cui_box){.width = 80, .height = 24});
    cui_interact(ui, 100, CUI_ROLE_TEXTBOX, cui_string("Owner"), false, false, 0);
    assert(!cui_set_semantic_active_option_v1(ui, 100, 102));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && !cui_semantic_active_option_v1(ui, 0));
    cui_destroy(ui);
}
static void test_unpainted_semantic_does_not_own_ancestor(void) {
    cui_context *ui = make();
    for (int painted = 0; painted < 2; painted++) {
        begin(ui);
        cui_begin_box(ui, 1000, (cui_box){.width = 200});
        cui_interact(ui, 1000, CUI_ROLE_GROUP, cui_string("Root"), false, false, 0);
        cui_begin_box(ui, 2000, (cui_box){.width = 200});
        /* Behavior registers before its eventual layout. An unpainted control
         * must not become the semantic owner of this surrounding box. */
        cui_interact(ui, 3000, CUI_ROLE_SCROLLBAR, cui_string("Scroll"), false, false, 0);
        cui_set_semantic_details(ui, 3000, (cui_semantic_details){.parent = 4000});
        cui_interact(ui, 4000, CUI_ROLE_GROUP, cui_string("Content"), false, false, 0);
        cui_begin_box(ui, 4000, (cui_box){.width = 100, .height = 30});
        cui_end_box(ui);
        if (painted) {
            cui_begin_box(ui, 3000, (cui_box){.width = 100, .height = 10});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_semantic_parent(ui, 4000) == 1000);
        assert(cui_semantic_parent(ui, 3000) == 4000);
        assert(!cui_semantic_parent(ui, 1000));
    }
    cui_destroy(ui);
}
static void test_painted_semantic_parent_alias_order(void) {
    cui_context *ui = make();
    /* Both semantics resolve to the same painted box. The nearest painted
       ancestor uses the first matching semantic in submission order. */
    const cui_id aliases[] = {76894, 86448};
    for (size_t frame = 0; frame < 2; ++frame) {
        begin(ui);
        cui_interact(ui, aliases[frame], CUI_ROLE_GROUP, cui_string("First"), false, false, 0);
        cui_interact(ui, aliases[1 - frame], CUI_ROLE_GROUP, cui_string("Second"), false, false, 0);
        cui_begin_box(ui, aliases[0], (cui_box){.width = 80, .height = 40});
        cui_begin_box(ui, 409, (cui_box){.width = 80, .height = 30});
        cui_interact(ui, 409, CUI_ROLE_BUTTON, cui_string("Child"), false, false, 0);
        cui_end_box(ui);
        cui_end_box(ui);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && cui_semantic_parent(ui, 409) == aliases[frame]);
    }
    cui_destroy(ui);
}
static void test_pointer_click_metadata(void) {
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    for (unsigned clicks = 0; clicks < 5; clicks++)
        assert(cui_queue_event(ui,
                               (cui_event){.type = CUI_EVENT_POINTER_DOWN, .click_count = clicks}));
    assert(cui_begin_frame(ui, 200, 100, 0));
    size_t count = 0;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 5);
    for (size_t i = 0; i < count; i++)
        assert(events[i].click_count == i && events[i].type == CUI_EVENT_POINTER_DOWN);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_metrics_revision(void) {
    cui_context *a = make(), *b = make();
    assert(cui_text_metrics_revision(NULL) == 0);
    assert(cui_text_metrics_revision(a) == 1 && cui_text_metrics_revision(b) == 1);
    cui_text_metrics_changed(NULL);
    cui_text_metrics_changed(a);
    assert(cui_text_metrics_revision(a) == 2 && cui_text_metrics_revision(b) == 1);
    begin(a);
    cui_text_metrics_changed(a);
    assert(cui_text_metrics_revision(a) == 2);
    (void)cui_end_frame(a);
    assert(cui_text_metrics_revision(a) == 2);
    cui_text_metrics_changed(a);
    cui_text_metrics_changed(a);
    assert(cui_text_metrics_revision(a) == 4);
    cui_destroy(a);
    cui_destroy(b);
}
static void test_mesh_contract(void) {
    cui_mesh_vertex vertices[] = {{0, 0, 0, 0}, {10, 0, .5f, 0}, {10, 20, 1, 1}};
    cui_mesh_vertex original[3];
    memcpy(original, vertices, sizeof vertices);
    cui_mesh_paint paint = {.vertices = vertices,
                            .vertex_count = 3,
                            .origin_x = 3,
                            .origin_y = 4,
                            .scale = 2,
                            .color = {.2f, .1f, .05f, .4f}};
    assert(cui_mesh_valid(paint));
    cui_context *ui = make();
    assert(!cui_paint_mesh(ui, 900, paint, (cui_box){0}));
    for (unsigned phase = 0; phase < 2; ++phase) {
        begin(ui);
        cui_begin_box(ui, 800,
                      (cui_box){.width = 180,
                                .height = 130,
                                .padding = 11 + phase * 5,
                                .clip = true,
                                .custom_opacity = true,
                                .opacity = .5f});
        assert(cui_paint_mesh(ui, 900, paint, (cui_box){.background = {12, 24, 36, 255}}));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect box = cui_bounds(ui, 900);
        assert(fabsf(box.w - 20) < .1f && fabsf(box.h - 40) < .1f);
        size_t mesh_index = SIZE_MAX;
        for (size_t n = 0; n < list.count; ++n)
            if (list.commands[n].type == CUI_DRAW_MESH) {
                assert(mesh_index == SIZE_MAX);
                mesh_index = n;
            }
        assert(mesh_index != SIZE_MAX && mesh_index > 0 && mesh_index + 1 < list.count);
        const cui_draw_command *mesh = &list.commands[mesh_index];
        assert(list.commands[mesh_index - 1].type == CUI_DRAW_RECT);
        assert(list.commands[mesh_index + 1].type == CUI_DRAW_CLIP_POP);
        assert(mesh->mesh.vertices == vertices && mesh->mesh.vertex_count == 3);
        assert(mesh->mesh.scale == 2);
        assert(fabsf(mesh->mesh.origin_x - box.x - 3) < .01f);
        assert(fabsf(mesh->mesh.origin_y - box.y - 4) < .01f);
        assert(fabsf(mesh->bounds.x - box.x - 3) < .01f);
        assert(fabsf(mesh->bounds.y - box.y - 4) < .01f);
        assert(mesh->bounds.w == 20 && mesh->bounds.h == 40);
        assert(fabsf(mesh->mesh.color.r - .1f) < .001f);
        assert(fabsf(mesh->mesh.color.g - .05f) < .001f);
        assert(fabsf(mesh->mesh.color.b - .025f) < .001f);
        assert(fabsf(mesh->mesh.color.a - .2f) < .001f);
        assert(!memcmp(vertices, original, sizeof vertices));
    }
    begin(ui);
    cui_begin_box(ui, 800, (cui_box){.layout_only = true});
    assert(cui_paint_mesh(ui, 900, paint, (cui_box){0}));
    cui_end_box(ui);
    cui_draw_list hidden = cui_end_frame(ui);
    for (size_t n = 0; n < hidden.count; ++n)
        assert(hidden.commands[n].type != CUI_DRAW_MESH);
    cui_destroy(ui);
    cui_mesh_paint invalid = paint;
    invalid.vertex_count = 4;
    assert(!cui_mesh_valid(invalid));
    invalid.vertex_count = SIZE_MAX;
    assert(!cui_mesh_valid(invalid));
    invalid = paint;
    invalid.vertices = NULL;
    assert(!cui_mesh_valid(invalid));
    invalid = paint;
    invalid.scale = 0;
    assert(!cui_mesh_valid(invalid));
    invalid.scale = FLT_MAX;
    assert(!cui_mesh_valid(invalid));
    invalid = paint;
    invalid.color.a = 2;
    assert(!cui_mesh_valid(invalid));
    invalid.color.a = NAN;
    assert(!cui_mesh_valid(invalid));
    invalid = paint;
    invalid.color.r = INFINITY;
    assert(!cui_mesh_valid(invalid));
    vertices[1].s = INFINITY;
    assert(!cui_mesh_valid(paint));
    vertices[1] = original[1];
    vertices[1].x = NAN;
    assert(!cui_mesh_valid(paint));
    memcpy(vertices, original, sizeof vertices);
    ui = cui_create((cui_config){
        .width = 300, .height = 200, .max_elements = 64, .max_commands = 1, .frame_bytes = 2048});
    assert(ui);
    begin(ui);
    assert(!cui_paint_mesh(ui, 900, invalid, (cui_box){0}));
    assert(cui_paint_mesh(ui, 900, paint, (cui_box){.background = {1, 2, 3, 255}}));
    cui_draw_list exhausted = cui_end_frame(ui);
    assert(exhausted.count == 0 && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
}
static void touch(cui_context *ui, cui_event_type type, uint64_t id, float x, float y) {
    assert(cui_queue_event(
        ui,
        (cui_event){
            .type = type, .pointer_type = CUI_POINTER_TOUCH, .pointer_id = id, .x = x, .y = y}));
}
static void test_touch_lifecycle(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 42, 10, 10);
    begin(ui);
    assert(control(ui, 1, false).pressed);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_UP, 42, 10, 10);
    begin(ui);
    assert(control(ui, 1, false).activated);
    assert(cui_interaction_state(ui, 1).activated);
    assert(cui_interaction_state(ui, 1).activated);
    cui_set_semantic_details(ui, 1,
                             (cui_semantic_details){.expanded = true,
                                                    .controls = 91,
                                                    .scrollable = true,
                                                    .scroll_y = 17,
                                                    .scroll_max_y = 80});
    assert(cui_set_gestures(ui, 1, true, false));
    assert(cui_set_touch_drag_priority(ui, 1, true));
    assert(cui_set_cursor(ui, 1, CUI_CURSOR_CROSSHAIR));
    size_t semantic_count;
    const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
    assert(semantic_count == 1 && semantics[0].role == CUI_ROLE_BUTTON);
    assert(semantics[0].details.expanded && semantics[0].details.controls == 91);
    assert(semantics[0].details.scrollable && semantics[0].details.scroll_y == 17);
    assert(semantics[0].details.scroll_max_y == 80 && semantics[0].details.gesture_pan);
    assert(!semantics[0].details.gesture_zoom && semantics[0].details.touch_drag_priority);
    cui_end_frame(ui);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_CROSSHAIR);
    touch(ui, CUI_EVENT_POINTER_DOWN, 42, 10, 10);
    touch(ui, CUI_EVENT_POINTER_DOWN, 99, 20, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 42, 10, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 99, 20, 10);
    begin(ui);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 42, 10, 10);
    touch(ui, CUI_EVENT_CANCEL, 42, 10, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 42, 10, 10);
    begin(ui);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 42, 10, 10);
    touch(ui, CUI_EVENT_POINTER_MOVE, 42, 10, 22);
    touch(ui, CUI_EVENT_POINTER_MOVE, 42, 10, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 42, 10, 10);
    begin(ui);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void handoff_region(cui_context *ui) {
    cui_interact(ui, 71, CUI_ROLE_REGION, cui_string("Touch handoff"), false, false, 0);
    cui_set_semantic_details(
        ui, 71, (cui_semantic_details){.focusable = true, .scrollable = true, .scroll_max_y = 200});
    cui_begin_box(ui, 71, (cui_box){.width = 200, .height = 160});
    cui_end_box(ui);
}
static void test_touch_handoff_order(void) {
    cui_context *ui = make();
    begin(ui);
    handoff_region(ui);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 101, 20, 80);
    begin(ui);
    handoff_region(ui);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_MOVE, 101, 20, 50);
    begin(ui);
    size_t count = 0;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 2 && events[0].type == CUI_EVENT_CANCEL);
    assert(events[0].pointer_type == CUI_POINTER_TOUCH && events[0].pointer_id == 101);
    assert(cui_event_target(ui, 0) == 71 && !cui_event_consumed(ui, 0));
    assert(events[1].type == CUI_EVENT_SCROLL &&
           events[1].scroll_phase == CUI_SCROLL_PHASE_STARTED);
    assert(events[1].dy == -30 && cui_event_target(ui, 1) == 71);
    assert(!cui_event_consumed(ui, 1) && !cui_event_activation(ui, 0) &&
           !cui_event_activation(ui, 1));
    handoff_region(ui);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_UP, 101, 20, 50);
    begin(ui);
    events = cui_frame_events(ui, &count);
    assert(count == 1 && events[0].scroll_phase == CUI_SCROLL_PHASE_ENDED);
    assert(cui_event_target(ui, 0) == 71 && !cui_event_activation(ui, 0));
    handoff_region(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_touch_device_identity(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 41,
                                           .pointer_device = 11,
                                           .x = 10,
                                           .y = 10}));
    begin(ui);
    assert(control(ui, 1, false).pressed);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 41,
                                           .pointer_device = 22,
                                           .x = 20,
                                           .y = 10}));
    begin(ui);
    assert(!control(ui, 1, false).pressed);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 41,
                                           .pointer_device = 22,
                                           .x = 20,
                                           .y = 10}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .pointer_id = 41,
                                           .pointer_device = 11,
                                           .x = 10,
                                           .y = 10}));
    begin(ui);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 41, 10, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 41, 10, 10);
    begin(ui);
    assert(control(ui, 1, false).activated);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_touch_modal(void) {
    cui_context *ui = make();
    begin(ui);
    modal_frame(ui, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 1, 10, 10);
    touch(ui, CUI_EVENT_POINTER_UP, 1, 10, 10);
    begin(ui);
    assert(cui_event_target(ui, 0) == 100);
    modal_frame(ui, false);
    assert(!cui_interaction_state(ui, 1).activated);
    cui_end_frame(ui);
    cui_rect modal_control = cui_bounds(ui, 2);
    touch(ui, CUI_EVENT_POINTER_DOWN, 2, modal_control.x + 5, modal_control.y + 5);
    touch(ui, CUI_EVENT_POINTER_UP, 2, modal_control.x + 5, modal_control.y + 5);
    begin(ui);
    modal_frame(ui, false);
    assert(cui_interaction_state(ui, 2).activated);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_touch_scroll_chain(void) {
    cui_context *ui = make();
    begin(ui);
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 1, 20, 40);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 20, 35);
    begin(ui);
    assert(cui_frame_events(ui, NULL)[1].type == CUI_EVENT_POINTER_MOVE);
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 20, 20);
    begin(ui);
    const cui_event *e = cui_frame_events(ui, NULL);
    assert(e[0].type == CUI_EVENT_SCROLL && e[0].dy == -20 && e[0].scroll_precise);
    float pointer_x, pointer_y;
    assert(cui_pointer_position(ui, &pointer_x, &pointer_y));
    assert(pointer_x == 20 && pointer_y == 20);
    assert(cui_event_target(ui, 0) == 20);
    scroll_regions(ui, 100, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 20, 10);
    begin(ui);
    assert(cui_event_target(ui, 0) == 10);
    assert(cui_frame_events(ui, NULL)[0].dy == -10);
    scroll_regions(ui, 100, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_UP, 1, 20, 10);
    begin(ui);
    assert(cui_frame_events(ui, NULL)[0].type == CUI_EVENT_SCROLL);
    assert(cui_frame_events(ui, NULL)[0].scroll_phase == CUI_SCROLL_PHASE_ENDED);
    scroll_regions(ui, 50, true);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 2, 20, 40);
    touch(ui, CUI_EVENT_POINTER_MOVE, 2, 20, 10);
    begin(ui);
    assert(cui_frame_events(ui, NULL)[1].type == CUI_EVENT_POINTER_MOVE);
    assert(cui_event_target(ui, 1) == 30); /* Popup drag cannot scroll underneath. */
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void viewport(cui_context *ui, bool zoom, bool disabled) {
    cui_begin_box(ui, 1, (cui_box){.width = 200, .height = 160});
    cui_interact(ui, 1, CUI_ROLE_REGION, cui_string("Viewport"), disabled, false, 0);
    assert(cui_set_gestures(ui, 1, true, zoom));
    assert(cui_set_cursor(ui, 1, CUI_CURSOR_GRAB));
    cui_end_box(ui);
}
static void test_touch_viewport(void) {
    cui_context *ui = make();
    begin(ui);
    viewport(ui, false, false);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 30, .y = 30}));
    begin(ui);
    viewport(ui, false, false);
    assert(cui_interaction_state(ui, 1).hovered);
    cui_end_frame(ui);
    assert(cui_pointer_cursor(ui) == CUI_CURSOR_GRAB);
    touch(ui, CUI_EVENT_POINTER_DOWN, 1, 20, 20);
    touch(ui, CUI_EVENT_POINTER_DOWN, 2, 40, 20);
    touch(ui, CUI_EVENT_POINTER_MOVE, 2, 60, 20);
    begin(ui);
    assert(cui_event_consumed(ui, 2));
    viewport(ui, true, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_MOVE, 2, 100, 20);
    begin(ui);
    const cui_event *e = cui_frame_events(ui, NULL);
    assert(e[0].type == CUI_EVENT_GESTURE && cui_event_target(ui, 0) == 1);
    assert(e[0].gesture_scale == 2 && e[0].x == 60 && e[0].dx == 20);
    assert(cui_event_gesture_contacts(ui, 0) == 2);
    viewport(ui, true, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_CANCEL, 2, 0, 0);
    begin(ui);
    e = cui_frame_events(ui, NULL);
    assert(e[0].type == CUI_EVENT_GESTURE && e[0].gesture_scale == 1);
    assert(e[0].scroll_phase == CUI_SCROLL_PHASE_CANCELLED);
    assert(cui_event_gesture_contacts(ui, 0) == 2);
    viewport(ui, true, true);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 40, 20);
    begin(ui);
    assert(cui_event_consumed(ui, 0));
    viewport(ui, true, true);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_touch_viewport_pan_threshold(void) {
    cui_context *ui = make();
    begin(ui);
    viewport(ui, true, false);
    cui_end_frame(ui);

    touch(ui, CUI_EVENT_POINTER_DOWN, 1, 20, 25);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 23, 21);
    begin(ui);
    const cui_event *events = cui_frame_events(ui, NULL);
    assert(events[1].type == CUI_EVENT_POINTER_MOVE);
    viewport(ui, true, false);
    cui_end_frame(ui);

    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 26, 17);
    touch(ui, CUI_EVENT_POINTER_MOVE, 1, 26, 14);
    touch(ui, CUI_EVENT_POINTER_UP, 1, 26, 14);
    begin(ui);
    events = cui_frame_events(ui, NULL);
    assert(events[0].type == CUI_EVENT_GESTURE && cui_event_target(ui, 0) == 1);
    assert(events[0].scroll_phase == CUI_SCROLL_PHASE_STARTED && events[0].dx == 6 &&
           events[0].dy == -8 && events[0].gesture_scale == 1);
    assert(events[1].type == CUI_EVENT_GESTURE &&
           events[1].scroll_phase == CUI_SCROLL_PHASE_MOVED && events[1].dx == 0 &&
           events[1].dy == -3);
    assert(events[2].type == CUI_EVENT_GESTURE &&
           events[2].scroll_phase == CUI_SCROLL_PHASE_ENDED && events[2].dx == 0 &&
           events[2].dy == 0);
    for (size_t i = 0; i < 3; i++)
        assert(cui_event_gesture_contacts(ui, i) == 1);
    viewport(ui, true, false);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_GESTURE,
                                           .pointer_type = CUI_POINTER_TOUCH,
                                           .gesture_scale = 1}));
    begin(ui);
    assert(cui_frame_events(ui, NULL)[0].type == CUI_EVENT_GESTURE);
    assert(cui_event_gesture_contacts(ui, 0) == 0);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_touch_extreme_coordinates(void) {
    cui_context *ui = make();
    begin(ui);
    viewport(ui, true, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 1, 20, 20);
    touch(ui, CUI_EVENT_POINTER_DOWN, 2, 20.002f, 20);
    touch(ui, CUI_EVENT_POINTER_MOVE, 2, FLT_MAX, FLT_MAX);
    touch(ui, CUI_EVENT_POINTER_MOVE, 2, -FLT_MAX, -FLT_MAX);
    begin(ui);
    const cui_event *events = cui_frame_events(ui, NULL);
    for (size_t n = 2; n < 4; n++) {
        assert(events[n].type == CUI_EVENT_GESTURE);
        assert(isfinite(events[n].dx) && isfinite(events[n].dy));
        assert(isfinite(events[n].x) && isfinite(events[n].y));
        assert(isfinite(events[n].gesture_scale));
    }
    assert(events[2].gesture_scale == FLT_MAX);
    viewport(ui, true, false);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
    begin(ui);
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_DOWN, 3, 20, 40);
    touch(ui, CUI_EVENT_POINTER_MOVE, 3, FLT_MAX, FLT_MAX);
    touch(ui, CUI_EVENT_POINTER_MOVE, 3, -FLT_MAX, -FLT_MAX);
    begin(ui);
    events = cui_frame_events(ui, NULL);
    for (size_t n = 1; n < 3; n++) {
        assert(events[n].type == CUI_EVENT_SCROLL);
        assert(isfinite(events[n].dx) && isfinite(events[n].dy));
    }
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    touch(ui, CUI_EVENT_POINTER_UP, 3, -FLT_MAX, -FLT_MAX);
    begin(ui);
    assert(cui_frame_events(ui, NULL)[0].scroll_phase == CUI_SCROLL_PHASE_ENDED);
    scroll_regions(ui, 50, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_ime_core_shortcuts(void) {
    cui_context *ui = make();
    assert(cui_begin_frame(ui, 300, 200, 0));
    control(ui, 1, false);
    cui_end_frame(ui);
    cui_focus(ui, 1);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    assert(cui_begin_frame(ui, 300, 200, 0));
    assert(cui_frame_events(ui, NULL)[1].ime_composing);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    cui_focus(ui, 0);
    cui_focus(ui, 1);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    assert(cui_begin_frame(ui, 300, 200, 0));
    assert(!cui_frame_events(ui, NULL)[0].ime_composing);
    assert(control(ui, 1, false).activated);
    cui_end_frame(ui);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                           .composition_target = 99,
                                           .text_data = "stale",
                                           .text_length = 5}));
    assert(cui_begin_frame(ui, 300, 200, 0));
    assert(cui_event_consumed(ui, 0) && cui_event_target(ui, 0) == 0);
    control(ui, 1, false);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void test_ime_payload_ownership(void) {
    cui_context *ui = cui_create((cui_config){.event_text_bytes = 512});
    assert(ui);
    char text[300];
    memset(text, 'x', sizeof(text));
    cui_event event = {.type = CUI_EVENT_COMPOSITION_UPDATE,
                       .text_data = text,
                       .text_length = 300,
                       .composition_anchor = 200,
                       .composition_cursor = 300};
    assert(cui_queue_event(ui, event));
    text[0] = 'y';
    assert(!cui_queue_event(ui, event));
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY);
    assert(cui_begin_frame(ui, 300, 200, .016f));
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 1 && events[0].text_length == 300 && events[0].text_data[0] == 'x');
    assert(events[0].composition_anchor == 200 && events[0].composition_cursor == 300);
    const char *frame = events[0].text_data;
    cui_end_frame(ui);
    event.text_length = 100;
    assert(cui_queue_event(ui, event));
    assert(frame[0] == 'x'); /* Queuing next frame does not invalidate current storage. */
    assert(cui_begin_frame(ui, 300, 200, .016f));
    events = cui_frame_events(ui, &count);
    assert(count == 1 && events[0].text_length == 100 && events[0].text_data[0] == 'y');
    cui_end_frame(ui);
    cui_destroy(ui);
}
static void accessibility_controls(cui_context *ui, bool *checked, unsigned *clicks, bool disabled,
                                   bool include_button) {
    cui_theme theme = cui_theme_light();
    if (include_button && cui_button(ui, 11, &theme, cui_string("Run"), disabled))
        (*clicks)++;
    (void)cui_checkbox(ui, 12, &theme, cui_string("Check"), checked, disabled);
}
static void test_accessibility_actions(void) {
    assert(CUI_EVENT_COMPOSITION_CANCEL == 12 && CUI_EVENT_ACCESSIBILITY_ACTION == 13);
    cui_context *ui = make();
    bool checked = false;
    unsigned clicks = 0;
    assert(!cui_accessibility_action_supported(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_queue_accessibility_action(NULL, 11, CUI_ACCESSIBILITY_FOCUS));
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(cui_accessibility_action_supported(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(ui, 12, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_queue_accessibility_action(ui, 999, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_last_error(ui) == CUI_ERROR_INVALID_ACTION);
    cui_clear_error(ui);
    assert(!cui_queue_accessibility_action(ui, 11, (cui_accessibility_action)-1));
    assert(cui_last_error(ui) == CUI_ERROR_INVALID_ACTION);
    cui_clear_error(ui);
    assert(!cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                            .accessibility_target = 11,
                                            .accessibility_action = (cui_accessibility_action)2}));
    cui_clear_error(ui);
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 12, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    assert(count == 2 && events[0].type == CUI_EVENT_ACCESSIBILITY_ACTION &&
           events[1].accessibility_target == 12);
    assert(cui_event_target(ui, 0) == 11 && !cui_event_activation(ui, 0));
    assert(cui_event_target(ui, 1) == 12 && cui_event_activation(ui, 1) == 12);
    assert(cui_focused(ui) == 11 && !cui_pressed(ui, 11) && !cui_pressed(ui, 12));
    assert(!cui_accessibility_action_supported(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_last_error(ui) == CUI_ERROR_LIFECYCLE);
    cui_clear_error(ui);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(checked && clicks == 0 && cui_focused(ui) == 11);
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(checked && clicks == 0); /* No callback replay on idle frames. */
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(cui_event_activation(ui, 0) == 11 && cui_event_activation(ui, 1) == 11);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(clicks == 1); /* Existing bool-interact coalescing, exactly as normal clicks. */
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(ui, 12, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(cui_consume_event(ui, 0) && !cui_event_activation(ui, 0));
    assert(!cui_cancel_event_activation(ui, 0));
    assert(cui_cancel_event_activation(ui, 1));
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(clicks == 1 && checked);
    /* Deferred owner handles the event once, then consumes its activation. */
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    if (!cui_event_consumed(ui, 0) && cui_event_activation(ui, 0) == 11)
        clicks++;
    assert(cui_consume_event(ui, 0));
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(clicks == 2);
    /* Current-frame disabled controls reject a previously admitted activation/focus. */
    assert(cui_queue_accessibility_action(ui, 12, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 12, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, true, true);
    cui_end_frame(ui);
    assert(checked && clicks == 2 && !cui_event_target(ui, 1) && cui_event_consumed(ui, 1));
    assert(!cui_queue_accessibility_action(ui, 12, CUI_ACCESSIBILITY_ACTIVATE));
    cui_clear_error(ui);
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    cui_focus(ui, 12);
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, false, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 12 && clicks == 2 && !cui_event_target(ui, 0) &&
           !cui_event_activation(ui, 1));
    assert(!cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_FOCUS));
    cui_clear_error(ui);
    begin(ui);
    accessibility_controls(ui, &checked, &clicks, false, true);
    cui_end_frame(ui);
    assert(clicks == 2); /* Reintroduced ID has no stale pending action. */
    /* A changed semantic role cannot inherit old activation permission. */
    assert(cui_queue_accessibility_action(ui, 11, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    cui_begin_box(ui, 11, (cui_box){.width = 100, .height = 30});
    assert(!cui_interact(ui, 11, CUI_ROLE_LABEL, cui_string("Replacement"), false, false, 0)
                .activated);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_event_consumed(ui, 0) && !cui_event_target(ui, 0));
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_accessibility_eligibility(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    cui_set_tab_stop(ui, 1, false); /* Programmatic focus remains allowed. */
    control(ui, 2, false);
    cui_set_semantic_details(ui, 2,
                             (cui_semantic_details){.no_focus = true, .pointer_activatable = true});
    cui_begin_box(ui, 3, (cui_box){.width = 100, .height = 30});
    cui_interact(ui, 3, CUI_ROLE_TAB, cui_string("Tab"), false, false, 0);
    cui_end_box(ui);
    cui_begin_box(ui, 4, (cui_box){.width = 100, .height = 30});
    cui_interact(ui, 4, CUI_ROLE_TEXTBOX, cui_string("Text"), false, false, 0);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_accessibility_action_supported(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_accessibility_action_supported(ui, 2, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_accessibility_action_supported(ui, 3, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_accessibility_action_supported(ui, 3, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(ui, 4, CUI_ACCESSIBILITY_ACTIVATE));
    cui_focus(ui, 1);
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(cui_focused(ui) == 1 && cui_event_activation(ui, 0) == 2);
    control(ui, 1, false);
    assert(control(ui, 2, false).activated);
    cui_set_semantic_details(ui, 2,
                             (cui_semantic_details){.no_focus = true, .pointer_activatable = true});
    cui_end_frame(ui);
    /* Shared bounded queue: failure appends nothing and cannot change focus/capture. */
    for (size_t i = 0; i < 256; i++)
        assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_last_error(ui) == CUI_ERROR_CAPACITY && cui_focused(ui) == 1);
    cui_clear_error(ui);
    begin(ui);
    size_t count;
    cui_frame_events(ui, &count);
    assert(count == 256);
    control(ui, 1, false);
    assert(!control(ui, 2, false).activated);
    cui_end_frame(ui);
    cui_destroy(ui);
    ui = make();
    begin(ui);
    modal_frame(ui, true);
    cui_end_frame(ui);
    assert(!cui_accessibility_action_supported(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    assert(!cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    cui_clear_error(ui);
    assert(cui_queue_accessibility_action(ui, 4, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(cui_event_activation(ui, 0) == 4);
    modal_frame(ui, true);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_accessibility_current_frame_guards(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    cui_focus(ui, 1);
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    control(ui, 1, false);
    assert(!control(ui, 2, true).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 1 && cui_event_consumed(ui, 0) && !cui_event_target(ui, 1));
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(cui_begin_focus_scope(ui, 100, true));
    control(ui, 2, false);
    cui_end_focus_scope(ui);
    assert(!control(ui, 1, false).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 2 && !cui_event_target(ui, 0));
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    cui_begin_box(ui, 900, (cui_box){.width = 100, .height = 30, .inert = true});
    assert(!control(ui, 1, false).activated);
    cui_end_box(ui);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(!cui_event_target(ui, 0) && !cui_event_activation(ui, 0));
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    control(ui, 3, false);
    cui_end_frame(ui);
    cui_focus(ui, 3);
    assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_FOCUS));
    begin(ui);
    control(ui, 3, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 3); /* Reverse invalidation restores the surviving focus. */
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_FOCUS));
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_ENTER, 0);
    begin(ui);
    assert(cui_event_target(ui, 0) == 1 && cui_event_target(ui, 1) == 2 &&
           cui_event_target(ui, 2) == 2);
    assert(!control(ui, 1, false).activated && control(ui, 2, false).activated);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 2 && cui_last_error(ui) == CUI_OK);
    assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_FOCUS));
    begin(ui);
    cui_begin_box(ui, 1, (cui_box){.width = 100, .height = 30});
    cui_interact(ui, 1, CUI_ROLE_CHECKBOX, cui_string("Replacement"), false, false, 0);
    cui_end_box(ui);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_focused(ui) == 2 && !cui_event_target(ui, 0));
    cui_destroy(ui);
}
static void test_accessibility_capture_preservation(void) {
    cui_context *ui = make();
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_DOWN, 10, 10, 0, 0);
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_pressed(ui, 1) && cui_hovered(ui, 1));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = 2,
                                           .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE,
                                           .x = 1000,
                                           .y = 1000,
                                           .pointer_type = CUI_POINTER_TOUCH}));
    begin(ui);
    assert(cui_event_target(ui, 0) == 2 && cui_event_activation(ui, 0) == 2 &&
           cui_focused(ui) == 1);
    assert(cui_pressed(ui, 1) && cui_hovered(ui, 1));
    assert(control(ui, 1, false).pressed && control(ui, 2, false).activated);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_POINTER_UP, 10, 10, 0, 0);
    begin(ui);
    assert(control(ui, 1, false).activated);
    control(ui, 2, false);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_DOWN, 0, 0, CUI_KEY_SPACE, 0);
    begin(ui);
    control(ui, 1, false);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_pressed(ui, 1));
    assert(cui_queue_accessibility_action(ui, 2, CUI_ACCESSIBILITY_ACTIVATE));
    begin(ui);
    assert(control(ui, 1, false).pressed);
    assert(control(ui, 2, false).activated);
    cui_end_frame(ui);
    queue(ui, CUI_EVENT_KEY_UP, 0, 0, CUI_KEY_SPACE, 0);
    begin(ui);
    assert(control(ui, 1, false).activated);
    control(ui, 2, false);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_floating_ancestral_clips(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_begin_frame(ui, 200, 160, .016f);
    cui_begin_box(ui, 9800, (cui_box){.width = 80, .height = 80, .clip = true});
    cui_begin_absolute_box(ui, 9801, (cui_box){.clip = true}, (cui_rect){0, -30, 80, 120});
    cui_begin_absolute_box(ui, 9802, (cui_box){.background = {17, 0, 0, 255}},
                           (cui_rect){0, 0, 20, 120});
    cui_end_box(ui);
    cui_begin_portal(ui, 9803, (cui_box){.clip = true}, (cui_rect){100, 10, 40, 40}, 4);
    cui_begin_absolute_box(ui, 9804, (cui_box){.background = {23, 0, 0, 255}},
                           (cui_rect){0, 0, 40, 40});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    cui_rect clips[64] = {{0, 0, 200, 160}};
    size_t depth = 0;
    bool nested = false, detached = false;
    for (size_t i = 0; i < draw.count; i++) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type == CUI_DRAW_CLIP_PUSH) {
            assert(depth + 1 < 64);
            cui_rect a = clips[depth], b = d->bounds;
            float x = fmaxf(a.x, b.x), y = fmaxf(a.y, b.y);
            clips[++depth] = (cui_rect){x, y, fmaxf(0, fminf(a.x + a.w, b.x + b.w) - x),
                                        fmaxf(0, fminf(a.y + a.h, b.y + b.h) - y)};
        } else if (d->type == CUI_DRAW_CLIP_POP) {
            assert(depth);
            depth--;
        } else if (d->type == CUI_DRAW_RECT && d->color.r == 17) {
            assert(clips[depth].y == 0 && clips[depth].h == 80);
            nested = true;
        } else if (d->type == CUI_DRAW_RECT && d->color.r == 23) {
            assert(clips[depth].x == 100 && clips[depth].w == 40);
            assert(clips[depth].y == 10 && clips[depth].h == 40);
            detached = true;
        }
    }
    assert(!depth && nested && detached);
    cui_destroy(ui);
}
static unsigned resource_find_collected, resource_find_destroyed;
static void resource_find_collect(void *payload) {
    assert(*(int *)payload == 77);
    resource_find_collected++;
}
static void resource_find_destroy(void *payload) {
    assert(*(int *)payload == 77);
    resource_find_destroyed++;
}
static void test_resource_find(void) {
    cui_context *ui = cui_create((cui_config){.max_resources = 1});
    assert(ui);
    resource_find_collected = resource_find_destroyed = 0;
    assert(!cui_resource_find(ui, 1, 1));
    assert(cui_last_error(ui) == CUI_OK);
    cui_begin_frame(ui, 100, 100, .016f);
    assert(!cui_resource_find(ui, 2, 1));
    assert(cui_last_error(ui) == CUI_OK);
    int *payload =
        cui_resource_get(ui, 1, 1, sizeof(*payload), resource_find_collect, resource_find_destroy);
    assert(payload && *payload == 0); /* Missing lookup consumed no resource slot. */
    *payload = 77;
    assert(cui_resource_find(ui, 1, 1) == payload);
    assert(!cui_resource_find(ui, 1, 2));
    cui_end_frame(ui);
    assert(!cui_resource_find(ui, 1, 1));
    cui_begin_frame(ui, 100, 100, .016f);
    assert(resource_find_collected == 1 && !resource_find_destroyed);
    assert(cui_resource_find(ui, 1, 1) == payload && *payload == 77);
    cui_end_frame(ui);
    cui_begin_frame(ui, 100, 100, .016f);
    assert(resource_find_collected == 2 && !resource_find_destroyed);
    cui_end_frame(ui); /* Omit for a complete frame. */
    cui_begin_frame(ui, 100, 100, .016f);
    assert(!cui_resource_find(ui, 1, 1));
    assert(resource_find_destroyed == 1 && cui_last_error(ui) == CUI_OK);
    cui_end_frame(ui);
    cui_destroy(ui);
    assert(resource_find_destroyed == 1);
}
int main(void) {
    test_resource_find();
    test_accessibility_actions();
    test_accessibility_eligibility();
    test_accessibility_capture_preservation();
    test_accessibility_current_frame_guards();
    test_ime_core_shortcuts();
    test_ime_payload_ownership();
    test_mesh_contract();
    test_metrics_revision();
    test_pointer_click_metadata();
    test_unpainted_semantic_does_not_own_ancestor();
    test_painted_semantic_parent_alias_order();
    test_semantic_parent_query();
    test_semantic_active_option();
    test_semantic_popup();
    test_semantic_toggle_button();
    test_touch_extreme_coordinates();
    test_touch_device_identity();
    test_touch_handoff_order();
    test_touch_modal();
    test_touch_lifecycle();
    test_touch_scroll_chain();
    test_touch_viewport();
    test_touch_viewport_pan_threshold();
    test_font_metrics();
    test_family_text_pipeline();
    test_styled_text_pipeline();
    test_bitmap_underlay();
    test_context_resources();
    test_scoped_focus_and_consumption();
    test_percentage_dimensions();
    test_layout_hit_order();
    test_fractional_text_metrics();
    test_inherited_opacity();
    test_absolute_boxes();
    test_bitmap_leaf();
    test_explicit_text_line_height();
    test_unwrapped_text_line();
    test_anchored_underlay();
    test_hover_scope();
    test_layout_only_and_zero_size();
    test_inert_painted_subtree();
    test_semantic_role_refinement();
    test_pressed_query();
    test_pointer_focus_proxy();
    test_focus_within_scopes();
    test_box_maximum_axes();
    test_custom_shape_commands();
    test_transient_clip_lifecycle();
    test_many_simultaneous_clips();
    test_bounds_tracking();
    test_focused_text_value();
    test_ime_geometry_owner_transfer();
    test_menu_check_radio_roles();
    test_secondary_pointer();
    test_clipped_child_translation();
    test_pointer_scope_guard();
    test_nested_wheel_routing();
    test_dominant_axis_scroll();
    test_persistent_scroll_routing();
    test_live_pointer_position();
    test_shortcut_key_characters();
    test_composition_activation();
    test_perceptual_color_mix();
    test_focusable_container();
    test_nonfocusable_proxy_button();
    test_pointer_only_container();
    test_outside_outline();
    test_underlay_order_and_layout();
    test_underlay_capacity_and_hidden();
    test_table_semantic_roles();
    test_scroll_gesture_metadata();
    test_semantic_text_value();
    test_event_scope();
    test_discard_previous_scope_input();
    test_activation_cancellation();
    test_input();
    test_strings_and_draw();
    test_contexts_errors();
    test_clipped_hit_and_arena();
    test_numeric_id_text_domains();
    test_creation_overflow();
    test_focus_scopes();
    test_portals();
    test_floating_ancestral_clips();
    test_padding_and_literal();
    test_percentage_size_after_gutters();
    test_child_alignment();
    test_invalid_portal_at_depth_limit();
    test_scope_dismissal();
    test_scope_dismissal_text_values();
    test_semantic_details_and_roving();
    puts("core tests passed");
    return 0;
}
