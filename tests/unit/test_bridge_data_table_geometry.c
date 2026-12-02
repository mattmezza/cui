/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <assert.h>
#include <math.h>
#include <string.h>

static const uint32_t geometry_mask = CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1;
static const uint32_t both_masks =
    CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
static const uint32_t movable = CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1;
static const uint32_t resizable = CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1;
static const cui_bridge_data_table_column_layout_v1 layouts[] = {
    {104, 80, 150,
     CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 | CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    {112, 0, 0, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1},
    {128, 0, 0, 0},
};
static const char *const headers[] = {"Name", "Status", "Owner"};
static const char *const cells[] = {"Report", "Ready", "Alex", "Notes", "Draft", "Sam"};

static cui_bridge_app *create(cui_bridge_node *table, uint32_t event_limit,
                               cui_bridge_node *adjacent) {
    cui_bridge_status status;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 580,
                                  .height = 320,
                                  .max_events = event_limit};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "files", &root) ==
           CUI_BRIDGE_OK);
    cui_bridge_node parent = root;
    if (adjacent) {
        assert(cui_bridge_node_create(app, root, CUI_BRIDGE_ROW, "report-row", &parent) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, parent, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, 14) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_node_create(app, parent, CUI_BRIDGE_DATA_TABLE, "table", table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_column_events_v1(app, *table, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_visual_size(app, *table, 450, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(app, *table, headers, 3, cells, (uint32_t[]){11, 31},
                                           2) == CUI_BRIDGE_OK);
    if (adjacent)
        assert(cui_bridge_node_create(app, parent, CUI_BRIDGE_COLUMN, "summary", adjacent) ==
               CUI_BRIDGE_OK);
    return app;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static cui_bridge_rect header(cui_bridge_app *app, cui_bridge_node table, uint32_t source) {
    cui_bridge_rect bounds;
    assert(cui_bridge_data_table_header_bounds(app, table, source, &bounds) == CUI_BRIDGE_OK);
    return bounds;
}

static void layout(cui_bridge_app *app, cui_bridge_node table, uint32_t source, uint32_t display,
                   cui_bridge_data_table_column_layout_v1 expected) {
    cui_bridge_data_table_column_layout_v1 out;
    uint32_t index;
    assert(cui_bridge_data_table_get_column_layout_v1(app, table, source, sizeof out, &out,
                                                      &index) == CUI_BRIDGE_OK);
    assert(index == display && out.width == expected.width && out.minimum == expected.minimum &&
           out.maximum == expected.maximum && out.flags == expected.flags);
}

static void pointer(cui_bridge_app *app, cui_bridge_pointer_phase kind, float x, float y) {
    assert(cui_bridge_queue_pointer(app, kind, x, y) == CUI_BRIDGE_OK);
}

static void resize(cui_bridge_app *app, cui_bridge_rect bounds, float first, float second) {
    float x = bounds.x + bounds.width - 6, y = bounds.y + bounds.height * .5f;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + first, y);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + second, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, x + second, y);
}

static void click(cui_bridge_app *app, cui_bridge_rect bounds) {
    float x = bounds.x + bounds.width * .5f, y = bounds.y + bounds.height * .5f;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, x, y);
}

static void move_key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, CUI_BRIDGE_MOD_CTRL, 0) ==
           CUI_BRIDGE_OK);
}

static cui_bridge_status poll(cui_bridge_app *app, uint32_t mask,
                              cui_bridge_notification_v1 *notice) {
    uint32_t required;
    char text[128] = {'!'};
    cui_bridge_status status = cui_bridge_poll_value_notification_v1(
        app, sizeof *notice, mask, notice, text, sizeof text, &required);
    if (status == CUI_BRIDGE_OK && notice->payload_kind != CUI_BRIDGE_PAYLOAD_TABLE)
        assert(!notice->text_length && !text[0] && required == 1);
    return status;
}

