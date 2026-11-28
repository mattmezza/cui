/* SPDX-License-Identifier: MIT */
/* Included by native.go after the optional bridge loader. */
static cui_bridge_status (*table_selection_configure)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*table_selection_get)(cui_bridge_app *, cui_bridge_node,
                                                cui_bridge_data_table_selection_pair_v1 *, uint32_t,
                                                uint32_t *);
static cui_bridge_status (*table_selection_replace)(cui_bridge_app *, cui_bridge_node,
                                                    const cui_bridge_data_table_selection_pair_v1 *,
                                                    uint32_t);
static cui_bridge_status (*table_selection_capture)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*collection_poll)(cui_bridge_app *, uint32_t, uint32_t,
                                            cui_bridge_collection_notification_v1 *, char *,
                                            uint32_t, uint32_t *, cui_bridge_node *, uint32_t,
                                            uint32_t *, cui_bridge_data_table_set_buffers_v1 *);

static void go_table_selection_initialize(void) {
    if (bridge_lib) {
#define TABLE_SET_LOAD(dst, name) go_load_optional_symbol(&dst, sizeof dst, "cui_bridge_" #name)
        TABLE_SET_LOAD(table_selection_configure, data_table_configure_multi_selection_v1);
        TABLE_SET_LOAD(table_selection_get, data_table_get_selection_set_v1);
        TABLE_SET_LOAD(table_selection_replace, data_table_replace_selection_set_v1);
        TABLE_SET_LOAD(table_selection_capture, data_table_set_selection_set_events_v1);
        TABLE_SET_LOAD(collection_poll, poll_collection_notification_v1);
#undef TABLE_SET_LOAD
    }
#if defined(CUI_GO_STATIC)
    else {
        table_selection_configure = cui_bridge_data_table_configure_multi_selection_v1;
        table_selection_get = cui_bridge_data_table_get_selection_set_v1;
        table_selection_replace = cui_bridge_data_table_replace_selection_set_v1;
        table_selection_capture = cui_bridge_data_table_set_selection_set_events_v1;
        collection_poll = cui_bridge_poll_collection_notification_v1;
    }
#endif
}

static int go_table_selection_supported(void) {
    return table_selection_configure && table_selection_get && table_selection_replace;
}

static int go_table_selection_capture_supported(uint32_t mask) {
    /* Selection sets extend the provider's typed DataTable interaction family. */
    return table_selection_capture && collection_poll &&
           (mask & CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1);
}

static cui_bridge_status go_table_selection_configure(cui_bridge_app *app, cui_bridge_node node,
                                                      uint32_t capacity) {
    return table_selection_configure(app, node, capacity);
}

static cui_bridge_status go_table_selection_get(cui_bridge_app *app, cui_bridge_node node,
                                                cui_bridge_data_table_selection_pair_v1 *items,
                                                uint32_t capacity, uint32_t *count) {
    return table_selection_get(app, node, items, capacity, count);
}

static cui_bridge_status
go_table_selection_replace(cui_bridge_app *app, cui_bridge_node node,
                           const cui_bridge_data_table_selection_pair_v1 *items, uint32_t count) {
    return table_selection_replace(app, node, items, count);
}

static cui_bridge_status go_table_selection_capture(cui_bridge_app *app, cui_bridge_node node,
                                                    uint32_t enabled) {
    return table_selection_capture(app, node, enabled);
}

/* The descriptor stays on the C stack so it can point at flat pointer-free
 * Go arrays for the duration of the call. Reuse the old ButtonGroup envelope
 * after checking the returned collection header and capacities. */
static cui_bridge_status
go_collection_poll(cui_bridge_app *app, uint32_t enabled,
                   cui_bridge_button_group_notification_v1 *out, char *text, uint32_t text_capacity,
                   uint32_t *required_text, cui_bridge_node *selected, uint32_t selection_capacity,
                   uint32_t *required_selection, cui_bridge_data_table_selection_pair_v1 *previous,
                   uint32_t previous_capacity, cui_bridge_data_table_selection_pair_v1 *value,
                   uint32_t value_capacity, uint32_t *required_previous, uint32_t *required_value) {
    cui_bridge_collection_notification_v1 notice = {0};
    cui_bridge_data_table_set_buffers_v1 buffers = {
        .previous = previous,
        .value = value,
        .previous_capacity = previous_capacity,
        .value_capacity = value_capacity,
    };
    cui_bridge_status status =
        collection_poll(app, sizeof notice, enabled, &notice, text, text_capacity, required_text,
                        selected, selection_capacity, required_selection, &buffers);
    if (status == CUI_BRIDGE_OK || status == CUI_BRIDGE_CAPACITY) {
        *required_previous = buffers.required_previous_count;
        *required_value = buffers.required_value_count;
    }
    if (status == CUI_BRIDGE_OK) {
        if (notice.struct_size != sizeof notice || notice.schema_version != 1 ||
            buffers.previous != previous || buffers.value != value ||
            buffers.previous_capacity != previous_capacity ||
            buffers.value_capacity != value_capacity || *required_previous > previous_capacity ||
            *required_value > value_capacity ||
            (notice.notification.payload_kind != CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET &&
             (*required_previous || *required_value)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        *out = (cui_bridge_button_group_notification_v1){
            sizeof *out,
            notice.schema_version,
            notice.notification,
            notice.button_group,
        };
    }
    return status;
}

static cui_bridge_data_table_set_notice_v1
go_selection_set_notice(const cui_bridge_notification_v1 *notice) {
    return notice->payload.data_table_set;
}
