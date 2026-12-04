/* SPDX-License-Identifier: MIT */
#include "cui/cui_status.h"
#ifndef CUI_STATUS_BASE_ONLY
#include "cui/cui_components.h"
#endif
#include <assert.h>
#include <float.h>
#include <math.h>
#include <string.h>
#ifndef CUI_STATUS_BASE_ONLY
static bool equal(cui_color a, cui_color b) {
    return memcmp(&a, &b, sizeof(a)) == 0;
}
#endif
static void shimmer_models(void) {
    cui_shimmer_options o = cui_shimmer_options_default();
    cui_shimmer_plan p;
    o.now_seconds = .5;
    assert(cui_base_shimmer(o, &p) && p.phase == .25f && p.animated && p.next_wake_seconds > .5);
    o.reverse = true;
    assert(cui_base_shimmer(o, &p) && p.phase == .75f);
    o.once = true;
    o.now_seconds = 3;
    assert(cui_base_shimmer(o, &p) && p.phase == 0 && !p.animated && !p.next_wake_seconds);
    o.once = false;
    o.reduced_motion = true;
    assert(cui_base_shimmer(o, &p) && !p.animated && !p.next_wake_seconds);
    o.now_seconds = NAN;
    p.phase = 123;
    assert(!cui_base_shimmer(o, &p) && p.phase == 123);
    o.now_seconds = 0;
    o.duration = 0;
    o.reduced_motion = false;
    assert(cui_base_shimmer(o, &p) && p.animated);
    o.spread = -1;
    assert(!cui_base_shimmer(o, &p));
}
static void marker_models(void) {
    cui_marker_options o = cui_marker_options_default();
    cui_marker_plan p;
    cui_marker_child text = {.kind = CUI_MARKER_TEXT, .text = {"Thinking", 8}};
    o.loading = true;
    o.loading_style = CUI_MARKER_SHIMMER;
    o.now_seconds = .5;
    assert(cui_base_marker(o, &text, 1, &p) && p.animated && !p.spinner && p.phase == .25f &&
           p.next_wake_seconds > .5);
    o.reverse = true;
    assert(cui_base_marker(o, &text, 1, &p) && p.phase == .75f);
    o.reduced_motion = true;
    assert(cui_base_marker(o, &text, 1, &p) && !p.animated && p.rich_opacity == 1 &&
           p.next_wake_seconds == 0);
    o.reduced_motion = false;
    o.once = true;
    o.now_seconds = 3;
    assert(cui_base_marker(o, &text, 1, &p) && !p.animated && p.phase == 0);
    o.variant = CUI_MARKER_SEPARATOR;
    o.alignment = CUI_MARKER_ALIGN_END;
    assert(cui_base_marker(o, &text, 1, &p) && p.alignment == CUI_MARKER_ALIGN_END);
    assert(!cui_base_marker(o, &text, CUI_MARKER_MAX_CHILDREN + 1, &p));
}
#ifndef CUI_STATUS_BASE_ONLY
static void shimmer_render(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 300});
    assert(ui);
    cui_theme t = cui_theme_dark();
    cui_shimmer_options o = cui_shimmer_options_default();
    o.now_seconds = 1;
    o.font_size = 19;
    o.max_width = 40;
    o.custom_color = o.custom_highlight = true;
    o.color = (cui_color){23, 45, 67, 255};
    o.highlight = (cui_color){201, 211, 221, 128};
    cui_shimmer_state state = {0};
    for (int frame = 0; frame < 3; frame++) {
        assert(cui_begin_frame(ui, 500, 300, .016f));
        assert(cui_shimmer_text(ui, 81, &t, &state, cui_string("Long processing label"), o));
        cui_draw_list list = cui_end_frame(ui);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        assert(count == 1 && nodes[0].role == CUI_ROLE_LABEL && nodes[0].bounds.w == 40);
        assert(state.text_bounds.w > 40);
        if (frame == 2) {
            size_t texts = 0;
            int clips = 0;
            for (size_t i = 0; i < list.count; i++) {
                const cui_draw_command *c = &list.commands[i];
                if (c->type == CUI_DRAW_CLIP_PUSH)
                    clips++;
                if (c->type == CUI_DRAW_CLIP_POP)
                    clips--;
                assert(clips >= 0);
                if (c->type == CUI_DRAW_TEXT) {
                    assert(c->font_size == 19);
                    assert(equal(c->color, o.color) ||
                           (c->color.r == 201 && c->color.a >= 8 && c->color.a <= 10));
                    texts++;
                }
            }
            assert(texts > 1 && !clips);
        }
    }
    o.reduced_motion = true;
    for (int frame = 0; frame < 3; frame++) {
        assert(cui_begin_frame(ui, 500, 300, .016f));
        assert(cui_shimmer_text(ui, 81, &t, &state, cui_string("Long processing label"), o));
        cui_draw_list list = cui_end_frame(ui);
        size_t texts = 0;
        for (size_t i = 0; i < list.count; i++)
            texts += list.commands[i].type == CUI_DRAW_TEXT;
        assert(texts == 1);
    }
    assert(!cui_needs_redraw(ui) && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static cui_size measure_loading_text(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    return (cui_size){(float)text.length * size * (style.family == 7 ? .5f : .25f), size};
}

static void loading_text_follows_current_scope(void) {
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_loading_text});
    assert(ui);
    cui_theme theme = cui_theme_dark();
    cui_marker_state marker_state = {0};
    cui_shimmer_state shimmer_state = {0};
    cui_marker_options marker = cui_marker_options_default();
    marker.width = 130;
    marker.loading = true;
    marker.loading_style = CUI_MARKER_SHIMMER;
    marker.now_seconds = 1;
    marker.custom_highlight = true;
    marker.highlight = (cui_color){240, 220, 102, 255};
    cui_shimmer_options shimmer = cui_shimmer_options_default();
    shimmer.now_seconds = marker.now_seconds;
    shimmer.custom_highlight = true;
    shimmer.highlight = marker.highlight;
    shimmer.max_width = 58;
    cui_marker_child marker_label = {.kind = CUI_MARKER_TEXT, .text = CUI_STR("Working")};
    cui_str shimmer_label = CUI_STR("Uploading");
    const cui_color tint = {21, 54, 127, 255};

    for (unsigned frame = 0; frame < 3; ++frame) {
        float size = frame == 0 ? 14 : 24;
        float pad = frame == 0 ? 8 : 32;
        shimmer.font_size = frame == 0 ? 0 : 16;
        marker.reduced_motion = shimmer.reduced_motion = frame == 2;
        assert(cui_begin_frame(ui, 260, 200, .016f));
        cui_begin_box(ui, 17, (cui_box){.width = 150, .padding = pad, .clip = true});
        assert(cui_set_text_defaults_v2(
            ui,
            (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
                                             CUI_TEXT_DEFAULT_WEIGHT |
                                             CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
                                   .font_size = size,
                                   .line_height = 32,
                                   .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_LIGHT},
                                   .color = tint}));
        assert(cui_marker(ui, 18, &theme, &marker_state, &marker_label, 1, marker));
        assert(cui_shimmer_text(ui, 19, &theme, &shimmer_state, shimmer_label, shimmer));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);

        cui_rect text_boxes[] = {marker_state.text_bounds[0], shimmer_state.text_bounds};
        const cui_draw_command *base_text[2] = {0};
        size_t highlights[2] = {0};
        unsigned clip_depth = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *c = &draw.commands[i];
            if (c->type == CUI_DRAW_CLIP_PUSH)
                ++clip_depth;
            if (c->type == CUI_DRAW_CLIP_POP) {
                assert(clip_depth);
                --clip_depth;
            }
            if (c->type != CUI_DRAW_TEXT)
                continue;
            const size_t label = c->text.length == shimmer_label.length ? 1 : 0;
            assert(c->font_size == (label && shimmer.font_size ? shimmer.font_size : size));
            assert(c->text_style.family == 7 && c->text_style.weight == CUI_TEXT_WEIGHT_LIGHT);
            if (equal(c->color, tint)) {
                assert(!base_text[label]);
                base_text[label] = c;
            } else {
                assert(c->color.r == marker.highlight.r && c->color.a > 0 && c->color.a < 255);
                assert(base_text[label] && clip_depth >= 2);
                assert(fabsf(c->bounds.x - base_text[label]->bounds.x) < .02f);
                assert(fabsf(c->bounds.y - base_text[label]->bounds.y) < .02f);
                ++highlights[label];
            }
        }
        assert(!clip_depth);
        for (size_t label = 0; label < 2; ++label) {
            assert(base_text[label] && text_boxes[label].h == 32);
            assert((highlights[label] != 0) == (frame != 2));
        }
        assert(text_boxes[0].x == pad && text_boxes[1].x == pad);
        assert(text_boxes[0].w == size * .5f * marker_label.text.length);
    }
    cui_destroy(ui);
}

