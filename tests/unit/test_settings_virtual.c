/* SPDX-License-Identifier: MIT */
#include "cui/cui_settings_events.h"
#include <assert.h>
#include <math.h>
#include <string.h>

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
    cui_text_defaults_v2 typography;
    cui_draw_list draw;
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
    if (test->typography.fields) {
        cui_begin_box(test->ui, 1, (cui_box){.width = 920});
        assert(cui_set_text_defaults_v2(test->ui, test->typography));
    }
    cui_settings_virtual_result result = cui_settings_virtualized(
        test->ui, ROOT, &theme, &test->page, 1, &test->state, test->options, test->workspace,
        (cui_settings_content){0},
        (cui_settings_handler){.on_boolean = observe_boolean, .user = test});
    if (test->typography.fields)
        cui_end_box(test->ui);
    test->draw = cui_end_frame(test->ui);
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

static void test_accessibility_reveal_in_workspace(void) {
    settings_fixture test;
    setup(&test, GROUPS);
    for (size_t g = 0; g < GROUPS; ++g)
        test.groups[g].title = cui_string("Preference group");
    settle(&test);
    const cui_id rail = cui_settings_part_id(ROOT, 0, 0, 0, 51);
    const cui_id first = cui_settings_part_id(ROOT, 0, 0, 0, 6);
    const cui_id last = cui_settings_part_id(ROOT, 0, GROUPS - 1, 0, 6);
    cui_focus(test.ui, first);
    settle(&test);
    cui_rect nav = cui_bounds(test.ui, rail);
    assert(cui_focused(test.ui) == first && cui_bounds(test.ui, last).y > nav.y + nav.h);
    assert(cui_queue_accessibility_action(test.ui, last, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    settle(&test);
    cui_rect link = cui_bounds(test.ui, last);
    assert(link.y >= nav.y && link.y + link.h <= nav.y + nav.h + .1f);
    assert(cui_focused(test.ui) == first && test.state.selected_group == DESTINATION);

    const cui_id control = cui_settings_part_id(ROOT, 0, DESTINATION - 1, 0, 24);
    const cui_id unmounted = cui_settings_part_id(ROOT, 0, 0, 0, 24);
    cui_rect viewport = test.page_state.viewport;
    cui_rect before = cui_bounds(test.ui, control);
    assert(before.h > 0 && before.y + before.h < viewport.y);
    assert(!cui_accessibility_action_supported(test.ui, unmounted,
                                               CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(cui_queue_accessibility_action(test.ui, control, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    settle(&test);
    cui_rect after = cui_bounds(test.ui, control);
    assert(after.y > before.y && after.y >= viewport.y - .1f);
    assert(after.y + after.h <= viewport.y + viewport.h + .1f);
    assert(cui_focused(test.ui) == first && test.state.selected_group == DESTINATION &&
           test.boolean_changes == 0 && !test.values[DESTINATION - 1]);
    assert(cui_bounds(test.ui, rail).y == nav.y && cui_bounds(test.ui, last).y == link.y);
    destroy(&test);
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

static size_t styled_lines(settings_fixture *test, const char *paragraph, float size,
                           float first_y) {
    size_t lines = 0;
    size_t length = strlen(paragraph);
    for (size_t i = 0; i < test->draw.count; i++) {
        const cui_draw_command *draw = &test->draw.commands[i];
        cui_str source = draw->text_source.paragraph;
        if (draw->type == CUI_DRAW_TEXT && draw->bounds.x >= test->page_state.viewport.x &&
            draw->bounds.y >= first_y && source.length == length &&
            !memcmp(source.data, paragraph, length)) {
            assert(fabsf(draw->font_size - size) < .01f && fabsf(draw->bounds.h - 34) < .01f);
            assert(draw->text_style.family == 7 && draw->text_style.italic &&
                   draw->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            lines++;
        }
    }
    return lines;
}

static void test_scoped_typography(void) {
    static const char description[] =
        "Review email notifications for every workspace before sharing the report.";
    settings_fixture test;
    setup(&test, GROUPS);
    test.options.height = 550;
    test.footers[DESTINATION].height = 140;
    test.groups[DESTINATION].title = cui_string("Network");
    test.items[DESTINATION].description = cui_string(description);
    test.page.description = cui_string("Workspace preferences");
    settle(&test);

    test.page_state.scroll += 100;
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y + 100) < 1);
    test.typography = (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_ITALIC,
        .font_size = 22,
        .line_height = 34,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD, .italic = true},
    };
    assert(frame(&test).mounted_groups < 12);
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y) < 1);
    cui_rect reset = bounds(&test, 0, 34);
    assert(reset.w > 0 && reset.x + reset.w <= test.state.bounds.w);
    assert(styled_lines(&test, "Network", 22, test.page_state.viewport.y) == 1);
    assert(styled_lines(&test, "Workspace preferences", 19.25f, 0) == 1);
    size_t wide_lines = styled_lines(&test, description, 19.25f, test.page_state.viewport.y);
    assert(wide_lines > 0);

    test.options.width = 295;
    settle(&test);
    assert(styled_lines(&test, description, 19.25f, test.page_state.viewport.y) > wide_lines);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y) < 1);

    test.options.design_size = CUI_DESIGN_MD;
    settle(&test);
    cui_design_metrics medium;
    assert(cui_design_measure(CUI_DESIGN_MD, 1, &medium));
    assert(styled_lines(&test, "Network", medium.font_size, test.page_state.viewport.y) == 1);
    assert(styled_lines(&test, description, medium.font_size * .875f, test.page_state.viewport.y) >
           0);

    test.page_state.scroll += 100;
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y + 100) < 1);
    cui_text_metrics_changed(test.ui);
    settle(&test);
    assert(fabsf(bounds(&test, DESTINATION, 20).y - test.page_state.viewport.y) < 1);
    assert(!test.boolean_changes);
    destroy(&test);
}

