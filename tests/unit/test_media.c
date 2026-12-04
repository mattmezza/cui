/* SPDX-License-Identifier: MIT */
#include "cui/cui_media.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static unsigned char pixels[4 * 4 * 4];
typedef struct {
    cui_image_load load;
    size_t polls;
} loader;
static cui_image_load poll(void *user, cui_image_source source) {
    loader *l = user;
    assert(source.identity);
    l->polls++;
    return l->load;
}
static void images(void) {
    cui_image_layout r;
    cui_image_geometry g = {100, 100, 0, CUI_IMAGE_CONTAIN};
    assert(cui_image_layout_resolve(g, 200, 100, &r));
    assert(r.destination.y == 25 && r.destination.w == 100 && r.destination.h == 50);
    g.fit = CUI_IMAGE_COVER;
    assert(cui_image_layout_resolve(g, 200, 100, &r) && r.source.x == 50 && r.source.w == 100 &&
           r.destination.h == 100);
    g.fit = CUI_IMAGE_FILL;
    assert(cui_image_layout_resolve(g, 200, 100, &r) && r.source.w == 200 &&
           r.destination.h == 100);
    g.fit = CUI_IMAGE_NONE;
    assert(cui_image_layout_resolve(g, 200, 100, &r) && r.source.x == 50 && r.source.w == 100);
    g = (cui_image_geometry){100, 100, 0, CUI_IMAGE_SCALE_DOWN};
    assert(cui_image_layout_resolve(g, 20, 10, &r) && r.destination.x == 40 &&
           r.destination.y == 45);
    g = (cui_image_geometry){160, 0, 16.f / 9, CUI_IMAGE_COVER};
    assert(cui_image_layout_resolve(g, 0, 0, &r) && r.height == 90);
    g = (cui_image_geometry){0, 50, 0, CUI_IMAGE_CONTAIN};
    assert(cui_image_layout_resolve(g, 200, 100, &r) && r.width == 100);
    g.width = NAN;
    assert(!cui_image_layout_resolve(g, 20, 20, &r));
    cui_image_frame frames[2] = {{pixels, 4, 4, 16, 1, .1}, {pixels, 4, 4, 16, 2, .2}};
    assert(cui_image_frame_valid(frames[0]));
    cui_image_frame invalid = frames[0];
    invalid.stride = 15;
    assert(!cui_image_frame_valid(invalid));
    loader l = {.load = {CUI_IMAGE_PENDING, NULL, 0}};
    cui_image_state state = {0};
    cui_image_source source = {.kind = CUI_IMAGE_ASSET, .identity = 1};
    cui_image_clock clock = {true, true, false, 10};
    cui_image_result result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.valid && !result.loading_visible && result.next_wake_seconds == 10.2);
    clock.now_seconds = 10.1;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(!result.loading_visible && l.polls == 2);
    clock.now_seconds = 10.3;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.loading_visible);
    l.load = (cui_image_load){CUI_IMAGE_READY, frames, 2};
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.frame == frames && result.changed && !result.loading_visible);
    size_t polls = l.polls;
    clock.now_seconds = 10.45;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.frame == frames + 1 && result.changed && l.polls == polls);
    clock.active = false;
    clock.now_seconds = 20;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.frame == frames + 1 && !result.next_wake_seconds);
    clock.active = true;
    clock.reduced_motion = true;
    clock.now_seconds = 30;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.frame == frames + 1 && !result.next_wake_seconds);
    clock.reduced_motion = false;
    clock.now_seconds = 30.2;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.frame == frames);
    source.identity = 2;
    l.load = (cui_image_load){CUI_IMAGE_FAILED, NULL, 0};
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.status == CUI_IMAGE_FAILED && result.changed);
    polls = l.polls;
    l.load = (cui_image_load){CUI_IMAGE_READY, frames, 2};
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.status == CUI_IMAGE_FAILED && l.polls == polls);
    cui_image_state_reset(&state);
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.status == CUI_IMAGE_READY);
    source.kind = CUI_IMAGE_CUSTOM;
    polls = l.polls;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.status == CUI_IMAGE_READY && l.polls == polls + 1);
    source.kind = CUI_IMAGE_ASSET;
    source.identity = 3;
    clock.identified = false;
    l.load = (cui_image_load){CUI_IMAGE_PENDING, NULL, 0};
    result = cui_image_update(&state, source, poll, &l, clock);
    clock.now_seconds = 40;
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(!result.loading_visible && !result.next_wake_seconds);
    source.identity = 4;
    l.load = (cui_image_load){CUI_IMAGE_READY, &invalid, 1};
    result = cui_image_update(&state, source, poll, &l, clock);
    assert(result.status == CUI_IMAGE_FAILED);
}
static void attachments(void) {
    const float heights[] = {56, 40, 48, 64}, widths[] = {232, 176, 200, 272},
                media[] = {38, 28, 32, 44};
    cui_attachment_model m = cui_attachment_model_default();
    m.media = m.content = true;
    cui_attachment_plan p;
    for (int i = 0; i < 4; i++) {
        m.size = (cui_media_size)i;
        assert(cui_base_attachment(m, &p) && p.height == heights[i] && p.width == widths[i] &&
               p.media_width == media[i]);
    }
    m.size = CUI_MEDIA_MEDIUM;
    m.identified = m.remove = m.retry = true;
    m.progress_known = true;
    m.progress = 150;
    for (int i = 0; i < 5; i++) {
        m.status = (cui_attachment_status)i;
        assert(cui_base_attachment(m, &p));
        assert(p.overhang == 6 && !p.remove_visible);
        assert(p.dashed == (i == CUI_ATTACHMENT_PENDING));
        assert(p.progress_ring == (i == CUI_ATTACHMENT_UPLOADING));
        assert(p.progress_bar == (i == CUI_ATTACHMENT_UPLOADING));
        assert(p.append_percentage == (i == CUI_ATTACHMENT_UPLOADING));
        assert(p.spinner == (i == CUI_ATTACHMENT_PROCESSING));
        assert(p.retry_description == (i == CUI_ATTACHMENT_FAILED));
        assert(p.progress == 100);
    }
    m.image = m.touch = true;
    m.status = CUI_ATTACHMENT_FAILED;
    assert(cui_base_attachment(m, &p) && p.remove_visible && p.scrim == .55f && !p.rejection);
    m.identified = false;
    assert(cui_base_attachment(m, &p) && !p.retry_media && !p.retry_description && p.rejection &&
           !p.remove_visible);
    m.status = CUI_ATTACHMENT_PROCESSING;
    m.title_status_override = m.description_status_override = true;
    m.title_status = CUI_ATTACHMENT_COMPLETE;
    m.description_status = CUI_ATTACHMENT_FAILED;
    assert(cui_base_attachment(m, &p) && !p.title_loading && p.description_failed &&
           p.scrim == .35f);
    m.vertical = true;
    m.content = false;
    assert(cui_base_attachment(m, &p) && p.flush && p.width == 56 && p.height == 56 &&
           p.media_width == 54 && !p.progress_bar);
    m.width = 162;
    m.media_aspect = 2;
    assert(cui_base_attachment(m, &p) && p.flush && p.width == 162 && p.height == 82 &&
           p.media_width == 160 && p.media_height == 80);
    m.width = 0;
    m.content = true;
    assert(cui_base_attachment(m, &p) && !p.flush && p.width == 120 && p.media_height == 52);
    m.width = 8;
    assert(cui_base_attachment(m, &p) && p.media_width == 0 && p.width == 8);
    m.vertical = false;
    m.width = 50;
    assert(cui_base_attachment(m, &p) && p.media_width == 20 && p.media_height == 20);
    m.width = 0;
    m.progress = NAN;
    assert(!cui_base_attachment(m, &p));
    assert(!cui_attachment_metrics_resolve(CUI_MEDIA_CUSTOM, 16, NAN, &p.metrics));
    assert(cui_attachment_metrics_resolve(CUI_MEDIA_CUSTOM, 16, 8, &p.metrics) &&
           p.metrics.height == 28);
}
#ifndef CUI_MEDIA_BASE_ONLY
#include "cui/cui_components.h"
static void placeholder(cui_context *ui, cui_id id, void *user, float width, float height) {
    (*(unsigned *)user)++;
    cui_begin_box(ui, id, (cui_box){.width = width, .height = height});
    cui_text(ui, cui_string("Unavailable"), 12, (cui_color){255, 255, 255, 255});
    cui_end_box(ui);
}
static void image_drawing(void) {
    cui_context *ui = cui_create((cui_config){.width = 200, .height = 200});
    assert(ui);
    cui_image_state state = {0};
    cui_image_frame frame = {pixels, 4, 2, 16, 7, .1};
    loader l = {.load = {CUI_IMAGE_READY, &frame, 1}};
    cui_image_source source = {.kind = CUI_IMAGE_ASSET, .identity = 1};
    cui_image_options o = cui_image_options_default();
    o.geometry = (cui_image_geometry){100, 100, 0, CUI_IMAGE_COVER};
    o.corners = (cui_corner_radii){1, 2, 3, 4};
    o.opacity = .5f;
    o.grayscale = true;
    o.description = cui_string("Colored photograph");
    assert(cui_begin_frame(ui, 200, 200, .016f));
    cui_image_result result = cui_image(ui, 10, &state, source, poll, &l, o);
    assert(result.valid && result.frame);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    size_t count = 0;
    for (size_t i = 0; i < list.count; i++)
        if (list.commands[i].type == CUI_DRAW_IMAGE) {
            cui_draw_command c = list.commands[i];
            count++;
            assert(c.bitmap.bitmap.pixels == pixels && c.bitmap.bitmap.revision == 7);
            assert(c.bitmap.source.x == 1 && c.bitmap.source.w == 2 && c.bitmap.source.h == 2);
            assert(c.bitmap.opacity == .5f && c.bitmap.grayscale);
            assert(c.custom_corners && c.corner_radii.top_left == 1 &&
                   c.corner_radii.bottom_right == 4);
            assert(c.bounds.w == 100 && c.bounds.h == 100);
        }
    assert(count == 1);
    size_t semantic_count;
    const cui_semantic *sem = cui_semantics(ui, &semantic_count);
    assert(semantic_count == 1 && sem[0].role == CUI_ROLE_LABEL && !sem[0].details.focusable);
    source.identity = 2;
    l.load = (cui_image_load){CUI_IMAGE_PENDING, NULL, 0};
    unsigned calls = 0;
    o.loading = o.fallback = placeholder;
    o.user = &calls;
    o.clock.now_seconds = 1;
    assert(cui_begin_frame(ui, 200, 200, .016f));
    result = cui_image(ui, 10, &state, source, poll, &l, o);
    cui_end_frame(ui);
    assert(result.valid && calls == 0);
    o.clock.now_seconds = 1.3;
    assert(cui_begin_frame(ui, 200, 200, .016f));
    result = cui_image(ui, 10, &state, source, poll, &l, o);
    cui_end_frame(ui);
    assert(result.loading_visible && calls == 1 && cui_bounds(ui, 10).h == 100);
    l.load = (cui_image_load){CUI_IMAGE_FAILED, NULL, 0};
    assert(cui_begin_frame(ui, 200, 200, .016f));
    result = cui_image(ui, 10, &state, source, poll, &l, o);
    cui_end_frame(ui);
    assert(result.status == CUI_IMAGE_FAILED && calls == 2);
    o.geometry.width = NAN;
    assert(cui_begin_frame(ui, 200, 200, .016f));
    result = cui_image(ui, 10, &state, source, poll, &l, o);
    cui_end_frame(ui);
    assert(!result.valid && calls == 2);
    cui_destroy(ui);
}
typedef struct {
    unsigned clicked, removed, retried, action;
    cui_id action_id;
} commands;
static void clicked(void *user, cui_id id) {
    assert(id == 20);
    ((commands *)user)->clicked++;
}
static void removed(void *user, cui_id id) {
    assert(id == 20);
    ((commands *)user)->removed++;
}
static void retried(void *user, cui_id id) {
    assert(id == 20);
    ((commands *)user)->retried++;
}
static void actions(cui_context *ui, cui_id id, void *user, float width, float height) {
    (void)height;
    commands *c = user;
    c->action_id = id;
    cui_interaction interaction =
        cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string("Download"), false, false, 0);
    cui_begin_box(ui, id, (cui_box){.width = width - 8, .height = 24});
    cui_text(ui, cui_string("↓"), 12, (cui_color){255, 255, 255, 255});
    cui_end_box(ui);
    if (interaction.activated)
        c->action++;
}
static cui_attachment_result attachment_scene(cui_context *ui, const cui_theme *t,
                                              cui_attachment_state *state,
                                              cui_attachment_options o) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_attachment_result r = cui_attachment(ui, 20, t, state, o);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(r.valid);
    return r;
}
static void click_at(cui_context *ui, cui_rect b) {
    assert(b.w > 0 && b.h > 0);
    cui_event e = {.type = CUI_EVENT_POINTER_DOWN, .x = b.x + b.w / 2, .y = b.y + b.h / 2};
    assert(cui_queue_event(ui, e));
    e.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, e));
}
static void attachment_events(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t i = 0; i < 4; i++) {
        cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
        assert(ui);
        cui_attachment_state state = {0};
        commands c = {0};
        cui_attachment_options o = cui_attachment_options_default();
        cui_attachment_child children[] = {
            {.kind = CUI_ATTACHMENT_TITLE, .text = {"Report.pdf", 10}},
            {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = {"PDF document", 12}}};
        o.children = children;
        o.child_count = 2;
        o.name = cui_string("Report attachment");
        o.model.identified = true;
        o.model.touch = true;
        o.on_click = clicked;
        o.on_remove = removed;
        o.on_retry = retried;
        o.action_user = &c;
        o.actions = actions;
        o.actions_user = &c;
        o.actions_width = 24;
        attachment_scene(ui, &themes[i], &state, o);
        attachment_scene(ui, &themes[i], &state, o);
        assert(fabsf(cui_bounds(ui, 20).w - 232 * themes[i].font_size / 14) < 1);
        cui_focus(ui, c.action_id);
        click_at(ui, (cui_rect){state.card.x + 10, state.card.y + 10, 10, 10});
        cui_attachment_result r = attachment_scene(ui, &themes[i], &state, o);
        assert(r.clicked && c.clicked == 1 && cui_focused(ui) == c.action_id);
        click_at(ui, cui_bounds(ui, c.action_id));
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(!r.clicked && c.action == 1 && c.clicked == 1);
        cui_rect action_bounds = cui_bounds(ui, c.action_id);
        click_at(ui, (cui_rect){action_bounds.x + action_bounds.w + 1, action_bounds.y, 4,
                                action_bounds.h});
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(!r.clicked && c.action == 1 && c.clicked == 1);
        cui_focus(ui, cui_attachment_remove_id(20));
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(r.removed && c.removed == 1);
        cui_rect remove_bounds = cui_bounds(ui, cui_attachment_remove_id(20));
        o.model.touch = false;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                               .x = remove_bounds.x + 10,
                                               .y = remove_bounds.y + 10}));
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(r.plan.remove_visible);
        assert(
            cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 350, .y = 250}));
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(!r.plan.remove_visible);
        o.model.touch = true;
        o.model.status = CUI_ATTACHMENT_FAILED;
        o.model.media = true;
        attachment_scene(ui, &themes[i], &state, o);
        attachment_scene(ui, &themes[i], &state, o);
        cui_focus(ui, cui_attachment_retry_id(20));
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(r.retried && c.retried == 1 && !r.clicked);
        o.model.status = CUI_ATTACHMENT_COMPLETE;
        r = attachment_scene(ui, &themes[i], &state, o);
        assert(!r.plan.retry_media && !r.plan.retry_description);
        o.actions_width = NAN;
        assert(cui_begin_frame(ui, 400, 300, .016f));
        r = cui_attachment(ui, 20, &themes[i], &state, o);
        cui_end_frame(ui);
        assert(!r.valid);
        cui_destroy(ui);
    }
}
static void attachment_states(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; theme++)
        for (unsigned vertical = 0; vertical < 2; vertical++) {
            cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
            assert(ui);
            cui_attachment_state state = {0};
            cui_image_state image = {0};
            cui_image_frame frame = {pixels, 4, 4, 16, 9, .1};
            loader l = {.load = {CUI_IMAGE_READY, &frame, 1}};
            cui_attachment_child children[] = {
                {.kind = CUI_ATTACHMENT_TITLE, .text = {"Photo.png", 9}},
                {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = {"Uploading", 9}}};
            cui_attachment_options o = cui_attachment_options_default();
            o.children = children;
            o.child_count = 2;
            o.model.vertical = vertical != 0;
            o.model.identified = true;
            o.model.progress_known = true;
            o.model.progress = 62;
            o.image_state = &image;
            o.image_loader = poll;
            o.image_user = &l;
            o.image_source = (cui_image_source){.kind = CUI_IMAGE_ASSET, .identity = 1};
            o.reduced_motion = true;
            for (unsigned status = 0; status < 5; status++) {
                o.model.status = (cui_attachment_status)status;
                attachment_scene(ui, &themes[theme], &state, o);
                assert(cui_begin_frame(ui, 400, 300, .016f));
                cui_attachment_result r = cui_attachment(ui, 20, &themes[theme], &state, o);
                cui_draw_list list = cui_end_frame(ui);
                assert(r.valid && cui_last_error(ui) == CUI_OK);
                size_t images = 0;
                size_t icons = 0;
                bool percentage = false, scrim = false;
                for (size_t i = 0; i < list.count; i++) {
                    cui_draw_command c = list.commands[i];
                    if (c.type == CUI_DRAW_IMAGE) {
                        if (c.bitmap.bitmap.pixels == pixels)
                            images++;
                        else {
                            icons++;
                            unsigned coverage = 0;
                            for (uint32_t y = 0; y < c.bitmap.bitmap.height; ++y)
                                for (uint32_t x = 0; x < c.bitmap.bitmap.width; ++x)
                                    coverage +=
                                        c.bitmap.bitmap
                                            .pixels[y * c.bitmap.bitmap.stride + x * 4 + 3] != 0;
                            assert(coverage);
                            assert(c.bounds.w == 10 || c.bounds.w == 12 || r.plan.rejection);
                        }
                    }
                    if (c.type == CUI_DRAW_TEXT && c.text.length == 6 &&
                        !memcmp(c.text.data, "· 62%", 6))
                        percentage = true;
                    if (c.type == CUI_DRAW_RECT && c.color.r == 0 && c.color.g == 0 &&
                        c.color.b == 0 && c.color.a == (unsigned char)(r.plan.scrim * 255) &&
                        r.plan.scrim > 0)
                        scrim = true;
                }
                assert(images == 1);
                assert(icons == (size_t)r.plan.remove_visible + (size_t)r.plan.retry_media +
                                    (size_t)r.plan.rejection);
                assert(percentage == (status == CUI_ATTACHMENT_UPLOADING));
                assert(scrim ==
                       (status == CUI_ATTACHMENT_UPLOADING || status == CUI_ATTACHMENT_PROCESSING ||
                        status == CUI_ATTACHMENT_FAILED));
                assert(r.plan.progress_bar == (status == CUI_ATTACHMENT_UPLOADING && !vertical));
            }
            cui_destroy(ui);
        }
}
static void group_children(cui_context *ui, cui_id id, void *user, float width, float height) {
    (void)width;
    (void)height;
    size_t count = *(size_t *)user;
    for (size_t i = 0; i < count; i++) {
        cui_begin_box(ui, id + i,
                      (cui_box){.width = 100, .height = 50, .background = {40, 60, 80, 255}});
        cui_end_box(ui);
    }
}
static cui_attachment_group_result group_scene(cui_context *ui, cui_attachment_group_state *s,
                                               cui_attachment_group_options o) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_begin_box(ui, 9001, (cui_box){.width = 400});
    cui_attachment_group_result r = cui_attachment_group(ui, 30, s, o);
    cui_end_box(ui);
    cui_end_frame(ui);
    size_t semantic_count = 0;
    const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
    for (size_t i = 0; i < semantic_count; i++)
        assert(semantics[i].role != CUI_ROLE_SCROLLBAR);
    assert(!cui_semantic_parent(ui, 30));
    assert(cui_last_error(ui) == CUI_OK);
    assert(r.valid);
    return r;
}
static void group_events(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    assert(ui);
    cui_attachment_group_state state = {0};
    size_t count = 5;
    cui_attachment_group_options o = cui_attachment_group_options_default();
    o.width = 300;
    o.children = group_children;
    o.user = &count;
    o.edge_fade = true;
    o.fade_color = (cui_color){10, 20, 30, 255};
    o.reduced_motion = true;
    group_scene(ui, &state, o);
    cui_attachment_group_result r = group_scene(ui, &state, o);
    assert(r.maximum == 248 && r.leading_opacity == 0 && r.trailing_opacity == 1);
    assert(state.content.w == 548 && state.viewport.h == 58);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 100, .y = 20, .dx = -2, .dy = 1}));
    r = group_scene(ui, &state, o);
    assert(state.scroll.x == 96 && r.leading_opacity == 1 && r.trailing_opacity == 1);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 100, .y = 20, .dx = -2, .dy = -2}));
    group_scene(ui, &state, o);
    assert(state.scroll.x == 96);
    cui_scroll_state external = {.x = 248};
    o.external_scroll = &external;
    r = group_scene(ui, &state, o);
    assert(r.trailing_opacity == 0 && r.leading_opacity == 1);
    assert(state.scroll.x == 96);
    count = 1;
    group_scene(ui, &state, o);
    r = group_scene(ui, &state, o);
    assert(r.maximum == 0 && external.x == 0 && r.leading_opacity == 0 && r.trailing_opacity == 0);
    count = 5;
    o.reduced_motion = false;
    o.now_seconds = 1;
    group_scene(ui, &state, o);
    r = group_scene(ui, &state, o);
    assert(r.trailing_opacity == 0 && r.next_wake_seconds > 1);
    o.now_seconds = 1.1;
    r = group_scene(ui, &state, o);
    assert(fabsf(r.trailing_opacity - .875f) < .001f);
    o.now_seconds = 1.3;
    r = group_scene(ui, &state, o);
    assert(r.trailing_opacity == 1 && !r.next_wake_seconds);
    r = group_scene(ui, &state, o);
    assert(!r.changed && !cui_needs_redraw(ui));
    cui_destroy(ui);
}
#endif
#ifndef CUI_MEDIA_BASE_ONLY
static bool attachment_text_equal(cui_str actual, const char *expected) {
    size_t length = strlen(expected);
    return actual.length == length && !memcmp(actual.data, expected, length);
}
static cui_size attachment_metadata_measure(void *user, cui_str text, float font,
                                            cui_text_style style) {
    (void)user;
    return (cui_size){(style.family ? 8 : 4) * (float)text.length, font};
}
static void attachment_metadata_typography(void) {
    cui_context *ui = cui_create((cui_config){.measure_styled = attachment_metadata_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_attachment_state state = {0};
    const cui_attachment_child children[] = {
        {.kind = CUI_ATTACHMENT_TITLE, .text = CUI_STR("File")},
        {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = CUI_STR("Review"), .font_size = 15}};
    cui_attachment_options o = cui_attachment_options_default();
    commands calls = {0};
    o.children = children;
    o.child_count = sizeof children / sizeof *children;
    o.model.width = 155;
    o.model.identified = true;
    o.model.progress_known = true;
    o.model.progress = 45;
    o.reduced_motion = true;
    o.on_retry = retried;
    o.action_user = &calls;
    o.retry_label = cui_string("Try again");
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .font_size = 24,
                                       .line_height = 36,
                                       .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_LIGHT}};

    const cui_attachment_status statuses[] = {CUI_ATTACHMENT_COMPLETE, CUI_ATTACHMENT_UPLOADING,
                                              CUI_ATTACHMENT_FAILED};
    for (unsigned pass = 0; pass < sizeof statuses / sizeof *statuses; ++pass) {
        o.model.status = statuses[pass];
        const cui_attachment_metadata_style style = {
            .custom_title = pass != 0, .title = {.family = 9, .weight = CUI_TEXT_WEIGHT_BOLD}};
        assert(cui_begin_frame(ui, 320, 240, .016f));
        cui_begin_box(ui, 2, (cui_box){.width = 320});
        assert(cui_set_text_defaults_v2(ui, type));
        assert(cui_attachment_with_metadata(ui, 20, &theme, &state, o, style).valid);
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_draw_command *title = NULL, *description = NULL, *suffix = NULL;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *d = draw.commands + i;
            if (d->type != CUI_DRAW_TEXT)
                continue;
            if (attachment_text_equal(d->text, "File"))
                title = d;
            else if (attachment_text_equal(d->text, "Review"))
                description = d;
            else if (attachment_text_equal(d->text, "· 45%") ||
                     attachment_text_equal(d->text, "Try again"))
                suffix = d;
        }
        assert(title && title->font_size == 24 && title->text_style.family == (pass ? 9u : 7u));
        assert(title->text_style.weight == (pass ? CUI_TEXT_WEIGHT_BOLD : CUI_TEXT_WEIGHT_LIGHT));
        assert(description && description->font_size == 15 && description->text_style.family == 7);
        const cui_rect row =
            cui_bounds(ui, cui_attachment_child_part_id(20, 1, CUI_ATTACHMENT_CHILD_PART_ROW));
        assert(row.h == 36);
        if (pass) {
            assert(suffix && suffix->font_size == 15 && suffix->text_style.family == 7);
            assert(suffix->bounds.x > description->bounds.x + description->bounds.w);
            assert(suffix->bounds.x + suffix->bounds.w <= row.x + row.w + .01f);
        } else
            assert(!suffix);
        if (pass == 2) {
            const cui_id retry_id =
                cui_attachment_child_part_id(20, 1, CUI_ATTACHMENT_CHILD_PART_RETRY);
            const cui_rect retry = cui_bounds(ui, retry_id);
            assert(retry.w == 8 * strlen("Try again") && retry.h == 36);
            assert(calls.retried == 0);
        }
    }
    cui_destroy(ui);
}
static void attachment_metadata_overflow(void) {
    cui_context *ui = cui_create((cui_config){.measure_styled = attachment_metadata_measure});
    assert(ui);
    cui_theme theme = cui_theme_light();
    theme.font_size = 14;
    cui_attachment_state state = {0};
    const char *title = "Plan e\xcc\x81 - final attachment revision.pdf";
    const char *description = "Workspace description for review";
    cui_attachment_child children[] = {
        {.kind = CUI_ATTACHMENT_TITLE, .text = cui_string(title)},
        {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = cui_string(description)}};
    cui_attachment_options o = cui_attachment_options_default();
    o.children = children;
    o.child_count = 2;
    o.model.width = 60; /* 40px after padding, 28px after the ellipsis. */
    o.model.progress_known = true;
    o.model.progress = 45;
    o.reduced_motion = true;
    const cui_attachment_status statuses[] = {CUI_ATTACHMENT_COMPLETE, CUI_ATTACHMENT_UPLOADING,
                                              CUI_ATTACHMENT_PROCESSING, CUI_ATTACHMENT_FAILED};
    for (size_t frame = 0; frame < sizeof statuses / sizeof *statuses; ++frame) {
        o.model.status = statuses[frame];
        cui_attachment_metadata_style typography = {0};
        if (frame == 1) {
            typography.custom_title = true;
            typography.title = (cui_text_style){.weight = CUI_TEXT_WEIGHT_BOLD, .italic = true};
        }
        assert(cui_begin_frame(ui, 600, 300, .016f));
        assert(cui_attachment_with_metadata(ui, 20, &theme, &state, o, typography).valid);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_draw_command *prefix = NULL, *tail = NULL, *percent = NULL;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *d = draw.commands + i;
            if (d->type != CUI_DRAW_TEXT)
                continue;
            assert(d->bounds.y >= state.card.y - .01f);
            assert(d->bounds.y + d->bounds.h <= state.card.y + state.card.h + .01f);
            if (d->text_style.weight) {
                assert(d->text_style.weight ==
                       (frame == 1 ? CUI_TEXT_WEIGHT_BOLD : CUI_TEXT_WEIGHT_MEDIUM));
                assert(d->text_style.italic == (frame == 1));
                if (attachment_text_equal(d->text, "Plan ") ||
                    attachment_text_equal(d->text, "Plan …"))
                    prefix = d;
                else if (attachment_text_equal(d->text, "…"))
                    tail = d;
                else
                    assert(!"invalid grapheme truncation");
            }
            if (attachment_text_equal(d->text, "· 45%"))
                percent = d;
        }
        assert(prefix);
        if (cui_attachment_in_progress(o.model.status))
            assert(attachment_text_equal(prefix->text, "Plan …"));
        else
            assert(tail && fabsf(tail->bounds.x - (prefix->bounds.x + prefix->bounds.w)) < .01f);
        assert((percent != NULL) == (o.model.status == CUI_ATTACHMENT_UPLOADING));
        size_t count = 0;
        const cui_semantic *semantics = cui_semantics(ui, &count);
        bool full_title = false, full_description = false;
        for (size_t i = 0; i < count; i++) {
            if (semantics[i].role != CUI_ROLE_LABEL)
                continue;
            full_title |= attachment_text_equal(semantics[i].name, title);
            full_description |= attachment_text_equal(semantics[i].name, description);
        }
        assert(full_title && full_description);
    }
    o.model.status = CUI_ATTACHMENT_UPLOADING;
    o.reduced_motion = false;
    o.now_seconds = 1;
    for (unsigned pass = 0; pass < 2; ++pass) {
        assert(cui_begin_frame(ui, 600, 300, .016f));
        assert(cui_attachment_with_metadata(ui, 20, &theme, &state, o,
                                            (cui_attachment_metadata_style){0})
                   .valid);
        cui_draw_list animated = cui_end_frame(ui);
        unsigned title_draws = 0;
        for (size_t i = 0; i < animated.count; ++i) {
            const cui_draw_command *d = animated.commands + i;
            if (d->type == CUI_DRAW_TEXT && d->text_style.weight == CUI_TEXT_WEIGHT_MEDIUM) {
                assert(attachment_text_equal(d->text, "Plan …"));
                ++title_draws;
            }
        }
        assert(cui_last_error(ui) == CUI_OK && title_draws > 1);
    }
    o.model.status = CUI_ATTACHMENT_COMPLETE;
    o.model.width = 360;
    assert(cui_begin_frame(ui, 600, 300, .016f));
    assert(
        cui_attachment_with_metadata(ui, 20, &theme, &state, o, (cui_attachment_metadata_style){0})
            .valid);
    cui_draw_list draw = cui_end_frame(ui);
    bool full = false;
    for (size_t i = 0; i < draw.count; ++i)
        if (draw.commands[i].type == CUI_DRAW_TEXT)
            full |= attachment_text_equal(draw.commands[i].text, title);
    assert(full);
    assert(cui_begin_frame(ui, 600, 300, .016f));
    assert(!cui_attachment_with_metadata(ui, 20, &theme, &state, o,
                                         (cui_attachment_metadata_style){
                                             .title = {.letter_spacing = 2}, .custom_title = true})
                .valid);
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_OK);
    children[0].text = cui_string("Invalid\nmetadata");
    assert(cui_begin_frame(ui, 600, 300, .016f));
    assert(
        !cui_attachment_with_metadata(ui, 20, &theme, &state, o, (cui_attachment_metadata_style){0})
             .valid);
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void attachment_size_containment(void) {
    cui_context *ui = cui_create((cui_config){.width = 2000, .height = 2000});
    assert(ui);
    for (unsigned density = 0; density < 2; density++)
        for (int size = 0; size < 18; size++)
            for (unsigned vertical = 0; vertical < 2; vertical++)
                for (unsigned status = 0; status <= CUI_ATTACHMENT_COMPLETE; status++) {
                    cui_theme t = cui_theme_light();
                    t.font_size = density ? 14 : 16;
                    cui_attachment_state state = {0};
                    cui_image_state image = {0};
                    cui_image_frame image_frame = {pixels, 4, 4, 16, 9, .1};
                    loader l = {.load = {CUI_IMAGE_READY, &image_frame, 1}};
                    commands actions_state = {0};
                    cui_attachment_child children[] = {
                        {.kind = CUI_ATTACHMENT_TITLE, .text = {"Report release notes.pdf", 24}},
                        {.kind = CUI_ATTACHMENT_DESCRIPTION,
                         .text = {"Workspace file for review", 25}}};
                    cui_attachment_options o = cui_attachment_options_default();
                    o.model.width = 0;
                    o.model.media = true;
                    o.model.vertical = vertical != 0;
                    o.model.size = size < 4 ? (cui_media_size)size : CUI_MEDIA_MEDIUM;
                    o.model.design_size =
                        size < 4 ? CUI_DESIGN_INHERIT : (cui_design_size)(size - 3);
                    o.model.custom_density = density ? 14 : 16;
                    o.children = children;
                    o.child_count = 2;
                    o.image_state = &image;
                    o.image_loader = poll;
                    o.image_user = &l;
                    o.image_source = (cui_image_source){.kind = CUI_IMAGE_ASSET, .identity = 1};
                    o.actions = actions;
                    o.actions_user = &actions_state;
                    o.actions_width = 24;
                    o.model.progress_known = true;
                    o.model.progress = 45;
                    o.model.status = (cui_attachment_status)status;
                    o.reduced_motion = true;
                    for (unsigned pass = 0; pass < 4; pass++) {
                        assert(cui_begin_frame(ui, 2000, 2000, .016f));
                        cui_attachment_result result =
                            pass < 2
                                ? cui_attachment(ui, 20, &t, &state, o)
                                : cui_attachment_with_metadata(ui, 20, &t, &state, o,
                                                               (cui_attachment_metadata_style){0});
                        assert(result.valid);
                        cui_draw_list draw = cui_end_frame(ui);
                        assert(cui_last_error(ui) == CUI_OK);
                        unsigned texts = 0;
                        for (size_t i = 0; i < draw.count; i++) {
                            const cui_draw_command *d = &draw.commands[i];
                            if (d->type == CUI_DRAW_TEXT) {
                                assert(d->bounds.y >= state.card.y - .01f);
                                assert(d->bounds.y + d->bounds.h <=
                                       state.card.y + state.card.h + .01f);
                                texts++;
                            }
                        }
                        assert(texts >= 3);
                    }
                }
    cui_destroy(ui);
}

