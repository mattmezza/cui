/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdlib.h>

static unsigned reject_allocations;
static void *test_bridge_calloc(size_t count, size_t size) {
    if (reject_allocations) {
        --reject_allocations;
        return NULL;
    }
    return calloc(count, size);
}

#define calloc test_bridge_calloc
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#undef calloc

static cui_bridge_node create(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                              const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}
static cui_bridge_pagination_config_v1 empty_config(void) {
    return (cui_bridge_pagination_config_v1){.struct_size = sizeof(cui_bridge_pagination_config_v1),
                                             .schema_version = CUI_BRIDGE_PAGINATION_V1};
}
static const cui_semantic *semantic(cui_bridge_app *app, cui_role role, const char *name) {
    size_t count;
    const cui_semantic *items = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (items[i].role == role && items[i].name.length == strlen(name) &&
            !memcmp(items[i].name.data, name, items[i].name.length))
            return &items[i];
    return NULL;
}
static cui_bridge_rect part(cui_bridge_app *app, cui_bridge_node pager, unsigned index) {
    cui_bridge_rect box;
    assert(cui_bridge_numeric_part_bounds(app, pager, index, &box) == CUI_BRIDGE_OK);
    return box;
}
static void press(cui_bridge_app *app, cui_bridge_rect bounds) {
    assert(bounds.width > 0 && bounds.height > 0);
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}
static void press_semantic(cui_bridge_app *app, cui_role role, const char *name) {
    const cui_semantic *item = semantic(app, role, name);
    if (!item)
        fprintf(stderr, "Missing pagination action %s\n", name);
    assert(item);
    cui_rect b = cui_bounds(app->ui, item->id);
    press(app, (cui_bridge_rect){b.x, b.y, b.w, b.h});
}
static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}
static void page_is(cui_bridge_app *app, cui_bridge_node pager, double page, bool changed) {
    double value;
    assert(cui_bridge_get_value(app, pager, &value) == CUI_BRIDGE_OK && value == page);
    cui_bridge_notification_v1 event;
    char text[1];
    uint32_t required;
    if (changed) {
        assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                     &event, text, sizeof text,
                                                     &required) == CUI_BRIDGE_OK);
        assert(event.kind == CUI_BRIDGE_EVENT_CHANGE && event.node_kind == CUI_BRIDGE_PAGINATION &&
               event.node.slot == pager.slot && event.node.generation == pager.generation &&
               event.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
               event.payload.scalar_value == page && event.legacy.value == page);
    }
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_EMPTY);
}

static cui_bridge_rect node_box(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect box;
    assert(cui_bridge_node_bounds(app, node, &box) == CUI_BRIDGE_OK);
    return box;
}

static void pager_fits_scoped_jump_labels(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 1000,
                                        .height = 700};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "results");
    const cui_bridge_node pager = create(app, root, CUI_BRIDGE_PAGINATION, "pages");
    assert(cui_bridge_set_total(app, pager, 12000) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, pager, 11000) == CUI_BRIDGE_OK);
    cui_bridge_pagination_config_v1 config = empty_config();
    config.flags = CUI_BRIDGE_PAGINATION_JUMP_MENU;
    config.visible_pages = 5;
    assert(cui_bridge_pagination_configure_v1(app, pager, &config) == CUI_BRIDGE_OK);
    step(app);
    press_semantic(app, CUI_ROLE_BUTTON, "Later pages");
    step(app);
    const cui_semantic *menu = semantic(app, CUI_ROLE_MENU, "Later pages");
    assert(menu);
    const cui_id menu_id = menu->id;
    const float plain_width = cui_bounds(app->ui, menu_id).w;
    assert(cui_bridge_set_text_defaults_v1(app, root, 40, 0, 0) == CUI_BRIDGE_OK);
    step(app);
    const cui_rect panel = cui_bounds(app->ui, menu_id);
    const cui_semantic *first = semantic(app, CUI_ROLE_MENUITEM, "11002");
    assert(first && cui_focused(app->ui) == first->id);
    const cui_id first_id = first->id;
    const cui_rect row = cui_bounds(app->ui, first_id);
    assert(panel.w > plain_width && panel.x + panel.w <= options.width && row.h > 40);
    const cui_size label = cui_measure_text(app->ui, first->name, 40);
    assert(row.w >= label.width + 16);
    page_is(app, pager, 11000, false);
    press_semantic(app, CUI_ROLE_MENUITEM, "11002");
    step(app);
    page_is(app, pager, 11002, true);
    assert(!semantic(app, CUI_ROLE_MENU, "Later pages"));
    cui_bridge_destroy(app);
}

