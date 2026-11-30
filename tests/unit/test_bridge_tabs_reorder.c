/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, tabs, tab[3], panel[3];
    bool vertical;
} fixture;

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_node child(fixture f, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *label) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(f.app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (label)
        assert(cui_bridge_set_text(f.app, node, label) == CUI_BRIDGE_OK);
    return node;
}

static void step(fixture f) {
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_OK);
}

static fixture setup(bool vertical, bool enable) {
    fixture f = {.vertical = vertical};
    cui_bridge_status status;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 600,
                                        .height = 500,
                                        .max_events = 8};
    f.app = cui_bridge_create(&options, &status);
    assert(status == CUI_BRIDGE_OK && f.app);
    f.root = child(f, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    f.tabs = child(f, f.root, CUI_BRIDGE_TABS, "tabs", NULL);
    const char *const names[] = {"Overview", "Documents", "Settings"};
    const char *const panels[] = {"overview-panel", "documents-panel", "settings-panel"};
    for (size_t i = 0; i < 3; ++i) {
        f.tab[i] = child(f, f.tabs, CUI_BRIDGE_ITEM, names[i], names[i]);
        f.panel[i] = child(f, f.tab[i], CUI_BRIDGE_LABEL, panels[i], panels[i]);
    }
    assert(cui_bridge_set_selected(f.app, f.tabs, f.tab[0]) == CUI_BRIDGE_OK);
    if (vertical) {
        const cui_bridge_tabs_layout_v1 layout = {.struct_size = sizeof layout,
                                                  .schema_version = 1,
                                                  .flags = CUI_BRIDGE_TABS_VERTICAL_V1,
                                                  .extent = 150};
        assert(cui_bridge_tabs_set_layout_v1(f.app, f.tabs, &layout) == CUI_BRIDGE_OK);
    }
    if (enable)
        assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    step(f);
    return f;
}

static cui_bridge_rect bounds(fixture f, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, node, &rect) == CUI_BRIDGE_OK);
    assert(rect.width > 0 && rect.height > 0);
    return rect;
}

static void pointer(fixture f, cui_bridge_pointer_phase phase, cui_bridge_rect rect,
                    float fraction) {
    float x = rect.x + (f.vertical ? .5f : fraction) * rect.width;
    float y = rect.y + (f.vertical ? fraction : .5f) * rect.height;
    assert(cui_bridge_queue_pointer(f.app, phase, x, y) == CUI_BRIDGE_OK);
}

static void drag(fixture f, unsigned moved, unsigned target, bool after, bool release) {
    cui_bridge_rect from = bounds(f, f.tab[moved]), to = bounds(f, f.tab[target]);
    float edge = after ? .8f : .2f;
    pointer(f, CUI_BRIDGE_POINTER_DOWN, from, .5f);
    pointer(f, CUI_BRIDGE_POINTER_MOVE, to, edge);
    if (release)
        pointer(f, CUI_BRIDGE_POINTER_UP, to, edge);
}

static void order(fixture f, unsigned first, unsigned next, unsigned last) {
    cui_bridge_rect a = bounds(f, f.tab[first]), b = bounds(f, f.tab[next]),
                    c = bounds(f, f.tab[last]);
    assert(f.vertical ? a.y < b.y && b.y < c.y : a.x < b.x && b.x < c.x);
}

static void selection(fixture f, unsigned active) {
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(f.app, f.tabs, &selected) == CUI_BRIDGE_OK);
    assert(same(selected, f.tab[active]));
    (void)bounds(f, f.panel[active]);
}

static cui_bridge_status poll(fixture f, uint32_t mask, cui_bridge_notification_v1 *out) {
    char text[64];
    uint32_t required;
    return cui_bridge_poll_value_notification_v1(f.app, sizeof *out, mask, out, text, sizeof text,
                                                 &required);
}

