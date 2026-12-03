/* SPDX-License-Identifier: MIT */
#include "cui/cui_tree.h"
#ifndef CUI_TREE_BASE_ONLY
#include "cui/cui_components.h"
#include "cui/cui_scroll.h"
#include "cui/cui_toolbar.h"
#endif
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static void models(void) {
    cui_tree_model *m = cui_tree_create(10);
    assert(m && cui_tree_memory_bytes(m) > 0);
    cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false},
                             {2, {"Child", 5}, 1, false},
                             {3, {"Leaf", 4}, 2, false},
                             {4, {"Sibling", 7}, 1, false},
                             {5, {"Other", 5}, 0, false}};
    bool expanded[] = {true, true, false, false, false};
    assert(cui_tree_rebuild(m, nodes, expanded, 5) == CUI_TREE_OK &&
           cui_tree_visible_count(m) == 5);
    size_t parent, index;
    assert(cui_tree_parent(m, 2, &parent) && parent == 1 && cui_tree_parent(m, 1, &parent) &&
           parent == 0);
    assert(!cui_tree_parent(m, 0, &parent) && cui_tree_is_branch(m, 0) &&
           !cui_tree_is_branch(m, 2));
    assert(cui_tree_set_expanded(m, 1, false) && cui_tree_visible_count(m) == 2 && !expanded[0]);
    assert(cui_tree_visible_node(m, 1, &index) && index == 4);
    assert(cui_tree_set_expanded(m, 1, true) && cui_tree_visible_count(m) == 5);
    cui_tree_node duplicate[] = {{9, {"a", 1}, 0, false}, {9, {"b", 1}, 0, false}};
    bool flags[] = {true, true};
    assert(cui_tree_rebuild(m, duplicate, flags, 2) == CUI_TREE_DUPLICATE_KEY);
    assert(cui_tree_count(m) == 5 && cui_tree_node_index(m, 3, &index) && index == 2 &&
           cui_tree_visible_count(m) == 5);
    duplicate[1].key = 8;
    duplicate[1].depth = 2;
    assert(cui_tree_rebuild(m, duplicate, flags, 2) == CUI_TREE_INVALID && cui_tree_count(m) == 5);
    assert(cui_tree_rebuild(m, nodes, expanded, 11) == CUI_TREE_CAPACITY);
    cui_tree_view view = cui_tree_viewport(m, 25, 60, 20, 1);
    assert(view.begin == 0 && view.end == 5 && view.scroll == 25 && view.total == 100 &&
           view.before == 0 && view.after == 0);
    view = cui_tree_viewport(m, INFINITY, 0, NAN, SIZE_MAX);
    assert(view.begin == 0 && view.end == 5);
    cui_tree_destroy(m);
    const size_t count = 10000;
    nodes[0].depth = 0;
    m = cui_tree_create(count);
    assert(m);
    cui_tree_node *large = calloc(count, sizeof(*large));
    bool *open = calloc(count, sizeof(*open));
    assert(large && open);
    for (size_t i = 0; i < count; ++i)
        large[i] = (cui_tree_node){.key = i + 1, .label = {"item", 4}};
    assert(cui_tree_rebuild(m, large, open, count) == CUI_TREE_OK);
    view = cui_tree_viewport(m, 160000, 240, 32, 2);
    assert(view.begin == 4998 && view.end == 5010 && view.total == 320000);
    free(large);
    free(open);
    cui_tree_destroy(m);
}
static void variable_row_geometry(void) {
    cui_tree_model *model = cui_tree_create(4);
    assert(model);
    const cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false},
                                   {2, {"Child", 5}, 1, false},
                                   {3, {"Other", 5}, 0, false},
                                   {4, {"Last", 4}, 0, false}};
    bool expanded[] = {true, false, false, false};
    const float heights[] = {0, 51.5f, 10.25f, 0};
    size_t uniform_bytes = cui_tree_memory_bytes(model);
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, heights, 4) == CUI_TREE_OK);
    size_t mixed_bytes = cui_tree_memory_bytes(model);
    assert(mixed_bytes > uniform_bytes);
    float top, height;
    assert(cui_tree_row_metrics(model, 1, 20, &top, &height) && top == 20 && height == 51.5f);
    assert(cui_tree_row_metrics(model, 2, 24, &top, &height) && top == 75.5f && height == 10.25f);
    assert(!cui_tree_row_metrics(model, 4, 20, &top, &height));
    cui_tree_view view = cui_tree_viewport(model, 20, 51.5f, 20, 0);
    assert(view.begin == 1 && view.end == 2 && view.total == 101.75f && view.before == 20 &&
           view.after == 30.25f);
    view = cui_tree_viewport(model, 20, 51.5f, 20, 1);
    assert(view.begin == 0 && view.end == 3 && view.after == 20);
    view = cui_tree_viewport(model, 19.75f, 52, 20, 0);
    assert(view.begin == 0 && view.end == 3);
    view = cui_tree_viewport(model, 200, 40, 24, 0);
    assert(view.total == 109.75f && view.scroll == 69.75f && view.end == 4);
    view = cui_tree_viewport(model, 71.5f, 0, 20, 0);
    assert(view.begin == 2 && view.end == 2);
    view = cui_tree_viewport(model, 71.75f, 0, 20, 0);
    assert(view.begin == 2 && view.end == 3);

    cui_tree_options options = {.height = 40, .row_height = 20};
    cui_tree_state state = {0};
    assert(cui_tree_reveal_item(model, &state, 2, options, CUI_TREE_REVEAL_CENTER, false));
    assert(state.scroll == 25.75f);
    assert(cui_tree_reveal_item(model, &state, 2, options, CUI_TREE_REVEAL_NEAREST, false));
    assert(state.scroll == 25.75f);
    assert(cui_tree_reveal_item(model, &state, 2, options, CUI_TREE_REVEAL_BOTTOM, false));
    assert(state.scroll == 31.5f);
    assert(cui_tree_set_expanded(model, 1, false));
    assert(cui_tree_viewport(model, 0, 40, 20, 0).total == 50.25f);
    assert(cui_tree_set_filter(model, cui_string("child")) == CUI_TREE_OK && !expanded[0]);
    assert(cui_tree_viewport(model, 0, 40, 20, 0).total == 71.5f);
    assert(cui_tree_set_filter(model, (cui_str){0}) == CUI_TREE_OK && !expanded[0]);
    assert(cui_tree_reveal_item(model, &state, 2, options, CUI_TREE_REVEAL_TOP, true));
    assert(expanded[0] && state.scroll == 20);

    float invalid[] = {0, 4, 0, NAN};
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, invalid, 4) == CUI_TREE_INVALID);
    invalid[3] = .5f;
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, invalid, 4) == CUI_TREE_INVALID);
    invalid[3] = 4097;
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, invalid, 4) == CUI_TREE_INVALID);
    assert(cui_tree_row_metrics(model, 1, 20, &top, &height) && top == 20 && height == 51.5f);
    assert(cui_tree_rebuild_rows(model, NULL, NULL, NULL, NULL, 0) == CUI_TREE_OK);
    assert(cui_tree_viewport(model, 100, 40, 20, SIZE_MAX).total == 0);
    assert(cui_tree_rebuild(model, nodes, expanded, 4) == CUI_TREE_OK);
    assert(cui_tree_viewport(model, 0, 40, 20, 0).total == 80);
    assert(cui_tree_memory_bytes(model) == mixed_bytes);
    cui_tree_destroy(model);
}

