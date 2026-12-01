/* SPDX-License-Identifier: MIT */
#include "cui/cui_dialog_composition_styled.h"
#include "cui/cui_root.h"
#include "cui/cui_sidebar.h"
#include <assert.h>
#include <math.h>

enum {
    APP_TRIGGER = 100,
    PARENT_DIALOG = 200,
    PARENT_HEADER,
    PARENT_BODY,
    PANE_ROW,
    DETAILS_PANE,
    SIDEBAR,
    RAIL_HEADER,
    RAIL_FOOTER,
    RAIL_ENTRY,
    RAIL_ROW,
    REVIEW,
    BODY_FOCUS_FIRST,
    BODY_FOCUS_SPACER,
    BODY_FOCUS_LAST,
    ALERT_DIALOG = 300,
    CONFIRM,
    LEGACY_DIALOG = 400,
    LEGACY_BUTTON,
    ROOT_ID = 900
};

typedef struct {
    cui_root root;
    cui_root_surface stack[2];
    cui_theme theme;
    cui_surface_state parent, alert;
    cui_dialog_layout_v1 parent_layout, alert_layout;
    cui_root_composed_dialog_v1 parent_entry, alert_entry;
    cui_dialog_composition_v1 parent_content, alert_content;
    cui_sidebar_state sidebar;
    cui_sidebar_cache sidebar_cache;
    float sidebar_width, pane_width, row_height, focus_spacer_height;
    bool relative_rail, percentage_rail;
    unsigned application_frames, headers, bodies, footers, alerts, sizing_calls;
    unsigned decisions, closes;
    bool veto;
    cui_surface_result last_reason;
} root_fixture;

static void root_app(cui_context *ui, void *user) {
    root_fixture *f = user;
    ++f->application_frames;
    if (cui_button(ui, APP_TRIGGER, &f->theme, cui_string("Edit settings"), false))
        assert(cui_root_dialog_open_composed_v1(&f->root, ui, &f->parent_entry, APP_TRIGGER));
}

static void parent_header(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    root_fixture *f = user;
    ++f->headers;
    cui_begin_box(ui, PARENT_HEADER, (cui_box){.width = -1, .height = 18});
    cui_end_box(ui);
}

static void rail_header(cui_context *ui, const cui_theme *theme, bool compact, void *user) {
    (void)theme;
    (void)compact;
    (void)user;
    cui_begin_box(ui, RAIL_HEADER, (cui_box){.width = -1, .height = 18});
    cui_end_box(ui);
}

static void rail_footer(cui_context *ui, const cui_theme *theme, bool compact, void *user) {
    (void)theme;
    (void)compact;
    (void)user;
    cui_begin_box(ui, RAIL_FOOTER, (cui_box){.width = -1, .height = 18});
    cui_end_box(ui);
}

static void rail_entry(cui_context *ui, const cui_theme *theme, bool compact, void *user) {
    (void)theme;
    (void)compact;
    (void)user;
    cui_begin_box(ui, RAIL_ROW, (cui_box){.width = -1, .height = 180});
    cui_end_box(ui);
}

static void parent_body(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    root_fixture *f = user;
    ++f->bodies;
    if (f->focus_spacer_height > 0) {
        (void)cui_button(ui, BODY_FOCUS_FIRST, &f->theme, cui_string("First preference"), false);
        cui_begin_box(ui, BODY_FOCUS_SPACER,
                      (cui_box){.height = f->focus_spacer_height, .fixed_height = true});
        cui_end_box(ui);
        (void)cui_button(ui, BODY_FOCUS_LAST, &f->theme, cui_string("Last preference"), false);
        return;
    }
    if (f->relative_rail) {
        if (f->pane_width > 0)
            cui_begin_box(ui, PANE_ROW,
                          (cui_box){.width = -1,
                                    .height = f->row_height,
                                    .row = true,
                                    .gap = 12,
                                    .custom_padding = f->row_height > 0,
                                    .padding_edges = {.top = 5, .bottom = 7}});
        cui_sidebar_entry entry = {.id = RAIL_ENTRY, .estimated_height = 180, .render = rail_entry};
        assert(cui_sidebar(ui, SIDEBAR, &f->theme, &f->sidebar, &entry, 1,
                           (cui_sidebar_options){.width = f->sidebar_width,
                                                 .width_percent = f->percentage_rail,
                                                 .height = f->row_height > 0 ? 0 : 160,
                                                 .header = rail_header,
                                                 .footer = rail_footer}));
        if (f->pane_width > 0) {
            cui_begin_box(ui, DETAILS_PANE,
                          (cui_box){.width = f->pane_width,
                                    .height = f->row_height > 0 ? -1 : 160,
                                    .fixed_width = true});
            cui_end_box(ui);
            cui_end_box(ui);
        }
    }
    cui_begin_box(ui, PARENT_BODY, (cui_box){.width = -1, .height = 640, .fixed_height = true});
    /* An empty rail's zero-height content must fit the enclosing scroll layout. */
    if (!f->relative_rail)
        assert(cui_sidebar(ui, SIDEBAR, &f->theme, &f->sidebar, NULL, 0,
                           (cui_sidebar_options){.width = f->sidebar_width, .height = 108}));
    cui_end_box(ui);
}

