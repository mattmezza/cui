/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

static const uint32_t header_mask = CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1;
static const uint32_t full_mask =
    CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
static const char *const columns[] = {"Subject", "Status", "Owner"};
static const uint32_t keys[] = {11, UINT32_MAX, 19, 30, 33, 34, 35, 36, 37, 38, 39, 40};
static const char *const cells[] = {
    "Report", "Ready", "Alex", "Notes",  "Draft", "Sam",  "Archive", "Ready", "Jo",
    "Four",   "Ready", "Alex", "Five",   "Ready", "Alex", "Six",     "Ready", "Alex",
    "Seven",  "Ready", "Alex", "Eight",  "Ready", "Alex", "Nine",    "Ready", "Alex",
    "Ten",    "Ready", "Alex", "Eleven", "Ready", "Alex", "Twelve",  "Ready", "Alex",
};

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, table;
    cui_id id;
} fixture;

static fixture create(uint32_t max_events) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 420,
                                        .height = 270,
                                        .max_events = max_events};
    cui_bridge_status status;
    fixture f = {.app = cui_bridge_create(&options, &status)};
    assert(f.app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root",
                                  &f.root) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.root, CUI_BRIDGE_DATA_TABLE, "inbox", &f.table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.root, 1, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_visual_size(f.app, f.table, 205, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys,
                                           sizeof keys / sizeof *keys) == CUI_BRIDGE_OK);
    f.id = bridge_node(f.app, f.table)->id;
    return f;
}

static void step(fixture f) {
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_OK);
}

static cui_draw_list draw(fixture f) {
    assert(cui_begin_frame(f.app->ui, f.app->width, f.app->height, .016f));
    bridge_render_node(f.app, f.app->root);
    cui_draw_list list = cui_end_frame(f.app->ui);
    assert(cui_last_error(f.app->ui) == CUI_OK);
    return list;
}

static const cui_draw_command *text_paint(cui_draw_list list, const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == length &&
            !memcmp(command->text.data, text, length))
            return command;
    }
    return NULL;
}

static cui_bridge_rect bounds(fixture f, uint32_t row) {
    cui_bridge_rect r;
    assert(cui_bridge_data_table_row_header_bounds_v1(f.app, f.table, row, &r) == CUI_BRIDGE_OK);
    return r;
}

static const cui_semantic *semantic(fixture f, cui_id id) {
    size_t count;
    const cui_semantic *items = cui_semantics(f.app->ui, &count);
    for (size_t i = 0; i < count; i++)
        if (items[i].id == id)
            return &items[i];
    return NULL;
}

static void click(fixture f, cui_bridge_rect r, cui_bridge_pointer_button button) {
    float x = r.x + r.width * .5f, y = r.y + r.height * .5f;
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_DOWN, button, x, y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_UP, button, x, y) ==
           CUI_BRIDGE_OK);
}

static void key(fixture f, cui_bridge_key code) {
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, code, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_UP, code, 0, 0) == CUI_BRIDGE_OK);
}

static cui_bridge_status poll(fixture f, uint32_t mask, cui_bridge_notification_v1 *out) {
    uint32_t required;
    char text[128];
    return cui_bridge_poll_value_notification_v1(f.app, sizeof *out, mask, out, text, sizeof text,
                                                 &required);
}

static uint64_t row_notice(fixture f, uint32_t reason, uint32_t row, uint32_t source,
                           uint32_t index) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER &&
           notice.kind == (reason == CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1
                               ? CUI_BRIDGE_NOTIFY_ACTIVATE
                               : CUI_BRIDGE_NOTIFY_REQUEST));
    assert(notice.node.slot == f.table.slot && notice.node.generation == f.table.generation &&
           notice.node_kind == CUI_BRIDGE_DATA_TABLE && notice.frame_sequence &&
           notice.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && notice.text_length == 0);
    cui_bridge_data_table_row_header_notice_v1 value = notice.payload.data_table_row_header;
    assert(value.reason == reason && value.row == row && value.source == source &&
           value.event_index == index && value.reserved == 0 &&
           value.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    return notice.frame_sequence;
}

static void empty(fixture f) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_EMPTY);
}

static void selected(fixture f, uint32_t expected_row, uint32_t expected_column) {
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(f.app, f.table, &row, &column, &sort, &direction) ==
           CUI_BRIDGE_OK);
    assert(row == expected_row && column == expected_column && !sort && !direction);
}

static void geometry_and_input(void) {
    fixture f = create(16);
    const uint32_t first = keys[0], second = keys[1];
    cui_bridge_rect unchanged = {11, 12, 13, 14};
    assert(cui_bridge_data_table_row_header_bounds_v1(f.app, f.table, first, &unchanged) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, NAN) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 257) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 0, 41) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    cui_bridge_rect r = bounds(f, first), c;
    assert(r.width == 40 && r.height == 32);
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, 0, &c) == CUI_BRIDGE_OK);
    assert(c.x == r.x + r.width && c.y == r.y);
    assert(cui_bridge_data_table_row_header_bounds_v1(f.app, f.table, 21, &unchanged) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_row_header_bounds_v1(f.app, f.table, keys[11], &unchanged) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(unchanged.x == 11 && unchanged.y == 12 && unchanged.width == 13 &&
           unchanged.height == 14);
    cui_id first_header = cui_table_row_header_id(f.id, first);
    cui_id second_header = cui_table_row_header_id(f.id, second);
    const cui_semantic *item = semantic(f, second_header);
    assert(item && item->role == CUI_ROLE_ROWHEADER && item->name.length == 5 &&
           !memcmp(item->name.data, "Notes", 5) && item->details.row_index == 2 &&
           item->details.parent == cui_table_row_id(f.id, second) && !item->details.selected);

    assert(cui_bridge_queue_scroll(f.app, c.x + 10, c.y + 10, -1, 0) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect shifted = bounds(f, first);
    assert(shifted.x == r.x && shifted.y == r.y);
    cui_bridge_rect shifted_cell;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, 0, &shifted_cell) == CUI_BRIDGE_OK);
    assert(shifted_cell.x < c.x);
    assert(cui_queue_accessibility_action(f.app->ui, first_header, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == first_header);
    empty(f);

    click(f, bounds(f, second), CUI_BRIDGE_POINTER_SECONDARY);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    uint64_t frame = row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1, second,
                                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 0);
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           notice.payload.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_SELECTION_V1 &&
           notice.payload.data_table_interaction.value.selection.row == first &&
           notice.frame_sequence == frame);
    assert(row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, first,
                      CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3) == frame);
    assert(row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, first,
                      CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5) == frame);
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE && notice.frame_sequence == frame);
    empty(f);
    assert(semantic(f, first_header)->details.selected);

    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    assert(cui_focused(f.app->ui) == second_header && semantic(f, second_header)->details.selected);
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload.data_table_interaction.value.selection.row == second);
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, second,
               CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(f);

    assert(cui_bridge_data_table_configure_multi_selection_v1(f.app, f.table, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(f.app, f.table, 2) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_selection_pair_v1 cell = {second, 3};
    assert(cui_bridge_data_table_replace_selection_set_v1(f.app, f.table, &cell, 1) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, first_header)->details.readonly);
    assert(cui_queue_accessibility_action(f.app->ui, first_header, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, first,
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    selected(f, second, 3);
    empty(f);

    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 64) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3,
                                           (const char *const[]){"Edited", "", "", "New", "", ""},
                                           (uint32_t[]){second, first}, 2) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect refreshed = bounds(f, second);
    assert(refreshed.width == 64 && refreshed.y < bounds(f, first).y);
    item = semantic(f, second_header);
    assert(item && item->name.length == 6 && !memcmp(item->name.data, "Edited", 6));
    empty(f);
    click(f, refreshed, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, second,
               CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    click(f, refreshed, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(
        !cui_accessibility_action_supported(f.app->ui, second_header, CUI_ACCESSIBILITY_ACTIVATE));
    click(f, refreshed, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 0, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, second_header));
    assert(cui_bridge_data_table_row_header_bounds_v1(f.app, f.table, second, &unchanged) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_destroy(f.app);
}

static void compatibility_and_capacity(void) {
    fixture f = create(2);
    assert(cui_bridge_notification_value_payloads_v1() & header_mask);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 38) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect r = bounds(f, keys[0]);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_event_ex extended;
    uint32_t required;
    char text[128];
    assert(cui_bridge_poll_event_ex(f.app, &extended, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(extended.type == CUI_BRIDGE_EVENT_CHANGE && extended.value == keys[0] &&
           strstr(text, "selection"));
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(f.app, &legacy) == CUI_BRIDGE_EMPTY);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_bridge_poll_event_ex(f.app, &extended, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_notification_v1 notice;
    assert(poll(f, CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1, &notice) == CUI_BRIDGE_EMPTY);
    for (size_t i = 0; i < 3; i++)
        click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, keys[0],
               CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, keys[0],
               CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    empty(f);
    click(f, r, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 0) ==
           CUI_BRIDGE_STALE_HANDLE);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void loading_pauses_input_and_paging(void) {
    fixture f = create(16);
    const uint32_t first = keys[0], second = keys[1];
    const cui_id header = cui_table_header_id(f.id, 1);
    const cui_id first_cell = cui_table_cell_id(f.id, first, 1);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_load_more_v1(f.app, f.table, 1, 16) == CUI_BRIDGE_OK);
    step(f);
    click(f, bounds(f, first), CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_notification_v1 notice;
    while (poll(f, full_mask, &notice) == CUI_BRIDGE_OK) {
    }
    selected(f, first, 0);
    cui_bridge_rect second_bounds = bounds(f, second);
    assert(cui_queue_accessibility_action(f.app->ui, header, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 2) == CUI_BRIDGE_INVALID_ARGUMENT);

    cui_bridge_data_table_load_more_v1 edge = {.frame = 97};
    assert(cui_bridge_data_table_poll_load_more_v1(f.app, f.table, sizeof edge, &edge) ==
               CUI_BRIDGE_EMPTY &&
           edge.frame == 97);
    click(f, second_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(semantic(f, f.id)->details.busy && semantic(f, f.id)->disabled);
    assert(!semantic(f, first_cell) && !semantic(f, cui_table_row_header_id(f.id, first)));
    assert(!cui_accessibility_action_supported(f.app->ui, header, CUI_ACCESSIBILITY_ACTIVATE));
    size_t count;
    const cui_semantic *items = cui_semantics(f.app->ui, &count);
    bool busy_status = false;
    for (size_t i = 0; i < count; ++i)
        if (items[i].role == CUI_ROLE_STATUS && items[i].details.busy &&
            items[i].details.parent == cui_table_body_id(f.id))
            busy_status =
                items[i].name.length == 12 && !memcmp(items[i].name.data, "Loading rows", 12);
    assert(busy_status);
    selected(f, first, 0);
    empty(f);

    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys, 2) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, f.id)->details.busy);
    selected(f, first, 0);
    assert(cui_bridge_data_table_poll_load_more_v1(f.app, f.table, sizeof edge, &edge) ==
           CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, f.id)->details.busy && semantic(f, first_cell));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_poll_load_more_v1(f.app, f.table, sizeof edge, &edge) ==
               CUI_BRIDGE_OK &&
           edge.row_count == 2 && edge.last_row_key == second);
    empty(f);
    click(f, bounds(f, second), CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, second, 0);
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(f.app);
}

static void stable_passive_content(void) {
    fixture f = create(32);
    cui_bridge_node cell, header, label, title, badge, nested;
    const uint32_t first = keys[0], second = keys[1];
    cui_bridge_node untouched = {99, 98};
    assert(cui_bridge_node_create(f.app, f.table, CUI_BRIDGE_ROW, "ordinary", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, first, 3, "bad", &untouched) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, 999, 0, "absent", &untouched) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, first, 0, "subject-art",
                                                   &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, first, 0, "dup", &untouched) ==
               CUI_BRIDGE_INVALID_STATE &&
           untouched.slot == 99 && untouched.generation == 98);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, 0, 1, "stage-heading",
                                                   &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_ROW, "inner", &nested) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, nested, CUI_BRIDGE_BUTTON, "wrong", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, nested, CUI_BRIDGE_AVATAR, "decorative", &badge) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, badge, 16, 16) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, badge, "Reporter") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, nested, CUI_BRIDGE_LABEL, "file-label", &label) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, label, "Quarterly") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, header, CUI_BRIDGE_LABEL, "heading-label", &title) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, title, "Stage") == CUI_BRIDGE_OK);
    cui_draw_list list = draw(f);
    assert(text_paint(list, "Quarterly") && text_paint(list, "Stage"));
    assert(!text_paint(list, "Report") && !text_paint(list, "Status") && text_paint(list, "Notes"));
    cui_id cell_id = cui_table_cell_id(f.id, first, 1), header_id = cui_table_header_id(f.id, 2);
    const cui_semantic *cell_semantic = semantic(f, cell_id),
                       *header_semantic = semantic(f, header_id);
    assert(cell_semantic && cell_semantic->name.length == 6 &&
           !memcmp(cell_semantic->name.data, "Report", 6));
    assert(header_semantic && header_semantic->name.length == 6 &&
           !memcmp(header_semantic->name.data, "Status", 6));
    assert(!semantic(f, bridge_node(f.app, badge)->id));

    assert(cui_bridge_data_table_set_selection_mode(f.app, f.table, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect content;
    assert(cui_bridge_node_bounds(f.app, label, &content) == CUI_BRIDGE_OK);
    click(f, content, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, first, 1);
    assert(cui_accessibility_action_supported(f.app->ui, cell_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, header_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(f.app, f.table, &row, &column, &sort, &direction) ==
               CUI_BRIDGE_OK &&
           sort == 2 && direction);

    assert(cui_bridge_data_table_set_keyed(
               f.app, f.table, columns, 3,
               (const char *const[]){"Notes", "Draft", "Sam", "Report", "Ready", "Alex"},
               (uint32_t[]){second, first}, 2) == CUI_BRIDGE_OK);
    list = draw(f);
    cui_bridge_rect moved, cell_bounds;
    assert(text_paint(list, "Quarterly"));
    assert(cui_bridge_node_bounds(f.app, label, &moved) == CUI_BRIDGE_OK && moved.y > content.y);
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 1, 0, &cell_bounds) == CUI_BRIDGE_OK);
    assert(moved.y >= cell_bounds.y &&
           moved.y + moved.height <= cell_bounds.y + cell_bounds.height);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(!text_paint(list, "Quarterly") && text_paint(list, "Stage") &&
           text_paint(list, "Loading rows"));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set(f.app, f.table, columns, 3, cells, 2) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Report") && text_paint(list, "Stage") &&
           !text_paint(list, "Quarterly"));
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, 1, 0, "positional",
                                                   &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, &second, 1) ==
           CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Report") && !text_paint(list, "Quarterly"));
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, &first, 1) ==
           CUI_BRIDGE_OK);
    assert(text_paint(draw(f), "Quarterly"));
    assert(cui_bridge_node_remove(f.app, nested) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, header) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Report") && text_paint(list, "Status"));
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, cell, &moved) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(f.app);
}

