/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *name) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, name, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_app *create(cui_bridge_node *root) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 680,
                                  .height = 700};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    *root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    return app;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void key(cui_bridge_app *app, cui_bridge_key code, uint32_t modifiers, uint32_t repeat) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, code, modifiers, repeat) ==
           CUI_BRIDGE_OK);
}

static void click(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect r;
    assert(cui_bridge_node_bounds(app, node, &r) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, r.x + 10, r.y + 10) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, r.x + 10, r.y + 10) ==
           CUI_BRIDGE_OK);
}

static void selection(cui_bridge_app *app, cui_bridge_node node, size_t anchor, size_t cursor) {
    cui_edit_state state = cui_edit_get_state(bridge_node(app, node)->edit);
    assert(state.anchor == anchor && state.cursor == cursor);
}

static void text(cui_bridge_app *app, cui_bridge_node node, const char *expected) {
    char buffer[64];
    uint32_t needed;
    assert(cui_bridge_get_text(app, node, buffer, sizeof buffer, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(buffer, expected));
}

static void empty(cui_bridge_app *app) {
    cui_bridge_event_ex event;
    char buffer[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, buffer, sizeof buffer, &needed) ==
           CUI_BRIDGE_EMPTY);
}

static void check_change(cui_bridge_app *app, cui_bridge_node node, const char *expected) {
    cui_bridge_event_ex event;
    char buffer[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, buffer, sizeof buffer, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == node.slot &&
           event.node.generation == node.generation && !strcmp(buffer, expected));
    empty(app);
}

static void check_field(cui_bridge_kind kind, bool form) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node parent = root;
    if (form) {
        parent = child(app, root, CUI_BRIDGE_FORM, "form");
        parent = child(app, parent, CUI_BRIDGE_ITEM, "field");
    }
    cui_bridge_node field = child(app, parent, kind, "field text");
    assert(cui_bridge_set_text(app, field, "alpha beta") == CUI_BRIDGE_OK);
    step(app);
    click(app, field);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    selection(app, field, 0, 10); /* Existing default, including when focus changes in the frame. */
    empty(app);

    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    text(app, field, "alpha beta");
    selection(app, field, 0, 10);
    empty(app);

    key(app, CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_META, 0);
    step(app);
    selection(app, field, 0, 0);
    key(app, CUI_BRIDGE_KEY_RIGHT, CUI_BRIDGE_MOD_META | CUI_BRIDGE_MOD_SHIFT, 0);
    step(app);
    selection(app, field, 0, 10);
    empty(app);

    cui_bridge_key_chord_v1 keys[] = {{CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL},
                                      {CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_CTRL},
                                      {CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_META},
                                      {CUI_BRIDGE_KEY_HOME, 0}};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, field, keys, 4) == CUI_BRIDGE_OK);
    selection(app, field, 0, 10);
    keys[0] = (cui_bridge_key_chord_v1){CUI_BRIDGE_KEY_END, 0};
    keys[1] = (cui_bridge_key_chord_v1){CUI_BRIDGE_KEY_TAB, 0};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, field, keys, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    key(app, CUI_BRIDGE_KEY_END, 0, 0);
    key(app, CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_CTRL, 1);
    key(app, CUI_BRIDGE_KEY_HOME, 0, 0);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    key(app, CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_META, 0);
    step(app);
    selection(app, field, 10, 10);
    assert(cui_event_consumed(app->ui, 1) && cui_event_consumed(app->ui, 2) &&
           cui_event_consumed(app->ui, 3) && cui_event_consumed(app->ui, 4));
    empty(app);

    key(app, CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_META | CUI_BRIDGE_MOD_SHIFT, 0);
    step(app);
    selection(app, field, 10, 0);
    key(app, CUI_BRIDGE_KEY_END, 0, 0);
    key(app, CUI_BRIDGE_KEY_LEFT, CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_SHIFT, 0);
    step(app);
    selection(app, field, 10, 6);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_META, 0);
    step(app);
    selection(app, field, 0, 10);
    key(app, CUI_BRIDGE_KEY_END, 0, 0);
    key(app, CUI_BRIDGE_KEY_LEFT, 0, 0);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    step(app);
    text(app, field, "alpha bet!a");
    check_change(app, field, "alpha bet!a");

    assert(cui_bridge_set_suppressed_edit_keys_v1(app, field, NULL, 0) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    assert(cui_bridge_queue_text(app, "restored") == CUI_BRIDGE_OK);
    step(app);
    text(app, field, "restored");
    check_change(app, field, "restored");

    /* Mirroring a Change keeps undo history. A chord override only suppresses its match. */
    assert(cui_bridge_set_text(app, field, "restored") == CUI_BRIDGE_OK);
    const cui_bridge_key_chord_v1 undo = {CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, field, &undo, 1) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    text(app, field, "restored");
    empty(app);
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_META, 0);
    step(app);
    check_change(app, field, "alpha bet!a");
    selection(app, field, 0, 11);

    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_SHIFT, 0);
    step(app);
    check_change(app, field, "restored");
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_META, 0);
    step(app);
    check_change(app, field, "alpha bet!a");
    key(app, CUI_BRIDGE_KEY_Y, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    check_change(app, field, "restored");
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_META, 0);
    step(app);
    check_change(app, field, "alpha bet!a");

    assert(cui_bridge_set_text(app, field, "new value") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_META, 0);
    key(app, CUI_BRIDGE_KEY_Y, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    text(app, field, "new value");
    empty(app);
    cui_bridge_destroy(app);
}