static void variable_row_viewport_reference(void) {
    enum { ROWS = 128 };
    cui_tree_model *model = cui_tree_create(ROWS);
    assert(model);
    cui_tree_node nodes[ROWS];
    bool expanded[ROWS] = {0};
    float heights[ROWS];
    for (size_t i = 0; i < ROWS; ++i) {
        nodes[i] = (cui_tree_node){.key = i + 1, .label = {"Row", 3}};
        heights[i] = i % 3 ? (float)(1 + i % 17) * 3.25f : 0;
    }
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, heights, ROWS) == CUI_TREE_OK);
    uint32_t random = 20573;
    for (unsigned trial = 0; trial < 512; ++trial) {
        random = random * 1664525u + 1013904223u;
        float fallback = (float)(1 + trial % 13) * 2.25f;
        float span = (float)(trial % 29) * 7.75f;
        float offsets[ROWS + 1] = {0};
        for (size_t i = 0; i < ROWS; ++i)
            offsets[i + 1] = offsets[i] + (heights[i] ? heights[i] : fallback);
        float scroll =
            fminf(fmaxf(0, (float)(random % 13123u) / 4 - 120), fmaxf(0, offsets[ROWS] - span));
        size_t first = 0, end = 0;
        while (first < ROWS && offsets[first + 1] <= scroll)
            first++;
        while (end < ROWS && offsets[end] < scroll + span)
            end++;
        size_t overscan = trial % 6;
        size_t begin = first > overscan ? first - overscan : 0;
        end = end + overscan > ROWS ? ROWS : end + overscan;
        cui_tree_view view = cui_tree_viewport(model, scroll, span, fallback, overscan);
        assert(view.begin == begin && view.end == end && view.before == offsets[begin] &&
               view.after == offsets[ROWS] - offsets[end] && view.total == offsets[ROWS]);
    }
    cui_tree_destroy(model);
}

static void random_models(void) {
    const size_t count = 128;
    cui_tree_node nodes[128];
    bool expanded[128];
    uint32_t random = 173;
    unsigned depth = 0;
    for (size_t i = 0; i < count; ++i) {
        random = random * 1664525u + 1013904223u;
        depth = i ? (unsigned)(random % (depth < 6 ? depth + 2 : 7)) : 0;
        nodes[i] = (cui_tree_node){.key = i + 1, .depth = depth, .label = {"Node", 4}};
        expanded[i] = (random & 8) != 0;
    }
    cui_tree_model *model = cui_tree_create(count);
    assert(model);
    for (unsigned trial = 0; trial < 1000; ++trial) {
        random = random * 1664525u + 1013904223u;
        expanded[random % count] = !expanded[random % count];
        assert(cui_tree_rebuild(model, nodes, expanded, count) == CUI_TREE_OK);
        size_t visible = 0;
        for (size_t i = 0; i < count; ++i) {
            bool shown = true;
            unsigned ancestor_depth = nodes[i].depth;
            for (size_t j = i; j > 0 && ancestor_depth;) {
                --j;
                if (nodes[j].depth < ancestor_depth) {
                    if (!expanded[j])
                        shown = false;
                    ancestor_depth = nodes[j].depth;
                }
            }
            if (shown) {
                size_t actual;
                assert(cui_tree_visible_node(model, visible++, &actual) && actual == i);
            }
            size_t index;
            assert(cui_tree_node_index(model, nodes[i].key, &index) && index == i);
        }
        assert(visible == cui_tree_visible_count(model));
    }
    cui_tree_destroy(model);
}
static void key(cui_context *ui, cui_key code) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = code}));
}
static void click(cui_context *ui, cui_rect bounds) {
    assert(bounds.w > 0 && bounds.h > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = bounds.x + bounds.w / 2,
                                           .y = bounds.y + bounds.h / 2}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = bounds.x + bounds.w / 2,
                                           .y = bounds.y + bounds.h / 2}));
}
static cui_tree_result scene(cui_context *ui, const cui_theme *theme, cui_tree_model *model,
                             cui_tree_state *state, cui_id *selected, cui_tree_options options) {
    assert(cui_begin_frame(ui, 700, 500, .016f));
#ifdef CUI_TREE_BASE_ONLY
    (void)theme;
    cui_tree_result result = cui_base_tree(ui, 10, model, state, selected, options);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        cui_begin_box(ui, sem[i].id, (cui_box){.width = 200, .height = 24});
        cui_end_box(ui);
    }
    assert(cui_end_frame(ui).count == 0);
