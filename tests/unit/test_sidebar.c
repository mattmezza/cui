/* SPDX-License-Identifier: MIT */
#include "cui/cui_sidebar.h"
#ifndef CUI_SIDEBAR_BASE_ONLY
#include "cui/cui_choice.h"
#endif
#include <assert.h>
#include <math.h>
#include <string.h>
static void noop(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    (void)ui;
    (void)theme;
    (void)collapsed;
    (void)user;
}
static void closef(float a, float b) {
    assert(fabsf(a - b) < .02f);
}
static void test_model(void) {
    cui_sidebar_state s;
    cui_sidebar_cache cache[4];
    assert(cui_sidebar_state_init(&s, cache, 4));
    cui_sidebar_entry e[] = {{.id = 1, .render = noop, .estimated_height = 32},
                             {.id = 2, .render = noop, .estimated_height = 64}};
    cui_sidebar_options o = cui_sidebar_default();
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 255);
    assert(s.render_child);
    cache[0].bounds.h = 50;
    cache[1].bounds.h = 70;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(cache[0].height, 50);
    cui_sidebar_entry reorder[] = {e[1], {.id = 3, .render = noop, .estimated_height = 30}, e[0]};
    assert(cui_sidebar_prepare(&s, reorder, 3, o, 400));
    assert(cache[0].id == 2 && cache[1].id == 3 && cache[2].id == 1);
    closef(cache[0].height, 70);
    closef(cache[2].height, 50);
    o.collapsed = true;
    o.now_seconds = 1;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(s.icon_collapsed && s.animating);
    closef(s.width, 255);
    o.now_seconds = 1.1;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 151.5f);
    o.now_seconds = 1.2;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 48);
    assert(!s.animating);
    o.collapse = CUI_SIDEBAR_OFFCANVAS;
    o.now_seconds = 2;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(s.render_child && s.animating);
    o.now_seconds = 2.1;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 24);
    o.collapsed = false;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(s.render_child);
    closef(s.width, 24);
    o.now_seconds = 2.3;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 255);
    o.collapsed = true;
    o.reduced_motion = true;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(!s.render_child);
    closef(s.width, 0);
    o.collapse = CUI_SIDEBAR_NONE;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(s.render_child && !s.icon_collapsed);
    closef(s.width, 255);
    o.collapse = CUI_SIDEBAR_ICON;
    o.width_percent = true;
    o.width = .5f;
    o.collapsed = false;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 200);
    assert(!s.animating);
    o.collapsed = true;
    assert(cui_sidebar_prepare(&s, e, 2, o, 400));
    closef(s.width, 48);
    cui_sidebar_state before = s;
    o.width = NAN;
    assert(!cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(!memcmp(&s, &before, sizeof(s)));
    o = cui_sidebar_default();
    e[1].id = 1;
    assert(!cui_sidebar_prepare(&s, e, 2, o, 400));
    assert(!cui_sidebar_prepare(&s, NULL, 1, o, 400));
}
static unsigned clicks, expands;
static bool requested;
static void activate(void *user) {
    assert(user == &clicks);
    clicks++;
}
static void expand(bool value, void *user) {
    assert(user == &clicks);
    expands++;
    requested = value;
}
static void base_frame(cui_context *ui, cui_sidebar_menu_item *item, bool collapsed) {
    cui_begin_frame(ui, 200, 100, .016f);
    cui_base_sidebar_item(ui, item, collapsed, 1);
    cui_begin_box(ui, item->id, (cui_box){.width = 160, .height = 28});
    cui_end_box(ui);
    if (item->child_count && !collapsed) {
        cui_begin_box(ui, cui_sidebar_part_id(item->id, 0), (cui_box){.width = 20, .height = 20});
        cui_end_box(ui);
    }
    cui_end_frame(ui);
}
static void key(cui_context *ui, cui_key k) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = k}));
}
static void test_base(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_sidebar_item_state state = {0};
    cui_sidebar_menu_item child = {.id = 11, .label = cui_string("Child")};
    cui_sidebar_menu_item item = {.id = 10,
                                  .label = cui_string("Projects"),
                                  .state = &state,
                                  .children = &child,
                                  .child_count = 1,
                                  .default_open = true,
                                  .on_activate = activate,
                                  .on_expand = expand,
                                  .user = &clicks};
    clicks = expands = 0;
    base_frame(ui, &item, false);
    assert(state.open);
    cui_focus(ui, 10);
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(clicks == 1 && expands == 0 && state.open);
    item.click_to_toggle = true;
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(clicks == 2 && expands == 1 && !state.open);
    item.click_to_open = true;
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(state.open && requested);
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(state.open && expands == 2);
    item.disabled = true;
    cui_focus(ui, cui_sidebar_part_id(10, 0));
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(!state.open && clicks == 4 && expands == 3);
    item.disable_caret = true;
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(expands == 3);
    item.disable_caret = false;
    item.disabled = false;
    bool controlled = false;
    item.expanded = &controlled;
    cui_focus(ui, 10);
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(requested && !controlled);
    size_t n = 0;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == 10) {
            assert(!sem[i].details.expanded);
            found = true;
        }
    assert(found);
    item.expanded = NULL;
    item.click_to_open = false;
    unsigned before_clicks = clicks, before_expands = expands;
    bool before_open = state.open;
    cui_focus(ui, 10);
    key(ui, CUI_KEY_ENTER);
    key(ui, CUI_KEY_ENTER);
    base_frame(ui, &item, false);
    assert(clicks == before_clicks + 2 && expands == before_expands + 2 &&
           state.open == before_open);
    base_frame(ui, &item, true);
    sem = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; i++)
        assert(sem[i].id != cui_sidebar_part_id(10, 0));
    cui_destroy(ui);
}
#ifndef CUI_SIDEBAR_BASE_ONLY
typedef struct {
    unsigned calls;
    bool collapsed;
    float height;
    cui_id control;
} content_state;
static void content(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    content_state *s = user;
    s->calls++;
    s->collapsed = collapsed;
    if (s->control)
        cui_interact(ui, s->control, CUI_ROLE_BUTTON, cui_string("Entry"), false, false, 0);
    cui_begin_box(ui, s->control,
                  (cui_box){.width = -1, .height = s->height, .background = theme->primary});
    cui_end_box(ui);
}
static void render_frame(cui_context *ui, const cui_theme *theme, cui_sidebar_state *s,
                         cui_sidebar_entry *entries, size_t count, cui_sidebar_options o) {
    cui_begin_frame(ui, 600, 300, .016f);
    cui_begin_box(ui, 900, (cui_box){.width = 600, .height = 300, .row = true});
    assert(cui_sidebar(ui, 100, theme, s, entries, count, o));
    cui_begin_box(ui, 901, (cui_box){.width = -1, .height = -1});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
}
static void test_layout(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t t = 0; t < 4; t++) {
        cui_context *ui = cui_create((cui_config){.max_elements = 256});
        assert(ui);
        cui_sidebar_state s;
        cui_sidebar_cache cache[4];
        assert(cui_sidebar_state_init(&s, cache, 4));
        content_state h = {.height = 20}, f = {.height = 20}, c = {.height = 500, .control = 111};
        cui_sidebar_entry e = {.id = 110, .render = content, .user = &c, .estimated_height = 500};
        cui_sidebar_options o = cui_sidebar_default();
        o.height = 300;
        o.header = content;
        o.header_user = &h;
        o.footer = content;
        o.footer_user = &f;
        render_frame(ui, &themes[t], &s, &e, 1, o);
        render_frame(ui, &themes[t], &s, &e, 1, o);
        closef(s.bounds.w, 255);
        assert(s.viewport.h < 260 && s.viewport.h > 220);
        assert(h.calls == 2 && f.calls == 2 && c.calls == 2);
        float content_y = cui_bounds(ui, e.id).y;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = s.viewport.x + 30,
                                               .y = s.viewport.y + 30,
                                               .dy = -2}));
        render_frame(ui, &themes[t], &s, &e, 1, o);
        assert(s.scroll.y > 0);
        closef(cui_bounds(ui, e.id).y, content_y - s.scroll.y);
        float scroll_before = s.scroll.y;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                               .x = s.viewport.x + 30,
                                               .y = s.viewport.y + 30,
                                               .dy = -17.5f,
                                               .scroll_precise = true}));
        render_frame(ui, &themes[t], &s, &e, 1, o);
        closef(s.scroll.y, scroll_before + 17.5f);
        closef(cui_bounds(ui, e.id).y, content_y - s.scroll.y);
        o.collapsed = true;
        o.reduced_motion = true;
        render_frame(ui, &themes[t], &s, &e, 1, o);
        closef(s.bounds.w, 48);
        closef(s.viewport.h, 216);
        assert(c.collapsed);
        o.collapse = CUI_SIDEBAR_OFFCANVAS;
        render_frame(ui, &themes[t], &s, &e, 1, o);
        closef(s.bounds.w, 0);
        assert(!s.render_child);
        size_t n = 0;
        const cui_semantic *sem = cui_semantics(ui, &n);
        for (size_t i = 0; i < n; i++)
            assert(sem[i].id != 111);
        o.collapse = CUI_SIDEBAR_NONE;
        render_frame(ui, &themes[t], &s, &e, 1, o);
        closef(s.bounds.w, 255);
        assert(!c.collapsed);
        cui_destroy(ui);
    }
}
static void test_pinned_sections_fit_scrollbar(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    const cui_theme theme = cui_theme_light();
    cui_sidebar_cache cache[1];
    cui_sidebar_state state;
    assert(ui && cui_sidebar_state_init(&state, cache, 1));
    content_state header = {.height = 20, .control = 102};
    content_state footer = {.height = 20, .control = 103};
    content_state row = {.height = 160, .control = 111};
    cui_sidebar_entry entry = {.id = 110, .render = content, .user = &row, .estimated_height = 160};
    cui_sidebar_options options = cui_sidebar_default();
    cui_scrollbar_style skin = {.thickness = 24};
    options.height = 300;
    options.scrollbar_style = &skin;
    options.header = content;
    options.footer = content;
    options.header_user = &header;
    options.footer_user = &footer;
    cui_id body = cui_sidebar_part_id(100, 1);
    cui_id bar = cui_scrollbar_id(body, true);

    render_frame(ui, &theme, &state, &entry, 1, options);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_bounds(ui, bar).w == 0 && cui_bounds(ui, bar).h == 0);
    assert(header.calls == 1 && footer.calls == 1);

    header.height = 92;
    footer.height = 34;
    render_frame(ui, &theme, &state, &entry, 1, options);
    assert(cui_last_error(ui) == CUI_OK);
    assert(header.calls == 2 && footer.calls == 2);
    closef(cui_bounds(ui, bar).y, state.viewport.y);
    closef(cui_bounds(ui, bar).h, state.viewport.h);
    closef(cui_bounds(ui, bar).w, 12);
    const cui_rect row_bounds = cui_bounds(ui, row.control);
    closef(row_bounds.x + row_bounds.w, cui_bounds(ui, bar).x);
    closef(state.viewport.y + state.viewport.h, cui_bounds(ui, footer.control).y);
    closef(state.viewport.y, cui_bounds(ui, header.control).y + header.height);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = state.viewport.x + 20,
                                           .y = state.viewport.y + 20,
                                           .dy = -10}));
    render_frame(ui, &theme, &state, &entry, 1, options);
    assert(state.scroll.y > 0);
    closef(cui_bounds(ui, bar).w, 24);

    header.height = 20;
    footer.height = 20;
    render_frame(ui, &theme, &state, &entry, 1, options);
    assert(cui_last_error(ui) == CUI_OK);
    assert(header.calls == 4 && footer.calls == 4);
    assert(cui_bounds(ui, bar).w == 0 && cui_bounds(ui, bar).h == 0);
    assert(state.scroll.y == 0);
    closef(cui_bounds(ui, entry.id).y, state.viewport.y + 12);
    cui_destroy(ui);
}

