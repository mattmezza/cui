/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_software.h"
#include <assert.h>

#define CUI_BRIDGE_BUILD 1
#define CUI_BRIDGE_WITH_SDL 1
#include "../../src/bridge/cui_bridge.c"

static cui_draw_list rendered;
static bool capture_draw(cui_software *renderer, const cui_draw_list *draw, cui_color clear) {
    (void)renderer;
    (void)clear;
    rendered = *draw;
    return true;
}

#define CUI_BRIDGE_TEST_RENDER capture_draw
#include "../fixtures/bridge_step_software.h"

static cui_bridge_app *create(uint32_t max_nodes) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_SDL,
                                  .width = 480,
                                  .height = 320,
                                  .max_nodes = max_nodes};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect result;
    assert(cui_bridge_node_bounds(app, node, &result) == CUI_BRIDGE_OK);
    assert(result.width > 0 && result.height > 0);
    return result;
}

static const cui_semantic *semantic_id(cui_bridge_app *app, cui_id id) {
    size_t count;
    const cui_semantic *entries = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (entries[i].id == id)
            return &entries[i];
    return NULL;
}

static const cui_semantic *semantic(cui_bridge_app *app, cui_bridge_node node) {
    return semantic_id(app, app->nodes[node.slot].id);
}

static bool joined_border(cui_bridge_rect button, bool vertical) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_BORDER && draw->custom_border_edges &&
            fabsf(draw->bounds.x - button.x) < .02f && fabsf(draw->bounds.y - button.y) < .02f &&
            fabsf(draw->bounds.w - button.width) < .02f &&
            fabsf(draw->bounds.h - button.height) < .02f)
            return vertical ? draw->border_edges.top == 0 : draw->border_edges.left == 0;
    }
    return false;
}

static void step(cui_bridge_app *app) {
    cui_bridge_status status = cui_bridge_step(app, .016f);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "step %llu status %d, frame error %d, core %d\n",
                (unsigned long long)app->last_core_frame, status, app->frame_error,
                cui_last_error(app->ui));
    assert(status == CUI_BRIDGE_OK);
}

static void click(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect r = bounds(app, node);
    float x = r.x + r.width * .5f, y = r.y + r.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void touch(cui_bridge_app *app, cui_bridge_node node, bool cancelled) {
    cui_bridge_rect r = bounds(app, node);
    cui_event contact = {.type = CUI_EVENT_POINTER_DOWN,
                         .x = r.x + r.width * .5f,
                         .y = r.y + r.height * .5f,
                         .pointer_type = CUI_POINTER_TOUCH,
                         .pointer_id = 7};
    assert(cui_queue_event(app->ui, contact));
    contact.type = cancelled ? CUI_EVENT_CANCEL : CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, contact));
}

static void press(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
}

static bool accessibility_activate(cui_bridge_app *app, cui_bridge_node target) {
    return cui_queue_event(app->ui,
                           (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                       .accessibility_target = app->nodes[target.slot].id,
                                       .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE});
}

static void expect_click(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.frame_sequence == app->last_core_frame);
    assert(event.node.slot == button.slot && event.node.generation == button.generation);
}

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
}