#else
    cui_tree_result result = cui_tree(ui, 10, theme, model, state, selected, options);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count);
#endif
    assert(cui_last_error(ui) == CUI_OK && result.error == CUI_TREE_OK);
    return result;
}

static const cui_semantic *tree_semantic(cui_context *ui, cui_id id) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == id)
            return &semantics[i];
    return NULL;
}

static void programmatic_reveal(void) {
    const cui_tree_node nodes[] = {
        {.key = 1, .label = CUI_STR("Start")},
        {.key = 2, .label = CUI_STR("Documents")},
        {.key = 3, .label = CUI_STR("Reports"), .depth = 1},
        {.key = 4, .label = CUI_STR("Target"), .depth = 2, .disabled = true},
        {.key = 5, .label = CUI_STR("Article")},
        {.key = 6, .label = CUI_STR("Notes")},
        {.key = 7, .label = CUI_STR("Images")},
        {.key = 8, .label = CUI_STR("Assets")},
        {.key = 9, .label = CUI_STR("End")},
    };
    bool expanded[9] = {0};
    cui_tree_model *model = cui_tree_create(9);
    assert(model && cui_tree_rebuild(model, nodes, expanded, 9) == CUI_TREE_OK);
    const size_t bytes = cui_tree_memory_bytes(model);
    cui_tree_options options = {.width = 240, .height = 62.5f, .row_height = 25.5f};
    cui_tree_state state = {.cursor = 1, .search = "S", .search_length = 1, .scroll = 12};
    assert(!cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_CENTER, false));
    assert(!cui_tree_reveal_item(model, &state, 99, options, CUI_TREE_REVEAL_CENTER, true));
    assert(!cui_tree_reveal_item(model, &state, 4, options, (cui_tree_reveal_alignment)99, true));
    assert(state.scroll == 12 && !expanded[1] && !expanded[2]);
    assert(cui_tree_set_filter(model, cui_string("Notes")) == CUI_TREE_OK);
    assert(!cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_CENTER, true));
    assert(state.scroll == 12 && !expanded[1] && !expanded[2]);

    assert(cui_tree_set_filter(model, cui_string("Target")) == CUI_TREE_OK);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_TOP, true));
    assert(state.scroll == 14 && !expanded[1] && !expanded[2]);
    assert(cui_tree_set_filter(model, cui_string("Documents")) == CUI_TREE_OK);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_TOP, true));
    assert(state.scroll == 14 && !expanded[1] && expanded[2]);
    assert(cui_tree_set_filter(model, (cui_str){0}) == CUI_TREE_OK);
    assert(cui_tree_set_expanded(model, 3, false));

    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_CENTER, true));
    assert(state.scroll == 58 && expanded[1] && expanded[2] && !expanded[3]);
    assert(state.cursor == 1 && state.search_length == 1 && state.search[0] == 'S');
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_NEAREST, false));
    assert(state.scroll == 58);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_TOP, false));
    assert(state.scroll == 76.5f);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_BOTTOM, false));
    assert(state.scroll == 39.5f);
    assert(cui_tree_reveal_item(model, &state, 1, options, CUI_TREE_REVEAL_BOTTOM, false));
    assert(state.scroll == 0);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_NEAREST, false));
    assert(state.scroll == 39.5f);
    assert(cui_tree_reveal_item(model, &state, 9, options, CUI_TREE_REVEAL_TOP, false));
    assert(state.scroll == 167);
    assert(cui_tree_reveal_item(model, &state, 4, options, CUI_TREE_REVEAL_NEAREST, false));
    assert(state.scroll == 76.5f);

    cui_tree_options narrow = options;
    narrow.height = 10;
    state.scroll = 80;
    assert(cui_tree_reveal_item(model, &state, 4, narrow, CUI_TREE_REVEAL_NEAREST, false));
    assert(state.scroll == 80);
    assert(
        cui_tree_reveal_item(model, &state, 4, (cui_tree_options){0}, CUI_TREE_REVEAL_TOP, false));
    assert(state.scroll == 48);
    assert(cui_tree_memory_bytes(model) == bytes);

    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    cui_theme theme = {0};
#ifndef CUI_TREE_BASE_ONLY
    theme = cui_theme_light();
#endif
    cui_id selected = 1;
    assert(cui_tree_reveal_item(model, &state, 1, options, CUI_TREE_REVEAL_NEAREST, false));
    scene(ui, &theme, model, &state, &selected, options);
    assert(tree_semantic(ui, cui_tree_row_id(10, 1)) && !tree_semantic(ui, cui_tree_row_id(10, 9)));
    cui_id focused = cui_tree_row_id(10, 1);
    cui_focus(ui, focused);
    assert(cui_tree_reveal_item(model, &state, 2, options, CUI_TREE_REVEAL_NEAREST, false));
    scene(ui, &theme, model, &state, &selected, options);
    assert(cui_focused(ui) == focused);
    assert(cui_tree_reveal_item(model, &state, 9, options, CUI_TREE_REVEAL_BOTTOM, false));
    assert(cui_focused(ui) == focused);
    cui_tree_result result = scene(ui, &theme, model, &state, &selected, options);
    assert(tree_semantic(ui, cui_tree_row_id(10, 9)) && !tree_semantic(ui, cui_tree_row_id(10, 1)));
    assert(!result.selection_changed && !result.expansion_changed && !result.activated &&
           selected == 1 && cui_focused(ui) == 0);
    cui_destroy(ui);
    cui_tree_destroy(model);
}