static cui_bridge_data_table_cell_button_notice_v1
cell_button_notice(fixture f, cui_bridge_node button, uint32_t source, uint32_t pointer_type,
                   uint32_t column) {
    uint32_t mask = full_mask | CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1;
    cui_bridge_notification_v1 notice;
    assert(poll(f, mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && notice.node_kind == CUI_BRIDGE_BUTTON &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON &&
           notice.node.slot == button.slot && notice.node.generation == button.generation &&
           notice.legacy.type == CUI_BRIDGE_EVENT_CLICK && notice.frame_sequence != 0);
    cui_bridge_data_table_cell_button_notice_v1 value = notice.payload.data_table_cell_button;
    assert(value.table.slot == f.table.slot && value.table.generation == f.table.generation &&
           value.row == keys[0] && value.column == column && value.source == source &&
           value.pointer_type == pointer_type &&
           value.event_index == (source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 ? 1u : 0u) &&
           value.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);
    selected(f, 0, 0);
    return value;
}

static void cell_button_touch(fixture f, cui_event_type type, float x, float y) {
    assert(cui_queue_event(f.app->ui, (cui_event){.type = type,
                                                  .pointer_type = CUI_POINTER_TOUCH,
                                                  .pointer_id = 17,
                                                  .pointer_device = 2,
                                                  .x = x,
                                                  .y = y}));
}

static void check_control_address(fixture f, cui_bridge_node control, uint32_t key,
                                  uint32_t source) {
    cui_bridge_node table;
    uint32_t row, column;
    assert(cui_bridge_data_table_cell_control_address_v1(f.app, control, &table, &row, &column) ==
           CUI_BRIDGE_OK);
    assert(table.slot == f.table.slot && table.generation == f.table.generation);
    assert(row == key && column == source);
}

static void cell_button_actions(void) {
    fixture f = create(8);
    cui_bridge_node untouched = {99, 98};
    cui_bridge_node button;
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, 0, 0, "invalid",
                                                       &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(untouched.slot == 99 && untouched.generation == 98);
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, keys[0], 0, "archive",
                                                       &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, keys[0], 0, "dup", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_text(f.app, button, "Archive report") == CUI_BRIDGE_OK);
    check_control_address(f, button, keys[0], 0);
    assert(cui_bridge_set_control_cursor_v1(f.app, button, CUI_BRIDGE_CURSOR_CROSSHAIR_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_id id = bridge_node(f.app, button)->id, cell = cui_table_cell_id(f.id, keys[0], 1);
    step(f);
    const cui_semantic *item = semantic(f, id);
    assert(item && item->role == CUI_ROLE_BUTTON && cui_semantic_parent(f.app->ui, id) == cell);
    assert(cui_accessibility_action_supported(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, button, &rect) == CUI_BRIDGE_OK);
    assert(rect.width > 0 && rect.height > 0 && rect.height <= 24);
    float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, x, y) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_pointer_cursor(f.app->ui) == CUI_CURSOR_CROSSHAIR);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);

    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(cui_queue_accessibility_action(f.app->ui, cell, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == cell);
    key(f, CUI_BRIDGE_KEY_TAB);
    step(f);
    assert(cui_focused(f.app->ui) == id);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 1);
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 1);

    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(f.app, &legacy) == CUI_BRIDGE_OK &&
           legacy.type == CUI_BRIDGE_EVENT_CLICK && legacy.node.slot == button.slot &&
           legacy.node.generation == button.generation);
    empty(f);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_notification_v1 fallback;
    assert(poll(f, full_mask, &fallback) == CUI_BRIDGE_OK &&
           fallback.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           fallback.payload_kind == CUI_BRIDGE_PAYLOAD_NONE && fallback.node.slot == button.slot &&
           fallback.legacy.type == CUI_BRIDGE_EVENT_CLICK);
    empty(f);
    assert(cui_bridge_set_button_disabled(f.app, button, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id)->disabled);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    selected(f, 0, 0);
    assert(cui_bridge_set_button_disabled(f.app, button, 0) == CUI_BRIDGE_OK);
    step(f);
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_MOVE, x, y - 42);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y - 42);
    step(f);
    bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    assert(table->state.scroll_y > 0);
    empty(f);
    assert(cui_bridge_queue_scroll(f.app, x, y, 0, -4) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) &&
           !cui_accessibility_action_supported(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, x, y) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_pointer_cursor(f.app->ui) != CUI_CURSOR_CROSSHAIR);
    assert(cui_bridge_queue_scroll(f.app, x, y, 0, 30) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id) && cui_pointer_cursor(f.app->ui) == CUI_CURSOR_CROSSHAIR);

    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id));
    empty(f);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys + 1, 1) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id));
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys, 2) ==
           CUI_BRIDGE_OK);
    const cui_bridge_data_table_column_layout_v1 layout[] = {
        {100, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {100, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {100, 20, 0, 0},
    };
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, layout, 3,
                                                      sizeof layout[0]) == CUI_BRIDGE_OK);
    assert(cui_table_move_column(bridge_node(f.app, f.table)->data_table->model, 1, 1));
    step(f);
    assert(semantic(f, id));
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 1);
    assert(cui_bridge_node_remove(f.app, button) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, button, &rect) == CUI_BRIDGE_STALE_HANDLE);
    assert(text_paint(draw(f), "Report"));
    cui_bridge_destroy(f.app);
}

static void check_cell_boolean(fixture f, cui_bridge_node control, uint32_t value) {
    uint32_t checked;
    assert(cui_bridge_get_checked(f.app, control, &checked) == CUI_BRIDGE_OK && checked == value);
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN &&
           notice.payload.boolean_value == value && notice.node.slot == control.slot &&
           notice.node.generation == control.generation && notice.frame_sequence != 0);
    assert(notice.node_kind == bridge_node(f.app, control)->kind &&
           notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    empty(f);
    selected(f, 0, 0);
}

static void check_cell_toggle_shadow(fixture f, cui_id id, bool visible) {
    const cui_draw_list list = draw(f);
    const cui_rect bounds = cui_bounds(f.app->ui, id);
    unsigned matched = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *cmd = &list.commands[i];
        if (cmd->type == CUI_DRAW_INSET_SHADOW && cmd->shadow.layer.color.r == 0x7d) {
            assert(!memcmp(&cmd->shadow.caster, &bounds, sizeof bounds));
            ++matched;
        }
    }
    assert(matched == visible && f.app->frame_error == CUI_BRIDGE_OK);
}

static void cell_boolean_actions(void) {
    fixture f = create(8);
    cui_bridge_node control[3], untouched = {99, 98};
    assert(cui_bridge_data_table_cell_boolean_create_v1(f.app, f.table, keys[0], 0,
                                                        CUI_BRIDGE_RADIO, "radio",
                                                        &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_boolean_create_v1(f.app, f.table, 0, 0, CUI_BRIDGE_CHECKBOX,
                                                        "heading",
                                                        &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(untouched.slot == 99 && untouched.generation == 98);
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_CHECKBOX, CUI_BRIDGE_SWITCH, CUI_BRIDGE_TOGGLE};
    const cui_role roles[] = {CUI_ROLE_CHECKBOX, CUI_ROLE_SWITCH, CUI_ROLE_BUTTON};
    const char *labels[] = {"Read", "Watch", "Star"};
    const cui_bridge_data_table_column_layout_v1 layout[] = {
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    };
    assert(cui_bridge_set_visual_size(f.app, f.table, 310, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, layout, 3,
                                                      sizeof layout[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    for (uint32_t column = 0; column < 3; ++column) {
        assert(cui_bridge_data_table_cell_boolean_create_v1(f.app, f.table, keys[0], column,
                                                            kinds[column], labels[column],
                                                            &control[column]) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(f.app, control[column], labels[column]) == CUI_BRIDGE_OK);
        check_control_address(f, control[column], keys[0], column);
    }
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, keys[0], 0, "dup",
                                                       &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, keys[0], 1, "dup", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_checked(f.app, control[2], 1) == CUI_BRIDGE_OK);
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
    const cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .layers = {{1, 1, 1, 0, CUI_BOX_SHADOW_INSET, 0x7d1440ff}}};
    assert(cui_bridge_set_target_box_shadows_v1(f.app, control[2], sizeof target, &target,
                                                sizeof shadow, &shadow) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    cui_bridge_rect rect[3];
    cui_id id[3];
    for (uint32_t column = 0; column < 3; ++column) {
        id[column] = bridge_node(f.app, control[column])->id;
        const cui_semantic *item = semantic(f, id[column]);
        assert(item && item->role == roles[column] && item->name.length == strlen(labels[column]));
        assert(cui_semantic_parent(f.app->ui, id[column]) ==
               cui_table_cell_id(f.id, keys[0], column + 1));
        assert(
            cui_accessibility_action_supported(f.app->ui, id[column], CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_bridge_node_bounds(f.app, control[column], &rect[column]) == CUI_BRIDGE_OK);
        assert(rect[column].width > 0 && rect[column].height > 0);
    }
    check_cell_toggle_shadow(f, id[2], true);
    assert(cui_queue_accessibility_action(f.app->ui, cui_table_cell_id(f.id, keys[0], 1),
                                          CUI_ACCESSIBILITY_FOCUS));
    step(f);
    key(f, CUI_BRIDGE_KEY_TAB);
    step(f);
    assert(cui_focused(f.app->ui) == id[0]);
    key(f, CUI_BRIDGE_KEY_SPACE);
    step(f);
    check_cell_boolean(f, control[0], 1);

    click(f, rect[1], CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    check_cell_boolean(f, control[1], 1);
    float x = rect[2].x + rect[2].width * .5f, y = rect[2].y + rect[2].height * .5f;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y);
    step(f);
    check_cell_boolean(f, control[2], 0);

    assert(cui_queue_accessibility_action(f.app->ui, id[2], CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cui_bridge_event_ex legacy;
    char legacy_text[8];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(f.app, &legacy, legacy_text, sizeof legacy_text, &required) ==
               CUI_BRIDGE_OK &&
           legacy.type == CUI_BRIDGE_EVENT_CHANGE && legacy.node.slot == control[2].slot &&
           legacy.checked == 1);
    empty(f);

    assert(cui_queue_accessibility_action(f.app->ui, id[0], CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(f.app, control[0], 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id[0])->disabled);
    empty(f);
    click(f, rect[0], CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    selected(f, 0, 0);
    assert(cui_bridge_set_disabled(f.app, control[0], 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_queue_accessibility_action(f.app->ui, id[1], CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id[1]));
    check_control_address(f, control[1], keys[0], 1);
    empty(f);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys + 1, 1) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id[0]) && !semantic(f, id[1]) && !semantic(f, id[2]));
    empty(f);
    check_cell_toggle_shadow(f, id[2], false);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys, 12) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    assert(cui_table_move_column(table->model, 2, 2));
    table->state.scroll_y = 0;
    step(f);
    check_control_address(f, control[1], keys[0], 1);
    cui_bridge_rect moved;
    assert(cui_bridge_node_bounds(f.app, control[1], &moved) == CUI_BRIDGE_OK &&
           moved.x > rect[1].x);
    assert(cui_queue_accessibility_action(f.app->ui, id[1], CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    check_cell_boolean(f, control[1], 0);

    assert(cui_queue_accessibility_action(f.app->ui, id[2], CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_visual_size(f.app, f.table, 172, 96) == CUI_BRIDGE_OK);
    table->state.scroll_x = 98;
    step(f);
    assert(semantic(f, id[0]) && semantic(f, id[1]) && !semantic(f, id[2]));
    assert(!cui_accessibility_action_supported(f.app->ui, id[2], CUI_ACCESSIBILITY_ACTIVATE));
    empty(f);
    check_cell_toggle_shadow(f, id[2], false);
    assert(cui_bridge_set_visual_size(f.app, f.table, 310, 96) == CUI_BRIDGE_OK);
    table->state.scroll_x = 0;
    step(f);

    assert(cui_queue_accessibility_action(f.app->ui, id[1], CUI_ACCESSIBILITY_ACTIVATE));
    table->state.scroll_y = 31;
    step(f);
    assert(!semantic(f, id[1]));
    assert(!cui_accessibility_action_supported(f.app->ui, id[1], CUI_ACCESSIBILITY_ACTIVATE));
    empty(f);
    table->state.scroll_y = 0;
    step(f);
    assert(semantic(f, id[2]));
    x = moved.x + 10;
    y = moved.y + 8;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_MOVE, x, y - 40);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y - 40);
    step(f);
    assert(table->state.scroll_y > 0);
    empty(f);
    assert(cui_bridge_node_remove(f.app, control[1]) == CUI_BRIDGE_OK);
    uint32_t row = 42, source = 43;
    assert(cui_bridge_data_table_cell_control_address_v1(f.app, control[1], &untouched, &row,
                                                         &source) == CUI_BRIDGE_STALE_HANDLE);
    assert(untouched.slot == 99 && untouched.generation == 98 && row == 42 && source == 43);
    cui_bridge_destroy(f.app);
}

static const uint32_t cell_input_mask = CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 |
                                        CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 |
                                        CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 | CUI_BRIDGE_VALUE_TEXT_V1;

static void cell_input_empty(fixture f) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, cell_input_mask, &notice) == CUI_BRIDGE_EMPTY);
}

static cui_bridge_notification_v1 cell_input_notice(fixture f, cui_bridge_node input, uint32_t kind,
                                                    const char *value) {
    char text[128];
    uint32_t required;
    cui_bridge_notification_v1 notice;
    assert(cui_bridge_poll_value_notification_v1(f.app, sizeof notice, cell_input_mask, &notice,
                                                 text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == kind && notice.node_kind == CUI_BRIDGE_INPUT &&
           notice.node.slot == input.slot && notice.node.generation == input.generation &&
           notice.frame_sequence && required == strlen(value) + 1 && !strcmp(value, text));
    if (kind == CUI_BRIDGE_NOTIFY_SUBMIT) {
        assert(notice.legacy.type == CUI_BRIDGE_EVENT_SUBMIT &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT &&
               notice.payload.input_submit.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 &&
               notice.payload.input_submit.flags ==
                   (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 |
                    CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1));
    } else {
        assert(notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT);
    }
    return notice;
}

static void cell_input_value(fixture f, cui_bridge_node input, const char *expected) {
    char value[128];
    uint32_t required;
    assert(cui_bridge_get_text(f.app, input, value, sizeof value, &required) == CUI_BRIDGE_OK);
    assert(!strcmp(value, expected) && required == strlen(expected) + 1);
}

static void cell_input_actions(void) {
    fixture f = create(8);
    cui_bridge_node input, untouched = {99, 98};
    assert(cui_bridge_data_table_cell_input_create_v1(f.app, f.table, 0, 1, "Header", &untouched) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_input_create_v1(f.app, f.table, 555, 1, "Missing",
                                                      &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(untouched.slot == 99 && untouched.generation == 98);
    const cui_bridge_data_table_column_layout_v1 layout[] = {
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {94, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    };
    assert(cui_bridge_set_visual_size(f.app, f.table, 310, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, layout, 3,
                                                      sizeof layout[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_input_create_v1(f.app, f.table, keys[0], 1, "Edit Status",
                                                      &input) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, keys[0], 1, "Duplicate",
                                                   &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(bridge_node(f.app, input)->size == CUI_BRIDGE_SIZE_XS);
    const cui_bridge_input_layout_v1 field = {
        .struct_size = sizeof field,
        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
        .width = 65,
        .height = 20,
        .design_size = CUI_BRIDGE_SIZE_XS,
    };
    assert(cui_bridge_input_configure_layout_v1(f.app, input, &field) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, input, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(f.app, input, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    const cui_draw_list sized = draw(f);
    const cui_draw_command *heading = text_paint(sized, "Subject");
    const cui_draw_command *draft = text_paint(sized, "Draft");
    assert(heading && heading->font_size == 24);
    assert(draft && draft->font_size == 12);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    step(f);
    cell_input_empty(f);
    cui_id id = bridge_node(f.app, input)->id;
    cui_id cell = cui_table_cell_id(f.id, keys[0], 2);
    const cui_semantic *item = semantic(f, id);
    assert(item && item->role == CUI_ROLE_TEXTBOX && item->name.length == 11 &&
           !memcmp(item->name.data, "Edit Status", item->name.length));
    assert(cui_semantic_parent(f.app->ui, id) == cell);
    assert(semantic(f, cell)->name.length == 5 &&
           !memcmp(semantic(f, cell)->name.data, "Ready", 5));
    check_control_address(f, input, keys[0], 1);
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, input, &rect) == CUI_BRIDGE_OK && rect.width == 65 &&
           rect.height == 20);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_focused(f.app->ui) == id);
    cui_text_input_state text_input;
    assert(cui_get_text_input_config(f.app->ui, &text_input) && text_input.owner == id);
    cell_input_empty(f);
    selected(f, 0, 0);

    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(f.app, "Queued") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_queue_text(f.app, "!") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_input_value(f, input, "Queued!");
    cui_bridge_notification_v1 first =
        cell_input_notice(f, input, CUI_BRIDGE_NOTIFY_SUBMIT, "Queued");
    cui_bridge_notification_v1 second =
        cell_input_notice(f, input, CUI_BRIDGE_NOTIFY_SUBMIT, "Queued!");
    cui_bridge_notification_v1 change =
        cell_input_notice(f, input, CUI_BRIDGE_NOTIFY_CHANGE, "Queued!");
    assert(first.payload.input_submit.event_index == 2 &&
           second.payload.input_submit.event_index == 5 &&
           first.frame_sequence == second.frame_sequence &&
           first.frame_sequence == change.frame_sequence);
    cell_input_empty(f);
    selected(f, 0, 0);
    cell_input_value(f, input, "Queued!");

    uint32_t replacement[12];
    memcpy(replacement, keys, sizeof replacement);
    replacement[0] = keys[1];
    replacement[1] = keys[0];
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, replacement, 12) ==
           CUI_BRIDGE_OK);
    bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    table->state.scroll_y = 24;
    step(f);
    assert(cui_bridge_node_bounds(f.app, input, &rect) == CUI_BRIDGE_OK);
    assert(semantic(f, id) && semantic(f, cell)->name.length == 5 &&
           !memcmp(semantic(f, cell)->name.data, "Draft", 5));
    check_control_address(f, input, keys[0], 1);
    cell_input_value(f, input, "Queued!");
    cell_input_empty(f);

    assert(cui_queue_accessibility_action(f.app->ui, cell, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == cell);
    key(f, CUI_BRIDGE_KEY_TAB);
    step(f);
    assert(cui_focused(f.app->ui) == id && cui_get_text_input_config(f.app->ui, &text_input));
    assert(cui_queue_text_input_event_v1(
        f.app->ui, text_input.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = id}));
    step(f);
    const cui_edit_composition *composition =
        bridge_node(f.app, input)->input_state.behavior.composition;
    assert(composition && composition->active);
    assert(cui_queue_text_input_event_v1(f.app->ui, text_input.generation,
                                         (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                     .composition_target = id,
                                                     .text_data = "stale",
                                                     .text_length = 5}));
    key(f, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && cui_focused(f.app->ui) != id &&
           !cui_get_text_input_config(f.app->ui, &text_input));
    assert(!cui_queue_text_input_event_v1(f.app->ui, text_input.generation,
                                          (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                      .composition_target = id,
                                                      .text_data = "retired",
                                                      .text_length = 7}));
    check_control_address(f, input, keys[0], 1);
    cell_input_value(f, input, "Queued!");
    cell_input_empty(f);

    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    table->state.scroll_y = 24;
    step(f);
    assert(cui_bridge_node_bounds(f.app, input, &rect) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    key(f, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_queue_text(f.app, "clipped") == CUI_BRIDGE_OK);
    table->state.scroll_y = 50;
    step(f);
    assert(!semantic(f, id) && !cui_get_text_input_config(f.app->ui, &text_input));
    assert(text_paint(draw(f), "Draft"));
    cell_input_empty(f);
    cell_input_value(f, input, "Queued!");

    table->state.scroll_y = 24;
    assert(cui_bridge_set_visual_size(f.app, f.table, 155, 96) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id));
    assert(cui_bridge_set_visual_size(f.app, f.table, 310, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, input, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id)->disabled && semantic(f, id)->details.blocks_pointer_activation);
    assert(cui_bridge_node_bounds(f.app, input, &rect) == CUI_BRIDGE_OK);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_input_empty(f);
    selected(f, 0, 0);

    assert(cui_bridge_set_disabled(f.app, input, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_table_move_column(table->model, 2, 2));
    float old_x = rect.x;
    step(f);
    check_control_address(f, input, keys[0], 1);
    assert(cui_bridge_node_bounds(f.app, input, &rect) == CUI_BRIDGE_OK && rect.x > old_x);
    cui_bridge_input_layout_v1 readonly = field;
    readonly.flags = CUI_BRIDGE_INPUT_READONLY_V1;
    assert(cui_bridge_input_configure_layout_v1(f.app, input, &readonly) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id)->details.readonly);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_focused(f.app->ui) == id && !cui_get_text_input_config(f.app->ui, &text_input));
    assert(cui_bridge_queue_text(f.app, "ignored") == CUI_BRIDGE_OK);
    step(f);
    cell_input_value(f, input, "Queued!");
    cell_input_empty(f);

    assert(cui_bridge_input_configure_layout_v1(f.app, input, &field) == CUI_BRIDGE_OK);
    step(f);
    float x = rect.x + 10, y = rect.y + 10;
    float before_pan = table->state.scroll_y;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_MOVE, x, y - 40);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y - 40);
    step(f);
    assert(table->state.scroll_y > before_pan);
    cell_input_value(f, input, "Queued!");
    cell_input_empty(f);

    table->state.scroll_y = 24;
    assert(cui_bridge_node_remove(f.app, input) == CUI_BRIDGE_OK);
    uint32_t row, column;
    assert(cui_bridge_data_table_cell_control_address_v1(f.app, input, &untouched, &row, &column) ==
           CUI_BRIDGE_STALE_HANDLE);
    step(f);
    assert(!semantic(f, id) && text_paint(draw(f), "Draft"));
    cui_bridge_destroy(f.app);
}

static cui_bridge_node cell_select_option(fixture f, cui_bridge_node parent, const char *label) {
    cui_bridge_node item;
    assert(cui_bridge_node_create(f.app, parent, CUI_BRIDGE_ITEM, label, &item) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, item, label) == CUI_BRIDGE_OK);
    return item;
}

static void cell_select_value(fixture f, cui_bridge_node control, cui_bridge_node expected) {
    cui_bridge_node item;
    assert(cui_bridge_get_selected(f.app, control, &item) == CUI_BRIDGE_OK);
    assert(item.slot == expected.slot && item.generation == expected.generation);
}

static void cell_select_notice(fixture f, cui_bridge_node control, cui_bridge_node expected) {
    cui_bridge_notification_v1 notice;
    cui_bridge_status status = poll(f, full_mask | CUI_BRIDGE_VALUE_SELECTION_V1, &notice);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "Select notice after frame %llu, expected option %u: %s\n",
                (unsigned long long)f.app->last_core_frame, expected.slot,
                cui_bridge_status_message(status));
    assert(status == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
           notice.node_kind == CUI_BRIDGE_SELECT && notice.frame_sequence);
    assert(notice.node.slot == control.slot && notice.node.generation == control.generation &&
           notice.payload.selected.slot == expected.slot &&
           notice.payload.selected.generation == expected.generation);
    assert(poll(f, full_mask | CUI_BRIDGE_VALUE_SELECTION_V1, &notice) == CUI_BRIDGE_EMPTY);
    cell_select_value(f, control, expected);
    selected(f, 0, 0);
}

static void cell_number_notice(fixture f, cui_bridge_node number, double value) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask | CUI_BRIDGE_VALUE_SCALAR_V1, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node_kind == CUI_BRIDGE_NUMBER_INPUT &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && notice.frame_sequence &&
           notice.node.slot == number.slot && notice.node.generation == number.generation &&
           notice.payload.scalar_value == value);
    selected(f, 0, 0);
    assert(poll(f, full_mask | CUI_BRIDGE_VALUE_SCALAR_V1, &notice) == CUI_BRIDGE_EMPTY);
}

