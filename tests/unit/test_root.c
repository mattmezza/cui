/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_root.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    char log[128];
    size_t length;
    char tag;
} plugin_state;
typedef struct {
    plugin_state states[2];
    size_t count;
    char log[128];
    size_t length;
} window_state;
static void mark(window_state *window, char stage, char tag) {
    assert(window->length + 2 < sizeof window->log);
    window->log[window->length++] = stage;
    window->log[window->length++] = tag;
    window->log[window->length] = 0;
}
typedef struct {
    window_state *window;
    char tag;
} root_test_plugin;
static root_test_plugin plugin_states[8];
static size_t plugin_state_count;
static unsigned destroyed;
static void *build_plugin(void *user, void *window_user) {
    char tag = *(char *)user;
    window_state *window = window_user;
    assert(window->count < 2 && plugin_state_count < 8);
    plugin_state *state = &window->states[window->count++];
    state->tag = tag;
    root_test_plugin *instance = &plugin_states[plugin_state_count++];
    *instance = (root_test_plugin){window, tag};
    (void)state;
    return instance;
}
static void prepare(cui_context *ui, void *user) {
    (void)ui;
    root_test_plugin *plugin = user;
    mark(plugin->window, 'P', plugin->tag);
}
static void style(cui_context *ui, void *user, cui_root_style *value) {
    (void)ui;
    root_test_plugin *plugin = user;
    mark(plugin->window, 'S', plugin->tag);
    value->background = (cui_color){(uint8_t)plugin->tag, 0, 0, 255};
    value->foreground = (cui_color){55, 0, 0, 255};
    value->padding = 6;
}
static void begin(cui_context *ui, void *user, cui_root_style value) {
    root_test_plugin *plugin = user;
    mark(plugin->window, 'B', plugin->tag);
    assert(value.background.r == 77 && value.foreground.r == 55 && value.padding == 6);
    cui_begin_box(ui, 700 + (unsigned char)plugin->tag,
                  (cui_box){.width = 400, .height = 300, .padding = 10});
}
static void end(cui_context *ui, void *user) {
    root_test_plugin *plugin = user;
    mark(plugin->window, 'E', plugin->tag);
    cui_end_box(ui);
}
static void overlay(cui_context *ui, void *user, cui_rect viewport) {
    root_test_plugin *plugin = user;
    mark(plugin->window, 'O', plugin->tag);
    assert(viewport.w == 400 && viewport.h == 300);
    cui_begin_box(ui, 900 + (unsigned char)plugin->tag, (cui_box){.width = 5, .height = 5});
    cui_end_box(ui);
}
static void app(cui_context *ui, void *user) {
    window_state *window = user;
    mark(window, 'C', '_');
    cui_begin_box(ui, 12, (cui_box){.width = 30, .height = 20});
    cui_end_box(ui);
}
static void facility(cui_context *ui, void *user) {
    (void)ui;
    mark(user, 'F', '_');
}
static bool copy_selection(cui_context *ui, void *user) {
    (void)ui;
    unsigned *count = user;
    (*count)++;
    return true;
}
static void destroy_plugin(void *registration_user, void *state) {
    (void)registration_user;
    assert(state);
    destroyed++;
}
static void *fail_plugin(void *registration_user, void *window_user) {
    (void)registration_user;
    (void)window_user;
    return NULL;
}
static cui_root_plugin make_plugin(uint64_t key, char *tag) {
    return (cui_root_plugin){.key = key,
                             .build = build_plugin,
                             .destroy = destroy_plugin,
                             .prepare = prepare,
                             .style = style,
                             .decorate_begin = begin,
                             .decorate_end = end,
                             .overlay = overlay,
                             .registration_user = tag};
}
static void test_registry_and_base_root(void) {
    cui_root_plugin registrations[2];
    cui_root_registry registry;
    assert(cui_root_registry_init(&registry, registrations, 2));
    char a = 'a', b = 'b', x = 'x';
    assert(cui_root_register(&registry, make_plugin(1, &a)));
    assert(cui_root_register(&registry, make_plugin(2, &b)));
    assert(registry.count == 2);
    cui_root_registry corrupt = registry;
    corrupt.count = 3;
    assert(!cui_root_register(&corrupt, make_plugin(3, &x)));
    corrupt = registry;
    corrupt.entries = NULL;
    assert(!cui_root_register(&corrupt, make_plugin(3, &x)));
    cui_root first = {0}, second = {0};
    cui_root_plugin_instance first_entries[2], second_entries[2];
    window_state first_window = {0}, second_window = {0};
    assert(!cui_root_init(&first, first_entries, 1, &registry, &first_window));
    assert(!first.initialized && first_window.count == 0);
    cui_root_registry failing = registry;
    cui_root_plugin failure_entries[2] = {registrations[0], registrations[1]};
    failure_entries[1].build = fail_plugin;
    failing.entries = failure_entries;
    assert(!cui_root_init(&first, first_entries, 2, &failing, &first_window));
    assert(!first.initialized && first_window.count == 1 && destroyed == 1);
    assert(!first_entries[0].state);
    first_window.count = 0;
    assert(cui_root_init(&first, first_entries, 2, &registry, &first_window));
    assert(cui_root_register(&registry, make_plugin(1, &x)));
    assert(registry.count == 2);
    assert(cui_root_init(&second, second_entries, 2, &registry, &second_window));
    assert(cui_root_plugin_state(&first, 1) != cui_root_plugin_state(&second, 1));
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_root_style_override override = {.value = {.background = {77, 0, 0, 255}},
                                        .background = true};
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_base_root_render(ui, 100, &first, (cui_rect){0, 0, 400, 300}, (cui_root_style){0},
                                &override, app, &first_window, facility, &first_window));
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(strcmp(first_window.log, "PaPbSaSbBbBaC_OaObF_EaEb") == 0);
    assert(cui_bounds(ui, 100).w == 400 && cui_bounds(ui, 100).h == 300);
    assert(cui_bounds(ui, 700 + 'b').x < cui_bounds(ui, 700 + 'a').x &&
           cui_bounds(ui, 700 + 'a').x < cui_bounds(ui, 100).x);
    /* Ordinary plugin children occupy the absolute overlay host, independently
     * of application flow, root padding and outer decorator placement. */
    cui_rect root_bounds = cui_bounds(ui, 100);
    cui_rect first_overlay = cui_bounds(ui, 900 + 'a');
    cui_rect second_overlay = cui_bounds(ui, 900 + 'b');
    assert(first_overlay.x == root_bounds.x && first_overlay.y == root_bounds.y);
    assert(second_overlay.x == root_bounds.x && second_overlay.y == root_bounds.y + 5);
    assert(cui_bounds(ui, 12).y == root_bounds.y + 6);
    bool override_painted = false;
    for (size_t i = 0; i < draw.count; i++)
        override_painted |=
            draw.commands[i].type == CUI_DRAW_RECT && draw.commands[i].color.r == 77;
    assert(override_painted);
    unsigned copied = 0;
    assert(cui_root_set_copy_hook(&first, copy_selection, &copied));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_base_root_render(ui, 100, &first, (cui_rect){0, 0, 400, 300}, (cui_root_style){0},
                                &override, app, &first_window, facility, &first_window));
    cui_end_frame(ui);
    assert(copied == 1 && cui_last_error(ui) == CUI_OK);
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_base_root_render(ui, 101, &second, (cui_rect){0, 0, 400, 300}, (cui_root_style){0},
                                &override, app, &second_window, facility, &second_window));
    cui_end_frame(ui);
    assert(strcmp(second_window.log, "PxPbSxSbBbBxC_OxObF_ExEb") == 0);
    cui_root_dispose(&first);
    cui_root_dispose(&second);
    assert(destroyed == 5 && !first.initialized && !second.initialized);
    cui_destroy(ui);
}
#ifndef CUI_ROOT_BASE_ONLY
static void dialog_content(cui_context *ui, void *user) {
    cui_id id = *(cui_id *)user;
    cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string("Inside"), false, false, 0);
    cui_begin_box(ui, id, (cui_box){.width = 80, .height = 24});
    cui_end_box(ui);
}
static void plain_content(cui_context *ui, void *user) {
    (void)user;
    cui_interact(ui, 1, CUI_ROLE_BUTTON, cui_string("Application"), false, false, 0);
    cui_begin_box(ui, 1, (cui_box){.width = 100, .height = 24});
    cui_end_box(ui);
}
static void styled_frame(cui_context *ui, cui_root *root, const cui_theme *theme, double now) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_root_render(ui, 500, root, theme, (cui_rect){0, 0, 400, 300}, NULL, plain_content,
                           NULL, now));
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_styled_facilities(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_light();
    cui_root root = {0};
    assert(cui_root_init(&root, NULL, 0, NULL, NULL));
    cui_root_surface dialogs[2];
    cui_notification_entry note_entries[2];
    cui_notification_state notes;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&notes, note_entries, 2, settings, (cui_notification_host){0}));
    assert(cui_root_bind_facilities(&root, dialogs, 2, &notes));
    styled_frame(ui, &root, &theme, 0);
    cui_surface_state parent, child, sheet;
    cui_surface_init(&parent, 1001, CUI_SURFACE_DIALOG);
    cui_surface_init(&child, 1002, CUI_SURFACE_DIALOG);
    cui_surface_init(&sheet, 1003, CUI_SURFACE_SHEET);
    cui_id parent_control = 201, child_control = 202, sheet_control = 203;
    cui_root_surface first = {.surface = &parent,
                              .title = cui_string("Parent"),
                              .content = dialog_content,
                              .user = &parent_control};
    cui_root_surface second = {.surface = &child,
                               .title = cui_string("Child"),
                               .content = dialog_content,
                               .user = &child_control};
    cui_root_surface side = {.surface = &sheet,
                             .title = cui_string("Sheet"),
                             .content = dialog_content,
                             .user = &sheet_control};
    assert(cui_root_sheet_open(&root, ui, side, 1));
    assert(cui_root_dialog_open(&root, ui, first, 1));
    styled_frame(ui, &root, &theme, .1);
    assert(cui_bounds(ui, 1001).w > 0 && cui_bounds(ui, 1003).w > 0);
    cui_focus(ui, 201);
    assert(cui_root_dialog_open(&root, ui, second, 201));
    assert(!cui_root_dialog_open(&root, ui, second, 201));
    styled_frame(ui, &root, &theme, .2);
    assert(cui_bounds(ui, 1002).w > 0);
    cui_focus(ui, 202);
    for (unsigned i = 0; i < 5; i++)
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    styled_frame(ui, &root, &theme, .3);
    assert(cui_focused(ui) == 202 || cui_focused(ui) == cui_surface_part_id(1002, 1));
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){42, 1};
    note.title = cui_string("Saved");
    note.message = cui_string("Changes saved");
    note.autohide = false;
    note.height = 70;
    assert(cui_root_notification_push(&root, note, .3));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
    styled_frame(ui, &root, &theme, .4);
    assert(!child.overlay.open && parent.overlay.open && cui_focused(ui) == 201);
    assert(notes.count == 1 && note_entries[0].bounds.w > 0);
    assert(note_entries[0].bounds.x >= 0 &&
           note_entries[0].bounds.x + note_entries[0].bounds.w <= 400);
    for (unsigned edge = CUI_SHEET_LEFT; edge <= CUI_SHEET_BOTTOM; edge++) {
        root.sheet.options.edge = (cui_sheet_edge)edge;
        root.sheet.options.width = 120;
        root.sheet.options.height = 100;
        styled_frame(ui, &root, &theme, .5 + edge * .1);
        cui_rect panel = cui_bounds(ui, sheet.overlay.id);
        cui_rect notification = note_entries[0].bounds;
        assert(notification.w > 0 && notification.h > 0);
        if (edge == CUI_SHEET_LEFT)
            assert(notification.x >= panel.x + panel.w);
        else if (edge == CUI_SHEET_RIGHT)
            assert(notification.x + notification.w <= panel.x);
        else if (edge == CUI_SHEET_TOP)
            assert(notification.y >= panel.y + panel.h);
        else
            assert(notification.y + notification.h <= panel.y);
    }
    cui_destroy(ui);
}
enum { SHEET_TRIGGER = 301, SHEET_HEADER, SHEET_BODY, SHEET_FOOTER, BACKGROUND_REFRESH };
typedef struct {
    cui_root root;
    cui_theme theme;
    cui_surface_state sheet, nested_dialog;
    cui_root_composed_sheet_v1 composed;
    unsigned slot, background_clicks, closes, decisions;
    bool veto;
} composed_sheet_fixture;

