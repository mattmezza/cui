/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_content.h"
#include <assert.h>
#include <string.h>
static unsigned calls;
static void title(cui_context *ui, const cui_theme *t, cui_color fg, void *user) {
    (void)user;
    calls = calls * 10 + 1;
    cui_text(ui, cui_string("Title slot"), t->font_size, fg);
}
static void body(cui_context *ui, const cui_theme *t, cui_color fg, void *user) {
    (void)user;
    calls = calls * 10 + 2;
    cui_text(ui, cui_string("Body slot"), t->font_size, fg);
}
static void action(cui_context *ui, const cui_theme *t, cui_color fg, void *user) {
    (void)fg;
    (void)user;
    calls = calls * 10 + 3;
    assert(!cui_button(ui, 900, t, cui_string("Disabled action"), true));
}
static unsigned activations;
static void reaction_button(cui_context *ui, const cui_theme *t, cui_color fg, void *user) {
    (void)fg;
    (void)user;
    if (cui_button(ui, 901, t, cui_string("React"), false))
        activations++;
}
static void interactive_scene(cui_context *ui, const cui_theme *t, cui_bubble_state *state) {
    assert(cui_begin_frame(ui, 400, 500, .016f));
    cui_bubble(ui, 88, t,
               (cui_bubble_options){.width = 400,
                                    .message = cui_string("Message"),
                                    .reactions = reaction_button,
                                    .state = state,
                                    .reaction_side = CUI_BUBBLE_REACTIONS_TOP});
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static bool same(cui_color a, cui_color b) {
    return !memcmp(&a, &b, sizeof a);
}

static const char alert_message[] = "Alert report needs a second review before publication.";
static const char bubble_message[] =
    "Bubble report is ready for a second review before publication.";

static cui_draw_list typography_scene(cui_context *ui, const cui_theme *theme, float width,
                                      cui_text_defaults_v2 type, cui_bubble_state *state) {
    assert(cui_begin_frame(ui, width, 500, .016f));
    cui_begin_box(ui, 90, (cui_box){.width = width, .gap = 12});
    assert(cui_set_text_defaults_v2(ui, type));
    assert(!cui_alert(ui, 91, theme,
                      (cui_alert_options){.kind = CUI_ALERT_WARNING,
                                          .title = CUI_STR("Ready for review"),
                                          .message = cui_string(alert_message),
                                          .width = width}));
    cui_bubble(ui, 92, theme,
               (cui_bubble_options){.variant = CUI_BUBBLE_SUCCESS,
                                    .alignment = CUI_BUBBLE_OUTGOING,
                                    .reaction_alignment = CUI_BUBBLE_OUTGOING,
                                    .message = cui_string(bubble_message),
                                    .width = width,
                                    .state = state,
                                    .reactions = state ? title : NULL});
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void test_notice_typography(cui_context *ui) {
    const cui_theme theme = cui_theme_dark();
    const cui_color scope_ink = {1, 2, 3, 255};
    cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_BOLD},
        .font_size = 24,
        .line_height = 32,
        .color = scope_ink,
    };
    const float widths[] = {960, 260, 960};
    float previous_alert_height = 0, previous_bubble_height = 0;
    for (size_t f = 0; f < sizeof widths / sizeof widths[0]; ++f) {
        const float width = widths[f];
        const cui_draw_list list = typography_scene(ui, &theme, width, type, NULL);
        const cui_rect alert = cui_bounds(ui, 91);
        const cui_rect bubble = cui_bounds(ui, cui_bubble_part_id(92, CUI_BUBBLE_PART_SURFACE));
        bool found_alert = false, found_bubble = false, found_severity = false;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *d = &list.commands[i];
            if (d->type != CUI_DRAW_TEXT)
                continue;
            const bool severity = d->text.length == 7 && !memcmp(d->text.data, "Warning", 7);
            const bool on_alert = d->bounds.y < alert.y + alert.h;
            const cui_rect owner = on_alert ? alert : bubble;
            assert(d->text_style.family == 2 && d->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
            assert(d->font_size == (severity ? 24 * .8f : 24));
            assert(d->bounds.h == 32);
            assert(same(d->color, on_alert ? theme.warning : theme.success));
            assert(d->bounds.x >= owner.x && d->bounds.x + d->bounds.w <= owner.x + owner.w + .01f);
            found_severity |= severity;
            found_alert |= d->text.length >= 12 && !memcmp(d->text.data, "Alert report", 12);
            found_bubble |= d->text.length >= 6 && !memcmp(d->text.data, "Bubble", 6);
        }
        assert(found_alert && found_bubble && found_severity);
        assert(bubble.w <= width * .8f + .01f && bubble.x + bubble.w == width);
        if (f == 0) {
            previous_alert_height = alert.h;
            previous_bubble_height = bubble.h;
        } else if (f == 1) {
            assert(alert.h > previous_alert_height && bubble.h > previous_bubble_height);
        } else {
            assert(alert.h == previous_alert_height && bubble.h == previous_bubble_height);
        }
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        assert(count == 2 && nodes[0].role == CUI_ROLE_ALERT && nodes[1].role == CUI_ROLE_GROUP);
        assert(nodes[0].name.length == strlen(alert_message) &&
               !memcmp(nodes[0].name.data, alert_message, nodes[0].name.length));
        assert(nodes[1].name.length == strlen(bubble_message) &&
               !memcmp(nodes[1].name.data, bubble_message, nodes[1].name.length));
    }

    cui_bubble_state state = {0};
    for (unsigned frame = 0; frame < 7; ++frame)
        typography_scene(ui, &theme, 520, type, &state);
    assert(state.measured && !cui_needs_redraw(ui));
    const cui_id surface = cui_bubble_part_id(92, CUI_BUBBLE_PART_SURFACE);
    const cui_id reactions = cui_bubble_part_id(92, CUI_BUBBLE_PART_REACTIONS);
    const float previous = cui_bounds(ui, surface).h;
    type.line_height = 42; /* Changing line height alone changes the reaction anchor. */
    typography_scene(ui, &theme, 520, type, &state);
    assert(cui_bounds(ui, surface).h > previous && cui_needs_redraw(ui));
    for (unsigned frame = 0; frame < 7; ++frame)
        typography_scene(ui, &theme, 520, type, &state);
    const cui_rect updated_surface = cui_bounds(ui, surface);
    const cui_rect updated_reactions = cui_bounds(ui, reactions);
    assert(state.measured && !cui_needs_redraw(ui));
    const float overlap = updated_surface.y + updated_surface.h - updated_reactions.y;
    assert(overlap > 0 && overlap < updated_reactions.h);
}