static void cell_number_actions(void) {
    fixture f = create(8);
    const uint32_t row = keys[0], source = 1;
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {94, 20, 0, 0}, {94, 20, 0, 0}, {94, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 312, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node number, unchanged = {99, 77};
    assert(cui_bridge_data_table_cell_number_input_create_v1(
               f.app, f.table, 0, source, "Retries", &unchanged) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_number_input_create_v1(
               f.app, f.table, 555, source, "Retries", &unchanged) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_number_input_create_v1(
               f.app, f.table, row, source, "", &unchanged) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(unchanged.slot == 99 && unchanged.generation == 77);
    assert(cui_bridge_data_table_cell_number_input_create_v1(f.app, f.table, row, source, "Retries",
                                                             &number) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_input_create_v1(f.app, f.table, row, source, "Duplicate",
                                                      &unchanged) == CUI_BRIDGE_INVALID_STATE);
    assert(unchanged.slot == 99 && unchanged.generation == 77);
    assert(cui_bridge_set_range(f.app, number, 0, 20, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(f.app, number, 6) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_column_padding_v1 padding = {.left = 12, .right = 8, .top = 2};
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, source, &padding,
                                                       sizeof padding) == CUI_BRIDGE_OK);
    step(f);
    const cui_id id = bridge_node(f.app, number)->id,
                 cell = cui_table_cell_id(f.id, row, source + 1);
    const cui_id frame = cui_numeric_part_id(id, 0), plus = cui_numeric_part_id(id, 2);
    assert(semantic(f, id) && semantic(f, id)->role == CUI_ROLE_TEXTBOX &&
           semantic(f, id)->name.length == 7 && !memcmp(semantic(f, id)->name.data, "Retries", 7));
    assert(cui_semantic_parent(f.app->ui, id) == cell &&
           cui_semantic_parent(f.app->ui, plus) == cell);
    assert(cui_bounds(f.app->ui, frame).w == 74);
    assert(cui_bounds(f.app->ui, frame).x == cui_bounds(f.app->ui, cell).x + 12);
    check_control_address(f, number, row, source);

    assert(cui_bridge_set_visual_size(f.app, number, 62, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bounds(f.app->ui, frame).w == 62);
    step(f);
    cui_bridge_rect part;
    assert(cui_bridge_numeric_part_bounds(f.app, number, 2, &part) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(f.app, number, CUI_BRIDGE_CURSOR_HELP_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, part.x + part.width / 2,
                                    part.y + part.height / 2) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_pointer_cursor(f.app->ui) == CUI_CURSOR_HELP);
    click(f, part, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_number_notice(f, number, 7);
    assert(cui_queue_accessibility_action(f.app->ui, plus, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_number_notice(f, number, 8);

    assert(cui_focused(f.app->ui) == id);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(f.app, "25") == CUI_BRIDGE_OK);
    step(f);
    cell_number_notice(f, number, 25);
    cui_text_input_state session;
    assert(cui_get_text_input_config(f.app->ui, &session) && session.owner == id);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = id,
                              .text_data = "9",
                              .text_length = 1};
    assert(cui_queue_text_input_event_v1(f.app->ui, session.generation, commit));
    assert(cui_bridge_numeric_part_bounds(f.app, number, 2, &part) == CUI_BRIDGE_OK);
    click(f, part, CUI_BRIDGE_POINTER_PRIMARY);
    const char *const reordered[] = {"Notes", "Draft", "Sam", "Report", "25 retries", "Alex"};
    const uint32_t reordered_keys[] = {keys[1], row};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered, reordered_keys,
                                           2) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && !cui_get_text_input_config(f.app->ui, &session));
    assert(cui_pointer_cursor(f.app->ui) != CUI_CURSOR_HELP);
    selected(f, 0, 0);
    empty(f);
    step(f);
    assert(semantic(f, id));
    check_control_address(f, number, row, source);
    double value;
    assert(cui_bridge_get_value(f.app, number, &value) == CUI_BRIDGE_OK && value == 25);
    assert(!strcmp(cui_edit_get_text(bridge_node(f.app, number)->edit).data, "25"));
    empty(f);

    assert(cui_bridge_set_visual_size(f.app, f.table, 154, 128) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && text_paint(draw(f), "25 retries"));
    assert(cui_bridge_numeric_part_bounds(f.app, number, 2, &part) == CUI_BRIDGE_INVALID_STATE);
    check_control_address(f, number, row, source);
    assert(cui_bridge_set_visual_size(f.app, f.table, 312, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, number, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, plus)->disabled && semantic(f, plus)->details.blocks_pointer_activation);
    assert(cui_bridge_numeric_part_bounds(f.app, number, 2, &part) == CUI_BRIDGE_OK);
    click(f, part, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, 0, 0);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, number, 0) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect field;
    assert(cui_bridge_node_bounds(f.app, number, &field) == CUI_BRIDGE_OK);
    click(f, field, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_number_notice(f, number, 20);
    assert(cui_bridge_node_remove(f.app, number) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && text_paint(draw(f), "25 retries"));
    cui_bridge_destroy(f.app);
}

static void cell_textarea_editing(void) {
    fixture f = create(8);
    const uint32_t row = keys[0], column = 1;
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {94, 20, 0, 0}, {94, 20, 0, 0}, {94, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 312, 210) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node area, conflict = {91, 73};
    assert(cui_bridge_data_table_cell_textarea_create_v1(f.app, f.table, row, column, "Review note",
                                                         &area) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_input_create_v1(f.app, f.table, row, column, "Duplicate",
                                                      &conflict) == CUI_BRIDGE_INVALID_STATE);
    assert(conflict.slot == 91 && conflict.generation == 73);
    cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                            .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                            .width = 72,
                                            .height = 32,
                                            .flags = CUI_BRIDGE_TEXTAREA_NO_INDENT_V1};
    assert(cui_bridge_textarea_configure_layout_v1(f.app, area, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, area, "First") == CUI_BRIDGE_OK);
    step(f);
    const cui_id id = bridge_node(f.app, area)->id, cell = cui_table_cell_id(f.id, row, column + 1);
    cui_bridge_rect field;
    assert(cui_bridge_node_bounds(f.app, area, &field) == CUI_BRIDGE_OK);
    assert(field.width == 72 && field.height == 32);
    assert(semantic(f, id) && semantic(f, id)->role == CUI_ROLE_TEXTBOX);
    assert(semantic(f, id)->name.length == 11 &&
           !memcmp(semantic(f, id)->name.data, "Review note", 11));
    assert(cui_semantic_parent(f.app->ui, id) == cell);
    check_control_address(f, area, row, column);

    click(f, field, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_focused(f.app->ui) == id);
    key(f, CUI_BRIDGE_KEY_END);
    key(f, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_queue_text(f.app, "Later") == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_notification_v1 notice;
    uint32_t required;
    char text[64];
    const uint32_t mask = full_mask | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1;
    assert(cui_bridge_poll_value_notification_v1(f.app, sizeof notice, mask, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node_kind == CUI_BRIDGE_TEXTAREA &&
           notice.node.slot == area.slot && notice.node.generation == area.generation &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT && notice.text_length == 11 &&
           !strcmp(text, "First\nLater"));
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);
    selected(f, 0, 0);

    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_HOME,
                                CUI_BRIDGE_MOD_CTRL, 0) == CUI_BRIDGE_OK);
    step(f);
    const cui_bridge_node_record *editor = bridge_node(f.app, area);
    const bridge_data_table_owned *owner = bridge_node(f.app, f.table)->data_table;
    assert(editor->textarea_state.scroll_y == 0 && editor->textarea_state.maximum_y > 0);
    const float table_scroll = owner->state.scroll_y;
    assert(cui_bridge_queue_scroll(f.app, field.x + 10, field.y + 10, 0, -1) == CUI_BRIDGE_OK);
    step(f);
    assert(editor->textarea_state.scroll_y > 0 && owner->state.scroll_y == table_scroll);
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);

    cui_text_input_state session;
    assert(cui_get_text_input_config(f.app->ui, &session) && session.owner == id);
    const cui_event stale_commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                                    .composition_target = id,
                                    .text_data = " stale",
                                    .text_length = 6};
    assert(cui_queue_text_input_event_v1(f.app->ui, session.generation, stale_commit));
    const uint32_t reordered_keys[] = {keys[1], row};
    const char *const reordered[] = {"Notes", "Draft", "Sam", "Report", "Saved note", "Alex"};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered, reordered_keys,
                                           2) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && cui_focused(f.app->ui) != id);
    assert(!cui_get_text_input_config(f.app->ui, &session));
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);
    step(f);
    assert(semantic(f, id) && cui_semantic_parent(f.app->ui, id) == cell);
    check_control_address(f, area, row, column);
    cell_input_value(f, area, "First\nLater");
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == id);
    layout.flags |= CUI_BRIDGE_TEXTAREA_READONLY_V1;
    assert(cui_bridge_textarea_configure_layout_v1(f.app, area, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(f.app, " read only") == CUI_BRIDGE_OK);
    step(f);
    assert(cui_focused(f.app->ui) == id && !cui_get_text_input_config(f.app->ui, &session));
    cell_input_value(f, area, "First\nLater");
    layout.flags &= ~CUI_BRIDGE_TEXTAREA_READONLY_V1;
    assert(cui_bridge_textarea_configure_layout_v1(f.app, area, &layout) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_get_text_input_config(f.app->ui, &session) && session.owner == id);

    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(f.app, " hidden") == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && !cui_get_text_input_config(f.app->ui, &session));
    check_control_address(f, area, row, column);
    cell_input_value(f, area, "First\nLater");
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, area, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id)->disabled && semantic(f, id)->details.blocks_pointer_activation);
    assert(cui_bridge_node_bounds(f.app, area, &field) == CUI_BRIDGE_OK);
    click(f, field, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, 0, 0);
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(f.app, area, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 152, 210) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && text_paint(draw(f), "Saved note"));
    cell_input_value(f, area, "First\nLater");
    assert(cui_bridge_node_remove(f.app, area) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 312, 210) == CUI_BRIDGE_OK);
    assert(!semantic(f, id) && text_paint(draw(f), "Saved note"));
    cui_bridge_destroy(f.app);
}

