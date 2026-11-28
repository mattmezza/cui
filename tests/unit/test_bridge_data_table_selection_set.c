/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <string.h>

typedef cui_bridge_data_table_selection_pair_v1 pair;
static const char *headers[] = {"Subject", "Sender"};
static const char *cells[] = {"First", "Rivers", "Second", "Patel", "Third", "Green"};
static const uint32_t keys[] = {31, 11, UINT32_MAX};

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node owner, cui_bridge_kind kind,
                             const char *key) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, owner, kind, key, &node) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_app *open_app(cui_bridge_node *root, uint32_t limit) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 560,
                                        .height = 350,
                                        .max_events = limit};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    *root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace");
    return app;
}

static cui_bridge_node bind_table(cui_bridge_app *app, cui_bridge_node root, const char *key) {
    cui_bridge_node table = child(app, root, CUI_BRIDGE_DATA_TABLE, key);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 4) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_visual_size(app, table, 380, 166) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, keys, 3) ==
           CUI_BRIDGE_OK);
    return table;
}

static void frame(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void click_box(cui_bridge_app *app, cui_bridge_rect box) {
    float x = box.x + box.width * .5f, y = box.y + box.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void click_cell(cui_bridge_app *app, cui_bridge_node table, uint32_t row, uint32_t col) {
    cui_bridge_rect box;
    assert(cui_bridge_data_table_cell_bounds(app, table, row, col, &box) == CUI_BRIDGE_OK);
    click_box(app, box);
}

static void key(cui_bridge_app *app, cui_bridge_key keycode, uint32_t modifiers) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, keycode, modifiers, 0) == CUI_BRIDGE_OK);
}

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void expect_items(const pair *got, const pair *want, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i)
        assert(got[i].row == want[i].row && got[i].column == want[i].column);
}

static void expect_selection(cui_bridge_app *app, cui_bridge_node table, const pair *items,
                             uint32_t count) {
    pair actual[8];
    uint32_t required = UINT32_MAX;
    assert(cui_bridge_data_table_get_selection_set_v1(app, table, count ? actual : NULL, count,
                                                      &required) == CUI_BRIDGE_OK);
    assert(required == count);
    expect_items(actual, items, count);
}

typedef struct {
    cui_bridge_collection_notification_v1 item;
    uint32_t text_required, group_required;
    char text[128];
    cui_bridge_node buttons[4];
    pair previous[8], value[8];
    cui_bridge_data_table_set_buffers_v1 buffers;
} output;

static cui_bridge_status poll(cui_bridge_app *app, uint32_t mask, output *out) {
    return cui_bridge_poll_collection_notification_v1(
        app, sizeof out->item, mask, &out->item, out->text, sizeof out->text, &out->text_required,
        out->buttons, 4, &out->group_required, &out->buffers);
}