static void lazy_branches(void) {
    const cui_tree_node initial[] = {
        {.key = 1, .label = CUI_STR("Folder")},
        {.key = 2, .label = CUI_STR("Disabled folder"), .disabled = true},
        {.key = 3, .label = CUI_STR("Sibling")},
    };
    const cui_tree_branch_state unloaded[3] = {CUI_TREE_BRANCH_UNLOADED, CUI_TREE_BRANCH_UNLOADED};
    const cui_tree_branch_state loading[3] = {CUI_TREE_BRANCH_LOADING, CUI_TREE_BRANCH_UNLOADED};
    const cui_tree_branch_state invalid[3] = {CUI_TREE_BRANCH_AUTO, (cui_tree_branch_state)99};
    bool expanded[3] = {0};
    cui_tree_model *model = cui_tree_create(4);
    assert(model);
    size_t bytes = cui_tree_memory_bytes(model);
    assert(cui_tree_rebuild_branches(model, initial, expanded, unloaded, 3) == CUI_TREE_OK);
    assert(cui_tree_is_branch(model, 0) && cui_tree_is_branch(model, 1) &&
           !cui_tree_is_branch(model, 2));
    assert(cui_tree_branch_state_at(model, 3) == CUI_TREE_BRANCH_AUTO);

    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    cui_theme theme = {0};
#ifndef CUI_TREE_BASE_ONLY
    theme = cui_theme_light();
#endif
    cui_tree_state state = {0};
    cui_id selected = 1, folder = cui_tree_row_id(10, 1), toggle = cui_tree_toggle_id(10, 1);
    cui_id disabled_toggle = cui_tree_toggle_id(10, 2), child = cui_tree_row_id(10, 4);
    cui_tree_options options = {.height = 240, .row_height = 32, .dt = .016f};
    scene(ui, &theme, model, &state, &selected, options);
    assert(tree_semantic(ui, folder) && tree_semantic(ui, toggle));
    assert(!tree_semantic(ui, folder)->details.expanded &&
           !tree_semantic(ui, folder)->details.busy);
    assert(!cui_accessibility_action_supported(ui, disabled_toggle, CUI_ACCESSIBILITY_ACTIVATE));
    click(ui, cui_bounds(ui, disabled_toggle));
    assert(!scene(ui, &theme, model, &state, &selected, options).expansion_changed && !expanded[1]);

    cui_focus(ui, folder);
    key(ui, CUI_KEY_RIGHT);
    key(ui, CUI_KEY_RIGHT);
    assert(scene(ui, &theme, model, &state, &selected, options).expansion_changed);
    assert(expanded[0] && selected == 1 && state.cursor == 1 && cui_tree_visible_count(model) == 3);
    assert(cui_tree_branch_state_at(model, 0) == CUI_TREE_BRANCH_UNLOADED);
    assert(cui_tree_rebuild_branches(model, initial, expanded, loading, 3) == CUI_TREE_OK);
    assert(cui_tree_rebuild_branches(model, initial, expanded, invalid, 3) == CUI_TREE_INVALID);
    scene(ui, &theme, model, &state, &selected, options);
    assert(tree_semantic(ui, folder)->details.expanded && tree_semantic(ui, folder)->details.busy);
    assert(!tree_semantic(ui, child) && cui_focused(ui) == folder);

    assert(cui_queue_accessibility_action(ui, toggle, CUI_ACCESSIBILITY_ACTIVATE));
    assert(scene(ui, &theme, model, &state, &selected, options).expansion_changed && !expanded[0]);
    assert(!tree_semantic(ui, folder)->details.expanded &&
           !tree_semantic(ui, folder)->details.busy);
    assert(cui_tree_branch_state_at(model, 0) == CUI_TREE_BRANCH_LOADING);

    const cui_tree_node loaded[] = {
        {.key = 1, .label = CUI_STR("Folder")},
        {.key = 4, .label = CUI_STR("Notes"), .depth = 1},
        {.key = 2, .label = CUI_STR("Disabled folder"), .disabled = true},
        {.key = 3, .label = CUI_STR("Sibling")},
    };
    bool loaded_expanded[4] = {true};
    assert(cui_tree_rebuild(model, loaded, loaded_expanded, 4) == CUI_TREE_OK);
    scene(ui, &theme, model, &state, &selected, options);
    assert(cui_tree_is_branch(model, 0) && !cui_tree_is_branch(model, 2));
    assert(tree_semantic(ui, child)->details.parent == folder &&
           !tree_semantic(ui, folder)->details.busy);
    assert(cui_focused(ui) == folder && selected == 1);
    key(ui, CUI_KEY_RIGHT);
    assert(scene(ui, &theme, model, &state, &selected, options).selection_changed && selected == 4);

    /* A successful empty result clears the hint and removes an obsolete toggle. */
    assert(cui_tree_rebuild(model, initial, expanded, 3) == CUI_TREE_OK);
    scene(ui, &theme, model, &state, &selected, options);
    assert(!cui_tree_is_branch(model, 0) && !tree_semantic(ui, toggle));
    assert(cui_tree_memory_bytes(model) == bytes);
    cui_destroy(ui);
    cui_tree_destroy(model);
}