static void cell_select_actions(void) {
    fixture f = create(16);
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {92, 20, 0, 0}, {88, 20, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1}, {96, 20, 0, 0}};
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3,
                                                      sizeof widths[0]) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node control, untouched = {77, 99};
    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, 0, 1, "Status",
                                                       &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, keys[0], 3, "Status",
                                                       &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, keys[0], 1, "",
                                                       &untouched) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, keys[0], 1, "Review status",
                                                       &control) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, keys[0], 1, "Duplicate",
                                                       &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(untouched.slot == 77 && untouched.generation == 99);
    cui_bridge_node ready = cell_select_option(f, control, "Ready");
    cui_bridge_node approved = cell_select_option(f, control, "Approved and published");
    cui_bridge_node blocked = cell_select_option(f, control, "Unavailable");
    assert(cui_bridge_set_disabled(f.app, blocked, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, control, CUI_BRIDGE_LABEL, "Bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, ready, CUI_BRIDGE_LABEL, "Bad", &untouched) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_selected(f.app, control, ready) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(f.app, control, "Choose status") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(f.app, control, CUI_BRIDGE_CURSOR_HELP_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_control_cursor_v1(f.app, approved, CUI_BRIDGE_CURSOR_POINTER_V1) ==
           CUI_BRIDGE_OK);
    step(f);
    empty(f);
    cui_bridge_node_record *record = bridge_node(f.app, control);
    cui_id id = record->id, popup_id = record->choice_popup.overlay.id;
    cui_id approved_id = bridge_node(f.app, approved)->id;
    cui_id blocked_id = bridge_node(f.app, blocked)->id;
    cui_id cell_id = cui_table_cell_id(f.id, keys[0], 2);
    const cui_semantic *trigger = semantic(f, id);
    assert(trigger && trigger->role == CUI_ROLE_BUTTON && !trigger->details.expanded);
    assert(trigger->name.length == 13 && !memcmp(trigger->name.data, "Review status", 13));
    assert(semantic(f, cell_id)->name.length == 5 && cui_semantic_parent(f.app->ui, id) == cell_id);
    check_control_address(f, control, keys[0], 1);
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, control, &rect) == CUI_BRIDGE_OK && rect.width > 65);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, rect.x + rect.width * .5f,
                                    rect.y + rect.height * .5f) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_pointer_cursor(f.app->ui) == CUI_CURSOR_HELP);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    assert(semantic(f, id)->details.expanded);
    assert(semantic(f, popup_id)->role == CUI_ROLE_LISTBOX);
    assert(semantic(f, blocked_id)->disabled);
    assert(!cui_accessibility_action_supported(f.app->ui, blocked_id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_rect option, table;
    assert(cui_bridge_node_bounds(f.app, f.table, &table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, approved, &option) == CUI_BRIDGE_OK);
    const float outside_x =
        fminf(option.x + option.width,
              record->choice_popup.overlay.bounds.x + record->choice_popup.overlay.bounds.w) -
        5;
    const float option_y = option.y + option.height * .5f;
    assert(outside_x > table.x + table.width);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_MOVE, outside_x, option_y) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(cui_pointer_cursor(f.app->ui) == CUI_CURSOR_POINTER);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_DOWN, outside_x, option_y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_UP, outside_x, option_y) ==
           CUI_BRIDGE_OK);
    step(f);
    cell_select_notice(f, control, approved);
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == id);

    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(semantic(f, popup_id));
    key(f, CUI_BRIDGE_KEY_UP_ARROW);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_select_notice(f, control, ready);
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == id);

    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    assert(cui_accessibility_action_supported(f.app->ui, approved_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, approved_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_select_notice(f, control, approved);
    assert(cui_focused(f.app->ui) == id);
    assert(cui_bridge_set_disabled(f.app, control, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id)->disabled && semantic(f, id)->details.blocks_pointer_activation);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f);
    selected(f, 0, 0);

    assert(cui_bridge_set_disabled(f.app, control, 0) == CUI_BRIDGE_OK);
    step(f);
    const float tap_x = rect.x + rect.width * .5f, tap_y = rect.y + rect.height * .5f;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, tap_x, tap_y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, tap_x, tap_y);
    step(f);
    assert(semantic(f, popup_id));
    assert(cui_queue_accessibility_action(f.app->ui, bridge_node(f.app, ready)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && !semantic(f, popup_id) && !record->choice_popup.overlay.open);
    cell_select_value(f, control, approved);
    check_control_address(f, control, keys[0], 1);
    empty(f);

    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    const uint32_t reordered[] = {keys[1], keys[0], keys[2]};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, reordered, 3) ==
           CUI_BRIDGE_OK);
    bridge_data_table_owned *model = bridge_node(f.app, f.table)->data_table;
    model->state.scroll_y = 32;
    step(f);
    assert(semantic(f, id) && !semantic(f, popup_id));
    cell_select_value(f, control, approved);
    check_control_address(f, control, keys[0], 1);
    assert(cui_bridge_node_bounds(f.app, control, &rect) == CUI_BRIDGE_OK);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(semantic(f, popup_id));
    const float old_popup_y = record->choice_popup.overlay.bounds.y;
    model->state.scroll_y = 0;
    step(f);
    assert(semantic(f, popup_id) && cui_needs_redraw(f.app->ui));
    step(f);
    assert(record->choice_popup.overlay.bounds.y > old_popup_y);

    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, popup_id));
    model->state.scroll_x = 68;
    step(f);
    assert(model->state.scroll_x > 0);
    assert(!semantic(f, id) && !semantic(f, popup_id) && !record->choice_popup.overlay.open);
    cell_select_value(f, control, approved);
    empty(f);
    model->state.scroll_x = 0;
    step(f);
    assert(semantic(f, id) && !semantic(f, popup_id));
    assert(cui_bridge_node_bounds(f.app, control, &rect) == CUI_BRIDGE_OK);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(semantic(f, popup_id));
    assert(cui_bridge_node_remove(f.app, control) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_selected(f.app, control, &untouched) == CUI_BRIDGE_STALE_HANDLE);
    step(f);
    assert(!semantic(f, id) && !semantic(f, popup_id));
    empty(f);

    assert(cui_bridge_data_table_cell_select_create_v1(f.app, f.table, keys[0], 1, "Status",
                                                       &control) == CUI_BRIDGE_OK);
    for (size_t i = 0; i < BRIDGE_GROUP_MAX_ITEMS; ++i) {
        char label[24];
        snprintf(label, sizeof label, "Status %zu", i);
        (void)cell_select_option(f, control, label);
    }
    assert(cui_bridge_node_create(f.app, control, CUI_BRIDGE_ITEM, "Overflow", &untouched) ==
           CUI_BRIDGE_CAPACITY);
    assert(untouched.slot == 77 && untouched.generation == 99);
    cui_bridge_destroy(f.app);
}

static void cell_button_clipping(void) {
    fixture f = create(8);
    const cui_bridge_data_table_column_layout_v1 columns_layout[] = {
        {100, 20, 0, 0},
        {100, 20, 0, 0},
        {100, 20, 0, 0},
    };
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, columns_layout, 3,
                                                      sizeof columns_layout[0]) == CUI_BRIDGE_OK);
    cui_bridge_node button;
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, keys[0], 0, "archive",
                                                       &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Archive") == CUI_BRIDGE_OK);
    cui_id id = bridge_node(f.app, button)->id;
    cui_id cell = cui_table_cell_id(f.id, keys[0], 1);
    bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    step(f);
    assert(semantic(f, id));
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    table->state.scroll_y = 31;
    step(f);
    assert(semantic(f, cell) && !semantic(f, id));
    assert(!cui_accessibility_action_supported(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    empty(f);

    table->state.scroll_y = 20;
    step(f);
    assert(semantic(f, id));
    table->state.scroll_y = 0;
    table->state.scroll_x = 99;
    step(f);
    assert(semantic(f, cell) && !semantic(f, id));
    assert(!cui_accessibility_action_supported(f.app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));

    table->state.scroll_x = 90;
    step(f);
    assert(semantic(f, id));

    assert(cui_bridge_set_design_size(f.app, button, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node second;
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, keys[0], 1, "review",
                                                       &second) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, second, "Review") == CUI_BRIDGE_OK);
    cui_id second_id = bridge_node(f.app, second)->id;
    table->state.scroll_x = 99;
    step(f);
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, button, &rect) == CUI_BRIDGE_OK);
    assert(rect.width == 92 && rect.height == 24);
    assert(semantic(f, id) && semantic(f, cui_table_cell_id(f.id, keys[0], 2)));
    assert(!semantic(f, second_id));
    table->state.scroll_x = 90;
    step(f);
    assert(semantic(f, id) && semantic(f, second_id));
    const cui_bridge_data_table_column_padding_v1 padding = {.left = 12, .right = 16};
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, 1, &padding,
                                                       sizeof padding) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id) && !semantic(f, second_id));
    table->state.scroll_x = 76;
    step(f);
    assert(semantic(f, id) && semantic(f, second_id));
    cui_bridge_destroy(f.app);
}

static cui_bridge_rect padded_button_bounds(fixture f, cui_bridge_node button) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(f.app, button, &rect) == CUI_BRIDGE_OK);
    cui_rect cell = cui_bounds(f.app->ui, cui_table_cell_id(f.id, keys[0], 1));
    assert(rect.x == cell.x + 12 && rect.y == cell.y + 9);
    assert(rect.width == cell.w - 32 && rect.height == cell.h - 16);
    return rect;
}

static void column_padding(void) {
    fixture f = create(8);
    const uint32_t options =
        CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 | CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1;
    const cui_bridge_data_table_column_layout_v1 layout[] = {
        {100, 20, 0, options}, {100, 20, 0, options}, {100, 20, 0, options}};
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, layout, 3,
                                                      sizeof layout[0]) == CUI_BRIDGE_OK);
    cui_bridge_data_table_column_padding_v1 padding = {
        .left = 12, .right = 20, .top = 9, .bottom = 7};
    cui_bridge_data_table_column_padding_v1 got = {.left = 999};
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 0, &got, sizeof got) ==
           CUI_BRIDGE_EMPTY);
    assert(got.left == 999);
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, 0, &padding, 0) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_column_padding_v1(
               f.app, f.table, 3, &padding, sizeof padding) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, 0, &padding,
                                                       sizeof padding) == CUI_BRIDGE_OK);
    padding.right = NAN;
    assert(cui_bridge_data_table_set_column_padding_v1(
               f.app, f.table, 0, &padding, sizeof padding) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 0, &got, sizeof got) ==
           CUI_BRIDGE_OK);
    assert(got.left == 12 && got.right == 20 && got.top == 9 && got.bottom == 7);

    cui_bridge_node button;
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, keys[0], 0, "archive",
                                                       &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Archive") == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect rect = padded_button_bounds(f, button);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);

    bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    cui_focus(f.app->ui, cui_table_resize_id(f.id, 1));
    key(f, CUI_BRIDGE_KEY_RIGHT);
    step(f);
    assert(padded_button_bounds(f, button).width == rect.width + 8);
    assert(cui_table_move_column(table->model, 1, 1));
    step(f);
    assert(padded_button_bounds(f, button).x == rect.x + 100);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, NULL, 0, sizeof layout[0]) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(padded_button_bounds(f, button).x == rect.x);
    empty(f);

    /* The cell is still visible where the padded Button has gone out of view. */
    const cui_id cell = cui_table_cell_id(f.id, keys[0], 1);
    const cui_id button_id = bridge_node(f.app, button)->id;
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == button_id);
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    table->state.scroll_y = 27;
    step(f);
    assert(semantic(f, cell) && !semantic(f, button_id));
    assert(cui_focused(f.app->ui) != button_id);
    empty(f);
    table->state.scroll_y = 0;
    table->state.scroll_x = 85;
    step(f);
    assert(semantic(f, cell) && !semantic(f, button_id));
    table->state.scroll_x = 76;
    step(f);
    assert(cui_accessibility_action_supported(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 1);

    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys, 3) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 0, &got, sizeof got) ==
               CUI_BRIDGE_OK &&
           got.right == 20);
    assert(cui_bridge_data_table_set_column_padding_v1(
               f.app, f.table, 0, &(cui_bridge_data_table_column_padding_v1){0}, sizeof padding) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 0, &got, sizeof got) ==
               CUI_BRIDGE_OK &&
           got.left == 0 && got.right == 0);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 2, cells, keys, 2) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 0, &got, sizeof got) ==
           CUI_BRIDGE_EMPTY);
    assert(f.app->data_table_capacity_bytes == 0);
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, 1, &got, sizeof got) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set(f.app, f.table, columns, 2, cells, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_get_column_padding_v1(f.app, f.table, 1, &got, sizeof got) ==
           CUI_BRIDGE_EMPTY);
    assert(f.app->data_table_capacity_bytes == 0);
    cui_bridge_destroy(f.app);
}

static void sparse_content_limit(void) {
    fixture f = create(8);
    enum { row_count = 32, column_count = 3 };
    uint32_t row_keys[row_count];
    const char *values[row_count * column_count];
    for (uint32_t row = 0; row < row_count; ++row) {
        row_keys[row] = 1000 + row;
        for (uint32_t column = 0; column < column_count; ++column)
            values[row * column_count + column] = "Value";
    }
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, column_count, values, row_keys,
                                           row_count) == CUI_BRIDGE_OK);
    cui_bridge_node last, label;
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, row_keys[row_count - 1], 0,
                                                   "last", &last) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, last, CUI_BRIDGE_LABEL, "label", &label) == CUI_BRIDGE_OK);
    const char *long_label = "Last item with a label much wider than its column";
    assert(cui_bridge_set_text(f.app, label, long_label) == CUI_BRIDGE_OK);

    cui_bridge_node first = {0};
    for (uint32_t i = 0; i < CUI_BRIDGE_DATA_TABLE_MAX_CONTENT_SLOTS_V1 - 1; ++i) {
        char key[20];
        snprintf(key, sizeof key, "cell-%u", (unsigned)i);
        cui_bridge_node slot;
        assert(cui_bridge_data_table_content_create_v1(f.app, f.table, row_keys[i / column_count],
                                                       i % column_count, key,
                                                       &slot) == CUI_BRIDGE_OK);
        if (!i)
            first = slot;
    }
    cui_bridge_node unchanged = {99, 98};
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, 0, 0, "heading", &unchanged) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_data_table_footer_live_content_create_v1(f.app, f.table, 0, "footer",
                                                               &unchanged) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table,
                                                             row_keys[row_count - 1], 1, "live",
                                                             &unchanged) == CUI_BRIDGE_CAPACITY);
    assert(unchanged.slot == 99 && unchanged.generation == 98);
    assert(cui_bridge_node_remove(f.app, first) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, 0, 0, "heading", &unchanged) ==
           CUI_BRIDGE_OK);

    assert(!text_paint(draw(f), long_label));
    cui_bridge_rect cell;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, 0, &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(f.app, cell.x + 10, cell.y + 10, 0, -50) == CUI_BRIDGE_OK);
    step(f);
    cui_draw_list list = draw(f);
    const cui_draw_command *paint = text_paint(list, long_label);
    assert(paint);
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, row_count - 1, 0, &cell) ==
           CUI_BRIDGE_OK);
    assert(paint->bounds.x + paint->bounds.w > cell.x + cell.width);
    float right_edges[32] = {INFINITY};
    size_t depth = 0;
    for (const cui_draw_command *command = list.commands; command < paint; ++command) {
        if (command->type == CUI_DRAW_CLIP_PUSH) {
            assert(depth + 1 < sizeof right_edges / sizeof *right_edges);
            right_edges[depth + 1] =
                fminf(right_edges[depth], command->bounds.x + command->bounds.w);
            ++depth;
        } else if (command->type == CUI_DRAW_CLIP_POP) {
            assert(depth);
            --depth;
        }
    }
    assert(depth && right_edges[depth] <= cell.x + cell.width);
    cui_bridge_destroy(f.app);
}

static cui_bridge_node region_label(fixture f, cui_bridge_data_table_region_v1 region,
                                    const char *key, const char *text) {
    cui_bridge_node slot, label;
    assert(cui_bridge_data_table_region_content_create_v1(f.app, f.table, &region, sizeof region,
                                                          key, &slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, slot, CUI_BRIDGE_LABEL, text, &label) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, label, text) == CUI_BRIDGE_OK);
    return slot;
}

static bool has_status(fixture f, const char *name, bool busy) {
    size_t count;
    const cui_semantic *items = cui_semantics(f.app->ui, &count);
    const size_t length = strlen(name);
    for (size_t i = 0; i < count; ++i)
        if (items[i].role == CUI_ROLE_STATUS && items[i].details.busy == busy &&
            items[i].name.length == length && !memcmp(items[i].name.data, name, length))
            return true;
    return false;
}