static void parent_footer(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    root_fixture *f = user;
    (void)frame;
    ++f->footers;
    if (cui_button(ui, REVIEW, &f->theme, cui_string("Review changes"), false))
        assert(cui_root_dialog_open_composed_v1(&f->root, ui, &f->alert_entry, REVIEW));
}

static void alert_footer(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    root_fixture *f = user;
    ++f->alerts;
    (void)cui_dialog_action_v1(ui, frame, &f->theme, CONFIRM, cui_string("Apply changes"),
                               CUI_DIALOG_CONFIRM,
                               (cui_button_options){.variant = CUI_BUTTON_PRIMARY});
}

static void legacy_content(cui_context *ui, void *user) {
    root_fixture *f = user;
    (void)cui_button(ui, LEGACY_BUTTON, &f->theme, cui_string("Legacy control"), false);
}

static void refine_size(cui_rect viewport, cui_dialog_sizing_v1 *sizing, void *user) {
    root_fixture *f = user;
    assert(viewport.w > 0 && sizing->width == 420 && sizing->placement == CUI_DIALOG_SOURCE_TOP);
    ++f->sizing_calls;
    sizing->width = 360;
    sizing->placement = CUI_DIALOG_CENTERED;
}

static bool decide(void *user, cui_surface_result reason) {
    root_fixture *f = user;
    assert(reason != CUI_SURFACE_NONE);
    ++f->decisions;
    return !f->veto;
}

static void closed(void *user, cui_surface_result reason) {
    root_fixture *f = user;
    ++f->closes;
    f->last_reason = reason;
}

static void init(root_fixture *f) {
    f->theme = cui_theme_light();
    f->sidebar_width = 190;
    assert(cui_sidebar_state_init(&f->sidebar, &f->sidebar_cache, 1));
    assert(cui_root_init(&f->root, NULL, 0, NULL, NULL));
    assert(cui_root_bind_facilities(&f->root, f->stack, 2, NULL));
    cui_surface_init(&f->parent, PARENT_DIALOG, CUI_SURFACE_DIALOG);
    cui_surface_init(&f->alert, ALERT_DIALOG, CUI_SURFACE_ALERT);
    assert(cui_dialog_layout_init_v1(&f->parent_layout, &f->parent));
    assert(cui_dialog_layout_init_v1(&f->alert_layout, &f->alert));
    f->parent_content = (cui_dialog_composition_v1){
        .struct_size = sizeof f->parent_content,
        .version = CUI_DIALOG_COMPOSITION_VERSION_1,
        .present = (1u << CUI_DIALOG_HEADER) | (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER),
        .name = cui_string("Settings"),
        .description = cui_string("Edit workspace preferences"),
        .slots = {[CUI_DIALOG_HEADER] = {parent_header, f},
                  [CUI_DIALOG_BODY] = {parent_body, f},
                  [CUI_DIALOG_FOOTER] = {parent_footer, f}}};
    f->alert_content =
        (cui_dialog_composition_v1){.struct_size = sizeof f->alert_content,
                                    .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                                    .present = 1u << CUI_DIALOG_FOOTER,
                                    .name = cui_string("Confirm changes"),
                                    .slots = {[CUI_DIALOG_FOOTER] = {alert_footer, f}}};
    f->parent_entry = (cui_root_composed_dialog_v1){.layout = &f->parent_layout,
                                                    .options = {.margin = 12},
                                                    .composition = &f->parent_content,
                                                    .refine_sizing = refine_size,
                                                    .sizing_user = f};
    f->alert_entry = (cui_root_composed_dialog_v1){.layout = &f->alert_layout,
                                                   .options = {.margin = 12,
                                                               .decide = decide,
                                                               .decision_user = f,
                                                               .on_close = closed,
                                                               .close_user = f},
                                                   .composition = &f->alert_content};
}