static void composed_sheet_app(cui_context *ui, void *user) {
    composed_sheet_fixture *f = user;
    if (cui_button(ui, SHEET_TRIGGER, &f->theme, cui_string("Open inspector"), false))
        assert(cui_root_sheet_open_composed_v1(&f->root, ui, &f->composed, SHEET_TRIGGER));
    f->background_clicks +=
        cui_button(ui, BACKGROUND_REFRESH, &f->theme, cui_string("Refresh"), false);
}
static void composed_sheet_header(cui_context *ui, const cui_theme *theme, void *user) {
    composed_sheet_fixture *f = user;
    assert(f->slot++ == 0);
    cui_button(ui, SHEET_HEADER, theme, cui_string("Summary"), false);
}
static void composed_sheet_body(cui_context *ui, void *user) {
    composed_sheet_fixture *f = user;
    assert(f->slot++ == 1);
    assert(!cui_root_sheet_open(&f->root, ui, f->composed.sheet, SHEET_TRIGGER));
    cui_begin_box(ui, SHEET_BODY, (cui_box){.width = -1, .height = 320, .fixed_height = true});
    cui_label(ui, &f->theme, cui_string("Workspace data"));
    cui_end_box(ui);
}
static void nested_inspector_dialog(cui_context *ui, void *user) {
    composed_sheet_fixture *f = user;
    cui_label(ui, &f->theme, cui_string("Inspector details"));
}
static void composed_sheet_footer(cui_context *ui, void *user) {
    composed_sheet_fixture *f = user;
    assert(f->slot++ == 2);
    if (cui_button(ui, SHEET_FOOTER, &f->theme, cui_string("Details"), false))
        assert(cui_root_dialog_open(&f->root, ui,
                                    (cui_root_surface){.surface = &f->nested_dialog,
                                                       .title = cui_string("Details"),
                                                       .content = nested_inspector_dialog,
                                                       .user = f},
                                    SHEET_FOOTER));
}
static bool composed_sheet_decide(void *user, cui_surface_result reason) {
    composed_sheet_fixture *f = user;
    assert(reason == CUI_SURFACE_CLOSED);
    f->decisions++;
    return !f->veto;
}
static void composed_sheet_closed(void *user, cui_surface_result reason) {
    composed_sheet_fixture *f = user;
    assert(reason == CUI_SURFACE_CLOSED);
    f->closes++;
}
static void composed_sheet_render(cui_context *ui, composed_sheet_fixture *f, float width) {
    f->slot = 0;
    assert(cui_begin_frame(ui, width, 420, .1f));
    assert(cui_root_render(ui, 500, &f->root, &f->theme, (cui_rect){0, 0, width, 420}, NULL,
                           composed_sheet_app, f, 1));
    cui_end_frame(ui);
    cui_diagnostic diagnostic;
    if (cui_latest_diagnostic(ui, &diagnostic))
        fprintf(stderr, "Composed Sheet frame %llu, %u slots: %s: %s (id %llu)\n",
                (unsigned long long)diagnostic.frame_sequence, f->slot, diagnostic.operation,
                diagnostic.message, (unsigned long long)diagnostic.id);
    assert(cui_last_error(ui) == CUI_OK);
}
static void activate_root_test(cui_context *ui, cui_id target) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = target,
                                           .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
}
static void assert_notice_outside_sheet(cui_rect notice, cui_rect panel, cui_sheet_edge edge) {
    assert(notice.w > 0 && notice.h > 0);
    switch (edge) {
    case CUI_SHEET_LEFT:
        assert(notice.x >= panel.x + panel.w);
        break;
    case CUI_SHEET_RIGHT:
        assert(notice.x + notice.w <= panel.x);
        break;
    case CUI_SHEET_TOP:
        assert(notice.y >= panel.y + panel.h);
        break;
    case CUI_SHEET_BOTTOM:
        assert(notice.y + notice.h <= panel.y);
        break;
    }
}
static void test_root_composed_sheet(void) {
    cui_context *ui = cui_create((cui_config){.width = 640, .height = 420});
    composed_sheet_fixture f = {.theme = cui_theme_light()};
    assert(ui && cui_root_init(&f.root, NULL, 0, NULL, NULL));
    cui_surface_init(&f.sheet, 710, CUI_SURFACE_SHEET);
    cui_surface_init(&f.nested_dialog, 711, CUI_SURFACE_DIALOG);
    cui_root_surface stack[1];
    cui_notification_entry note_entry;
    cui_notification_state notes;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&notes, &note_entry, 1, settings, (cui_notification_host){0}));
    assert(cui_root_bind_facilities(&f.root, stack, 1, &notes));
    cui_notification notice = cui_notification_default();
    notice.id = (cui_notification_id){22, 1};
    notice.title = cui_string("Workspace updated");
    notice.autohide = false;
    assert(cui_root_notification_push(&f.root, notice, 1));

    f.composed = (cui_root_composed_sheet_v1){
        .sheet = {.surface = &f.sheet,
                  .title = cui_string("Workspace inspector"),
                  .options = {.edge = CUI_SHEET_RIGHT,
                              .width = 220,
                              .height = 180,
                              .margin = 10,
                              .decide = composed_sheet_decide,
                              .decision_user = &f,
                              .on_close = composed_sheet_closed,
                              .close_user = &f},
                  .content = composed_sheet_body,
                  .user = &f},
        .composition = {.presentation.insets = {.top = 32, .right = 40, .left = 12, .bottom = 8},
                        .header = composed_sheet_header,
                        .header_user = &f,
                        .nonmodal = true},
        .footer = composed_sheet_footer,
        .footer_user = &f,
    };
    cui_root_composed_sheet_v1 invalid = f.composed;
    invalid.composition.presentation.insets.top = -1;
    assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &invalid, SHEET_TRIGGER));
    assert(!f.root.sheet.surface && !f.sheet.overlay.open);
    cui_surface_state legacy;
    cui_surface_init(&legacy, 712, CUI_SURFACE_SHEET);
    cui_id legacy_content = 310;
    assert(cui_root_sheet_open(
        &f.root, ui,
        (cui_root_surface){.surface = &legacy, .content = dialog_content, .user = &legacy_content},
        SHEET_TRIGGER));
    assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    assert(f.root.sheet.surface == &legacy && legacy.overlay.open);
    assert(cui_begin_frame(ui, 640, 420, .1f));
    cui_surface_close(ui, &legacy, CUI_SURFACE_CLOSED);
    cui_end_frame(ui);
    composed_sheet_render(ui, &f, 640);
    assert(f.slot == 0 && note_entry.bounds.w > 0);
    cui_rect notice_without_sheet = note_entry.bounds;

    activate_root_test(ui, SHEET_TRIGGER);
    composed_sheet_render(ui, &f, 640);
    assert(f.sheet.overlay.open && !f.sheet.overlay.modal && f.slot == 3);
    assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    assert(cui_semantic_parent(ui, SHEET_HEADER) == f.sheet.overlay.id);
    assert(cui_bounds(ui, SHEET_HEADER).y < cui_bounds(ui, SHEET_BODY).y);
    assert(cui_bounds(ui, SHEET_BODY).y < cui_bounds(ui, SHEET_FOOTER).y);
    cui_rect panel = cui_bounds(ui, f.sheet.overlay.id);
    assert(panel.x == 370 && panel.y == 42 && panel.w == 220);
    assert(note_entry.bounds.x + note_entry.bounds.w <= panel.x);
    activate_root_test(ui, BACKGROUND_REFRESH);
    composed_sheet_render(ui, &f, 540);
    assert(f.background_clicks == 1 && cui_bounds(ui, f.sheet.overlay.id).x == panel.x - 100);
    assert(note_entry.bounds.x + note_entry.bounds.w <= panel.x - 100);

    activate_root_test(ui, SHEET_FOOTER);
    composed_sheet_render(ui, &f, 640);
    assert(f.nested_dialog.overlay.open && cui_bounds(ui, f.nested_dialog.overlay.id).w > 0);
    assert(cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CLOSED));
    composed_sheet_render(ui, &f, 640);
    assert(!f.nested_dialog.overlay.open && f.sheet.overlay.open &&
           cui_focused(ui) == SHEET_FOOTER);

    f.veto = true;
    cui_surface_request_close(ui, &f.sheet, CUI_SURFACE_CLOSED);
    composed_sheet_render(ui, &f, 640);
    assert(f.sheet.overlay.open && f.decisions == 1 && !f.closes);
    f.veto = false;
    cui_surface_request_close(ui, &f.sheet, CUI_SURFACE_CLOSED);
    composed_sheet_render(ui, &f, 640);
    assert(!f.sheet.overlay.open && !f.root.sheet.surface && f.slot == 0 && f.decisions == 2 &&
           f.closes == 1 && cui_focused(ui) == SHEET_TRIGGER);
    assert(cui_surface_take_result(&f.sheet) == CUI_SURFACE_CLOSED);
    assert(cui_surface_take_result(&f.sheet) == CUI_SURFACE_NONE && f.closes == 1);
    assert(note_entry.bounds.x == notice_without_sheet.x);

    f.composed.sheet.options.sheet_animation_seconds = .25f;
    for (cui_sheet_edge edge = CUI_SHEET_LEFT; edge <= CUI_SHEET_BOTTOM; edge++) {
        f.composed.sheet.options.edge = edge;
        assert(cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
        for (unsigned i = 0; i < 4; i++)
            composed_sheet_render(ui, &f, 640);
        panel = cui_bounds(ui, f.sheet.overlay.id);
        assert(f.slot == 3);
        assert_notice_outside_sheet(note_entry.bounds, panel, edge);
        unsigned closes = f.closes;
        cui_surface_request_close(ui, &f.sheet, CUI_SURFACE_CLOSED);
        composed_sheet_render(ui, &f, 640);
        assert(f.sheet.overlay.open && f.sheet.sheet_closing && f.slot == 3 && f.closes == closes);
        assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
        composed_sheet_render(ui, &f, 640);
        cui_rect animated = cui_bounds(ui, f.sheet.overlay.id);
        assert(f.sheet.overlay.open && (animated.x != panel.x || animated.y != panel.y));
        assert_notice_outside_sheet(note_entry.bounds, animated, edge);
        composed_sheet_render(ui, &f, 640);
        composed_sheet_render(ui, &f, 640);
        assert(!f.sheet.overlay.open && !f.root.sheet.surface && f.slot == 0);
        assert(f.closes == closes + 1 && cui_surface_take_result(&f.sheet) == CUI_SURFACE_CLOSED);
        assert(note_entry.bounds.x == notice_without_sheet.x &&
               note_entry.bounds.y == notice_without_sheet.y);
    }
    assert(!f.sheet.on_close && !f.sheet.close_user);
    unsigned closes = f.closes;
    assert(cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    assert(cui_begin_frame(ui, 640, 420, .1f));
    cui_surface_close(ui, &f.sheet, CUI_SURFACE_CLOSED);
    cui_end_frame(ui);
    assert(f.closes == closes + 1 && !f.sheet.overlay.open && f.root.sheet.surface == &f.sheet);
    assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    composed_sheet_render(ui, &f, 640);
    assert(!f.root.sheet.surface && !f.sheet.on_close && !f.sheet.close_user);
    assert(cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    assert(f.sheet.on_close && f.sheet.close_user == &f);
    cui_root_dispose(&f.root);
    assert(!f.sheet.on_close && !f.sheet.close_user && f.closes == closes + 1);
    cui_destroy(ui);
}
static void click_root_control(cui_context *ui, cui_id id) {
    cui_rect box = cui_bounds(ui, id);
    assert(box.w > 0 && box.h > 0);
    cui_event press = {
        .type = CUI_EVENT_POINTER_DOWN, .x = box.x + box.w * .5f, .y = box.y + box.h * .5f};
    assert(cui_queue_event(ui, press));
    press.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, press));
}