static void grouped_and_status_regions(void) {
    fixture f = create(32);
    const uint32_t selected_key = keys[0];
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 64) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 290, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);

    char original_label[] = "Work queue";
    cui_bridge_data_table_group_v1 groups[] = {
        {0, 1, original_label}, {0, 2, "Team details"}, {1, 1, "Work"},
        {1, 1, "State"},        {1, 1, "Contact"},
    };
    const uint32_t size = sizeof *groups;
    assert(cui_bridge_data_table_configure_groups_v1(f.app, f.table, groups, 5, size) ==
           CUI_BRIDGE_OK);
    assert(f.app->data_table_capacity_bytes > 0);
    const size_t charged = f.app->data_table_capacity_bytes;
    original_label[0] = 'X';
    groups[1].span = 3;
    assert(cui_bridge_data_table_configure_groups_v1(f.app, f.table, groups, 5, size) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    groups[1].span = 2;
    groups[2].level = 2;
    assert(cui_bridge_data_table_configure_groups_v1(f.app, f.table, groups, 5, size) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_configure_groups_v1(
               f.app, f.table, (cui_bridge_data_table_group_v1[]){{0, 3, "Across the pin"}}, 1,
               size) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    uint32_t pinned;
    assert(cui_bridge_data_table_get_pinned_column_count_v1(f.app, f.table, &pinned) ==
               CUI_BRIDGE_OK &&
           pinned == 1);
    assert(f.app->data_table_capacity_bytes == charged);
    assert(text_paint(draw(f), "Work queue"));

    cui_bridge_data_table_region_v1 invalid = {.kind = CUI_BRIDGE_DATA_TABLE_GROUP_HEADING_V1,
                                               .group = 2};
    cui_bridge_node output = {111, 111};
    assert(cui_bridge_data_table_region_content_create_v1(f.app, f.table, &invalid, sizeof invalid,
                                                          "bad",
                                                          &output) == CUI_BRIDGE_INVALID_ARGUMENT &&
           output.slot == 111 && output.generation == 111);
    region_label(f,
                 (cui_bridge_data_table_region_v1){.kind = CUI_BRIDGE_DATA_TABLE_ROW_HEADING_V1,
                                                   .row_key = selected_key},
                 "row-heading", "Task");
    cui_bridge_node group_slot =
        region_label(f,
                     (cui_bridge_data_table_region_v1){
                         .kind = CUI_BRIDGE_DATA_TABLE_GROUP_HEADING_V1, .group = 1},
                     "team-heading", "Team");
    region_label(
        f, (cui_bridge_data_table_region_v1){.kind = CUI_BRIDGE_DATA_TABLE_LOADING_CONTENT_V1},
        "loading", "Preparing the inbox");
    region_label(f,
                 (cui_bridge_data_table_region_v1){.kind = CUI_BRIDGE_DATA_TABLE_EMPTY_CONTENT_V1},
                 "empty", "Inbox is clear");

    cui_draw_list list = draw(f);
    assert(text_paint(list, "Task") && text_paint(list, "Team") && text_paint(list, "Work queue"));
    assert(!text_paint(list, "Team details") && !text_paint(list, "Preparing the inbox"));
    const cui_semantic *team = semantic(f, cui_table_group_header_id(f.id, 0, 1));
    assert(team && team->role == CUI_ROLE_COLUMNHEADER && team->details.column_index == 2 &&
           team->name.length == 12 && !memcmp(team->name.data, "Team details", 12));
    const cui_semantic *row = semantic(f, cui_table_row_header_id(f.id, selected_key));
    assert(row && row->role == CUI_ROLE_ROWHEADER && row->name.length == 6 &&
           !memcmp(row->name.data, "Report", 6));

    click(f, bounds(f, selected_key), CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, selected_key, 0);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, selected_key,
               CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);

    const cui_rect pin = cui_bounds(f.app->ui, cui_table_group_header_id(f.id, 0, 0));
    const cui_rect team_before = cui_bounds(f.app->ui, cui_table_group_header_id(f.id, 0, 1));
    assert(cui_bridge_queue_scroll(f.app, team_before.x + 32, team_before.y + 16, -1, 0) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(cui_bounds(f.app->ui, cui_table_group_header_id(f.id, 0, 0)).x == pin.x);
    assert(cui_bounds(f.app->ui, cui_table_group_header_id(f.id, 0, 1)).x < team_before.x);

    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Preparing the inbox") && text_paint(list, "Team"));
    assert(!text_paint(list, "Task") && !text_paint(list, "Loading rows"));
    assert(has_status(f, "Loading rows", true));

    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, NULL, NULL, 0) ==
           CUI_BRIDGE_OK);
    assert(f.app->data_table_capacity_bytes == charged);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Inbox is clear") && text_paint(list, "Team"));
    assert(!text_paint(list, "No rows") && has_status(f, "No rows", false));
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, &selected_key, 1) ==
           CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Task") && text_paint(list, "Team") &&
           !text_paint(list, "Inbox is clear"));
    assert(cui_bridge_node_remove(f.app, group_slot) == CUI_BRIDGE_OK);
    assert(text_paint(draw(f), "Team details"));

    assert(cui_bridge_data_table_set(f.app, f.table, columns, 3, cells, 1) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(!text_paint(list, "Work queue") && !text_paint(list, "Task"));
    assert(f.app->data_table_capacity_bytes == 0);
    cui_bridge_destroy(f.app);
}

static const cui_semantic *summary_semantic(fixture f, unsigned expected_index) {
    size_t count;
    const cui_semantic *items = cui_semantics(f.app->ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_semantic *cell = &items[i];
        if (cell->role != CUI_ROLE_GRIDCELL || cell->details.row_index != expected_index)
            continue;
        const cui_semantic *row = semantic(f, cell->details.parent);
        assert(row && row->role == CUI_ROLE_ROW && row->details.row_index == expected_index);
        const cui_semantic *group = semantic(f, row->details.parent);
        assert(group && group->role == CUI_ROLE_ROWGROUP && group->details.parent == f.id);
        assert(cell->details.readonly && cell->details.column_index == 1 &&
               cui_semantic_column_span_v1(f.app->ui, i) == 4);
        assert(
            !cui_accessibility_action_supported(f.app->ui, cell->id, CUI_ACCESSIBILITY_ACTIVATE));
        return cell;
    }
    return NULL;
}

static void structured_grid_with_footer(void) {
    fixture f = create(16);
    const cui_bridge_data_table_group_v1 groups[] = {{0, 2, "Details"}, {0, 1, "People"}};
    assert(cui_bridge_data_table_configure_groups_v1(f.app, f.table, groups, 2, sizeof *groups) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_row_header_events_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_region_v1 region = {.kind =
                                                        CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1};
    cui_bridge_node footer, child;
    assert(cui_bridge_data_table_region_content_create_v1(f.app, f.table, &region, sizeof region,
                                                          "summary", &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_footer_live_content_create_v1(f.app, f.table, 0, "live", &child) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(text_paint(draw(f), "Table summary"));
    char label[] = "12 loaded files";
    assert(cui_bridge_set_text(f.app, footer, label) == CUI_BRIDGE_OK);
    label[0] = 'x';
    assert(cui_bridge_set_text(f.app, footer, "\xc0") == CUI_BRIDGE_INVALID_UTF8);
    cui_draw_list list = draw(f);
    assert(text_paint(list, "12 loaded files"));
    assert(semantic(f, f.id)->details.row_count == 15 &&
           semantic(f, f.id)->details.column_count == 4);
    const cui_semantic *leaf = semantic(f, cui_table_header_id(f.id, 1));
    assert(leaf && leaf->details.column_index == 2 && leaf->details.row_index == 2);
    const cui_semantic *leaf_row = semantic(f, leaf->details.parent);
    assert(leaf_row && leaf_row->role == CUI_ROLE_ROW && leaf_row->details.row_index == 2);
    const cui_semantic *header_group = semantic(f, leaf_row->details.parent);
    assert(header_group && header_group->role == CUI_ROLE_ROWGROUP &&
           header_group->details.parent == f.id);
    const cui_semantic *group = semantic(f, cui_table_group_header_id(f.id, 0, 0));
    assert(group && group->details.column_index == 2 && group->details.row_index == 1);
    size_t count;
    const cui_semantic *items = cui_semantics(f.app->ui, &count);
    assert(cui_semantic_column_span_v1(f.app->ui, (size_t)(group - items)) == 2);
    const cui_semantic *first = semantic(f, cui_table_row_header_id(f.id, keys[0]));
    assert(first && first->details.row_index == 3 && first->details.column_index == 1);
    const cui_semantic *summary = summary_semantic(f, 15);
    assert(summary && summary->name.length == strlen("12 loaded files"));
    const cui_rect original = summary->bounds;
    cui_bridge_rect hit = bounds(f, keys[0]);
    click(f, hit, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    row_notice(f, CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1, keys[0],
               CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    empty(f);
    selected(f, keys[0], 0);

    assert(cui_bridge_node_create(f.app, footer, CUI_BRIDGE_BUTTON, "interactive", &child) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, footer, CUI_BRIDGE_LABEL, "more", &child) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, child, "Painted summary") == CUI_BRIDGE_OK);
    list = draw(f);
    assert(text_paint(list, "Painted summary") && !text_paint(list, "12 loaded files"));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    summary = summary_semantic(f, 15);
    assert(summary && summary->disabled && summary->bounds.y == original.y &&
           summary->bounds.w == original.w && summary->bounds.h == original.h);
    assert(!semantic(f, cui_table_row_header_id(f.id, keys[0])));
    empty(f);

    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, footer) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, f.id)->details.row_count == 12 &&
           semantic(f, f.id)->details.column_count == 3 && !summary_semantic(f, 15));
    assert(semantic(f, cui_table_header_id(f.id, 1))->details.parent == f.id);
    cui_bridge_destroy(f.app);
}

static void shared_data_table_size(void) {
    fixture f = create(16);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(f.app, f.table, CUI_TABLE_SELECT_ROW) ==
           CUI_BRIDGE_OK);
    step(f);
    const cui_id header = cui_table_header_id(f.id, 1);
    const float theme_size = f.app->theme.font_size;
    assert(bounds(f, keys[0]).height == 32 && semantic(f, header)->bounds.h == 32);
    cui_bridge_rect target;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, 0, &target) == CUI_BRIDGE_OK);
    click(f, target, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, keys[0], 0);
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    empty(f);
    assert(cui_bridge_queue_scroll(f.app, target.x + 2, target.y + 2, 0, -1) == CUI_BRIDGE_OK);
    step(f);
    const bridge_data_table_owned *table = bridge_node(f.app, f.table)->data_table;
    assert(table->state.scroll_y == 48);
    const cui_bridge_design_size sizes[] = {CUI_BRIDGE_SIZE_XS, CUI_BRIDGE_SIZE_LG,
                                            CUI_BRIDGE_SIZE_INHERIT};
    const float heights[] = {20, 40, 32};
    const float fonts[] = {12, 18, theme_size};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        assert(cui_bridge_set_design_size(f.app, f.table, sizes[i]) == CUI_BRIDGE_OK);
        cui_draw_list list = draw(f);
        assert(bounds(f, keys[1]).height == heights[i]);
        assert(semantic(f, header)->bounds.h == heights[i]);
        assert(table->state.scroll_y == heights[i] + 16);
        const cui_draw_command *heading = text_paint(list, "Subject");
        const cui_draw_command *cell = text_paint(list, "Archive");
        assert(heading && cell && heading->font_size == fonts[i] && cell->font_size == fonts[i]);
        assert(f.app->theme.font_size == theme_size);
        selected(f, keys[0], 0);
        empty(f);
    }
    assert(cui_bridge_set_design_size(f.app, f.table, (cui_bridge_design_size)99) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(f);
    assert(semantic(f, header)->bounds.h == 32 && table->state.scroll_y == 48);

    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, 100000, 8) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, 75000) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_data_table_window_request_v1 request;
    assert(cui_bridge_data_table_claim_window_v1(f.app, f.table, sizeof request, &request) ==
           CUI_BRIDGE_OK);
    assert(request.visible_begin == 75000);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_2XL) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->window_view.visible_begin == 75000);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void scoped_data_table_type(void) {
    fixture f = create(16);
    const cui_bridge_data_table_group_v1 groups[] = {{0, 2, "Details"}, {0, 1, "People"}};
    assert(cui_bridge_data_table_configure_groups_v1(f.app, f.table, groups, 2, sizeof *groups) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    const cui_bridge_data_table_region_v1 region = {.kind =
                                                        CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1};
    cui_bridge_node footer, cell, child;
    assert(cui_bridge_data_table_region_content_create_v1(f.app, f.table, &region, sizeof region,
                                                          "summary", &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, keys[0], 1, "status", &cell) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_LABEL, "status-label", &child) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, child, "Filed") == CUI_BRIDGE_OK);
    const cui_bridge_data_table_column_padding_v1 padding = {.top = 8, .bottom = 6};
    assert(cui_bridge_data_table_set_column_padding_v1(f.app, f.table, 0, &padding,
                                                       sizeof padding) == CUI_BRIDGE_OK);

    step(f);
    const cui_id header = cui_table_header_id(f.id, 1);
    assert(bounds(f, keys[0]).height == 32 && semantic(f, header)->bounds.h == 32);
    assert(summary_semantic(f, 15)->bounds.h == 32);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_ITALIC | CUI_BRIDGE_TEXT_DEFAULT_COLOR,
        .font_size = 21,
        .line_height = 38,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
        .italic = 1,
        .color_rgba = 0xff0000ff,
    };
    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, &type) == CUI_BRIDGE_OK);
    cui_draw_list list = draw(f);
    assert(bounds(f, keys[0]).height == 52 && semantic(f, header)->bounds.h == 52);
    assert(summary_semantic(f, 15)->bounds.h == 52);
    const char *labels[] = {"Subject", "Details", "Report", "1", "Table summary"};
    for (size_t i = 0; i < sizeof labels / sizeof *labels; ++i) {
        const cui_draw_command *paint = text_paint(list, labels[i]);
        assert(paint && paint->font_size == 21 && paint->bounds.h == 38 &&
               paint->text_style.family == 7 && paint->text_style.italic &&
               paint->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
        assert(memcmp(&paint->color, &f.app->theme.text, sizeof paint->color) == 0);
    }

    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    list = draw(f);
    assert(bounds(f, keys[0]).height == 52);
    const cui_draw_command *scoped = text_paint(list, "Report");
    assert(scoped && scoped->font_size == 21 && scoped->bounds.h == 38);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    list = draw(f);
    const cui_draw_command *loading = text_paint(list, "Loading rows");
    assert(loading && loading->font_size == 21 && loading->text_style.family == 7);
    assert(memcmp(&loading->color, &f.app->theme.muted, sizeof loading->color) == 0);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, NULL) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect first = bounds(f, keys[0]);
    assert(first.height == 32);
    assert(cui_bridge_queue_scroll(f.app, first.x + 10, first.y + 12, 0, -1) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->state.scroll_y == 48);
    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, &type) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->state.scroll_y == 68);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys,
                                           sizeof keys / sizeof *keys) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->state.scroll_y == 68);
    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, NULL) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->state.scroll_y == 48);
    empty(f);

    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, 1000, 8) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, 150) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, &type) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_data_table_window_request_v1 request;
    assert(cui_bridge_data_table_claim_window_v1(f.app, f.table, sizeof request, &request) ==
               CUI_BRIDGE_OK &&
           request.visible_begin == 150);
    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, 300) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bridge_data_table_claim_window_v1(f.app, f.table, sizeof request, &request) ==
               CUI_BRIDGE_OK &&
           request.visible_begin == 300);
    cui_bridge_destroy(f.app);
}

static void live_footer_notice(fixture f, cui_bridge_node child, uint32_t kind, uint32_t payload) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == kind && notice.payload_kind == payload &&
           notice.node.slot == child.slot && notice.node.generation == child.generation);
    if (payload == CUI_BRIDGE_PAYLOAD_BOOLEAN)
        assert(notice.payload.boolean_value == 1);
}

static void live_footer(void) {
    fixture f = create(16);
    const cui_bridge_node unchanged = {99, 98};
    cui_bridge_node footer = unchanged, duplicate = unchanged, button, options, checkbox;
    const cui_bridge_data_table_region_v1 region = {.kind =
                                                        CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1};
    assert(cui_bridge_data_table_footer_live_content_create_v1(
               f.app, f.table, NAN, "invalid", &footer) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_footer_live_content_create_v1(
               f.app, f.table, 4097, "invalid", &footer) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_footer_live_content_create_v1(f.app, unchanged, 0, "missing",
                                                               &footer) == CUI_BRIDGE_STALE_HANDLE);
    assert(footer.slot == unchanged.slot && footer.generation == unchanged.generation);
    assert(cui_bridge_data_table_footer_live_content_create_v1(f.app, f.table, 0, "summary",
                                                               &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_region_content_create_v1(f.app, f.table, &region, sizeof region,
                                                          "passive",
                                                          &duplicate) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, footer, CUI_BRIDGE_SELECT, "popup", &duplicate) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(duplicate.slot == unchanged.slot && duplicate.generation == unchanged.generation);
    assert(cui_bridge_data_table_configure_row_headers_v1(f.app, f.table, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, footer, "Inbox actions") == CUI_BRIDGE_OK);
    assert(text_paint(draw(f), "Inbox actions"));
    const cui_semantic *summary = summary_semantic(f, 14);
    assert(summary && summary->bounds.h == 48);
    const cui_id summary_id = summary->id;
    const cui_rect fixed = summary->bounds;

    assert(cui_bridge_node_create(f.app, footer, CUI_BRIDGE_BUTTON, "archive", &button) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Archive") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, footer, CUI_BRIDGE_COLUMN, "options", &options) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, options, CUI_BRIDGE_CHECKBOX, "details", &checkbox) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, checkbox, "Details") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(f.app, footer, 8) == CUI_BRIDGE_OK);
    step(f);
    const cui_id button_id = bridge_node(f.app, button)->id;
    const cui_id checkbox_id = bridge_node(f.app, checkbox)->id;
    assert(semantic(f, button_id)->role == CUI_ROLE_BUTTON &&
           semantic(f, checkbox_id)->role == CUI_ROLE_CHECKBOX);
    assert(cui_semantic_parent(f.app->ui, button_id) == summary_id &&
           cui_semantic_parent(f.app->ui, checkbox_id) == summary_id);
    cui_bridge_rect cell, action;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 1, 1, &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(f.app, cell.x + 6, cell.y + 6, -3, -3) == CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.table)->data_table->state.scroll_x > 0 &&
           bridge_node(f.app, f.table)->data_table->state.scroll_y > 0);
    summary = summary_semantic(f, 14);
    assert(summary && summary->bounds.x == fixed.x && summary->bounds.y == fixed.y);
    assert(cui_bridge_node_bounds(f.app, button, &action) == CUI_BRIDGE_OK);

    click(f, action, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    live_footer_notice(f, button, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_focused(f.app->ui) == button_id);
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y);
    step(f);
    live_footer_notice(f, button, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    key(f, CUI_BRIDGE_KEY_TAB);
    step(f);
    assert(cui_focused(f.app->ui) == checkbox_id);
    key(f, CUI_BRIDGE_KEY_SPACE);
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    live_footer_notice(f, button, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    live_footer_notice(f, checkbox, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_BOOLEAN);
    empty(f);
    selected(f, 0, 0);

    assert(cui_bridge_set_gap(f.app, footer, 240) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, checkbox_id) && !cui_focused(f.app->ui));
    assert(!cui_accessibility_action_supported(f.app->ui, checkbox_id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_set_gap(f.app, footer, 8) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, checkbox_id)->checked);

    click(f, action, CUI_BRIDGE_POINTER_PRIMARY);
    assert(cui_bridge_set_disabled(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, button_id)->disabled && semantic(f, checkbox_id)->disabled);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_queue_accessibility_action(f.app->ui, checkbox_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, checkbox_id)->disabled && semantic(f, checkbox_id)->checked);
    assert(!cui_accessibility_action_supported(f.app->ui, checkbox_id, CUI_ACCESSIBILITY_ACTIVATE));
    empty(f);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, NULL, NULL, 0) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(summary_semantic(f, 2)->bounds.y == fixed.y && semantic(f, checkbox_id)->checked);
    assert(cui_bridge_node_remove(f.app, button) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, options) == CUI_BRIDGE_OK);
    assert(text_paint(draw(f), "Inbox actions"));
    assert(cui_bridge_node_remove(f.app, footer) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, summary_id));
    assert(cui_bridge_set_disabled(f.app, checkbox, 0) == CUI_BRIDGE_STALE_HANDLE);
    empty(f);
    assert(cui_bridge_data_table_footer_live_content_create_v1(f.app, f.table, 60, "large",
                                                               &footer) == CUI_BRIDGE_OK);
    step(f);
    assert(summary_semantic(f, 2)->bounds.h == 60);
    cui_bridge_destroy(f.app);
}

