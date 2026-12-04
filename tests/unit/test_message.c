/* SPDX-License-Identifier: MIT */
#include "cui/cui_message.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#ifndef CUI_MESSAGE_BASE_ONLY
#include "cui/cui_components.h"
#endif
static void models(void) {
    cui_message_options message = cui_message_options_default();
    cui_message_plan plan;
    assert(cui_base_message(message, &plan) && !plan.avatar && plan.column_width == 480 &&
           plan.header_inset);
    cui_message_body body = {.typed_bubble = true, .bubble = CUI_BUBBLE_GHOST};
    message.body = &body;
    message.body_count = 1;
    message.avatar.present = true;
    assert(cui_base_message(message, &plan) && plan.ghost && !plan.header_inset &&
           !plan.footer_inset && plan.column_width == 440 && plan.footer_offset == 40);
    message.header.inset = CUI_MESSAGE_INSET_ON;
    assert(cui_base_message(message, &plan) && plan.header_inset);
    message.width = NAN;
    assert(!cui_base_message(message, &plan));
    message = cui_message_options_default();
    message.max_bubble_width = 220;
    message.avatar = (cui_message_slot){.present = true, .width = 40, .height = 40};
    assert(cui_base_message(message, &plan) && plan.column_width == 220 &&
           plan.footer_offset == 48);
    message.width = 180;
    assert(cui_base_message(message, &plan) && plan.column_width == 132);
    message.max_bubble_width = NAN;
    assert(!cui_base_message(message, &plan));
    message.max_bubble_width = -1;
    assert(!cui_base_message(message, &plan));
    cui_message_scroller_state *s =
        cui_message_scroller_create((cui_message_scroller_config){100, 20, 50});
    assert(s);
    assert(cui_message_scroller_count(s) == 20 && cui_message_scroller_following(s));
    size_t bytes = cui_message_scroller_memory_bytes(s);
    cui_message_scroller_view v;
    cui_message_scroller_metrics m = {300, 8, 8, 32};
    assert(cui_message_scroller_layout(s, m, &v) && v.total == 1624 && v.scroll == 1324 &&
           !v.scrolled_up);
    assert(cui_message_scroller_to_item(s, 5));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == 418 && !v.following_tail &&
           v.scrolled_up);
    double old = v.scroll;
    assert(cui_message_scroller_prepend(s, 2));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == old + 164);
    old = v.scroll;
    assert(cui_message_scroller_measure(s, 0, 150));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == old + 100);
    m.row_gap = 16;
    m.padding_top = 12;
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == 574);
    assert(cui_message_scroller_remeasure_items(s, 0, 2));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == 574);
    assert(cui_message_scroller_measure(s, 0, 50));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == 474);
    m = (cui_message_scroller_metrics){300, 8, 8, 32};
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == old);
    size_t count = cui_message_scroller_count(s);
    assert(!cui_message_scroller_splice(s, 10, 30, 2) && !cui_message_scroller_append(s, 100) &&
           cui_message_scroller_count(s) == count);
    assert(!cui_message_scroller_to_item(s, 100));
    assert(!cui_message_scroller_measure(s, 0, NAN));
    assert(!cui_message_scroller_remeasure_items(s, 1, 30));
    assert(cui_message_scroller_append(s, 1));
    assert(cui_message_scroller_layout(s, m, &v) && v.scrolled_up && !v.following_tail);
    cui_message_scroller_to_end(s);
    assert(cui_message_scroller_append(s, 1));
    assert(cui_message_scroller_layout(s, m, &v) && v.following_tail && v.scroll == v.total - 300);
    assert(cui_message_scroller_scroll(s, 0));
    assert(cui_message_scroller_layout(s, m, &v) && v.scrolled_up);
    assert(cui_message_scroller_scroll(s, 1e9));
    assert(cui_message_scroller_following(s));
    assert(cui_message_scroller_reset(s, 2));
    assert(cui_message_scroller_layout(s, m, &v) && v.scroll == 0 && v.following_tail &&
           !v.scrolled_up && v.total == 148);
    assert(cui_message_scroller_to_item(s, 1));
    assert(!cui_message_scroller_following(s) && !cui_message_scroller_scrolled_up(s));
    assert(cui_message_scroller_remeasure(s));
    assert(cui_message_scroller_memory_bytes(s) == bytes);
    cui_message_scroller_destroy(s);
    assert(!cui_message_scroller_create((cui_message_scroller_config){2, 3, 50}));
    assert(!cui_message_scroller_create((cui_message_scroller_config){2, 1, NAN}));
}
#ifndef CUI_MESSAGE_BASE_ONLY
static void metadata_button(cui_context *ui, cui_id id, void *user, cui_message_style style) {
    (void)style;
    bool *clicked = user;
    cui_theme t = cui_theme_light();
    if (cui_button(ui, id, &t, cui_string("Reply"), false))
        *clicked = true;
}
static void compact_body(cui_context *ui, cui_id id, void *user, cui_message_style style) {
    float *width = user;
    *width = style.width;
    cui_begin_box(
        ui, id,
        (cui_box){.width = style.width, .height = 30, .fixed_width = true, .fixed_height = true});
    cui_interact(ui, id, CUI_ROLE_LABEL, cui_string("Compact body"), false, false, 0);
    cui_end_box(ui);
}
static cui_size measure_message(void *user, cui_str text, float size, cui_text_style face) {
    (void)user;
    return (cui_size){text.length * size * (face.family == 5 ? .55f : .4f), size * 1.2f};
}