static void filter_labels(void) {
    const cui_tree_node nodes[] = {
        {.key = 1, .label = CUI_STR("Workspace")},
        {.key = 2, .label = CUI_STR("docs"), .depth = 1},
        {.key = 3, .label = CUI_STR("Guide"), .depth = 2},
        {.key = 4, .label = CUI_STR("Drafts"), .depth = 2},
        {.key = 5, .label = CUI_STR(u8"\u00c9bauche.md"), .depth = 3},
        {.key = 6, .label = CUI_STR("Other.md"), .depth = 2},
        {.key = 7, .label = CUI_STR(u8"\u00c9bauche index"), .disabled = true},
    };
    bool expanded[7] = {true};
    cui_tree_model *m = cui_tree_create(7);
    assert(m && cui_tree_rebuild(m, nodes, expanded, 7) == CUI_TREE_OK);
    size_t bytes = cui_tree_memory_bytes(m);
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    cui_theme theme = {0};
#ifndef CUI_TREE_BASE_ONLY
    theme = cui_theme_light();
#endif
    cui_tree_state state = {0};
    cui_tree_options options = {.height = 240, .row_height = 32, .dt = .016f};
    cui_id selected = 7, docs = cui_tree_row_id(10, 2), drafts = cui_tree_row_id(10, 4);
    cui_id docs_toggle = cui_tree_toggle_id(10, 2), draft = cui_tree_row_id(10, 5);
    scene(ui, &theme, m, &state, &selected, options);
    assert(cui_tree_visible_count(m) == 3 && tree_semantic(ui, docs_toggle));
    assert(cui_queue_accessibility_action(ui, docs_toggle, CUI_ACCESSIBILITY_ACTIVATE));

    char query[] = u8"\u00e9BAUCH";
    assert(cui_tree_set_filter(m, (cui_str){query, sizeof query - 1}) == CUI_TREE_OK);
    memset(query, 'x', sizeof query); /* A rebuild must read the retained copy. */
    assert(cui_tree_rebuild(m, nodes, expanded, 7) == CUI_TREE_OK);
    const size_t visible[] = {0, 1, 3, 4, 6};
    assert(cui_tree_visible_count(m) == sizeof visible / sizeof *visible);
    for (size_t i = 0; i < sizeof visible / sizeof *visible; ++i) {
        size_t node;
        assert(cui_tree_visible_node(m, i, &node) && node == visible[i]);
    }
    assert(cui_tree_count(m) == 7 && cui_tree_effectively_expanded(m, 1) &&
           !cui_tree_expanded(m, 1) && !cui_tree_has_toggle(m, 1));
    assert(cui_tree_set_filter(m, (cui_str){"\xc3", 1}) == CUI_TREE_INVALID);
    char too_long[CUI_TREE_FILTER_MAX_BYTES + 1] = {0};
    assert(cui_tree_set_filter(m, (cui_str){too_long, sizeof too_long}) == CUI_TREE_CAPACITY);
    assert(!scene(ui, &theme, m, &state, &selected, options).expansion_changed);
    assert(selected == 7 && !expanded[1]);
    const cui_semantic *branch = tree_semantic(ui, docs);
    assert(branch && branch->details.expanded && !tree_semantic(ui, docs_toggle));
    const cui_semantic *sem = tree_semantic(ui, drafts);
    assert(sem && sem->details.parent == docs && sem->details.pos_in_set == 1 &&
           sem->details.set_size == 1);
    size_t semantic_count;
    const cui_semantic *snapshot = cui_semantics(ui, &semantic_count);
    const cui_semantic *leaf = tree_semantic(ui, draft);
    assert(leaf);
    assert(cui_semantic_expandable_v1(ui, (size_t)(branch - snapshot)));
    assert(cui_semantic_expandable_v1(ui, (size_t)(sem - snapshot)));
    assert(!cui_semantic_expandable_v1(ui, (size_t)(leaf - snapshot)));
    assert(!cui_accessibility_action_supported(ui, cui_tree_row_id(10, 7),
                                               CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(ui, docs, CUI_ACCESSIBILITY_FOCUS));
    scene(ui, &theme, m, &state, &selected, options);
    key(ui, CUI_KEY_RIGHT);
    key(ui, CUI_KEY_RIGHT);
    cui_tree_result input = scene(ui, &theme, m, &state, &selected, options);
    assert(input.selection_changed && !input.expansion_changed && selected == 5 &&
           cui_focused(ui) == draft);
    key(ui, CUI_KEY_LEFT);
    key(ui, CUI_KEY_LEFT);
    input = scene(ui, &theme, m, &state, &selected, options);
    assert(input.selection_changed && !input.expansion_changed && selected == 2 && !expanded[3]);

    assert(cui_tree_set_filter(m, (cui_str)CUI_STR("DOCS")) == CUI_TREE_OK);
    assert(cui_tree_visible_count(m) == 5 && cui_tree_has_toggle(m, 3));
    assert(cui_tree_set_expanded(m, 4, true) && cui_tree_visible_count(m) == 6);
    assert(cui_tree_set_filter(m, (cui_str)CUI_STR("no match")) == CUI_TREE_OK);
    assert(cui_tree_visible_count(m) == 0);
    assert(!scene(ui, &theme, m, &state, &selected, options).selection_changed && selected == 2);
    assert(cui_tree_set_filter(m, (cui_str){0}) == CUI_TREE_OK);
    assert(cui_tree_visible_count(m) == 3 && cui_tree_has_toggle(m, 1) &&
           !cui_tree_effectively_expanded(m, 1) && expanded[3]);

    /* Filtering while lazy data is absent reevaluates when the snapshot grows. */
    const cui_tree_branch_state pending[] = {CUI_TREE_BRANCH_LOADING};
    assert(cui_tree_set_filter(m, (cui_str)CUI_STR("guide")) == CUI_TREE_OK);
    assert(cui_tree_rebuild_branches(m, nodes, expanded, pending, 1) == CUI_TREE_OK);
    assert(cui_tree_visible_count(m) == 0 && cui_tree_has_toggle(m, 0));
    assert(cui_tree_rebuild(m, nodes, expanded, 7) == CUI_TREE_OK);
    assert(cui_tree_visible_count(m) == 3 && !expanded[1]);
    assert(cui_tree_memory_bytes(m) == bytes);
    cui_destroy(ui);
    cui_tree_destroy(m);
}

static void events(void) {
#ifdef CUI_TREE_BASE_ONLY
    cui_theme themes[4] = {0};
#else
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
#endif
    for (unsigned i = 0; i < 4; ++i) {
        cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false},  {2, {"Branch", 6}, 1, false},
                                 {3, {"Child", 5}, 2, false}, {4, {"Disabled", 8}, 1, true},
                                 {5, {"Beta", 4}, 1, false},  {6, {"Zulu", 4}, 0, false}};
        bool expanded[] = {true, false, false, false, false, false};
        cui_id selected = 1;
        cui_tree_model *model = cui_tree_create(16);
        assert(model && cui_tree_rebuild(model, nodes, expanded, 6) == CUI_TREE_OK);
        cui_tree_state state = {0};
        cui_tree_options options = {.height = 240, .row_height = 32, .dt = .016f};
        cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
        assert(ui);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(state.cursor == 1);
        cui_focus(ui, cui_tree_row_id(10, 1));
        key(ui, CUI_KEY_DOWN);
        key(ui, CUI_KEY_DOWN);
        assert(scene(ui, &themes[i], model, &state, &selected, options).selection_changed &&
               selected == 5 && state.cursor == 5);
        key(ui, CUI_KEY_HOME);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 1);
        key(ui, CUI_KEY_RIGHT);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 2);
        key(ui, CUI_KEY_RIGHT);
        assert(scene(ui, &themes[i], model, &state, &selected, options).expansion_changed &&
               expanded[1]);
        key(ui, CUI_KEY_RIGHT);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 3);
        key(ui, CUI_KEY_LEFT);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 2);
        key(ui, CUI_KEY_LEFT);
        assert(scene(ui, &themes[i], model, &state, &selected, options).expansion_changed &&
               !expanded[1]);
        click(ui, cui_bounds(ui, cui_tree_toggle_id(10, 2)));
        assert(scene(ui, &themes[i], model, &state, &selected, options).expansion_changed &&
               expanded[1] && cui_focused(ui) == cui_tree_row_id(10, 2));
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "b"});
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 5);
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "b"});
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 2);
        options.dt = 1;
        scene(ui, &themes[i], model, &state, &selected, options);
        options.dt = .016f;
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"});
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 6);
        key(ui, CUI_KEY_ENTER);
        assert(scene(ui, &themes[i], model, &state, &selected, options).activated == 6);
        options.manual_selection = true;
        key(ui, CUI_KEY_UP);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 6 && state.cursor == 5);
        options.disabled = true;
        key(ui, CUI_KEY_HOME);
        scene(ui, &themes[i], model, &state, &selected, options);
        assert(selected == 6);
        options.disabled = false;
        scene(ui, &themes[i], model, &state, &selected, options);
        size_t n;
        const cui_semantic *sem = cui_semantics(ui, &n);
        bool hierarchy = false, disabled = false;
        for (size_t j = 0; j < n; ++j) {
            if (sem[j].id == cui_tree_row_id(10, 3))
                hierarchy = sem[j].details.parent == cui_tree_row_id(10, 2) &&
                            sem[j].role == CUI_ROLE_TREEITEM && sem[j].details.level == 3 &&
                            sem[j].details.pos_in_set == 1 && sem[j].details.set_size == 1;
            if (sem[j].id == cui_tree_row_id(10, 4))
                disabled = sem[j].disabled && sem[j].details.level == 2 &&
                           sem[j].details.pos_in_set == 2 && sem[j].details.set_size == 3;
        }
        assert(hierarchy && disabled);
        cui_destroy(ui);
        cui_tree_destroy(model);
    }
}
static void disabled_hierarchy(void) {
    cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false},
                             {2, {"Blocked", 7}, 1, true},
                             {3, {"Grandchild", 10}, 2, false},
                             {4, {"Enabled", 7}, 1, false}};
    bool expanded[] = {true, true, false, false};
    cui_tree_model *model = cui_tree_create(4);
    assert(model && cui_tree_rebuild(model, nodes, expanded, 4) == CUI_TREE_OK);