static void live_cell_layout(void) {
    fixture f = create(16);
    const uint32_t row_key = keys[0], source = 1;
    const cui_bridge_node unchanged = {99, 98};
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {120, 96, 160, 0},
        {160, 120, 220, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
        {160, 120, 220, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 300, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node slot = unchanged, button, nested, checkbox, rejected = unchanged;
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table, 0, source, "invalid",
                                                             &slot) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table, 555, source, "missing",
                                                             &slot) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(slot.slot == unchanged.slot && slot.generation == unchanged.generation);
    assert(cui_bridge_data_table_cell_live_content_create_v1(
               f.app, f.table, row_key, source, "review actions", &slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_content_create_v1(f.app, f.table, row_key, source, "passive",
                                                   &rejected) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, row_key, source, "another",
                                                       &rejected) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, slot, CUI_BRIDGE_DIALOG, "popup", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == unchanged.slot && rejected.generation == unchanged.generation);
    assert(text_paint(draw(f), "Ready"));
    assert(cui_bridge_node_create(f.app, slot, CUI_BRIDGE_BUTTON, "open", &button) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Open") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, button, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, slot, CUI_BRIDGE_COLUMN, "options", &nested) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, nested, CUI_BRIDGE_CHECKBOX, "watch", &checkbox) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, checkbox, "Watch") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, checkbox, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(f.app, slot, 8) == CUI_BRIDGE_OK);
    step(f);
    check_control_address(f, slot, row_key, source);
    check_control_address(f, button, row_key, source);
    check_control_address(f, checkbox, row_key, source);
    const cui_id cell_id = cui_table_cell_id(f.id, row_key, (cui_id)source + 1);
    const cui_id button_id = bridge_node(f.app, button)->id;
    const cui_id checkbox_id = bridge_node(f.app, checkbox)->id;
    assert(cui_semantic_parent(f.app->ui, button_id) == cell_id &&
           cui_semantic_parent(f.app->ui, checkbox_id) == cell_id);
    const cui_semantic *cell_semantic = semantic(f, cell_id);
    assert(cell_semantic && cell_semantic->name.length == 5 &&
           !memcmp(cell_semantic->name.data, "Ready", 5));
    cui_bridge_rect cell, action, watch;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, source, &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, button, &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, checkbox, &watch) == CUI_BRIDGE_OK);
    assert(action.x >= cell.x + 4 && watch.x >= action.x + action.width + 7.9f &&
           watch.x + watch.width <= cell.x + cell.width);
    click(f, action, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, source + 1);
    assert(cui_focused(f.app->ui) == button_id);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, source + 1);
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, x, y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, x, y);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, source + 1);
    key(f, CUI_BRIDGE_KEY_TAB);
    step(f);
    assert(cui_focused(f.app->ui) == checkbox_id);
    key(f, CUI_BRIDGE_KEY_SPACE);
    step(f);
    check_cell_boolean(f, checkbox, 1);

    assert(cui_bridge_set_disabled(f.app, checkbox, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, watch, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    empty(f); /* Disabled children do not click through to the grid cell. */
    selected(f, 0, 0);
    assert(cui_bridge_set_disabled(f.app, checkbox, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == button_id);
    assert(cui_bridge_queue_scroll(f.app, x, y, -1.5f, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, button_id) && !cui_focused(f.app->ui));
    assert(!cui_accessibility_action_supported(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(semantic(f, checkbox_id)->checked); /* Cell and later child remain partly visible. */
    assert(cui_bridge_queue_scroll(f.app, x, y, 2, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, button_id));

    assert(cui_bridge_queue_scroll(f.app, x, y, 0, -.75f) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    assert(!semantic(f, button_id) && !semantic(f, checkbox_id));
    empty(f); /* The full scroll-out is applied before the child can activate. */
    assert(cui_bridge_queue_scroll(f.app, x, y, 0, 2) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, checkbox_id)->checked);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, button_id) && !semantic(f, checkbox_id));
    check_control_address(f, checkbox, row_key, source);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, checkbox_id)->checked);

    const uint32_t reordered[] = {keys[1], row_key, keys[2]};
    const char *const reordered_cells[] = {"Notes", "Draft",   "Sam",   "Report", "Ready",
                                           "Alex",  "Archive", "Ready", "Jo"};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered_cells, reordered,
                                           3) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 465, 96) == CUI_BRIDGE_OK);
    assert(cui_table_move_column(bridge_node(f.app, f.table)->data_table->model, source + 1, 2));
    step(f);
    cell_semantic = semantic(f, cell_id);
    assert(cell_semantic && cell_semantic->details.column_index == 3 &&
           cell_semantic->details.row_index == 2 && semantic(f, checkbox_id)->checked);
    check_control_address(f, checkbox, row_key, source);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered_cells, reordered,
                                           1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, button_id));
    check_control_address(f, button, row_key, source);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered_cells, reordered,
                                           3) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, checkbox_id)->checked);
    assert(cui_accessibility_action_supported(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    const cui_bridge_data_table_cell_button_notice_v1 copied =
        cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                           CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, source + 1);
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    assert(f.app->event_count == 1);
    assert(cui_bridge_node_remove(f.app, slot) == CUI_BRIDGE_OK);
    empty(f); /* The bridge drops unread notices from removed nodes. */
    assert(copied.row == row_key && copied.column == source + 1);
    assert(cui_bridge_set_checked(f.app, checkbox, 0) == CUI_BRIDGE_STALE_HANDLE);
    assert(text_paint(draw(f), "Ready") && !semantic(f, checkbox_id));
    cui_bridge_destroy(f.app);
}

static void live_cell_select(void) {
    fixture f = create(16);
    const uint32_t row_key = keys[0], source = 1;
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {96, 20, 0, 0}, {200, 20, 0, 0}, {160, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 295, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node cell, stack, control, button, rejected = {42, 63};
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table, row_key, source,
                                                             "Edit", &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_COLUMN, "editor layout", &stack) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, stack, CUI_BRIDGE_SELECT, "status", &control) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, control, "Review status") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(f.app, control, "Choose") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, control, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(f.app, cell, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_BUTTON, "open report", &button) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Open report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, button, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    cui_bridge_node ready = cell_select_option(f, control, "Ready");
    cui_bridge_node approved = cell_select_option(f, control, "Approved");
    assert(cui_bridge_node_create(f.app, ready, CUI_BRIDGE_LABEL, "ignored", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == 42 && rejected.generation == 63);
    assert(cui_bridge_set_selected(f.app, control, ready) == CUI_BRIDGE_OK);
    step(f);
    empty(f);

    cui_bridge_node_record *record = bridge_node(f.app, control);
    const cui_id trigger_id = record->id, popup_id = record->choice_popup.overlay.id;
    const cui_id button_id = bridge_node(f.app, button)->id;
    const cui_id ready_id = bridge_node(f.app, ready)->id;
    const cui_id cell_id = cui_table_cell_id(f.id, row_key, source + 1);
    assert(cui_semantic_parent(f.app->ui, trigger_id) == cell_id &&
           cui_semantic_parent(f.app->ui, button_id) == cell_id);
    assert(semantic(f, trigger_id)->name.length == strlen("Review status"));
    assert(semantic(f, cell_id)->name.length == strlen("Ready"));
    check_control_address(f, control, row_key, source);
    cui_bridge_rect trigger, action, table, option;
    assert(cui_bridge_node_bounds(f.app, control, &trigger) == CUI_BRIDGE_OK &&
           cui_bridge_node_bounds(f.app, button, &action) == CUI_BRIDGE_OK &&
           trigger.x + trigger.width < action.x);
    click(f, trigger, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(semantic(f, popup_id)->role == CUI_ROLE_LISTBOX);
    assert(cui_bridge_node_bounds(f.app, f.table, &table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, approved, &option) == CUI_BRIDGE_OK);
    const float x = option.x + option.width - 8, y = option.y + option.height * .5f;
    assert(x > table.x + table.width);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(f);
    cell_select_notice(f, control, approved);
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == trigger_id);

    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(cui_accessibility_action_supported(f.app->ui, ready_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, ready_id, CUI_ACCESSIBILITY_ACTIVATE));
    bridge_data_table_owned *model = bridge_node(f.app, f.table)->data_table;
    /* Move the pane while the open Select owns modal scroll input. */
    model->state.scroll_x = 96;
    step(f);
    assert(semantic(f, cell_id) && semantic(f, button_id));
    assert(!semantic(f, trigger_id) && !semantic(f, popup_id) &&
           !record->choice_popup.overlay.open);
    assert(!cui_focused(f.app->ui) &&
           !cui_accessibility_action_supported(f.app->ui, ready_id, CUI_ACCESSIBILITY_ACTIVATE));
    cell_select_value(f, control, approved);
    empty(f);
    model->state.scroll_x = 0;
    step(f);
    assert(semantic(f, trigger_id) && !semantic(f, popup_id));
    check_control_address(f, control, row_key, source);
    assert(cui_queue_accessibility_action(f.app->ui, trigger_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    assert(semantic(f, popup_id));
    assert(cui_queue_accessibility_action(f.app->ui, ready_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_select_notice(f, control, ready);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(semantic(f, popup_id));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, trigger_id) && !semantic(f, popup_id) &&
           !record->choice_popup.overlay.open);
    cell_select_value(f, control, ready);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, trigger_id) && !semantic(f, popup_id));
    click(f, action, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_button_notice(f, button, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, source + 1);
    cui_bridge_destroy(f.app);
}

static void cell_menu_notice(fixture f, cui_bridge_node control, cui_bridge_node item,
                             uint8_t source) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice) == CUI_BRIDGE_OK);
    assert(notice.node.slot == control.slot && notice.node.generation == control.generation);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND);
    assert(notice.payload.menu_command.command.slot == item.slot &&
           notice.payload.menu_command.command.generation == item.generation &&
           notice.payload.menu_command.source == source &&
           notice.payload.menu_command.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           notice.legacy.selected.slot == item.slot);
    selected(f, 0, 0);
    empty(f);
}