static float assert_current_viewport(settings_fixture *test) {
    cui_id owner = cui_settings_part_id(ROOT, 0, 0, 0, 35);
    cui_rect panel = bounds(test, 0, 30);
    cui_rect header = bounds(test, 0, 31);
    cui_rect viewport = test->page_state.viewport;
    cui_rect track = cui_bounds(test->ui, cui_scrollbar_id(owner, true));
    assert(fabsf(viewport.y - header.y - header.h) < .01f);
    assert(fabsf(viewport.h - fmaxf(0, panel.y + panel.h - viewport.y)) < .01f);
    assert(fabsf(track.h - viewport.h) < .01f);
    float maximum = viewport.h > 0 ? fmaxf(0, test->page_state.content.h - viewport.h) : 0;
    assert(fabsf(test->page_state.maximum - maximum) < .01f);
    size_t count;
    const cui_semantic *nodes = cui_semantics(test->ui, &count);
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == owner) {
            assert(fabsf(nodes[i].details.scroll_max_y - maximum) < .01f);
            assert(nodes[i].details.scroll_y == (viewport.h > 0 ? test->page_state.scroll : 0));
            return viewport.h;
        }
    }
    assert(viewport.h == 0);
    return 0;
}

static void test_header_reflow(bool virtualized) {
    settings_fixture test;
    setup(&test, virtualized ? GROUPS : 1);
    group_footer suffix = {.height = 24};
    test.options.default_group_selected = false;
    test.page.no_reset = true;
    test.page.title_suffix = footer;
    test.page.suffix_user = &suffix;
    test.page.description = cui_string("Review email and desktop notifications for every workspace "
                                       "before sharing the weekly report with your colleagues.");
    assert(frame(&test).virtualized == virtualized);
    float wide = assert_current_viewport(&test);
    assert(wide > 200 && suffix.calls == 1);

    test.options.width = 480;
    test.typography =
        (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                               .font_size = 24,
                               .line_height = 32};
    frame(&test);
    float narrow = assert_current_viewport(&test);
    assert(narrow > 0 && wide - narrow >= 32 && suffix.calls == 2);

    cui_rect viewport = test.page_state.viewport;
    assert(cui_queue_event(test.ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                .x = viewport.x + viewport.w * .5f,
                                                .y = viewport.y + viewport.h * .5f,
                                                .dy = -2}));
    assert(frame(&test).events.result.scrolled && test.page_state.scroll > 0);
    assert(assert_current_viewport(&test) == narrow && suffix.calls == 3);

    suffix.height = 400;
    frame(&test);
    assert(assert_current_viewport(&test) == 0 && suffix.calls == 4);

    suffix.height = 24;
    test.options.width = 920;
    test.typography = (cui_text_defaults_v2){0};
    frame(&test);
    assert(assert_current_viewport(&test) == wide && suffix.calls == 5);
    destroy(&test);
}

int main(void) {
    assert(!cui_settings_virtual_create((cui_settings_virtual_config){0}));
    assert(!cui_settings_virtual_create(
        (cui_settings_virtual_config){.page_capacity = 1, .groups_per_page = 257}));
    assert(cui_settings_virtual_memory_bytes(NULL) == 0);
    test_virtual_page();
    test_accessibility_reveal_in_workspace();
    test_capacity_fallback();
    test_scoped_typography();
    test_header_reflow(false);
    test_header_reflow(true);
    return 0;
}