static void render(cui_context *ui, root_fixture *f, float width, bool expected) {
    assert(cui_begin_frame(ui, width, 360, .016f));
    assert(cui_root_render(ui, ROOT_ID, &f->root, &f->theme, (cui_rect){0, 0, width, 360}, NULL,
                           root_app, f, 0) == expected);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == (expected ? CUI_OK : CUI_ERROR_INVALID_ACTION));
}

static void click(cui_context *ui, cui_id id) {
    cui_rect hit = cui_bounds(ui, id);
    assert(hit.w > 0 && hit.h > 0);
    float x = hit.x + hit.w * .5f, y = hit.y + hit.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
}

static bool has_role(cui_context *ui, cui_id id, cui_role role) {
    size_t count;
    const cui_semantic *items = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (items[i].id == id && items[i].role == role)
            return true;
    return false;
}

static void check_relative_rail(cui_context *ui, const root_fixture *f, float ratio) {
    cui_rect column = cui_bounds(ui, PARENT_BODY);
    cui_rect header = cui_bounds(ui, RAIL_HEADER);
    cui_rect footer = cui_bounds(ui, RAIL_FOOTER);
    cui_rect body = f->sidebar.viewport;
    cui_rect row = cui_bounds(ui, RAIL_ROW);
    cui_rect bar = cui_bounds(ui, cui_scrollbar_id(cui_sidebar_part_id(SIDEBAR, 1), true));
    assert(column.w > 0 && f->sidebar.bounds.w == body.w);
    float available = column.w;
    if (f->pane_width > 0) {
        cui_rect pane = cui_bounds(ui, DETAILS_PANE);
        assert(cui_bounds(ui, PANE_ROW).w == column.w);
        assert(pane.w == f->pane_width && pane.x == body.x + body.w + 12);
        available -= 12;
        if (!f->percentage_rail)
            available -= f->pane_width;
    }
    assert(body.w == available * ratio);
    float height = f->row_height > 0 ? f->row_height - 12 : 160;
    assert(body.h == height - 60 && f->sidebar.bounds.h == height);
    if (f->row_height > 0) {
        cui_rect pane_row = cui_bounds(ui, PANE_ROW);
        cui_rect pane = cui_bounds(ui, DETAILS_PANE);
        assert(pane_row.h == f->row_height && pane.y == pane_row.y + 5 && pane.h == height);
        assert(f->sidebar.bounds.y == pane.y);
    }
    assert(header.x == body.x + 12 && header.w == body.w - 24 && header.y + header.h == body.y);
    assert(footer.x == header.x && footer.w == header.w && footer.y == body.y + body.h);
    if (body.h < 204)
        assert(bar.w == 8 && bar.x + bar.w == body.x + body.w);
    else
        assert(bar.w == 0);
    assert(row.w == body.w - 24 - bar.w && row.h == 180);
}

static void test_relative_rail(float pane_width) {
    root_fixture f = {0};
    init(&f);
    f.relative_rail = true;
    f.percentage_rail = true;
    f.sidebar_width = .5f;
    f.pane_width = pane_width;
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 360});
    assert(ui);
    render(ui, &f, 600, true);
    click(ui, APP_TRIGGER);
    render(ui, &f, 600, true);
    check_relative_rail(ui, &f, .5f);
    float previous = f.sidebar.bounds.w;
    render(ui, &f, 290, true);
    check_relative_rail(ui, &f, .5f);
    assert(f.sidebar.bounds.w < previous);

    f.percentage_rail = false;
    f.sidebar_width = -1;
    render(ui, &f, 290, true);
    check_relative_rail(ui, &f, 1);
    previous = f.sidebar.bounds.w;
    render(ui, &f, 480, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.bounds.w > previous);

    if (f.pane_width > 0) {
        previous = f.sidebar.bounds.w;
        f.pane_width += 28;
        render(ui, &f, 480, true);
        check_relative_rail(ui, &f, 1);
        assert(f.sidebar.bounds.w == previous - 28);
    }

    cui_rect body = f.sidebar.viewport;
    cui_rect row = cui_bounds(ui, RAIL_ROW);
    float parent_scroll = f.parent.body_scroll;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = body.x + 20,
                                           .y = body.y + 30,
                                           .dy = -64,
                                           .scroll_precise = true}));
    render(ui, &f, 480, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.scroll.y == 64 && f.parent.body_scroll == parent_scroll);
    assert(cui_bounds(ui, RAIL_ROW).y == row.y - 64);

    render(ui, &f, 290, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.scroll.y == 64);
    cui_root_dispose(&f.root);
    cui_destroy(ui);
}