static void pager_fills_column(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 880,
                                        .height = 560};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "results");
    const cui_bridge_node pager = create(app, root, CUI_BRIDGE_PAGINATION, "pages");
    const cui_bridge_node note = create(app, root, CUI_BRIDGE_LABEL, "note");
    assert(cui_bridge_set_text(app, note, "Results refresh when the page changes") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_total(app, pager, 48) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, pager, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pager, -1, 12) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, pager, -1, 0) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect before = node_box(app, pager), previous = part(app, pager, 2);
    const cui_bridge_rect next = part(app, pager, 3), before_note = node_box(app, note);
    assert(before.width == 848 && next.y == previous.y);
    press(app, next);
    app->width = 208;
    step(app);
    const cui_bridge_rect after = node_box(app, pager), after_note = node_box(app, note);
    assert(after.width == 176 && after.height > before.height);
    assert(part(app, pager, 3).y > part(app, pager, 2).y);
    assert(after_note.y > before_note.y && after_note.y >= after.y + after.height);
    const cui_semantic *next_action = semantic(app, CUI_ROLE_BUTTON, "Next");
    assert(next_action && cui_focused(app->ui) == next_action->id);
    page_is(app, pager, 13, true);

    cui_bridge_pagination_config_v1 config = empty_config();
    config.available_width = 138;
    config.flags = CUI_BRIDGE_PAGINATION_COUNTER;
    strcpy(config.next, "Continue to the next page of results");
    assert(cui_bridge_pagination_configure_v1(app, pager, &config) == CUI_BRIDGE_OK);
    app->width = options.width;
    step(app);
    assert(node_box(app, pager).width == before.width && part(app, pager, 3).y > previous.y);
    assert(cui_bridge_set_visual_size(app, pager, 66.5f, 0) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect clipped = node_box(app, pager), long_next = part(app, pager, 3);
    assert(clipped.width == 66.5f && long_next.width > clipped.width);
    press(app, (cui_bridge_rect){long_next.x + clipped.width, long_next.y,
                                 long_next.width - clipped.width, long_next.height});
    step(app);
    page_is(app, pager, 13, false);
    press(app, (cui_bridge_rect){long_next.x, long_next.y, clipped.width, long_next.height});
    step(app);
    page_is(app, pager, 14, true);
    assert(cui_bridge_set_visual_size(app, pager, 0, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(node_box(app, pager).width > clipped.width);
    cui_bridge_destroy(app);
}

static void pager_shares_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 940,
                                        .height = 510};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "results");
    const cui_bridge_node detail = create(app, root, CUI_BRIDGE_TEXT_VIEW, "detail");
    const cui_bridge_node pager = create(app, root, CUI_BRIDGE_PAGINATION, "pages");
    const cui_bridge_node aside = create(app, root, CUI_BRIDGE_COLUMN, "aside");
    assert(cui_bridge_set_total(app, pager, 48) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, pager, 11) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, detail, -1, 124) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pager, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, aside, 336, 50) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, detail, "Results and details for the current search") ==
           CUI_BRIDGE_OK);
    cui_bridge_pagination_config_v1 config = empty_config();
    config.flags = CUI_BRIDGE_PAGINATION_JUMP_MENU;
    config.visible_pages = 5;
    strcpy(config.later_pages, "Later results");
    assert(cui_bridge_pagination_configure_v1(app, pager, &config) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect before = node_box(app, pager), view = node_box(app, detail);
    assert(before.width == 276 && view.width == before.width);
    assert(view.x + view.width + 10 == before.x &&
           before.x + before.width + 10 == node_box(app, aside).x);
    assert(bridge_node(app, detail)->text_view->state.viewport.w == view.width);
    press_semantic(app, CUI_ROLE_BUTTON, "Later results");
    step(app);
    assert(semantic(app, CUI_ROLE_MENU, "Later results"));
    press_semantic(app, CUI_ROLE_MENUITEM, "13");
    app->width = 388;
    step(app);
    assert(!semantic(app, CUI_ROLE_MENU, "Later results") &&
           !semantic(app, CUI_ROLE_BUTTON, "Next"));
    page_is(app, pager, 11, false);

    app->width = 784;
    step(app);
    const cui_bridge_rect after = node_box(app, pager);
    assert(after.width == 198 && node_box(app, detail).width == after.width);
    assert(after.height > before.height && !semantic(app, CUI_ROLE_MENU, "Later results"));
    press(app, part(app, pager, 3));
    step(app);
    page_is(app, pager, 12, true);

    assert(cui_bridge_set_visual_size(app, pager, 154.5f, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(node_box(app, pager).width == 154.5f);
    assert(node_box(app, detail).width == 241.5f);
    assert(bridge_node(app, detail)->text_view->state.viewport.w == 241.5f);
    cui_bridge_destroy(app);
}

int main(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 560,
                                  .height = 480,
                                  .max_nodes = 8};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_pagination_versions() == 1 && cui_bridge_pagination_config_size_v1() == 916);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node pager = create(app, root, CUI_BRIDGE_PAGINATION, "pager");
    cui_bridge_pagination_config_v1 config = empty_config(), out = empty_config();
    assert(cui_bridge_pagination_get_config_v1(app, pager, &out) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_pagination_configure_v1(app, root, &config) == CUI_BRIDGE_INVALID_STATE);
    reject_allocations = 1;
    assert(cui_bridge_pagination_configure_v1(app, pager, &config) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!app->pagination);
    assert(cui_bridge_set_total(app, pager, 400) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, pager, 10) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, CUI_ROLE_BUTTON, "First") && semantic(app, CUI_ROLE_BUTTON, "Last"));
    assert(part(app, pager, 1).y == part(app, pager, 4).y);
    press(app, part(app, pager, 3));
    step(app);
    page_is(app, pager, 11, true);

    press(app, part(app, pager, 4)); /* Old Last activation queued before reconfiguration. */
    config.flags = CUI_BRIDGE_PAGINATION_CHEVRONS | CUI_BRIDGE_PAGINATION_JUMP_MENU;
    config.visible_pages = 5;
    config.available_width = 224;
    strcpy(config.group, "Pages de résultats");
    strcpy(config.previous, "Précédente");
    strcpy(config.next, "Suivante");
    strcpy(config.later_pages, "Pages suivantes");
    config.next[20] = 1; /* Bytes beyond a terminated label do not persist. */
    assert(cui_bridge_pagination_configure_v1(app, pager, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, pager, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    memset(&config, 0xcc, sizeof config);
    assert(cui_bridge_pagination_get_config_v1(app, pager, &out) == CUI_BRIDGE_OK);
    assert(!strcmp(out.next, "Suivante") && !out.next[20] && out.available_width == 224);
    cui_bridge_pagination_config_v1 rejected = out;
    memset(rejected.first, 'A', sizeof rejected.first);
    assert(cui_bridge_pagination_configure_v1(app, pager, &rejected) == CUI_BRIDGE_CAPACITY);
    rejected = out;
    strcpy(rejected.next, "\xc0\x80");
    assert(cui_bridge_pagination_configure_v1(app, pager, &rejected) == CUI_BRIDGE_INVALID_UTF8);
    strcpy(rejected.next, "Next\nPage");
    assert(cui_bridge_pagination_configure_v1(app, pager, &rejected) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    rejected = out;
    rejected.visible_pages = 33;
    assert(cui_bridge_pagination_configure_v1(app, pager, &rejected) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    rejected = out;
    rejected.available_width = INFINITY;
    assert(cui_bridge_pagination_configure_v1(app, pager, &rejected) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    app->width = 316; /* Mock the native host reporting its current logical viewport. */
    step(app);
    page_is(app, pager, 11, false);
    cui_bridge_rect previous = part(app, pager, 2), next = part(app, pager, 3);
    assert(next.y > previous.y && next.height == 56 && previous.height == 56);
    assert(semantic(app, CUI_ROLE_GROUP, "Pages de résultats"));
    assert(semantic(app, CUI_ROLE_BUTTON, "Précédente"));
    assert(!semantic(app, CUI_ROLE_BUTTON, "First") && !semantic(app, CUI_ROLE_BUTTON, "Last"));

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, next.x + next.width / 2,
                                    next.y + next.height / 2) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 32; ++i)
        step(app);
    assert(semantic(app, CUI_ROLE_LABEL, "Suivante"));
    page_is(app, pager, 11, false);

    press_semantic(app, CUI_ROLE_BUTTON, "Pages suivantes");
    step(app);
    page_is(app, pager, 11, false);
    const cui_semantic *menu = semantic(app, CUI_ROLE_MENU, "Pages suivantes");
    assert(menu && menu->details.scrollable);
    assert(!semantic(app, CUI_ROLE_LABEL, "Suivante"));
    cui_rect popup = cui_bounds(app->ui, menu->id);
    assert(popup.w > 0 && popup.h > 0 && popup.h <= 240 && popup.x + popup.w <= app->width);
    press_semantic(app, CUI_ROLE_MENUITEM, "13");
    step(app);
    page_is(app, pager, 13, true);
    assert(!semantic(app, CUI_ROLE_MENU, "Pages suivantes"));

    float custom = -1;
    assert(cui_bridge_pagination_get_custom_size(app, pager, &custom) == CUI_BRIDGE_OK &&
           custom == 0);
    assert(cui_bridge_pagination_set_custom_size(app, root, 45.5f) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_pagination_get_custom_size(app, root, &custom) == CUI_BRIDGE_INVALID_STATE &&
           custom == 0);
    assert(cui_bridge_pagination_get_custom_size(app, pager, NULL) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_pagination_set_custom_size(app, pager, 45.5f) == CUI_BRIDGE_OK);
    assert(cui_bridge_pagination_set_custom_size(app, pager, NAN) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_pagination_set_custom_size(app, pager, 513) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_pagination_get_custom_size(app, pager, &custom) == CUI_BRIDGE_OK &&
           custom == 45.5f);
    cui_bridge_pagination_config_v1 copied_config = empty_config();
    assert(cui_bridge_pagination_get_config_v1(app, pager, &copied_config) == CUI_BRIDGE_OK);
    assert(!memcmp(&copied_config, &out, sizeof out));
    step(app);
    assert(part(app, pager, 3).height == 45.5f);
    page_is(app, pager, 13, false);
    press(app, part(app, pager, 3));
    step(app);
    page_is(app, pager, 14, true);

    assert(cui_bridge_pagination_set_custom_size(app, pager, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(part(app, pager, 3).height == 56);
    page_is(app, pager, 14, false);
    press(app, part(app, pager, 3));
    assert(cui_bridge_set_disabled(app, pager, 1) == CUI_BRIDGE_OK);
    step(app);
    page_is(app, pager, 14, false);
    assert(cui_bridge_set_disabled(app, pager, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_pagination_configure_v1(app, pager, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, pager, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_pagination_get_config_v1(app, pager, &out) == CUI_BRIDGE_EMPTY);
    assert(!strcmp(out.next, "Suivante")); /* Failed read leaves the output alone. */
    app->width = 560;
    step(app);
    assert(semantic(app, CUI_ROLE_BUTTON, "Previous") && semantic(app, CUI_ROLE_BUTTON, "First"));

    assert(cui_bridge_pagination_set_custom_size(app, pager, 48) == CUI_BRIDGE_OK);
    step(app);
    assert(part(app, pager, 3).height == 48); /* No V1 configuration required. */
    assert(cui_bridge_pagination_get_config_v1(app, pager, &out) == CUI_BRIDGE_EMPTY);
    page_is(app, pager, 14, false);
    assert(cui_bridge_pagination_configure_v1(app, pager, &out) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, pager) == CUI_BRIDGE_OK);
    assert(cui_bridge_pagination_get_custom_size(app, pager, &custom) == CUI_BRIDGE_STALE_HANDLE &&
           custom == 45.5f);
    assert(!bridge_pagination_node(app, pager.slot));
    assert(cui_bridge_pagination_get_config_v1(app, pager, &out) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement = create(app, root, CUI_BRIDGE_PAGINATION, "pager");
    assert(replacement.slot == pager.slot && replacement.generation != pager.generation);
    assert(cui_bridge_pagination_get_config_v1(app, replacement, &out) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_pagination_get_custom_size(app, replacement, &custom) == CUI_BRIDGE_OK &&
           custom == 0);
    assert(cui_bridge_pagination_configure_v1(app, replacement, &out) == CUI_BRIDGE_OK);
    cui_bridge_destroy(app);
    pager_fits_scoped_jump_labels();
    pager_fills_column();
    pager_shares_row();
    return 0;
}