#ifdef CUI_TREE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    cui_tree_state state = {0};
    cui_id selected = 1;
    cui_tree_options options = {.height = 240, .row_height = 32};
    scene(ui, &theme, model, &state, &selected, options);
    cui_focus(ui, cui_tree_row_id(10, 1));
    key(ui, CUI_KEY_RIGHT);
    scene(ui, &theme, model, &state, &selected, options);
    assert(selected == 4);
    cui_focus(ui, cui_tree_row_id(10, 3));
    state.cursor = 3;
    selected = 3;
    key(ui, CUI_KEY_LEFT);
    scene(ui, &theme, model, &state, &selected, options);
    assert(selected == 1);
    cui_destroy(ui);
    cui_tree_destroy(model);
}
static void virtualization(void) {
    size_t count = 10000;
    cui_tree_model *model = cui_tree_create(count);
    assert(model);
    cui_tree_node *nodes = calloc(count, sizeof(*nodes));
    bool *expanded = calloc(count, sizeof(*expanded));
    assert(nodes && expanded);
    for (size_t i = 0; i < count; ++i)
        nodes[i] = (cui_tree_node){.key = i + 1, .label = {"Item", 4}};
    assert(cui_tree_rebuild(model, nodes, expanded, count) == CUI_TREE_OK);
    cui_tree_state state = {.scroll = 160000};
    cui_id selected = 0;
#ifdef CUI_TREE_BASE_ONLY
    cui_theme theme = {0};
#else
    cui_theme theme = cui_theme_light();
#endif
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(ui);
    state.scroll = 160005;
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 13 && sem[1].id == cui_tree_row_id(10, 4999));
    assert(sem[1].details.level == 1 && sem[1].details.pos_in_set == 4999 &&
           sem[1].details.set_size == 10000);
    assert(sem[0].details.scrollable && sem[0].details.scroll_max_y == 319760);
#ifndef CUI_TREE_BASE_ONLY
    assert(cui_bounds(ui, cui_tree_row_id(10, 5001)).y == -5);
    click(ui, cui_bounds(ui, cui_tree_row_id(10, 4999)));
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    assert(selected == 0);
    click(ui, cui_bounds(ui, cui_tree_row_id(10, 5010)));
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    assert(selected == 0);
    cui_focus(ui, cui_tree_row_id(10, 5001));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 10, .y = 100}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL, .x = 10, .y = 100, .dy = -1}));
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    assert(state.scroll == 160037);
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    assert(state.scroll == 160037);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 10, .y = 100, .dy = -3.5f, .scroll_precise = true}));
    scene(ui, &theme, model, &state, &selected,
          (cui_tree_options){.height = 240, .row_height = 32, .overscan = 2});
    assert(state.scroll == 160040.5f);