static void test_virtual_and_animation(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_theme t = cui_theme_light();
    cui_sidebar_state s;
    cui_sidebar_cache cache[32];
    assert(cui_sidebar_state_init(&s, cache, 32));
    content_state c[32] = {0};
    cui_sidebar_entry e[32] = {0};
    for (size_t i = 0; i < 32; i++) {
        c[i].height = 40;
        c[i].control = 1000 + i;
        e[i] = (cui_sidebar_entry){
            .id = 2000 + i, .render = content, .user = &c[i], .estimated_height = 40};
    }
    cui_sidebar_options o = cui_sidebar_default();
    o.height = 100;
    o.viewport_height = 300;
    render_frame(ui, &t, &s, e, 32, o);
    render_frame(ui, &t, &s, e, 32, o);
    unsigned rendered = 0;
    for (size_t i = 0; i < 32; i++)
        if (c[i].calls)
            rendered++;
    assert(rendered < 10 && rendered > 3 && c[31].calls == 0);
    s.scroll.y = 800;
    render_frame(ui, &t, &s, e, 32, o);
    assert(c[20].calls && c[0].calls == 2);
    assert(cui_last_error(ui) == CUI_OK);
    cui_rect bar = cui_bounds(ui, cui_scrollbar_id(cui_sidebar_part_id(100, 1), true));
    closef(bar.x, s.viewport.x + s.viewport.w - 8);
    o.width_percent = true;
    o.width = .5f;
    render_frame(ui, &t, &s, e, 32, o);
    closef(s.bounds.w, 300);
    bar = cui_bounds(ui, cui_scrollbar_id(cui_sidebar_part_id(100, 1), true));
    closef(bar.x, 292);
    o.width_percent = false;
    o.width = 0;
    s.scroll.y = 0;
    render_frame(ui, &t, &s, e, 32, o);
    cui_focus(ui, 1000);
    assert(cui_focused(ui) == 1000);
    o.collapse = CUI_SIDEBAR_OFFCANVAS;
    o.collapsed = true;
    o.now_seconds = 1;
    render_frame(ui, &t, &s, e, 32, o);
    assert(s.render_child && cui_focused(ui) == 1000);
    o.now_seconds = 1.1;
    render_frame(ui, &t, &s, e, 32, o);
    closef(s.width, 127.5f);
    closef(cui_bounds(ui, cui_sidebar_part_id(100, 0)).x, -127.5f);
    assert(cui_focused(ui) == 1000);
    o.side = CUI_SIDEBAR_RIGHT;
    render_frame(ui, &t, &s, e, 32, o);
    closef(cui_bounds(ui, cui_sidebar_part_id(100, 0)).x, 0);
    o.now_seconds = 1.2;
    render_frame(ui, &t, &s, e, 32, o);
    assert(!s.render_child && cui_focused(ui) == 0);
    render_frame(ui, &t, &s, e, 32, o);
    assert(!cui_needs_redraw(ui));
    cui_destroy(ui);
}
static void test_focus_reveal_and_scrollbar_width(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    cui_theme t = cui_theme_light();
    cui_sidebar_state s;
    cui_sidebar_cache cache[6];
    assert(cui_sidebar_state_init(&s, cache, 6));
    content_state rows[6];
    cui_sidebar_entry entries[6];
    for (size_t i = 0; i < 6; i++) {
        rows[i] = (content_state){.height = 34, .control = 1100 + i};
        entries[i] = (cui_sidebar_entry){
            .id = 2100 + i, .render = content, .user = &rows[i], .estimated_height = 34};
    }
    content_state header = {.height = 22, .control = 102}, footer = {.height = 28, .control = 103};
    cui_scrollbar_style skin = {.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 24};
    cui_sidebar_options o = cui_sidebar_default();
    o.height = 180;
    o.viewport_height = 300;
    o.header = content;
    o.footer = content;
    o.header_user = &header;
    o.footer_user = &footer;
    o.scrollbar_style = &skin;
    for (unsigned pass = 0; pass < 2; pass++)
        render_frame(ui, &t, &s, entries, 6, o);
    cui_rect pinned_header = cui_bounds(ui, header.control);
    cui_rect pinned_footer = cui_bounds(ui, footer.control);
    cui_rect first = cui_bounds(ui, rows[0].control);
    cui_id bar_id = cui_scrollbar_id(cui_sidebar_part_id(100, 1), true);
    cui_rect bar = cui_bounds(ui, bar_id);
    closef(bar.w, 24);
    closef(first.x + first.w + 12, bar.x);
    skin.visibility = CUI_SCROLLBAR_HIDDEN;
    render_frame(ui, &t, &s, entries, 6, o);
    first = cui_bounds(ui, rows[0].control);
    closef(first.x + first.w + 12, s.viewport.x + s.viewport.w);
    for (size_t i = 0; i < 6; i++) {
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
        render_frame(ui, &t, &s, entries, 6, o);
        if (i == 0) {
            assert(cui_focused(ui) == header.control);
            assert(
                cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
            render_frame(ui, &t, &s, entries, 6, o);
        }
        assert(cui_focused(ui) == rows[i].control);
        cui_rect row = cui_bounds(ui, rows[i].control);
        assert(row.y >= s.viewport.y - .01f && row.y + row.h <= s.viewport.y + s.viewport.h + .01f);
        closef(cui_bounds(ui, header.control).y, pinned_header.y);
        closef(cui_bounds(ui, footer.control).y, pinned_footer.y);
    }
    assert(s.scroll.y > 0);
    /* Keeping the same focused control must allow explicit scrolling away. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = s.viewport.x + 20,
                                           .y = s.viewport.y + 30,
                                           .dy = 300,
                                           .scroll_precise = true}));
    render_frame(ui, &t, &s, entries, 6, o);
    closef(s.scroll.y, 0);
    render_frame(ui, &t, &s, entries, 6, o);
    closef(s.scroll.y, 0);
    assert(cui_focused(ui) == rows[5].control && cui_last_error(ui) == CUI_OK);
    cui_rect partial = cui_bounds(ui, rows[2].control);
    float bottom = s.viewport.y + s.viewport.h;
    assert(partial.y < bottom && partial.y + partial.h > bottom);
    cui_event press = {.type = CUI_EVENT_POINTER_DOWN, .x = partial.x + 10, .y = bottom - 2};
    assert(cui_queue_event(ui, press));
    render_frame(ui, &t, &s, entries, 6, o);
    assert(cui_focused(ui) == rows[2].control);
    closef(s.scroll.y, 0);
    press.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, press));
    render_frame(ui, &t, &s, entries, 6, o);
    closef(s.scroll.y, 0);
    assert(cui_queue_accessibility_action(ui, rows[5].control, CUI_ACCESSIBILITY_FOCUS));
    render_frame(ui, &t, &s, entries, 6, o);
    assert(cui_focused(ui) == rows[5].control && s.scroll.y > 0);
    assert(cui_bounds(ui, rows[5].control).y + rows[5].height <= bottom + .01f);

    /* Scrolling an overscan row into view must leave the pinned controls and focus alone. */
    const float before_reveal = s.scroll.y;
    assert(cui_bounds(ui, rows[0].control).y < s.viewport.y);
    assert(!cui_accessibility_action_supported(ui, header.control,
                                               CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(!cui_accessibility_action_supported(ui, footer.control,
                                               CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_queue_accessibility_scroll_into_view_v1(ui, rows[0].control,
                                                       CUI_ACCESSIBILITY_SCROLL_TOP_EDGE));
    render_frame(ui, &t, &s, entries, 6, o);
    closef(s.scroll.y, before_reveal);
    assert(cui_event_target(ui, 0) == rows[0].control && cui_event_consumed(ui, 0));
    assert(cui_get_redraw_schedule(ui).immediate);
    render_frame(ui, &t, &s, entries, 6, o);
    closef(cui_bounds(ui, rows[0].control).y, s.viewport.y);
    closef(cui_bounds(ui, header.control).y, pinned_header.y);
    closef(cui_bounds(ui, footer.control).y, pinned_footer.y);
    assert(s.scroll.y < before_reveal && cui_focused(ui) == rows[5].control);
    assert(!cui_event_activation(ui, 0));

    skin.visibility = CUI_SCROLLBAR_VISIBLE;
    for (unsigned pass = 0; pass < 2; pass++)
        render_frame(ui, &t, &s, entries, 1, o);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(semantics[i].id != bar_id);
    assert(cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}
static void test_toggle(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    cui_theme t = cui_theme_light();
    for (int side = 0; side < 2; side++)
        for (int collapsed = 0; collapsed < 2; collapsed++) {
            cui_sidebar_toggle_options o = {.side = (cui_sidebar_side)side,
                                            .collapsed = collapsed,
                                            .accessibility_label = cui_string("Toggle sidebar")};
            cui_begin_frame(ui, 100, 100, .016f);
            cui_sidebar_toggle_button(ui, 300, &t, o);
            cui_draw_list list = cui_end_frame(ui);
            unsigned images = 0;
            for (size_t i = 0; i < list.count; i++)
                if (list.commands[i].type == CUI_DRAW_IMAGE)
                    images++;
            assert(images == 1);
            closef(cui_bounds(ui, 300).w, 24);
        }
    cui_destroy(ui);
}
typedef struct {
    cui_menu_tree_state state;
    cui_id action;
} context_state;
static void context(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    (void)collapsed;
    context_state *s = user;
    cui_menu_entry entry = {.id = 420, .label = cui_string("Open")};
    cui_context_menu(ui, 410, theme, cui_string("Actions"), &entry, 1, &s->action, &s->state,
                     (cui_menu_tree_options){.popup = {.viewport = {0, 0, 300, 200}}});
}
static void suffix(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    (void)collapsed;
    (void)theme;
    unsigned *click = user;
    cui_interaction v =
        cui_interact(ui, 412, CUI_ROLE_BUTTON, cui_string("Suffix"), false, false, 0);
    if (v.activated)
        (*click)++;
    cui_begin_box(ui, 412, (cui_box){.width = 20, .height = 20});
    cui_end_box(ui);
}
static void composed_frame(cui_context *ui, const cui_theme *theme, cui_sidebar_menu_item *item,
                           bool collapsed) {
    cui_begin_frame(ui, 300, 200, .016f);
    cui_begin_box(ui, 400, (cui_box){.width = 255, .height = 200});
    assert(cui_sidebar_menu(ui, 401, theme, item, 1, collapsed));
    cui_end_box(ui);
    cui_end_frame(ui);
}
static void test_composition(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    cui_theme t = cui_theme_light();
    context_state context_value = {0};
    cui_menu_tree_init(&context_value.state, 430);
    unsigned suffix_clicks = 0;
    cui_sidebar_item_state item_state = {0};
    cui_sidebar_menu_item child = {.id = 411, .label = cui_string("Child")};
    cui_sidebar_menu_item item = {
        .id = 410,
        .label = cui_string("Parent"),
        .icon = cui_string("folder"),
        .state = &item_state,
        .children = &child,
        .child_count = 1,
        .disabled = true,
        .suffix = suffix,
        .suffix_user = &suffix_clicks,
        .context = context,
        .context_user = &context_value,
        .on_activate = activate,
        .user = &clicks,
        .tooltip_options = {.viewport = {0, 0, 300, 200}, .dt = .1f, .open_delay = .1f}};
    clicks = 0;
    composed_frame(ui, &t, &item, false);
    cui_rect caret = cui_bounds(ui, cui_sidebar_part_id(410, 0));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = caret.x + 10, .y = caret.y + 10}));
    composed_frame(ui, &t, &item, false);
    assert(!item_state.open && cui_pressed(ui, cui_sidebar_part_id(410, 0)));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 280, .y = 180}));
    composed_frame(ui, &t, &item, false);
    assert(cui_pressed(ui, cui_sidebar_part_id(410, 0)));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = caret.x + 10, .y = caret.y + 10}));
    composed_frame(ui, &t, &item, false);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = caret.x + 10, .y = caret.y + 10}));
    composed_frame(ui, &t, &item, false);
    assert(item_state.open && clicks == 0);
    cui_focus(ui, 412);
    key(ui, CUI_KEY_ENTER);
    composed_frame(ui, &t, &item, false);
    assert(suffix_clicks == 1 && clicks == 0);
    cui_rect row = cui_bounds(ui, 410);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_SECONDARY,
                                           .x = row.x + 4,
                                           .y = row.y + 4}));
    composed_frame(ui, &t, &item, false);
    assert(context_value.state.overlay.open);
    key(ui, CUI_KEY_ESCAPE);
    composed_frame(ui, &t, &item, false);
    assert(!context_value.state.overlay.open);
    item.disabled = false;
    composed_frame(ui, &t, &item, true);
    row = cui_bounds(ui, 410);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = row.x + 10, .y = row.y + 10}));
    composed_frame(ui, &t, &item, true);
    composed_frame(ui, &t, &item, true);
    assert(item_state.tooltip.open);
    cui_destroy(ui);
}
static void section_text(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    (void)collapsed;
    (void)user;
    cui_text(ui, cui_string("Section"), 14, theme->text);
}
static void section_frame(cui_context *ui, const cui_theme *theme, bool selected) {
    cui_begin_frame(ui, 300, 200, .016f);
    cui_begin_box(ui, 600, (cui_box){.width = 200, .height = 100});
    assert(cui_sidebar_header(ui, 610, theme,
                              (cui_sidebar_section_options){.content = section_text,
                                                            .selected = selected,
                                                            .on_activate = activate,
                                                            .activate_user = &clicks}));
    cui_end_box(ui);
    cui_end_frame(ui);
}
static void test_section_and_text(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t t = 0; t < 4; t++) {
        cui_context *ui = cui_create((cui_config){.max_elements = 128});
        assert(ui);
        clicks = 0;
        section_frame(ui, &themes[t], false);
        cui_rect section = cui_bounds(ui, 610);
        assert(cui_queue_event(
            ui,
            (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = section.x + 4, .y = section.y + 4}));
        section_frame(ui, &themes[t], false);
        assert(cui_pressed(ui, 610) && clicks == 0 && cui_focused(ui) == 0);
        assert(
            cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 280, .y = 180}));
        section_frame(ui, &themes[t], false);
        assert(cui_pressed(ui, 610));
        assert(cui_queue_event(
            ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = section.x + 4, .y = section.y + 4}));
        section_frame(ui, &themes[t], false);
        assert(clicks == 1 && cui_focused(ui) == 0);
        cui_sidebar_menu_item item = {.id = 620, .label = cui_string("Centered"), .active = true};
        cui_begin_frame(ui, 255, 100, .016f);
        cui_begin_box(ui, 600, (cui_box){.width = 255, .height = 100});
        assert(cui_sidebar_menu(ui, 621, &themes[t], &item, 1, false));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        cui_rect row = cui_bounds(ui, 620);
        bool found = false;
        for (size_t i = 0; i < draw.count; i++)
            if (draw.commands[i].type == CUI_DRAW_TEXT) {
                const cui_draw_command *d = &draw.commands[i];
                closef(d->bounds.y + d->bounds.h * .5f, row.y + row.h * .5f);
                assert(d->bounds.y >= row.y && d->bounds.y + d->bounds.h <= row.y + row.h + .02f);
                assert(!memcmp(&d->color, &themes[t].sidebar_accent_foreground, sizeof(cui_color)));
                found = true;
            }
        assert(found);
        cui_destroy(ui);
    }
}
/* Sample real SVG icon alpha under the same intersecting clip-stack contract
 * used by renderers. Rect-only checks miss separately painted floating roots. */