static void marker_highlight_colors(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 300});
    assert(ui);
    for (int mode = 0; mode < 3; mode++) {
        cui_theme t = cui_theme_light();
        t.background = (cui_color){255, 255, 255, 255};
        t.text = (cui_color){0, 0, 0, 255};
        t.muted = mode == 1 ? t.background : t.text;
        cui_marker_state state = {0};
        cui_marker_options o = cui_marker_options_default();
        o.loading = true;
        o.loading_style = CUI_MARKER_SHIMMER;
        o.now_seconds = 1;
        o.custom_highlight = mode == 2;
        o.highlight = (cui_color){17, 99, 201, 255};
        cui_marker_child child = {.kind = CUI_MARKER_TEXT, .text = {"Wait", 4}};
        for (int frame = 0; frame < 2; frame++) {
            assert(cui_begin_frame(ui, 500, 300, .016f));
            assert(cui_marker(ui, 95, &t, &state, &child, 1, o));
            cui_draw_list draw = cui_end_frame(ui);
            if (frame == 1) {
                size_t overlays = 0;
                for (size_t i = 0; i < draw.count; i++)
                    if (draw.commands[i].type == CUI_DRAW_TEXT && draw.commands[i].color.a < 255) {
                        cui_color c = draw.commands[i].color;
                        if (mode == 2)
                            assert(c.r == 17 && c.g == 99 && c.b == 201);
                        else if (mode == 1)
                            assert(c.r >= 21 && c.r <= 23 && c.g == c.r && c.b == c.r);
                        else
                            assert(c.r >= 189 && c.r <= 191 && c.g == c.r && c.b == c.r);
                        overlays++;
                    }
                assert(overlays == 12);
            }
        }
    }
    cui_destroy(ui);
}

static void marker_render(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 300});
    assert(ui);
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    cui_marker_child children[] = {{.kind = CUI_MARKER_TEXT, .text = {"Thinking", 8}},
                                   {.kind = CUI_MARKER_DIRECT, .text = {"!", 1}, .width = 10}};
    for (size_t theme = 0; theme < 4; theme++) {
        cui_marker_state state = {0};
        cui_marker_options o = cui_marker_options_default();
        o.loading = true;
        o.loading_style = CUI_MARKER_SHIMMER;
        o.now_seconds = 1;
        o.role = CUI_ROLE_STATUS;
        o.name = cui_string("Progress");
        for (int frame = 0; frame < 2; frame++) {
            assert(cui_begin_frame(ui, 500, 300, .016f));
            assert(cui_marker(ui, 91, &themes[theme], &state, children, 2, o));
            cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            if (frame == 1) {
                size_t clips = 0, text = 0;
                for (size_t i = 0; i < list.count; i++) {
                    clips += list.commands[i].type == CUI_DRAW_CLIP_PUSH;
                    text += list.commands[i].type == CUI_DRAW_TEXT;
                    if (list.commands[i].type == CUI_DRAW_CLIP_PUSH) {
                        assert(list.commands[i].bounds.w > 0 &&
                               list.commands[i].bounds.w <= state.text_bounds[0].w);
                    }
                }
                assert(clips == 12 && text == 14);
            }
        }
        o.reduced_motion = true;
        assert(cui_begin_frame(ui, 500, 300, .016f));
        assert(cui_marker(ui, 91, &themes[theme], &state, children, 2, o));
        cui_draw_list list = cui_end_frame(ui);
        for (size_t i = 0; i < list.count; i++)
            assert(list.commands[i].type != CUI_DRAW_CLIP_PUSH);
        size_t n;
        const cui_semantic *sem = cui_semantics(ui, &n);
        assert(n == 1 && sem[0].role == CUI_ROLE_STATUS);
        o.variant = CUI_MARKER_BORDER;
        assert(cui_begin_frame(ui, 500, 300, .016f));
        assert(cui_marker(ui, 91, &themes[theme], &state, children, 2, o));
        list = cui_end_frame(ui);
        bool border = false;
        for (size_t i = 0; i < list.count; i++)
            if (list.commands[i].type == CUI_DRAW_BORDER) {
                assert(list.commands[i].custom_border_edges &&
                       list.commands[i].border_edges.bottom == 1 &&
                       list.commands[i].border_edges.top == 0);
                border = true;
            }
        assert(border);
    }
    cui_marker_state state = {0};
    cui_marker_options o = cui_marker_options_default();
    cui_marker_child textchild = {.kind = CUI_MARKER_TEXT, .text = {"Center", 6}};
    for (int alignment = CUI_MARKER_ALIGN_START; alignment <= CUI_MARKER_ALIGN_END; alignment++) {
        o.variant = CUI_MARKER_SEPARATOR;
        o.alignment = (cui_marker_alignment)alignment;
        assert(cui_begin_frame(ui, 500, 300, .016f));
        assert(cui_marker(ui, 92, &themes[0], &state, &textchild, 1, o));
        cui_draw_list list = cui_end_frame(ui);
        float x = -1, w = 0;
        size_t lines = 0;
        for (size_t i = 0; i < list.count; i++) {
            if (list.commands[i].type == CUI_DRAW_TEXT) {
                x = list.commands[i].bounds.x;
                w = list.commands[i].bounds.w;
            }
            if (list.commands[i].type == CUI_DRAW_RECT && list.commands[i].bounds.h == 1)
                lines++;
        }
        assert(lines == (alignment == CUI_MARKER_ALIGN_CENTER ? 2u : 1u));
        float expected = alignment == CUI_MARKER_ALIGN_START    ? 0
                         : alignment == CUI_MARKER_ALIGN_CENTER ? (o.width - w) / 2
                                                                : o.width - w;
        assert(fabsf(x - expected) < 1);
    }
    assert(cui_begin_frame(ui, 500, 300, .016f));
    assert(cui_marker(ui, 92, &themes[0], &state, &textchild, 1, o));
    cui_end_frame(ui);
    assert(!cui_needs_redraw(ui));
    o.loading = true;
    o.loading_style = CUI_MARKER_SHIMMER;
    o.now_seconds = .4;
    assert(cui_begin_frame(ui, 500, 300, .016f));
    assert(cui_marker(ui, 92, &themes[0], &state, &textchild, 1, o));
    cui_end_frame(ui);
    assert(cui_needs_redraw(ui));
    assert(cui_begin_frame(ui, 500, 300, .016f));
    assert(cui_marker(ui, 92, &themes[0], &state, &textchild, 1, o));
    cui_end_frame(ui);
    assert(!cui_needs_redraw(ui));
    cui_destroy(ui);
}
#endif
#ifndef CUI_STATUS_BASE_ONLY
static void notification_render(void) {
    cui_context *ui = cui_create((cui_config){.width = 900, .height = 700});
    assert(ui);
    cui_notification_entry entries[16];
    cui_notification_state s;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&s, entries, 16, settings, (cui_notification_host){0}));
    cui_notification n = cui_notification_default();
    n.title = cui_string("Saved");
    n.message = cui_string("Changes saved");
    n.autohide = false;
    n.height = 80;
    n.custom_placement = true;
    for (int a = 0; a < 8; a++) {
        n.id = (cui_notification_id){1, (uint64_t)a + 1};
        n.placement = (cui_notification_anchor)a;
        assert(cui_notification_push(&s, n, 0));
    }
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; theme++) {
        assert(cui_begin_frame(ui, 900, 700, .016f));
        cui_notification_advance r =
            cui_notifications(ui, 500, &themes[theme], &s, (cui_rect){0, 0, 900, 700}, .4 + theme);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && r.next_wake_seconds == 0);
        size_t text = 0;
        for (size_t i = 0; i < list.count; i++)
            text += list.commands[i].type == CUI_DRAW_TEXT;
        assert(text == 16);
        size_t count;
        const cui_semantic *sem = cui_semantics(ui, &count);
        assert(count == 16);
        size_t alerts = 0;
        for (size_t i = 0; i < count; i++)
            alerts += sem[i].role == CUI_ROLE_ALERT;
        assert(alerts == 8);
        assert(entries[0].bounds.x == 16 && entries[0].bounds.y == 48);
        assert(entries[1].bounds.x == 259);
        assert(entries[2].bounds.x == 502);
        assert(entries[3].bounds.y == 604);
        assert(entries[6].bounds.y == 310);
    }
    assert(cui_begin_frame(ui, 900, 700, .016f));
    cui_notification_advance idle =
        cui_notifications(ui, 500, &themes[3], &s, (cui_rect){0, 0, 900, 700}, 4);
    cui_end_frame(ui);
    assert(idle.next_wake_seconds == 0 && !cui_needs_redraw(ui));
    cui_notification_clear(&s, 5);
    assert(cui_begin_frame(ui, 900, 700, .016f));
    cui_notifications(ui, 500, &themes[0], &s, (cui_rect){0, 0, 900, 700}, 5.2);
    cui_end_frame(ui);
    assert(s.count == 0 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
#endif
typedef struct {
    int sent, retracted, activated, clicked, closed;
    bool reject;
} notification_counts;
static bool send_notification(void *user, const cui_notification *n) {
    notification_counts *c = user;
    c->sent++;
    assert(n->id.type || n->id.key);
    return !c->reject;
}
static void retract_notification(void *user, cui_notification_id id) {
    (void)id;
    ((notification_counts *)user)->retracted++;
}
static void activate_notification(void *user, cui_notification_id id) {
    (void)id;
    ((notification_counts *)user)->activated++;
}
static void click_notification(void *user, cui_notification_id id) {
    (void)id;
    ((notification_counts *)user)->clicked++;
}
static void close_notification(void *user, cui_notification_id id) {
    (void)id;
    ((notification_counts *)user)->closed++;
}
#ifndef CUI_STATUS_BASE_ONLY
static cui_notification_advance notification_frame(cui_context *ui, cui_notification_state *s,
                                                   double now) {
    cui_theme t = cui_theme_light();
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_notification_advance r = cui_notifications(ui, 900, &t, s, (cui_rect){0, 0, 600, 400}, now);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return r;
}
static void pointer_notification(cui_context *ui, cui_rect b, cui_pointer_button button) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = b.x + b.w / 2,
                                           .y = b.y + b.h / 2,
                                           .pointer_button = button}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = b.x + b.w / 2,
                                           .y = b.y + b.h / 2,
                                           .pointer_button = button}));
}
static void notification_custom_content(cui_context *ui, cui_id id, void *user, float font,
                                        cui_color color, float opacity) {
    (void)font;
    (void)color;
    (void)opacity;
    cui_button(ui, id, user, cui_string("Custom action"), false);
}
static void notification_sized_content(cui_context *ui, cui_id id, void *user, float font,
                                       cui_color color, float opacity) {
    (void)font;
    (void)opacity;
    cui_begin_box(ui, id, (cui_box){.width = 30, .height = *(float *)user, .background = color});
    cui_end_box(ui);
}
static void notification_theme_tokens(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_theme theme = cui_theme_light();
    theme.popover = (cui_color){11, 77, 133, 255};
    theme.radius_lg = 13;
    cui_notification_entry entries[1];
    cui_notification_state state;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&state, entries, 1, settings, (cui_notification_host){0}));
    cui_notification n = cui_notification_default();
    n.id.key = 1;
    n.message = cui_string("Independent popover styling");
    n.autohide = false;
    assert(cui_notification_push(&state, n, 0));
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_notifications(ui, 900, &theme, &state, (cui_rect){0, 0, 600, 400}, .4);
    cui_draw_list list = cui_end_frame(ui);
    bool found = false;
    for (size_t i = 0; i < list.count; i++)
        if (list.commands[i].type == CUI_DRAW_RECT &&
            equal(list.commands[i].color, theme.popover)) {
            assert(list.commands[i].radius == 13);
            found = true;
        }
    assert(found && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void notification_action_fades(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_notification_entry entries[1];
    cui_notification_state state;
    assert(cui_notification_init(&state, entries, 1, cui_notification_settings_default(),
                                 (cui_notification_host){0}));
    cui_notification n = cui_notification_default();
    n.id.key = 1;
    n.message = cui_string("Entering");
    n.action_label = cui_string("Act");
    n.height = 80;
    n.autohide = false;
    assert(cui_notification_push(&state, n, 0));
    cui_theme theme = cui_theme_light();
    theme.buttons[CUI_THEME_BUTTON_PRIMARY].foreground = (cui_color){19, 99, 199, 255};
    for (int frame = 0; frame < 3; frame++) {
        assert(cui_begin_frame(ui, 600, 400, .016f));
        cui_notifications(ui, 900, &theme, &state, (cui_rect){0, 0, 600, 400}, frame * .1);
        cui_draw_list list = cui_end_frame(ui);
        if (frame == 2) {
            bool found = false;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_TEXT && list.commands[i].text.length == 3 &&
                    memcmp(list.commands[i].text.data, "Act", 3) == 0) {
                    cui_color c = list.commands[i].color;
                    assert(c.r == 19 && c.g == 99 && c.b == 199 && c.a > 0 && c.a < 255);
                    found = true;
                }
            assert(found);
        }
    }
    cui_destroy(ui);
}