#endif
    cui_destroy(ui);
    cui_tree_destroy(model);
    free(nodes);
    free(expanded);
}
#ifndef CUI_TREE_BASE_ONLY
static void reveal_mounted_tree_items(void) {
    const cui_tree_node nodes[] = {
        {.key = 1, .label = CUI_STR("Selected")},
        {.key = 2, .label = CUI_STR("Disabled"), .disabled = true},
        {.key = 3, .label = CUI_STR("Before")},
        {.key = 4, .label = CUI_STR("Folder")},
        {.key = 5, .label = CUI_STR("Child"), .depth = 1},
        {.key = 6, .label = CUI_STR("After")},
        {.key = 7, .label = CUI_STR("Unmounted")},
        {.key = 8, .label = CUI_STR("Last")},
    };
    const float heights[] = {0, 20, 28, 36, 0, 0, 0, 0};
    bool expanded[8] = {0};
    cui_tree_model *model = cui_tree_create(8);
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    assert(model && ui);
    assert(cui_tree_rebuild_rows(model, nodes, expanded, NULL, heights, 8) == CUI_TREE_OK);
    cui_theme theme = cui_theme_light();
    const cui_scrollbar_style skin = {.visibility = CUI_SCROLLBAR_HIDDEN};
    cui_tree_options options = {
        .height = 72, .row_height = 24, .overscan = 2, .scrollbar_style = &skin};
    cui_tree_state state = {0};
    cui_id selected = 1;
    const cui_id focused = cui_tree_row_id(10, 1);
    const cui_id row = cui_tree_row_id(10, 4);
    const cui_id toggle = cui_tree_toggle_id(10, 4);
    const cui_id child = cui_tree_row_id(10, 5);
    const cui_accessibility_action action = CUI_ACCESSIBILITY_SCROLL_INTO_VIEW;
    scene(ui, &theme, model, &state, &selected, options);
    cui_focus(ui, focused);
    assert(cui_bounds(ui, row).y == options.height);
    assert(cui_accessibility_action_supported(ui, row, action));
    assert(cui_accessibility_action_supported(ui, toggle, action));
    assert(!cui_accessibility_action_supported(ui, cui_tree_row_id(10, 2), action));
    assert(!cui_accessibility_action_supported(ui, cui_tree_row_id(10, 7), action));
    assert(!cui_accessibility_action_supported(ui, child, action));

    assert(cui_queue_accessibility_action(ui, row, action));
    scene(ui, &theme, model, &state, &selected, options);
    assert(cui_event_consumed(ui, 0) && cui_event_target(ui, 0) == row);
    assert(state.scroll == 0 && cui_get_redraw_schedule(ui).immediate);
    cui_tree_result result = scene(ui, &theme, model, &state, &selected, options);
    assert(!result.selection_changed && !result.expansion_changed && !result.activated);
    assert(state.scroll == 36 && tree_semantic(ui, 10)->details.scroll_y == 36);
    assert(state.cursor == 1 && selected == 1 && cui_focused(ui) == focused);
    assert(cui_bounds(ui, row).y + cui_bounds(ui, row).h == options.height);

    assert(cui_queue_accessibility_scroll_into_view_v1(ui, toggle,
                                                       CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE));
    scene(ui, &theme, model, &state, &selected, options);
    scene(ui, &theme, model, &state, &selected, options);
    const cui_rect caret = cui_bounds(ui, toggle);
    assert(state.scroll == 32 && caret.y + caret.h == options.height && !expanded[3]);
    assert(cui_queue_accessibility_scroll_into_view_v1(ui, focused,
                                                       CUI_ACCESSIBILITY_SCROLL_TOP_EDGE));
    scene(ui, &theme, model, &state, &selected, options);
    state.scroll = 42;
    scene(ui, &theme, model, &state, &selected, options);
    assert(state.scroll == 42 && cui_focused(ui) == focused);

    state.scroll = 0;
    assert(cui_tree_set_expanded(model, 4, true));
    scene(ui, &theme, model, &state, &selected, options);
    assert(cui_queue_accessibility_action(ui, child, action));
    assert(cui_tree_set_expanded(model, 4, false));
    scene(ui, &theme, model, &state, &selected, options);
    assert(cui_event_consumed(ui, 0) && !cui_event_target(ui, 0));
    scene(ui, &theme, model, &state, &selected, options);
    assert(state.scroll == 0 && selected == 1 && state.cursor == 1);

    assert(cui_queue_accessibility_action(ui, row, action));
    scene(ui, &theme, model, &state, &selected, options);
    options.disabled = true;
    scene(ui, &theme, model, &state, &selected, options);
    options.disabled = false;
    scene(ui, &theme, model, &state, &selected, options);
    assert(state.scroll == 0);
    cui_destroy(ui);
    cui_tree_destroy(model);
}

