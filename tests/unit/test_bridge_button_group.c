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

static cui_bridge_app *create_with_events(uint32_t max_nodes, uint32_t max_events) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_SDL,
                                  .width = 480,
                                  .height = 320,
                                  .max_nodes = max_nodes,
                                  .max_events = max_events};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_app *create(uint32_t max_nodes) {
    return create_with_events(max_nodes, 0);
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

static bool matches_box(cui_rect paint, cui_bridge_rect button) {
    return fabsf(paint.x - button.x) < .02f && fabsf(paint.y - button.y) < .02f &&
           fabsf(paint.w - button.width) < .02f && fabsf(paint.h - button.height) < .02f;
}

static bool joined_border(cui_bridge_rect button, bool vertical) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_BORDER && draw->custom_border_edges &&
            matches_box(draw->bounds, button))
            return vertical ? draw->border_edges.top == 0 : draw->border_edges.left == 0;
    }
    return false;
}

static bool has_fill(cui_bridge_rect button, cui_color color) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_RECT && matches_box(draw->bounds, button) &&
            draw->color.r == color.r && draw->color.g == color.g && draw->color.b == color.b &&
            draw->color.a == color.a)
            return true;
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
    assert(cui_bridge_button_group_versions() ==
           (CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1 | CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 |
            CUI_BRIDGE_BUTTON_GROUP_SHARED_STYLE_V1 | CUI_BRIDGE_BUTTON_GROUP_SHELL_V1));
    assert(!app->button_group_workspace);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "range");
    cui_button_group_surface_workspace *workspace = app->button_group_workspace;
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

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void expect_selection(cui_bridge_app *app, cui_bridge_node group, uint32_t mode,
                             const cui_bridge_node *expected, uint32_t count) {
    uint32_t selected_mode = UINT32_MAX, required = UINT32_MAX;
    cui_bridge_node selected[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN];
    assert(cui_bridge_button_group_get_selection_v1(app, group, &selected_mode,
                                                    count ? selected : NULL, count,
                                                    &required) == CUI_BRIDGE_OK);
    assert(selected_mode == mode && required == count);
    for (uint32_t i = 0; i < count; ++i)
        assert(same(selected[i], expected[i]));
}

static cui_bridge_status poll_group(cui_bridge_app *app,
                                    cui_bridge_button_group_notification_v1 *notification,
                                    cui_bridge_node *selected, uint32_t capacity,
                                    uint32_t *required) {
    char text[1];
    uint32_t text_required = 0;
    cui_bridge_status status = cui_bridge_poll_button_group_notification_v1(
        app, sizeof(*notification), CUI_BRIDGE_VALUE_SELECTION_V1, notification, text, sizeof text,
        &text_required, selected, capacity, required);
    if (status == CUI_BRIDGE_OK)
        assert(text_required == 1 && text[0] == 0);
    return status;
}

static uint32_t expect_change(cui_bridge_app *app, cui_bridge_node group, cui_bridge_node cause,
                              uint32_t mode, uint32_t origin, const cui_bridge_node *expected,
                              uint32_t count) {
    cui_bridge_button_group_notification_v1 notification;
    cui_bridge_node selected[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN];
    uint32_t required = UINT32_MAX;
    assert(poll_group(app, &notification, selected, count, &required) == CUI_BRIDGE_OK);
    assert(notification.struct_size == sizeof notification && notification.schema_version == 1);
    assert(required == count && notification.change.selected_count == count &&
           notification.change.mode == mode && same(notification.change.activated, cause));
    assert(notification.change.source == origin &&
           notification.change.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    const cui_bridge_notification_v1 *outer = &notification.notification;
    assert(outer->kind == CUI_BRIDGE_NOTIFY_CHANGE && outer->node_kind == CUI_BRIDGE_BUTTON_GROUP &&
           outer->frame_sequence == app->last_core_frame && same(outer->node, group) &&
           outer->legacy.type == CUI_BRIDGE_EVENT_CHANGE && outer->legacy.value == count);
    assert(mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1
               ? count == 1 && same(outer->legacy.selected, expected[0])
               : outer->legacy.selected.slot == 0);
    for (uint32_t i = 0; i < count; ++i)
        assert(same(selected[i], expected[i]));
    return notification.change.event_index;
}

static const cui_draw_command *group_paint(cui_bridge_rect box, cui_draw_type type) {
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        bool shadow = type == CUI_DRAW_DROP_SHADOW || type == CUI_DRAW_INSET_SHADOW;
        if (draw->type == type && matches_box(shadow ? draw->shadow.caster : draw->bounds, box))
            return draw;
    }
    return NULL;
}