static void notification_autoheight(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_notification_entry entries[1];
    cui_notification_state s;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&s, entries, 1, settings, (cui_notification_host){0}));
    float height = 10;
    cui_notification n = cui_notification_default();
    n.id = (cui_notification_id){4, 1};
    n.autohide = false;
    n.content = notification_sized_content;
    n.content_user = &height;
    assert(cui_notification_push(&s, n, 0));
    notification_frame(ui, &s, .4);
    notification_frame(ui, &s, .5);
    float before = entries[0].bounds.h;
    height = 70;
    notification_frame(ui, &s, .6);
    assert(entries[0].bounds.h > before && cui_needs_redraw(ui));
    float grown = entries[0].bounds.h;
    notification_frame(ui, &s, .7);
    notification_frame(ui, &s, .8);
    assert(!cui_needs_redraw(ui));
    height = 5;
    notification_frame(ui, &s, .9);
    assert(entries[0].bounds.h < grown && cui_needs_redraw(ui));
    notification_frame(ui, &s, 1);
    notification_frame(ui, &s, 1.1);
    assert(!cui_needs_redraw(ui));
    cui_destroy(ui);
}
static void notification_interactions(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_notification_entry entries[4];
    cui_notification_state s;
    notification_counts counts = {0};
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&s, entries, 4, settings, (cui_notification_host){0}));
    cui_notification n = cui_notification_default();
    n.id = (cui_notification_id){2, 1};
    n.message = cui_string("Click details");
    n.action_label = cui_string("Retry");
    n.height = 80;
    n.on_click = click_notification;
    n.on_close = close_notification;
    n.on_action = click_notification;
    n.user = &counts;
    assert(cui_notification_push(&s, n, 0));
    notification_frame(ui, &s, .4);
    cui_rect card = entries[0].bounds;
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = card.x + 10, .y = card.y + 10}));
    notification_frame(ui, &s, 2);
    assert(entries[0].remaining == 5);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    cui_id action = 0, body = 0;
    for (size_t i = 0; i < count; i++) {
        if (sem[i].name.length == 5 && !memcmp(sem[i].name.data, "Retry", 5))
            action = sem[i].id;
        if (sem[i].name.length == 13 && !memcmp(sem[i].name.data, "Click details", 13))
            body = sem[i].id;
    }
    assert(action && body);
    cui_focus(ui, action);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 0, .y = 0}));
    notification_frame(ui, &s, 10);
    assert(entries[0].remaining == 5);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    notification_frame(ui, &s, 11);
    assert(counts.clicked == 1 && entries[0].phase == CUI_NOTIFICATION_PRESENT);
    cui_focus(ui, 0);
    notification_frame(ui, &s, 12);
    assert(entries[0].remaining == 4);
    pointer_notification(ui, (cui_rect){card.x + 20, card.y + 30, 20, 20}, CUI_POINTER_PRIMARY);
    notification_frame(ui, &s, 12.1);
    assert(entries[0].phase == CUI_NOTIFICATION_ENDING && counts.clicked == 2 &&
           counts.closed == 0);
    notification_frame(ui, &s, 12.3);
    assert(s.count == 0 && counts.closed == 1);
    n.id.key = 2;
    n.on_click = NULL;
    n.action_label = (cui_str){0};
    assert(cui_notification_push(&s, n, 13));
    notification_frame(ui, &s, 13.4);
    pointer_notification(ui, entries[0].bounds, CUI_POINTER_MIDDLE);
    notification_frame(ui, &s, 14);
    assert(entries[0].phase == CUI_NOTIFICATION_ENDING);
    notification_frame(ui, &s, 14.2);
    assert(s.count == 0 && counts.closed == 2);
    cui_theme theme = cui_theme_light();
    n.id.key = 3;
    n.autohide = true;
    n.content = notification_custom_content;
    n.content_user = &theme;
    assert(cui_notification_push(&s, n, 15));
    notification_frame(ui, &s, 15.4);
    sem = cui_semantics(ui, &count);
    cui_id custom = 0;
    for (size_t i = 0; i < count; i++)
        if (sem[i].name.length == 13 && !memcmp(sem[i].name.data, "Custom action", 13))
            custom = sem[i].id;
    assert(custom);
    cui_focus(ui, custom);
    notification_frame(ui, &s, 30);
    assert(entries[0].remaining == 5);
    cui_focus(ui, 0);
    cui_notification_clear(&s, 31);
    notification_frame(ui, &s, 31.2);
    n.id.key = 4;
    n.content = NULL;
    assert(cui_notification_push(&s, n, 32));
    notification_frame(ui, &s, 32.4);
    card = entries[0].bounds;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_MIDDLE,
                                           .x = card.x + 10,
                                           .y = card.y + 10}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_MIDDLE,
                                           .x = 0,
                                           .y = 0}));
    notification_frame(ui, &s, 32.5);
    assert(entries[0].phase == CUI_NOTIFICATION_PRESENT);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = card.x + 10, .y = card.y + 10}));
    notification_frame(ui, &s, 33);
    sem = cui_semantics(ui, &count);
    cui_id close = 0;
    for (size_t i = 0; i < count; i++)
        if (sem[i].name.length == 5 && !memcmp(sem[i].name.data, "Close", 5))
            close = sem[i].id;
    assert(close);
    int clicked = counts.clicked;
    pointer_notification(ui, cui_bounds(ui, close), CUI_POINTER_PRIMARY);
    notification_frame(ui, &s, 33.1);
    assert(entries[0].phase == CUI_NOTIFICATION_ENDING && counts.clicked == clicked);
    notification_frame(ui, &s, 33.3);
    assert(s.count == 0);
    cui_destroy(ui);
}
#endif
#ifndef CUI_STATUS_BASE_ONLY
static void notification_motion(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    assert(ui);
    cui_notification_entry entries[4];
    cui_notification_state s;
    cui_notification_settings settings = cui_notification_settings_default();
    assert(cui_notification_init(&s, entries, 4, settings, (cui_notification_host){0}));
    cui_notification n = cui_notification_default();
    n.autohide = false;
    n.height = 80;
    n.message = cui_string("Persistent");
    for (uint64_t i = 1; i <= 4; i++) {
        n.id = (cui_notification_id){3, i};
        assert(cui_notification_push(&s, n, 0));
    }
    notification_frame(ui, &s, .4);
    assert(entries[0].visibility == 0 && entries[1].motion_width == settings.width * .9f &&
           s.stack_height[2] == 122);
    cui_rect front = entries[3].bounds;
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = front.x + 10, .y = front.y + 10}));
    cui_notification_advance r = notification_frame(ui, &s, .5);
    assert(r.next_wake_seconds > .5 && s.stack_height[2] > 122 && s.stack_height[2] < 362 &&
           entries[0].motion_y > 42 && entries[0].motion_y < 282 && entries[0].visibility > 0);
    double time = .5;
    for (int i = 0; i < 300 && r.next_wake_seconds; i++) {
        time += .016;
        r = notification_frame(ui, &s, time);
    }
    assert(r.next_wake_seconds == 0 && s.stack_height[2] == 362 && entries[0].visibility == 1);
    r = notification_frame(ui, &s, time + .016);
    assert(!cui_needs_redraw(ui) && r.next_wake_seconds == 0);
    cui_destroy(ui);
}
#endif
static void notification_models(void) {
    cui_notification_entry entries[4];
    cui_notification_state s;
    notification_counts counts = {0};
    cui_notification_settings settings = cui_notification_settings_default();
    settings.max_visible = 2;
    cui_notification_host host = {send_notification, retract_notification, activate_notification,
                                  &counts};
    assert(cui_notification_init(&s, entries, 4, settings, host));
    cui_notification n = cui_notification_default();
    n.id = (cui_notification_id){1, 1};
    n.user = &counts;
    n.on_close = close_notification;
    n.on_click = click_notification;
    assert(cui_notification_push(&s, n, 0));
    assert(s.count == 1 && entries[0].phase == CUI_NOTIFICATION_STARTING);
    cui_notification_advance r = cui_notification_update(&s, .4, false);
    assert(r.presented == 1 && entries[0].remaining == 5);
    r = cui_notification_update(&s, 10, true);
    assert(entries[0].remaining == 5 && r.next_wake_seconds == 0);
    r = cui_notification_update(&s, 14.9, false);
    assert(entries[0].phase == CUI_NOTIFICATION_PRESENT && entries[0].remaining > .09);
    r = cui_notification_update(&s, 15, false);
    assert(r.ending == 1 && counts.closed == 0 && s.count == 1);
    r = cui_notification_update(&s, 15.199, false);
    assert(s.count == 1 && counts.closed == 0);
    r = cui_notification_update(&s, 15.2, false);
    assert(r.removed == 1 && s.count == 0 && counts.closed == 1);
    for (uint64_t i = 1; i <= 4; i++) {
        n.id.key = i;
        assert(cui_notification_push(&s, n, 20));
    }
    assert(!cui_notification_visible(&s, 0) && !cui_notification_visible(&s, 1) &&
           cui_notification_visible(&s, 2) && cui_notification_visible(&s, 3));
    assert(cui_notification_dismiss(&s, (cui_notification_id){1, 1}, 20));
    assert(cui_notification_visible(&s, 0));
    n.id.key = 3;
    assert(cui_notification_push(&s, n, 21));
    assert(s.count == 4 && entries[3].notification.id.key == 3 && counts.closed == 1);
    n.id.key = 5;
    assert(!cui_notification_push(&s, n, 21) && s.count == 4);
    assert(cui_notification_clear(&s, 22) == 3);
    r = cui_notification_update(&s, 22.3, false);
    assert(s.count == 0 && r.removed == 4 && counts.closed == 5);
    n.id.key = 9;
    n.delivery = CUI_NOTIFICATION_BOTH;
    n.custom_delivery = true;
    assert(cui_notification_push(&s, n, 30) && counts.sent == 1 && s.system_count == 1);
    cui_notification_update(&s, 30.4, false);
    cui_notification_update(&s, 36, false);
    cui_notification_update(&s, 36.3, false);
    assert(s.count == 0 && s.system_count == 1 && counts.retracted == 0);
    assert(cui_notification_system_click(&s, n.id, 37) && counts.activated == 1 &&
           counts.clicked == 1 && counts.retracted == 1 && s.system_count == 0);
    assert(!cui_notification_system_click(&s, n.id, 37));
    n.delivery = CUI_NOTIFICATION_SYSTEM;
    assert(cui_notification_push(&s, n, 40) && s.count == 0 && s.system_count == 1);
    assert(cui_notification_clear(&s, 41) == 1 && s.system_count == 0);
    counts.reject = true;
    assert(!cui_notification_push(&s, n, 42) && s.count == 0 && s.system_count == 0);
    counts.reject = false;
    for (uint64_t i = 1; i <= 101; i++) {
        n.id.key = i;
        assert(cui_notification_push(&s, n, 43));
    }
    assert(s.system_count == 100 &&
           !cui_notification_system_click(&s, (cui_notification_id){1, 1}, 44));
    assert(cui_notification_dismiss_type(&s, 1, 45) == 100 && s.system_count == 0);
    float heights[] = {180, 80};
    cui_notification_geometry g;
    assert(cui_notification_stack_geometry(heights, 2, 0, false, &g) && g.collapsed_height == 194 &&
           g.expanded_height == 274 && g.collapsed_y == 14 && g.expanded_y == 94);
    assert(cui_notification_stack_geometry(heights, 2, 1, true, &g) && g.collapsed_y == 114 &&
           g.expanded_y == 194);
    heights[0] = FLT_MAX;
    heights[1] = FLT_MAX;
    assert(!cui_notification_stack_geometry(heights, 2, 0, false, &g));
    heights[0] = NAN;
    assert(!cui_notification_stack_geometry(heights, 2, 0, false, &g));
}
typedef struct {
    cui_notification_state *state;
    cui_notification_close_event events[4];
    size_t previous_calls, count;
} notification_close_log;
static void record_close(void *user, const cui_notification_close_event *event) {
    notification_close_log *log = user;
    assert(log->count < sizeof log->events / sizeof *log->events);
    if (log->state)
        assert(log->previous_calls == log->count + 1);
    log->events[log->count++] = *event;
}
static void replace_on_close(void *user, cui_notification_id id) {
    notification_close_log *log = user;
    assert(log->count == log->previous_calls);
    for (size_t i = 0; i < log->state->count; i++) {
        cui_notification_id current = log->state->entries[i].notification.id;
        assert(current.type != id.type || current.key != id.key);
    }
    log->previous_calls++;
    if (id.key == 1) {
        cui_notification replacement = cui_notification_default();
        replacement.id = id;
        replacement.autohide = false;
        assert(cui_notification_push(log->state, replacement, 10.6));
    }
}
static void notification_close_observation(void) {
    cui_notification_entry entries[4];
    cui_notification_state state;
    notification_counts counts = {0};
    assert(cui_notification_init(&state, entries, 4, cui_notification_settings_default(),
                                 (cui_notification_host){.send = send_notification,
                                                         .retract = retract_notification,
                                                         .user = &counts}));
    notification_close_log log = {.state = &state};
    cui_notification_close_handler handler = {record_close, &log};
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){42, 1};
    note.user = &log;
    note.on_close = replace_on_close;
    note.custom_delivery = true;
    note.delivery = CUI_NOTIFICATION_BOTH;
    assert(cui_notification_push(&state, note, 0));
    note.id = (cui_notification_id){99, 2};
    note.autohide = false;
    note.delivery = CUI_NOTIFICATION_IN_APP;
    assert(cui_notification_push(&state, note, 0));
    note.id.key = 3;
    note.delivery = CUI_NOTIFICATION_SYSTEM;
    assert(cui_notification_push(&state, note, 0));
    assert(state.count == 2 && state.system_count == 2);
    assert(cui_notification_update_observe(&state, 900, .4, false, handler).presented == 2);
    assert(cui_notification_update_observe(&state, 900, 5.4, true, handler).ending == 0);
    assert(cui_notification_update_observe(&state, 900, 10.4, false, handler).ending == 1);
    assert(cui_notification_dismiss(&state, (cui_notification_id){99, 2}, 10.4));
    assert(cui_notification_dismiss(&state, note.id, 10.4));
    assert(log.count == 0 && counts.retracted == 1 && state.system_count == 1);
    assert(cui_notification_update_observe(&state, 900, 10.59, false, handler).removed == 0);
    cui_notification_advance result =
        cui_notification_update_observe(&state, 900, 10.6, false, handler);
    assert(result.removed == 2 && result.changed && result.next_wake_seconds > 10.6);
    assert(log.count == 2 && log.previous_calls == 2 && state.count == 1);
    assert(entries[0].notification.id.key == 1 && entries[0].phase == CUI_NOTIFICATION_STARTING);
    assert(state.system_count == 1 && counts.retracted == 1);
    assert(log.events[0].id.type == 42 && log.events[0].id.key == 1);
    assert(log.events[0].cause == CUI_NOTIFICATION_CLOSE_TIMEOUT);
    assert(log.events[1].id.type == 99 && log.events[1].id.key == 2);
    assert(log.events[1].cause == CUI_NOTIFICATION_CLOSE_EXPLICIT);
    for (size_t i = 0; i < log.count; i++) {
        assert(log.events[i].metadata.target == 900);
        assert(log.events[i].metadata.kind == CUI_COMPONENT_EVENT_LIFECYCLE);
        assert(log.events[i].metadata.flags == 0);
    }
    assert(!cui_notification_update_observe(&state, 900, 10.6, false, handler).removed);
    assert(cui_notification_dismiss(&state, (cui_notification_id){42, 1}, 11));
    assert(cui_notification_update_observe(&state, 0, 11.2, true, handler).removed == 1);
    assert(state.count == 0 && state.system_count == 0 && counts.retracted == 2);
    assert(log.count == 2 && result.removed == 2 && log.events[0].id.key == 1);
}

