/* SPDX-License-Identifier: MIT */
#include "cui/cui_settings_events.h"
#include <assert.h>
#include <math.h>

enum { GROUPS = 64, ROOT = 49, DESTINATION = 40, RESET_GROUP = GROUPS - 1 };
typedef struct {
    float height;
    unsigned calls;
} group_footer;

typedef struct {
    cui_context *ui;
    cui_settings_virtual *workspace;
    cui_setting_page page;
    cui_settings_page_state page_state;
    cui_settings_state state;
    cui_settings_options options;
    cui_setting_group groups[GROUPS];
    cui_setting_item items[GROUPS];
    bool values[GROUPS];
    group_footer footers[GROUPS];
    cui_settings_dropdown_state dropdown;
    cui_menu_entry entries[2];
    bool checks[2];
    cui_id selected;
    unsigned boolean_changes;
} settings_fixture;

static const cui_choice_item choices[] = {{.id = 901, .label = CUI_STR("One")},
                                          {.id = 902, .label = CUI_STR("Two")}};

static void footer(cui_context *ui, cui_id id, const cui_theme *theme,
                   cui_settings_render_options options, void *user) {
    (void)theme;
    group_footer *state = user;
    state->calls++;
    cui_begin_box(ui, id, (cui_box){.height = state->height + (options.vertical ? 24 : 0)});
    cui_end_box(ui);
}

static void observe_boolean(void *user, const cui_settings_bool_change *change) {
    settings_fixture *test = user;
    assert(change->reason == CUI_SETTINGS_CHANGE_RESET);
    assert(change->group == RESET_GROUP && change->previous && !change->value);
    assert(!test->values[RESET_GROUP]);
    test->boolean_changes++;
}

static void setup(settings_fixture *test, size_t capacity) {
    *test = (settings_fixture){0};
    test->ui = cui_create((cui_config){.width = 920, .height = 600, .max_elements = 4096});
    test->workspace =
        cui_settings_virtual_create((cui_settings_virtual_config){.page_capacity = 1,
                                                                  .groups_per_page = capacity,
                                                                  .estimated_group_height = 96,
                                                                  .overscan = 2});
    assert(test->ui && test->workspace);
    assert(cui_settings_virtual_memory_bytes(test->workspace) > 0);
    assert(cui_settings_state_init(&test->state, &test->page_state, 1, NULL));
    test->page = (cui_setting_page){.title = cui_string("Preferences"),
                                    .default_open = true,
                                    .groups = test->groups,
                                    .count = GROUPS};
    test->options = cui_settings_default();
    test->options.width = 920;
    test->options.height = 410;
    test->options.default_group_selected = true;
    test->options.default_group = DESTINATION;
    for (size_t g = 0; g < GROUPS; g++) {
        test->footers[g].height = 18 + 15 * (g % 3);
        test->items[g] = (cui_setting_item){.title = cui_string("Workspace preference"),
                                            .kind = CUI_SETTING_CHECKBOX,
                                            .boolean = &test->values[g]};
        test->groups[g] = (cui_setting_group){.items = &test->items[g],
                                              .count = 1,
                                              .footer = footer,
                                              .footer_user = &test->footers[g]};
    }
    test->items[DESTINATION].title = cui_string("Match network preference");
    test->items[RESET_GROUP].title = cui_string("Match pinned messages preference");
    test->items[RESET_GROUP].disabled = true;
    test->items[RESET_GROUP].has_default = true;
    test->values[RESET_GROUP] = true;
    assert(cui_settings_dropdown_init(&test->dropdown, 900, test->entries, test->checks, 2));
    test->selected = choices[0].id;
    test->items[0] = (cui_setting_item){.title = cui_string("Startup choice"),
                                        .kind = CUI_SETTING_DROPDOWN,
                                        .choice = &test->selected,
                                        .choices = choices,
                                        .choice_count = 2,
                                        .dropdown_state = &test->dropdown};
}

static void destroy(settings_fixture *test) {
    cui_settings_virtual_destroy(test->workspace);
    cui_destroy(test->ui);
}

static cui_settings_virtual_result frame(settings_fixture *test) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(test->ui, 920, 600, .016f));
    cui_settings_virtual_result result = cui_settings_virtualized(
        test->ui, ROOT, &theme, &test->page, 1, &test->state, test->options, test->workspace,
        (cui_settings_content){0},
        (cui_settings_handler){.on_boolean = observe_boolean, .user = test});
    cui_end_frame(test->ui);
    assert(cui_last_error(test->ui) == CUI_OK && !result.events.result.invalid);
    return result;
}

