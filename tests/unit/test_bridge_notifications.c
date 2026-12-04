/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
/* Freeze the old public record layout independently of the new schema. */
typedef struct {
    cui_bridge_event_type type;
    cui_bridge_node node;
    uint64_t frame_sequence;
} old_event;
typedef struct {
    cui_bridge_event_type type;
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t checked;
    double value;
    uint32_t text_length;
    cui_bridge_node selected;
} old_event_ex;
_Static_assert(CUI_BRIDGE_ABI_VERSION == 1u, "legacy ABI version changed");
_Static_assert(sizeof(old_event) == sizeof(cui_bridge_event), "legacy event size changed");
_Static_assert(sizeof(old_event_ex) == sizeof(cui_bridge_event_ex), "legacy extended size changed");
_Static_assert(offsetof(old_event_ex, value) == offsetof(cui_bridge_event_ex, value),
               "legacy offset changed");
_Static_assert(offsetof(old_event_ex, selected) == offsetof(cui_bridge_event_ex, selected),
               "legacy offset changed");
typedef union {
    double scalar;
    uint32_t words[5];
} old_value;
_Static_assert(sizeof(old_value) == sizeof(cui_bridge_notification_value_v1),
               "V1 payload size changed");
_Static_assert(_Alignof(old_value) == _Alignof(cui_bridge_notification_value_v1),
               "V1 payload alignment changed");
static cui_bridge_app *create(uint32_t max_events, cui_bridge_node *root) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 3000,
                                  .height = 1000,
                                  .max_events = max_events};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", root) ==
           CUI_BRIDGE_OK);
    return app;
}
static cui_bridge_node node(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                            const char *key) {
    cui_bridge_node value;
    assert(cui_bridge_node_create(app, parent, kind, key, &value) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, value, key) == CUI_BRIDGE_OK);
    return value;
}
static void queue_click(cui_bridge_app *app, cui_bridge_rect bounds) {
    float x = bounds.x + bounds.width * .5f, y = bounds.y + bounds.height * .5f;
    assert(bounds.width > 0 && bounds.height > 0);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}