static void scoped_message_typography(void) {
    const cui_theme theme = cui_theme_light();
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_message});
    assert(ui);
    const cui_str words = cui_string("alpha beta gamma delta epsilon");
    const cui_color ink = {30, 70, 110, 255};
    cui_message_body body = {
        .slot = {.text = words}, .typed_bubble = true, .bubble = CUI_BUBBLE_SECONDARY};
    const cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
        .font_size = 21,
        .line_height = 30,
        .color = ink,
        .style = {.family = 5, .weight = CUI_TEXT_WEIGHT_MEDIUM, .italic = true}};
    cui_rect wide_bubble = {0}, wide_footer = {0};
    const float widths[] = {480, 170, 480, 480};
    for (unsigned pass = 0; pass < sizeof widths / sizeof widths[0]; ++pass) {
        assert(cui_begin_frame(ui, widths[pass], 480, .016f));
        cui_begin_box(ui, 701, (cui_box){.width = widths[pass]});
        if (pass < 2)
            assert(cui_set_text_defaults_v2(ui, type));
        cui_message_options options = cui_message_options_default();
        options.width = widths[pass];
        body.slot.text = pass == 3 ? cui_string("alpha\nbeta") : words;
        options.body = &body;
        options.body_count = 1;
        options.avatar = (cui_message_slot){.text = cui_string("A"), .height = 40};
        options.header.text = cui_string("Avery");
        options.footer.text = cui_string("Read");
        assert(cui_message(ui, 702, &theme, options));
        cui_end_box(ui);
        const cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect bubble = cui_bounds(ui, cui_message_body_id(702, 0));
        const cui_rect footer = cui_bounds(ui, cui_message_part_id(702, CUI_MESSAGE_PART_FOOTER));
        assert(bubble.h > 0 && footer.h > 0);
        assert(bubble.x + bubble.w <= widths[pass] && footer.y >= bubble.y + bubble.h);
        unsigned lines = 0, roles = 0;
        float previous = 0;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *d = &list.commands[i];
            if (d->type != CUI_DRAW_TEXT)
                continue;
            assert(d->text_style.family == (pass < 2 ? 5 : 0));
            assert(d->text_style.weight ==
                   (pass < 2 ? CUI_TEXT_WEIGHT_MEDIUM : CUI_TEXT_WEIGHT_NORMAL));
            assert(d->text_style.italic == (pass < 2));
            bool avatar = d->text.length == 1;
            bool metadata = (d->text.length == 4 && !memcmp(d->text.data, "Read", 4)) ||
                            (d->text.length == 5 && !memcmp(d->text.data, "Avery", 5));
            if (metadata || avatar) {
                roles++;
                cui_color color = metadata ? theme.muted : pass < 2 ? ink : theme.text;
                assert(!memcmp(&d->color, &color, sizeof color));
                float expected = (pass < 2 ? 21.f : theme.font_size) * (metadata ? 12.f / 14 : 1);
                assert(fabsf(d->font_size - expected) < .01f);
                continue;
            }
            const cui_color color = pass < 2 ? ink : theme.text;
            assert(!memcmp(&d->color, &color, sizeof color));
            assert(d->bounds.x + d->bounds.w <= bubble.x + bubble.w);
            if (lines && pass < 2)
                assert(fabsf(d->bounds.y - previous - 30) < .01f);
            previous = d->bounds.y;
            lines++;
        }
        assert(roles == 3);
        if (!pass) {
            wide_bubble = bubble;
            wide_footer = footer;
            float expected = words.length * 21.f * .55f + 2 * theme.padding;
            assert(fabsf(bubble.w - expected) < .01f);
        } else if (pass == 1) {
            assert(bubble.h > wide_bubble.h && footer.y > wide_footer.y);
        } else if (pass == 2) {
            assert(bubble.w < wide_bubble.w);
        }
        if (pass == 1)
            assert(lines > 1);
        else
            assert(lines == (pass == 3 ? 2u : 1u));
    }
    cui_destroy(ui);
}