static void attachment_metadata_action_tracks_current_card(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 400});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_attachment_state state = {0};
    commands command = {0};
    cui_attachment_child title = {.kind = CUI_ATTACHMENT_TITLE, .text = CUI_STR("Report.pdf")};
    cui_attachment_options options = cui_attachment_options_default();
    options.model.vertical = true;
    options.model.media = true;
    options.children = &title;
    options.child_count = 1;
    options.actions = actions;
    options.actions_user = &command;
    options.actions_width = 64;
    cui_event touch = {
        .type = CUI_EVENT_POINTER_DOWN, .pointer_type = CUI_POINTER_TOUCH, .pointer_id = 1};

    /* A touch can begin on the first paint. Its target must stay put when the
     * next frame lays out the card, and track a new width as soon as it paints. */
    for (unsigned frame = 0; frame < 4; ++frame) {
        options.model.width = frame < 2 ? 200 : 260;
        assert(cui_begin_frame(ui, 400, 400, .016f));
        assert(cui_attachment_with_metadata(ui, 20, &theme, &state, options,
                                            (cui_attachment_metadata_style){0})
                   .valid);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect action = cui_bounds(ui, command.action_id);
        assert(action.w > 0 && action.h > 0);
        float right_anchor = state.card.x + state.card.w - options.actions_width - 12;
        assert(fabsf(action.x - right_anchor) < .01f);
        assert(fabsf(action.y - (state.card.y + 12)) < .01f);
        if (frame == 0) {
            touch.x = action.x + action.w / 2;
            touch.y = action.y + action.h / 2;
            assert(cui_queue_event(ui, touch));
        } else if (frame == 1) {
            touch.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, touch));
        }
    }
    assert(command.action == 1);
    cui_destroy(ui);
}

