/* SPDX-License-Identifier: MIT */
/* Synthetic requests for binding validation without ButtonGroup. */
#include "cui/cui_bridge.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

uint32_t cui_bridge_notification_value_payloads_v1(void) {
    const char *mode = getenv("CUI_DATA_TABLE_INTERACTION_FIXTURE");
    if (mode && !strcmp(mode, "no-category"))
        return 0;
    if (mode && !strncmp(mode, "geometry-", 9))
        return CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 | (1u << 31);
    if (mode && !strncmp(mode, "row-header-", 11))
        return CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 | (1u << 31);
    return CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 | (1u << 31);
}

uint32_t cui_bridge_button_group_versions(void) {
    return 0;
}

cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t size,
                                                        uint32_t enabled,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity, uint32_t *required) {
    (void)app;
    const char *mode = getenv("CUI_DATA_TABLE_INTERACTION_FIXTURE");
    bool geometry = mode && !strncmp(mode, "geometry-", 9);
    bool row_header = mode && !strncmp(mode, "row-header-", 11);
    uint32_t category = geometry     ? CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1
                        : row_header ? CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1
                                     : CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1;
    if (size != sizeof *out || enabled != category || !capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!mode)
        return CUI_BRIDGE_EMPTY;
    *required = 1;
    text[0] = 0;
    *out = (cui_bridge_notification_v1){
        .struct_size = sizeof *out,
        .schema_version = 1,
        .kind = CUI_BRIDGE_NOTIFY_REQUEST,
        .payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION,
        .flags = CUI_BRIDGE_NOTIFY_HAS_FRAME,
        .node_kind = CUI_BRIDGE_DATA_TABLE,
        .node = {UINT32_MAX, UINT32_MAX - 1},
        .frame_sequence = UINT64_MAX,
        .payload.data_table_interaction =
            {
                .reason = CUI_BRIDGE_DATA_TABLE_CONTEXT_V1,
                .value.target = {.row = UINT32_MAX,
                                 .column = 16,
                                 .area = CUI_BRIDGE_DATA_TABLE_CELL_V1},
            },
        .legacy = {.type = CUI_BRIDGE_EVENT_CHANGE,
                   .node = {UINT32_MAX, UINT32_MAX - 1},
                   .frame_sequence = UINT64_MAX},
    };
    if (geometry) {
        out->kind = CUI_BRIDGE_NOTIFY_CHANGE;
        out->payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY;
        cui_bridge_data_table_geometry_v1 *column = &out->payload.data_table_geometry;
        *column = (cui_bridge_data_table_geometry_v1){
            .reason = CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1,
            .flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1,
            .column = 16,
            .value.move = {.previous_index = 0, .index = 15},
        };
        if (!strcmp(mode, "geometry-nan")) {
            column->reason = CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1;
            column->value.resize.previous_width = 104;
            column->value.resize.width = NAN;
        }
        return CUI_BRIDGE_OK;
    }
    if (row_header) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER;
        out->payload.data_table_row_header = (cui_bridge_data_table_row_header_notice_v1){
            .row = UINT32_MAX,
            .reason = CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1,
            .source = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
            .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1,
        };
        cui_bridge_data_table_row_header_notice_v1 *notice = &out->payload.data_table_row_header;
        if (!strcmp(mode, "row-header-accessibility")) {
            out->kind = CUI_BRIDGE_NOTIFY_ACTIVATE;
            out->legacy.type = CUI_BRIDGE_EVENT_CLICK;
            notice->reason = CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1;
            notice->source = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
        } else if (!strcmp(mode, "row-header-invalid-source")) {
            notice->source = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
        } else if (!strcmp(mode, "row-header-reserved")) {
            notice->reserved = 1;
        } else if (!strcmp(mode, "row-header-zero-key")) {
            notice->row = 0;
        } else if (!strcmp(mode, "row-header-wrong-phase")) {
            out->kind = CUI_BRIDGE_NOTIFY_CHANGE;
        }
        return CUI_BRIDGE_OK;
    }
    cui_bridge_data_table_interaction_v1 *notice = &out->payload.data_table_interaction;
    if (!strcmp(mode, "index-only")) {
        notice->flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        notice->event_index = 0;
    } else if (!strcmp(mode, "wrong-phase")) {
        out->kind = CUI_BRIDGE_NOTIFY_CHANGE;
    } else if (!strcmp(mode, "wrong-target")) {
        notice->value.target.area = CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1;
    } else if (!strcmp(mode, "unknown-source")) {
        notice->source = UINT8_MAX;
        notice->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_poll_collection_notification_v1(
    cui_bridge_app *app, uint32_t size, uint32_t enabled,
    cui_bridge_collection_notification_v1 *out, char *text, uint32_t capacity, uint32_t *required,
    cui_bridge_node *selected, uint32_t selection_capacity, uint32_t *required_selection_count,
    cui_bridge_data_table_set_buffers_v1 *sets) {
    (void)selected;
    (void)selection_capacity;
    if (size != sizeof *out || !sets || !(enabled & CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *required_selection_count = 0;
    const char *mode = getenv("CUI_DATA_TABLE_INTERACTION_FIXTURE");
    *out = (cui_bridge_collection_notification_v1){.struct_size = sizeof *out, .schema_version = 1};
    if (!mode || strncmp(mode, "set-", 4)) {
        sets->required_previous_count = sets->required_value_count = 0;
        return cui_bridge_poll_value_notification_v1(
            app, sizeof out->notification, enabled & ~CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1,
            &out->notification, text, capacity, required);
    }
    const bool unchanged = !strcmp(mode, "set-no-op");
    *required = 1;
    sets->required_previous_count = 1;
    sets->required_value_count = !strcmp(mode, "set-overflow") ? 4097 : (unchanged ? 1 : 2);
    if (!capacity || sets->previous_capacity < sets->required_previous_count ||
        sets->value_capacity < sets->required_value_count)
        return CUI_BRIDGE_CAPACITY;

    text[0] = 0;
    out->notification = (cui_bridge_notification_v1){
        .struct_size = sizeof out->notification,
        .schema_version = 1,
        .flags = CUI_BRIDGE_NOTIFY_HAS_FRAME,
        .node_kind = CUI_BRIDGE_DATA_TABLE,
        .node = {UINT32_MAX, UINT32_MAX - 1},
        .frame_sequence = UINT64_MAX,
        .kind = CUI_BRIDGE_NOTIFY_CHANGE,
        .payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET,
        .payload.data_table_set =
            {
                .previous_row = UINT32_MAX,
                .previous_column = 16,
                .row = unchanged ? UINT32_MAX : 31,
                .column = unchanged ? 16 : 1,
                .mode = 2,
                .source = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                .flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1,
            },
        .legacy = {.type = CUI_BRIDGE_EVENT_CHANGE,
                   .node = {UINT32_MAX, UINT32_MAX - 1},
                   .frame_sequence = UINT64_MAX},
    };
    sets->previous[0] = (cui_bridge_data_table_selection_pair_v1){UINT32_MAX, 16};
    if (unchanged)
        sets->value[0] = sets->previous[0];
    else {
        sets->value[0] = (cui_bridge_data_table_selection_pair_v1){31, 1};
        sets->value[1] = !strcmp(mode, "set-duplicate") ? sets->value[0] : sets->previous[0];
    }
    if (!strcmp(mode, "set-size"))
        --out->struct_size;
    if (!strcmp(mode, "set-count"))
        ++sets->required_value_count;
    return CUI_BRIDGE_OK;
}
