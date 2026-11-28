/* SPDX-License-Identifier: MIT */
/* Included after the N-API helpers and DataTable column constants. */
#define TABLE_SELECTION_MAX 4096u
typedef cui_bridge_data_table_selection_pair_v1 js_table_pair;
typedef cui_bridge_status (*js_collection_poll)(cui_bridge_app *, uint32_t, uint32_t,
                                                cui_bridge_collection_notification_v1 *, char *,
                                                uint32_t, uint32_t *, cui_bridge_node *, uint32_t,
                                                uint32_t *, cui_bridge_data_table_set_buffers_v1 *);

typedef struct {
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node, uint32_t);
    cui_bridge_status (*get)(cui_bridge_app *, cui_bridge_node, js_table_pair *, uint32_t,
                             uint32_t *);
    cui_bridge_status (*replace)(cui_bridge_app *, cui_bridge_node, const js_table_pair *,
                                 uint32_t);
} js_table_selection_api;

static bool table_selection_symbols(js_table_selection_api *api) {
    return optional_bridge_symbol(&api->configure, sizeof api->configure,
                                  "cui_bridge_data_table_configure_multi_selection_v1") &&
           optional_bridge_symbol(&api->get, sizeof api->get,
                                  "cui_bridge_data_table_get_selection_set_v1") &&
           optional_bridge_symbol(&api->replace, sizeof api->replace,
                                  "cui_bridge_data_table_replace_selection_set_v1");
}

static data_table_interactions_fn table_set_capture_symbol(void) {
    data_table_interactions_fn capture = NULL;
    if (!optional_bridge_symbol(&capture, sizeof capture,
                                "cui_bridge_data_table_set_selection_set_events_v1"))
        return NULL;
    return capture;
}

static napi_value supports_table_multi_selection(napi_env env, napi_callback_info info) {
    (void)info;
    js_table_selection_api api;
    napi_value result;
    return napi_get_boolean(env, table_selection_symbols(&api), &result) == napi_ok ? result : NULL;
}

static napi_value configure_table_multi_selection(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *table;
    uint32_t capacity;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &table) ||
        !uint_arg(env, v[2], &capacity))
        return NULL;
    js_table_selection_api api;
    if (!table_selection_symbols(&api))
        return fail(env, "DataTable multi-selection unavailable");
    cui_bridge_status code = api.configure(app->bridge, table->node, capacity);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value table_pair_object(napi_env env, js_table_pair pair) {
    napi_value result, row, column;
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, pair.row, &row) != napi_ok ||
        napi_create_uint32(env, pair.column, &column) != napi_ok ||
        napi_set_named_property(env, result, "rowKey", row) != napi_ok ||
        napi_set_named_property(env, result, "column", column) != napi_ok)
        return NULL;
    return result;
}

static napi_value table_set_array(napi_env env, const js_table_pair *items, uint32_t count) {
    napi_value list;
    if (napi_create_array_with_length(env, count, &list) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < count; ++i) {
        napi_value item = table_pair_object(env, items[i]);
        if (!item || napi_set_element(env, list, i, item) != napi_ok)
            return NULL;
    }
    return list;
}

static napi_value get_table_selection_set(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *table;
    uint32_t capacity;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &table) ||
        !uint_arg(env, v[2], &capacity))
        return NULL;
    if (!capacity || capacity > TABLE_SELECTION_MAX)
        return fail(env, "invalid DataTable selection capacity");
    js_table_selection_api api;
    if (!table_selection_symbols(&api))
        return fail(env, "DataTable multi-selection unavailable");
    js_table_pair *items = calloc(capacity, sizeof *items);
    if (!items)
        return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
    uint32_t count = 0;
    cui_bridge_status code = api.get(app->bridge, table->node, items, capacity, &count);
    napi_value result = code != CUI_BRIDGE_OK ? status(env, code)
                        : count > capacity    ? fail(env, "invalid DataTable selection count")
                                              : table_set_array(env, items, count);
    free(items);
    return result;
}