static void clipped_menu(cui_context *ui, const cui_theme *t, bool collapsed, void *user) {
    cui_sidebar_menu_item *items = user;
    assert(cui_sidebar_menu(ui, 710, t, items, 10, collapsed));
}
static cui_draw_list clipping_frame(cui_context *ui, const cui_theme *t, cui_sidebar_state *s,
                                    cui_sidebar_entry *entry, cui_sidebar_options o) {
    cui_begin_frame(ui, 300, 180, .016f);
    cui_begin_box(ui, 700, (cui_box){.width = 255, .height = 180});
    assert(cui_sidebar(ui, 701, t, s, entry, 1, o));
    cui_end_box(ui);
    return cui_end_frame(ui);
}
static cui_rect intersect_clip(cui_rect a, cui_rect b) {
    float x = fmaxf(a.x, b.x), y = fmaxf(a.y, b.y);
    return (cui_rect){x, y, fmaxf(0, fminf(a.x + a.w, b.x + b.w) - x),
                      fmaxf(0, fminf(a.y + a.h, b.y + b.h) - y)};
}
static void check_sidebar_pixels(cui_draw_list draw, cui_rect viewport) {
    cui_rect clips[256] = {{0, 0, 300, 180}};
    size_t depth = 0, pixels = 0, hidden = 0, text = 0;
    for (size_t i = 0; i < draw.count; i++) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type == CUI_DRAW_CLIP_PUSH) {
            assert(depth + 1 < 256);
            clips[depth + 1] = intersect_clip(clips[depth], d->bounds);
            depth++;
        } else if (d->type == CUI_DRAW_CLIP_POP) {
            assert(depth);
            depth--;
        } else if (d->type == CUI_DRAW_IMAGE) {
            const cui_bitmap *b = &d->bitmap.bitmap;
            assert(b->pixels && b->width && b->height);
            for (unsigned y = 0; y < b->height; y++)
                for (unsigned x = 0; x < b->width; x++) {
                    if (!b->pixels[y * b->stride + x * 4 + 3])
                        continue;
                    float px = d->bounds.x + (x + .5f) * d->bounds.w / b->width;
                    float py = d->bounds.y + (y + .5f) * d->bounds.h / b->height;
                    if (px < clips[depth].x || px >= clips[depth].x + clips[depth].w ||
                        py < clips[depth].y || py >= clips[depth].y + clips[depth].h) {
                        hidden++;
                        continue;
                    }
                    assert(px >= viewport.x && px < viewport.x + viewport.w);
                    assert(py >= viewport.y && py < viewport.y + viewport.h);
                    pixels++;
                }
        } else if (d->type == CUI_DRAW_TEXT) {
            cui_rect visible = intersect_clip(clips[depth], d->bounds);
            if (visible.w > 0 && visible.h > 0) {
                assert(visible.y >= viewport.y &&
                       visible.y + visible.h <= viewport.y + viewport.h + .02f);
                text++;
            }
        }
    }
    assert(depth == 0 && pixels > 0 && hidden > 0);
    (void)text;
}
static void test_icon_clipping(void) {
    for (unsigned collapsed = 0; collapsed < 2; collapsed++) {
        cui_context *ui = cui_create((cui_config){.max_elements = 1024, .max_commands = 4096});
        assert(ui);
        cui_theme t = cui_theme_light();
        cui_sidebar_state s;
        cui_sidebar_cache cache[1];
        assert(cui_sidebar_state_init(&s, cache, 1));
        cui_sidebar_menu_item items[10] = {0};
        cui_sidebar_item_state expanded = {.open = true, .initialized = true};
        cui_sidebar_menu_item nested = {
            .id = 740, .label = cui_string("Nested"), .icon = cui_string("folder")};
        for (unsigned i = 0; i < 10; i++)
            items[i] = (cui_sidebar_menu_item){.id = 720 + i,
                                               .label = cui_string("Folder"),
                                               .icon = cui_string("folder"),
                                               .on_activate = activate,
                                               .user = &clicks};
        items[2].children = &nested;
        items[2].child_count = 1;
        items[2].state = &expanded;
        cui_sidebar_entry entry = {
            .id = 711, .render = clipped_menu, .user = items, .estimated_height = 330};
        content_state header = {.height = 30}, footer = {.height = 30};
        cui_sidebar_options o = cui_sidebar_default();
        o.height = 180;
        o.header = content;
        o.header_user = &header;
        o.footer = content;
        o.footer_user = &footer;
        o.collapse = CUI_SIDEBAR_ICON;
        o.collapsed = collapsed;
        o.reduced_motion = true;
        clipping_frame(ui, &t, &s, &entry, o);
        clipping_frame(ui, &t, &s, &entry, o);
        for (unsigned scroll = 0; scroll < 2; scroll++) {
            s.scroll.y = scroll ? 95 : 28;
            cui_draw_list draw = clipping_frame(ui, &t, &s, &entry, o);
            check_sidebar_pixels(draw, s.viewport);
            clicks = 0;
            cui_rect hidden = cui_bounds(ui, 720);
            assert(hidden.y < s.viewport.y);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                   .x = hidden.x + 10,
                                                   .y = s.viewport.y - 2}));
            clipping_frame(ui, &t, &s, &entry, o);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                                   .x = hidden.x + 10,
                                                   .y = s.viewport.y - 2}));
            clipping_frame(ui, &t, &s, &entry, o);
            assert(clicks == 0);
            cui_rect bottom = cui_bounds(ui, 729);
            assert(bottom.y > s.viewport.y + s.viewport.h);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                   .x = bottom.x + 10,
                                                   .y = s.viewport.y + s.viewport.h + 2}));
            clipping_frame(ui, &t, &s, &entry, o);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                                   .x = bottom.x + 10,
                                                   .y = s.viewport.y + s.viewport.h + 2}));
            clipping_frame(ui, &t, &s, &entry, o);
            assert(clicks == 0);
        }
        cui_destroy(ui);
    }
}
static cui_size sidebar_measure(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    return (cui_size){size * text.length * (style.family == 7 ? .75f : .5f), size};
}