int main(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    test_notice_typography(ui);
    for (unsigned dark = 0; dark < 2; dark++) {
        cui_theme t = dark ? cui_theme_dark() : cui_theme_light();
        for (int kind = CUI_ALERT_INFO; kind <= CUI_ALERT_DEFAULT; kind++) {
            calls = 0;
            assert(cui_begin_frame(ui, 400, 500, .016f));
            cui_alert(ui, 1, &t,
                      (cui_alert_options){.kind = (cui_alert_kind)kind,
                                          .width = 400,
                                          .title_content = title,
                                          .content = body,
                                          .action = action,
                                          .accessible_name = cui_string("Custom alert")});
            cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            assert(calls == 123);
            cui_color fg = kind == CUI_ALERT_INFO      ? t.info
                           : kind == CUI_ALERT_SUCCESS ? t.success
                           : kind == CUI_ALERT_WARNING ? t.warning
                           : kind == CUI_ALERT_ERROR   ? t.danger
                                                       : t.text;
            bool found = false;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_TEXT && list.commands[i].text.length == 9 &&
                    !memcmp(list.commands[i].text.data, "Body slot", 9)) {
                    assert(same(list.commands[i].color, fg));
                    found = true;
                }
            assert(found);
            size_t n;
            const cui_semantic *sem = cui_semantics(ui, &n);
            assert(n == 2);
            assert(sem[0].role == CUI_ROLE_ALERT && sem[1].disabled);
        }
        for (int variant = CUI_BUBBLE_FILLED; variant <= CUI_BUBBLE_ERROR; variant++)
            for (unsigned outgoing = 0; outgoing < 2; outgoing++)
                for (unsigned top = 0; top < 2; top++) {
                    calls = 0;
                    assert(cui_begin_frame(ui, 400, 500, .016f));
                    cui_bubble(
                        ui, 2, &t,
                        (cui_bubble_options){.variant = (cui_bubble_variant)variant,
                                             .alignment = (cui_bubble_alignment)outgoing,
                                             .reaction_side = (cui_bubble_reaction_side)top,
                                             .reaction_alignment = (cui_bubble_alignment)outgoing,
                                             .width = 400,
                                             .content = body,
                                             .reactions = title,
                                             .message = cui_string("Accessible message"),
                                             .announcement = CUI_BUBBLE_ANNOUNCE_POLITE});
                    cui_draw_list list = cui_end_frame(ui);
                    assert(cui_last_error(ui) == CUI_OK);
                    assert(calls == (top ? 12 : 21));
                    size_t n;
                    const cui_semantic *sem = cui_semantics(ui, &n);
                    assert(n == 1 && sem[0].role == CUI_ROLE_STATUS && sem[0].tab_index == -1);
                    bool found = false;
                    for (size_t i = 0; i < list.count; i++)
                        if (list.commands[i].type == CUI_DRAW_TEXT &&
                            list.commands[i].text.length == 9 &&
                            !memcmp(list.commands[i].text.data, "Body slot", 9)) {
                            cui_color expected =
                                variant == CUI_BUBBLE_FILLED ? t.on_primary
                                : variant == CUI_BUBBLE_DESTRUCTIVE || variant == CUI_BUBBLE_ERROR
                                    ? t.danger
                                : variant == CUI_BUBBLE_INFO    ? t.info
                                : variant == CUI_BUBBLE_SUCCESS ? t.success
                                : variant == CUI_BUBBLE_WARNING ? t.warning
                                                                : t.text;
                            assert(same(list.commands[i].color, expected));
                            assert(same(cui_bubble_foreground(&t, (cui_bubble_variant)variant),
                                        expected));
                            if (outgoing)
                                assert(list.commands[i].bounds.x > 150);
                            else
                                assert(list.commands[i].bounds.x < 30);
                            assert(list.commands[i].bounds.w <= 320);
                            found = true;
                        }
                    assert(found);
                }
    }
    cui_theme t = cui_theme_light();
    cui_bubble_state state = {0};
    for (unsigned frame = 0; frame < 8; frame++) {
        calls = 0;
        assert(cui_begin_frame(ui, 400, 500, .016f));
        cui_bubble(ui, 42, &t,
                   (cui_bubble_options){.width = 400,
                                        .content = body,
                                        .reactions = title,
                                        .state = &state,
                                        .alignment = CUI_BUBBLE_OUTGOING});
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        if (frame == 0)
            assert(!state.measured);
        if (frame > 3) {
            assert(state.measured && !cui_needs_redraw(ui));
            cui_rect body_bounds = {0}, reaction_bounds = {0};
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_TEXT) {
                    if (list.commands[i].text.length == 9)
                        body_bounds = list.commands[i].bounds;
                    if (list.commands[i].text.length == 10)
                        reaction_bounds = list.commands[i].bounds;
                }
            assert(reaction_bounds.y > body_bounds.y);
            assert(reaction_bounds.y < body_bounds.y + body_bounds.h + t.padding);
        }
    }
    assert(cui_begin_frame(ui, 400, 500, .016f));
    cui_bubble(ui, 42, &t,
               (cui_bubble_options){.width = 220,
                                    .content = body,
                                    .reactions = title,
                                    .state = &state,
                                    .content_revision = 1});
    cui_end_frame(ui);
    assert(!state.measured && cui_needs_redraw(ui));
    for (unsigned announcement = 0; announcement < 3; announcement++) {
        assert(cui_begin_frame(ui, 400, 500, .016f));
        cui_bubble(ui, 77, &t,
                   (cui_bubble_options){.width = 400,
                                        .message = cui_string("Notice"),
                                        .announcement = (cui_bubble_announcement)announcement});
        cui_end_frame(ui);
        size_t n;
        const cui_semantic *sem = cui_semantics(ui, &n);
        assert(n == 1);
        assert(sem[0].role == (announcement == 0   ? CUI_ROLE_GROUP
                               : announcement == 1 ? CUI_ROLE_STATUS
                                                   : CUI_ROLE_ALERT));
    }
    calls = 0;
    assert(cui_begin_frame(ui, 400, 500, .016f));
    cui_bubble(ui, 77, &t,
               (cui_bubble_options){.alignment = (cui_bubble_alignment)99, .content = body});
    cui_alert(ui, 78, &t, (cui_alert_options){.kind = (cui_alert_kind)99, .content = body});
    cui_end_frame(ui);
    assert(!calls);
    calls = 0;
    assert(cui_begin_frame(ui, 400, 500, .016f));
    cui_alert(
        ui, 79, &t,
        (cui_alert_options){.banner = true, .width = 400, .title_content = title, .content = body});
    cui_draw_list banner = cui_end_frame(ui);
    assert(calls == 2);
    for (size_t i = 0; i < banner.count; i++)
        assert(!(banner.commands[i].type == CUI_DRAW_BORDER && banner.commands[i].bounds.w == 400));
    cui_bubble_state interactive = {0};
    for (unsigned frame = 0; frame < 8; frame++)
        interactive_scene(ui, &t, &interactive);
    cui_rect control = cui_bounds(ui, 901);
    assert(control.w > 0 && control.h > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = control.x + control.w * .5f,
                                           .y = control.y + control.h * .5f}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = control.x + control.w * .5f,
                                           .y = control.y + control.h * .5f}));
    interactive_scene(ui, &t, &interactive);
    assert(activations == 1);
    cui_focus(ui, 901);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    interactive_scene(ui, &t, &interactive);
    assert(activations == 2);
    bool visible = false;
    calls = 0;
    assert(cui_begin_frame(ui, 400, 500, .016f));
    cui_alert(ui, 1, &(cui_theme){0}, (cui_alert_options){.visible = &visible, .content = body});
    cui_end_frame(ui);
    assert(!calls);
    cui_destroy(ui);
    return 0;
}