static napi_value replace_table_selection_set(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *table;
    uint32_t count;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &table) ||
        !array_count(env, v[2], TABLE_SELECTION_MAX, &count))
        return NULL;
    js_table_selection_api api;
    if (!table_selection_symbols(&api))
        return fail(env, "DataTable multi-selection unavailable");
    js_table_pair *items = count ? malloc(count * sizeof *items) : NULL;
    if (count && !items)
        return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
    for (uint32_t i = 0; i < count; ++i) {
        napi_value item, row, column;
        if (napi_get_element(env, v[2], i, &item) != napi_ok ||
            napi_get_named_property(env, item, "rowKey", &row) != napi_ok ||
            napi_get_named_property(env, item, "column", &column) != napi_ok) {
            free(items);
            return fail(env, "expected a DataTable selection pair");
        }
        if (!uint_arg(env, row, &items[i].row) || !uint_arg(env, column, &items[i].column)) {
            free(items);
            return NULL;
        }
    }
    cui_bridge_status code = api.replace(app->bridge, table->node, items, count);
    free(items);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value set_table_selection_set_events(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *table;
    bool enabled;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &table))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, "expected a DataTable capture flag");
    data_table_interactions_fn capture = table_set_capture_symbol();
    if (!capture)
        return fail(env, "DataTable selection-set notifications unavailable");
    cui_bridge_status code = capture(app->bridge, table->node, enabled);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static bool valid_table_pair(js_table_pair pair, uint32_t mode) {
    return pair.column <= MATRIX_MAX_COLUMNS && (pair.row != 0) == (mode != 1) &&
           (pair.column != 0) == (mode != 0);
}

static bool ordered_table_set(const js_table_pair *items, uint32_t count, uint32_t mode) {
    for (uint32_t i = 0; i < count; ++i) {
        const js_table_pair item = items[i];
        if (!valid_table_pair(item, mode) ||
            (i && (items[i - 1].row > item.row ||
                   (items[i - 1].row == item.row && items[i - 1].column >= item.column))))
            return false;
    }
    return true;
}

static napi_value attach_table_selection_set(napi_env env, napi_value object,
                                             const cui_bridge_notification_v1 *event,
                                             const cui_bridge_data_table_set_buffers_v1 *sets) {
    const cui_bridge_data_table_set_notice_v1 notice = event->payload.data_table_set;
    const js_table_pair previous = {notice.previous_row, notice.previous_column};
    const js_table_pair primary = {notice.row, notice.column};
    if (event->kind != CUI_BRIDGE_NOTIFY_CHANGE || event->node_kind != CUI_BRIDGE_DATA_TABLE ||
        !event->node.slot || !event->node.generation || !event->frame_sequence ||
        event->text_length || event->legacy.value != 0 || event->legacy.checked ||
        event->legacy.selected.slot || event->legacy.selected.generation || notice.mode > 2 ||
        notice.reserved[0] || notice.reserved[1] || notice.reserved[2] ||
        !valid_action_evidence(notice.source, notice.flags, notice.event_index) ||
        ((previous.row || previous.column) && !valid_table_pair(previous, notice.mode)) ||
        ((primary.row || primary.column) && !valid_table_pair(primary, notice.mode)) ||
        !ordered_table_set(sets->previous, sets->required_previous_count, notice.mode) ||
        !ordered_table_set(sets->value, sets->required_value_count, notice.mode))
        return fail(env, "invalid DataTable selection-set notification");
    if (previous.row == primary.row && previous.column == primary.column &&
        sets->required_previous_count == sets->required_value_count) {
        uint32_t equal = 0;
        while (equal < sets->required_previous_count &&
               sets->previous[equal].row == sets->value[equal].row &&
               sets->previous[equal].column == sets->value[equal].column)
            ++equal;
        if (equal == sets->required_previous_count)
            return fail(env, "unchanged DataTable selection snapshot");
    }
    napi_value before = table_set_array(env, sets->previous, sets->required_previous_count);
    napi_value value = table_set_array(env, sets->value, sets->required_value_count);
    return before && value &&
                   napi_set_named_property(env, object, "previousSet", before) == napi_ok &&
                   napi_set_named_property(env, object, "valueSet", value) == napi_ok
               ? object
               : NULL;
}
