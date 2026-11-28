/* SPDX-License-Identifier: MIT */
/* Included after the N-API and optional bridge helpers. */
typedef struct {
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t);
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_node *,
                             uint32_t);
    cui_bridge_status (*get)(cui_bridge_app *, cui_bridge_node, uint32_t *, cui_bridge_node *,
                             uint32_t, uint32_t *);
    cui_bridge_status (*poll)(cui_bridge_app *, uint32_t, uint32_t,
                              cui_bridge_button_group_notification_v1 *, char *, uint32_t,
                              uint32_t *, cui_bridge_node *, uint32_t, uint32_t *);
} js_button_group_api;

static uint32_t resolve_button_group(js_button_group_api *api) {
    uint32_t (*versions)(void) = NULL;
    uint32_t (*size)(void) = NULL;
    if (!optional_bridge_symbol(&versions, sizeof versions, "cui_bridge_button_group_versions"))
        return 0;
    uint32_t advertised = versions();
    if (!(advertised & CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1) ||
        !optional_bridge_symbol(&api->configure, sizeof api->configure,
                                "cui_bridge_button_group_configure_v1"))
        return 0;
    uint32_t available = CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1;
    if ((advertised & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1) &&
        optional_bridge_symbol(&size, sizeof size, "cui_bridge_notification_v1_size") &&
        size() == sizeof(cui_bridge_notification_v1) &&
        optional_bridge_symbol(&api->set, sizeof api->set,
                               "cui_bridge_button_group_set_selection_v1") &&
        optional_bridge_symbol(&api->get, sizeof api->get,
                               "cui_bridge_button_group_get_selection_v1") &&
        optional_bridge_symbol(&api->poll, sizeof api->poll,
                               "cui_bridge_poll_button_group_notification_v1"))
        available |= CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1;
    return available;
}

static napi_value button_group_versions(napi_env env, napi_callback_info info) {
    napi_value result;
    js_button_group_api api = {0};
    (void)info;
    return napi_create_uint32(env, resolve_button_group(&api), &result) == napi_ok ? result : NULL;
}