static cui_bridge_tabs_reorder_notice_v1 take_source(fixture f, unsigned event_index,
                                                     unsigned source) {
    cui_bridge_notification_v1 out;
    assert(poll(f, CUI_BRIDGE_VALUE_TABS_REORDER_V1, &out) == CUI_BRIDGE_OK);
    assert(same(out.node, f.tabs) && out.node_kind == CUI_BRIDGE_TABS);
    assert(out.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           out.payload_kind == CUI_BRIDGE_PAYLOAD_TABS_REORDER);
    assert(out.legacy.type == CUI_BRIDGE_EVENT_REQUEST);
    assert(out.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           out.frame_sequence == f.app->last_core_frame);
    cui_bridge_tabs_reorder_notice_v1 request = out.payload.tabs_reorder;
    assert(request.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(request.source == source && request.event_index == event_index);
    return request;
}

static cui_bridge_tabs_reorder_notice_v1 take(fixture f, unsigned event_index) {
    return take_source(f, event_index, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
}

static void empty(fixture f) {
    cui_bridge_notification_v1 out;
    assert(poll(f, CUI_BRIDGE_VALUE_TABS_REORDER_V1 | CUI_BRIDGE_VALUE_SELECTION_V1, &out) ==
           CUI_BRIDGE_EMPTY);
}

static void accept_horizontal(void) {
    fixture f = setup(false, true);
    drag(f, 0, 2, true, true);
    step(f);
    cui_bridge_tabs_reorder_notice_v1 request = take(f, 2);
    assert(same(request.moved, f.tab[0]) && same(request.before, (cui_bridge_node){0}));
    order(f, 0, 1, 2);
    selection(f, 0);
    empty(f);

    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_OK);
    step(f);
    order(f, 1, 2, 0);
    selection(f, 0);
    empty(f);

    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[0], f.tab[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[0], (cui_bridge_node){0}) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[1], f.tab[2]) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[0], f.panel[2]) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[0], (cui_bridge_node){0, 1}) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node other = child(f, f.root, CUI_BRIDGE_TABS, "other-tabs", NULL);
    cui_bridge_node foreign = child(f, other, CUI_BRIDGE_ITEM, "foreign-tab", "Foreign");
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, f.tab[0], foreign) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, foreign, f.tab[0]) ==
           CUI_BRIDGE_INVALID_STATE);
    step(f);
    order(f, 1, 2, 0);
    selection(f, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void keep_final_drop(void) {
    fixture f = setup(true, true);
    drag(f, 2, 0, false, true);
    drag(f, 1, 2, true, false);
    step(f);
    cui_bridge_tabs_reorder_notice_v1 request = take(f, 2);
    assert(same(request.moved, f.tab[2]) && same(request.before, f.tab[0]));
    order(f, 0, 1, 2);
    empty(f);

    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_OK);
    step(f);
    order(f, 2, 0, 1);
    selection(f, 0);
    empty(f);
    pointer(f, CUI_BRIDGE_POINTER_UP, bounds(f, f.tab[2]), .8f);
    step(f);
    empty(f);

    drag(f, 1, 2, false, true);
    drag(f, 2, 1, true, true);
    step(f);
    request = take(f, 5);
    assert(same(request.moved, f.tab[2]) && same(request.before, (cui_bridge_node){0}));
    empty(f);

    drag(f, 1, 0, false, true);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.tab[1]) == CUI_BRIDGE_OK);
    request = take(f, 2);
    assert(same(request.moved, f.tab[1]) && same(request.before, f.tab[0]));
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_STALE_HANDLE);
    step(f);
    selection(f, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void compatible_and_cancelled(void) {
    fixture f = setup(false, false);
    drag(f, 0, 2, true, true);
    step(f);
    order(f, 0, 1, 2);
    empty(f);

    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tab[0], 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    step(f);
    drag(f, 0, 2, true, false);
    step(f);
    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 0) == CUI_BRIDGE_OK);
    pointer(f, CUI_BRIDGE_POINTER_UP, bounds(f, f.tab[2]), .8f);
    step(f);
    empty(f);

    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    step(f);
    drag(f, 0, 2, true, true);
    step(f);
    empty(f);

    assert(cui_bridge_set_disabled(f.app, f.tabs, 0) == CUI_BRIDGE_OK);
    step(f);
    drag(f, 0, 2, true, true);
    step(f);
    cui_bridge_event_ex legacy;
    char text[64];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(f.app, &legacy, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
    empty(f);
    drag(f, 0, 2, true, true);
    step(f);
    cui_bridge_notification_v1 out;
    assert(poll(f, 0, &out) == CUI_BRIDGE_EMPTY);
    empty(f);

    cui_bridge_rect target = bounds(f, f.tab[1]);
    pointer(f, CUI_BRIDGE_POINTER_DOWN, target, .5f);
    pointer(f, CUI_BRIDGE_POINTER_UP, target, .5f);
    drag(f, 0, 2, true, true);
    step(f);
    assert(poll(f, CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_TABS_REORDER_V1, &out) ==
           CUI_BRIDGE_OK);
    assert(out.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           out.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION);
    assert(same(out.payload.selected, f.tab[1]));
    (void)take(f, 4);
    selection(f, 1);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void pen(fixture f, cui_event_type type, cui_bridge_rect rect, float fraction) {
    assert(cui_queue_event(f.app->ui, (cui_event){
                                          .type = type,
                                          .pointer_type = CUI_POINTER_PEN,
                                          .pointer_device = 7,
                                          .x = rect.x + (f.vertical ? .5f : fraction) * rect.width,
                                          .y = rect.y + (f.vertical ? fraction : .5f) * rect.height,
                                      }));
}

static void autoscroll_reorder(bool vertical) {
    fixture f = setup(vertical, true);
    const cui_bridge_tabs_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = 1,
        .flags = CUI_BRIDGE_TABS_OVERFLOW_MENU_V1 | (vertical ? CUI_BRIDGE_TABS_VERTICAL_V1 : 0),
        .extent = 112,
    };
    assert(cui_bridge_tabs_set_layout_v1(f.app, f.tabs, &layout) == CUI_BRIDGE_OK);
    const char *const additional[] = {"Deployments", "Repositories", "Team members"};
    cui_bridge_node last = {0};
    for (size_t i = 0; i < sizeof additional / sizeof *additional; ++i)
        last = child(f, f.tabs, CUI_BRIDGE_ITEM, additional[i], additional[i]);
    step(f);
    step(f);
    bridge_tabs_owned *tabs = bridge_node(f.app, f.tabs)->tabs;
    cui_rect measured = tabs->scroll.viewport;
    const cui_bridge_rect viewport = {measured.x, measured.y, measured.w, measured.h};
    const cui_id source = bridge_node(f.app, f.tab[0])->id;
    assert(tabs->scroll.maximum > 30 && tabs->scroll.offset == 0);
    assert(!cui_core_previous_pointer_region(f.app->ui, bridge_node(f.app, last)->id));

    pointer(f, CUI_BRIDGE_POINTER_DOWN, bounds(f, f.tab[0]), .5f);
    pointer(f, CUI_BRIDGE_POINTER_MOVE, viewport, .98f);
    step(f);
    const float first_offset = tabs->scroll.offset;
    assert(tabs->drag.active && tabs->drag.drop_valid && first_offset > 0);
    assert(cui_needs_redraw(f.app->ui));
    for (int frame = 0; frame < 4; ++frame)
        step(f);
    assert(tabs->scroll.offset > first_offset && tabs->drag.candidate == source);
    empty(f);

    const float paused = tabs->scroll.offset;
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, viewport.x + viewport.width + 5,
                                    viewport.y + viewport.height + 5) == CUI_BRIDGE_OK);
    step(f);
    step(f);
    assert(tabs->drag.active && !tabs->drag.drop_valid && tabs->scroll.offset == paused);

    pointer(f, CUI_BRIDGE_POINTER_MOVE, viewport, .98f);
    for (unsigned frame = 0; frame < 180 && tabs->scroll.offset < tabs->scroll.maximum; ++frame)
        step(f);
    assert(tabs->scroll.offset == tabs->scroll.maximum && tabs->drag.active);
    step(f);
    assert(!cui_needs_redraw(f.app->ui) && tabs->drag.drop_valid && !tabs->drag.before);
    assert(!cui_core_previous_pointer_region(f.app->ui, source));
    assert(cui_core_previous_pointer_region(f.app->ui, bridge_node(f.app, last)->id));
    selection(f, 0);
    empty(f);

    pointer(f, CUI_BRIDGE_POINTER_UP, viewport, .98f);
    step(f);
    cui_bridge_tabs_reorder_notice_v1 request = take(f, 0);
    assert(same(request.moved, f.tab[0]) && same(request.before, (cui_bridge_node){0}));
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_OK);
    step(f);
    step(f);
    const cui_bridge_rect moved = bounds(f, f.tab[0]), previous = bounds(f, last);
    assert(vertical ? moved.y > previous.y : moved.x > previous.x);
    selection(f, 0);
    empty(f);

    pen(f, CUI_EVENT_POINTER_DOWN, moved, .5f);
    pen(f, CUI_EVENT_POINTER_MOVE, viewport, .02f);
    step(f);
    const float reverse = tabs->scroll.offset;
    assert(tabs->drag.active);
    for (int frame = 0; frame < 4; ++frame)
        step(f);
    assert(tabs->scroll.offset < reverse);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!tabs->drag.active);
    const float cancelled = tabs->scroll.offset;
    step(f);
    assert(tabs->scroll.offset == cancelled && !cui_needs_redraw(f.app->ui));
    pen(f, CUI_EVENT_POINTER_UP, viewport, .02f);
    step(f);
    selection(f, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void layout_changes_and_capacity(void) {
    fixture f = setup(true, true);
    drag(f, 0, 2, true, false);
    step(f);
    assert(cui_bridge_tabs_set_layout_v1(f.app, f.tabs, NULL) == CUI_BRIDGE_OK);
    pointer(f, CUI_BRIDGE_POINTER_UP, bounds(f, f.tab[2]), .8f);
    f.vertical = false;
    step(f);
    empty(f);
    order(f, 0, 1, 2);

    for (uint32_t i = 0; i < f.app->max_events; ++i) {
        drag(f, 0, 2, true, true);
        step(f);
    }
    drag(f, 0, 2, true, true);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);

    cui_bridge_notification_v1 out;
    uint64_t previous_frame = 0;
    for (uint32_t i = 0; i < f.app->max_events; ++i) {
        assert(poll(f, CUI_BRIDGE_VALUE_TABS_REORDER_V1, &out) == CUI_BRIDGE_OK);
        assert(out.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
               out.payload_kind == CUI_BRIDGE_PAYLOAD_TABS_REORDER);
        assert(out.frame_sequence > previous_frame);
        previous_frame = out.frame_sequence;
    }
    empty(f);
    step(f);
    order(f, 0, 1, 2);
    selection(f, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void chord(fixture f, bool next) {
    cui_bridge_key arrow = f.vertical ? (next ? CUI_BRIDGE_KEY_DOWN_ARROW : CUI_BRIDGE_KEY_UP_ARROW)
                                      : (next ? CUI_BRIDGE_KEY_RIGHT : CUI_BRIDGE_KEY_LEFT);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, arrow,
                                CUI_BRIDGE_MOD_ALT | CUI_BRIDGE_MOD_SHIFT, 0) == CUI_BRIDGE_OK);
}