typedef struct {
    cui_theme theme;
    cui_attachment_options options;
    cui_attachment_state cards[2];
} size_group;
static void size_group_children(cui_context *ui, cui_id id, void *user, float width, float height) {
    (void)width;
    (void)height;
    size_group *g = user;
    for (unsigned i = 0; i < 2; i++)
        assert(cui_attachment(ui, id + i, &g->theme, &g->cards[i], g->options).valid);
}
static void attachment_group_size_fit(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 2000});
    assert(ui);
    cui_attachment_group_state state = {0};
    cui_attachment_child children[] = {
        {.kind = CUI_ATTACHMENT_TITLE, .text = {"Report release notes.pdf", 24}},
        {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = {"Workspace file for review", 25}}};
    size_group g = {.theme = cui_theme_light(), .options = cui_attachment_options_default()};
    g.options.model.width = 260;
    g.options.model.media = true;
    g.options.children = children;
    g.options.child_count = 2;
    cui_attachment_group_options o = cui_attachment_group_options_default();
    o.width = 300;
    o.children = size_group_children;
    o.user = &g;
    o.reduced_motion = true;
    for (int design = CUI_DESIGN_XS; design <= CUI_DESIGN_9XL; design++) {
        g.options.model.design_size = (cui_design_size)design;
        for (unsigned pass = 0; pass < 3; pass++) {
            assert(cui_begin_frame(ui, 500, 2000, .016f));
            assert(cui_attachment_group(ui, 30, &state, o).valid);
            cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            assert(state.viewport.h >= g.cards[0].card.h + 8 - .01f);
        }
    }
    g.options.model.design_size = CUI_DESIGN_BASE;
    for (unsigned pass = 0; pass < 3; pass++) {
        assert(cui_begin_frame(ui, 500, 2000, .016f));
        cui_attachment_group(ui, 30, &state, o);
        cui_end_frame(ui);
    }
    double before = state.scroll.x;
    cui_event e = {.type = CUI_EVENT_POINTER_DOWN,
                   .pointer_type = CUI_POINTER_TOUCH,
                   .pointer_id = 10,
                   .x = 120,
                   .y = 20};
    assert(cui_queue_event(ui, e));
    e.type = CUI_EVENT_POINTER_MOVE;
    e.x = 90;
    assert(cui_queue_event(ui, e));
    e.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, e));
    assert(cui_begin_frame(ui, 500, 2000, .016f));
    cui_attachment_group(ui, 30, &state, o);
    cui_end_frame(ui);
    assert(state.scroll.x == before + 30);
    cui_destroy(ui);
}

#endif
int main(void) {
    images();
    attachments();
#ifndef CUI_MEDIA_BASE_ONLY
    attachment_metadata_overflow();
    attachment_metadata_typography();
    attachment_size_containment();
    attachment_metadata_action_tracks_current_card();
    attachment_group_size_fit();
#endif
#ifndef CUI_MEDIA_BASE_ONLY
    image_drawing();
    attachment_events();
    attachment_states();
    group_events();
#endif
    return 0;
}