typedef struct {
    cui_notification_state *state;
    cui_notification_activation_event events[8];
    char trace[24];
    size_t count, length, closes;
    double dismiss_at;
} notification_activation_log;
static void trace_notification(notification_activation_log *log, char stage) {
    assert(log->length < sizeof log->trace);
    log->trace[log->length++] = stage;
}
static void record_activation(void *user, const cui_notification_activation_event *event) {
    notification_activation_log *log = user;
    assert(log->count < sizeof log->events / sizeof *log->events);
    trace_notification(log, 'E');
    log->events[log->count++] = *event;
}
static bool send_system_notice(void *user, const cui_notification *notice) {
    assert(notice->id.key == 600);
    trace_notification(user, 'S');
    return true;
}
static void activate_system_notice(void *user, cui_notification_id id) {
    notification_activation_log *log = user;
    assert(id.key == 600 && log->state->system_count == 1);
    trace_notification(log, 'H');
}
static void retract_system_notice(void *user, cui_notification_id id) {
    notification_activation_log *log = user;
    assert(id.key == 600 && log->state->system_count == 0);
    trace_notification(log, 'R');
}
static void click_system_notice(void *user, cui_notification_id id) {
    notification_activation_log *log = user;
    assert(id.key == 600 && log->state->entries[0].phase == CUI_NOTIFICATION_ENDING);
    trace_notification(log, 'C');
}
static void notification_system_observation(void) {
    cui_notification_entry entry;
    cui_notification_state state;
    notification_activation_log log = {.state = &state};
    cui_notification_host host = {send_system_notice, retract_system_notice, activate_system_notice,
                                  &log};
    assert(cui_notification_init(&state, &entry, 1, cui_notification_settings_default(), host));
    cui_notification notice = cui_notification_default();
    notice.id = (cui_notification_id){UINT64_MAX, 600};
    notice.custom_delivery = true;
    notice.delivery = CUI_NOTIFICATION_BOTH;
    notice.on_click = click_system_notice;
    notice.user = &log;
    assert(cui_notification_push(&state, notice, 0));
    cui_notification_activation_handler handler = {record_activation, &log};
    assert(!cui_notification_system_click_observe(&state, 900, (cui_notification_id){0, 600}, .5,
                                                  handler));
    assert(log.count == 0 && log.length == 1 && state.system_count == 1);
    assert(cui_notification_system_click_observe(&state, 900, notice.id, .5, handler));
    assert(!cui_notification_system_click_observe(&state, 900, notice.id, .5, handler));
    assert(log.count == 1 && log.length == 5 && !memcmp(log.trace, "SHRCE", 5));
    assert(state.count == 1 && entry.phase == CUI_NOTIFICATION_ENDING && !state.system_count);
    assert(log.events[0].kind == CUI_NOTIFICATION_ACTIVATION_SYSTEM);
    assert(log.events[0].id.type == UINT64_MAX && log.events[0].id.key == 600);
    assert(log.events[0].activation_count == 1 && !log.events[0].trigger);
    assert(log.events[0].metadata.target == 900 && !log.events[0].metadata.flags);
    assert(log.events[0].metadata.kind == CUI_COMPONENT_EVENT_ACTIVATE);
}
#ifndef CUI_STATUS_BASE_ONLY
static void notification_close_frame_observation(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_notification_entry entry;
    cui_notification_state state;
    cui_theme theme = cui_theme_light();
    assert(ui && cui_notification_init(&state, &entry, 1, cui_notification_settings_default(),
                                       (cui_notification_host){0}));
    notification_close_log log = {0};
    cui_notification_close_handler handler = {record_close, &log};
    cui_rect viewport = {0, 0, 600, 400};
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){1, 2};
    assert(cui_notification_push(&state, note, 0));
    assert(cui_notification_dismiss(&state, note.id, 0));
    cui_notification_advance result = {.next_wake_seconds = 99};
    assert(
        !cui_notifications_observe(ui, 900, &theme, &state, viewport, 1, true, handler, &result));
    assert(state.count == 1 && log.count == 0 && result.next_wake_seconds == 99);
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_end_frame(ui);
    assert(state.count == 1 && log.count == 0);
    assert(cui_begin_frame(ui, 600, 400, .016f));
    uint64_t frame = cui_frame_sequence(ui);
    assert(
        cui_notifications_observe(ui, 900, &theme, &state, viewport, 1, false, handler, &result));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && result.removed == 1 && log.count == 1);
    assert(log.events[0].metadata.flags == CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(log.events[0].metadata.frame_sequence == frame && log.events[0].metadata.target == 900);
    note.id.key = 3;
    assert(cui_notification_push(&state, note, 1));
    assert(cui_notification_dismiss(&state, note.id, 1));
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 12, (cui_box){.width = 600, .height = 400, .inert = true});
    assert(cui_notifications_observe(ui, 900, &theme, &state, viewport, 2, true, handler, &result));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && result.removed == 1 && log.count == 2);
    assert(log.events[1].metadata.flags == 0 && log.events[1].metadata.target == 900);
    cui_destroy(ui);
    assert(log.events[1].id.key == 3 && log.events[1].cause == CUI_NOTIFICATION_CLOSE_EXPLICIT);
}
static void notification_intent_artwork(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 600});
    cui_theme t = cui_theme_light();
    t.info = (cui_color){11, 21, 31, 255};
    t.success = (cui_color){12, 22, 32, 255};
    t.warning = (cui_color){13, 23, 33, 255};
    t.danger = (cui_color){14, 24, 34, 255};
    cui_notification_entry entries[4];
    cui_notification_state state;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(ui && cui_notification_init(&state, entries, 4, settings, (cui_notification_host){0}));
    unsigned seen = 0;
    for (int kind = CUI_NOTIFICATION_INFO; kind <= CUI_NOTIFICATION_ERROR; kind++) {
        assert(cui_notification_init(&state, entries, 4, settings, (cui_notification_host){0}));
        cui_notification n = cui_notification_default();
        n.id = (cui_notification_id){1, (uint64_t)kind};
        n.kind = (cui_notification_kind)kind;
        n.message = cui_string("Message");
        n.height = 80;
        n.autohide = false;
        assert(cui_notification_push(&state, n, 0));
        assert(cui_begin_frame(ui, 600, 600, 0));
        cui_notifications(ui, 910, &t, &state, (cui_rect){0, 0, 600, 600}, .4);
        cui_draw_list draw = cui_end_frame(ui);
        for (size_t i = 0; i < draw.count; i++)
            if (draw.commands[i].type == CUI_DRAW_IMAGE) {
                cui_draw_command c = draw.commands[i];
                assert(c.bitmap.tint.r >= 11 && c.bitmap.tint.r <= 14);
                seen |= 1u << (c.bitmap.tint.r - 11);
                assert(cui_bitmap_valid(c.bitmap.bitmap) && c.bounds.w == t.font_size);
                unsigned coverage = 0;
                for (unsigned y = 0; y < c.bitmap.bitmap.height; y++)
                    for (unsigned x = 0; x < c.bitmap.bitmap.width; x++)
                        coverage +=
                            c.bitmap.bitmap.pixels[y * c.bitmap.bitmap.stride + x * 4 + 3] > 0;
                assert(coverage > 20);
            }
    }
    assert(seen == 15 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
#endif
#ifndef CUI_STATUS_BASE_ONLY
static const cui_semantic *notification_semantic(cui_context *ui, cui_id id) {
    size_t count;
    const cui_semantic *items = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (items[i].id == id)
            return &items[i];
    return NULL;
}
static void notice_action_hook(void *user, cui_notification_id id) {
    notification_activation_log *log = user;
    assert(id.key == 333);
    trace_notification(log, 'A');
    if (log->dismiss_at)
        assert(cui_notification_dismiss(log->state, id, log->dismiss_at));
}
static void notice_card_hook(void *user, cui_notification_id id) {
    notification_activation_log *log = user;
    assert(id.key == 333 && log->state->entries[0].phase == CUI_NOTIFICATION_ENDING);
    trace_notification(log, 'B');
}
static void notice_finished(void *user, const cui_notification_close_event *event) {
    notification_activation_log *log = user;
    assert(event->id.key == 333 && event->cause == CUI_NOTIFICATION_CLOSE_EXPLICIT);
    assert(log->state->count == 0);
    trace_notification(log, 'F');
    log->closes++;
}
static void invoke_notice(cui_context *ui, cui_id target) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = target,
                                           .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
}
static cui_notification_advance notification_events_frame(cui_context *ui,
                                                          notification_activation_log *log,
                                                          double now, bool responsive, bool inert) {
    cui_theme theme = cui_theme_light();
    cui_notification_advance result;
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_begin_box(ui, 93, (cui_box){.width = 600, .height = 400, .inert = inert});
    assert(cui_notifications_with_events(
        ui, 900, &theme, log->state, (cui_rect){0, 0, 600, 400}, now, responsive,
        (cui_notification_handlers){.activation = {record_activation, log},
                                    .close = {notice_finished, log}},
        &result));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void notification_activation_observation(bool responsive) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_notification_entry entry;
    cui_notification_state state;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    notification_activation_log log = {.state = &state};
    cui_notification n = cui_notification_default();
    n.id = (cui_notification_id){UINT64_MAX, 333};
    n.message = cui_string("Open report");
    n.action_label = cui_string("Review");
    n.height = 96;
    n.autohide = false;
    n.on_click = notice_card_hook;
    n.on_action = notice_action_hook;
    n.user = &log;
    assert(ui && cui_notification_init(&state, &entry, 1, settings, (cui_notification_host){0}));
    assert(cui_notification_push(&state, n, 0));
    notification_events_frame(ui, &log, .4, responsive, false);
    cui_id action = cui_notification_part_id(900, n.id, CUI_NOTIFICATION_PART_ACTION);
    cui_id card = cui_notification_part_id(900, n.id, CUI_NOTIFICATION_PART_CARD);
    cui_id close = cui_notification_part_id(900, n.id, CUI_NOTIFICATION_PART_CLOSE);
    assert(notification_semantic(ui, action) && notification_semantic(ui, card));
    cui_focus(ui, action);
    notification_events_frame(ui, &log, .41, responsive, false);
    assert(cui_focused(ui) == action);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    notification_events_frame(ui, &log, .45, responsive, false);
    assert(log.count == 1 && log.length == 2 && !memcmp(log.trace, "AE", 2));
    assert(entry.phase == CUI_NOTIFICATION_PRESENT);
    const cui_notification_activation_event *event = &log.events[0];
    assert(event->kind == CUI_NOTIFICATION_ACTIVATION_ACTION && event->trigger == action);
    assert(event->id.type == UINT64_MAX && event->id.key == 333);
    assert(event->metadata.target == 900 && event->metadata.kind == CUI_COMPONENT_EVENT_ACTIVATE);
    assert(event->activation_count == 1 && event->metadata.activation.target == action);
    assert(event->metadata.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(event->metadata.activation.key == CUI_KEY_ENTER);
    assert(!cui_event_consumed(ui, 0));
    invoke_notice(ui, action);
    invoke_notice(ui, action);
    notification_events_frame(ui, &log, .5, responsive, false);
    assert(log.count == 2 && log.length == 4 && !memcmp(log.trace, "AEAE", 4));
    assert(log.events[1].activation_count == 2 && log.events[1].trigger == action);
    assert(log.events[1].metadata.flags == CUI_COMPONENT_EVENT_HAS_FRAME);

    cui_rect bounds = cui_bounds(ui, action);
    pointer_notification(ui, bounds, CUI_POINTER_PRIMARY);
    notification_events_frame(ui, &log, .55, responsive, false);
    assert(log.count == 3 && log.events[2].metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(log.events[2].metadata.activation.has_press &&
           log.events[2].metadata.activation.has_release);
    assert(log.events[2].metadata.activation.release.button == CUI_POINTER_PRIMARY);
    cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                         .x = bounds.x + bounds.w / 2,
                         .y = bounds.y + bounds.h / 2,
                         .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, pointer));
    notification_events_frame(ui, &log, .6, responsive, false);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    notification_events_frame(ui, &log, .65, responsive, false);
    assert(log.count == 3 && log.length == 6);
    invoke_notice(ui, action);
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_end_frame(ui);
    assert(log.count == 3 && log.length == 6);
    notification_events_frame(ui, &log, .7, responsive, false);
    invoke_notice(ui, action);
    notification_events_frame(ui, &log, .75, responsive, true);
    assert(log.count == 3 && log.length == 6);
    notification_events_frame(ui, &log, .8, responsive, false);
    cui_focus(ui, card);
    notification_events_frame(ui, &log, .85, responsive, false);
    assert(notification_semantic(ui, close));
    /* Delivery follows the existing operation order even with reversed indices. */
    invoke_notice(ui, close);
    invoke_notice(ui, action);
    invoke_notice(ui, card);
    log.dismiss_at = .9;
    cui_notification_advance result = notification_events_frame(ui, &log, .9, responsive, false);
    assert(log.count == 6 && log.length == 11 && !memcmp(log.trace + 6, "AEBEE", 5));
    assert(log.events[3].kind == CUI_NOTIFICATION_ACTIVATION_ACTION);
    assert(log.events[4].kind == CUI_NOTIFICATION_ACTIVATION_CARD);
    assert(log.events[5].kind == CUI_NOTIFICATION_ACTIVATION_CLOSE);
    size_t indices[] = {1, 2, 0};
    for (size_t i = 0; i < 3; ++i) {
        const cui_component_event_metadata *metadata = &log.events[3 + i].metadata;
        assert(metadata->source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
        assert(metadata->flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
        assert(metadata->event_index == indices[i]);
    }
    assert(result.changed && !result.removed && log.closes == 0);
    notification_events_frame(ui, &log, 1.0, responsive, false);
    assert(!notification_semantic(ui, action));
    result = notification_events_frame(ui, &log, 1.1, responsive, false);
    assert(log.count == 6 && log.closes == 1 && result.removed == 1 && log.trace[11] == 'F');
    cui_destroy(ui);
    assert(log.events[5].trigger == close);
}
static cui_draw_list notification_presentation_frame(cui_context *ui, cui_notification_state *state,
                                                     double now, bool responsive) {
    cui_theme theme = cui_theme_light();
    cui_notification_advance next;
    assert(cui_begin_frame(ui, 600, 400, .016f));
    cui_rect viewport = {0, 0, 600, 400};
    if (responsive)
        assert(cui_notifications_responsive(ui, 900, &theme, state, viewport, now, &next));
    else
        assert(cui_notifications_checked(ui, 900, &theme, state, viewport, now, &next));
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void notification_resize_frame(cui_context *ui, cui_notification_state *state,
                                      cui_rect viewport, double now, bool responsive) {
    cui_theme theme = cui_theme_light();
    cui_notification_advance next;
    assert(cui_begin_frame(ui, viewport.x + viewport.w, viewport.h, .016f));
    bool rendered = responsive
                        ? cui_notifications_responsive(ui, 900, &theme, state, viewport, now, &next)
                        : cui_notifications_checked(ui, 900, &theme, state, viewport, now, &next);
    assert(rendered);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void notification_viewport_reflow(cui_notification_anchor placement, bool responsive) {
    cui_context *ui = cui_create((cui_config){.width = 624, .height = 400});
    cui_notification_settings settings = cui_notification_settings_default();
    settings.placement = placement;
    cui_notification_state state;
    cui_notification_entry entries[3];
    assert(ui && cui_notification_init(&state, entries, 3, settings, (cui_notification_host){0}));
    cui_notification note = cui_notification_default();
    note.title = cui_string("Review");
    note.message = cui_string("The bookmarked workspace report is ready for you to review.");
    note.autohide = false;
    for (uint64_t key = 1; key <= 3; ++key) {
        note.id = (cui_notification_id){1, key};
        assert(cui_notification_push(&state, note, 0));
    }

    const cui_id front_id = cui_notification_part_id(900, note.id, CUI_NOTIFICATION_PART_CARD);
    const cui_id close_id = cui_notification_part_id(900, note.id, CUI_NOTIFICATION_PART_CLOSE);
    const float widths[] = {600, 214, 348, 650, 18};
    double now = .5;
    float initial_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        cui_rect viewport = {24, 0, widths[i], 400};
        notification_resize_frame(ui, &state, viewport, now, responsive);
        float width = fminf(settings.width,
                            fmaxf(1, viewport.w - settings.margin_left - settings.margin_right));
        cui_rect front = cui_bounds(ui, front_id);
        assert(fabsf(front.w - width) < .01f);
        assert(front.x >= viewport.x && front.x + front.w <= viewport.x + viewport.w + .01f);
        assert(fabsf(entries[0].motion_width - .9f * width) < .01f);
        if (responsive) {
            cui_rect close = cui_bounds(ui, close_id);
            assert(close.w > 0 && close.x >= front.x &&
                   close.x + close.w <= front.x + front.w + .01f);
            if (i == 0)
                initial_height = front.h;
            if (i == 1)
                assert(front.h > initial_height);
        }
        now += .016;
    }

    cui_rect viewport = {24, 0, 600, 400};
    notification_resize_frame(ui, &state, viewport, now, responsive);
    cui_rect front = cui_bounds(ui, front_id);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = front.x + 10, .y = front.y + 10}));
    now += .04;
    notification_resize_frame(ui, &state, viewport, now, responsive);
    float expanding = entries[0].motion_width / settings.width;
    assert(expanding > .9f && expanding < 1 && entries[0].velocity_width > 0);
    float old_velocity = entries[0].velocity_width / settings.width;
    viewport.w = 270;
    notification_resize_frame(ui, &state, viewport, now, responsive);
    const float narrow = viewport.w - settings.margin_left - settings.margin_right;
    assert(fabsf(entries[0].motion_width / narrow - expanding) < .0001f);
    assert(fabsf(entries[0].velocity_width / narrow - old_velocity) < .0001f);
    assert(state.count == 3 && entries[2].phase == CUI_NOTIFICATION_PRESENT);
    cui_destroy(ui);
}