static void press(cui_bridge_app *app, cui_bridge_node target, cui_bridge_status expected) {
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, target, &bounds) == CUI_BRIDGE_OK);
    queue_click(app, bounds);
    assert(cui_bridge_step(app, .016f) == expected);
}
static cui_bridge_notification_v1 poll(cui_bridge_app *app, char *text, uint32_t capacity) {
    cui_bridge_notification_v1 result;
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof result, &result, text, capacity,
                                           &required) == CUI_BRIDGE_OK);
    assert(result.struct_size == sizeof result && result.schema_version == 1);
    assert(required == result.text_length + 1 && result.legacy.text_length == result.text_length);
    assert(result.node.slot == result.legacy.node.slot &&
           result.node.generation == result.legacy.node.generation);
    assert(result.frame_sequence == result.legacy.frame_sequence);
    return result;
}
static void booleans_and_queue(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(2, &root);
    cui_bridge_node check = node(app, root, CUI_BRIDGE_CHECKBOX, "check");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, check, CUI_BRIDGE_OK);
    press(app, check, CUI_BRIDGE_OK);
    press(app, check, CUI_BRIDGE_CAPACITY);
    uint32_t checked;
    assert(cui_bridge_get_checked(app, check, &checked) == CUI_BRIDGE_OK && checked == 1);
    char text[4097];
    cui_bridge_notification_v1 first = poll(app, text, sizeof text);
    assert(first.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           first.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN);
    assert(first.node_kind == CUI_BRIDGE_CHECKBOX && first.payload.boolean_value == 1 &&
           first.legacy.checked == 1);
    assert(first.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && !text[0]);
    cui_bridge_event_ex second;
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &second, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(second.checked == 0 && second.frame_sequence > first.frame_sequence);
    cui_bridge_notification_v1 sentinel;
    memset(&sentinel, 0xa5, sizeof sentinel);
    cui_bridge_notification_v1 before = sentinel;
    strcpy(text, "unchanged");
    required = 77;
    assert(cui_bridge_poll_notification_v1(app, sizeof sentinel, &sentinel, text, sizeof text,
                                           &required) == CUI_BRIDGE_EMPTY);
    assert(!memcmp(&sentinel, &before, sizeof before) && required == 77 &&
           !strcmp(text, "unchanged"));
    cui_bridge_destroy(app);
    assert(first.payload.boolean_value == 1); /* owned scalar snapshot survives app */

    app = create(8, &root);
    cui_bridge_kind kinds[] = {CUI_BRIDGE_SWITCH, CUI_BRIDGE_TOGGLE};
    for (size_t i = 0; i < 2; ++i) {
        cui_bridge_node control = node(app, root, kinds[i], i ? "toggle" : "switch");
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        press(app, control, CUI_BRIDGE_OK);
        first = poll(app, text, sizeof text);
        assert(first.node_kind == (uint32_t)kinds[i] &&
               first.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN);
        assert(first.payload.boolean_value == 1);
    }
    cui_bridge_destroy(app);
}
static void legacy_text_and_stale(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node button = node(app, root, CUI_BRIDGE_BUTTON, "button");
    cui_bridge_node input = node(app, root, CUI_BRIDGE_INPUT, "input");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, button, CUI_BRIDGE_OK);
    press(app, input, CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "\xc3\xa9") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    /* Discard stale origin first, then preserve the next live event on CAPACITY. */
    assert(cui_bridge_node_remove(app, button) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = node(app, root, CUI_BRIDGE_BUTTON, "replacement");
    assert(replacement.slot == button.slot && replacement.generation != button.generation);
    cui_bridge_notification_v1 result, before;
    memset(&result, 0xa5, sizeof result);
    before = result;
    char text[4097] = "old";
    uint32_t required = 99;
    assert(cui_bridge_poll_notification_v1(app, sizeof result - 1, &result, text, sizeof text,
                                           &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!memcmp(&result, &before, sizeof result) && required == 99 && !strcmp(text, "old"));
    assert(cui_bridge_poll_notification_v1(app, sizeof result, NULL, text, sizeof text,
                                           &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_poll_notification_v1(app, sizeof result, &result, text, sizeof text, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_poll_notification_v1(app, sizeof result, &result, text, 1, &required) ==
           CUI_BRIDGE_CAPACITY);
    assert(required > 1 && !memcmp(&result, &before, sizeof result) && !strcmp(text, "old"));
    assert(cui_bridge_poll_notification_v1(app, sizeof result, &result, NULL, 0, &required) ==
           CUI_BRIDGE_CAPACITY);
    uint32_t exact = required;
    result = poll(app, text, exact);
    assert(result.node.slot == input.slot && result.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY);
    assert(result.node_kind == CUI_BRIDGE_INPUT && strstr(text, "\xc3\xa9"));
    char saved[4097];
    strcpy(saved, text);
    assert(cui_bridge_set_text(app, input, "later") == CUI_BRIDGE_OK);
    assert(!strcmp(text, saved));
    /* Old filtered poll and V1 share consumption, without replay. */
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, replacement, CUI_BRIDGE_OK);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_OK &&
           legacy.node.generation == replacement.generation);
    press(app, replacement, CUI_BRIDGE_OK);
    result = poll(app, text, sizeof text);
    assert(result.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           result.payload_kind == CUI_BRIDGE_PAYLOAD_NONE);
    assert(result.node.generation == replacement.generation);
    assert(cui_bridge_set_text(app, input, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, input, CUI_BRIDGE_OK);
    char maximum[4097];
    memset(maximum, 'x', 4096);
    maximum[4096] = 0;
    assert(cui_bridge_queue_text(app, maximum) == CUI_BRIDGE_OK);
    maximum[0] = 'z'; /* queued input owns its bytes before bridge snapshotting */
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_notification_v1(app, sizeof result, &result, text, 4096, &required) ==
           CUI_BRIDGE_CAPACITY);
    assert(required == 4097);
    result = poll(app, text, sizeof text);
    assert(result.text_length == 4096 && result.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY);
    assert(text[0] == 'x' && text[4095] == 'x' && text[4096] == 0);
    cui_bridge_destroy(app);
    assert(strstr(saved, "\xc3\xa9"));
}
static void tables(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(32, &root);
    cui_bridge_node table = node(app, root, CUI_BRIDGE_DATA_TABLE, "table");
    const char *headers[16], *cells[16];
    for (size_t i = 0; i < 16; ++i) {
        headers[i] = "Header";
        cells[i] = "Cell";
    }
    assert(cui_bridge_data_table_set(app, table, headers, 16, cells, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 2800, 150) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    for (uint32_t column = 0; column < 16; ++column) {
        cui_bridge_rect cell;
        assert(cui_bridge_data_table_cell_bounds(app, table, 0, column, &cell) == CUI_BRIDGE_OK);
        queue_click(app, cell);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    }
    char text[4097];
    for (uint32_t column = 1; column <= 16; ++column) {
        cui_bridge_notification_v1 result = poll(app, text, sizeof text);
        assert(result.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
               result.node_kind == CUI_BRIDGE_DATA_TABLE);
        assert(result.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION);
        assert(result.payload.table.row == 1 && result.payload.table.column == column);
        assert(result.legacy.checked == column && result.legacy.value == 1);
        char expected[32];
        snprintf(expected, sizeof expected, "\"column\":%u", column);
        assert(strstr(text, expected));
    }
    cui_bridge_rect header;
    assert(cui_bridge_data_table_header_bounds(app, table, 15, &header) == CUI_BRIDGE_OK);
    queue_click(app, header);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 sorted = poll(app, text, sizeof text);
    assert(sorted.payload.table.reason == CUI_BRIDGE_TABLE_SORT &&
           sorted.payload.table.sort_column == 16);
    assert(sorted.payload.table.sort_direction != 0 && strstr(text, "\"reason\":\"sort\""));
    cui_bridge_destroy(app);
}
static const char *const interaction_headers[] = {"Name", "Status"};
static const char *const interaction_cells[] = {"Notes", "Draft", "Guide", "Ready"};
static const uint32_t interaction_keys[] = {11, UINT32_MAX};
static const uint32_t table_mask = CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;

static void bind_interaction_table(cui_bridge_app *app, cui_bridge_node table) {
    assert(cui_bridge_data_table_set_keyed(app, table, interaction_headers, 2, interaction_cells,
                                           interaction_keys, 2) == CUI_BRIDGE_OK);
}

static cui_bridge_data_table_interaction_v1
poll_table_interaction(cui_bridge_app *app, cui_bridge_node table, uint32_t kind, uint32_t reason,
                       uint32_t source, uint32_t index, uint64_t *frame) {
    cui_bridge_notification_v1 notice;
    char text[1] = {'x'};
    uint32_t required = 0;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, table_mask, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == kind && notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION);
    assert(notice.node.slot == table.slot && notice.node.generation == table.generation);
    assert(notice.node_kind == CUI_BRIDGE_DATA_TABLE &&
           notice.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    assert(!notice.text_length && !text[0] && required == 1 && !notice.legacy.checked &&
           notice.legacy.value == 0 && !notice.legacy.selected.slot);
    assert((uint32_t)notice.legacy.type ==
           (kind == CUI_BRIDGE_NOTIFY_REQUEST ? CUI_BRIDGE_NOTIFY_CHANGE : kind));
    assert(notice.frame_sequence != 0 && notice.legacy.frame_sequence == notice.frame_sequence);
    if (*frame)
        assert(*frame == notice.frame_sequence);
    *frame = notice.frame_sequence;
    cui_bridge_data_table_interaction_v1 interaction = notice.payload.data_table_interaction;
    assert(interaction.reason == reason && !interaction.reserved && interaction.source == source);
    assert(interaction.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(interaction.event_index == index);
    return interaction;
}

static void assert_table_queue_empty(cui_bridge_app *app) {
    cui_bridge_notification_v1 notice;
    char text[128];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, table_mask, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static void table_interactions(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(32, &root);
    cui_bridge_node table = node(app, root, CUI_BRIDGE_DATA_TABLE, "files");
    assert(cui_bridge_notification_value_payloads_v1() & table_mask);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_set_interactions_v1(app, root, 1) == CUI_BRIDGE_INVALID_STATE);
    bind_interaction_table(app, table);
    assert(cui_bridge_data_table_set_selection_mode(app, table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect first, second, header;
    assert(cui_bridge_data_table_cell_bounds(app, table, 0, 0, &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_bounds(app, table, 1, 1, &second) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_header_bounds(app, table, 1, &header) == CUI_BRIDGE_OK);
    queue_click(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    char text[128];
    cui_bridge_notification_v1 snapshot;
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof snapshot, table_mask, &snapshot, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(snapshot.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert_table_queue_empty(app);

    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    bind_interaction_table(app, table);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert_table_queue_empty(app);
    queue_click(app, second);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    queue_click(app, header);
    queue_click(app, header);
    assert(cui_bridge_queue_pointer_button_v1(
               app, CUI_BRIDGE_POINTER_DOWN, CUI_BRIDGE_POINTER_SECONDARY,
               header.x + header.width * .5f, header.y + header.height * .5f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    uint64_t frame = 0;
    memset(&snapshot, 0x61, sizeof snapshot);
    const cui_bridge_notification_v1 original = snapshot;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof snapshot, table_mask, &snapshot, NULL,
                                                 0, &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !memcmp(&snapshot, &original, sizeof snapshot));
    cui_bridge_data_table_interaction_v1 value =
        poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_CHANGE,
                               CUI_BRIDGE_DATA_TABLE_SELECTION_V1, pointer, 1, &frame);
    assert(value.value.selection.previous_row == 11 && value.value.selection.row == UINT32_MAX &&
           value.value.selection.previous_column == 1 && value.value.selection.column == 2 &&
           value.value.selection.mode == 2 && !value.value.selection.reserved);
    value = poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_ACTIVATE,
                                   CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1, pointer, 1, &frame);
    assert(value.value.target.row == UINT32_MAX && value.value.target.column == 2 &&
           value.value.target.area == CUI_BRIDGE_DATA_TABLE_CELL_V1);
    value = poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_ACTIVATE,
                                   CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1,
                                   CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2, &frame);
    assert(value.value.target.row == UINT32_MAX && value.value.target.column == 2);
    value = poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_CHANGE,
                                   CUI_BRIDGE_DATA_TABLE_SORT_V1, pointer, 4, &frame);
    assert(!value.value.sort.previous_column && !value.value.sort.previous_direction &&
           value.value.sort.column == 2 && value.value.sort.direction == 1);
    value = poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_CHANGE,
                                   CUI_BRIDGE_DATA_TABLE_SORT_V1, pointer, 6, &frame);
    assert(value.value.sort.previous_column == 2 && value.value.sort.previous_direction == 1 &&
           value.value.sort.column == 2 && value.value.sort.direction == 2);
    value = poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_REQUEST,
                                   CUI_BRIDGE_DATA_TABLE_CONTEXT_V1, pointer, 7, &frame);
    assert(!value.value.target.row && value.value.target.column == 2 &&
           value.value.target.area == CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1 &&
           !value.value.target.reserved);
    cui_bridge_notification_v1 summary = poll(app, text, sizeof text);
    assert(summary.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           summary.payload.table.row == UINT32_MAX && summary.payload.table.sort_direction == 2);
    summary = poll(app, text, sizeof text);
    assert(summary.payload.table.reason == CUI_BRIDGE_TABLE_SORT &&
           summary.payload.table.sort_column == 2 && summary.payload.table.sort_direction == 2);
    assert_table_queue_empty(app);

    queue_click(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.value == 11 && legacy.checked == 1);
    assert_table_queue_empty(app);

    queue_click(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event click;
    assert(cui_bridge_poll_event(app, &click) == CUI_BRIDGE_EMPTY);
    assert_table_queue_empty(app);

    queue_click(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 0) == CUI_BRIDGE_OK);
    frame = 0;
    poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_DATA_TABLE_SELECTION_V1,
                           pointer, 1, &frame);
    poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_ACTIVATE,
                           CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1, pointer, 1, &frame);
    assert(poll(app, text, sizeof text).payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    queue_click(app, second);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert_table_queue_empty(app);

    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, table, 1) == CUI_BRIDGE_OK);
    queue_click(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert_table_queue_empty(app);
    assert(cui_bridge_set_disabled(app, table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_click(app, first);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
    assert_table_queue_empty(app);
    cui_bridge_destroy(app);
}

static void table_interaction_capacity(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(2, &root);
    cui_bridge_node table = node(app, root, CUI_BRIDGE_DATA_TABLE, "files");
    bind_interaction_table(app, table);
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect cell;
    assert(cui_bridge_data_table_cell_bounds(app, table, 1, 0, &cell) == CUI_BRIDGE_OK);
    queue_click(app, cell);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    uint32_t row, column, sort_column, sort_direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort_column,
                                           &sort_direction) == CUI_BRIDGE_OK);
    assert(row == UINT32_MAX);
    uint64_t frame = 0;
    poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_DATA_TABLE_SELECTION_V1,
                           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, &frame);
    poll_table_interaction(app, table, CUI_BRIDGE_NOTIFY_ACTIVATE,
                           CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1,
                           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, &frame);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert_table_queue_empty(app);
    cui_bridge_destroy(app);
}
static void selected_handle(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(8, &root);
    cui_bridge_node group = node(app, root, CUI_BRIDGE_RADIO_GROUP, "group");
    cui_bridge_node selected = node(app, group, CUI_BRIDGE_ITEM, "selected");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, selected, CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, selected) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = node(app, group, CUI_BRIDGE_ITEM, "new-item");
    assert(replacement.slot == selected.slot && replacement.generation != selected.generation);
    char text[32];
    cui_bridge_notification_v1 result = poll(app, text, sizeof text);
    assert(result.node.slot == group.slot && result.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY);
    assert(result.legacy.selected.slot == selected.slot);
    assert(result.legacy.selected.generation == selected.generation);
    assert(result.legacy.selected.generation != replacement.generation);
    cui_bridge_destroy(app);
}
static void programmatic_legacy(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(8, &root);
    cui_bridge_node questionnaire = node(app, root, CUI_BRIDGE_QUESTIONNAIRE, "survey");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_submit(app, questionnaire) == CUI_BRIDGE_OK);
    char text[4097];
    cui_bridge_notification_v1 result = poll(app, text, sizeof text);
    assert(result.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY);
    assert(result.node_kind == CUI_BRIDGE_QUESTIONNAIRE && result.frame_sequence == 0 &&
           result.flags == 0);
    assert(result.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           result.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    assert(result.legacy.value == 2 && result.legacy.checked == 1);
    assert(!strcmp(text, "{\"event\":2,\"item\":0,\"current\":0,\"complete\":1,\"selected\":[]}"));
    cui_bridge_event_ex legacy;
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.value == 3 && legacy.checked == 1);
    assert(!strcmp(text, "{\"event\":3,\"item\":0,\"current\":0,\"complete\":1,\"selected\":[]}"));
    cui_bridge_destroy(app);
}
static void assert_same_handle(cui_bridge_node actual, cui_bridge_node expected) {
    assert(actual.slot == expected.slot && actual.generation == expected.generation);
}
static cui_bridge_status questionnaire_poll(cui_bridge_app *app,
                                            cui_bridge_collection_notification_v1 *event,
                                            char *text, uint32_t capacity, uint32_t *required) {
    uint32_t selected;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        app, sizeof *event, CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2, event, text, capacity, required,
        NULL, 0, &selected, NULL);
    if (status == CUI_BRIDGE_OK || status == CUI_BRIDGE_CAPACITY)
        assert(selected == 0);
    return status;
}
static cui_bridge_notification_v1
expect_questionnaire(cui_bridge_app *app, cui_bridge_node survey, uint32_t kind, uint8_t reason,
                     cui_bridge_node current, cui_bridge_node related, uint16_t choices,
                     bool complete, bool has_frame, const char *json) {
    char text[192];
    uint32_t required;
    cui_bridge_collection_notification_v1 record;
    assert(questionnaire_poll(app, &record, text, sizeof text, &required) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event = record.notification;
    assert(record.schema_version == 1 && event.schema_version == 1);
    assert(event.kind == kind && event.payload_kind == CUI_BRIDGE_PAYLOAD_QUESTIONNAIRE);
    assert(event.node_kind == CUI_BRIDGE_QUESTIONNAIRE);
    assert_same_handle(event.node, survey);
    cui_bridge_questionnaire_notice_v1 value = event.payload.questionnaire;
    assert_same_handle(value.current, current);
    assert_same_handle(value.related_question, related);
    assert(value.reason == reason && value.selected_choices == choices &&
           value.complete == complete);
    assert(event.flags == (has_frame ? CUI_BRIDGE_NOTIFY_HAS_FRAME : 0u));
    assert((event.frame_sequence != 0) == has_frame);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    assert(event.legacy.value == reason && event.legacy.checked == complete);
    assert(required == event.text_length + 1 && event.legacy.text_length == event.text_length);
    assert(!strcmp(text, json));
    return event;
}
static void questionnaire_notifications(void) {
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2);
    cui_bridge_node root;
    cui_bridge_app *app = create(12, &root);
    cui_bridge_node survey = node(app, root, CUI_BRIDGE_QUESTIONNAIRE, "Profile");
    cui_bridge_node apps = node(app, survey, CUI_BRIDGE_ITEM, "Which apps do you use?");
    cui_bridge_node mail = node(app, apps, CUI_BRIDGE_ITEM, "Mail");
    cui_bridge_node calendar = node(app, apps, CUI_BRIDGE_ITEM, "Calendar");
    cui_bridge_node plan = node(app, survey, CUI_BRIDGE_ITEM, "Choose a plan");
    cui_bridge_node free_plan = node(app, plan, CUI_BRIDGE_ITEM, "Free");
    assert(cui_bridge_questionnaire_set_question(app, apps, 1, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_set_question(app, plan, 1, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_next(app, survey) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_set_disabled(app, survey, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, mail, CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_submit(app, survey) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_collection_notification_v1 record;
    char text[192];
    uint32_t required = 0;
    assert(questionnaire_poll(app, &record, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_disabled(app, survey, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, mail, &bounds) == CUI_BRIDGE_OK);
    queue_click(app, bounds);
    assert(cui_bridge_node_bounds(app, calendar, &bounds) == CUI_BRIDGE_OK);
    queue_click(app, bounds);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_next(app, survey) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, free_plan, CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_submit(app, survey) == CUI_BRIDGE_OK);
    assert(cui_bridge_questionnaire_submit(app, survey) == CUI_BRIDGE_OK);

    cui_bridge_node current, absent = {0};
    uint32_t complete;
    assert(cui_bridge_questionnaire_get_state(app, survey, &current, &complete) == CUI_BRIDGE_OK);
    assert_same_handle(current, plan);
    assert(complete == 1);
    memset(&record, 0x5a, sizeof record);
    const cui_bridge_collection_notification_v1 sentinel = record;
    text[0] = '!';
    assert(questionnaire_poll(app, &record, text, 1, &required) == CUI_BRIDGE_CAPACITY);
    assert(required > 1 && text[0] == '!' && !memcmp(&record, &sentinel, sizeof record));
    cui_bridge_notification_v1 first = expect_questionnaire(
        app, survey, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1, apps,
        apps, 1, false, true,
        "{\"event\":1,\"item\":1,\"current\":1,\"complete\":0,\"selected\":[1]}");
    cui_bridge_notification_v1 second = expect_questionnaire(
        app, survey, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1, apps,
        apps, 3, false, true,
        "{\"event\":1,\"item\":1,\"current\":1,\"complete\":0,\"selected\":[1,2]}");
    assert(first.frame_sequence == second.frame_sequence);
    expect_questionnaire(app, survey, CUI_BRIDGE_NOTIFY_CHANGE,
                         CUI_BRIDGE_QUESTIONNAIRE_CURRENT_CHANGED_V1, plan, apps, 0, false, false,
                         "{\"event\":0,\"item\":2,\"current\":2,\"complete\":0,\"selected\":[]}");
    cui_bridge_event_ex legacy;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.value == 1 && legacy.checked == 0);
    assert(legacy.frame_sequence > second.frame_sequence);
    assert(!strcmp(text, "{\"event\":1,\"item\":2,\"current\":2,\"complete\":0,\"selected\":[1]}"));
    expect_questionnaire(app, survey, CUI_BRIDGE_NOTIFY_COMMIT,
                         CUI_BRIDGE_QUESTIONNAIRE_COMPLETED_V1, plan, absent, 0, true, false,
                         "{\"event\":2,\"item\":0,\"current\":2,\"complete\":1,\"selected\":[]}");
    for (unsigned i = 0; i < 2; i++)
        expect_questionnaire(
            app, survey, CUI_BRIDGE_NOTIFY_SUBMIT, CUI_BRIDGE_QUESTIONNAIRE_SUBMIT_V1, plan, absent,
            0, true, false,
            "{\"event\":3,\"item\":0,\"current\":2,\"complete\":1,\"selected\":[]}");
    assert(questionnaire_poll(app, &record, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_questionnaire_previous(app, survey) == CUI_BRIDGE_OK);
    expect_questionnaire(
        app, survey, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_QUESTIONNAIRE_CURRENT_CHANGED_V1, apps,
        plan, 3, true, false,
        "{\"event\":0,\"item\":1,\"current\":1,\"complete\":1,\"selected\":[1,2]}");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    press(app, mail, CUI_BRIDGE_OK);
    expect_questionnaire(app, survey, CUI_BRIDGE_NOTIFY_CHANGE,
                         CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1, apps, apps, 2, false, true,
                         "{\"event\":1,\"item\":1,\"current\":1,\"complete\":0,\"selected\":[2]}");
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_questionnaire(
        app, survey, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1, apps,
        apps, 3, false, true,
        "{\"event\":1,\"item\":1,\"current\":1,\"complete\":0,\"selected\":[1,2]}");
    assert(cui_bridge_questionnaire_next(app, survey) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, survey) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = node(app, root, CUI_BRIDGE_QUESTIONNAIRE, "Replacement");
    assert(replacement.slot == survey.slot && replacement.generation != survey.generation);
    assert(questionnaire_poll(app, &record, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
    assert_same_handle(first.payload.questionnaire.current, apps);
    assert(first.payload.questionnaire.selected_choices == 1);
}
static void surface(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(8, &root);
    cui_bridge_node dialog = node(app, root, CUI_BRIDGE_DIALOG, "dialog");
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    char text[8];
    cui_bridge_notification_v1 result = poll(app, text, sizeof text);
    assert(result.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           result.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE);
    assert(result.payload.surface_result == (uint32_t)result.legacy.value);
    cui_bridge_destroy(app);
}
int main(void) {
    assert(cui_bridge_notification_v1_size() == sizeof(cui_bridge_notification_v1));
    assert(cui_bridge_notification_versions() == 1u);
    booleans_and_queue();
    legacy_text_and_stale();
    tables();
    table_interactions();
    table_interaction_capacity();
    selected_handle();
    programmatic_legacy();
    questionnaire_notifications();
    surface();
    puts("V1 bridge notifications: enqueue snapshots, legacy ABI/queue, capacities and allowlist "
         "PASS");
    return 0;
}