static void compact_messages(void) {
    cui_theme t = cui_theme_light();
    for (unsigned mobile = 0; mobile < 2; mobile++)
        for (unsigned end = 0; end < 2; end++) {
            float row = mobile ? 240 : 600;
            cui_context *ui = cui_create((cui_config){.width = row, .height = 300});
            assert(ui);
            float content = 0;
            cui_message_body body = {
                .typed_bubble = true,
                .bubble = CUI_BUBBLE_SECONDARY,
                .slot = {.present = true, .render = compact_body, .user = &content}};
            cui_message_options o = cui_message_options_default();
            o.width = row;
            o.max_bubble_width = 220;
            o.alignment = end ? CUI_MESSAGE_END : CUI_MESSAGE_START;
            o.body = &body;
            o.body_count = 1;
            o.avatar = (cui_message_slot){
                .present = true, .text = cui_string("AM"), .width = 40, .height = 40};
            o.footer = (cui_message_slot){.present = true,
                                          .text = cui_string("09:30 · Delivered"),
                                          .inset = CUI_MESSAGE_INSET_OFF};
            assert(cui_begin_frame(ui, row, 300, .016f));
            assert(cui_message(ui, 500, &t, o));
            cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            float column = fminf(220, row - 48);
            assert(fabsf(content - (column - 2 * t.padding)) < .01f);
            size_t count;
            const cui_semantic *sem = cui_semantics(ui, &count);
            assert(count == 1);
            assert(sem[0].bounds.w <= column && sem[0].bounds.x >= 0 &&
                   sem[0].bounds.x + sem[0].bounds.w <= row);
            if (end)
                assert(sem[0].bounds.x > row - column - 60);
            else
                assert(sem[0].bounds.x >= 48);
            bool metadata = false;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_TEXT && list.commands[i].text.length == 18) {
                    metadata = true;
                    if (!end)
                        assert(fabsf(list.commands[i].bounds.x - 48) < .01f);
                    assert(list.commands[i].bounds.x + list.commands[i].bounds.w <= row + .01f);
                }
            assert(metadata);
            o.max_bubble_width = NAN;
            assert(cui_begin_frame(ui, row, 300, .016f));
            assert(!cui_message(ui, 500, &t, o));
            cui_end_frame(ui);
            cui_destroy(ui);
        }
}
static void composition(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; theme++)
        for (int alignment = 0; alignment < 2; alignment++)
            for (int ghost = 0; ghost < 2; ghost++) {
                cui_context *ui = cui_create((cui_config){.width = 600, .height = 300});
                assert(ui);
                cui_message_options o = cui_message_options_default();
                o.alignment = (cui_message_alignment)alignment;
                o.role = CUI_ROLE_LISTITEM;
                o.name = cui_string("Alice message");
                o.avatar = (cui_message_slot){.present = true, .height = 32};
                o.header.text = cui_string("Alice");
                o.footer.text = cui_string("Read");
                cui_message_body body = {.typed_bubble = true,
                                         .bubble = ghost ? CUI_BUBBLE_GHOST : CUI_BUBBLE_SECONDARY,
                                         .slot = {.text = {"Hello", 5}}};
                o.body = &body;
                o.body_count = 1;
                assert(cui_begin_frame(ui, 600, 300, .016f));
                assert(cui_message(ui, 11, &themes[theme], o));
                cui_draw_list list = cui_end_frame(ui);
                assert(cui_last_error(ui) == CUI_OK);
                float header_x = -1, footer_x = -1, body_y = -1, body_h = 0, avatar_y = -1;
                for (size_t i = 0; i < list.count; i++) {
                    cui_draw_command c = list.commands[i];
                    if (c.type == CUI_DRAW_TEXT && c.text.length == 5 &&
                        !memcmp(c.text.data, "Alice", 5))
                        header_x = c.bounds.x;
                    if (c.type == CUI_DRAW_TEXT && c.text.length == 4 &&
                        !memcmp(c.text.data, "Read", 4))
                        footer_x = c.bounds.x;
                    if (c.type == CUI_DRAW_TEXT && c.text.length == 5 &&
                        !memcmp(c.text.data, "Hello", 5)) {
                        body_y = c.bounds.y;
                        body_h = c.bounds.h;
                    }
                    if (c.type == CUI_DRAW_RECT && c.bounds.w == 32 && c.bounds.h == 32)
                        avatar_y = c.bounds.y;
                }
                assert(header_x >= 0 && footer_x >= 0 && avatar_y >= 0);
                if (!alignment) {
                    assert(header_x == (ghost ? 40 : 52));
                    assert(footer_x == (ghost ? 40 : 52));
                } else
                    assert(header_x > 300 && footer_x > 300);
                assert(avatar_y + 32 >= body_y + body_h);
                size_t count;
                const cui_semantic *sem = cui_semantics(ui, &count);
                assert(count == 1 && sem[0].role == CUI_ROLE_LISTITEM);
                bool clicked = false;
                o.footer =
                    (cui_message_slot){.render = metadata_button, .user = &clicked, .width = 100};
                assert(cui_begin_frame(ui, 600, 300, .016f));
                assert(cui_message(ui, 11, &themes[theme], o));
                cui_end_frame(ui);
                sem = cui_semantics(ui, &count);
                cui_id button = 0;
                for (size_t i = 0; i < count; i++)
                    if (sem[i].role == CUI_ROLE_BUTTON)
                        button = sem[i].id;
                assert(button);
                cui_focus(ui, button);
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
                assert(cui_begin_frame(ui, 600, 300, .016f));
                assert(cui_message(ui, 11, &themes[theme], o));
                cui_end_frame(ui);
                assert(clicked);
                cui_destroy(ui);
            }
}
#endif
typedef struct {
    size_t calls;
    float height;
} rows;
#ifndef CUI_MESSAGE_BASE_ONLY
static void row(cui_context *ui, cui_id id, size_t index, void *user, float width) {
    rows *r = user;
    r->calls++;
    cui_begin_box(ui, id,
                  (cui_box){.width = width, .height = r->height, .background = {40, 50, 60, 255}});
    cui_interact(ui, id, CUI_ROLE_LISTITEM, cui_string("Message"), false, false, (float)index);
    cui_end_box(ui);
}
#endif
static cui_message_scroller_result scene(cui_context *ui, cui_message_scroller_state *s,
                                         cui_message_scroller_options o, rows *r) {
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_message_scroller_result result;
#ifdef CUI_MESSAGE_BASE_ONLY
    (void)r;
    result = cui_base_message_scroller(ui, 22, s, o);
    cui_begin_box(ui, 22, (cui_box){.width = o.width, .height = o.height});
    cui_end_box(ui);
    if (result.jump_opacity > 0) {
        cui_begin_box(ui, cui_message_scroller_jump_id(22), (cui_box){.width = 32, .height = 32});
        cui_end_box(ui);
    }
#else
    cui_theme t = cui_theme_light();
    result = cui_message_scroller(ui, 22, &t, s, row, r, o);
#endif
    cui_draw_list drawing = cui_end_frame(ui);
#ifndef CUI_MESSAGE_BASE_ONLY
    if (result.jump_opacity > 0 && cui_bounds(ui, cui_message_scroller_jump_id(22)).w > 0) {
        bool icon = false;
        for (size_t i = 0; i < drawing.count; ++i) {
            const cui_draw_command *c = &drawing.commands[i];
            if (c->type == CUI_DRAW_IMAGE) {
                icon = true;
                assert(c->bitmap.bitmap.pixels && c->bounds.w == 16 && c->bounds.h == 16);
            }
            assert(c->type != CUI_DRAW_TEXT || c->text.length != 1 || c->text.data[0] != 'v');
        }
        assert(icon);
    }
#else
    (void)drawing;
#endif
    assert(cui_last_error(ui) == CUI_OK);
    assert(result.valid);
    return result;
}
static void interactions(void) {
    cui_message_scroller_state *s =
        cui_message_scroller_create((cui_message_scroller_config){10000, 10000, 50});
    assert(s);
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.scrollbar = false;
    o.reduced_motion = true;
    rows r = {.height = 50};
    scene(ui, s, o, &r);
    r.calls = 0;
    scene(ui, s, o, &r);
#ifndef CUI_MESSAGE_BASE_ONLY
    assert(r.calls < 30 && r.calls > 0);
#endif
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 100, .y = 100, .dy = 2}));
    cui_message_scroller_result result = scene(ui, s, o, &r);
    assert(result.view.scrolled_up && !result.view.following_tail);
    double before_precise = result.view.scroll;
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 100, .y = 100, .dy = 3.5f, .scroll_precise = true}));
    result = scene(ui, s, o, &r);
    assert(result.view.scroll == before_precise - 3.5);
    assert(cui_event_consumed(ui, 0));
    cui_focus(ui, 22);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_HOME}));
    result = scene(ui, s, o, &r);
    assert(result.view.scroll == 0 && result.view.scrolled_up);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 100, .y = 100, .dy = 3.5f, .scroll_precise = true}));
    result = scene(ui, s, o, &r);
    assert(result.view.scroll == 0 && !cui_event_consumed(ui, 0));
    cui_focus(ui, cui_message_scroller_jump_id(22));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    result = scene(ui, s, o, &r);
    assert(result.jumped && result.view.following_tail && !result.view.scrolled_up);
    assert(result.jump_opacity == 0 && result.next_wake_seconds == 0);
    o.reduced_motion = false;
    o.bottom_fade = true;
    o.now_seconds = 1;
    assert(cui_message_scroller_scroll(s, 0));
    result = scene(ui, s, o, &r);
    assert(result.jump_opacity == 0 && result.next_wake_seconds > 1);
    o.now_seconds = 1.1;
    result = scene(ui, s, o, &r);
    assert(fabsf(result.jump_opacity - .875f) < .001f);
    assert(fabsf(result.fade_opacity - .875f) < .001f);
    cui_message_scroller_to_end(s);
    result = scene(ui, s, o, &r);
    assert(result.jump_disabled && result.jump_opacity > 0);
    o.now_seconds = 1.3;
    result = scene(ui, s, o, &r);
    assert(result.jump_opacity < .001f && result.fade_opacity < .001f);
    assert(cui_message_scroller_scroll(s, 0));
    o.jump_transition = 0;
    result = scene(ui, s, o, &r);
    assert(result.jump_opacity == 1);
    cui_message_scroller_options invalid = o;
    invalid.width = NAN;
    assert(!cui_message_scroller_validate_options(invalid));
    cui_message_scroller_destroy(s);
    cui_destroy(ui);
}
static void test_move_rows(void) {
    cui_message_scroller_state *s = cui_message_scroller_create(
        (cui_message_scroller_config){.capacity = 6, .item_count = 6, .estimated_height = 40});
    assert(s);
    cui_message_scroller_metrics metrics = {
        .viewport_height = 25, .padding_top = 8, .padding_bottom = 2, .row_gap = 4};
    cui_message_scroller_view view;
    assert(cui_message_scroller_layout(s, metrics, &view));
    cui_id ids[6];
    for (size_t i = 0; i < 6; ++i) {
        ids[i] = cui_message_scroller_row_id(22, s, i);
        assert(cui_message_scroller_measure(s, i, 20 + 10 * (double)i));
    }
    assert(cui_message_scroller_scroll(s, 112.5));
    assert(cui_message_scroller_move_before(s, 0, 6));
    assert(cui_message_scroller_row_id(22, s, 5) == ids[0]);
    assert(cui_message_scroller_row_id(22, s, 2) == ids[3]);
    assert(cui_message_scroller_layout(s, metrics, &view));
    assert(view.scroll == 88.5 && view.total == 300 && !view.following_tail);

    assert(cui_message_scroller_move_before(s, 2, 0));
    assert(cui_message_scroller_row_id(22, s, 0) == ids[3]);
    assert(cui_message_scroller_layout(s, metrics, &view) && view.scroll == 10.5);
    assert(cui_message_scroller_move_before(s, 5, 1));
    assert(cui_message_scroller_row_id(22, s, 1) == ids[0]);
    assert(cui_message_scroller_to_item(s, 2));
    assert(cui_message_scroller_layout(s, metrics, &view) && view.scroll == 86);

    assert(!cui_message_scroller_move_before(NULL, 0, 0));
    assert(!cui_message_scroller_move_before(s, 6, 0));
    assert(!cui_message_scroller_move_before(s, 0, 7));
    assert(cui_message_scroller_move_before(s, 2, 2));
    assert(cui_message_scroller_move_before(s, 2, 3));
    assert(cui_message_scroller_move_before(s, 5, 6));
    assert(cui_message_scroller_layout(s, metrics, &view) && view.scroll == 86);
    assert(cui_message_scroller_row_id(22, s, 2) == ids[1]);

    cui_message_scroller_to_end(s);
    assert(cui_message_scroller_measure(s, 0, 0));
    assert(cui_message_scroller_move_before(s, 0, 6));
    assert(cui_message_scroller_row_id(22, s, 5) == ids[3]);
    assert(cui_message_scroller_layout(s, metrics, &view));
    assert(fabs(view.total - 250) < 1e-5);
    assert(view.following_tail && view.scroll == view.total - metrics.viewport_height);
    metrics.row_gap = 0;
    assert(cui_message_scroller_move_before(s, 5, 0));
    assert(cui_message_scroller_layout(s, metrics, &view));
    assert(fabs(view.total - 230) < 1e-5 && view.following_tail);
    assert(cui_message_scroller_count(s) == 6);
    cui_message_scroller_destroy(s);
}