static void test_paint(void) {
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "view");
    cui_bridge_node list = add(app, group, CUI_BRIDGE_BUTTON, "list");
    cui_bridge_node grid = add(app, group, CUI_BRIDGE_BUTTON, "grid");
    assert(cui_bridge_set_text(app, list, "List") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, grid, "Grid") == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                                                    &list, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect before = bounds(app, grid);
    assert(!app->nodes[grid.slot].button_paints);
    cui_bridge_button_paint_v1 layer = {.struct_size = sizeof layer, .schema_version = 1};
    assert(cui_bridge_button_set_paint_v1(app, group, 0, &layer) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_button_set_paint_v1(app, grid, UINT32_MAX, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layer.fields = CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1 | CUI_BRIDGE_BUTTON_PAINT_BORDER_V1;
    layer.border_rgba = 0x444488ff;
    layer.top_left = 2;
    layer.top_right = 4;
    layer.bottom_left = 6;
    layer.bottom_right = 8;
    layer.opacity = NAN; /* Inactive. */
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1, &layer) ==
           CUI_BRIDGE_OK);
    layer.fields = CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1 | CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1;
    layer.radius = 10;
    layer.background_rgba = 0x0c7a56ff;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_HOVER_V1, &layer) ==
           CUI_BRIDGE_OK);
    layer.radius = NAN;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_HOVER_V1, &layer) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layer.fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1;
    layer.background_rgba = 0x553380ff;
    layer.shadow_count = 1;
    assert(cui_bridge_box_shadow_from_css_v1(0, 2, 4, 0, 0x111222aa, 1, sizeof layer.shadows[0],
                                             &layer.shadows[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_ACTIVE_V1, &layer) ==
           CUI_BRIDGE_OK);
    layer.background_rgba = 0x921644ff;
    layer.shadows[0].kind = 0;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &layer) ==
           CUI_BRIDGE_OK);
    layer.shadow_count = 9;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &layer) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layer.shadow_count = 1;
    layer.shadows[0].sigma = -1;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &layer) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layer.fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_OPACITY_V1;
    layer.background_rgba = 0x554433ff;
    layer.opacity = .5f;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_DISABLED_V1, &layer) ==
           CUI_BRIDGE_OK);
    layer = (cui_bridge_button_paint_v1){0}; /* All accepted descriptors were copied. */

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, before.x + before.width / 2,
                                    before.y + before.height / 2) == CUI_BRIDGE_OK);
    step(app);
    const cui_draw_command *stroke = group_paint(before, CUI_DRAW_BORDER);
    assert(stroke && stroke->border_edges.left == 0 && stroke->corner_radii.top_left == 0 &&
           stroke->corner_radii.top_right == 10 && stroke->corner_radii.bottom_right == 10);
    assert(has_fill(before, bridge_rgba_color(0x0c7a56ff)));
    expect_empty(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, before.x + before.width / 2,
                                    before.y + before.height / 2) == CUI_BRIDGE_OK);
    step(app);
    assert(has_fill(before, bridge_rgba_color(0x553380ff)) &&
           group_paint(before, CUI_DRAW_INSET_SHADOW));
    expect_empty(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, before.x + before.width / 2,
                                    before.y + before.height / 2) == CUI_BRIDGE_OK);
    step(app);
    expect_click(app, grid);
    expect_change(app, group, grid, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                  CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &grid, 1);
    expect_empty(app);
    assert(semantic(app, grid)->checked && has_fill(before, bridge_rgba_color(0x921644ff)));
    const cui_draw_command *shadow = group_paint(before, CUI_DRAW_DROP_SHADOW);
    assert(shadow && shadow->shadow.radii.top_left == 0 && shadow->shadow.radii.bottom_left == 0 &&
           shadow->shadow.radii.top_right == 4 && shadow->shadow.radii.bottom_right == 8);
    const cui_bridge_box_shadows_v1 clear = {.struct_size = sizeof clear, .schema_version = 1};
    assert(cui_bridge_set_box_shadows_v1(app, grid, sizeof clear, &clear) == CUI_BRIDGE_OK);
    step(app);
    assert(!group_paint(before, CUI_DRAW_DROP_SHADOW));
    assert(cui_bridge_reset_box_shadows(app, grid) == CUI_BRIDGE_OK);
    step(app);
    assert(group_paint(before, CUI_DRAW_DROP_SHADOW));

    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    click(app, grid);
    step(app);
    assert(semantic(app, grid)->checked && semantic(app, grid)->disabled &&
           has_fill(before, bridge_rgba_color(0x5544337f)) &&
           !group_paint(before, CUI_DRAW_DROP_SHADOW));
    expect_empty(app);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    layer = (cui_bridge_button_paint_v1){.struct_size = sizeof layer, .schema_version = 1};
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &layer) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(!has_fill(before, bridge_rgba_color(0x921644ff)) &&
           !group_paint(before, CUI_DRAW_DROP_SHADOW));
    for (uint32_t phase = 0; phase <= CUI_BRIDGE_BUTTON_PAINT_FOCUS_V1; ++phase)
        assert(cui_bridge_button_set_paint_v1(app, grid, phase, NULL) == CUI_BRIDGE_OK);
    assert(!app->nodes[grid.slot].button_paints);
    layer.fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1;
    layer.background_rgba = 0x224466ff;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1, &layer) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, grid) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_set_paint_v1(app, grid, 0, &layer) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node reused = add(app, group, CUI_BRIDGE_BUTTON, "other");
    assert(reused.slot == grid.slot && !app->nodes[reused.slot].button_paints);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_shared_paint(void) {
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "Views");
    cui_bridge_node list = add(app, group, CUI_BRIDGE_BUTTON, "list");
    assert(cui_bridge_set_text(app, list, "List") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_size(app, list, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_variant(app, list, CUI_BRIDGE_BUTTON_GHOST) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect initial = bounds(app, list);
    assert(!group_paint(initial, CUI_DRAW_BORDER));

    const cui_bridge_button_group_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .flags = CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1 | CUI_BRIDGE_BUTTON_GROUP_COMPACT_V1,
        .variant = CUI_BRIDGE_BUTTON_OUTLINE,
        .design_size = CUI_BRIDGE_SIZE_LG,
    };
    assert(cui_bridge_button_group_set_style_v1(app, list, &style) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_button_group_set_style_v1(app, group, &style) == CUI_BRIDGE_OK);
    cui_bridge_button_group_style_v1 invalid = style;
    invalid.design_size = UINT32_MAX;
    assert(cui_bridge_button_group_set_style_v1(app, group, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    cui_bridge_button_paint_v1 paint = {
        .struct_size = sizeof paint,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1 | CUI_BRIDGE_BUTTON_PAINT_BORDER_V1,
        .border_rgba = 0x2468acff,
        .top_left = 6,
        .bottom_left = 8,
        .top_right = 4,
        .bottom_right = 7,
    };
    assert(cui_bridge_button_group_set_paint_v1(app, list, 0, &paint) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_button_group_set_paint_v1(app, group, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                                &paint) == CUI_BRIDGE_OK);
    paint.fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1;
    paint.background_rgba = 0x174886ff;
    paint.shadow_count = 1;
    assert(cui_bridge_box_shadow_from_css_v1(0, 2, 4, 0, 0x10203088, 0, sizeof paint.shadows[0],
                                             &paint.shadows[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_paint_v1(app, group, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                                &paint) == CUI_BRIDGE_OK);
    paint.shadow_count = 9;
    assert(cui_bridge_button_group_set_paint_v1(app, group, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                                &paint) == CUI_BRIDGE_INVALID_ARGUMENT);

    /* A child inserted after the group configuration still inherits it. */
    cui_bridge_node grid = add(app, group, CUI_BRIDGE_BUTTON, "grid");
    assert(cui_bridge_set_text(app, grid, "Grid") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_button_size(app, grid, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    paint.fields = CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1;
    paint.radius = 10;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1, &paint) ==
           CUI_BRIDGE_OK);
    paint.fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1;
    paint.background_rgba = 0x4d2e78ff;
    paint.shadow_count = 0;
    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &paint) ==
           CUI_BRIDGE_OK);
    paint = (cui_bridge_button_paint_v1){0};

    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, &list, 1) == CUI_BRIDGE_OK);
    step(app);
    expect_empty(app);
    cui_bridge_rect a = bounds(app, list), b = bounds(app, grid);
    assert(a.height == b.height && a.height > initial.height && a.x + a.width == b.x);
    const cui_draw_command *left = group_paint(a, CUI_DRAW_BORDER);
    const cui_draw_command *right = group_paint(b, CUI_DRAW_BORDER);
    assert(left && right && left->color.b == 0xac && right->color.b == 0xac);
    assert(left->corner_radii.top_left == 6 && left->corner_radii.bottom_left == 8 &&
           left->corner_radii.top_right == 0 && right->corner_radii.top_left == 0 &&
           right->corner_radii.top_right == 10 && right->corner_radii.bottom_right == 10 &&
           right->border_edges.left == 0);
    assert(has_fill(a, bridge_rgba_color(0x174886ff)) && group_paint(a, CUI_DRAW_DROP_SHADOW));
    click(app, grid);
    step(app);
    expect_click(app, grid);
    expect_change(app, group, grid, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &grid, 1);
    expect_empty(app);
    assert(semantic(app, grid)->checked && has_fill(b, bridge_rgba_color(0x4d2e78ff)));
    assert(!group_paint(b, CUI_DRAW_DROP_SHADOW));

    assert(cui_bridge_button_set_paint_v1(app, grid, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, NULL) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(has_fill(b, bridge_rgba_color(0x174886ff)) && group_paint(b, CUI_DRAW_DROP_SHADOW));
    assert(cui_bridge_button_group_set_style_v1(app, group, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_paint_v1(app, group, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                                NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_paint_v1(app, group, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                                NULL) == CUI_BRIDGE_OK);
    step(app);
    expect_selection(app, group, mode, &grid, 1);
    expect_empty(app);
    assert(bounds(app, list).height == initial.height && bounds(app, grid).height != b.height);
    assert(!group_paint(bounds(app, list), CUI_DRAW_BORDER));
    assert(!group_paint(bounds(app, grid), CUI_DRAW_DROP_SHADOW));
    right = group_paint(bounds(app, grid), CUI_DRAW_BORDER);
    assert(right && right->corner_radii.top_right == 10);
    assert(!bridge_node(app, group)->button_paints);
    cui_bridge_destroy(app);
}

static bool toggle_button(cui_bridge_app *app, cui_bridge_node node) {
    size_t count;
    const cui_semantic *entries = cui_semantics(app->ui, &count);
    const cui_semantic *entry = semantic(app, node);
    return entry && cui_semantic_toggle_button_v1(app->ui, (size_t)(entry - entries));
}

static void test_selection(void) {
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "ranges");
    cui_bridge_node day = add(app, group, CUI_BRIDGE_BUTTON, "day");
    cui_bridge_node week = add(app, group, CUI_BRIDGE_BUTTON, "week");
    cui_bridge_node month = add(app, group, CUI_BRIDGE_BUTTON, "month");
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "outside");
    assert(cui_bridge_set_text(app, day, "Day") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, week, "Week") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, month, "Month") == CUI_BRIDGE_OK);
    const uint32_t action = CUI_BRIDGE_BUTTON_GROUP_ACTION_V1;
    const uint32_t single = CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    const uint32_t multiple = CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1;
    cui_color selected_fill = {17, 91, 203, 255};
    app->theme.buttons[CUI_THEME_BUTTON_PRIMARY].active = selected_fill;

    expect_selection(app, group, action, NULL, 0);
    step(app);
    assert(semantic(app, day) && !toggle_button(app, day) && !toggle_button(app, week));
    assert(cui_bridge_button_group_set_selection_v1(app, group, single, &day, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, multiple, &outside, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node duplicate[] = {day, day};
    assert(cui_bridge_button_group_set_selection_v1(app, group, multiple, duplicate, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_button_group_set_selection_v1(app, group, action, &day, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    uint32_t mode = UINT32_MAX, required = UINT32_MAX;
    cui_bridge_node untouched = outside;
    assert(cui_bridge_button_group_get_selection_v1(app, group, &mode, &untouched, 0, &required) ==
           CUI_BRIDGE_CAPACITY);
    assert(mode == UINT32_MAX && required == 1 && same(untouched, outside));
    expect_selection(app, group, single, &day, 1);
    step(app);
    assert(semantic(app, day)->checked && !semantic(app, week)->checked);
    assert(toggle_button(app, day) && toggle_button(app, week) && toggle_button(app, month));
    assert(!toggle_button(app, outside));
    assert(has_fill(bounds(app, day), selected_fill));
    assert(!semantic(app, group)->details.pointer_activatable);
    expect_empty(app);

    click(app, day);
    click(app, week);
    click(app, month);
    step(app);
    assert(!semantic(app, day)->checked && !semantic(app, week)->checked &&
           semantic(app, month)->checked);
    assert(has_fill(bounds(app, month), selected_fill));
    assert(!has_fill(bounds(app, day), selected_fill));
    expect_selection(app, group, single, &month, 1);
    expect_click(app, day);

    /* A normal Click and typed Changes share one queue, including capacity retry. */
    cui_bridge_button_group_notification_v1 note;
    assert(poll_group(app, &note, NULL, 0, &required) == CUI_BRIDGE_OK);
    assert(note.notification.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           same(note.notification.node, week) && note.change.mode == 0 && required == 0);
    cui_bridge_button_group_notification_v1 untouched_note = note;
    char text[1] = {'!'};
    uint32_t required_text = UINT32_MAX;
    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, 0, &note, text,
                                                        sizeof text, &required_text, &untouched, 0,
                                                        &required) == CUI_BRIDGE_CAPACITY);
    assert(note.notification.kind == untouched_note.notification.kind &&
           same(note.notification.node, untouched_note.notification.node) && required == 1 &&
           required_text == 1 && text[0] == '!' && same(untouched, outside));
    uint32_t first =
        expect_change(app, group, week, single, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &week, 1);
    expect_click(app, month);
    uint32_t second = expect_change(app, group, month, single,
                                    CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &month, 1);
    assert(first < second);
    expect_empty(app);
    expect_selection(app, group, single, &month, 1);

    cui_bridge_node reverse[] = {month, day};
    cui_bridge_node ordered[] = {day, month};
    assert(cui_bridge_button_group_set_selection_v1(app, group, multiple, reverse, 2) ==
           CUI_BRIDGE_OK);
    expect_selection(app, group, multiple, ordered, 2);
    cui_focus(app->ui, app->nodes[month.slot].id);
    press(app, CUI_BRIDGE_KEY_SPACE);
    assert(accessibility_activate(app, week));
    step(app);
    expect_click(app, month);
    expect_change(app, group, month, multiple, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, &day, 1);
    expect_click(app, week);
    cui_bridge_node both[] = {day, week};
    expect_change(app, group, week, multiple, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, both,
                  2);
    expect_empty(app);

    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    click(app, day);
    step(app);
    expect_empty(app);
    expect_selection(app, group, multiple, both, 2);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    step(app);
    touch(app, day, true);
    touch(app, month, false);
    step(app);
    assert(cui_bridge_node_remove(app, month) == CUI_BRIDGE_OK);
    cui_bridge_node other = add(app, group, CUI_BRIDGE_BUTTON, "other");
    assert(other.slot == month.slot && other.generation != month.generation);
    assert(cui_bridge_button_group_set_selection_v1(app, group, single, &month, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    expect_selection(app, group, multiple, both, 2);
    const cui_bridge_node historical[] = {day, week, month};
    expect_change(app, group, month, multiple, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, historical,
                  3);
    expect_empty(app);

    /* Old typed pollers consume the same snapshot with their scalar projection. */
    assert(cui_bridge_button_group_set_selection_v1(app, group, single, &week, 1) == CUI_BRIDGE_OK);
    click(app, day);
    step(app);
    expect_click(app, day);
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && same(legacy.node, group) &&
           same(legacy.selected, day) && legacy.value == 1);
    expect_empty(app);
    assert(cui_bridge_button_group_set_selection_v1(app, group, action, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, week) && !toggle_button(app, week));
    click(app, week);
    step(app);
    assert(cui_bridge_node_remove(app, group) == CUI_BRIDGE_OK);
    assert(poll_group(app, &note, NULL, 0, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void test_mixed_owned_payloads(void) {
    /* ButtonGroup selections must fit the original event record, even if
     * the application never creates a group. */
    _Static_assert(sizeof(void *) != 8 || sizeof(cui_bridge_event_payload) == 72,
                   "retained event queue budget");
    cui_bridge_app *app = create_with_events(8, 4);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node input = add(app, root, CUI_BRIDGE_INPUT, "name");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "group");
    cui_bridge_node choice = add(app, group, CUI_BRIDGE_BUTTON, "week");
    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, NULL, 0) == CUI_BRIDGE_OK);
    step(app);

    cui_focus(app->ui, app->nodes[input.slot].id);
    assert(cui_bridge_queue_text(app, "Ada") == CUI_BRIDGE_OK);
    step(app);
    click(app, choice);
    step(app);

    cui_bridge_button_group_notification_v1 note;
    char text[4];
    uint32_t selected_count = UINT32_MAX, text_required = UINT32_MAX;
    assert(cui_bridge_poll_button_group_notification_v1(app, sizeof note, CUI_BRIDGE_VALUE_TEXT_V1,
                                                        &note, text, sizeof text, &text_required,
                                                        NULL, 0, &selected_count) == CUI_BRIDGE_OK);
    assert(note.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT &&
           same(note.notification.node, input));
    assert(text_required == sizeof text && !strcmp(text, "Ada") && selected_count == 0 &&
           note.change.mode == 0);
    expect_click(app, choice);
    expect_change(app, group, choice, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &choice, 1);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_selection_capacity(void) {
    cui_bridge_app *app = create_with_events(8, 2);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node outside = add(app, root, CUI_BRIDGE_BUTTON, "outside");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "group");
    cui_bridge_node a = add(app, group, CUI_BRIDGE_BUTTON, "a");
    cui_bridge_node b = add(app, group, CUI_BRIDGE_BUTTON, "b");
    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, &a, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, outside);
    step(app);

    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    expect_selection(app, group, mode, &a, 1);
    assert(semantic(app, a)->checked && !semantic(app, b)->checked);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK && same(event.node, outside));
    expect_empty(app);

    click(app, a);
    step(app);
    expect_selection(app, group, mode, NULL, 0);
    expect_click(app, a);
    expect_change(app, group, a, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, NULL, 0);
    expect_empty(app);

    /* Click-only polling skips the selection notification as before. */
    click(app, b);
    step(app);
    expect_click(app, b);
    expect_empty(app);
    expect_selection(app, group, mode, &b, 1);
    click(app, a);
    step(app); /* Leave a live snapshot queued for app destruction. */
    cui_bridge_destroy(app);
}

static void test_wrapped_shell(void) {
    assert(cui_bridge_button_group_versions() & CUI_BRIDGE_BUTTON_GROUP_SHELL_V1);
    assert(cui_bridge_box_shadows_supported_v1(CUI_BRIDGE_BUTTON_GROUP));
    cui_bridge_app *app = create(8);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "range");
    cui_bridge_node day = add(app, group, CUI_BRIDGE_BUTTON, "day");
    cui_bridge_node week = add(app, group, CUI_BRIDGE_BUTTON, "week");
    cui_bridge_node month = add(app, group, CUI_BRIDGE_BUTTON, "month");
    assert(cui_bridge_set_text(app, day, "Day") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, week, "Week") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, month, "Month") == CUI_BRIDGE_OK);
    cui_bridge_button_group_shell_v1 shell = {.struct_size = sizeof shell,
                                              .schema_version = 1,
                                              .padding = 8,
                                              .radius = 10,
                                              .border_width = 1,
                                              .segment_width = 90,
                                              .row_gap = 6,
                                              .background_rgba = 0x345678ff,
                                              .border_rgba = 0x07324aff};
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_shell_v1(app, day, &shell) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_button_group_configure_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1,
                                                CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    shell.segment_width = NAN;
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                              .schema_version = 1,
                                              .count = 1,
                                              .top_left = 10,
                                              .top_right = 10,
                                              .bottom_left = 10,
                                              .bottom_right = 10,
                                              .layers = {{.offset_y = 3, .rgba = 0x0b1214aa}}};
    assert(cui_bridge_set_box_shadows_v1(app, group, sizeof shadow, &shadow) == CUI_BRIDGE_OK);
    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, &day, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, day).y == bounds(app, month).y && joined_border(bounds(app, month), false));
    assert(has_fill(bounds(app, group), (cui_color){0x34, 0x56, 0x78, 255}));
    size_t paint = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        paint += draw->type == CUI_DRAW_DROP_SHADOW && draw->shadow.layer.offset_y == 3;
    }
    assert(paint == 1);
    expect_empty(app);
    app->width = 230;
    step(app);
    cui_bridge_rect first = bounds(app, day), last = bounds(app, month);
    assert(first.y == bounds(app, week).y && last.x == first.x &&
           last.y == first.y + first.height + 6 && !joined_border(last, false));
    assert(semantic(app, group)->role == CUI_ROLE_TOOLBAR);
    expect_empty(app);
    const cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 56,
        .padding_right = 40,
    };
    assert(cui_bridge_set_container_layout_v1(app, root, &padding) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect padded = bounds(app, group);
    assert(padded.x == 56 && padded.x + padded.width <= app->width - 40);
    assert(bounds(app, week).y > bounds(app, day).y && bounds(app, month).y > bounds(app, week).y);
    expect_empty(app);
    click(app, month);
    step(app);
    expect_click(app, month);
    expect_change(app, group, month, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &month, 1);
    expect_empty(app);
    assert(cui_bridge_button_group_set_shell_v1(app, group, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, day).y == bounds(app, month).y && joined_border(bounds(app, month), false));
    assert(!has_fill(bounds(app, group), (cui_color){0x34, 0x56, 0x78, 255}));
    assert(semantic(app, month)->checked && semantic(app, month)->focused);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void test_notification_wrap(uint32_t role) {
    cui_bridge_app *app = create(12);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node card = add(app, root, CUI_BRIDGE_NOTIFICATION, "report");
    assert(cui_bridge_set_text(app, card, "Report ready") == CUI_BRIDGE_OK);
    cui_bridge_node slot;
    assert(cui_bridge_notification_slot_create_v1(app, card, role, "review", &slot) ==
           CUI_BRIDGE_OK);
    cui_bridge_node box = add(app, slot, CUI_BRIDGE_GROUP_BOX, "export");
    assert(cui_bridge_set_text(app, box, "Export format") == CUI_BRIDGE_OK);
    cui_bridge_node group = add(app, box, CUI_BRIDGE_BUTTON_GROUP, "formats");
    cui_bridge_node pdf = add(app, group, CUI_BRIDGE_BUTTON, "pdf");
    cui_bridge_node doc = add(app, group, CUI_BRIDGE_BUTTON, "doc");
    cui_bridge_node csv = add(app, group, CUI_BRIDGE_BUTTON, "csv");
    assert(cui_bridge_set_text(app, pdf, "PDF") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, doc, "Word") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, csv, "CSV") == CUI_BRIDGE_OK);
    const cui_bridge_button_group_shell_v1 shell = {.struct_size = sizeof shell,
                                                    .schema_version = 1,
                                                    .max_width = 180,
                                                    .padding = 8,
                                                    .segment_width = 80,
                                                    .row_gap = 4};
    assert(cui_bridge_button_group_set_shell_v1(app, group, &shell) == CUI_BRIDGE_OK);
    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, &pdf, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, card, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .4f) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect wide = bounds(app, group);
    assert(wide.width <= shell.max_width && bounds(app, pdf).y == bounds(app, doc).y);
    assert(bounds(app, csv).y > bounds(app, doc).y);
    click(app, doc);
    step(app);
    expect_click(app, doc);
    expect_change(app, group, doc, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &doc, 1);
    assert(semantic(app, doc)->focused);
    expect_empty(app);

    app->width = 180;
    step(app);
    const cui_bridge_rect narrow = bounds(app, group);
    const cui_bridge_rect available = bounds(app, slot);
    assert(narrow.width < wide.width && narrow.x + narrow.width <= available.x + available.width);
    assert(bounds(app, doc).y > bounds(app, pdf).y && bounds(app, csv).y > bounds(app, doc).y);
    assert(semantic(app, doc)->checked && semantic(app, doc)->focused);
    expect_empty(app);
    click(app, csv);
    step(app);
    expect_click(app, csv);
    expect_change(app, group, csv, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &csv, 1);
    expect_empty(app);
    uint32_t open;
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && open);

    app->width = 480;
    step(app);
    assert(bounds(app, group).width == wide.width && bounds(app, pdf).y == bounds(app, doc).y);
    assert(semantic(app, csv)->checked && semantic(app, csv)->focused);
    expect_empty(app);
    cui_bridge_destroy(app);
}