static void settle(settings_fixture *test) {
    for (size_t pass = 0; pass < 10; pass++) {
        frame(test);
        if (!cui_needs_redraw(test->ui))
            return;
    }
    assert(!"Settings viewport did not settle");
}

static cui_rect bounds(settings_fixture *test, size_t group, unsigned part) {
    return cui_bounds(test->ui, cui_settings_part_id(ROOT, 0, group, 0, part));
}

static void click(settings_fixture *test, cui_rect bounds) {
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    assert(bounds.w > 0 && bounds.h > 0);
    assert(cui_queue_event(test->ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(cui_queue_event(test->ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
}

static void test_virtual_page(void) {
    settings_fixture test;
    setup(&test, GROUPS);
    cui_settings_virtual_result initial = frame(&test);
    assert(initial.virtualized && initial.mounted_groups >= 1 && initial.mounted_groups < 14);
    assert(initial.events.result.visible_groups == GROUPS &&
           initial.events.result.visible_items == GROUPS);
    assert(test.footers[DESTINATION].calls == 1 && test.footers[0].calls == 0);
    assert(!test.state.pending_group_scroll);
    settle(&test);
    assert(test.footers[DESTINATION - 1].calls > 0);
    cui_rect target = bounds(&test, DESTINATION, 20);
    assert(target.h > 0 && fabsf(target.y - test.page_state.viewport.y) < 1);

    float scroll = test.page_state.scroll;
    test.footers[DESTINATION - 1].height += 35;
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - target.y) < 1);
    assert(fabsf(test.page_state.scroll - scroll - 35) < 1);

    test.options.width = 620;
    settle(&test);
    assert(bounds(&test, DESTINATION, 20).h >= target.h + 23 &&
           fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y) < 1);
    cui_settings_virtual_invalidate_page(test.workspace, 0);
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - target.y) < 1);

    cui_rect viewport = test.page_state.viewport;
    float before_wheel = test.page_state.scroll;
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = viewport.x + viewport.w * .5f,
                                                .y = viewport.y + viewport.h * .5f,
                                                .dy = -2}));
    assert(frame(&test).events.result.scrolled);
    assert(test.page_state.scroll > before_wheel);

    click(&test, bounds(&test, 0, 34));
    cui_settings_virtual_result reset = frame(&test);
    assert(reset.events.result.reset && reset.events.boolean_count == 1);
    assert(test.boolean_changes == 1 && test.footers[RESET_GROUP].calls == 0);
    assert(frame(&test).events.boolean_count == 0 && test.boolean_changes == 1);

    test.state.selected_group = 0;
    test.state.pending_group_scroll = true;
    settle(&test);
    assert(test.page_state.scroll == 0 && test.footers[0].calls > 0);
    click(&test, bounds(&test, 0, 24));
    frame(&test);
    assert(test.dropdown.menu.overlay.open);
    test.state.selected_group = DESTINATION;
    test.state.pending_group_scroll = true;
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    settle(&test);
    assert(!test.dropdown.menu.overlay.open && test.selected == choices[0].id);

    test.options.query = cui_string("mAtCh");
    cui_settings_virtual_result filtered = frame(&test);
    assert(filtered.virtualized && filtered.mounted_groups == 2);
    assert(filtered.events.result.visible_groups == 2 && test.state.selected_group == DESTINATION);
    test.options.query = cui_string("No such preference");
    cui_settings_virtual_result empty = frame(&test);
    assert(!empty.virtualized && empty.mounted_groups == 0 &&
           empty.events.result.visible_groups == 0);
    destroy(&test);
}

static void test_capacity_fallback(void) {
    settings_fixture test;
    setup(&test, 1);
    cui_settings_virtual_result result = frame(&test);
    assert(!result.virtualized && result.mounted_groups == GROUPS);
    assert(test.footers[0].calls == 1 && test.footers[RESET_GROUP].calls == 1);
    assert(result.events.result.visible_groups == GROUPS);
    destroy(&test);
}

int main(void) {
    assert(!cui_settings_virtual_create((cui_settings_virtual_config){0}));
    assert(!cui_settings_virtual_create(
        (cui_settings_virtual_config){.page_capacity = 1, .groups_per_page = 257}));
    assert(cui_settings_virtual_memory_bytes(NULL) == 0);
    test_virtual_page();
    test_capacity_fallback();
    return 0;
}