static napi_value configure_button_group(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *group;
    uint32_t flags, focus;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group) ||
        !uint_arg(env, v[2], &flags) || !uint_arg(env, v[3], &focus))
        return NULL;
    js_button_group_api api = {0};
    if (!(resolve_button_group(&api) & CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1))
        return fail(env, "ButtonGroup requires a compatible bridge");
    cui_bridge_status code = api.configure(app->bridge, group->node, flags, focus);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value set_button_group_selection(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *group;
    uint32_t mode, count;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group) ||
        !uint_arg(env, v[2], &mode) ||
        !array_count(env, v[3], CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN, &count))
        return NULL;
    js_button_group_api api = {0};
    if (!(resolve_button_group(&api) & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
        return fail(env, "ButtonGroup selection requires a compatible bridge");
    cui_bridge_node selected[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN];
    for (uint32_t i = 0; i < count; i++) {
        napi_value value;
        js_node *node;
        if (napi_get_element(env, v[3], i, &value) != napi_ok || !node_arg(env, value, app, &node))
            return NULL;
        selected[i] = node->node;
    }
    cui_bridge_status code =
        api.set(app->bridge, group->node, mode, count ? selected : NULL, count);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static bool button_group_selection_valid(uint32_t mode, const cui_bridge_node *selected,
                                         uint32_t count) {
    if (mode > CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1 ||
        count > CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN ||
        (mode == CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 && count) ||
        (mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 && count > 1))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        if (!selected[i].slot || !selected[i].generation)
            return false;
        for (uint32_t j = 0; j < i; j++)
            if (selected[i].slot == selected[j].slot)
                return false;
    }
    return true;
}

static bool button_group_selection_object(napi_env env, napi_value object, uint32_t mode,
                                          const cui_bridge_node *selected, uint32_t count) {
    napi_value value, array;
    if (napi_create_uint32(env, mode, &value) != napi_ok ||
        napi_set_named_property(env, object, "groupMode", value) != napi_ok ||
        napi_create_array_with_length(env, count, &array) != napi_ok)
        return false;
    for (uint32_t i = 0; i < count; i++) {
        value = handle_object(env, selected[i]);
        if (!value || napi_set_element(env, array, i, value) != napi_ok)
            return false;
    }
    return napi_set_named_property(env, object, "groupSelected", array) == napi_ok;
}

static napi_value get_button_group_selection(napi_env env, napi_callback_info info) {
    napi_value v[2], result;
    js_app *app;
    js_node *group;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group))
        return NULL;
    js_button_group_api api = {0};
    if (!(resolve_button_group(&api) & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
        return fail(env, "ButtonGroup selection requires a compatible bridge");
    cui_bridge_node selected[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN] = {{0}};
    uint32_t mode = UINT32_MAX, count = 0;
    cui_bridge_status code = api.get(app->bridge, group->node, &mode, selected,
                                     CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN, &count);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (!button_group_selection_valid(mode, selected, count))
        return fail(env, "invalid live ButtonGroup selection");
    return napi_create_object(env, &result) == napi_ok &&
                   button_group_selection_object(env, result, mode, selected, count)
               ? result
               : NULL;
}

static napi_value button_group_event_object(napi_env env,
                                            const cui_bridge_button_group_notification_v1 *event,
                                            const char *text, uint32_t capacity,
                                            const cui_bridge_node *selected, uint32_t count,
                                            bool manual) {
    const cui_bridge_button_group_change_v1 *change = &event->change;
    const cui_bridge_notification_v1 *notification = &event->notification;
    if (event->schema_version != 1 || event->struct_size != sizeof *event ||
        notification->schema_version != 1 || notification->struct_size != sizeof *notification ||
        notification->text_length >= capacity ||
        notification->legacy.text_length != notification->text_length ||
        text[notification->text_length] != 0 || count != change->selected_count ||
        !button_group_selection_valid(change->mode, selected, count))
        return fail(env, "invalid ButtonGroup notification");
    if (change->mode && (notification->kind != CUI_BRIDGE_NOTIFY_CHANGE ||
                         notification->legacy.type != CUI_BRIDGE_EVENT_CHANGE ||
                         notification->node_kind != CUI_BRIDGE_BUTTON_GROUP ||
                         !change->activated.slot || !change->activated.generation ||
                         (change->flags & ~(uint32_t)(CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 |
                                                      CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1)) ||
                         ((change->flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1) &&
                          (change->source < CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 ||
                           change->source > CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1))))
        return fail(env, "invalid ButtonGroup Change");
    napi_value object = manual ? notification_object(env, notification, text)
                               : legacy_event_object(env, notification->legacy, text);
    if (!change->mode)
        return object;
    if (!object || !button_group_selection_object(env, object, change->mode, selected, count))
        return NULL;
    napi_value activated = handle_object(env, change->activated);
    napi_value source, flags, index;
    if (!activated || napi_create_uint32(env, change->source, &source) != napi_ok ||
        napi_create_uint32(env, change->flags, &flags) != napi_ok ||
        napi_create_uint32(env, change->event_index, &index) != napi_ok ||
        napi_set_named_property(env, object, "activatedHandle", activated) != napi_ok ||
        napi_set_named_property(env, object, "groupSource", source) != napi_ok ||
        napi_set_named_property(env, object, "groupFlags", flags) != napi_ok ||
        napi_set_named_property(env, object, "groupEventIndex", index) != napi_ok)
        return NULL;
    return object;
}

static bool valid_interaction_group(const cui_bridge_button_group_notification_v1 *event,
                                    const cui_bridge_node *selected, uint32_t count) {
    const cui_bridge_button_group_change_v1 *change = &event->change;
    if (!change->mode)
        return !count && !change->activated.slot && !change->activated.generation &&
               !change->source && !change->flags && !change->event_index;
    const cui_bridge_notification_v1 *notice = &event->notification;
    const cui_bridge_node legacy = notice->legacy.selected;
    if (notice->payload_kind != CUI_BRIDGE_PAYLOAD_LEGACY || !notice->node.slot ||
        !notice->node.generation || !notice->frame_sequence || notice->text_length ||
        notice->legacy.checked || notice->legacy.value != count ||
        !valid_action_evidence(change->source, change->flags, change->event_index))
        return false;
    if (change->mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1)
        return count == 1 && selected[0].slot == change->activated.slot &&
               selected[0].generation == change->activated.generation &&
               legacy.slot == change->activated.slot &&
               legacy.generation == change->activated.generation;
    return !legacy.slot && !legacy.generation;
}

static napi_value read_button_group_notification(napi_env env, js_app *app,
                                                 const js_button_group_api *api,
                                                 js_collection_poll collection_poll,
                                                 uint32_t enabled, bool manual, bool interaction,
                                                 bool grow_text) {
    cui_bridge_button_group_notification_v1 event = {0};
    cui_bridge_collection_notification_v1 collection = {0};
    cui_bridge_data_table_set_buffers_v1 sets = {0};
    js_table_pair *items = NULL;
    cui_bridge_node selected[CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN] = {{0}};
    char small[4097] = {0}, *text = small;
    uint32_t capacity = sizeof small, required = 0, count = 0;
    uint32_t before = 0, after = 0;
    cui_bridge_status code;
    for (unsigned attempt = 0;; ++attempt) {
        code = collection_poll
                   ? collection_poll(app->bridge, sizeof collection, enabled, &collection, text,
                                     capacity, &required, selected,
                                     CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN, &count, &sets)
                   : api->poll(app->bridge, sizeof event, enabled, &event, text, capacity,
                               &required, selected, CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN, &count);
        if (attempt || code != CUI_BRIDGE_CAPACITY ||
            count > CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN || required > 1024u * 1024u ||
            (!grow_text && required > capacity) ||
            sets.required_previous_count > TABLE_SELECTION_MAX ||
            sets.required_value_count > TABLE_SELECTION_MAX)
            break;
        before = sets.required_previous_count;
        after = sets.required_value_count;
        if (before || after) {
            items = calloc(before + after, sizeof *items);
            if (!items) {
                code = CUI_BRIDGE_OUT_OF_MEMORY;
                break;
            }
            sets.previous = items;
            sets.value = items + before;
            sets.previous_capacity = before;
            sets.value_capacity = after;
        }
        if (required > capacity) {
            capacity = required;
            text = malloc(capacity);
            if (!text) {
                code = CUI_BRIDGE_OUT_OF_MEMORY;
                break;
            }
        } else if (!items) {
            break;
        }
    }
    napi_value result;
    if (code == CUI_BRIDGE_EMPTY || code == CUI_BRIDGE_CLOSED)
        result = undefined(env);
    else if (code != CUI_BRIDGE_OK)
        result = status(env, code);
    else {
        const char *error = NULL;
        if (collection_poll) {
            event = (cui_bridge_button_group_notification_v1){
                sizeof event, collection.schema_version, collection.notification,
                collection.button_group};
            if (collection.struct_size != sizeof collection || collection.schema_version != 1 ||
                sets.previous != items || sets.value != (items ? items + before : NULL) ||
                sets.previous_capacity != before || sets.value_capacity != after ||
                sets.required_previous_count > before || sets.required_value_count > after ||
                (event.notification.payload_kind != CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET &&
                 (sets.required_previous_count || sets.required_value_count)))
                error = "invalid collection notification output";
        }
        if (!error && interaction) {
            error =
                value_notification_error(&event.notification, text, capacity, required, enabled);
            if (!error && !valid_interaction_group(&event, selected, count))
                error = "invalid ButtonGroup interaction notification";
        }
        result =
            error ? fail(env, error)
                  : button_group_event_object(env, &event, text, capacity, selected, count, manual);
        if (result && event.notification.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET)
            result = attach_table_selection_set(env, result, &event.notification, &sets);
    }
    free(items);
    if (text != small)
        free(text);
    return result;
}

static napi_value poll_button_group_notification(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    bool manual;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_get_value_bool(env, v[1], &manual) != napi_ok)
        return fail(env, "expected an explicit notification format");
    js_button_group_api api = {0};
    if (!(resolve_button_group(&api) & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
        return fail(env, "ButtonGroup selection requires a compatible bridge");
    return read_button_group_notification(env, app, &api, NULL, 0, manual, false, manual);
}

typedef struct {
    value_notification_poll_fn poll;
    js_button_group_api group;
    js_collection_poll collection;
    uint32_t enabled;
} js_interaction_api;

static const char *resolve_interaction(js_interaction_api *api) {
    const char *error = value_notification_api(&api->poll, &api->enabled);
    if (error)
        return error;
    api->enabled &=
        CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |
        CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 |
        CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
        CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TIME_V1 |
        CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COMMAND_V1 | CUI_BRIDGE_VALUE_TREE_V1 |
        CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
        CUI_BRIDGE_VALUE_DISCLOSURE_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 |
        CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1;
    if (!(resolve_button_group(&api->group) & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
        api->group.poll = NULL;
    /* Selection sets extend the provider's typed DataTable interaction family. */
    if ((api->enabled & CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1) && table_set_capture_symbol() &&
        optional_bridge_symbol(&api->collection, sizeof api->collection,
                               "cui_bridge_poll_collection_notification_v1"))
        api->enabled |= CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1;
    return NULL;
}

static napi_value interaction_notification_categories(napi_env env, napi_callback_info info) {
    napi_value v[1], result, value, group;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    js_interaction_api api = {0};
    if (resolve_interaction(&api))
        return undefined(env);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, api.enabled, &value) != napi_ok ||
        napi_get_boolean(env, api.group.poll != NULL, &group) != napi_ok ||
        napi_set_named_property(env, result, "values", value) != napi_ok ||
        napi_set_named_property(env, result, "buttonGroup", group) != napi_ok)
        return NULL;
    return result;
}

static const uint32_t js_typed_dispatch_categories =
    CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |
    CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 |
    CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
    CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TIME_V1 |
    CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COMMAND_V1 | CUI_BRIDGE_VALUE_TREE_V1 |
    CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
    CUI_BRIDGE_VALUE_DISCLOSURE_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 |
    CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 | CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 |
    CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1;

static napi_value typed_dispatch_categories(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    js_interaction_api api = {0};
    if (resolve_interaction(&api))
        return undefined(env);
    return napi_create_uint32(env, api.enabled & js_typed_dispatch_categories, &result) == napi_ok
               ? result
               : NULL;
}

typedef enum {
    JS_INTERACTION_ALL,
    JS_INTERACTION_SUBMIT,
    JS_INTERACTION_DIALOG,
    JS_INTERACTION_MENU,
    JS_INTERACTION_COMMAND,
    JS_INTERACTION_TYPED_DISPATCH
} js_interaction_view;

static napi_value poll_interaction_view(napi_env env, napi_callback_info info,
                                        js_interaction_view view) {
    napi_value v[2];
    js_app *app;
    const bool masked = view == JS_INTERACTION_DIALOG || view == JS_INTERACTION_MENU ||
                        view == JS_INTERACTION_COMMAND || view == JS_INTERACTION_TYPED_DISPATCH;
    if (!args(env, info, masked ? 2 : 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    uint32_t requested = 0;
    if (view == JS_INTERACTION_SUBMIT) {
        requested = CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1;
    } else if (masked) {
        if (!uint_arg(env, v[1], &requested))
            return NULL;
        const uint32_t dialog_categories =
            CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 | CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1;
        uint32_t required = dialog_categories;
        uint32_t allowed = dialog_categories | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1;
        const char *invalid = "invalid Dialog dispatch categories";
        if (view == JS_INTERACTION_MENU) {
            required = CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
            allowed |= required;
            invalid = "invalid Menu dispatch categories";
        } else if (view == JS_INTERACTION_COMMAND) {
            required = CUI_BRIDGE_VALUE_COMMAND_V1;
            allowed |= required | CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
            invalid = "invalid Command dispatch categories";
        } else if (view == JS_INTERACTION_TYPED_DISPATCH) {
            allowed = js_typed_dispatch_categories;
            required = allowed;
            invalid = "invalid typed dispatch categories";
        }
        if (!(requested & required) || (requested & ~allowed))
            return fail(env, invalid);
    }
    js_interaction_api api = {0};
    const char *error = resolve_interaction(&api);
    if (error)
        return fail(env, error);
    if (requested) {
        const uint32_t missing = requested & ~api.enabled;
        if (missing & CUI_BRIDGE_VALUE_SCALAR_V1)
            return fail(env, "V1 scalar change notifications unavailable for callbacks");
        if (missing & CUI_BRIDGE_VALUE_TEXT_V1)
            return fail(env, "V1 text change notifications unavailable for callbacks");
        if (missing & CUI_BRIDGE_VALUE_SELECTION_V1)
            return fail(env, "V1 selection change notifications unavailable for callbacks");
        if (missing & CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1)
            return fail(env, "Attachment action notifications unavailable for callbacks");
        if (missing & CUI_BRIDGE_VALUE_DIALOG_ACTION_V1)
            return fail(env, "Dialog action notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1)
            return fail(env, "Dialog close notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1)
            return fail(env, "Input submit notifications unavailable in this bridge");
        if (missing & CUI_BRIDGE_VALUE_COMBOBOX_V1)
            return fail(env, "ComboBox notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_DATE_V1)
            return fail(env, "Date change notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_TIME_V1)
            return fail(env, "Time change notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_COLOR_RGBA_V1)
            return fail(env, "Color change notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_MENU_COMMAND_V1)
            return fail(env, "Menu command notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_COMMAND_V1)
            return fail(env, "Command notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_TREE_V1)
            return fail(env, "Tree change notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1)
            return fail(env, "Tree row activation unavailable");
        if (missing & CUI_BRIDGE_VALUE_DISCLOSURE_V1)
            return fail(env, "Disclosure change notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1)
            return fail(env, "DataTable interaction notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1)
            return fail(env, "DataTable column notifications unavailable");
        if (missing & CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1)
            return fail(env, "DataTable row header notifications unavailable");
        if (missing & CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1)
            return fail(env, "DataTable selection-set notifications unavailable");
        api.enabled = requested;
    }
    const uint32_t bounded_text =
        CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |
        CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_DATE_V1 |
        CUI_BRIDGE_VALUE_TIME_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |
        CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_COMMAND_V1 | CUI_BRIDGE_VALUE_TREE_V1 |
        CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 | CUI_BRIDGE_VALUE_DISCLOSURE_V1 |
        CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 |
        CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1;
    const bool grow_text = !requested || (requested & ~bounded_text) != 0;
    if (api.enabled & CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1)
        return read_button_group_notification(env, app, &api.group, api.collection, api.enabled,
                                              true, true, grow_text);
    if (api.group.poll)
        return read_button_group_notification(env, app, &api.group, NULL, api.enabled, true, true,
                                              grow_text);
    return read_value_notification(env, app, api.poll, api.enabled, grow_text);
}

static napi_value poll_interaction_notification_v1(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_ALL);
}

static napi_value poll_input_submit_dispatch_event(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_SUBMIT);
}

static napi_value poll_dialog_dispatch_event(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_DIALOG);
}

static napi_value poll_menu_dispatch_event(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_MENU);
}

static napi_value poll_command_dispatch_event(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_COMMAND);
}

static napi_value poll_typed_dispatch_event(napi_env env, napi_callback_info info) {
    return poll_interaction_view(env, info, JS_INTERACTION_TYPED_DISPATCH);
}

static napi_value boolean_change_callbacks_supported(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    notification_poll_fn poll;
    return napi_get_boolean(env, notification_api_v1(&poll) == NULL, &result) == napi_ok ? result
                                                                                         : NULL;
}

static napi_value poll_boolean_dispatch_event(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    bool grouped;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_get_value_bool(env, v[1], &grouped) != napi_ok)
        return fail(env, "expected a ButtonGroup dispatch flag");
    notification_poll_fn poll;
    const char *error = notification_api_v1(&poll);
    if (error)
        return fail(env, error);
    if (grouped) {
        js_button_group_api group = {0};
        if (!(resolve_button_group(&group) & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1))
            return fail(env, "ButtonGroup selection requires a compatible bridge");
        return read_button_group_notification(env, app, &group, NULL, 0, true, true, false);
    }
    char text[4097] = {0};
    uint32_t required = 0;
    cui_bridge_notification_v1 event = {0};
    cui_bridge_status code = poll(app->bridge, sizeof event, &event, text, sizeof text, &required);
    if (code == CUI_BRIDGE_EMPTY || code == CUI_BRIDGE_CLOSED)
        return undefined(env);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    error = value_notification_error(&event, text, sizeof text, required, 0);
    return error ? fail(env, error) : notification_object(env, &event, text);
}