static void test_root_trapped_sheet(void) {
    cui_context *ui = cui_create((cui_config){.width = 640, .height = 420});
    composed_sheet_fixture f = {.theme = cui_theme_light()};
    assert(ui && cui_root_init(&f.root, NULL, 0, NULL, NULL));
    cui_surface_init(&f.sheet, 720, CUI_SURFACE_SHEET);
    cui_surface_init(&f.nested_dialog, 721, CUI_SURFACE_DIALOG);
    cui_root_surface dialogs[1];
    cui_notification_entry note_entry;
    cui_notification_state notes;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&notes, &note_entry, 1, settings, (cui_notification_host){0}));
    assert(cui_root_bind_facilities(&f.root, dialogs, 1, &notes));
    cui_notification notice = cui_notification_default();
    notice.id = (cui_notification_id){23, 1};
    notice.title = cui_string("Workspace updated");
    notice.autohide = false;
    assert(cui_root_notification_push(&f.root, notice, 1));

    cui_root_composed_sheet_v2 inspector = {
        .sheet = {.surface = &f.sheet,
                  .title = cui_string("Workspace inspector"),
                  .options = {.width = 220,
                              .edge = CUI_SHEET_RIGHT,
                              .sheet_animation_seconds = .25f,
                              .hide_close = true,
                              .no_sheet_resize = true,
                              .on_close = composed_sheet_closed,
                              .close_user = &f},
                  .content = composed_sheet_body,
                  .user = &f},
        .composition = {.input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1,
                        .presentation.insets = {.top = 12, .right = 20},
                        .header = composed_sheet_header,
                        .header_user = &f},
        .footer = composed_sheet_footer,
        .footer_user = &f,
    };
    f.composed.sheet = inspector.sheet;
    composed_sheet_render(ui, &f, 640);
    const cui_rect original_notice = note_entry.bounds;
    cui_root_composed_sheet_v2 invalid = inspector;
    invalid.composition.input = (cui_sheet_input_v1)99;
    assert(!cui_root_sheet_open_composed_v2(&f.root, ui, &invalid, SHEET_TRIGGER));
    assert(!f.root.sheet.surface && !f.sheet.overlay.open);
    assert(cui_root_sheet_open_composed_v2(&f.root, ui, &inspector, SHEET_TRIGGER));
    assert(!cui_root_sheet_open_composed_v1(&f.root, ui, &f.composed, SHEET_TRIGGER));
    for (unsigned i = 0; i < 3; i++)
        composed_sheet_render(ui, &f, 640);
    assert(f.slot == 3 && !f.sheet.overlay.modal && cui_focused(ui) == SHEET_HEADER);
    assert_notice_outside_sheet(note_entry.bounds, cui_bounds(ui, f.sheet.overlay.id),
                                CUI_SHEET_RIGHT);
    assert(cui_semantic_parent(ui, SHEET_HEADER) == f.sheet.overlay.id);
    assert(!cui_accessibility_action_supported(ui, BACKGROUND_REFRESH, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(ui, BACKGROUND_REFRESH, CUI_ACCESSIBILITY_ACTIVATE));

    click_root_control(ui, BACKGROUND_REFRESH);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    composed_sheet_render(ui, &f, 640);
    assert(f.background_clicks == 1 && cui_focused(ui) == SHEET_FOOTER);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    composed_sheet_render(ui, &f, 640);
    assert(cui_focused(ui) == SHEET_HEADER);

    activate_root_test(ui, SHEET_FOOTER);
    composed_sheet_render(ui, &f, 640);
    assert(f.nested_dialog.overlay.open);
    assert(!cui_accessibility_action_supported(ui, BACKGROUND_REFRESH, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_root_dialog_close_top(&f.root, ui, CUI_SURFACE_CLOSED));
    composed_sheet_render(ui, &f, 640);
    assert(!f.nested_dialog.overlay.open && cui_focused(ui) == SHEET_FOOTER);

    cui_surface_request_close(ui, &f.sheet, CUI_SURFACE_CLOSED);
    composed_sheet_render(ui, &f, 640);
    assert(f.sheet.sheet_closing && f.closes == 0);
    assert(!cui_root_sheet_open_composed_v2(&f.root, ui, &inspector, SHEET_TRIGGER));
    click_root_control(ui, BACKGROUND_REFRESH);
    composed_sheet_render(ui, &f, 640);
    assert(f.background_clicks == 2 && cui_focused(ui) == SHEET_FOOTER && f.closes == 0);
    assert_notice_outside_sheet(note_entry.bounds, cui_bounds(ui, f.sheet.overlay.id),
                                CUI_SHEET_RIGHT);
    composed_sheet_render(ui, &f, 640);
    composed_sheet_render(ui, &f, 640);
    assert(f.closes == 1 && f.slot == 0 && !f.root.sheet.surface);
    assert(!f.sheet.on_close && !f.sheet.close_user && cui_focused(ui) == SHEET_TRIGGER);
    assert(note_entry.bounds.x == original_notice.x);
    assert(cui_surface_take_result(&f.sheet) == CUI_SURFACE_CLOSED);
    assert(cui_surface_take_result(&f.sheet) == CUI_SURFACE_NONE);

    assert(cui_root_sheet_open_composed_v2(&f.root, ui, &inspector, SHEET_TRIGGER));
    cui_root_dispose(&f.root);
    assert(!f.sheet.on_close && !f.sheet.close_user && f.closes == 1);
    cui_destroy(ui);
}

enum { SWAP_TRIGGER = 350, SWAP_BACKGROUND, SWAP_ACTION };
typedef struct {
    cui_context *ui;
    cui_root root;
    cui_theme theme;
    cui_surface_state outgoing, successor, other;
    cui_root_composed_sheet_v2 incoming;
    unsigned old_frames, new_frames, old_clicks, new_clicks, background_clicks, close_count;
    bool attempt_after_sheet_begin, replace;
    cui_surface_result completed;
} root_sheet_swap;

static void sheet_swap_old_body(cui_context *ui, void *user) {
    root_sheet_swap *f = user;
    f->old_frames++;
    if (f->attempt_after_sheet_begin)
        assert(!cui_root_sheet_replace_composed_v2(&f->root, ui, &f->incoming));
    f->old_clicks += cui_button(ui, SWAP_ACTION, &f->theme, cui_string("Old action"), false);
}
static void sheet_swap_new_body(cui_context *ui, void *user) {
    root_sheet_swap *f = user;
    f->new_frames++;
    f->new_clicks += cui_button(ui, SWAP_ACTION, &f->theme, cui_string("New action"), false);
}
static void sheet_swap_completed(void *user, cui_surface_result reason) {
    root_sheet_swap *f = user;
    assert(f->replace && f->close_count++ == 0);
    assert(!f->outgoing.overlay.open && !f->outgoing.sheet_closing && !f->outgoing.on_close &&
           !f->outgoing.close_user && f->outgoing.result == reason);
    assert(f->root.sheet.surface == &f->successor && f->successor.overlay.open &&
           f->successor.overlay.trigger == SWAP_TRIGGER && f->new_frames == 0);
    f->completed = reason;

    cui_root_composed_sheet_v2 other = f->incoming;
    other.sheet.surface = &f->other;
    assert(!cui_root_sheet_replace_composed_v2(&f->root, f->ui, &other));
    assert(!cui_root_sheet_open_composed_v2(&f->root, f->ui, &other, SWAP_BACKGROUND));
    assert(cui_end_frame(f->ui).count == 0 && cui_frame_is_submitting(f->ui));
    assert(cui_last_error(f->ui) == CUI_ERROR_LIFECYCLE);
    cui_clear_error(f->ui);
    cui_destroy(f->ui);
    assert(cui_last_error(f->ui) == CUI_ERROR_LIFECYCLE && cui_frame_is_submitting(f->ui));
    cui_clear_error(f->ui);
}
static void sheet_swap_workspace(cui_context *ui, void *user) {
    root_sheet_swap *f = user;
    cui_button(ui, SWAP_TRIGGER, &f->theme, cui_string("Open preferences"), false);
    f->background_clicks +=
        cui_button(ui, SWAP_BACKGROUND, &f->theme, cui_string("Refresh workspace"), false);
    if (!f->replace)
        return;

    cui_root_composed_sheet_v2 invalid = f->incoming;
    invalid.composition.presentation.insets.left = -4;
    assert(!cui_root_sheet_replace_composed_v2(&f->root, ui, &invalid));
    cui_id incoming_id = f->successor.overlay.id;
    f->successor.overlay.id = f->outgoing.overlay.id;
    assert(!cui_root_sheet_replace_composed_v2(&f->root, ui, &f->incoming));
    f->successor.overlay.id = incoming_id;
    assert(f->root.sheet.surface == &f->outgoing && f->outgoing.overlay.open &&
           !f->successor.overlay.open && f->close_count == 0);

    assert(cui_root_sheet_replace_composed_v2(&f->root, ui, &f->incoming));
    assert(f->close_count == 1 && f->root.sheet.surface == &f->successor && f->new_frames == 0);
    cui_root_composed_sheet_v2 other = f->incoming;
    other.sheet.surface = &f->other;
    assert(!cui_root_sheet_replace_composed_v2(&f->root, ui, &other));
    f->replace = false;
}
static void sheet_swap_frame(root_sheet_swap *f) {
    assert(cui_begin_frame(f->ui, 640, 420, .08f));
    assert(cui_root_render(f->ui, 500, &f->root, &f->theme, (cui_rect){0, 0, 640, 420}, NULL,
                           sheet_swap_workspace, f, .5));
    cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
}
static void test_sheet_replacement(bool during_exit) {
    root_sheet_swap f = {.ui = cui_create((cui_config){.width = 640, .height = 420}),
                         .theme = cui_theme_light()};
    cui_context *ui = f.ui;
    assert(ui && cui_root_init(&f.root, NULL, 0, NULL, NULL));
    cui_surface_init(&f.outgoing, 730, CUI_SURFACE_SHEET);
    cui_surface_init(&f.successor, 731, CUI_SURFACE_SHEET);
    cui_surface_init(&f.other, 732, CUI_SURFACE_SHEET);
    cui_root_surface entry = {.surface = &f.outgoing,
                              .title = cui_string("Original inspector"),
                              .options = {.width = 200,
                                          .edge = CUI_SHEET_RIGHT,
                                          .sheet_animation_seconds = during_exit ? .2f : 0,
                                          .hide_close = true,
                                          .no_sheet_resize = true,
                                          .on_close = sheet_swap_completed,
                                          .close_user = &f},
                              .content = sheet_swap_old_body,
                              .user = &f};
    const cui_sheet_input_v1 new_input =
        during_exit ? CUI_SHEET_INPUT_NONMODAL_V1 : CUI_SHEET_INPUT_TRAPPED_FOCUS_V1;
    f.incoming = (cui_root_composed_sheet_v2){
        .sheet = {.surface = &f.successor,
                  .title = cui_string("Replacement inspector"),
                  .options = {.height = 160,
                              .edge = CUI_SHEET_BOTTOM,
                              .hide_close = true,
                              .no_sheet_resize = true},
                  .content = sheet_swap_new_body,
                  .user = &f},
        .composition = {.input = new_input, .presentation.insets = {.bottom = 12}}};
    sheet_swap_frame(&f);
    cui_root_composed_sheet_v1 old_v1 = {.sheet = entry, .composition.nonmodal = true};
    cui_root_composed_sheet_v2 old_v2 = {.sheet = entry,
                                         .composition.input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1};
    assert(during_exit ? cui_root_sheet_open_composed_v2(&f.root, ui, &old_v2, SWAP_TRIGGER)
                       : cui_root_sheet_open_composed_v1(&f.root, ui, &old_v1, SWAP_TRIGGER));
    assert(!cui_root_sheet_replace_composed_v2(&f.root, ui, &f.incoming));
    for (unsigned i = 0; i < 4; ++i)
        sheet_swap_frame(&f);
    assert(f.old_frames == 4 && f.new_frames == 0 && f.outgoing.sheet_progress == 1);
    f.attempt_after_sheet_begin = true;
    cui_rect held = cui_bounds(ui, SWAP_ACTION);
    assert(held.w > 0 && held.h > 0);
    float x = held.x + held.w * .5f, y = held.y + held.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    sheet_swap_frame(&f);
    assert(cui_focused(ui) == SWAP_ACTION && f.old_clicks == 0);
    f.attempt_after_sheet_begin = false;

    const cui_surface_result reason = during_exit ? CUI_SURFACE_CANCELLED : CUI_SURFACE_CLOSED;
    cui_surface_request_close(ui, &f.outgoing, CUI_SURFACE_CANCELLED);
    if (during_exit) {
        sheet_swap_frame(&f);
        assert(f.outgoing.sheet_closing && f.close_count == 0 &&
               f.outgoing.sheet_close_result == CUI_SURFACE_CANCELLED);
    }
    const unsigned old_frames = f.old_frames;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
    activate_root_test(ui, SWAP_ACTION);
    activate_root_test(ui, SWAP_BACKGROUND);
    f.replace = true;
    sheet_swap_frame(&f);
    assert(f.old_frames == old_frames && f.new_frames == 1 && f.old_clicks == 0 &&
           f.new_clicks == 0 && f.background_clicks == 1 && f.completed == reason);
    assert(!f.outgoing.pending_close && cui_surface_take_result(&f.outgoing) == reason &&
           cui_surface_take_result(&f.outgoing) == CUI_SURFACE_NONE);
    assert(cui_bounds(ui, f.outgoing.overlay.id).w == 0);
    cui_rect panel = cui_bounds(ui, f.successor.overlay.id);
    assert(panel.y == 248 && panel.h == 160 &&
           cui_semantic_parent(ui, SWAP_ACTION) == cui_surface_part_id(f.successor.overlay.id, 6));
    assert(cui_focused(ui) ==
           (new_input == CUI_SHEET_INPUT_NONMODAL_V1 ? SWAP_TRIGGER : SWAP_ACTION));

    if (new_input == CUI_SHEET_INPUT_NONMODAL_V1)
        assert(cui_queue_accessibility_action(ui, SWAP_ACTION, CUI_ACCESSIBILITY_FOCUS));
    activate_root_test(ui, SWAP_ACTION);
    sheet_swap_frame(&f);
    assert(cui_focused(ui) == SWAP_ACTION && f.new_clicks == 1);
    cui_surface_request_close(ui, &f.successor, CUI_SURFACE_CLOSED);
    sheet_swap_frame(&f);
    assert(cui_focused(ui) == SWAP_TRIGGER && !f.root.sheet.surface && f.close_count == 1);
    cui_root_dispose(&f.root);
    cui_destroy(ui);
}

static const cui_semantic *root_control(cui_context *ui, const char *name) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    size_t length = strlen(name);
    for (size_t i = 0; i < count; i++)
        if (nodes[i].role == CUI_ROLE_BUTTON && nodes[i].name.length == length &&
            !memcmp(nodes[i].name.data, name, length))
            return &nodes[i];
    return NULL;
}
static void render_with_notices(cui_context *ui, cui_root *root, const cui_theme *theme, double now,
                                cui_notification_advance *advance) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_root_render_with_options(
        ui, 500, root, theme, (cui_rect){0, 0, 400, 300}, NULL, plain_content, NULL, now,
        (cui_root_render_options){.responsive_notifications = true,
                                  .notification_advance = advance}));
    cui_end_frame(ui);
    if (cui_last_error(ui) != CUI_OK)
        fprintf(stderr, "Root notification frame at %.3f failed with %d\n", now,
                cui_last_error(ui));
    assert(cui_last_error(ui) == CUI_OK);
}
static void copy_notice_close(void *user, const cui_notification_close_event *event) {
    *(cui_notification_close_event *)user = *event;
}
static void copy_notice_activation(void *user, const cui_notification_activation_event *event) {
    *(cui_notification_activation_event *)user = *event;
}
static void observe_notices(cui_context *ui, cui_root *root, const cui_theme *theme, double now,
                            cui_notification_advance *advance, cui_notification_close_event *out,
                            cui_notification_activation_event *activation) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    uint64_t frame = cui_frame_sequence(ui);
    cui_rect viewport = {0, 0, 400, 300};
    cui_root_render_options options = {.responsive_notifications = true,
                                       .notification_advance = advance};
    cui_notification_close_handler close_handler = {copy_notice_close, out};
    if (activation) {
        assert(cui_root_render_with_notification_events(
            ui, 500, root, theme, viewport, NULL, plain_content, NULL, now, options,
            (cui_notification_handlers){.activation = {copy_notice_activation, activation},
                                        .close = close_handler}));
        assert(activation->metadata.frame_sequence == frame);
    } else
        assert(cui_root_render_observe_notifications(ui, 500, root, theme, viewport, NULL,
                                                     plain_content, NULL, now, options,
                                                     close_handler));
    if (out->metadata.target)
        assert(out->metadata.flags == CUI_COMPONENT_EVENT_HAS_FRAME &&
               out->metadata.frame_sequence == frame);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void count_notice_callback(void *user, cui_notification_id id) {
    assert(id.type == 42 && id.key == 2);
    (*(unsigned *)user)++;
}
static void test_root_responsive_notifications(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 300});
    cui_theme theme = cui_theme_light();
    cui_root root = {0};
    assert(ui && cui_root_init(&root, NULL, 0, NULL, NULL));
    cui_notification_advance advance = {.next_wake_seconds = 999};
    render_with_notices(ui, &root, &theme, 0, &advance);
    assert(advance.next_wake_seconds == 999);

    cui_notification_entry entry;
    cui_notification_state notes;
    cui_notification_settings settings = cui_notification_settings_default();
    settings.reduced_motion = true;
    assert(cui_notification_init(&notes, &entry, 1, settings, (cui_notification_host){0}));
    assert(cui_root_bind_facilities(&root, NULL, 0, &notes));
    unsigned closed = 0;
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){42, 2};
    note.title = cui_string("Workspace changes");
    note.message = cui_string("A new workspace report is ready. Review the report before sharing.");
    note.action_label = cui_string("Review");
    note.autohide = false;
    note.on_close = count_notice_callback;
    note.user = &closed;
    assert(cui_root_notification_push(&root, note, 0));
    render_with_notices(ui, &root, &theme, -1, &advance);
    assert(advance.next_wake_seconds == 999 && notes.count == 1 && closed == 0);
    assert(root_control(ui, "Application") && !root_control(ui, "Close"));
    styled_frame(ui, &root, &theme, 0);
    assert(root_control(ui, "Review") && !root_control(ui, "Close"));

    render_with_notices(ui, &root, &theme, .1, &advance);
    assert(advance.next_wake_seconds > .1 && advance.next_wake_seconds < .5);
    const cui_semantic *close = root_control(ui, "Close");
    assert(close && !close->disabled && !close->tab_stop_disabled && close->bounds.w == 28);
    cui_id close_id = close->id;
    render_with_notices(ui, &root, &theme, .5, &advance);
    assert(advance.presented == 1 && advance.next_wake_seconds == 0);
    float wide_height = entry.bounds.h;

    cui_surface_state sheet;
    cui_surface_init(&sheet, 1004, CUI_SURFACE_SHEET);
    cui_id inner_control = 204;
    assert(
        cui_root_sheet_open(&root, ui,
                            (cui_root_surface){.surface = &sheet,
                                               .options = {.edge = CUI_SHEET_RIGHT, .width = 220},
                                               .content = dialog_content,
                                               .user = &inner_control},
                            1));
    render_with_notices(ui, &root, &theme, .6, &advance);
    render_with_notices(ui, &root, &theme, .7, &advance);
    cui_rect panel = cui_bounds(ui, 1004);
    assert(panel.w == 220 && entry.bounds.x + entry.bounds.w <= panel.x);
    assert(entry.bounds.h > wide_height);
    cui_surface_request_close(ui, &sheet, CUI_SURFACE_CLOSED);
    render_with_notices(ui, &root, &theme, .8, &advance);
    assert(!sheet.overlay.open);
    close = root_control(ui, "Close");
    const cui_semantic *action = root_control(ui, "Review");
    assert(close && close->id == close_id && action);
    assert(action->bounds.x + action->bounds.w <= close->bounds.x ||
           action->bounds.y >= close->bounds.y + close->bounds.h);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = close_id,
                                           .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
    cui_notification_close_event observed = {0};
    cui_notification_activation_event activation = {0};
    observe_notices(ui, &root, &theme, .9, &advance, &observed, &activation);
    assert(!observed.metadata.target);
    assert(activation.kind == CUI_NOTIFICATION_ACTIVATION_CLOSE && activation.trigger == close_id);
    assert(activation.metadata.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(activation.metadata.activation.target == close_id && activation.activation_count == 1);
    assert(notes.count == 1 && entry.phase == CUI_NOTIFICATION_ENDING && !closed);
    assert(advance.next_wake_seconds > .9);
    observe_notices(ui, &root, &theme, 1.2, &advance, &observed, NULL);
    assert(activation.metadata.target == observed.metadata.target);
    assert(observed.id.type == 42 && observed.id.key == 2);
    assert(observed.metadata.kind == CUI_COMPONENT_EVENT_LIFECYCLE);
    assert(cui_notification_part_id(observed.metadata.target, observed.id,
                                    CUI_NOTIFICATION_PART_CLOSE) == close_id);
    assert(observed.cause == CUI_NOTIFICATION_CLOSE_EXPLICIT);
    assert(notes.count == 0 && advance.removed == 1 && closed == 1);
    assert(!root_control(ui, "Close") && advance.next_wake_seconds == 0);
    cui_root_dispose(&root);
    cui_destroy(ui);
}
#endif
int main(void) {
    test_registry_and_base_root();
#ifndef CUI_ROOT_BASE_ONLY
    test_styled_facilities();
    test_root_composed_sheet();
    test_root_trapped_sheet();
    test_sheet_replacement(false);
    test_sheet_replacement(true);
    test_root_responsive_notifications();
#endif
    return 0;
}