static cui_bridge_data_table_geometry_v1 geometry(cui_bridge_app *app, cui_bridge_node table,
                                                  uint32_t reason, uint32_t source, uint32_t index,
                                                  uint64_t *frame) {
    cui_bridge_notification_v1 notice;
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_OK);
    assert(notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY &&
           notice.node_kind == CUI_BRIDGE_DATA_TABLE && notice.node.slot == table.slot &&
           notice.node.generation == table.generation);
    assert(notice.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && notice.frame_sequence &&
           notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           notice.legacy.frame_sequence == notice.frame_sequence && !notice.legacy.checked &&
           notice.legacy.value == 0 && !notice.legacy.selected.slot);
    if (*frame)
        assert(*frame == notice.frame_sequence);
    *frame = notice.frame_sequence;
    cui_bridge_data_table_geometry_v1 value = notice.payload.data_table_geometry;
    assert(value.reason == reason && value.column == 1 && value.source == source &&
           value.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1) &&
           value.event_index == index);
    return value;
}

static void configure(cui_bridge_app *app, cui_bridge_node table) {
    assert(cui_bridge_data_table_configure_columns_v1(app, table, layouts, 3, sizeof *layouts) ==
           CUI_BRIDGE_OK);
}

static void editing_and_compatibility(void) {
    cui_bridge_node table;
    cui_bridge_app *app = create(&table, 32, NULL);
    assert(cui_bridge_notification_value_payloads_v1() & geometry_mask);
    layout(app, table, 0, 0, (cui_bridge_data_table_column_layout_v1){100, 20, 0, 0});
    configure(app, table);
    step(app);
    resize(app, header(app, table, 0), 10, 100);
    step(app);
    layout(app, table, 0, 0,
           (cui_bridge_data_table_column_layout_v1){150, 80, 150, resizable | movable});
    cui_bridge_notification_v1 notice;
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    configure(app, table);
    assert(cui_bridge_data_table_set_column_events_v1(app, table, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_set_column_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    step(app);
    resize(app, header(app, table, 0), 10, 100);
    step(app);
    uint64_t frame = 0;
    uint32_t mouse = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    cui_bridge_data_table_geometry_v1 value =
        geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1, mouse, 1, &frame);
    assert(value.value.resize.previous_width == 104 && value.value.resize.width == 114);
    value = geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1, mouse, 2, &frame);
    assert(value.value.resize.previous_width == 114 && value.value.resize.width == 150);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);
    assert(header(app, table, 0).width == 150);

    assert(cui_bridge_data_table_set_interactions_v1(app, table, 1) == CUI_BRIDGE_OK);
    click(app, header(app, table, 0));
    move_key(app, CUI_BRIDGE_KEY_RIGHT);
    move_key(app, CUI_BRIDGE_KEY_RIGHT); /* The third column is a barrier. */
    step(app);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           notice.payload.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_SORT_V1 &&
           notice.payload.data_table_interaction.value.sort.column == 1);
    frame = notice.frame_sequence;
    value = geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1,
                     CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2, &frame);
    assert(value.value.move.previous_index == 0 && value.value.move.index == 1);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           notice.payload.table.reason == CUI_BRIDGE_TABLE_SORT &&
           notice.payload.table.sort_column == 1);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);
    assert(header(app, table, 0).x > header(app, table, 1).x);
    cui_bridge_rect first, second;
    assert(cui_bridge_data_table_cell_bounds(app, table, 0, 0, &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_bounds(app, table, 0, 1, &second) == CUI_BRIDGE_OK);
    assert(first.x > second.x);
    layout(app, table, 0, 1,
           (cui_bridge_data_table_column_layout_v1){150, 80, 150, resizable | movable});

    /* A row refresh preserves visual descriptors and source-ordered values. */
    assert(cui_bridge_data_table_set_keyed_capacity_v1(
               app, table, (const char *[]){"File", "State", "Assignee"}, 3,
               (const char *[]){"Notes", "Draft", "Sam", "Report", "Ready", "Alex"},
               (uint32_t[]){31, 11}, 2, 100) == CUI_BRIDGE_OK);
    step(app);
    char cell[16];
    uint32_t required;
    assert(cui_bridge_data_table_get_cell(app, table, 1, 0, cell, sizeof cell, &required) ==
               CUI_BRIDGE_OK &&
           !strcmp(cell, "Report"));
    assert(header(app, table, 0).x > header(app, table, 1).x && header(app, table, 0).width == 150);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    /* Negotiate the previous mask. Resize events ahead of later sort and
     * summary records are skipped without affecting applied geometry. */
    resize(app, header(app, table, 0), -12, -100);
    click(app, header(app, table, 1));
    step(app);
    uint32_t old_mask = CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
    assert(poll(app, old_mask, &notice) == CUI_BRIDGE_OK);
    assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
           notice.payload.data_table_interaction.value.sort.column == 2);
    assert(poll(app, old_mask, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, old_mask, &notice) == CUI_BRIDGE_EMPTY);
    layout(app, table, 0, 1,
           (cui_bridge_data_table_column_layout_v1){80, 80, 150, resizable | movable});

    /* Pointer reorder is captured independently of selection/sort. */
    assert(cui_bridge_data_table_set_interactions_v1(app, table, 0) == CUI_BRIDGE_OK);
    cui_bridge_rect from = header(app, table, 0), to = header(app, table, 1);
    float y = from.y + from.height * .5f;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, from.x + from.width * .5f, y);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, to.x + 5, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, to.x + 5, y);
    step(app);
    frame = 0;
    value = geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1, mouse, 2, &frame);
    assert(value.value.move.previous_index == 1 && value.value.move.index == 0);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    /* A same-schema row refresh during a gesture preserves the drag origin. */
    from = header(app, table, 0);
    float x = from.x + from.width - 6;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    step(app);
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 3, cells, (uint32_t[]){11, 31},
                                           2) == CUI_BRIDGE_OK);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 20, y);
    step(app);
    frame = 0;
    value = geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1, mouse, 0, &frame);
    assert(value.value.resize.previous_width == 80 && value.value.resize.width == 100);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    /* Explicit configuration ends that gesture. */
    configure(app, table);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 63, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, x + 63, y);
    step(app);
    layout(app, table, 0, 0, layouts[0]);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void configuration_and_capacity(void) {
    cui_bridge_node table;
    cui_bridge_app *app = create(&table, 1, NULL);
    configure(app, table);
    cui_bridge_data_table_column_layout_v1 invalid[] = {
        {120, 0, 0, 0}, {112, 0, 0, 0}, {NAN, 0, 0, 0}};
    assert(cui_bridge_data_table_configure_columns_v1(app, table, invalid, 3, sizeof *invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_data_table_configure_columns_v1(app, table, layouts, 2, sizeof *layouts) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    layout(app, table, 0, 0, layouts[0]);
    assert(cui_bridge_data_table_set_column_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    step(app);
    resize(app, header(app, table, 0), 20, 100);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    /* Getter observes applied state without draining or replaying. */
    layout(app, table, 0, 0,
           (cui_bridge_data_table_column_layout_v1){150, 80, 150, resizable | movable});
    uint64_t frame = 0;
    cui_bridge_data_table_geometry_v1 value =
        geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, &frame);
    assert(value.value.resize.previous_width == 104 && value.value.resize.width == 124);
    cui_bridge_notification_v1 notice;
    assert(poll(app, geometry_mask, &notice) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(poll(app, geometry_mask, &notice) == CUI_BRIDGE_EMPTY);

    /* Disable a table, then leave it configured while disabled. */
    assert(cui_bridge_set_disabled(app, table, 1) == CUI_BRIDGE_OK);
    step(app);
    resize(app, header(app, table, 0), -20, -60);
    step(app);
    layout(app, table, 0, 0,
           (cui_bridge_data_table_column_layout_v1){150, 80, 150, resizable | movable});
    assert(poll(app, geometry_mask, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_data_table_configure_columns_v1(app, table, NULL, 0, sizeof *layouts) ==
           CUI_BRIDGE_OK);
    layout(app, table, 0, 0, (cui_bridge_data_table_column_layout_v1){100, 20, 0, 0});
    configure(app, table);
    assert(cui_bridge_data_table_set(app, table, headers, 3, cells, 2) == CUI_BRIDGE_OK);
    layout(app, table, 0, 0, (cui_bridge_data_table_column_layout_v1){100, 20, 0, 0});
    configure(app, table);
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, (uint32_t[]){11, 31},
                                           2) == CUI_BRIDGE_OK);
    layout(app, table, 0, 0, (cui_bridge_data_table_column_layout_v1){100, 20, 0, 0});
    cui_bridge_destroy(app);
}

static uint32_t pinned_columns(cui_bridge_app *app, cui_bridge_node table) {
    uint32_t count;
    assert(cui_bridge_data_table_get_pinned_column_count_v1(app, table, &count) == CUI_BRIDGE_OK);
    return count;
}

static cui_bridge_rect cell(cui_bridge_app *app, cui_bridge_node table, uint32_t source) {
    cui_bridge_rect bounds;
    assert(cui_bridge_data_table_cell_bounds(app, table, 0, source, &bounds) == CUI_BRIDGE_OK);
    return bounds;
}

static void freeze_the_displayed_prefix(void) {
    cui_bridge_node table;
    cui_bridge_app *app = create(&table, 32, NULL);
    assert(pinned_columns(app, table) == 0);
    configure(app, table);
    assert(cui_bridge_data_table_set_column_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_row_headers_v1(app, table, 1, 0) == CUI_BRIDGE_OK);
    step(app);

    /* Establish a reordered display and a sort before pinning it. */
    click(app, header(app, table, 0));
    move_key(app, CUI_BRIDGE_KEY_RIGHT);
    step(app);
    uint64_t frame = 0;
    cui_bridge_data_table_geometry_v1 move =
        geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2, &frame);
    assert(move.value.move.previous_index == 0 && move.value.move.index == 1);
    cui_bridge_notification_v1 notice;
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
           CUI_BRIDGE_OK);
    assert(sort == 1 && direction != 0);

    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 4) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(pinned_columns(app, table) == 1);
    assert(cui_bridge_set_visual_size(app, table, 272, 160) == CUI_BRIDGE_OK);
    step(app);
    uint32_t after_row, after_column, after_sort, after_direction;
    assert(cui_bridge_data_table_get_state(app, table, &after_row, &after_column, &after_sort,
                                           &after_direction) == CUI_BRIDGE_OK);
    assert(row == after_row && column == after_column && sort == after_sort &&
           direction == after_direction);
    layout(app, table, 1, 0, layouts[1]);
    layout(app, table, 0, 1, layouts[0]);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    cui_bridge_rect first = header(app, table, 1);
    cui_bridge_rect frozen_cell = cell(app, table, 1), scrolling_cell = cell(app, table, 0);
    cui_bridge_rect band;
    assert(cui_bridge_data_table_row_header_bounds_v1(app, table, 11, &band) == CUI_BRIDGE_OK);
    assert(band.x + band.width == first.x && first.x == frozen_cell.x);
    assert(first.x + first.width == scrolling_cell.x);
    assert(cui_bridge_queue_scroll(app, scrolling_cell.x + 8, scrolling_cell.y + 8, -1, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    const float shifted = cell(app, table, 0).x;
    assert(shifted < scrolling_cell.x);
    assert(first.x == header(app, table, 1).x && frozen_cell.x == cell(app, table, 1).x);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(cell(app, table, 0).x == shifted);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    /* The focused source column cannot move left across the pinned boundary. */
    move_key(app, CUI_BRIDGE_KEY_LEFT);
    step(app);
    layout(app, table, 0, 1, layouts[0]);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    /* Keyed data replacement and in-place width policies keep the pin. */
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 3, cells, (uint32_t[]){31, 11},
                                           2) == CUI_BRIDGE_OK);
    configure(app, table);
    assert(pinned_columns(app, table) == 1);
    step(app);
    assert(header(app, table, 1).x == first.x);
    assert(cui_bridge_data_table_configure_columns_v1(app, table, NULL, 0, sizeof *layouts) ==
           CUI_BRIDGE_OK);
    assert(pinned_columns(app, table) == 1);
    step(app);
    assert(header(app, table, 0).x == first.x);

    /* Changing the pinned boundary does not interrupt a captured resize. */
    configure(app, table);
    step(app);
    cui_bridge_rect grip = header(app, table, 0);
    float x = grip.x + grip.width - 6, y = grip.y + grip.height * .5f;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    step(app);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 2) == CUI_BRIDGE_OK);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 12, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, x + 12, y);
    step(app);
    frame = 0;
    cui_bridge_data_table_geometry_v1 grown =
        geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 0, &frame);
    assert(grown.value.resize.previous_width == 104 && grown.value.resize.width == 116);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cell(app, table, 0).x == first.x);

    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 3) == CUI_BRIDGE_OK);
    assert(pinned_columns(app, table) == 3);
    assert(cui_bridge_data_table_set_keyed(app, table, headers, 2, cells, (uint32_t[]){31, 11},
                                           2) == CUI_BRIDGE_OK);
    assert(pinned_columns(app, table) == 0);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set(app, table, headers, 2, cells, 2) == CUI_BRIDGE_OK);
    assert(pinned_columns(app, table) == 0);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
    uint32_t untouched = 73;
    assert(cui_bridge_data_table_get_pinned_column_count_v1(app, table, &untouched) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(untouched == 73);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static cui_bridge_rect node_bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect out;
    assert(cui_bridge_node_bounds(app, node, &out) == CUI_BRIDGE_OK);
    return out;
}