static void notification_text_defaults(void) {
    cui_context *ui = cui_create((cui_config){.width = 560, .height = 400});
    assert(ui);
    cui_notification_state state;
    cui_notification_entry entries[1];
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    settings.width = 480;
    assert(cui_notification_init(&state, entries, 1, settings, (cui_notification_host){0}));
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){1, 2};
    note.title = cui_string("Review");
    note.message = cui_string("The bookmarked workspace report is ready for you to review.");
    assert(cui_notification_push(&state, note, 0));
    const cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_COLOR | CUI_TEXT_DEFAULT_FAMILY |
                  CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 21,
        .line_height = 30,
        .style = {.family = 3, .weight = CUI_TEXT_WEIGHT_BOLD},
        .color = {34, 56, 78, 195}};
    size_t body_lines[2] = {0};
    float heights[2] = {0};
    for (size_t frame = 0; frame < 2; ++frame) {
        float width = frame == 0 ? 560 : 230;
        assert(cui_begin_frame(ui, width, 400, .016f));
        cui_begin_box(ui, 901, (cui_box){0});
        assert(cui_set_text_defaults_v2(ui, type));
        cui_theme theme = cui_theme_light();
        cui_notification_advance next;
        assert(cui_notifications_responsive(ui, 900, &theme, &state, (cui_rect){0, 0, width, 400},
                                            .5 + frame, &next));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        size_t titles = 0;
        float last_y = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            assert(cmd->font_size == 21 && equal(cmd->color, type.color));
            assert(cmd->text_style.family == 3 && cmd->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
            if (cmd->text.length == note.title.length &&
                memcmp(cmd->text.data, note.title.data, note.title.length) == 0) {
                titles++;
            } else {
                if (body_lines[frame])
                    assert(fabsf(cmd->bounds.y - last_y - 30) < .001f);
                last_y = cmd->bounds.y;
                body_lines[frame]++;
            }
        }
        assert(titles == 1 && body_lines[frame] > 0);
        cui_rect card =
            cui_bounds(ui, cui_notification_part_id(900, note.id, CUI_NOTIFICATION_PART_CARD));
        cui_rect close =
            cui_bounds(ui, cui_notification_part_id(900, note.id, CUI_NOTIFICATION_PART_CLOSE));
        assert(close.w > 0 && close.x + close.w <= card.x + card.w);
        heights[frame] = card.h;
    }
    assert(body_lines[1] > body_lines[0] && heights[1] > heights[0]);
    cui_destroy(ui);
}