static void styled_menu(cui_context *ui, const cui_theme *theme, bool collapsed, void *user) {
    assert(cui_sidebar_menu(ui, 201, theme, user, 1, collapsed));
}

static void test_scoped_label_layout(void) {
    cui_context *ui =
        cui_create((cui_config){.max_elements = 256, .measure_styled = sidebar_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_sidebar_item_state state = {0};
    const cui_sidebar_menu_item child = {.id = 211, .label = CUI_STR("Activity")};
    unsigned suffix_clicks = 0;
    cui_sidebar_menu_item item = {.id = 210,
                                  .label = CUI_STR("Long project name"),
                                  .icon = CUI_STR("folder"),
                                  .state = &state,
                                  .default_open = true,
                                  .children = &child,
                                  .child_count = 1,
                                  .suffix = suffix,
                                  .suffix_user = &suffix_clicks,
                                  .on_activate = activate,
                                  .user = &clicks};
    const cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
        .font_size = 24,
        .line_height = 34,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_LIGHT, .italic = true},
        .color = {17, 38, 91, 255}};
    const float widths[] = {420, 180, 180};
    clicks = 0;
    for (size_t frame = 0; frame < sizeof widths / sizeof *widths; ++frame) {
        const bool styled = frame != 0;
        assert(cui_begin_frame(ui, widths[frame], 276, .016f));
        cui_begin_box(ui, 200, (cui_box){.width = widths[frame], .height = 276});
        if (styled)
            assert(cui_set_text_defaults_v2(ui, type));
        assert(
            cui_sidebar_group(ui, 202, &theme, cui_string("Workspace"), styled_menu, &item, false));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect parent = cui_bounds(ui, item.id), nested = cui_bounds(ui, child.id);
        const cui_rect caret = cui_bounds(ui, cui_sidebar_part_id(item.id, 0));
        const cui_rect trailing = cui_bounds(ui, 412);
        closef(parent.h, styled ? 50 : 28);
        closef(nested.h, parent.h);
        if (styled) {
            closef(parent.y, 34);
            closef(caret.y + caret.h / 2, parent.y + parent.h / 2);
            closef(trailing.y + trailing.h / 2, parent.y + parent.h / 2);
            assert(trailing.w == 20 && trailing.x + trailing.w <= caret.x &&
                   caret.x + caret.w <= parent.x + parent.w);
        }
        bool group_painted = false, item_painted = false, child_painted = false;
        cui_rect clips[32] = {{0, 0, widths[frame], 276}};
        size_t depth = 1;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type == CUI_DRAW_CLIP_PUSH) {
                assert(depth < sizeof clips / sizeof *clips);
                clips[depth] = intersect_clip(clips[depth - 1], cmd->bounds);
                ++depth;
            } else if (cmd->type == CUI_DRAW_CLIP_POP) {
                assert(depth > 1);
                --depth;
            }
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            if (styled) {
                assert(cmd->font_size == type.font_size && cmd->text_style.family == 7 &&
                       cmd->text_style.weight == CUI_TEXT_WEIGHT_LIGHT && cmd->text_style.italic);
                assert(cmd->color.r == type.color.r);
            }
            group_painted |= cmd->text.length == 9 && !memcmp(cmd->text.data, "Workspace", 9);
            if (cmd->text.length == item.label.length &&
                !memcmp(cmd->text.data, item.label.data, item.label.length)) {
                if (styled) {
                    const cui_rect clip = clips[depth - 1];
                    assert(clip.w > 0 && clip.x + clip.w <= trailing.x);
                    assert(cmd->bounds.x + cmd->bounds.w > clip.x + clip.w);
                }
                item_painted = true;
            }
            child_painted |= cmd->text.length == 8 && !memcmp(cmd->text.data, "Activity", 8);
        }
        assert(depth == 1 && group_painted && item_painted && child_painted);
        size_t count = 0;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        bool named = false;
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].id == item.id)
                named = nodes[i].name.length == item.label.length &&
                        !memcmp(nodes[i].name.data, item.label.data, item.label.length);
        assert(named);
        if (frame == 1) {
            cui_focus(ui, item.id);
            key(ui, CUI_KEY_ENTER);
        }
    }
    assert(state.open && clicks == 1 && suffix_clicks == 0);
    cui_destroy(ui);
}