static void test_group(void) {
    cui_bridge_app *app = create(32);
    assert(cui_bridge_button_group_versions() == 1 && !app->button_group_workspace);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "range");
    cui_button_group_style_workspace *workspace = app->button_group_workspace;
    assert(workspace);
    assert(cui_bridge_set_text(app, group, "Time range") == CUI_BRIDGE_OK);
    cui_bridge_node day = add(app, group, CUI_BRIDGE_BUTTON, "day");
    cui_bridge_node week = add(app, group, CUI_BRIDGE_BUTTON, "week");
    cui_bridge_node standalone = add(app, root, CUI_BRIDGE_BUTTON, "refresh");
    cui_bridge_node next_group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "other");
    assert(app->button_group_workspace == workspace);
    assert(cui_bridge_set_text(app, day, "Day") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, week, "Week") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, standalone, "Refresh") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_variant(app, day, CUI_BRIDGE_BUTTON_OUTLINE) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_variant(app, week, CUI_BRIDGE_BUTTON_OUTLINE) == CUI_BRIDGE_OK);

    cui_bridge_node untouched = day;
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_LABEL, "invalid", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == day.slot && untouched.generation == day.generation);
    assert(cui_bridge_button_group_configure_v1(app, standalone, 0, 0) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_button_focus_v1(app, day, CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_button_focus_v1(app, standalone, CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    const cui_semantic *owner = semantic(app, group);
    assert(owner && owner->role == CUI_ROLE_TOOLBAR && owner->details.no_focus &&
           !owner->details.pointer_activatable &&
           owner->details.orientation == CUI_ORIENTATION_HORIZONTAL &&
           owner->name.length == sizeof("Time range") - 1);
    assert(!memcmp(owner->name.data, "Time range", owner->name.length));
    cui_bridge_rect first = bounds(app, day), last = bounds(app, week);
    assert(first.y == last.y && fabsf(first.x + first.width - last.x) < .02f);
    assert(joined_border(last, false));

    click(app, day);
    click(app, week);
    step(app);
    expect_click(app, day);
    expect_click(app, week);
    expect_empty(app);
    cui_focus(app->ui, app->nodes[day.slot].id);
    press(app, CUI_BRIDGE_KEY_SPACE);
    step(app);
    expect_click(app, day);
    assert(accessibility_activate(app, week));
    step(app);
    expect_click(app, week);
    expect_empty(app);
    touch(app, day, true);
    touch(app, week, false);
    step(app);
    expect_click(app, week);
    expect_empty(app);

    assert(cui_bridge_set_disabled(app, week, 1) == CUI_BRIDGE_OK);
    click(app, week);
    click(app, day);
    step(app);
    expect_click(app, day);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    click(app, day);
    click(app, standalone);
    step(app);
    expect_click(app, standalone);
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, week, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_button_group_configure_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1,
                                                CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_configure_v1(app, group, UINT32_MAX,
                                                CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_button_group_configure_v1(app, group, 0, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    owner = semantic(app, group);
    assert(owner && owner->details.orientation == CUI_ORIENTATION_VERTICAL);
    first = bounds(app, day);
    last = bounds(app, week);
    assert(first.x == last.x && fabsf(first.y + first.height - last.y) < .02f);
    assert(joined_border(last, true));

    click(app, day);
    click(app, week);
    step(app);
    cui_id removed_id = app->nodes[day.slot].id;
    assert(cui_bridge_node_remove(app, day) == CUI_BRIDGE_OK);
    cui_bridge_node month = add(app, group, CUI_BRIDGE_BUTTON, "month");
    assert(month.slot == day.slot && month.generation != day.generation);
    expect_click(app, week);
    expect_empty(app);
    step(app);
    assert(!semantic_id(app, removed_id) && semantic(app, month));
    assert(cui_bridge_node_remove(app, group) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_configure_v1(app, group, 0, 0) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_text(app, week, "Removed") == CUI_BRIDGE_STALE_HANDLE);
    step(app);
    assert(app->button_group_workspace == workspace);
    assert(cui_bridge_node_remove(app, next_group) == CUI_BRIDGE_OK);
    cui_bridge_destroy(app);
}

static void test_capacity(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN + 3);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "group");
    cui_bridge_node first = {0};
    for (unsigned i = 0; i < CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN; ++i) {
        char key[16];
        snprintf(key, sizeof key, "b%u", i);
        cui_bridge_node child = add(app, group, CUI_BRIDGE_BUTTON, key);
        if (i == 0)
            first = child;
    }
    cui_bridge_node untouched = first;
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "overflow", &untouched) ==
           CUI_BRIDGE_CAPACITY);
    assert(untouched.slot == first.slot && untouched.generation == first.generation);
    assert(cui_bridge_node_remove(app, first) == CUI_BRIDGE_OK);
    cui_bridge_node child = add(app, group, CUI_BRIDGE_BUTTON, "overflow");
    assert(child.slot == first.slot && child.generation != first.generation);
    cui_bridge_destroy(app);
}

int main(void) {
    test_group();
    test_capacity();
    return 0;
}