#ifndef CUI_MESSAGE_BASE_ONLY
static void test_width_reflow_keeps_measured_rows(void) {
    cui_message_scroller_state *s =
        cui_message_scroller_create((cui_message_scroller_config){8, 8, 40});
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui && s);
    cui_message_scroller_options o = cui_message_scroller_options_default();
    o.reduced_motion = true;
    rows r = {.height = 70};
    scene(ui, s, o, &r);
    const double total = 8 * 70 + 7 * o.row_gap + o.padding_top + o.padding_bottom;
    assert(scene(ui, s, o, &r).view.total == total);
    assert(cui_message_scroller_scroll(s, 150));
    assert(scene(ui, s, o, &r).view.scroll == 150);

    o.width = 300;
    o.height = 260;
    r.height = 78;
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 100, .y = 100, .dy = -1}));
    const cui_message_scroller_result during = scene(ui, s, o, &r);
    assert(!during.view.following_tail && during.view.total == total);
    assert(during.view.scroll == 198 && cui_event_consumed(ui, 0));
    const cui_message_scroller_result measured = scene(ui, s, o, &r);
    /* The second row is still the anchor, shifted by the first row's growth. */
    assert(measured.view.scroll == 206 && measured.view.total == total + 8 * 8);

    cui_message_scroller_to_end(s);
    o.height = 230;
    const cui_message_scroller_result following = scene(ui, s, o, &r);
    assert(following.view.following_tail && following.view.scroll == following.view.total - 230);
    cui_message_scroller_destroy(s);
    cui_destroy(ui);
}