static void live_cell_menus(void) {
    fixture f = create(16);
    const uint32_t row_key = keys[1], source = 1;
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {96, 20, 0, 0}, {224, 20, 0, 0}, {160, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 324, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node cell, menu, split, rejected = {42, 63};
    assert(cui_bridge_data_table_cell_live_content_create_v1(
               f.app, f.table, row_key, source, "Review actions", &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(f.app, cell, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_MENU, "Actions", &menu) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, menu, "Actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, menu, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, menu, 84, 0) == CUI_BRIDGE_OK);
    cui_bridge_node archive = cell_select_option(f, menu, "Archive");
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_DROPDOWN_BUTTON, "Review", &split) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, split, "Review") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(f.app, split, "Review options") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, split, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, split, 84, 0) == CUI_BRIDGE_OK);
    cui_bridge_node mark = cell_select_option(f, split, "Mark ready");
    assert(cui_bridge_node_create(f.app, split, CUI_BRIDGE_LABEL, "Invalid", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, mark, CUI_BRIDGE_ITEM, "Invalid", &rejected) ==
               CUI_BRIDGE_INVALID_STATE &&
           rejected.slot == 42 && rejected.generation == 63);
    step(f);
    empty(f);

    const cui_id cell_id = cui_table_cell_id(f.id, row_key, source + 1);
    const cui_id menu_id = bridge_node(f.app, menu)->id, split_id = bridge_node(f.app, split)->id;
    const cui_id trigger = bridge_dropdown_part_id(split_id, true);
    const cui_id primary = bridge_dropdown_part_id(split_id, false);
    const cui_id archive_id = bridge_node(f.app, archive)->id;
    const cui_id mark_id = bridge_node(f.app, mark)->id;
    cui_overlay *menu_popup = &bridge_node(f.app, menu)->choice_popup.overlay;
    cui_overlay *split_popup = &bridge_node(f.app, split)->menu_state.overlay;
    assert(cui_semantic_parent(f.app->ui, menu_id) == cell_id &&
           cui_semantic_parent(f.app->ui, trigger) == cell_id &&
           cui_semantic_parent(f.app->ui, primary) == cell_id);
    check_control_address(f, menu, row_key, source);
    check_control_address(f, mark, row_key, source);
    cui_bridge_rect menu_bounds, trigger_bounds, primary_bounds, option_bounds;
    assert(cui_bridge_node_bounds(f.app, menu, &menu_bounds) == CUI_BRIDGE_OK);
    assert(cui_bridge_dropdown_part_bounds(f.app, split, 0, &primary_bounds) == CUI_BRIDGE_OK);
    assert(cui_bridge_dropdown_part_bounds(f.app, split, 1, &trigger_bounds) == CUI_BRIDGE_OK);
    assert(menu_bounds.width == 84 && primary_bounds.width + trigger_bounds.width == 84);
    click(f, menu_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(menu_popup->open && !menu_popup->modal && menu_popup->bounds.w == 84);
    assert(cui_queue_accessibility_action(f.app->ui, archive_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cell_menu_notice(f, menu, archive, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);

    click(f, trigger_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(split_popup->open && !split_popup->modal && split_popup->bounds.w == 84 &&
           split_popup->bounds.x == primary_bounds.x);
    click(f, primary_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cui_bridge_notification_v1 notice;
    assert(poll(f, CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_NONE && notice.node.slot == split.slot &&
           !split_popup->open);
    selected(f, 0, 0);
    empty(f);

    click(f, trigger_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(cui_bridge_node_bounds(f.app, mark, &option_bounds) == CUI_BRIDGE_OK);
    assert(option_bounds.y + option_bounds.height > menu_bounds.y + menu_bounds.height);
    const float option_x = option_bounds.x + option_bounds.width * .5f;
    const float option_y = option_bounds.y + option_bounds.height * .5f;
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, option_x, option_y);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, option_x, option_y);
    step(f);
    cell_menu_notice(f, split, mark, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(cui_focused(f.app->ui) == trigger);

    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    assert(split_popup->open);
    assert(cui_queue_accessibility_action(f.app->ui, mark_id, CUI_ACCESSIBILITY_ACTIVATE));
    const uint32_t reordered[] = {keys[0], keys[2], row_key};
    const char *const reordered_cells[] = {"Report", "Ready", "Alex",  "Archive", "Ready",
                                           "Jo",     "Notes", "Draft", "Sam"};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, reordered_cells, reordered,
                                           3) == CUI_BRIDGE_OK);
    step(f);
    assert(!split_popup->open && !semantic(f, mark_id));
    empty(f);
    check_control_address(f, split, row_key, source);
    step(f); /* The move's inert submission publishes fresh hit targets on the follow-up. */
    assert(cui_bridge_dropdown_part_bounds(f.app, split, 1, &trigger_bounds) == CUI_BRIDGE_OK &&
           trigger_bounds.y > menu_bounds.y);
    click(f, trigger_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(split_popup->open);
    key(f, CUI_BRIDGE_KEY_ESCAPE);
    step(f);
    assert(!split_popup->open && cui_focused(f.app->ui) == trigger);
    empty(f);

    click(f, trigger_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(split_popup->open);
    assert(cui_queue_accessibility_action(f.app->ui, mark_id, CUI_ACCESSIBILITY_ACTIVATE));
    /* The command stays visible after a horizontal scroll, but at a new x. */
    assert(cui_bridge_queue_scroll(f.app, menu_bounds.x, menu_bounds.y, -1, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!split_popup->open);
    empty(f);
    step(f);
    cui_bridge_rect shifted;
    assert(cui_bridge_dropdown_part_bounds(f.app, split, 1, &shifted) == CUI_BRIDGE_OK &&
           shifted.x < trigger_bounds.x && semantic(f, trigger));
    trigger_bounds = shifted;

    click(f, trigger_bounds, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(split_popup->open);
    assert(cui_queue_accessibility_action(f.app->ui, mark_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!split_popup->open && !semantic(f, trigger));
    empty(f);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, trigger) && !split_popup->open);
    check_control_address(f, split, row_key, source);
    assert(cui_bridge_queue_scroll(f.app, menu_bounds.x, menu_bounds.y, 1, 0) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(f.app->ui, primary, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    empty(f);
    step(f);
    assert(cui_accessibility_action_supported(f.app->ui, primary, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!split_popup->open);
    check_control_address(f, split, row_key, source);
    cui_bridge_destroy(f.app);
}

static void cell_combobox_notice(fixture f, cui_bridge_node control, uint32_t reason,
                                 cui_bridge_node selected_item, const char *query) {
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(f.app, sizeof notice, CUI_BRIDGE_VALUE_COMBOBOX_V1,
                                                 &notice, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.node_kind == CUI_BRIDGE_COMBOBOX &&
           notice.node.slot == control.slot && notice.node.generation == control.generation);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
           notice.payload.combobox.reason == reason);
    assert(notice.payload.combobox.selected.slot == selected_item.slot &&
           notice.payload.combobox.selected.generation == selected_item.generation);
    assert(required == strlen(query) + 1 && !strcmp(text, query));
}

static void live_cell_combobox(void) {
    fixture f = create(16);
    const uint32_t row_key = keys[0], source = 1;
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {96, 20, 0, 0}, {240, 20, 0, 0}, {168, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 310, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node cell, control, button, rejected = {42, 63};
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table, row_key, source,
                                                             "Edit", &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_COMBOBOX, "Find owner", &control) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(f.app, control, "Find owner") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, control, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, control, -1, 22) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(f.app, control, 120, 22) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(f.app, cell, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, cell, CUI_BRIDGE_BUTTON, "open report", &button) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Open report") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, button, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    cui_bridge_node first = cell_select_option(f, control, "Café team");
    cui_bridge_node second = cell_select_option(f, control, "Pêche team");
    assert(cui_bridge_node_create(f.app, second, CUI_BRIDGE_LABEL, "unused", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(rejected.slot == 42 && rejected.generation == 63);
    assert(cui_bridge_set_selected(f.app, control, first) == CUI_BRIDGE_OK);
    step(f);
    empty(f);

    cui_bridge_node_record *record = bridge_node(f.app, control);
    const cui_id id = record->id, popup_id = record->choice_popup.overlay.id;
    const cui_id button_id = bridge_node(f.app, button)->id;
    const cui_id cell_id = cui_table_cell_id(f.id, row_key, source + 1);
    assert(cui_semantic_parent(f.app->ui, id) == cell_id &&
           cui_semantic_parent(f.app->ui, button_id) == cell_id);
    assert(semantic(f, id)->role == CUI_ROLE_TEXTBOX &&
           semantic(f, cell_id)->name.length == strlen("Ready"));
    check_control_address(f, control, row_key, source);
    cui_bridge_rect field, adjacent, table, option;
    assert(cui_bridge_node_bounds(f.app, control, &field) == CUI_BRIDGE_OK &&
           cui_bridge_node_bounds(f.app, button, &adjacent) == CUI_BRIDGE_OK &&
           field.width == 120 && field.height == 22 && field.x + field.width < adjacent.x);

    click(f, field, CUI_BRIDGE_POINTER_PRIMARY);
    assert(cui_bridge_queue_text(f.app, "ÊCHE") == CUI_BRIDGE_OK);
    step(f);
    cell_combobox_notice(f, control, CUI_BRIDGE_COMBOBOX_QUERY_V1, first, "ÊCHE");
    assert(semantic(f, popup_id)->role == CUI_ROLE_LISTBOX &&
           !semantic(f, bridge_node(f.app, first)->id));
    assert(cui_bridge_node_bounds(f.app, f.table, &table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, second, &option) == CUI_BRIDGE_OK);
    const float x = option.x + option.width - 8, y = option.y + option.height * .5f;
    assert(x > table.x + table.width);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(f);
    cell_combobox_notice(f, control, CUI_BRIDGE_COMBOBOX_SELECTION_V1, second, "ÊCHE");
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == id);
    selected(f, 0, 0);

    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    assert(semantic(f, popup_id));
    key(f, CUI_BRIDGE_KEY_ESCAPE);
    step(f);
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == id);
    cell_select_value(f, control, second);
    cell_input_value(f, control, "ÊCHE");
    empty(f);

    assert(cui_bridge_set_text(f.app, control, "") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    assert(semantic(f, popup_id));
    cui_text_input_state input;
    assert(cui_get_text_input_config(f.app->ui, &input) && input.owner == id);
    const uint64_t generation = input.generation;
    assert(cui_queue_text_input_event_v1(
        f.app->ui, generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = id}));
    step(f);
    assert(record->choice_popup.query_behavior.composition &&
           record->choice_popup.query_behavior.composition->active);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = id,
                              .text_data = "stale",
                              .text_length = 5};
    assert(cui_queue_text_input_event_v1(f.app->ui, generation, commit));
    assert(cui_bridge_queue_scroll(f.app, table.x + 8, field.y + 4, -3, 0) == CUI_BRIDGE_OK);
    step(f);
    bridge_data_table_owned *model = bridge_node(f.app, f.table)->data_table;
    assert(model->state.scroll_x == 144);
    assert(semantic(f, cell_id) && semantic(f, button_id));
    assert(!semantic(f, id) && !semantic(f, popup_id) && !record->choice_popup.overlay.open);
    assert(!cui_get_text_input_config(f.app->ui, &input) &&
           !cui_queue_text_input_event_v1(f.app->ui, generation, commit));
    cell_select_value(f, control, second);
    cell_input_value(f, control, "");
    empty(f);

    assert(cui_bridge_queue_scroll(f.app, table.x + 8, field.y + 4, 3, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, id) && !semantic(f, popup_id));
    check_control_address(f, control, row_key, source);
    assert(cui_queue_accessibility_action(f.app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_get_text_input_config(f.app->ui, &input) && input.owner == id &&
           input.generation != generation);
    assert(cui_bridge_queue_text(f.app, "Caf") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cell_combobox_notice(f, control, CUI_BRIDGE_COMBOBOX_QUERY_V1, second, "Caf");
    cell_combobox_notice(f, control, CUI_BRIDGE_COMBOBOX_SELECTION_V1, first, "Caf");
    empty(f);
    selected(f, 0, 0);
    assert(!semantic(f, popup_id) && cui_focused(f.app->ui) == id);

    assert(cui_bridge_set_text(f.app, control, "") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    const cui_id second_id = bridge_node(f.app, second)->id;
    assert(semantic(f, popup_id) &&
           cui_queue_accessibility_action(f.app->ui, second_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, id) && !semantic(f, popup_id) &&
           !cui_get_text_input_config(f.app->ui, &input));
    cell_input_value(f, control, "");
    cell_select_value(f, control, first);
    empty(f);
    cui_bridge_destroy(f.app);
}

static const uint32_t calendar_notice_mask =
    CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1 |
    CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;

static cui_bridge_notification_v1 cell_calendar_notice(fixture f, cui_bridge_node picker,
                                                       uint32_t payload) {
    cui_bridge_notification_v1 event;
    assert(poll(f, calendar_notice_mask, &event) == CUI_BRIDGE_OK);
    assert(event.node.slot == picker.slot && event.node.generation == picker.generation);
    assert(event.payload_kind == payload);
    return event;
}

static void cell_calendar_edge(fixture f, cui_bridge_node picker, bool open, uint32_t reason,
                               uint32_t source, uint32_t index) {
    const cui_bridge_notification_v1 event =
        cell_calendar_notice(f, picker, CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP);
    const cui_bridge_date_picker_popup_notice_v1 edge = event.payload.date_picker_popup;
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && edge.open == open &&
           edge.reason == reason && edge.source == source && edge.event_index == index &&
           edge.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
}

static cui_bridge_node live_cell_calendar(fixture f, uint32_t row, cui_bridge_kind kind) {
    const cui_bridge_data_table_column_layout_v1 widths[] = {
        {100, 20, 0, 0}, {210, 20, 0, 0}, {200, 20, 0, 0}};
    assert(cui_bridge_set_visual_size(f.app, f.table, 322, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, f.table, widths, 3, sizeof *widths) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    cui_bridge_node slot, column, picker;
    assert(cui_bridge_data_table_cell_live_content_create_v1(f.app, f.table, row, 1, "Schedule",
                                                             &slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, slot, CUI_BRIDGE_COLUMN, "Schedule controls", &column) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, column, kind, "Review appointment", &picker) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, picker, "Review appointment") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, picker, 122, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, picker, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(f.app, picker, 1) == CUI_BRIDGE_OK);
    return picker;
}

static void live_cell_date_picker(void) {
    fixture f = create(16);
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const uint32_t keyboard = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    const uint32_t accessible = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
    const cui_bridge_node picker = live_cell_calendar(f, keys[0], CUI_BRIDGE_DATE_PICKER);
    const cui_bridge_date_picker_actions_config_v1 setup = {
        .struct_size = sizeof setup,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
        .cleanable = 1};
    assert(cui_bridge_date_picker_set_actions_v1(f.app, picker, &setup, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(f.app, picker, (cui_bridge_date){2026, 12, 1}) == CUI_BRIDGE_OK);
    const cui_bridge_node root = {f.app->root, f.app->nodes[f.app->root].generation};
    cui_bridge_node outside;
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_BUTTON, "Inbox", &outside) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, outside, "Inbox") == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    check_control_address(f, picker, keys[0], 1);

    cui_bridge_node_record *record = bridge_node(f.app, picker);
    const cui_id trigger = record->id, clear = record->date_actions->clear_id;
    cui_overlay *popup = &record->date_picker_state.overlay;
    cui_bridge_rect field, table, other;
    assert(cui_bridge_node_bounds(f.app, picker, &field) == CUI_BRIDGE_OK && field.width == 122);
    assert(cui_bridge_node_bounds(f.app, f.table, &table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, outside, &other) == CUI_BRIDGE_OK);
    assert(cui_semantic_parent(f.app->ui, trigger) == cui_table_cell_id(f.id, keys[0], 2));
    assert(cui_core_previous_pointer_region(f.app->ui, clear));

    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, field.x + 12, field.y + field.height / 2);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, field.x + 12, field.y + field.height / 2);
    step(f);
    cell_calendar_edge(f, picker, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    assert(popup->open && !popup->modal &&
           popup->bounds.x + popup->bounds.w > table.x + table.width);
    assert(popup->bounds.y >= field.y + field.height &&
           popup->bounds.y >= cui_bounds(f.app->ui, clear).y + cui_bounds(f.app->ui, clear).h);
    key(f, CUI_BRIDGE_KEY_ESCAPE);
    step(f);
    cell_calendar_edge(f, picker, false, CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1, keyboard, 0);
    assert(!popup->open && cui_focused(f.app->ui) == trigger);

    click(f, field, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_calendar_edge(f, picker, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    click(f, other, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    cell_calendar_edge(f, picker, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1, pointer, 0);
    cui_bridge_notification_v1 activation;
    assert(poll(f, calendar_notice_mask, &activation) == CUI_BRIDGE_OK &&
           activation.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && activation.node.slot == outside.slot);
    assert(!popup->open && cui_focused(f.app->ui) == bridge_node(f.app, outside)->id);

    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    const cui_id calendar = cui_date_picker_calendar_id(trigger);
    const cui_id first_day = cui_calendar_day_id(calendar, (cui_date){2026, 12, 2});
    assert(popup->open && semantic(f, first_day));
    assert(cui_queue_accessibility_action(f.app->ui, first_day, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    const cui_bridge_notification_v1 date =
        cell_calendar_notice(f, picker, CUI_BRIDGE_PAYLOAD_DATE);
    assert(date.kind == CUI_BRIDGE_NOTIFY_CHANGE && date.payload.date.year == 2026 &&
           date.payload.date.month == 12 && date.payload.date.day == 2);
    cell_calendar_edge(f, picker, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1, accessible, 0);
    assert(!popup->open && cui_focused(f.app->ui) == trigger);
    selected(f, 0, 0);

    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    const cui_id stale = cui_calendar_day_id(calendar, (cui_date){2026, 12, 3});
    assert(popup->open && semantic(f, stale));
    assert(cui_queue_accessibility_action(f.app->ui, stale, CUI_ACCESSIBILITY_ACTIVATE));
    const uint32_t reordered[] = {keys[1], keys[0], keys[2]};
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, reordered, 3) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && !semantic(f, stale));
    assert(poll(f, calendar_notice_mask, &activation) == CUI_BRIDGE_EMPTY);
    step(f);
    assert(cui_core_previous_pointer_region(f.app->ui, trigger));
    check_control_address(f, picker, keys[0], 1);
    cui_bridge_date value;
    assert(cui_bridge_get_date(f.app, picker, &value) == CUI_BRIDGE_OK && value.day == 2);

    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(popup->open && semantic(f, stale));
    assert(cui_queue_accessibility_action(f.app->ui, stale, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && semantic(f, trigger)->disabled && !semantic(f, stale));
    assert(poll(f, calendar_notice_mask, &activation) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_date(f.app, picker, &value) == CUI_BRIDGE_OK && value.day == 2);
    cui_bridge_destroy(f.app);
}

static void live_cell_date_time_picker(void) {
    fixture f = create(16);
    f.app->height = 512;
    const cui_bridge_node picker = live_cell_calendar(f, keys[0], CUI_BRIDGE_DATE_TIME_PICKER);
    const cui_bridge_date_time_v1 initial = {.date = {2026, 12, 1}, .time = {9, 30, 0}};
    assert(cui_bridge_date_time_picker_set_value_v1(f.app, picker, &initial) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_node_record *record = bridge_node(f.app, picker);
    const cui_id trigger = record->id;
    cui_overlay *popup = &record->date_time->state.actions.picker.overlay;
    const cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(trigger), 0);
    cui_bridge_rect field, table;
    assert(cui_bridge_node_bounds(f.app, picker, &field) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, f.table, &table) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(popup->open && !popup->modal && cui_core_previous_pointer_region(f.app->ui, hour));
    assert(cui_queue_accessibility_action(f.app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == hour);
    assert(cui_bridge_queue_text(f.app, "1") == CUI_BRIDGE_OK);
    step(f);
    const cui_bridge_notification_v1 time =
        cell_calendar_notice(f, picker, CUI_BRIDGE_PAYLOAD_DATE_TIME);
    assert(time.kind == CUI_BRIDGE_NOTIFY_CHANGE && time.payload.date_time.time.hour == 1 &&
           time.payload.date_time.time.minute == 30 && time.payload.date_time.date.day == 1);
    assert(record->date_time->state.time_field.digit_count == 1);

    assert(cui_bridge_queue_text(f.app, "2") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_scroll(f.app, table.x + 8, field.y + 4, -5, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && !semantic(f, trigger) && !semantic(f, hour));
    assert(!record->date_time->state.time_field.digit_count &&
           !record->date_time->state.time_submitted_frame);
    cui_bridge_date_time_v1 value;
    assert(cui_bridge_date_time_picker_get_value_v1(f.app, picker, &value) == CUI_BRIDGE_OK &&
           value.time.hour == 1);
    cui_bridge_notification_v1 notice;
    assert(poll(f, calendar_notice_mask, &notice) == CUI_BRIDGE_EMPTY);
    assert(semantic(f, cui_table_cell_id(f.id, keys[0], 2)));
    step(f);
    step(f);
    assert(!cui_needs_redraw(f.app->ui));
    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && !semantic(f, hour));
    assert(poll(f, calendar_notice_mask, &notice) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_queue_scroll(f.app, table.x + 8, field.y + 4, 5, 0) == CUI_BRIDGE_OK);
    step(f);
    step(f);
    check_control_address(f, picker, keys[0], 1);
    assert(cui_core_previous_pointer_region(f.app->ui, trigger));
    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(popup->open && cui_core_previous_pointer_region(f.app->ui, hour));
    assert(cui_bridge_queue_text(f.app, "3") == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && !semantic(f, trigger) && !semantic(f, hour));
    assert(cui_bridge_date_time_picker_get_value_v1(f.app, picker, &value) == CUI_BRIDGE_OK &&
           value.time.hour == 1);
    assert(poll(f, calendar_notice_mask, &notice) == CUI_BRIDGE_EMPTY);
    selected(f, 0, 0);
    cui_bridge_destroy(f.app);
}

static cui_bridge_status claim_window(fixture f, cui_bridge_data_table_window_request_v1 *out) {
    return cui_bridge_data_table_claim_window_v1(f.app, f.table, sizeof *out, out);
}

static void missing_cell(fixture f, uint32_t row) {
    char text[8] = "before";
    uint32_t required = 99;
    cui_bridge_rect rect = {1, 2, 3, 4};
    assert(cui_bridge_data_table_get_cell(f.app, f.table, row, 0, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
    assert(required == 99 && strcmp(text, "before") == 0);
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, row, 0, &rect) == CUI_BRIDGE_EMPTY);
    assert(rect.x == 1 && rect.y == 2 && rect.width == 3 && rect.height == 4);
}

static void selected_window_key(fixture f, uint32_t key) {
    selected(f, key, 0);
    cui_bridge_data_table_selection_pair_v1 pair;
    uint32_t count;
    assert(cui_bridge_data_table_get_selection_set_v1(f.app, f.table, &pair, 1, &count) ==
           CUI_BRIDGE_OK);
    assert(count == (key ? 1u : 0u));
    if (count)
        assert(pair.row == key && !pair.column);
}

static void static_cell_calendar(cui_bridge_kind kind) {
    fixture f = create(16);
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    const cui_bridge_node root = {f.app->root, f.app->nodes[f.app->root].generation};
    cui_bridge_node pane, row, cell, content, picker;
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_SCROLLABLE, "Schedule", &pane) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, pane, 260, 60) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(f.app, pane, 260, 480) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, pane, CUI_BRIDGE_TABLE, "Upcoming", &f.table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 184, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, f.table, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.table, CUI_BRIDGE_ITEM, "Review", &row) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, row, CUI_BRIDGE_ITEM, "Appointment", &cell) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_live_content_create_v1(f.app, cell, "Schedule controls",
                                                        &content) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, content, kind, "Pick appointment", &picker) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, picker, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(f.app, picker, 1) == CUI_BRIDGE_OK);

    bool with_time = kind == CUI_BRIDGE_DATE_TIME_PICKER;
    const cui_bridge_date_time_v1 initial = {.date = {2026, 12, 1}, .time = {9, 30, 0}};
    if (with_time)
        assert(cui_bridge_date_time_picker_set_value_v1(f.app, picker, &initial) == CUI_BRIDGE_OK);
    else
        assert(cui_bridge_set_date(f.app, picker, initial.date) == CUI_BRIDGE_OK);

    cui_bridge_node_record *record = bridge_node(f.app, picker);
    const cui_id trigger = record->id;
    const cui_id next_day =
        cui_calendar_day_id(cui_date_picker_calendar_id(trigger), (cui_date){2026, 12, 2});
    cui_overlay *popup = bridge_popup_overlay(record);
    step(f);
    cui_bridge_rect field, viewport;
    assert(cui_bridge_node_bounds(f.app, picker, &field) == CUI_BRIDGE_OK);
    assert(field.width > 0 && field.width <= 184);
    assert(cui_semantic_parent(f.app->ui, trigger) == bridge_node(f.app, cell)->id);
    assert(cui_bridge_node_bounds(f.app, pane, &viewport) == CUI_BRIDGE_OK);
    cell_button_touch(f, CUI_EVENT_POINTER_DOWN, field.x + 12, field.y + field.height / 2);
    cell_button_touch(f, CUI_EVENT_POINTER_UP, field.x + 12, field.y + field.height / 2);
    step(f);
    cell_calendar_edge(f, picker, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                       CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    assert(popup->open && !popup->modal && semantic(f, next_day));
    assert(popup->bounds.y + popup->bounds.h > viewport.y + viewport.height);
    assert(cui_queue_accessibility_action(f.app->ui, next_day, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    const cui_bridge_notification_v1 change = cell_calendar_notice(
        f, picker, with_time ? CUI_BRIDGE_PAYLOAD_DATE_TIME : CUI_BRIDGE_PAYLOAD_DATE);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE);
    if (with_time) {
        assert(change.payload.date_time.date.day == 2 && change.payload.date_time.time.hour == 9);
        assert(popup->open);
        empty(f);
        assert(cui_queue_accessibility_action(f.app->ui, next_day, CUI_ACCESSIBILITY_ACTIVATE));
        step(f);
    } else {
        assert(change.payload.date.day == 2);
    }
    cell_calendar_edge(f, picker, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                       CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(!popup->open && cui_focused(f.app->ui) == trigger);
    empty(f);

    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(popup->open);
    const cui_id stale =
        cui_calendar_day_id(cui_date_picker_calendar_id(trigger), (cui_date){2026, 12, 3});
    if (with_time) {
        const cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(trigger), 0);
        assert(cui_queue_accessibility_action(f.app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
        step(f);
        assert(cui_bridge_queue_text(f.app, "1") == CUI_BRIDGE_OK);
        step(f);
        const cui_bridge_notification_v1 time =
            cell_calendar_notice(f, picker, CUI_BRIDGE_PAYLOAD_DATE_TIME);
        assert(time.payload.date_time.time.hour == 1 && time.payload.date_time.date.day == 2);
        assert(record->date_time->state.time_field.digit_count == 1);
        assert(cui_bridge_queue_text(f.app, "2") == CUI_BRIDGE_OK);
    }
    assert(cui_queue_accessibility_action(f.app->ui, stale, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_queue_scroll(f.app, viewport.x + 200, viewport.y + 15, 0, -5) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open && !semantic(f, trigger) && !semantic(f, stale));
    cui_bridge_notification_v1 scroll;
    assert(poll(f, calendar_notice_mask, &scroll) == CUI_BRIDGE_OK &&
           scroll.node.slot == pane.slot);
    empty(f);
    if (with_time) {
        cui_bridge_date_time_v1 value;
        assert(cui_bridge_date_time_picker_get_value_v1(f.app, picker, &value) == CUI_BRIDGE_OK);
        assert(value.date.day == 2 && value.time.hour == 1);
        assert(!record->date_time->state.time_field.digit_count &&
               !record->date_time->state.time_submitted_frame);
    } else {
        cui_bridge_date value;
        assert(cui_bridge_get_date(f.app, picker, &value) == CUI_BRIDGE_OK && value.day == 2);
    }
    assert(cui_bridge_set_open(f.app, picker, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(!popup->open);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void sparse_windows(void) {
    fixture f = create(16);
    enum { count = 100000, capacity = 8, far = 70000 };
    cui_bridge_data_table_window_request_v1 request = {.id = 77}, current;
    assert(claim_window(f, &request) == CUI_BRIDGE_INVALID_STATE && request.id == 77);
    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, count,
                                                      capacity) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(f.app, f.table, CUI_TABLE_SELECT_ROW) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_multi_selection_v1(f.app, f.table, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_load_more_v1(f.app, f.table, 1, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, far) == CUI_BRIDGE_OK);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY && request.id == 77);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK);
    assert(request.frame == f.app->last_paint_frame && request.logical_count == count &&
           request.visible_begin == far && request.visible_end > far && request.first < far &&
           request.count == capacity && request.first + capacity >= request.visible_end &&
           request.reserved == 0);
    const cui_semantic *grid = semantic(f, f.id);
    assert(grid && grid->role == CUI_ROLE_GRID && grid->details.row_count == count);
    missing_cell(f, far);
    assert(claim_window(f, &current) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, request.id, 1) == CUI_BRIDGE_OK);
    assert(claim_window(f, &current) == CUI_BRIDGE_OK && current.id != request.id);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);

    char subject[24] = "Server report";
    const char *response[capacity * 3];
    uint32_t row_keys[capacity];
    for (uint32_t i = 0; i < capacity; ++i) {
        response[3 * i] = subject;
        response[3 * i + 1] = "Ready";
        response[3 * i + 2] = "Sam";
        row_keys[i] = current.first + i + 10;
    }
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, response,
                                                    row_keys, capacity) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 3, response,
                                                    row_keys,
                                                    capacity - 1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 2, response,
                                                    row_keys,
                                                    capacity) == CUI_BRIDGE_INVALID_ARGUMENT);
    const uint32_t first_key = row_keys[0];
    row_keys[0] = 0;
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 3, response,
                                                    row_keys,
                                                    capacity) == CUI_BRIDGE_INVALID_ARGUMENT);
    row_keys[0] = row_keys[1];
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 3, response,
                                                    row_keys,
                                                    capacity) == CUI_BRIDGE_INVALID_ARGUMENT);
    row_keys[0] = first_key;
    missing_cell(f, far);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 3, response,
                                                    row_keys, capacity) == CUI_BRIDGE_OK);
    subject[0] = 'X';
    char copied[24];
    uint32_t required;
    assert(cui_bridge_data_table_get_cell(f.app, f.table, far, 0, copied, sizeof copied,
                                          &required) == CUI_BRIDGE_OK);
    assert(strcmp(copied, "Server report") == 0 && required == sizeof "Server report");
    const uint32_t selected_key = row_keys[far - current.first];
    cui_bridge_node button;
    assert(cui_bridge_data_table_cell_button_create_v1(f.app, f.table, selected_key, 1, "review",
                                                       &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, button, "Review") == CUI_BRIDGE_OK);
    const cui_id button_id = bridge_node(f.app, button)->id;
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    empty(f);
    const cui_semantic *item = semantic(f, button_id);
    assert(item && item->role == CUI_ROLE_BUTTON &&
           cui_semantic_parent(f.app->ui, button_id) == cui_table_cell_id(f.id, selected_key, 2));
    assert(cui_queue_accessibility_action(f.app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cui_bridge_notification_v1 notice;
    const uint32_t mask = full_mask | CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1;
    assert(poll(f, mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON &&
           notice.payload.data_table_cell_button.row == selected_key &&
           notice.payload.data_table_cell_button.column == 2 &&
           notice.payload.data_table_cell_button.source ==
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);
    cui_bridge_rect rect;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, far, 0, &rect) == CUI_BRIDGE_OK);
    click(f, rect, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected_window_key(f, selected_key);
    while (poll(f, mask, &notice) == CUI_BRIDGE_OK) {
    }

    assert(cui_bridge_queue_scroll(f.app, rect.x + 10, rect.y + 10, 0, -14) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK);
    assert(request.visible_begin > current.first + capacity && !semantic(f, button_id));
    check_control_address(f, button, selected_key, 1);
    assert(cui_bridge_queue_scroll(f.app, rect.x + 10, rect.y + 10, 0, -14) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, response,
                                                    row_keys, capacity) == CUI_BRIDGE_STALE_HANDLE);
    const cui_bridge_data_table_window_request_v1 loaded = current;
    assert(claim_window(f, &current) == CUI_BRIDGE_OK && current.id != request.id &&
           current.visible_begin > request.visible_end);
    for (uint32_t i = 0; i < capacity; ++i)
        row_keys[i] = current.first + i + 10;
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, current.id, 3, response,
                                                    row_keys, capacity) == CUI_BRIDGE_OK);
    missing_cell(f, far);
    selected_window_key(f, selected_key);

    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, far) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK && request.first == loaded.first);
    for (uint32_t i = 0; i < capacity; ++i)
        row_keys[i] = request.first + i + 10;
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, response,
                                                    row_keys, capacity) == CUI_BRIDGE_OK);
    step(f);
    assert(semantic(f, button_id));
    selected_window_key(f, selected_key);
    assert(poll(f, mask, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, count, 2) ==
           CUI_BRIDGE_OK);
    selected_window_key(f, 0);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK && request.first == 0 &&
           request.visible_begin == 0 && request.visible_end > request.count && request.count == 2);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, request.id, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_queue_scroll(f.app, rect.x + 10, rect.y + 10, 0, -14) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK && request.first > 0);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, request.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_set_loading_v1(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, f.table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, request.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_disabled(f.app, f.table, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, response,
                                                    row_keys, 2) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    missing_cell(f, request.first + 2);
    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, 0, capacity) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_reveal_index_v1(f.app, f.table, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_keyed(f.app, f.table, columns, 3, cells, keys, 12) ==
           CUI_BRIDGE_OK);
    assert(claim_window(f, &request) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_destroy(f.app);
}