static void test_menu(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_sidebar_item_state state = {0};
    cui_sidebar_menu_item child = {.id = 211, .label = cui_string("Child")};
    cui_sidebar_menu_item item = {.id = 210,
                                  .label = cui_string("Parent"),
                                  .icon = cui_string("folder"),
                                  .state = &state,
                                  .default_open = true,
                                  .children = &child,
                                  .child_count = 1};
    cui_begin_frame(ui, 255, 300, .016f);
    cui_begin_box(ui, 200, (cui_box){.width = 255, .height = 300});
    assert(cui_sidebar_menu(ui, 201, &theme, &item, 1, false));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    closef(cui_bounds(ui, 210).h, 28);
    assert(cui_bounds(ui, 211).x >= 24);
    bool image = false;
    for (size_t i = 0; i < list.count; i++)
        if (list.commands[i].type == CUI_DRAW_IMAGE)
            image = true;
    assert(image);
    cui_focus(ui, cui_sidebar_part_id(210, 0));
    key(ui, CUI_KEY_ENTER);
    cui_begin_frame(ui, 255, 300, .016f);
    cui_begin_box(ui, 200, (cui_box){.width = 255, .height = 300});
    assert(cui_sidebar_menu(ui, 201, &theme, &item, 1, false));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(!state.open);
    cui_begin_frame(ui, 48, 300, .016f);
    cui_begin_box(ui, 200, (cui_box){.width = 48, .height = 300});
    assert(cui_sidebar_menu(ui, 201, &theme, &item, 1, true));
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_bounds(ui, 210).h >= 32);
    size_t n = 0;
    const cui_semantic *sem = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; i++)
        assert(sem[i].id != 211 && sem[i].id != cui_sidebar_part_id(210, 0));
    cui_destroy(ui);
}
#endif
int main(void) {
    test_model();
    test_base();
#ifndef CUI_SIDEBAR_BASE_ONLY
    test_layout();
    test_pinned_sections_fit_scrollbar();
    test_menu();
    test_scoped_label_layout();
    test_icon_clipping();
    test_focus_reveal_and_scrollbar_width();
    test_virtual_and_animation();
    test_toggle();
    test_composition();
    test_section_and_text();
#endif
    return 0;
}