static void fit_beside_a_resizing_summary(void) {
    cui_bridge_node table, summary;
    cui_bridge_app *app = create(&table, 32, &summary);
    assert(cui_bridge_set_visual_size(app, table, -1, 160) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, summary, 100, 36) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_column_events_v1(app, table, 1) == CUI_BRIDGE_OK);
    configure(app, table);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(app, table, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect grid = node_bounds(app, table);
    assert(grid.width == 434 && node_bounds(app, summary).x == grid.x + grid.width + 14);
    cui_bridge_rect selected;
    assert(cui_bridge_data_table_cell_bounds(app, table, 1, 0, &selected) == CUI_BRIDGE_OK);
    click(app, selected);
    step(app);
    cui_bridge_notification_v1 notice;
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_OK &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_TABLE &&
           notice.payload.table.reason == CUI_BRIDGE_TABLE_SELECTION &&
           notice.payload.table.row == 31);
    assert(poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_visual_size(app, summary, 320, 36) == CUI_BRIDGE_OK);
    step(app);
    grid = node_bounds(app, table);
    assert(grid.width == 214 && node_bounds(app, summary).x == grid.x + grid.width + 14);
    const cui_bridge_rect pinned = cell(app, table, 0), unscrolled = cell(app, table, 1);
    assert(cui_bridge_queue_scroll(app, unscrolled.x + 8, unscrolled.y + 8, -1, 0) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(cell(app, table, 0).x == pinned.x);
    const float scrolled = cell(app, table, 1).x;
    assert(scrolled < unscrolled.x);
    assert(cui_bridge_set_visual_size(app, summary, 350, 36) == CUI_BRIDGE_OK);
    step(app);
    assert(node_bounds(app, table).width == 184);
    assert(cell(app, table, 0).x == pinned.x && cell(app, table, 1).x == scrolled);

    /* A captured column resize cannot survive a frame with no viewport. */
    const cui_bridge_rect first = header(app, table, 0);
    const float x = first.x + first.width - 6, y = first.y + first.height * .5f;
    pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 6, y);
    step(app);
    uint64_t frame = 0;
    const cui_bridge_data_table_geometry_v1 active =
        geometry(app, table, CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1, &frame);
    assert(active.value.resize.previous_width == 104 && active.value.resize.width == 110);
    const float before_collapse = cell(app, table, 1).x;
    assert(cui_bridge_set_visual_size(app, summary, 534, 36) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_node_bounds(app, table, &grid) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_visual_size(app, summary, 350, 36) == CUI_BRIDGE_OK);
    pointer(app, CUI_BRIDGE_POINTER_MOVE, x + 24, y);
    pointer(app, CUI_BRIDGE_POINTER_UP, x + 24, y);
    step(app);
    assert(node_bounds(app, table).width == 184);
    cui_bridge_data_table_column_layout_v1 kept = layouts[0];
    kept.width = 110;
    layout(app, table, 0, 0, kept);
    assert(cell(app, table, 0).x == pinned.x && cell(app, table, 1).x == before_collapse);
    uint32_t row, column, sort, direction;
    assert(cui_bridge_data_table_get_state(app, table, &row, &column, &sort, &direction) ==
           CUI_BRIDGE_OK);
    assert(row == 31 && poll(app, both_masks, &notice) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

int main(void) {
    editing_and_compatibility();
    configuration_and_capacity();
    freeze_the_displayed_prefix();
    fit_beside_a_resizing_summary();
    return 0;
}