static void expect_event(cui_bridge_app *app, cui_bridge_node table, output *out, uint32_t mode,
                         uint32_t previous_primary, uint32_t primary, uint32_t source,
                         uint32_t event_index, const pair *previous, uint32_t before,
                         const pair *value, uint32_t after) {
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, out) == CUI_BRIDGE_OK);
    const cui_bridge_notification_v1 n = out->item.notification;
    assert(n.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET &&
           n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.node_kind == CUI_BRIDGE_DATA_TABLE &&
           n.schema_version == 1 && n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && n.frame_sequence &&
           same(n.node, table) && same(n.legacy.node, table) &&
           n.legacy.type == CUI_BRIDGE_EVENT_CHANGE && n.legacy.value == 0 && !n.legacy.checked &&
           !n.legacy.selected.slot && !n.text_length);
    assert(out->text_required == 1 && !out->text[0] && !out->group_required &&
           !out->item.button_group.mode);
    const cui_bridge_data_table_set_notice_v1 set = n.payload.data_table_set;
    assert(set.mode == mode && set.previous_row == previous_primary && set.row == primary &&
           set.source == source && set.event_index == event_index &&
           set.flags == (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(out->buffers.required_previous_count == before &&
           out->buffers.required_value_count == after);
    expect_items(out->previous, previous, before);
    expect_items(out->value, value, after);
}

static void initialize_output(output *out) {
    memset(out, 0, sizeof *out);
    out->buffers = (cui_bridge_data_table_set_buffers_v1){out->previous, out->value, 8, 8, 0, 0};
}

static void exact_sets_and_refresh(void) {
    cui_bridge_node root, table;
    cui_bridge_app *app = open_app(&root, 32);
    table = bind_table(app, root, "inbox");
    assert(
        !(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1));
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 4097) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    uint32_t required = 55;
    assert(cui_bridge_data_table_get_selection_set_v1(app, table, NULL, 0, &required) ==
               CUI_BRIDGE_INVALID_STATE &&
           required == 55);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    expect_selection(app, table, NULL, 0);
    frame(app);
    click_cell(app, table, 0, 0);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW, CUI_BRIDGE_MOD_SHIFT);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW, CUI_BRIDGE_MOD_SHIFT);
    key(app, CUI_BRIDGE_KEY_ENTER, CUI_BRIDGE_MOD_CTRL);
    frame(app);

    expect_selection(app, table, (pair[]){{31, 0}, {11, 0}}, 2);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 1) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 2) == CUI_BRIDGE_OK);
    pair sentinel = {77, 88};
    assert(cui_bridge_data_table_get_selection_set_v1(app, table, &sentinel, 1, &required) ==
               CUI_BRIDGE_CAPACITY &&
           required == 2);
    assert(sentinel.row == 77 && sentinel.column == 88);
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           row == UINT32_MAX && column == 0);

    /* Rebind after recording all events and before polling their borrowed buffers. */
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells,
                                           (uint32_t[]){UINT32_MAX, 11}, 2) == CUI_BRIDGE_OK);
    expect_selection(app, table, (pair[]){{11, 0}}, 1);
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, (uint32_t[]){11, 11},
                                           2) == CUI_BRIDGE_INVALID_ARGUMENT);
    expect_selection(app, table, (pair[]){{11, 0}}, 1);

    output out;
    initialize_output(&out);
    out.item.struct_size = 44;
    out.value[0] = sentinel;
    out.text[0] = '!';
    out.buffers.value_capacity = 0;
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_CAPACITY);
    assert(out.item.struct_size == 44 && out.text[0] == '!' && out.value[0].row == 77 &&
           out.buffers.required_previous_count == 0 && out.buffers.required_value_count == 1 &&
           out.text_required == 1 && out.group_required == 0);
    cui_bridge_notification_v1 legacy;
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof legacy, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &legacy, out.text,
               sizeof out.text, &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    out.buffers.value_capacity = 8;
    expect_event(app, table, &out, 0, 0, 31, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, NULL, 0,
                 (pair[]){{31, 0}}, 1);
    expect_event(app, table, &out, 0, 31, 11, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2,
                 (pair[]){{31, 0}}, 1, (pair[]){{11, 0}, {31, 0}}, 2);
    expect_event(app, table, &out, 0, 11, UINT32_MAX, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 3,
                 (pair[]){{11, 0}, {31, 0}}, 2, (pair[]){{11, 0}, {31, 0}, {UINT32_MAX, 0}}, 3);
    expect_event(app, table, &out, 0, UINT32_MAX, UINT32_MAX,
                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 4,
                 (pair[]){{11, 0}, {31, 0}, {UINT32_MAX, 0}}, 3, (pair[]){{11, 0}, {31, 0}}, 2);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           out.item.notification.payload.table.row == UINT32_MAX &&
           !out.buffers.required_previous_count && !out.buffers.required_value_count);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);

    pair supplied[] = {{UINT32_MAX, 0}, {11, 0}};
    assert(cui_bridge_data_table_replace_selection_set_v1(app, table, supplied, 2) ==
           CUI_BRIDGE_OK);
    supplied[0].row = 890;
    expect_selection(app, table, (pair[]){{UINT32_MAX, 0}, {11, 0}}, 2);
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           row == 11 && column == 0);
    assert(cui_bridge_data_table_replace_selection_set_v1(app, table, supplied, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_replace_selection_set_v1(app, table, (pair[]){{11, 0}, {11, 0}},
                                                          2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_replace_selection_set_v1(app, table, (pair[]){{11, 1}}, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    expect_selection(app, table, (pair[]){{UINT32_MAX, 0}, {11, 0}}, 2);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);

    /* The old axes and positional setters silently clear the opted-in set. */
    assert(cui_bridge_data_table_set_selection_mode(app, table, 2) == CUI_BRIDGE_OK);
    expect_selection(app, table, NULL, 0);
    frame(app);
    click_cell(app, table, 0, 0);
    key(app, CUI_BRIDGE_KEY_RIGHT, CUI_BRIDGE_MOD_SHIFT);
    frame(app);
    expect_selection(app, table, (pair[]){{UINT32_MAX, 1}, {UINT32_MAX, 2}}, 2);
    assert(cui_bridge_data_table_set(app, table, headers, 2, cells, 3) == CUI_BRIDGE_OK);
    expect_selection(app, table, NULL, 0);
    /* Disabling leaves historical records in the collection poll. */
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 0) == CUI_BRIDGE_OK);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK);
    assert(out.item.notification.payload.data_table_set.column == 1);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK);
    assert(out.item.notification.payload.data_table_set.column == 2);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void mixed_queue_and_disabled(void) {
    cui_bridge_node root;
    cui_bridge_app *app = open_app(&root, 32);
    cui_bridge_node table = bind_table(app, root, "inbox");
    cui_bridge_node group = child(app, root, CUI_BRIDGE_BUTTON_GROUP, "group");
    cui_bridge_node button = child(app, group, CUI_BRIDGE_BUTTON, "mode");
    assert(cui_bridge_set_text(app, button, "Mode") == CUI_BRIDGE_OK);
    assert(cui_bridge_button_group_set_selection_v1(app, group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1,
                                                    NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    frame(app);
    click_cell(app, table, 0, 0);
    cui_bridge_rect button_box;
    assert(cui_bridge_node_bounds(app, button, &button_box) == CUI_BRIDGE_OK);
    click_box(app, button_box);
    frame(app);
    output out;
    initialize_output(&out);
    uint32_t mask =
        CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
    assert(poll(app, mask, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET);
    assert(poll(app, mask, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           out.item.notification.kind == CUI_BRIDGE_NOTIFY_ACTIVATE);
    assert(poll(app, mask, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, mask, &out) == CUI_BRIDGE_OK && same(out.item.notification.node, button));
    assert(poll(app, mask, &out) == CUI_BRIDGE_OK && same(out.item.notification.node, group) &&
           out.group_required == 1 && out.item.button_group.selected_count == 1 &&
           same(out.buttons[0], button));
    assert(poll(app, mask, &out) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(app, table, 1) == CUI_BRIDGE_OK);
    frame(app);
    click_cell(app, table, 1, 0);
    frame(app);
    assert(poll(app, mask, &out) == CUI_BRIDGE_EMPTY);
    expect_selection(app, table, (pair[]){{31, 0}}, 1);
    assert(cui_bridge_set_disabled(app, table, 0) == CUI_BRIDGE_OK);
    frame(app);
    click_cell(app, table, 1, 0);
    frame(app);
    cui_bridge_notification_v1 legacy;
    assert(cui_bridge_poll_notification_v1(app, sizeof legacy, &legacy, out.text, sizeof out.text,
                                           &out.text_required) == CUI_BRIDGE_OK &&
           legacy.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, mask, &out) == CUI_BRIDGE_EMPTY);

    click_cell(app, table, 0, 0);
    frame(app);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
    assert(poll(app, mask, &out) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void exhaustion(void) {
    cui_bridge_node root;
    cui_bridge_app *app = open_app(&root, 1);
    cui_bridge_node table = bind_table(app, root, "inbox");
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    frame(app);
    click_cell(app, table, 0, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    expect_selection(app, table, (pair[]){{31, 0}}, 1);
    click_cell(app, table, 1, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    expect_selection(app, table, (pair[]){{11, 0}}, 1);
    output out;
    initialize_output(&out);
    expect_event(app, table, &out, 0, 0, 31, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, NULL, 0,
                 (pair[]){{31, 0}}, 1);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);
    click_cell(app, table, 0, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    /* Destroy with undrained set storage and with an active multi-selection. */
    cui_bridge_destroy(app);
}

static void rejected_range_keeps_applied_changes(void) {
    cui_bridge_node root;
    cui_bridge_app *app = open_app(&root, 32);
    cui_bridge_node table = bind_table(app, root, "inbox");
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    frame(app);
    click_cell(app, table, 0, 0);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW, CUI_BRIDGE_MOD_SHIFT);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW, CUI_BRIDGE_MOD_SHIFT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    expect_selection(app, table, (pair[]){{31, 0}, {11, 0}}, 2);
    output out;
    initialize_output(&out);
    expect_event(app, table, &out, 0, 0, 31, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, NULL, 0,
                 (pair[]){{31, 0}}, 1);
    expect_event(app, table, &out, 0, 31, 11, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2,
                 (pair[]){{31, 0}}, 1, (pair[]){{11, 0}, {31, 0}}, 2);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK &&
           out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           out.item.notification.payload.table.row == 11);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);

    const char *single_column[] = {"Third", "Second", "First"};
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 1, single_column, keys, 3) ==
           CUI_BRIDGE_OK);
    expect_selection(app, table, NULL, 0);
    frame(app);
    click_cell(app, table, 2, 0);
    frame(app);
    expect_event(app, table, &out, 0, 0, UINT32_MAX, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1,
                 NULL, 0, (pair[]){{UINT32_MAX, 0}}, 1);
    cui_bridge_destroy(app);
}

static void column_ranges_and_independent_capture(void) {
    cui_bridge_node root;
    cui_bridge_app *app = open_app(&root, 32);
    cui_bridge_node table = bind_table(app, root, "inbox");
    assert(cui_bridge_data_table_set_selection_mode(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, table, 2) == CUI_BRIDGE_OK);
    frame(app);
    cui_bridge_rect header;
    assert(cui_bridge_data_table_header_bounds(app, table, 0, &header) == CUI_BRIDGE_OK);
    click_box(app, header);
    frame(app);
    expect_selection(app, table, (pair[]){{0, 1}}, 1);
    output out;
    initialize_output(&out);
    for (unsigned i = 0; i < 2; ++i)
        assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_OK &&
               out.item.notification.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, &out) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_data_table_set_selection_set_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_RIGHT, CUI_BRIDGE_MOD_SHIFT);
    frame(app);
    expect_selection(app, table, (pair[]){{0, 1}, {0, 2}}, 2);
    expect_event(app, table, &out, 1, 0, 0, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0,
                 (pair[]){{0, 1}}, 1, (pair[]){{0, 1}, {0, 2}}, 2);
    assert(out.item.notification.payload.data_table_set.previous_column == 1 &&
           out.item.notification.payload.data_table_set.column == 2);
    cui_bridge_destroy(app);
}

static void selection_budget(void) {
    cui_bridge_node root;
    cui_bridge_app *app = open_app(&root, 32);
    cui_bridge_node tables[22];
    for (size_t i = 0; i < sizeof tables / sizeof *tables; ++i) {
        char id[3] = {'t', (char)('a' + i), 0};
        tables[i] = bind_table(app, root, id);
        cui_bridge_status status = i == 21 ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_OK;
        assert(cui_bridge_data_table_configure_multi_selection_v1(app, tables[i], 4096) == status);
    }
    assert(cui_bridge_node_remove(app, tables[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_multi_selection_v1(app, tables[21], 4096) ==
           CUI_BRIDGE_OK);
    cui_bridge_destroy(app);
}

int main(void) {
    exact_sets_and_refresh();
    mixed_queue_and_disabled();
    exhaustion();
    rejected_range_keeps_applied_changes();
    column_ranges_and_independent_capture();
    selection_budget();
    return 0;
}