static void tree_toolbar_artwork(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 200});
    cui_tree_model *model = cui_tree_create(4);
    cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false}, {2, {"Child", 5}, 1, false}};
    bool expanded[] = {false, false};
    cui_id selected = 1;
    cui_tree_state state = {0};
    cui_theme t = cui_theme_light();
    unsigned char previous[20 * 20 * 4];
    size_t length = 0;
    assert(ui && model && cui_tree_rebuild(model, nodes, expanded, 2) == CUI_TREE_OK);
    for (unsigned phase = 0; phase < 3; phase++) {
        if (phase) {
            cui_focus(ui, cui_tree_row_id(10, 1));
            key(ui, CUI_KEY_RIGHT);
        }
        assert(cui_begin_frame(ui, 500, 200, .016f));
        if (phase == 2)
            assert(cui_consume_event(ui, 0));
        assert(cui_base_toolbar_begin(ui, 9000, cui_string("Commands"), (cui_box){.row = true}));
        cui_tree(ui, 10, &t, model, &state, &selected,
                 (cui_tree_options){.width = 240, .height = 120, .row_height = 32});
        cui_button(ui, 9001, &t, cui_string("Other"), false);
        cui_base_toolbar_end(ui, 9000, false);
        cui_draw_list draw = cui_end_frame(ui);
        unsigned images = 0;
        for (size_t i = 0; i < draw.count; i++)
            if (draw.commands[i].type == CUI_DRAW_IMAGE) {
                cui_bitmap b = draw.commands[i].bitmap.bitmap;
                images++;
                size_t bytes = b.height * b.stride;
                assert(bytes <= sizeof(previous));
                if (!phase) {
                    length = bytes;
                    memcpy(previous, b.pixels, bytes);
                }
                if (phase == 1)
                    assert(bytes != length || memcmp(previous, b.pixels, length));
            }
        assert(images == 1 && cui_last_error(ui) == CUI_OK);
        if (phase)
            assert(cui_event_consumed(ui, 0) && cui_focused(ui) == cui_tree_row_id(10, 1));
        if (phase == 1)
            assert(expanded[0]);
        if (phase == 2)
            assert(selected == 1);
    }
    cui_destroy(ui);
    cui_tree_destroy(model);
}
static void tree_fits_definite_column(void) {
    const char filename[] = "Long file names stay on a single clipped line.txt";
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 200});
    cui_tree_model *model = cui_tree_create(2);
    cui_tree_node nodes[] = {{1, cui_string(filename), 0, false}, {2, CUI_STR("Next"), 0, false}};
    bool expanded[2] = {0};
    cui_id selected = 1;
    cui_tree_state state = {0};
    cui_theme theme = cui_theme_light();
    assert(ui && model && cui_tree_rebuild(model, nodes, expanded, 2) == CUI_TREE_OK);
    const float widths[] = {340, 160, 20, 340};
    for (size_t pass = 0; pass < sizeof widths / sizeof *widths; pass++) {
        assert(cui_begin_frame(ui, 400, 200, .016f));
        cui_begin_box(ui, 1, (cui_box){.width = widths[pass], .padding = 10});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){
                    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                    .font_size = 22,
                    .line_height = 28,
                    .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}}));
        cui_tree_result result =
            cui_tree(ui, 10, &theme, model, &state, &selected,
                     (cui_tree_options){.width = -1, .height = 100, .row_height = 40});
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(result.error == CUI_TREE_OK && !result.activated && selected == 1);
        cui_rect tree = cui_bounds(ui, 10);
        cui_rect row = cui_bounds(ui, cui_tree_row_id(10, 1));
        assert(tree.w == widths[pass] - 20);
        assert(row.w == tree.w);
        size_t count = 0;
        cui_rect clip = {0};
        for (size_t i = 0; i < list.count; i++) {
            const cui_draw_command *draw = &list.commands[i];
            if (draw->type == CUI_DRAW_CLIP_PUSH)
                clip = draw->bounds;
            if (draw->type != CUI_DRAW_TEXT || draw->text.length != sizeof filename - 1 ||
                memcmp(draw->text.data, filename, sizeof filename - 1))
                continue;
            assert(draw->font_size == 22 && draw->text_style.family == 7 &&
                   draw->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            assert(draw->bounds.h == 28 && row.h == 40);
            assert(fabsf(draw->bounds.y + 14 - row.y - 20) < .5f);
            assert(clip.w > 0 && clip.x + clip.w <= row.x + row.w);
            if (pass == 1)
                assert(draw->bounds.w > clip.w);
            count++;
        }
        assert(count == (pass == 2 ? 0 : 1) && cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
    cui_tree_destroy(model);
}
#endif
#ifndef CUI_TREE_BASE_ONLY
static void tree_scrollbar_skin(void) {
    cui_context *ui = cui_create((cui_config){.width = 700, .height = 500});
    cui_tree_model *model = cui_tree_create(12);
    cui_tree_node nodes[12];
    bool expanded[12] = {0};
    for (size_t i = 0; i < 12; i++)
        nodes[i] = (cui_tree_node){i + 1, {"Row", 3}, 0, false};
    assert(cui_tree_rebuild(model, nodes, expanded, 12) == CUI_TREE_OK);
    cui_tree_state state = {0};
    cui_id selected = 1;
    cui_theme theme = cui_theme_light();
    theme.scrollbar = (cui_scrollbar_style){.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 14};
    cui_tree_options options = {.width = 240, .height = 120, .row_height = 32};
    for (unsigned i = 0; i < 3; i++)
        scene(ui, &theme, model, &state, &selected, options);
    cui_rect track = cui_bounds(ui, cui_scrollbar_id(10, true));
    assert(track.w == 14 && track.h > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = track.x + track.w / 2,
                                           .y = track.y + track.h - 2}));
    scene(ui, &theme, model, &state, &selected, options);
    assert(state.scroll > 0 && selected == 1);
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = track.x, .y = track.y}));
    scene(ui, &theme, model, &state, &selected, options);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        assert(semantics[i].role != CUI_ROLE_SCROLLBAR);
    cui_tree_destroy(model);
    cui_destroy(ui);
}
#endif
int main(void) {
#ifndef CUI_TREE_BASE_ONLY
    reveal_mounted_tree_items();
    tree_scrollbar_skin();
    tree_toolbar_artwork();
    tree_fits_definite_column();
#endif
    models();
    variable_row_geometry();
    variable_row_viewport_reference();
    random_models();
    programmatic_reveal();
    lazy_branches();
    filter_labels();
    events();
    disabled_hierarchy();
    virtualization();
    return 0;
}