static void sparse_window_keyboard_focus(void) {
    fixture f = create(16);
    enum { total = 100000, last = total - 1, first_key = 10, last_key = 9999 };
    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, total, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_selection_mode(f.app, f.table, CUI_TABLE_SELECT_ROW) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_interactions_v1(f.app, f.table, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_data_table_window_request_v1 request, old, middle;
    assert(claim_window(f, &request) == CUI_BRIDGE_OK && request.first == 0 && request.count == 1);
    const uint32_t first_keys[] = {first_key}, last_keys[] = {last_key};
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, cells,
                                                    first_keys, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect area;
    assert(cui_bridge_data_table_cell_bounds(f.app, f.table, 0, 0, &area) == CUI_BRIDGE_OK);
    click(f, area, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    selected(f, first_key, 0);
    cui_bridge_notification_v1 notice;
    while (poll(f, full_mask, &notice) == CUI_BRIDGE_OK) {
    }

    key(f, CUI_BRIDGE_KEY_END);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(cui_focused(f.app->ui) == f.id);
    assert(claim_window(f, &old) == CUI_BRIDGE_OK && old.first == last && old.count == 1 &&
           old.visible_begin < old.first && old.visible_end == total);
    selected(f, first_key, 0);
    empty(f);
    key(f, CUI_BRIDGE_KEY_UP_ARROW);
    step(f);
    assert(claim_window(f, &middle) == CUI_BRIDGE_OK && middle.first == last - 1 &&
           middle.id != old.id);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, old.id, 3, cells, last_keys,
                                                    1) == CUI_BRIDGE_STALE_HANDLE);
    key(f, CUI_BRIDGE_KEY_END);
    step(f);
    assert(claim_window(f, &request) == CUI_BRIDGE_OK && request.first == last &&
           request.id != old.id && request.id != middle.id);
    assert(cui_bridge_data_table_complete_window_v1(f.app, f.table, request.id, 3, cells, last_keys,
                                                    1) == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(cui_focused(f.app->ui) == cui_table_cell_id(f.id, last_key, 1));
    assert(claim_window(f, &request) == CUI_BRIDGE_EMPTY);
    selected(f, first_key, 0);
    empty(f);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    selected(f, last_key, 0);
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           notice.payload.data_table_interaction.value.selection.row == last_key);
    assert(
        poll(f, full_mask, &notice) == CUI_BRIDGE_OK && notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
        notice.payload.data_table_interaction.value.target.row == last_key &&
        notice.payload.data_table_interaction.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(poll(f, full_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void sparse_window_failed_or_omitted_step(void) {
    fixture f = create(1);
    const cui_bridge_node root = {f.app->root, f.app->nodes[f.app->root].generation};
    cui_bridge_node group, trigger, other;
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_BUTTON, "button", &trigger) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, trigger, "One") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_BUTTON, "other", &other) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, other, "Two") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_COLLAPSIBLE, "group", &group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, group, CUI_BRIDGE_DATA_TABLE, "inbox", &f.table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.table, 205, 96) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_window_source_v1(f.app, f.table, columns, 3, 1000, 8) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, group, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_data_table_window_request_v1 hidden, aborted, fresh;
    assert(claim_window(f, &hidden) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, group, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &fresh) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, hidden.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_open(f.app, group, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &aborted) == CUI_BRIDGE_OK && aborted.id != hidden.id);

    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(f.app, trigger, &bounds) == CUI_BRIDGE_OK);
    click(f, bounds, CUI_BRIDGE_POINTER_PRIMARY);
    assert(cui_bridge_node_bounds(f.app, other, &bounds) == CUI_BRIDGE_OK);
    click(f, bounds, CUI_BRIDGE_POINTER_PRIMARY);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(claim_window(f, &fresh) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, aborted.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(f.app, &event) == CUI_BRIDGE_OK);
    step(f);
    assert(claim_window(f, &fresh) == CUI_BRIDGE_OK && fresh.id != aborted.id &&
           fresh.first == aborted.first);
    assert(cui_bridge_node_remove(f.app, f.table) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cancel_window_v1(f.app, f.table, fresh.id, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(f.app);
}

int main(void) {
    geometry_and_input();
    compatibility_and_capacity();
    loading_pauses_input_and_paging();
    stable_passive_content();
    cell_button_actions();
    cell_button_clipping();
    cell_boolean_actions();
    cell_input_actions();
    cell_number_actions();
    cell_textarea_editing();
    cell_select_actions();
    column_padding();
    sparse_content_limit();
    grouped_and_status_regions();
    structured_grid_with_footer();
    scoped_data_table_type();
    shared_data_table_size();
    live_footer();
    live_cell_layout();
    live_cell_select();
    live_cell_combobox();
    live_cell_menus();
    live_cell_date_picker();
    live_cell_date_time_picker();
    static_cell_calendar(CUI_BRIDGE_DATE_PICKER);
    static_cell_calendar(CUI_BRIDGE_DATE_TIME_PICKER);
    sparse_windows();
    sparse_window_keyboard_focus();
    sparse_window_failed_or_omitted_step();
}