static void hover_segment(cui_bridge_app *app, cui_bridge_node node, cui_cursor cursor) {
    cui_bridge_rect rect = bounds(app, node);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, rect.x + rect.width / 2,
                                    rect.y + rect.height / 2) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_pointer_cursor(app->ui) == cursor);
    expect_empty(app);
}

static void test_shared_size_and_cursor(void) {
    cui_bridge_app *app = create(10);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node group = add(app, root, CUI_BRIDGE_BUTTON_GROUP, "Layout");
    cui_bridge_node list = add(app, group, CUI_BRIDGE_BUTTON, "List");
    cui_bridge_node grid = add(app, group, CUI_BRIDGE_BUTTON, "Grid");
    assert(cui_bridge_set_text(app, list, "List") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, grid, "Grid") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, list, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, grid, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    const uint32_t mode = CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    assert(cui_bridge_button_group_set_selection_v1(app, group, mode, &list, 1) == CUI_BRIDGE_OK);
    step(app);
    const float small = bounds(app, list).height;
    assert(cui_bridge_set_design_size(app, group, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, group, (cui_bridge_design_size)999) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_control_cursor_v1(app, group, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, grid, CUI_BRIDGE_CURSOR_HELP_V1) == CUI_BRIDGE_OK);
    step(app);
    const float large = bounds(app, list).height;
    assert(large > small && large == bounds(app, grid).height);
    assert(bounds(app, list).x + bounds(app, list).width == bounds(app, grid).x);
    expect_selection(app, group, mode, &list, 1);
    hover_segment(app, list, CUI_CURSOR_CROSSHAIR);
    hover_segment(app, grid, CUI_CURSOR_HELP);

    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 8,
        .font_size = 36,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BLACK,
        .line_height = 64};
    click(app, grid);
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, list).height == 64 && bounds(app, grid).height == 64);
    assert(bounds(app, list).x + bounds(app, list).width == bounds(app, grid).x);
    unsigned styled = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_TEXT && draw->text.length == 4 &&
            (!memcmp(draw->text.data, "List", 4) || !memcmp(draw->text.data, "Grid", 4))) {
            assert(draw->text_style.family == 8 && draw->font_size < typography.font_size &&
                   draw->text_style.weight == CUI_TEXT_WEIGHT_BLACK);
            ++styled;
        }
    }
    assert(styled == 2);
    expect_click(app, grid);
    expect_change(app, group, grid, mode, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, &grid, 1);
    expect_empty(app);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, list).height == large);
    assert(cui_bridge_set_control_cursor_v1(app, grid, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    hover_segment(app, grid, CUI_CURSOR_CROSSHAIR);
    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    hover_segment(app, grid, CUI_CURSOR_DEFAULT);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);

    const cui_bridge_button_group_style_v1 style = {
        .struct_size = sizeof style, .schema_version = 1, .design_size = CUI_BRIDGE_SIZE_SM};
    assert(cui_bridge_button_group_set_style_v1(app, group, &style) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, list).height == bounds(app, grid).height &&
           bounds(app, grid).height < large);
    assert(cui_bridge_set_design_size(app, group, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(app, group, CUI_BRIDGE_CURSOR_INHERIT_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, list).height == small && bounds(app, grid).height > small);
    expect_selection(app, group, mode, &grid, 1);
    hover_segment(app, grid, CUI_CURSOR_DEFAULT);
    cui_bridge_destroy(app);
}

int main(void) {
    test_shared_size_and_cursor();
    test_group();
    test_capacity();
    test_paint();
    test_shared_paint();
    test_selection();
    test_selection_capacity();
    test_mixed_owned_payloads();
    test_wrapped_shell();
    test_notification_wrap(CUI_BRIDGE_NOTIFICATION_BODY_V1);
    test_notification_wrap(CUI_BRIDGE_NOTIFICATION_ACTIONS_V1);
    return 0;
}