static void keyboard_request(bool vertical) {
    fixture f = setup(vertical, false);
    assert(cui_bridge_tabs_set_keyboard_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_set_keyboard_reorder_v1(f.app, f.tabs, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_id focused = bridge_node(f.app, f.tab[0])->id;
    cui_focus(f.app->ui, focused);
    chord(f, true);
    step(f);
    cui_bridge_tabs_reorder_notice_v1 request =
        take_source(f, 0, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(same(request.moved, f.tab[0]) && same(request.before, f.tab[2]));
    order(f, 0, 1, 2);
    selection(f, 0);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_OK);
    step(f);
    order(f, 1, 0, 2);
    assert(cui_focused(f.app->ui) == focused);
    selection(f, 0);
    empty(f);

    /* With both inputs enabled, the later keydown overrides a drop. */
    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    drag(f, 0, 2, true, true);
    chord(f, false);
    step(f);
    request = take_source(f, 3, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(same(request.moved, f.tab[0]) && same(request.before, f.tab[1]));
    empty(f);
    order(f, 1, 0, 2);
    selection(f, 0);

    assert(cui_bridge_tabs_set_drag_reorder_v1(f.app, f.tabs, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_set_layout_v1(f.app, f.tabs, NULL) == CUI_BRIDGE_OK);
    f.vertical = false;
    step(f);
    chord(f, false);
    step(f);
    request = take_source(f, 0, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(same(request.moved, f.tab[0]) && same(request.before, f.tab[1]));
    empty(f);

    assert(cui_bridge_tabs_set_keyboard_reorder_v1(f.app, f.tabs, 0) == CUI_BRIDGE_OK);
    chord(f, false);
    step(f);
    selection(f, 1);
    cui_bridge_notification_v1 selected;
    assert(poll(f, CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_TABS_REORDER_V1, &selected) ==
               CUI_BRIDGE_OK &&
           selected.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void keep_unselected_focus_visible(void) {
    fixture f = setup(true, false);
    const cui_bridge_tabs_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = 1,
        .flags = CUI_BRIDGE_TABS_VERTICAL_V1 | CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1,
        .extent = 69,
    };
    assert(cui_bridge_tabs_set_layout_v1(f.app, f.tabs, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_set_keyboard_reorder_v1(f.app, f.tabs, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_id focused = bridge_node(f.app, f.tab[1])->id;
    cui_focus(f.app->ui, focused);
    step(f);
    assert(cui_focused(f.app->ui) == focused);
    bridge_tabs_owned *tabs = bridge_node(f.app, f.tabs)->tabs;
    float before = tabs->scroll.offset;
    chord(f, true);
    step(f);
    cui_bridge_tabs_reorder_notice_v1 request =
        take_source(f, 0, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(same(request.moved, f.tab[1]) && !request.before.slot && !request.before.generation);
    assert(cui_bridge_tabs_move_before_v1(f.app, f.tabs, request.moved, request.before) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(cui_focused(f.app->ui) == focused && tabs->scroll.offset > before);
    order(f, 0, 2, 1);
    selection(f, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

int main(void) {
    accept_horizontal();
    keep_final_drop();
    compatible_and_cancelled();
    autoscroll_reorder(false);
    autoscroll_reorder(true);
    layout_changes_and_capacity();
    keyboard_request(false);
    keyboard_request(true);
    keep_unselected_focus_visible();
    return 0;
}