static void test_move_uses_completed_measurement(void) {
    cui_message_scroller_state *s = cui_message_scroller_create(
        (cui_message_scroller_config){.capacity = 6, .item_count = 6, .estimated_height = 40});
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(s && ui);
    cui_message_scroller_options o = cui_message_scroller_options_default();
    rows r = {.height = 70};
    const cui_message_scroller_metrics metrics = {o.height, o.padding_top, o.padding_bottom,
                                                  o.row_gap};
    double spacing = o.padding_top + o.padding_bottom + 5 * o.row_gap;
    assert(scene(ui, s, o, &r).view.total == 6 * 40 + spacing);
    assert(r.calls == 6);
    assert(cui_message_scroller_move_before(s, 0, 6));
    cui_message_scroller_view view;
    assert(cui_message_scroller_layout(s, metrics, &view) && view.total == 6 * 70 + spacing);
    assert(scene(ui, s, o, &r).view.total == view.total);
    cui_message_scroller_destroy(s);
    cui_destroy(ui);
}
#endif

static void test_measure_preserves_top_padding(void) {
    cui_message_scroller_state *s = cui_message_scroller_create(
        (cui_message_scroller_config){.capacity = 20, .item_count = 10, .estimated_height = 50});
    assert(s);
    cui_message_scroller_metrics metrics = {
        .viewport_height = 100, .padding_top = 8, .padding_bottom = 8, .row_gap = 32};
    cui_message_scroller_view view;
    assert(cui_message_scroller_layout(s, metrics, &view));
    assert(cui_message_scroller_scroll(s, 0));
    assert(cui_message_scroller_measure(s, 0, 80));
    assert(cui_message_scroller_layout(s, metrics, &view) && view.scroll == 0);
    assert(cui_message_scroller_scroll(s, 4));
    assert(cui_message_scroller_measure(s, 1, 75));
    assert(cui_message_scroller_layout(s, metrics, &view) && view.scroll == 4);
    cui_message_scroller_destroy(s);
}
int main(void) {
    test_measure_preserves_top_padding();
    test_move_rows();
    models();
#ifndef CUI_MESSAGE_BASE_ONLY
    test_width_reflow_keeps_measured_rows();
    test_move_uses_completed_measurement();
    compact_messages();
    scoped_message_typography();
    composition();
#endif
    interactions();
    return 0;
}