static void test_parent_fill_height(void) {
    root_fixture f = {0};
    init(&f);
    f.relative_rail = true;
    f.sidebar_width = -1;
    f.pane_width = 64;
    f.row_height = 172;
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 360});
    assert(ui);
    render(ui, &f, 600, true);
    click(ui, APP_TRIGGER);
    render(ui, &f, 600, true);
    check_relative_rail(ui, &f, 1);

    cui_rect body = f.sidebar.viewport;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = body.x + 20,
                                           .y = body.y + 30,
                                           .dy = -64,
                                           .scroll_precise = true}));
    render(ui, &f, 600, true);
    assert(f.sidebar.scroll.y == 64 && f.parent.body_scroll == 0);

    f.row_height = 232;
    render(ui, &f, 480, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.scroll.y == 44 && f.parent.body_scroll == 0);
    cui_rect bar = cui_bounds(ui, cui_scrollbar_id(cui_sidebar_part_id(SIDEBAR, 1), true));
    assert(bar.h == f.sidebar.viewport.h);

    f.row_height = 152;
    render(ui, &f, 290, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.scroll.y == 44 && f.parent.body_scroll == 0);
    bar = cui_bounds(ui, cui_scrollbar_id(cui_sidebar_part_id(SIDEBAR, 1), true));
    assert(bar.h == f.sidebar.viewport.h);

    f.row_height = 280;
    render(ui, &f, 600, true);
    check_relative_rail(ui, &f, 1);
    assert(f.sidebar.scroll.y == 0 && f.parent.body_scroll == 0);
    assert(
        !has_role(ui, cui_scrollbar_id(cui_sidebar_part_id(SIDEBAR, 1), true), CUI_ROLE_SCROLLBAR));
    cui_root_dispose(&f.root);
    cui_destroy(ui);
}

static void tab(cui_context *ui, bool reverse) {
    unsigned modifiers = reverse ? CUI_MOD_SHIFT : 0;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                           .key = CUI_KEY_TAB,
                                           .modifiers = modifiers}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP,
                                           .key = CUI_KEY_TAB,
                                           .modifiers = modifiers}));
}

static bool body_contains(cui_context *ui, const root_fixture *f, cui_id id) {
    cui_rect target = cui_bounds(ui, id), viewport = f->parent_layout.completed[5];
    return target.h > 0 && target.y >= viewport.y - .01f &&
           target.y + target.h <= viewport.y + viewport.h + .01f;
}

static void test_body_focus_reveal(cui_surface_kind kind) {
    root_fixture f = {0};
    init(&f);
    cui_surface_init(&f.parent, PARENT_DIALOG, kind);
    f.focus_spacer_height = 390;
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 360});
    assert(ui);
    render(ui, &f, 600, true);
    click(ui, APP_TRIGGER);
    render(ui, &f, 600, true);
    assert(cui_focused(ui) == BODY_FOCUS_FIRST && body_contains(ui, &f, BODY_FOCUS_FIRST));
    assert(!body_contains(ui, &f, BODY_FOCUS_LAST));
    float footer = cui_bounds(ui, REVIEW).y;

    tab(ui, false);
    render(ui, &f, 600, true);
    assert(cui_focused(ui) == BODY_FOCUS_LAST && body_contains(ui, &f, BODY_FOCUS_LAST));
    float end_scroll = f.parent.body_scroll;
    assert(end_scroll > 0 && cui_bounds(ui, REVIEW).y == footer);

    /* Ordinary scrolling is allowed to move a still-focused child offscreen. */
    cui_rect body = f.parent_layout.completed[5];
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = body.x + 24,
                                           .y = body.y + 24,
                                           .dy = 64,
                                           .scroll_precise = true}));
    render(ui, &f, 600, true);
    assert(f.parent.body_scroll < end_scroll && cui_focused(ui) == BODY_FOCUS_LAST);
    assert(!body_contains(ui, &f, BODY_FOCUS_LAST));
    float manual_scroll = f.parent.body_scroll;
    render(ui, &f, 600, true);
    assert(f.parent.body_scroll == manual_scroll && cui_bounds(ui, REVIEW).y == footer);

    tab(ui, true);
    render(ui, &f, 600, true);
    assert(cui_focused(ui) == BODY_FOCUS_FIRST && body_contains(ui, &f, BODY_FOCUS_FIRST));

    /* The focused child moves in the same frame as Tab and a window resize. */
    f.focus_spacer_height += 110;
    tab(ui, false);
    render(ui, &f, 480, true);
    assert(cui_focused(ui) == BODY_FOCUS_LAST && body_contains(ui, &f, BODY_FOCUS_LAST));
    assert(f.parent.body_scroll > end_scroll);
    assert(cui_bounds(ui, REVIEW).y == footer);
    cui_destroy(ui);
}