static void notification_close_without_hover(void) {
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
    cui_notification_entry entries[1];
    cui_notification_state state;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    notification_counts counts = {0};
    assert(ui && cui_notification_init(&state, entries, 1, settings, (cui_notification_host){0}));
    for (int path = 0; path < 3; path++) {
        double now = 2 * path;
        cui_notification n = cui_notification_default();
        n.id = (cui_notification_id){71, path + 1};
        n.message = cui_string("Changes saved");
        n.autohide = false;
        n.on_close = close_notification;
        n.user = &counts;
        assert(cui_notification_push(&state, n, now));
        notification_presentation_frame(ui, &state, now + .5, true);
        cui_id id = cui_notification_part_id(900, n.id, CUI_NOTIFICATION_PART_CLOSE);
        const cui_semantic *close = notification_semantic(ui, id);
        assert(close && close->role == CUI_ROLE_BUTTON && !close->disabled &&
               !close->tab_stop_disabled);
        assert(close->bounds.w == 28 && close->bounds.h == 28);
        if (path == 0) {
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
            notification_presentation_frame(ui, &state, now + .6, true);
            assert(cui_focused(ui) == id);
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
        } else if (path == 1) {
            assert(cui_queue_event(
                ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                .accessibility_target = id,
                                .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
        } else {
            cui_event e = {.type = CUI_EVENT_POINTER_DOWN,
                           .pointer_type = CUI_POINTER_TOUCH,
                           .pointer_id = 17,
                           .x = close->bounds.x + close->bounds.w / 2,
                           .y = close->bounds.y + close->bounds.h / 2};
            assert(cui_queue_event(ui, e));
            e.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, e));
        }
        notification_presentation_frame(ui, &state, now + .7, true);
        assert(state.count == 1 && entries[0].phase == CUI_NOTIFICATION_ENDING &&
               counts.closed == path);
        notification_presentation_frame(ui, &state, now + .8, true);
        close = notification_semantic(ui, id);
        assert(!close || close->disabled);
        notification_presentation_frame(ui, &state, now + 1, true);
        assert(state.count == 0 && counts.closed == path + 1);
    }
    cui_destroy(ui);
}
static void notification_separate_actions(bool responsive) {
    float widths[] = {164, 260, 320, 390};
    for (size_t width = responsive ? 0 : 1; width < sizeof(widths) / sizeof(widths[0]); width++) {
        cui_context *ui = cui_create((cui_config){.width = 600, .height = 400});
        assert(ui);
        cui_notification_entry entries[1];
        cui_notification_state state;
        notification_counts counts = {0};
        cui_notification_settings settings = cui_notification_settings_default();
        settings.width = widths[width];
        settings.reduced_motion = true;
        assert(cui_notification_init(&state, entries, 1, settings, (cui_notification_host){0}));
        cui_notification n = cui_notification_default();
        n.id = (cui_notification_id){99, 1};
        n.kind = CUI_NOTIFICATION_WARNING;
        n.title = cui_string("A longer workspace update title");
        n.message = cui_string(responsive ? "Tasks are ready for review on this workspace. "
                                            "Open the list to see the changes."
                                          : "Tasks are ready for review.");
        n.action_label = cui_string("Review");
        n.on_action = activate_notification;
        n.on_close = close_notification;
        n.user = &counts;
        n.autohide = false;
        assert(cui_notification_push(&state, n, 0));
        notification_presentation_frame(ui, &state, .4, responsive);
        notification_presentation_frame(ui, &state, .5, responsive);
        cui_rect card = entries[0].bounds;
        assert(cui_queue_event(
            ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = card.x + 30, .y = card.y + 30}));
        notification_presentation_frame(ui, &state, .6, responsive);
        cui_theme theme = cui_theme_light();
        cui_draw_list draw = notification_presentation_frame(ui, &state, .7, responsive);
        float last_body_line = 0;
        size_t title_lines = 0, message_lines = 0;
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *c = &draw.commands[i];
            if (c->type != CUI_DRAW_TEXT || c->font_size != theme.font_size)
                continue;
            if (c->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD)
                title_lines++;
            else
                message_lines++;
            if (c->bounds.y + c->bounds.h > last_body_line)
                last_body_line = c->bounds.y + c->bounds.h;
        }
        if (responsive)
            assert(title_lines > 0 && message_lines > 1);
        size_t count;
        const cui_semantic *sem = cui_semantics(ui, &count);
        cui_rect action = {0}, close = {0};
        for (size_t i = 0; i < count; i++) {
            if (sem[i].name.length == 6 && !memcmp(sem[i].name.data, "Review", 6))
                action = sem[i].bounds;
            if (sem[i].name.length == 5 && !memcmp(sem[i].name.data, "Close", 5))
                close = sem[i].bounds;
        }
        assert(action.w > 0 && close.w >= (responsive ? 24 : 20));
        assert(action.x >= card.x && action.x + action.w <= card.x + card.w);
        assert(close.x >= card.x && close.x + close.w <= card.x + card.w);
        if (responsive && width == 0)
            assert(title_lines > 1 && action.y >= last_body_line);
        else if (responsive && width == 3)
            assert(action.y < last_body_line);
        assert(action.x + action.w <= close.x || close.x + close.w <= action.x ||
               action.y + action.h <= close.y || close.y + close.h <= action.y);
        pointer_notification(ui, action, CUI_POINTER_PRIMARY);
        notification_presentation_frame(ui, &state, .8, responsive);
        assert(counts.activated == 1 && counts.closed == 0);
        pointer_notification(ui, close, CUI_POINTER_PRIMARY);
        notification_presentation_frame(ui, &state, .9, responsive);
        notification_presentation_frame(ui, &state, 1.1, responsive);
        assert(counts.activated == 1 && counts.closed == 1);
        cui_destroy(ui);
    }
}
#endif
int main(void) {
#ifndef CUI_STATUS_BASE_ONLY
    notification_text_defaults();
    notification_close_without_hover();
    notification_separate_actions(false);
    notification_separate_actions(true);
    notification_intent_artwork();
#endif
    marker_models();
    shimmer_models();
    notification_models();
    notification_close_observation();
    notification_system_observation();
#ifndef CUI_STATUS_BASE_ONLY
    marker_render();
    shimmer_render();
    loading_text_follows_current_scope();
    marker_highlight_colors();
    notification_render();
    notification_close_frame_observation();
    notification_activation_observation(false);
    notification_activation_observation(true);
    notification_viewport_reflow(CUI_NOTIFICATION_TOP_RIGHT, true);
    notification_viewport_reflow(CUI_NOTIFICATION_TOP_CENTER, false);
    notification_viewport_reflow(CUI_NOTIFICATION_TOP_LEFT, true);
    notification_interactions();
    notification_autoheight();
    notification_theme_tokens();
    notification_action_fades();
    notification_motion();
#endif
#ifdef CUI_STATUS_BASE_ONLY
    cui_marker_options o = cui_marker_options_default();
    cui_marker_plan p;
    assert(cui_base_marker(o, NULL, 0, &p));
    assert(p.alignment == CUI_MARKER_ALIGN_START && !p.animated);
    o.variant = CUI_MARKER_SEPARATOR;
    assert(cui_base_marker(o, NULL, 0, &p) && p.alignment == CUI_MARKER_ALIGN_CENTER);
    o.loading = true;
    assert(cui_base_marker(o, NULL, 0, &p) && p.spinner && p.animated);
    cui_marker_child icon = {.kind = CUI_MARKER_ICON};
    assert(cui_base_marker(o, &icon, 1, &p) && !p.spinner && !p.animated);
    o.width = NAN;
    assert(!cui_base_marker(o, NULL, 0, &p));
    return 0;
#else
#ifdef CUI_STATUS_BASE_ONLY
    cui_theme themes[4] = {
        {.font_size = 14, .radius = 8, .surface = {1, 2, 3, 255}, .text = {4, 5, 6, 255}}};
    for (size_t i = 1; i < 4; i++)
        themes[i] = themes[0];
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    cui_tag_options o = cui_tag_options_default();
    assert(o.variant == CUI_TAG_SECONDARY && o.size == CUI_STATUS_MEDIUM);
    for (size_t i = 0; i < 4; i++) {
        cui_theme *t = &themes[i];
        cui_tag_style s;
        assert(cui_tag_resolve(t, o, false, &s));
        assert(equal(s.background, t->secondary));
        assert(s.padding_x == 10 && s.padding_y == 4 && s.radius == t->radius);
        for (int v = CUI_TAG_PRIMARY; v <= CUI_TAG_INFO; v++) {
            o.variant = (cui_tag_variant)v;
            o.outline = false;
            assert(cui_tag_resolve(t, o, false, &s));
            cui_color bg = s.background, border = s.border;
            o.outline = true;
            assert(cui_tag_resolve(t, o, false, &s));
            assert(s.background.a == 0 && equal(s.foreground, bg) && equal(s.border, border));
        }
        o = cui_tag_options_default();
        o.size = CUI_STATUS_SMALL;
        assert(cui_tag_resolve(t, o, false, &s));
        assert(s.padding_x == 6 && s.padding_y == 2 && s.radius == t->radius / 2);
        o.custom_radius = true;
        o.radius = 0;
        assert(cui_tag_resolve(t, o, false, &s) && s.radius == 0);
        o.pill = true;
        assert(cui_tag_resolve(t, o, false, &s) && s.radius > 1000);
        o = cui_tag_options_default();
#ifndef CUI_STATUS_BASE_ONLY
        cui_context *ui = cui_create((cui_config){.width = 300, .height = 100});
        assert(ui);
        assert(cui_begin_frame(ui, 300, 100, .016f));
        assert(cui_tag(ui, 21, t, cui_string("Ready"), o));
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        bool text = false, border = false;
        for (size_t k = 0; k < list.count; k++) {
            text |= list.commands[k].type == CUI_DRAW_TEXT;
            border |= list.commands[k].type == CUI_DRAW_BORDER;
        }
        assert(text && border);
        size_t count;
        const cui_semantic *sem = cui_semantics(ui, &count);
        assert(count == 1 && sem[0].id == 21 && sem[0].role == CUI_ROLE_LABEL);
        cui_destroy(ui);
#endif
    }
    cui_theme custom_secondary = themes[0];
    custom_secondary.secondary = (cui_color){17, 33, 49, 255};
    custom_secondary.secondary_foreground = (cui_color){201, 211, 221, 255};
    cui_tag_style secondary_style;
    cui_tag_options secondary_options = cui_tag_options_default();
    assert(cui_tag_resolve(&custom_secondary, secondary_options, false, &secondary_style));
    assert(equal(secondary_style.background, custom_secondary.secondary));
    assert(equal(secondary_style.foreground, custom_secondary.secondary_foreground));
    secondary_options.outline = true;
    assert(cui_tag_resolve(&custom_secondary, secondary_options, false, &secondary_style));
    assert(secondary_style.background.a == 0 &&
           equal(secondary_style.foreground, custom_secondary.muted));
    cui_tag_style s = {.radius = 123};
    o = cui_tag_options_default();
    o.radius = NAN;
    assert(!cui_tag_resolve(&themes[0], o, false, &s) && s.radius == 123);
    o = cui_tag_options_default();
    o.variant = CUI_TAG_PALETTE;
    o.palette = (cui_tag_palette){.scale50 = {1, 2, 3, 255},
                                  .scale200 = {4, 5, 6, 255},
                                  .scale600 = {7, 8, 9, 255},
                                  .scale950 = {10, 11, 12, 255},
                                  .scale800 = {13, 14, 15, 255},
                                  .scale300 = {16, 17, 18, 255}};
    assert(cui_tag_resolve(&themes[0], o, false, &s) && s.background.r == 1 &&
           s.foreground.r == 7 && s.border.r == 4);
    o.palette.dark = true;
    assert(cui_tag_resolve(&themes[0], o, false, &s) && s.background.r == 10 &&
           s.background.a == 127 && s.foreground.r == 16 && s.border.r == 13);
    assert(cui_tag_resolve(&themes[0], o, true, &s) && s.background.a == 114);
    cui_tag_palette named;
    assert(cui_tag_named_palette(CUI_STATUS_COLOR_BLUE, false, &named));
    assert(named.scale50.r == 239 && named.scale50.g == 246 && named.scale50.b == 255);
    for (int name = CUI_STATUS_COLOR_WHITE; name <= CUI_STATUS_COLOR_ROSE; name++)
        assert(cui_tag_named_palette((cui_status_color)name, true, &named) && named.dark);
    named.dark = false;
    assert(!cui_tag_named_palette((cui_status_color)99, true, &named) && !named.dark);
#ifndef CUI_STATUS_BASE_ONLY
    cui_context *ui = cui_create((cui_config){.width = 300, .height = 100});
    assert(ui);
    o = cui_tag_options_default();
    assert(cui_begin_frame(ui, 300, 100, .016f));
    assert(cui_begin_tag(ui, 44, &themes[0], o, &s));
    cui_begin_box(ui, 45, (cui_box){.width = 40, .height = 20});
    cui_end_box(ui);
    cui_end_tag(ui, 44, &s);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    bool geometry = false;
    for (size_t i = 0; i < list.count; i++)
        if (list.commands[i].type == CUI_DRAW_RECT &&
            equal(list.commands[i].color, themes[0].secondary)) {
            assert(list.commands[i].bounds.w == 60 && list.commands[i].bounds.h == 28);
            geometry = true;
        }
    assert(geometry);
    cui_destroy(ui);
#endif
    return 0;
#endif
}