static void check_routed_focus(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node first = child(app, root, CUI_BRIDGE_INPUT, "first");
    cui_bridge_node second = child(app, root, CUI_BRIDGE_INPUT, "second");
    assert(cui_bridge_set_text(app, first, "first value") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, second, "second value") == CUI_BRIDGE_OK);
    const cui_bridge_key_chord_v1 ctrl_a = {CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, first, &ctrl_a, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, first);
    key(app, CUI_BRIDGE_KEY_END, 0, 0);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    assert(cui_bridge_queue_text(app, "!") == CUI_BRIDGE_OK);
    click(app, second);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    assert(cui_bridge_queue_text(app, "other") == CUI_BRIDGE_OK);
    step(app);
    text(app, first, "first value!");
    text(app, second, "other");
    cui_bridge_event_ex event;
    char buffer[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, buffer, sizeof buffer, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == first.slot &&
           !strcmp(buffer, "first value!"));
    check_change(app, second, "other");

    assert(cui_bridge_node_remove(app, first) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, first, &ctrl_a, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement = child(app, root, CUI_BRIDGE_INPUT, "replacement");
    assert(replacement.slot == first.slot && replacement.generation != first.generation);
    assert(cui_bridge_set_text(app, replacement, "replacement") == CUI_BRIDGE_OK);
    step(app);
    click(app, replacement);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    selection(app, replacement, 0, 11);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_bounded_history(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node field = child(app, root, CUI_BRIDGE_INPUT, "draft");
    step(app);
    click(app, field);
    step(app);

    char expected[9] = {0};
    for (size_t i = 0; i < sizeof expected - 1; ++i) {
        /* A caret command ends the previous typing group. */
        key(app, CUI_BRIDGE_KEY_END, 0, 0);
        assert(cui_bridge_queue_text(app, "x") == CUI_BRIDGE_OK);
        expected[i] = 'x';
        step(app);
        check_change(app, field, expected);
    }
    for (size_t remaining = 8; remaining > 2; --remaining) {
        key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL, 0);
        expected[remaining - 1] = 0;
        step(app);
        check_change(app, field, expected);
    }
    key(app, CUI_BRIDGE_KEY_Z, CUI_BRIDGE_MOD_CTRL, 0);
    step(app);
    text(app, field, "xx");
    empty(app);
    cui_bridge_destroy(app);
}

static void check_number_and_validation(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node number = child(app, root, CUI_BRIDGE_NUMBER_INPUT, "quantity");
    assert(cui_bridge_set_value(app, number, 12.5) == CUI_BRIDGE_OK);
    const cui_bridge_key_chord_v1 keys[] = {{CUI_BRIDGE_KEY_UP_ARROW, 0},
                                            {CUI_BRIDGE_KEY_BACKSPACE, 0},
                                            {CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL}};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number, keys, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, root, keys, 3) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number, NULL, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number, keys,
                                                  CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1 + 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number,
                                                  &(cui_bridge_key_chord_v1){CUI_BRIDGE_KEY_A, 0},
                                                  1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_suppressed_edit_keys_v1(
               app, number, &(cui_bridge_key_chord_v1){CUI_BRIDGE_KEY_END, 16}, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number,
                                                  &(cui_bridge_key_chord_v1){UINT32_MAX, 0},
                                                  1) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    click(app, number);
    key(app, CUI_BRIDGE_KEY_END, 0, 0);
    key(app, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0);
    key(app, CUI_BRIDGE_KEY_BACKSPACE, 0, 1);
    key(app, CUI_BRIDGE_KEY_UP_ARROW, 0, 0);
    step(app);
    double value;
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value == 12.5);
    empty(app);

    assert(cui_bridge_set_suppressed_edit_keys_v1(app, number, NULL, 0) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_UP_ARROW, 0, 0);
    step(app);
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value > 12.5);
    cui_bridge_event_ex event;
    char buffer[64];
    uint32_t needed;
    assert(cui_bridge_poll_event_ex(app, &event, buffer, sizeof buffer, &needed) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == number.slot &&
           event.value == value);
    empty(app);
    cui_bridge_destroy(app);
}

static void check_other_input_paths(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(&root);
    cui_bridge_node field = child(app, root, CUI_BRIDGE_INPUT, "field");
    const cui_bridge_key_chord_v1 suppressed = {CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL};
    assert(cui_bridge_set_suppressed_edit_keys_v1(app, field, &suppressed, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, field);
    step(app);
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                .key = CUI_KEY_A,
                                                .modifiers = CUI_MOD_CTRL,
                                                .ime_composing = true}));
    assert(cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                                .key = CUI_KEY_A,
                                                .modifiers = CUI_MOD_CTRL,
                                                .prefer_character_input = true}));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "a") == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_event_consumed(app->ui, 0) && !cui_event_consumed(app->ui, 1) &&
           !cui_event_consumed(app->ui, 2));
    text(app, field, "a");
    check_change(app, field, "a");
    cui_bridge_destroy(app);
}

int main(void) {
    check_field(CUI_BRIDGE_INPUT, false);
    check_field(CUI_BRIDGE_TEXTAREA, false);
    check_field(CUI_BRIDGE_EDITOR, false);
    check_field(CUI_BRIDGE_INPUT_GROUP, false);
    check_field(CUI_BRIDGE_INPUT, true);
    check_bounded_history();
    check_routed_focus();
    check_number_and_validation();
    check_other_input_paths();
    return 0;
}