int main(void) {
    test_body_focus_reveal(CUI_SURFACE_DIALOG);
    test_body_focus_reveal(CUI_SURFACE_ALERT);
    test_relative_rail(0);
    test_relative_rail(64);
    test_parent_fill_height();
    root_fixture f = {0};
    init(&f);
    cui_context *ui = cui_create((cui_config){.width = 600, .height = 360});
    assert(ui);
    render(ui, &f, 600, true);
    assert(f.application_frames == 1 && f.headers == 0);
    assert(!cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CLOSED));

    click(ui, APP_TRIGGER);
    render(ui, &f, 600, true);
    assert(f.parent.overlay.open && f.root.dialog_count == 1 && f.headers == 1 && f.bodies == 1 &&
           f.footers == 1 && f.sizing_calls == 1);
    assert(has_role(ui, PARENT_DIALOG, CUI_ROLE_DIALOG));
    assert(f.parent_layout.completed[0].w == 360);
    assert(f.sidebar.bounds.w == 190 && f.sidebar.bounds.h == 108);
    assert(f.parent_layout.completed[5].h < f.parent_layout.completed[6].h);
    assert(f.parent_layout.completed[7].y >=
           f.parent_layout.completed[5].y + f.parent_layout.completed[5].h);
    assert(!cui_root_dialog_open_composed_v1(&f.root, ui, &f.parent_entry, APP_TRIGGER));

    /* A window resize is reflected on the first new frame. */
    f.sidebar_width = 150;
    render(ui, &f, 290, true);
    cui_rect panel = f.parent_layout.completed[0];
    assert(panel.w == 266 && panel.x == 12);
    assert(f.sidebar.bounds.w == 150 && f.sidebar.viewport.w == 150);
    assert(f.headers == 2 && f.sizing_calls == 2);
    assert(fabsf(cui_bounds(ui, REVIEW).y - f.parent_layout.completed[7].y) < 10);

    /* Both renderers share capacity, order and deferred top-close admission. */
    cui_surface_state legacy;
    cui_surface_init(&legacy, LEGACY_DIALOG, CUI_SURFACE_DIALOG);
    assert(cui_root_dialog_open(
        &f.root, ui, (cui_root_surface){.surface = &legacy, .content = legacy_content, .user = &f},
        REVIEW));
    assert(!cui_root_dialog_open_composed_v1(&f.root, ui, &f.alert_entry, REVIEW));
    assert(!f.alert.overlay.open);
    render(ui, &f, 290, true);
    assert(has_role(ui, LEGACY_DIALOG, CUI_ROLE_DIALOG) && cui_bounds(ui, LEGACY_BUTTON).w > 0);
    assert(cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CLOSED));
    render(ui, &f, 290, true);
    assert(!legacy.overlay.open && f.parent.overlay.open);

    click(ui, REVIEW);
    render(ui, &f, 290, true);
    assert(f.alert.overlay.open && !has_role(ui, ALERT_DIALOG, CUI_ROLE_ALERTDIALOG) && !f.alerts);
    render(ui, &f, 290, true);
    assert(has_role(ui, ALERT_DIALOG, CUI_ROLE_ALERTDIALOG) && f.alerts == 1);

    f.veto = true;
    assert(cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CANCELLED));
    render(ui, &f, 290, true);
    assert(f.alert.overlay.open && f.decisions == 1 && !f.closes);
    f.veto = false;
    cui_focus(ui, CONFIRM);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_ENTER}));
    render(ui, &f, 290, true);
    assert(!f.alert.overlay.open && f.parent.overlay.open && f.root.dialog_count == 1);
    assert(!f.stack[1].surface && f.closes == 1 && f.last_reason == CUI_SURFACE_ACCEPTED);
    assert(cui_focused(ui) == REVIEW);

    f.parent_content.version = 2;
    render(ui, &f, 290, false);
    f.parent_content.version = CUI_DIALOG_COMPOSITION_VERSION_1;
    cui_clear_error(ui);
    render(ui, &f, 290, true);
    assert(f.parent.overlay.open && f.root.dialog_count == 1);

    assert(cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CLOSED));
    render(ui, &f, 290, true);
    assert(!f.parent.overlay.open && !f.root.dialog_count && !f.stack[0].surface);
    assert(cui_focused(ui) == APP_TRIGGER);
    cui_root_dispose(&f.root);
    cui_destroy(ui);
    return 0;
}
