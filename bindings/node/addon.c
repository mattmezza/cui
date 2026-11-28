/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <float.h>
#include <math.h>
#include <node_api.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *bridge;
} js_app;
typedef struct {
    js_app *owner;
    cui_bridge_node node;
    napi_ref app_ref;
} js_node;
static const napi_type_tag app_tag = {0xd60f0a84f38740dfULL, 0x9b60ca1b25ce5a82ULL};
static const napi_type_tag node_tag = {0x6d74ed9190c54b22ULL, 0x8af239ce73bd1174ULL};
static int tagged(napi_env env, napi_value value, const napi_type_tag *tag) {
    bool match = false;
    return napi_check_object_type_tag(env, value, tag, &match) == napi_ok && match;
}

static napi_value fail(napi_env env, const char *message) {
    napi_throw_error(env, NULL, message);
    return NULL;
}
static napi_value status(napi_env env, cui_bridge_status code) {
    return code == CUI_BRIDGE_OK ? NULL : fail(env, cui_bridge_status_message(code));
}
static void app_final(napi_env env, void *data, void *hint) {
    js_app *app = data;
    (void)env;
    (void)hint;
    if (app) {
        if (app->bridge)
            cui_bridge_destroy(app->bridge);
        free(app);
    }
}
static void node_final(napi_env env, void *data, void *hint) {
    js_node *node = data;
    (void)hint;
    if (node) {
        if (node->app_ref)
            (void)napi_delete_reference(env, node->app_ref);
        free(node);
    }
}
static int args(napi_env env, napi_callback_info info, size_t required, napi_value *v) {
    size_t count = required;
    if (napi_get_cb_info(env, info, &count, v, NULL, NULL) != napi_ok || count < required) {
        fail(env, "missing argument");
        return 0;
    }
    return 1;
}
static int app_arg(napi_env env, napi_value v, js_app **out) {
    if (!tagged(env, v, &app_tag) || napi_get_value_external(env, v, (void **)out) != napi_ok ||
        !*out || !(*out)->bridge) {
        fail(env, "app is disposed or invalid");
        return 0;
    }
    return 1;
}
static int node_arg(napi_env env, napi_value v, js_app *app, js_node **out) {
    if (!tagged(env, v, &node_tag) || napi_get_value_external(env, v, (void **)out) != napi_ok ||
        !*out || (*out)->owner != app) {
        fail(env, "node belongs to another app or is invalid");
        return 0;
    }
    return 1;
}
static int string_arg_limit(napi_env env, napi_value v, char **out, size_t limit) {
    size_t len;
    if (napi_get_value_string_utf8(env, v, NULL, 0, &len) != napi_ok) {
        fail(env, "expected string");
        return 0;
    }
    if (len > limit) {
        fail(env, limit == 4096 ? "string exceeds 4096 UTF-8 bytes"
                                : "string exceeds 65536 UTF-8 bytes");
        return 0;
    }
    *out = malloc(len + 1);
    if (!*out) {
        fail(env, "allocation failed");
        return 0;
    }
    if (napi_get_value_string_utf8(env, v, *out, len + 1, &len) != napi_ok) {
        free(*out);
        *out = NULL;
        fail(env, "invalid string");
        return 0;
    }
    if (strlen(*out) != len) {
        free(*out);
        *out = NULL;
        fail(env, "embedded NUL is not allowed");
        return 0;
    }
    return 1;
}
static int string_arg(napi_env env, napi_value v, char **out) {
    return string_arg_limit(env, v, out, 4096);
}
static int number_arg(napi_env env, napi_value v, double *out) {
    if (napi_get_value_double(env, v, out) != napi_ok || !isfinite(*out) || fabs(*out) > FLT_MAX) {
        fail(env, "expected finite number");
        return 0;
    }
    return 1;
}
static int uint_arg(napi_env env, napi_value v, uint32_t *out) {
    double value;
    if (!number_arg(env, v, &value))
        return 0;
    if (value < 0 || value > UINT32_MAX || floor(value) != value) {
        fail(env, "expected unsigned integer");
        return 0;
    }
    *out = (uint32_t)value;
    return 1;
}
static napi_value undefined(napi_env env) {
    napi_value v;
    return napi_get_undefined(env, &v) == napi_ok ? v : NULL;
}
static int field(napi_env env, napi_value object, const char *name, napi_value *out) {
    return napi_get_named_property(env, object, name, out) == napi_ok;
}
static int optional_string(napi_env env, napi_value object, const char *name, char **out) {
    napi_value value;
    napi_valuetype type;
    *out = NULL;
    if (!field(env, object, name, &value) || napi_typeof(env, value, &type) != napi_ok)
        return 0;
    if (type == napi_undefined || type == napi_null)
        return 1;
    return string_arg(env, value, out);
}
static napi_value create(napi_env env, napi_callback_info info) {
    napi_value v[1], value, result;
    double d;
    uint32_t backend, max_nodes, max_events;
    char *title = NULL, *font = NULL;
    if (!args(env, info, 1, v) || !field(env, v[0], "width", &value) || !number_arg(env, value, &d))
        return NULL;
    cui_bridge_options options = {0};
    options.struct_size = cui_bridge_options_size();
    options.abi_version = CUI_BRIDGE_ABI_VERSION;
    options.width = (float)d;
    if (!field(env, v[0], "height", &value) || !number_arg(env, value, &d))
        return NULL;
    options.height = (float)d;
    if (!field(env, v[0], "backend", &value) || !uint_arg(env, value, &backend))
        return NULL;
    options.backend = (cui_bridge_backend)backend;
    if (!field(env, v[0], "maxNodes", &value) || !uint_arg(env, value, &max_nodes))
        return NULL;
    options.max_nodes = max_nodes;
    if (!field(env, v[0], "maxEvents", &value) || !uint_arg(env, value, &max_events))
        return NULL;
    options.max_events = max_events;
    if (!optional_string(env, v[0], "title", &title) ||
        !optional_string(env, v[0], "fontPath", &font)) {
        free(title);
        free(font);
        return NULL;
    }
    options.title_utf8 = title;
    options.font_path_utf8 = font;
    js_app *app = calloc(1, sizeof(*app));
    if (!app) {
        free(title);
        free(font);
        return fail(env, "allocation failed");
    }
    cui_bridge_status code;
    uint32_t hidden = 0;
    bool has_hidden = false;
    if (napi_has_named_property(env, v[0], "initiallyHidden", &has_hidden) != napi_ok ||
        (has_hidden &&
         (!field(env, v[0], "initiallyHidden", &value) || !uint_arg(env, value, &hidden)))) {
        free(title);
        free(font);
        free(app);
        return NULL;
    }
    cui_bridge_window_options window = {sizeof(window), 1, hidden};
    app->bridge = cui_bridge_create_with_window_options(&options, &window, &code);
    free(title);
    free(font);
    if (!app->bridge) {
        free(app);
        return fail(env, cui_bridge_status_message(code));
    }
    if (napi_create_external(env, app, app_final, NULL, &result) != napi_ok) {
        app_final(env, app, NULL);
        return NULL;
    }
    if (napi_type_tag_object(env, result, &app_tag) != napi_ok)
        return fail(env, "failed to tag app");
    return result;
}
static napi_value dispose(napi_env env, napi_callback_info info) {
    napi_value v[1];
    js_app *app;
    if (!args(env, info, 1, v) || !tagged(env, v[0], &app_tag) ||
        napi_get_value_external(env, v[0], (void **)&app) != napi_ok || !app)
        return fail(env, "invalid app");
    if (app->bridge) {
        cui_bridge_destroy(app->bridge);
        app->bridge = NULL;
    }
    return undefined(env);
}
static napi_value expose_node(napi_env env, napi_value app_handle, js_node *node) {
    napi_value result;
    cui_bridge_app *app = node->owner->bridge;
    if (napi_create_reference(env, app_handle, 1, &node->app_ref) != napi_ok) {
        (void)cui_bridge_node_remove(app, node->node);
        free(node);
        return fail(env, "failed to retain app");
    }
    if (napi_create_external(env, node, node_final, NULL, &result) != napi_ok) {
        (void)cui_bridge_node_remove(app, node->node);
        node_final(env, node, NULL);
        return NULL;
    }
    if (napi_type_tag_object(env, result, &node_tag) != napi_ok) {
        (void)cui_bridge_node_remove(app, node->node);
        return fail(env, "failed to tag node");
    }
    return result;
}
static napi_value make_node(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *parent = NULL, *node;
    char *key = NULL;
    uint32_t kind;
    napi_valuetype type;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[2], &kind) ||
        !string_arg(env, v[3], &key))
        return NULL;
    if (napi_typeof(env, v[1], &type) != napi_ok) {
        free(key);
        return NULL;
    }
    if (type != napi_null && !node_arg(env, v[1], app, &parent)) {
        free(key);
        return NULL;
    }
    node = calloc(1, sizeof(*node));
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_node root = {0, 0};
    cui_bridge_status code = cui_bridge_node_create(app->bridge, parent ? parent->node : root,
                                                    (cui_bridge_kind)kind, key, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}
static int optional_bridge_symbol(void *out, size_t size, const char *name);
static napi_value input_layout(napi_env env, napi_callback_info info) {
    napi_value v[8], reply;
    js_app *app;
    uint32_t operation;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &operation))
        return NULL;
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node,
                                   const cui_bridge_input_layout_v1 *) = NULL;
    cui_bridge_status (*placeholder)(cui_bridge_app *, cui_bridge_node, const char *) = NULL;
    bool supported = optional_bridge_symbol(&configure, sizeof configure,
                                            "cui_bridge_input_configure_layout_v1") &&
                     optional_bridge_symbol(&placeholder, sizeof placeholder,
                                            "cui_bridge_input_set_placeholder_v1");
    if (operation == 0)
        return napi_get_boolean(env, supported, &reply) == napi_ok ? reply : NULL;
    if (operation > 3)
        return fail(env, "unknown Input option operation");
    if (!supported)
        return fail(env, "Input options require a compatible bridge");

    js_node *node;
    if (!args(env, info, 3, v) || !node_arg(env, v[2], app, &node))
        return NULL;
    if (operation == 2)
        return status(env, configure(app->bridge, node->node, NULL));
    if (operation == 3) {
        char *text;
        if (!args(env, info, 4, v) || !string_arg(env, v[3], &text))
            return NULL;
        cui_bridge_status code = placeholder(app->bridge, node->node, text);
        free(text);
        return status(env, code);
    }

    cui_bridge_input_layout_v1 layout = {.struct_size = sizeof layout,
                                         .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1};
    double width, height;
    if (!args(env, info, 8, v) || !number_arg(env, v[3], &width) ||
        !number_arg(env, v[4], &height) || !uint_arg(env, v[5], &layout.design_size) ||
        !uint_arg(env, v[6], &layout.flags) || !uint_arg(env, v[7], &layout.text_align))
        return NULL;
    if (!(width == -1 || (width >= 0 && width <= 4096)) || height < 0 || height > 4096 ||
        (width && !(float)width) || (height && !(float)height))
        return fail(env, "Input dimensions are out of range");
    layout.width = (float)width;
    layout.height = (float)height;
    return status(env, configure(app->bridge, node->node, &layout));
}

static napi_value textarea_layout(napi_env env, napi_callback_info info) {
    napi_value v[9];
    js_app *app;
    uint32_t operation;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &operation))
        return NULL;
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node,
                                   const cui_bridge_textarea_layout_v1 *) = NULL;
    bool supported = optional_bridge_symbol(&configure, sizeof configure,
                                            "cui_bridge_textarea_configure_layout_v1");
    if (operation == 0) {
        napi_value result;
        return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
    }
    if (operation > 2)
        return fail(env, "unknown Textarea layout operation");
    if (!supported)
        return fail(env, "Textarea options require a compatible bridge");
    js_node *node;
    if (!args(env, info, operation == 1 ? 9 : 3, v) || !node_arg(env, v[2], app, &node))
        return NULL;
    if (operation == 2)
        return status(env, configure(app->bridge, node->node, NULL));
    cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                            .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1};
    double width, height;
    if (!number_arg(env, v[3], &width) || !number_arg(env, v[4], &height) ||
        !uint_arg(env, v[5], &layout.rows) || !uint_arg(env, v[6], &layout.min_rows) ||
        !uint_arg(env, v[7], &layout.max_rows) || !uint_arg(env, v[8], &layout.flags))
        return NULL;
    if (!(width == -1 || (width >= 0 && width <= 4096)) || height < 0 || height > 4096 ||
        (width && !(float)width) || (height && !(float)height))
        return fail(env, "Textarea dimensions are out of range");
    layout.width = (float)width;
    layout.height = (float)height;
    return status(env, configure(app->bridge, node->node, &layout));
}

static napi_value supports_text_defaults(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_set_text_defaults_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value set_text_defaults(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *node;
    double size;
    uint32_t rgba, custom;
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, float, uint32_t, uint32_t) = NULL;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &size) || !uint_arg(env, v[3], &rgba) ||
        !uint_arg(env, v[4], &custom))
        return NULL;
    if (!isfinite(size) || size < 0 || size > 4096 || (size && !(float)size) || custom > 1)
        return fail(env, "invalid text defaults");
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_text_defaults_v1"))
        return fail(env, "text defaults unavailable in this bridge");
    return status(env, set(app->bridge, node->node, (float)size, rgba, custom));
}
/* Optional symbol keeps addons usable with older bridge providers. */
static napi_value supports_button_focus(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_set_button_focus_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value set_button_focus(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t mode;
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t) = NULL;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &mode))
        return NULL;
    if (mode > 2)
        return fail(env, "invalid Button focus treatment");
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_button_focus_v1"))
        return fail(env, "Button focus unavailable");
    return status(env, set(app->bridge, node->node, mode));
}
typedef cui_bridge_status (*notification_card_style_fn)(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_notification_card_style_v1 *);

static notification_card_style_fn notification_card_style_symbol(void) {
    uint32_t (*size)(void) = NULL;
    notification_card_style_fn set = NULL;
    if (!optional_bridge_symbol(&size, sizeof size, "cui_bridge_notification_card_style_v1_size") ||
        !optional_bridge_symbol(&set, sizeof set, "cui_bridge_notification_set_card_style_v1") ||
        size() != sizeof(cui_bridge_notification_card_style_v1))
        return NULL;
    return set;
}

static napi_value supports_notification_card_style(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    return napi_get_boolean(env, notification_card_style_symbol() != NULL, &result) == napi_ok
               ? result
               : NULL;
}

static napi_value set_notification_card_style(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    notification_card_style_fn set = notification_card_style_symbol();
    if (!set)
        return fail(env, "Notification card style unavailable");
    napi_valuetype type;
    if (napi_typeof(env, v[2], &type) != napi_ok)
        return NULL;
    if (type == napi_null)
        return status(env, set(app->bridge, node->node, 0, NULL));
    cui_bridge_notification_card_style_v1 wire;
    bool buffer = false;
    void *data;
    size_t size;
    if (napi_is_buffer(env, v[2], &buffer) != napi_ok || !buffer ||
        napi_get_buffer_info(env, v[2], &data, &size) != napi_ok || size != sizeof wire)
        return fail(env, "Notification card style requires an exact 48-byte buffer or null");
    memcpy(&wire, data, sizeof wire);
    return status(env, set(app->bridge, node->node, sizeof wire, &wire));
}

typedef cui_bridge_status (*notification_close_style_fn)(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_notification_close_style_v1 *);

static notification_close_style_fn notification_close_style_symbol(void) {
    uint32_t (*size)(void) = NULL;
    notification_close_style_fn set = NULL;
    if (!optional_bridge_symbol(&size, sizeof size,
                                "cui_bridge_notification_close_style_v1_size") ||
        !optional_bridge_symbol(&set, sizeof set, "cui_bridge_notification_set_close_style_v1") ||
        size() != sizeof(cui_bridge_notification_close_style_v1))
        return NULL;
    return set;
}

static napi_value supports_notification_close_style(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    return napi_get_boolean(env, notification_close_style_symbol() != NULL, &result) == napi_ok
               ? result
               : NULL;
}

static napi_value set_notification_close_style(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    notification_close_style_fn set = notification_close_style_symbol();
    if (!set)
        return fail(env, "Notification Close style unavailable");
    napi_valuetype type;
    if (napi_typeof(env, v[2], &type) != napi_ok)
        return NULL;
    if (type == napi_null)
        return status(env, set(app->bridge, node->node, 0, NULL));
    cui_bridge_notification_close_style_v1 wire;
    bool buffer = false;
    void *data;
    size_t size;
    if (napi_is_buffer(env, v[2], &buffer) != napi_ok || !buffer ||
        napi_get_buffer_info(env, v[2], &data, &size) != napi_ok || size != sizeof wire)
        return fail(env, "Notification Close style requires an exact 128-byte buffer or null");
    memcpy(&wire, data, sizeof wire);
    return status(env, set(app->bridge, node->node, sizeof wire, &wire));
}

static napi_value notification_auto_hide(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_notification_set_auto_hide_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value set_notification_auto_hide(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool enabled;
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t) = NULL;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, "auto_hide requires boolean");
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_notification_set_auto_hide_v1"))
        return fail(env, "Notification auto-hide unavailable");
    return status(env, set(app->bridge, node->node, enabled ? 1u : 0u));
}
static napi_value notification_actions(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_notification_action_create_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value notification_action(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *parent, *node;
    char *key = NULL;
    cui_bridge_status (*create)(cui_bridge_app *, cui_bridge_node, const char *,
                                cui_bridge_node *) = NULL;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &parent))
        return NULL;
    if (!optional_bridge_symbol(&create, sizeof create, "cui_bridge_notification_action_create_v1"))
        return fail(env, "Notification action unavailable");
    if (!string_arg(env, v[2], &key))
        return NULL;
    node = calloc(1, sizeof(*node));
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_status code = create(app->bridge, parent->node, key, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}
static napi_value notification_slots(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_notification_slot_create_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value notification_slot_kind(napi_env env, napi_callback_info info) {
    napi_value v[2], result;
    js_app *app;
    uint32_t kind;
    uint32_t (*query)(uint32_t) = NULL;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &kind))
        return NULL;
    if (!optional_bridge_symbol(&query, sizeof query,
                                "cui_bridge_notification_slot_supports_kind_v1"))
        return napi_get_null(env, &result) == napi_ok ? result : NULL;
    return napi_get_boolean(env, query(kind) != 0, &result) == napi_ok ? result : NULL;
}
static napi_value notification_slot(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *parent;
    char *key = NULL;
    uint32_t role;
    cui_bridge_status (*create)(cui_bridge_app *, cui_bridge_node, uint32_t, const char *,
                                cui_bridge_node *) = NULL;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &parent) ||
        !uint_arg(env, v[2], &role))
        return NULL;
    if (!optional_bridge_symbol(&create, sizeof create, "cui_bridge_notification_slot_create_v1"))
        return fail(env, "Notification slots unavailable");
    if (!string_arg(env, v[3], &key))
        return NULL;
    js_node *node = calloc(1, sizeof(*node));
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_status code = create(app->bridge, parent->node, role, key, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}
static napi_value attachment_slots(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_attachment_slot_create_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value attachment_slot(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *parent, *node;
    char *key = NULL;
    uint32_t role;
    double width;
    cui_bridge_status (*create)(cui_bridge_app *, cui_bridge_node, uint32_t, const char *, float,
                                cui_bridge_node *) = NULL;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &parent) ||
        !uint_arg(env, v[2], &role) || !number_arg(env, v[4], &width))
        return NULL;
    bool actions = role == CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1;
    if (role < CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1 ||
        role > CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1 ||
        (actions ? (float)width <= 0 || width > 4096 : width != 0))
        return fail(env, "invalid Attachment slot role or width");
    if (!optional_bridge_symbol(&create, sizeof create, "cui_bridge_attachment_slot_create_v1"))
        return fail(env, "Attachment slots unavailable");
    if (!string_arg(env, v[3], &key))
        return NULL;
    node = calloc(1, sizeof(*node));
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_status code =
        create(app->bridge, parent->node, role, key, (float)width, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}
static napi_value carousel_slots(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    void (*symbol)(void) = NULL;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported =
        optional_bridge_symbol(&symbol, sizeof symbol, "cui_bridge_carousel_slot_create_v1");
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}
static napi_value carousel_slot(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *parent, *node;
    char *key = NULL;
    uint32_t role;
    cui_bridge_status (*create)(cui_bridge_app *, cui_bridge_node, uint32_t, const char *,
                                cui_bridge_node *) = NULL;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &parent) ||
        !uint_arg(env, v[2], &role))
        return NULL;
    if (role < 1 || role > 3)
        return fail(env, "invalid Carousel slot role");
    if (!optional_bridge_symbol(&create, sizeof create, "cui_bridge_carousel_slot_create_v1"))
        return fail(env, "Carousel slots unavailable");
    if (!string_arg(env, v[3], &key))
        return NULL;
    node = calloc(1, sizeof(*node));
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_status code = create(app->bridge, parent->node, role, key, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}
static napi_value handle_object(napi_env env, cui_bridge_node node) {
    napi_value result, x;
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, node.slot, &x) != napi_ok ||
        napi_set_named_property(env, result, "slot", x) != napi_ok ||
        napi_create_uint32(env, node.generation, &x) != napi_ok ||
        napi_set_named_property(env, result, "generation", x) != napi_ok)
        return NULL;
    return result;
}
static napi_value node_id(napi_env env, napi_callback_info info) {
    napi_value v[1];
    js_node *node;
    if (!args(env, info, 1, v) || !tagged(env, v[0], &node_tag) ||
        napi_get_value_external(env, v[0], (void **)&node) != napi_ok || !node)
        return fail(env, "invalid node");
    return handle_object(env, node->node);
}
static napi_value remove_node(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_node_remove(app->bridge, node->node);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
static napi_value set_text(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    char *value;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !string_arg(env, v[2], &value))
        return NULL;
    cui_bridge_status code = cui_bridge_set_text(app->bridge, node->node, value);
    free(value);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return undefined(env);
}
static napi_value set_num(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    double number;
    uint32_t which;
    void *data;
    size_t argc = 3;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &number))
        return NULL;
    which = (uint32_t)(uintptr_t)data;
    if (which != 1 && which != 7 && (number < 0 || number > UINT32_MAX || floor(number) != number))
        return fail(env, "expected unsigned integer");
    if ((which == 2 && number > 3) || (which == 3 && number > 14) || (which == 4 && number > 4) ||
        (which == 11 && number > 4) || (which == 14 && number > 14))
        return fail(env, "enum value is outside its supported range");
    cui_bridge_status code = CUI_BRIDGE_INVALID_ARGUMENT;
    if (which == 1)
        code = cui_bridge_set_gap(app->bridge, node->node, (float)number);
    if (which == 2)
        code = cui_bridge_set_button_variant(app->bridge, node->node,
                                             (cui_bridge_button_variant)(int)number);
    if (which == 14)
        code = cui_bridge_set_design_size(app->bridge, node->node,
                                          (cui_bridge_design_size)(int)number);
    if (which == 3)
        code = cui_bridge_set_button_size(app->bridge, node->node,
                                          (cui_bridge_button_size)(int)number);
    if (which == 4)
        code = cui_bridge_set_button_rounding(app->bridge, node->node,
                                              (cui_bridge_button_rounding)(int)number, 0);
    if (which == 5)
        code = cui_bridge_set_disabled(app->bridge, node->node, (uint32_t)number);
    if (which == 6)
        code = cui_bridge_set_checked(app->bridge, node->node, (uint32_t)number);
    if (which == 9)
        code = cui_bridge_set_total(app->bridge, node->node, (uint32_t)number);
    if (which == 10)
        code = cui_bridge_set_step_status(app->bridge, node->node, (uint32_t)number);
    if (which == 13)
        code = cui_bridge_set_text_view_format(app->bridge, node->node, (uint32_t)number);
    if (which == 11)
        code = cui_bridge_set_attachment_status(app->bridge, node->node,
                                                (cui_bridge_attachment_status)number);
    if (which == 12)
        code = cui_bridge_set_color_rgba(app->bridge, node->node, (uint32_t)number);
    if (which == 8)
        code = cui_bridge_set_open(app->bridge, node->node, (uint32_t)number);
    if (which == 7)
        code = cui_bridge_set_value(app->bridge, node->node, number);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return undefined(env);
}
static napi_value set_range(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *node;
    double a, b, c;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &a) || !number_arg(env, v[3], &b) || !number_arg(env, v[4], &c))
        return NULL;
    cui_bridge_status code = cui_bridge_set_range(app->bridge, node->node, a, b, c);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_state(napi_env env, napi_callback_info info) {
    napi_value v[2], result;
    js_app *app;
    js_node *node;
    void *data;
    size_t count = 2;
    if (napi_get_cb_info(env, info, &count, v, NULL, &data) != napi_ok || count < 2 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code;
    uint32_t checked = 0, required = 0;
    double value = 0;
    char text[4097];
    if ((uintptr_t)data == 1) {
        code = cui_bridge_get_checked(app->bridge, node->node, &checked);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_get_boolean(env, checked != 0, &result) != napi_ok)
            return NULL;
    } else if ((uintptr_t)data == 2) {
        code = cui_bridge_get_value(app->bridge, node->node, &value);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_create_double(env, value, &result) != napi_ok)
            return NULL;
    } else if ((uintptr_t)data == 5) {
        code = cui_bridge_get_color_rgba(app->bridge, node->node, &checked);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_create_uint32(env, checked, &result) != napi_ok)
            return NULL;
    } else if ((uintptr_t)data == 4) {
        code = cui_bridge_get_open(app->bridge, node->node, &checked);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_get_boolean(env, checked != 0, &result) != napi_ok)
            return NULL;
    } else {
        code = (uintptr_t)data == 7 ? cui_bridge_speech_transcript(app->bridge, node->node, text,
                                                                   sizeof text, &required)
               : (uintptr_t)data == 6
                   ? cui_bridge_text_view_copy_selection(app->bridge, node->node, text, sizeof text,
                                                         &required)
                   : cui_bridge_get_text(app->bridge, node->node, text, sizeof text, &required);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &result) != napi_ok)
            return NULL;
    }
    return result;
}
static napi_value queue_text(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    char *text;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !string_arg(env, v[1], &text))
        return NULL;
    cui_bridge_status code = cui_bridge_queue_text(app->bridge, text);
    free(text);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_detail(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    char *text;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !string_arg(env, v[2], &text))
        return NULL;
    cui_bridge_status code = cui_bridge_set_detail_text(app->bridge, node->node, text);
    free(text);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_selected(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *group, *item;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group) ||
        !node_arg(env, v[2], app, &item))
        return NULL;
    cui_bridge_status code = cui_bridge_set_selected(app->bridge, group->node, item->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_selected(napi_env env, napi_callback_info info) {
    napi_value v[2], result, x;
    js_app *app;
    js_node *node;
    cui_bridge_node selected = {0};
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_get_selected(app->bridge, node->node, &selected);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, selected.slot, &x) != napi_ok ||
        napi_set_named_property(env, result, "slot", x) != napi_ok ||
        napi_create_uint32(env, selected.generation, &x) != napi_ok ||
        napi_set_named_property(env, result, "generation", x) != napi_ok)
        return NULL;
    return result;
}
typedef cui_bridge_status (*carousel_navigation_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                                    cui_bridge_node *);
static int carousel_navigation_symbols(carousel_navigation_fn *out, int step) {
    carousel_navigation_fn adjacent = NULL, advance = NULL;
    int supported =
        optional_bridge_symbol(&adjacent, sizeof adjacent, "cui_bridge_carousel_adjacent_v1") &&
        optional_bridge_symbol(&advance, sizeof advance, "cui_bridge_carousel_step_v1");
    *out = step ? advance : adjacent;
    return supported;
}
static napi_value supports_carousel_navigation(napi_env env, napi_callback_info info) {
    napi_value result;
    carousel_navigation_fn navigate = NULL;
    (void)info;
    if (napi_get_boolean(env, carousel_navigation_symbols(&navigate, 0), &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value carousel_navigation(napi_env env, napi_callback_info info) {
    napi_value v[3], result, x;
    bool next;
    void *data;
    size_t count = 3;
    carousel_navigation_fn navigate = NULL;
    js_app *app;
    js_node *node;
    cui_bridge_node selected = {0};
    if (napi_get_cb_info(env, info, &count, v, NULL, &data) != napi_ok || count < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &next) != napi_ok)
        return fail(env, "next must be a boolean");
    if (!carousel_navigation_symbols(&navigate, (uintptr_t)data != 0))
        return fail(env, "Carousel navigation unavailable");
    cui_bridge_status code = navigate(app->bridge, node->node, next ? 1u : 0u, &selected);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, selected.slot, &x) != napi_ok ||
        napi_set_named_property(env, result, "slot", x) != napi_ok ||
        napi_create_uint32(env, selected.generation, &x) != napi_ok ||
        napi_set_named_property(env, result, "generation", x) != napi_ok)
        return NULL;
    return result;
}
static napi_value dropdown_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, x;
    js_app *app;
    js_node *node;
    uint32_t part;
    cui_bridge_rect rect;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &part))
        return NULL;
    cui_bridge_status code = cui_bridge_dropdown_part_bounds(app->bridge, node->node, part, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    for (size_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &x) != napi_ok ||
            napi_set_named_property(env, result, names[i], x) != napi_ok)
            return NULL;
    return result;
}
static napi_value set_anchor(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node, *anchor;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !node_arg(env, v[2], app, &anchor))
        return NULL;
    cui_bridge_status code = cui_bridge_set_anchor(app->bridge, node->node, anchor->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_stepper_visual(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *node;
    uint32_t enabled, vertical, density;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &enabled) || !uint_arg(env, v[3], &vertical) ||
        !uint_arg(env, v[4], &density))
        return NULL;
    cui_bridge_status code =
        cui_bridge_set_stepper_visual(app->bridge, node->node, enabled, vertical, density);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_avatar_identity(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *node;
    uint32_t enabled, custom_hue, hue;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &enabled) || !uint_arg(env, v[3], &custom_hue) ||
        !uint_arg(env, v[4], &hue))
        return NULL;
    cui_bridge_status code =
        cui_bridge_set_avatar_identity(app->bridge, node->node, enabled, custom_hue, hue);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_avatar_placeholder(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t enabled;
    char *name = NULL;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &enabled) || !string_arg(env, v[3], &name))
        return NULL;
    cui_bridge_status code =
        cui_bridge_set_avatar_placeholder(app->bridge, node->node, enabled, name);
    free(name);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_visual(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    double w, h;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &w) || !number_arg(env, v[3], &h))
        return NULL;
    cui_bridge_status code =
        cui_bridge_set_visual_size(app->bridge, node->node, (float)w, (float)h);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value numeric_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, x;
    js_app *app;
    js_node *node;
    uint32_t part;
    cui_bridge_rect rect;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &part))
        return NULL;
    cui_bridge_status code = cui_bridge_numeric_part_bounds(app->bridge, node->node, part, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    for (size_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &x) != napi_ok ||
            napi_set_named_property(env, result, names[i], x) != napi_ok)
            return NULL;
    return result;
}
static napi_value set_scroll_extent(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    double w, h;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &w) || !number_arg(env, v[3], &h))
        return NULL;
    cui_bridge_status code =
        cui_bridge_set_scroll_extent(app->bridge, node->node, (float)w, (float)h);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value queue_scroll(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    double x, y, dx, dy;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !number_arg(env, v[1], &x) ||
        !number_arg(env, v[2], &y) || !number_arg(env, v[3], &dx) || !number_arg(env, v[4], &dy))
        return NULL;
    cui_bridge_status code =
        cui_bridge_queue_scroll(app->bridge, (float)x, (float)y, (float)dx, (float)dy);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value select_text(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t anchor, cursor;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &anchor) || !uint_arg(env, v[3], &cursor))
        return NULL;
    cui_bridge_status code = cui_bridge_text_view_select(app->bridge, node->node, anchor, cursor);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value resizable_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, x;
    js_app *app;
    js_node *group, *item;
    cui_bridge_rect rect;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group) ||
        !node_arg(env, v[2], app, &item))
        return NULL;
    cui_bridge_status code =
        cui_bridge_resizable_handle_bounds(app->bridge, group->node, item->node, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    for (size_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &x) != napi_ok ||
            napi_set_named_property(env, result, names[i], x) != napi_ok)
            return NULL;
    return result;
}
static napi_value set_font_fallbacks(napi_env env, napi_callback_info info) {
    napi_value v[2], entry;
    js_app *app;
    bool is_array = false;
    uint32_t count = 0;
    char *paths[32] = {0};
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_is_array(env, v[1], &is_array) != napi_ok || !is_array ||
        napi_get_array_length(env, v[1], &count) != napi_ok || count > 32)
        return fail(env, "fallbacks must be an array of at most 32 paths");
    for (uint32_t i = 0; i < count; i++) {
        if (napi_get_element(env, v[1], i, &entry) != napi_ok ||
            !string_arg(env, entry, &paths[i])) {
            for (uint32_t j = 0; j < count; j++)
                free(paths[j]);
            return NULL;
        }
    }
    cui_bridge_status code =
        cui_bridge_set_font_fallbacks(app->bridge, (const char *const *)paths, count);
    for (uint32_t i = 0; i < count; i++)
        free(paths[i]);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
typedef struct {
    cui_bridge_status (*supported)(cui_bridge_app *, uint32_t *);
    cui_bridge_status (*set)(cui_bridge_app *, uint32_t);
} js_font_placeholders;
static bool font_placeholders_api(js_font_placeholders *api) {
    return optional_bridge_symbol(&api->supported, sizeof api->supported,
                                  "cui_bridge_font_placeholders_supported_v1") &&
           optional_bridge_symbol(&api->set, sizeof api->set,
                                  "cui_bridge_set_font_placeholders_v1");
}
static napi_value font_placeholders_supported(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    js_font_placeholders api;
    uint32_t supported = 0;
    if (font_placeholders_api(&api)) {
        cui_bridge_status code = api.supported(app->bridge, &supported);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return napi_get_boolean(env, supported != 0, &result) == napi_ok ? result : NULL;
}
static napi_value set_font_placeholders(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    bool enabled;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_get_value_bool(env, v[1], &enabled) != napi_ok)
        return fail(env, "enabled must be boolean");
    js_font_placeholders api;
    if (!font_placeholders_api(&api))
        return status(env, CUI_BRIDGE_BACKEND_UNAVAILABLE);
    cui_bridge_status code = api.set(app->bridge, enabled);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_image(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t w, h, stride;
    bool typed = false;
    napi_typedarray_type type;
    size_t length, offset;
    void *data;
    napi_value buffer;
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[3], &w) || !uint_arg(env, v[4], &h) || !uint_arg(env, v[5], &stride))
        return NULL;
    if (napi_is_typedarray(env, v[2], &typed) != napi_ok || !typed ||
        napi_get_typedarray_info(env, v[2], &type, &length, &data, &buffer, &offset) != napi_ok ||
        (type != napi_uint8_array && type != napi_uint8_clamped_array) || !data ||
        length > 16777216)
        return fail(env, "pixels must be a nonempty Uint8Array of at most 16 MiB");
    cui_bridge_status code =
        cui_bridge_set_image_rgba(app->bridge, node->node, data, w, h, stride, (uint32_t)length);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value set_temporal(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *node;
    uint32_t a, b, c;
    size_t count = 5;
    void *which;
    if (napi_get_cb_info(env, info, &count, v, NULL, &which) != napi_ok || count < 5 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) || !uint_arg(env, v[2], &a) ||
        !uint_arg(env, v[3], &b) || !uint_arg(env, v[4], &c))
        return NULL;
    if (a > 9999 || b > UINT16_MAX || c > UINT16_MAX)
        return fail(env, "invalid time/date fields");
    cui_bridge_status code =
        (uintptr_t)which == 1
            ? cui_bridge_set_time(app->bridge, node->node, (cui_bridge_time){a, b, c})
            : cui_bridge_set_date(app->bridge, node->node,
                                  (cui_bridge_date){(int32_t)a, (int32_t)b, (int32_t)c});
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_temporal(napi_env env, napi_callback_info info) {
    napi_value v[2], result, x;
    js_app *app;
    js_node *node;
    size_t count = 2;
    void *which;
    if (napi_get_cb_info(env, info, &count, v, NULL, &which) != napi_ok || count < 2 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_time time = {0};
    cui_bridge_date date = {0};
    cui_bridge_status code = (uintptr_t)which == 1
                                 ? cui_bridge_get_time(app->bridge, node->node, &time)
                                 : cui_bridge_get_date(app->bridge, node->node, &date);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_array_with_length(env, 3, &result) != napi_ok)
        return NULL;
    int32_t values[3] = {(int32_t)time.hour, (int32_t)time.minute, (int32_t)time.second};
    if ((uintptr_t)which != 1) {
        values[0] = date.year;
        values[1] = date.month;
        values[2] = date.day;
    }
    for (uint32_t i = 0; i < 3; i++)
        if (napi_create_int32(env, values[i], &x) != napi_ok ||
            napi_set_element(env, result, i, x) != napi_ok)
            return NULL;
    return result;
}
static napi_value specialized_bounds(napi_env env, napi_callback_info info) {
    napi_value v[5], result, x;
    js_app *app;
    js_node *node;
    size_t count = 5;
    void *which;
    uint32_t a, b = 0, c = 0;
    if (napi_get_cb_info(env, info, &count, v, NULL, &which) != napi_ok || count < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) || !uint_arg(env, v[2], &a))
        return NULL;
    if ((uintptr_t)which == 2 &&
        (count < 5 || !uint_arg(env, v[3], &b) || !uint_arg(env, v[4], &c)))
        return NULL;
    if ((uintptr_t)which == 2 && (a > 9999 || b > 12 || c > 31))
        return fail(env, "invalid date");
    cui_bridge_rect rect;
    cui_bridge_status code =
        (uintptr_t)which == 1
            ? cui_bridge_color_part_bounds(app->bridge, node->node, a, &rect)
            : cui_bridge_calendar_day_bounds(app->bridge, node->node,
                                             (cui_bridge_date){(int32_t)a, (int32_t)b, (int32_t)c},
                                             &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    for (size_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &x) != napi_ok ||
            napi_set_named_property(env, result, names[i], x) != napi_ok)
            return NULL;
    return result;
}
static napi_value set_round(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t mode;
    double radius;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &mode) || !number_arg(env, v[3], &radius))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_set_button_rounding(
            app->bridge, node->node, (cui_bridge_button_rounding)mode, (float)radius);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
static napi_value set_hover(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t rgba[4];
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    for (int i = 0; i < 4; i++)
        if (!uint_arg(env, v[i + 2], &rgba[i]) || rgba[i] > 255)
            return fail(env, "RGBA channel must be 0..255");
    {
        cui_bridge_status code =
            cui_bridge_set_button_hover_rgba(app->bridge, node->node, (uint8_t)rgba[0],
                                             (uint8_t)rgba[1], (uint8_t)rgba[2], (uint8_t)rgba[3]);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
static napi_value pointer(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    uint32_t phase;
    double x, y;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &phase) ||
        !number_arg(env, v[2], &x) || !number_arg(env, v[3], &y))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_queue_pointer(
            app->bridge, (cui_bridge_pointer_phase)phase, (float)x, (float)y);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
static napi_value pointer_button(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    uint32_t phase, button;
    double x, y;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &phase) ||
        !uint_arg(env, v[2], &button) || !number_arg(env, v[3], &x) || !number_arg(env, v[4], &y))
        return NULL;
    cui_bridge_status (*queue)(cui_bridge_app *, cui_bridge_pointer_phase,
                               cui_bridge_pointer_button, float, float) = NULL;
    if (!optional_bridge_symbol(&queue, sizeof queue, "cui_bridge_queue_pointer_button_v1"))
        return fail(env, "Non-primary pointer input requires a compatible bridge");
    return status(env, queue(app->bridge, (cui_bridge_pointer_phase)phase,
                             (cui_bridge_pointer_button)button, (float)x, (float)y));
}

static napi_value key_input(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    uint32_t phase, key, mods, repeat;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &phase) ||
        !uint_arg(env, v[2], &key) || !uint_arg(env, v[3], &mods) || !uint_arg(env, v[4], &repeat))
        return NULL;
    cui_bridge_status code = cui_bridge_queue_key(app->bridge, (cui_bridge_key_phase)phase,
                                                  (cui_bridge_key)key, mods, repeat);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return undefined(env);
}
static napi_value step(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    double dt;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !number_arg(env, v[1], &dt))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_step(app->bridge, (float)dt);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
typedef struct {
    napi_env env;
    napi_value callback, exception;
} run_context;
static cui_bridge_status after_frame(void *user) {
    run_context *context = user;
    napi_escapable_handle_scope scope;
    if (napi_open_escapable_handle_scope(context->env, &scope) != napi_ok)
        return CUI_BRIDGE_INVALID_STATE;
    napi_value result, receiver;
    cui_bridge_status status = CUI_BRIDGE_OK;
    if (napi_get_undefined(context->env, &receiver) != napi_ok ||
        napi_call_function(context->env, receiver, context->callback, 0, NULL, &result) !=
            napi_ok) {
        bool pending = false;
        napi_value exception;
        if (napi_is_exception_pending(context->env, &pending) == napi_ok && pending &&
            napi_get_and_clear_last_exception(context->env, &exception) == napi_ok)
            (void)napi_escape_handle(context->env, scope, exception, &context->exception);
        status = CUI_BRIDGE_INVALID_STATE;
    }
    (void)napi_close_escapable_handle_scope(context->env, scope);
    return status;
}
static napi_value run_app(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    napi_valuetype type;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_typeof(env, v[1], &type) != napi_ok || type != napi_function)
        return fail(env, "run requires an after-frame callback");
    typedef cui_bridge_status (*runner_fn)(cui_bridge_app *, cui_bridge_status (*)(void *), void *);
    runner_fn runner = NULL;
#if defined(_WIN32)
    HMODULE module = GetModuleHandleA("cui_bridge.dll");
    FARPROC symbol = module ? GetProcAddress(module, "cui_bridge_run") : NULL;
#else
    void *symbol = dlsym(RTLD_DEFAULT, "cui_bridge_run");
#endif
    if (!symbol)
        return fail(env, "native callback runner unavailable in this bridge");
    memcpy(&runner, &symbol, sizeof runner);
    run_context context = {env, v[1], NULL};
    cui_bridge_status code = runner(app->bridge, after_frame, &context);
    if (context.exception) {
        (void)napi_throw(env, context.exception);
        return NULL;
    }
    if (code != CUI_BRIDGE_OK && code != CUI_BRIDGE_CLOSED)
        return status(env, code);
    return undefined(env);
}
static napi_value legacy_event_object(napi_env env, cui_bridge_event_ex event, const char *text) {
    napi_value result, x;
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, (uint32_t)event.type, &x) != napi_ok ||
        napi_set_named_property(env, result, "type", x) != napi_ok ||
        napi_create_uint32(env, event.node.slot, &x) != napi_ok ||
        napi_set_named_property(env, result, "slot", x) != napi_ok ||
        napi_create_uint32(env, event.node.generation, &x) != napi_ok ||
        napi_set_named_property(env, result, "generation", x) != napi_ok ||
        napi_create_double(env, (double)event.frame_sequence, &x) != napi_ok ||
        napi_set_named_property(env, result, "frame", x) != napi_ok ||
        napi_get_boolean(env, event.checked != 0, &x) != napi_ok ||
        napi_set_named_property(env, result, "checked", x) != napi_ok ||
        napi_create_double(env, event.value, &x) != napi_ok ||
        napi_set_named_property(env, result, "value", x) != napi_ok ||
        napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &x) != napi_ok ||
        napi_set_named_property(env, result, "text", x) != napi_ok ||
        napi_create_uint32(env, event.selected.slot, &x) != napi_ok ||
        napi_set_named_property(env, result, "selectedSlot", x) != napi_ok ||
        napi_create_uint32(env, event.selected.generation, &x) != napi_ok ||
        napi_set_named_property(env, result, "selectedGeneration", x) != napi_ok)
        return NULL;
    return result;
}
static napi_value poll(napi_env env, napi_callback_info info) {
    napi_value v[1];
    js_app *app;
    cui_bridge_event_ex event;
    char text[4097];
    uint32_t required;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    cui_bridge_status code =
        cui_bridge_poll_event_ex(app->bridge, &event, text, sizeof text, &required);
    if (code == CUI_BRIDGE_EMPTY)
        return undefined(env);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return legacy_event_object(env, event, text);
}
/* V1 preserves the full frame counter; ordinary callbacks use a Number. */
static napi_value notification_frame(napi_env env, uint64_t frame) {
    napi_value result;
    return napi_create_bigint_uint64(env, frame, &result) == napi_ok ? result : NULL;
}
static napi_value notification_object(napi_env env, const cui_bridge_notification_v1 *event,
                                      const char *text) {
    napi_value result, x;
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
#define NOTIFY_UINT(name, value)                                                                   \
    if (napi_create_uint32(env, (uint32_t)(value), &x) != napi_ok ||                               \
        napi_set_named_property(env, result, name, x) != napi_ok)                                  \
    return NULL
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION) {
        NOTIFY_UINT("action", event->payload.attachment_action.action);
        NOTIFY_UINT("part", event->payload.attachment_action.part);
        NOTIFY_UINT("source", event->payload.attachment_action.source);
        NOTIFY_UINT("actionFlags", event->payload.attachment_action.flags);
        NOTIFY_UINT("eventIndex", event->payload.attachment_action.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION) {
        NOTIFY_UINT("dialogSlot", event->payload.dialog_action.dialog.slot);
        NOTIFY_UINT("dialogGeneration", event->payload.dialog_action.dialog.generation);
        NOTIFY_UINT("role", event->payload.dialog_action.role);
        NOTIFY_UINT("source", event->payload.dialog_action.source);
        NOTIFY_UINT("actionFlags", event->payload.dialog_action.flags);
        NOTIFY_UINT("eventIndex", event->payload.dialog_action.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE) {
        NOTIFY_UINT("result", event->payload.dialog_close.result);
        NOTIFY_UINT("cause", event->payload.dialog_close.cause);
        NOTIFY_UINT("source", event->payload.dialog_close.source);
        NOTIFY_UINT("closeFlags", event->payload.dialog_close.flags);
        NOTIFY_UINT("eventIndex", event->payload.dialog_close.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX) {
        NOTIFY_UINT("reason", event->payload.combobox.reason);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
        NOTIFY_UINT("source", event->payload.menu_command.source);
        NOTIFY_UINT("commandFlags", event->payload.menu_command.flags);
        NOTIFY_UINT("eventIndex", event->payload.menu_command.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DATE) {
        NOTIFY_UINT("year", event->payload.date.year);
        NOTIFY_UINT("month", event->payload.date.month);
        NOTIFY_UINT("day", event->payload.date.day);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TIME) {
        NOTIFY_UINT("hour", event->payload.time.hour);
        NOTIFY_UINT("minute", event->payload.time.minute);
        NOTIFY_UINT("second", event->payload.time.second);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_RGBA) {
        NOTIFY_UINT("rgba", event->payload.color_rgba);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND) {
        NOTIFY_UINT("relatedSlot", event->payload.command.related.slot);
        NOTIFY_UINT("relatedGeneration", event->payload.command.related.generation);
        NOTIFY_UINT("reason", event->payload.command.reason);
        NOTIFY_UINT("source", event->payload.command.source);
        NOTIFY_UINT("commandFlags", event->payload.command.flags);
        NOTIFY_UINT("eventIndex", event->payload.command.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE) {
        NOTIFY_UINT("relatedSlot", event->payload.tree.related.slot);
        NOTIFY_UINT("relatedGeneration", event->payload.tree.related.generation);
        NOTIFY_UINT("reason", event->payload.tree.reason);
        NOTIFY_UINT("source", event->payload.tree.source);
        NOTIFY_UINT("treeFlags", event->payload.tree.flags);
        NOTIFY_UINT("eventIndex", event->payload.tree.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION) {
        NOTIFY_UINT("treeSlot", event->payload.tree_activation.tree.slot);
        NOTIFY_UINT("treeGeneration", event->payload.tree_activation.tree.generation);
        NOTIFY_UINT("source", event->payload.tree_activation.source);
        NOTIFY_UINT("treeFlags", event->payload.tree_activation.flags);
        NOTIFY_UINT("eventIndex", event->payload.tree_activation.event_index);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT) {
        NOTIFY_UINT("source", event->payload.input_submit.source);
        NOTIFY_UINT("submitFlags", event->payload.input_submit.flags);
        NOTIFY_UINT("eventIndex", event->payload.input_submit.event_index);
        NOTIFY_UINT("modifiers", event->payload.input_submit.modifiers);
    } else if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE) {
        const cui_bridge_disclosure_notice_v1 change = event->payload.disclosure;
        NOTIFY_UINT("ownerSlot", change.owner.slot);
        NOTIFY_UINT("ownerGeneration", change.owner.generation);
        NOTIFY_UINT("previous", change.previous);
        NOTIFY_UINT("expanded", change.expanded);
        NOTIFY_UINT("source", change.source);
        NOTIFY_UINT("disclosureFlags", change.flags);
        NOTIFY_UINT("eventIndex", change.event_index);
    }
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION) {
        const cui_bridge_data_table_interaction_v1 notice = event->payload.data_table_interaction;
        NOTIFY_UINT("reason", notice.reason);
        NOTIFY_UINT("source", notice.source);
        NOTIFY_UINT("interactionFlags", notice.flags);
        NOTIFY_UINT("eventIndex", notice.event_index);
        switch (notice.reason) {
        case CUI_BRIDGE_DATA_TABLE_SELECTION_V1:
            NOTIFY_UINT("previousRowKey", notice.value.selection.previous_row);
            NOTIFY_UINT("rowKey", notice.value.selection.row);
            NOTIFY_UINT("previousColumn", notice.value.selection.previous_column);
            NOTIFY_UINT("column", notice.value.selection.column);
            NOTIFY_UINT("mode", notice.value.selection.mode);
            break;
        case CUI_BRIDGE_DATA_TABLE_SORT_V1:
            NOTIFY_UINT("previousColumn", notice.value.sort.previous_column);
            NOTIFY_UINT("column", notice.value.sort.column);
            NOTIFY_UINT("previousDirection", notice.value.sort.previous_direction);
            NOTIFY_UINT("direction", notice.value.sort.direction);
            break;
        default: /* validated cell activation or context request */
            NOTIFY_UINT("rowKey", notice.value.target.row);
            NOTIFY_UINT("column", notice.value.target.column);
            NOTIFY_UINT("area", notice.value.target.area);
            break;
        }
    }
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY) {
        const cui_bridge_data_table_geometry_v1 notice = event->payload.data_table_geometry;
        NOTIFY_UINT("reason", notice.reason);
        NOTIFY_UINT("column", notice.column);
        NOTIFY_UINT("source", notice.source);
        NOTIFY_UINT("geometryFlags", notice.flags);
        NOTIFY_UINT("eventIndex", notice.event_index);
        if (notice.reason == CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1) {
            if (napi_create_double(env, notice.value.resize.previous_width, &x) != napi_ok ||
                napi_set_named_property(env, result, "previousWidth", x) != napi_ok ||
                napi_create_double(env, notice.value.resize.width, &x) != napi_ok ||
                napi_set_named_property(env, result, "width", x) != napi_ok)
                return NULL;
        } else {
            NOTIFY_UINT("previousIndex", notice.value.move.previous_index);
            NOTIFY_UINT("index", notice.value.move.index);
        }
    }
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET) {
        const cui_bridge_data_table_set_notice_v1 notice = event->payload.data_table_set;
        NOTIFY_UINT("previousRowKey", notice.previous_row);
        NOTIFY_UINT("rowKey", notice.row);
        NOTIFY_UINT("previousColumn", notice.previous_column);
        NOTIFY_UINT("column", notice.column);
        NOTIFY_UINT("mode", notice.mode);
        NOTIFY_UINT("source", notice.source);
        NOTIFY_UINT("selectionSetFlags", notice.flags);
        NOTIFY_UINT("eventIndex", notice.event_index);
    }
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER) {
        const cui_bridge_data_table_row_header_notice_v1 notice =
            event->payload.data_table_row_header;
        NOTIFY_UINT("reason", notice.reason);
        NOTIFY_UINT("rowKey", notice.row);
        NOTIFY_UINT("source", notice.source);
        NOTIFY_UINT("rowHeaderFlags", notice.flags);
        NOTIFY_UINT("eventIndex", notice.event_index);
    }
    NOTIFY_UINT("payloadKind", event->payload_kind);
    NOTIFY_UINT("type", event->legacy.type);
    NOTIFY_UINT("slot", event->node.slot);
    NOTIFY_UINT("generation", event->node.generation);
    NOTIFY_UINT("nodeKind", event->node_kind);
    NOTIFY_UINT("checkedRaw", event->legacy.checked);
    NOTIFY_UINT("selectedSlot", event->legacy.selected.slot);
    NOTIFY_UINT("selectedGeneration", event->legacy.selected.generation);
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_TABLE) {
        NOTIFY_UINT("reason", event->payload.table.reason);
        NOTIFY_UINT("row", event->payload.table.row);
        NOTIFY_UINT("column", event->payload.table.column);
        NOTIFY_UINT("sortColumn", event->payload.table.sort_column);
        NOTIFY_UINT("sortDirection", event->payload.table.sort_direction);
    }
    if (event->payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE) {
        NOTIFY_UINT("result", event->payload.surface_result);
    }
#undef NOTIFY_UINT
    x = notification_frame(env, event->frame_sequence);
    if (!x || napi_set_named_property(env, result, "frame", x) != napi_ok ||
        napi_get_boolean(env, (event->flags & CUI_BRIDGE_NOTIFY_HAS_FRAME) != 0, &x) != napi_ok ||
        napi_set_named_property(env, result, "hasFrame", x) != napi_ok ||
        napi_get_boolean(env, event->payload.boolean_value != 0, &x) != napi_ok ||
        napi_set_named_property(env, result, "booleanValue", x) != napi_ok ||
        napi_create_double(env, event->legacy.value, &x) != napi_ok ||
        napi_set_named_property(env, result, "value", x) != napi_ok ||
        napi_create_string_utf8(env, text, event->text_length, &x) != napi_ok ||
        napi_set_named_property(env, result, "text", x) != napi_ok)
        return NULL;
    return result;
}
typedef cui_bridge_status (*notification_poll_fn)(cui_bridge_app *, uint32_t,
                                                  cui_bridge_notification_v1 *, char *, uint32_t,
                                                  uint32_t *);

static const char *notification_api_v1(notification_poll_fn *poll) {
    uint32_t (*size)(void) = NULL, (*versions)(void) = NULL;
    if (!optional_bridge_symbol(&size, sizeof size, "cui_bridge_notification_v1_size") ||
        !optional_bridge_symbol(&versions, sizeof versions, "cui_bridge_notification_versions") ||
        !optional_bridge_symbol(poll, sizeof *poll, "cui_bridge_poll_notification_v1"))
        return "V1 notification symbols unavailable";
    if (!(versions() & 1u) || size() != sizeof(cui_bridge_notification_v1))
        return "V1 notification capability/layout mismatch";
    return NULL;
}

static napi_value poll_notification_v1(napi_env env, napi_callback_info info) {
    napi_value args_value[1];
    js_app *app;
    if (!args(env, info, 1, args_value) || !app_arg(env, args_value[0], &app))
        return NULL;
    notification_poll_fn poll_query;
    const char *error = notification_api_v1(&poll_query);
    if (error)
        return fail(env, error);
    uint32_t capacity = 4097, required = 0;
    char *text = malloc(capacity);
    if (!text)
        return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
    cui_bridge_notification_v1 event;
    cui_bridge_status code =
        poll_query(app->bridge, sizeof event, &event, text, capacity, &required);
    if (code == CUI_BRIDGE_CAPACITY) {
        if (required <= capacity || required > 1024u * 1024u) {
            free(text);
            return fail(env, "V1 notification payload exceeds limit or invalid capacity retry");
        }
        capacity = required;
        char *larger = realloc(text, capacity);
        if (!larger) {
            free(text);
            return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
        }
        text = larger;
        code = poll_query(app->bridge, sizeof event, &event, text, capacity, &required);
        if (code == CUI_BRIDGE_CAPACITY) {
            free(text);
            return fail(env, "invalid repeated V1 notification capacity response");
        }
    }
    if (code == CUI_BRIDGE_EMPTY || code == CUI_BRIDGE_CLOSED) {
        free(text);
        return undefined(env);
    }
    if (code != CUI_BRIDGE_OK) {
        free(text);
        return status(env, code);
    }
    if (event.schema_version != 1 || event.struct_size != sizeof event ||
        event.text_length >= capacity) {
        free(text);
        return fail(env, "invalid V1 notification output");
    }
    napi_value result = notification_object(env, &event, text);
    free(text);
    return result;
}
/* Strict UTF-8: Node's string constructor otherwise replaces malformed bytes. */
static bool strict_utf8(const char *text, uint32_t length) {
    uint32_t i = 0;
    while (i < length) {
        unsigned char c = (unsigned char)text[i++];
        if (c < 0x80u)
            continue;
        uint32_t value, count, minimum;
        if (c >= 0xc2u && c <= 0xdfu) {
            value = c & 31u;
            count = 1;
            minimum = 0x80u;
        } else if (c >= 0xe0u && c <= 0xefu) {
            value = c & 15u;
            count = 2;
            minimum = 0x800u;
        } else if (c >= 0xf0u && c <= 0xf4u) {
            value = c & 7u;
            count = 3;
            minimum = 0x10000u;
        } else
            return false;
        if (count > length - i)
            return false;
        while (count--) {
            c = (unsigned char)text[i++];
            if ((c & 0xc0u) != 0x80u)
                return false;
            value = (value << 6) | (c & 63u);
        }
        if (value < minimum || value > 0x10ffffu || (value >= 0xd800u && value <= 0xdfffu))
            return false;
    }
    return true;
}
typedef cui_bridge_status (*value_notification_poll_fn)(cui_bridge_app *, uint32_t, uint32_t,
                                                        cui_bridge_notification_v1 *, char *,
                                                        uint32_t, uint32_t *);

static const char *value_notification_api(value_notification_poll_fn *poll, uint32_t *categories) {
    uint32_t (*size)(void) = NULL, (*versions)(void) = NULL, (*payloads)(void) = NULL;
    if (!optional_bridge_symbol(&size, sizeof size, "cui_bridge_notification_v1_size") ||
        !optional_bridge_symbol(&versions, sizeof versions, "cui_bridge_notification_versions") ||
        !optional_bridge_symbol(&payloads, sizeof payloads,
                                "cui_bridge_notification_value_payloads_v1") ||
        !optional_bridge_symbol(poll, sizeof *poll, "cui_bridge_poll_value_notification_v1"))
        return "V1 notification symbols unavailable";
    if (!(versions() & 1u) || size() != sizeof(cui_bridge_notification_v1))
        return "V1 notification capability/layout mismatch";
    *categories = payloads();
    return NULL;
}

static bool attachment_actions_supported(void) {
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t) = NULL;
    value_notification_poll_fn poll;
    uint32_t categories;
    return optional_bridge_symbol(&set, sizeof set, "cui_bridge_attachment_set_actions_v1") &&
           !value_notification_api(&poll, &categories) &&
           (categories & CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1);
}

typedef cui_bridge_status (*tree_row_activation_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);

static tree_row_activation_fn tree_row_activation_symbol(void) {
    tree_row_activation_fn set = NULL;
    value_notification_poll_fn poll;
    uint32_t categories;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_tree_set_row_activation_v1") ||
        value_notification_api(&poll, &categories) ||
        !(categories & CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1))
        return NULL;
    return set;
}

typedef cui_bridge_status (*input_submit_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);

static input_submit_fn input_submit_symbol(void) {
    input_submit_fn set = NULL;
    value_notification_poll_fn poll;
    uint32_t categories;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_input_set_submit_notifications_v1") ||
        value_notification_api(&poll, &categories) ||
        !(categories & CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1))
        return NULL;
    return set;
}

static napi_value supports_input_submit(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    return napi_get_boolean(env, input_submit_symbol() != NULL, &result) == napi_ok ? result : NULL;
}

static napi_value set_input_submit(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool enabled;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, "expected a Boolean Submit setting");
    input_submit_fn set = input_submit_symbol();
    if (!set)
        return fail(env, "Input submit notifications unavailable in this bridge");
    const cui_bridge_status code = set(app->bridge, node->node, enabled ? 1u : 0u);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value supports_tree_row_activation(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    bool supported = tree_row_activation_symbol() != NULL;
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}

static napi_value set_tree_row_activation(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool enabled;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, "row_activation requires boolean");
    tree_row_activation_fn set = tree_row_activation_symbol();
    if (!set)
        return fail(env, "Tree row activation unavailable");
    return status(env, set(app->bridge, node->node, enabled ? 1u : 0u));
}

static napi_value value_notification_category_supported(napi_env env, napi_callback_info info,
                                                        uint32_t category) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    value_notification_poll_fn poll;
    uint32_t categories;
    bool supported = !value_notification_api(&poll, &categories) && (categories & category);
    return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
}

static napi_value dialog_action_notifications(napi_env env, napi_callback_info info) {
    return value_notification_category_supported(env, info, CUI_BRIDGE_VALUE_DIALOG_ACTION_V1);
}

static napi_value dialog_close_notifications(napi_env env, napi_callback_info info) {
    return value_notification_category_supported(env, info, CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1);
}

static napi_value combobox_notifications(napi_env env, napi_callback_info info) {
    return value_notification_category_supported(env, info, CUI_BRIDGE_VALUE_COMBOBOX_V1);
}
static napi_value menu_command_notifications(napi_env env, napi_callback_info info) {
    return value_notification_category_supported(env, info, CUI_BRIDGE_VALUE_MENU_COMMAND_V1);
}
static napi_value attachment_actions(napi_env env, napi_callback_info info) {
    napi_value v[3], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    size_t count = 3;
    if (napi_get_cb_info(env, info, &count, v, NULL, NULL) != napi_ok)
        return NULL;
    if (count == 1)
        return napi_get_boolean(env, attachment_actions_supported(), &result) == napi_ok ? result
                                                                                         : NULL;
    if (!attachment_actions_supported())
        return fail(env, "Attachment actions unavailable");
    js_node *node;
    uint32_t mask;
    if (count != 3 || !node_arg(env, v[1], app, &node) || !uint_arg(env, v[2], &mask))
        return NULL;
    if (mask & ~(CUI_BRIDGE_ATTACHMENT_OPEN_V1 | CUI_BRIDGE_ATTACHMENT_REMOVE_V1 |
                 CUI_BRIDGE_ATTACHMENT_RETRY_V1))
        return fail(env, "invalid Attachment action mask");
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t) = NULL;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_attachment_set_actions_v1"))
        return fail(env, "Attachment actions unavailable");
    cui_bridge_status code = set(app->bridge, node->node, mask);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static bool valid_action_evidence(uint32_t source, uint32_t flags, uint32_t event_index) {
    bool known_source = source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 ||
                        source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 ||
                        source == CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
    return !(flags & ~(CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1)) &&
           ((flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1)
                ? known_source
                : source == CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1) &&
           ((flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1) || event_index == 0);
}

static bool valid_picker_date(cui_bridge_date date) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (date.year < 1 || date.year > 9999 || date.month < 1 || date.month > 12 || date.day < 1)
        return false;
    bool leap = date.year % 4 == 0 && (date.year % 100 != 0 || date.year % 400 == 0);
    return date.day <= days[date.month - 1] + (date.month == 2 && leap);
}

static const char *command_notification_error(const cui_bridge_notification_v1 *event) {
    cui_bridge_command_notice_v1 notice = event->payload.command;
    cui_bridge_node related = notice.related, selected = event->legacy.selected;
    bool activate = notice.reason == CUI_BRIDGE_COMMAND_ACTIVATE_V1;
    bool programmatic = notice.source == CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1;
    bool evidence_ok = programmatic
                           ? !activate && notice.flags == CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 &&
                                 !notice.event_index
                           : valid_action_evidence(notice.source, notice.flags, notice.event_index);
    if (notice.reason < CUI_BRIDGE_COMMAND_QUERY_V1 ||
        notice.reason > CUI_BRIDGE_COMMAND_ACTIVATE_V1 || !event->node.slot ||
        !event->node.generation || !event->frame_sequence || event->legacy.checked ||
        (!related.slot != !related.generation) || (!selected.slot != !selected.generation) ||
        (related.slot == event->node.slot && related.generation == event->node.generation) ||
        !evidence_ok)
        return "invalid Command notification";
    if (activate) {
        if (event->kind != CUI_BRIDGE_NOTIFY_ACTIVATE || event->node_kind != CUI_BRIDGE_ITEM ||
            !related.slot || event->text_length || selected.slot || event->legacy.value != 0)
            return "invalid Command activation notification";
    } else if (event->kind != CUI_BRIDGE_NOTIFY_CHANGE || event->node_kind != CUI_BRIDGE_COMMAND ||
               event->text_length > 4096 ||
               (notice.reason == CUI_BRIDGE_COMMAND_SELECTION_V1 &&
                (!related.slot || related.slot != selected.slot ||
                 related.generation != selected.generation || event->legacy.value != related.slot)))
        return "invalid Command change notification";
    return NULL;
}

static bool equal_node_handle(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static const char *tree_notification_error(const cui_bridge_notification_v1 *event) {
    cui_bridge_tree_notice_v1 notice = event->payload.tree;
    cui_bridge_node related = notice.related, selected = event->legacy.selected;
    if (event->kind != CUI_BRIDGE_NOTIFY_CHANGE || !event->node.slot || !event->node.generation ||
        !event->frame_sequence || event->text_length || (!related.slot != !related.generation) ||
        equal_node_handle(related, event->node) ||
        !valid_action_evidence(notice.source, notice.flags, notice.event_index))
        return "invalid Tree notification";
    if (notice.reason == CUI_BRIDGE_TREE_SELECTION_V1) {
        if (event->node_kind == CUI_BRIDGE_TREE && selected.slot && selected.generation &&
            !equal_node_handle(selected, related) && !equal_node_handle(selected, event->node) &&
            !event->legacy.checked && event->legacy.value == selected.slot)
            return NULL;
        return "invalid Tree selection notification";
    }
    if (notice.reason == CUI_BRIDGE_TREE_EXPANSION_V1) {
        if (event->node_kind == CUI_BRIDGE_ITEM && related.slot && !selected.slot &&
            !selected.generation && event->legacy.value == 0 && event->legacy.checked <= 1)
            return NULL;
        return "invalid Tree expansion notification";
    }
    return "invalid Tree notification reason";
}

enum { MATRIX_MAX_COLUMNS = 16 };

static const char *data_table_interaction_error(const cui_bridge_notification_v1 *event) {
    const cui_bridge_data_table_interaction_v1 notice = event->payload.data_table_interaction;
    if (event->node_kind != CUI_BRIDGE_DATA_TABLE || !event->node.slot || !event->node.generation ||
        !event->frame_sequence || event->text_length || event->legacy.checked ||
        event->legacy.value != 0 || event->legacy.selected.slot ||
        event->legacy.selected.generation || notice.reserved ||
        !valid_action_evidence(notice.source, notice.flags, notice.event_index))
        return "invalid DataTable interaction";
    switch (notice.reason) {
    case CUI_BRIDGE_DATA_TABLE_SELECTION_V1:
        if (event->kind == CUI_BRIDGE_NOTIFY_CHANGE && !notice.value.selection.reserved &&
            notice.value.selection.mode <= 2 &&
            notice.value.selection.previous_column <= MATRIX_MAX_COLUMNS &&
            notice.value.selection.column <= MATRIX_MAX_COLUMNS)
            return NULL;
        return "invalid DataTable selection";
    case CUI_BRIDGE_DATA_TABLE_SORT_V1:
        if (event->kind == CUI_BRIDGE_NOTIFY_CHANGE && notice.value.sort.column &&
            notice.value.sort.column <= MATRIX_MAX_COLUMNS &&
            notice.value.sort.previous_column <= MATRIX_MAX_COLUMNS &&
            notice.value.sort.previous_direction <= 2 && notice.value.sort.direction <= 2)
            return NULL;
        return "invalid DataTable sort";
    case CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1:
    case CUI_BRIDGE_DATA_TABLE_CONTEXT_V1: {
        const bool activate = notice.reason == CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1;
        const bool cell =
            notice.value.target.area == CUI_BRIDGE_DATA_TABLE_CELL_V1 && notice.value.target.row;
        const bool header = notice.value.target.area == CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1 &&
                            !notice.value.target.row;
        if (event->kind == (activate ? CUI_BRIDGE_NOTIFY_ACTIVATE : CUI_BRIDGE_NOTIFY_REQUEST) &&
            !notice.value.target.reserved && notice.value.target.column &&
            notice.value.target.column <= MATRIX_MAX_COLUMNS && (cell || (!activate && header)))
            return NULL;
        return "invalid DataTable target";
    }
    default:
        return "invalid DataTable interaction reason";
    }
}

static const char *data_table_geometry_error(const cui_bridge_notification_v1 *event) {
    const cui_bridge_data_table_geometry_v1 notice = event->payload.data_table_geometry;
    if (event->kind != CUI_BRIDGE_NOTIFY_CHANGE || event->node_kind != CUI_BRIDGE_DATA_TABLE ||
        !event->node.slot || !event->node.generation || !event->frame_sequence ||
        event->text_length || event->legacy.checked || event->legacy.value != 0 ||
        event->legacy.selected.slot || event->legacy.selected.generation || !notice.column ||
        notice.column > MATRIX_MAX_COLUMNS ||
        notice.source > CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 ||
        !valid_action_evidence(notice.source, notice.flags, notice.event_index))
        return "invalid DataTable column event";
    if (notice.reason == CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1) {
        float previous = notice.value.resize.previous_width, width = notice.value.resize.width;
        if (previous != width && previous >= 16 && previous <= 65536 && width >= 16 &&
            width <= 65536)
            return NULL;
    } else if (notice.reason == CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1) {
        uint32_t previous = notice.value.move.previous_index, index = notice.value.move.index;
        if (previous != index && previous < MATRIX_MAX_COLUMNS && index < MATRIX_MAX_COLUMNS)
            return NULL;
    }
    return "invalid DataTable column change";
}

static const char *data_table_row_header_error(const cui_bridge_notification_v1 *event) {
    const cui_bridge_data_table_row_header_notice_v1 notice = event->payload.data_table_row_header;
    bool activate = notice.reason == CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1;
    bool context = notice.reason == CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1;
    if ((!activate && !context) ||
        event->kind != (activate ? CUI_BRIDGE_NOTIFY_ACTIVATE : CUI_BRIDGE_NOTIFY_REQUEST) ||
        event->node_kind != CUI_BRIDGE_DATA_TABLE || !event->node.slot || !event->node.generation ||
        !event->frame_sequence || event->text_length || event->legacy.checked ||
        event->legacy.value != 0 || event->legacy.selected.slot ||
        event->legacy.selected.generation || !notice.row || notice.reserved ||
        (context && notice.source && notice.source != CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1) ||
        !valid_action_evidence(notice.source, notice.flags, notice.event_index))
        return "invalid DataTable row header notification";
    return NULL;
}

static const char *value_notification_error(const cui_bridge_notification_v1 *notification,
                                            const char *text, uint32_t capacity, uint32_t required,
                                            uint32_t enabled) {
    const cui_bridge_notification_v1 event = *notification;
    bool data_table_request = (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION ||
                               event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER) &&
                              event.kind == CUI_BRIDGE_NOTIFY_REQUEST;
    uint32_t legacy_type =
        event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND || data_table_request
            ? CUI_BRIDGE_EVENT_CHANGE
            : event.kind;
    if (event.schema_version != 1 || event.struct_size != sizeof event ||
        event.text_length >= capacity || text[event.text_length] != '\0' ||
        !strict_utf8(text, event.text_length) || required != event.text_length + 1u ||
        (event.flags & ~CUI_BRIDGE_NOTIFY_HAS_FRAME) ||
        ((event.flags & CUI_BRIDGE_NOTIFY_HAS_FRAME) != 0) != (event.frame_sequence != 0) ||
        event.kind < 1u || (event.kind > CUI_BRIDGE_NOTIFY_SUBMIT && !data_table_request) ||
        event.legacy.type != legacy_type ||
        ((event.kind == CUI_BRIDGE_NOTIFY_SUBMIT) !=
         (event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT)) ||
        event.legacy.node.slot != event.node.slot ||
        event.legacy.node.generation != event.node.generation ||
        event.legacy.frame_sequence != event.frame_sequence ||
        event.legacy.text_length != event.text_length ||
        event.payload_kind > CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER ||
        (((event.payload_kind >= CUI_BRIDGE_PAYLOAD_SCALAR &&
           event.payload_kind <= CUI_BRIDGE_PAYLOAD_SELECTION) ||
          event.payload_kind >= CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION) &&
         !(enabled & (1u << event.payload_kind))) ||
        (event.payload_kind == 0u && event.kind != 1u) ||
        (event.payload_kind >= 1u && event.payload_kind <= 5u && event.kind != 2u) ||
        (event.payload_kind == 6u && event.kind != 3u) ||
        (event.payload_kind == 1u && event.payload.boolean_value > 1u) ||
        (event.payload_kind == 2u && (!isfinite(event.payload.scalar_value) ||
                                      event.payload.scalar_value != event.legacy.value)) ||
        (event.payload_kind == 4u &&
         (event.payload.selected.slot != event.legacy.selected.slot ||
          event.payload.selected.generation != event.legacy.selected.generation ||
          (!event.payload.selected.slot != !event.payload.selected.generation))) ||
        (event.payload_kind == 5u && event.payload.table.reason != 1u &&
         event.payload.table.reason != 2u) ||
        (event.payload_kind == 6u &&
         (event.payload.surface_result < 1u || event.payload.surface_result > 3u)))
        return "invalid V1 notification output";
    if (event.payload_kind == CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION) {
        const cui_bridge_attachment_action_v1 a = event.payload.attachment_action;
        bool part_ok = a.part == CUI_BRIDGE_ATTACHMENT_ACTION_PART_UNKNOWN_V1 ||
                       (a.action == CUI_BRIDGE_ATTACHMENT_OPEN_V1 &&
                        a.part == CUI_BRIDGE_ATTACHMENT_ACTION_PART_CARD_V1) ||
                       (a.action == CUI_BRIDGE_ATTACHMENT_REMOVE_V1 &&
                        a.part == CUI_BRIDGE_ATTACHMENT_ACTION_PART_REMOVE_V1) ||
                       (a.action == CUI_BRIDGE_ATTACHMENT_RETRY_V1 &&
                        (a.part == CUI_BRIDGE_ATTACHMENT_ACTION_PART_MEDIA_RETRY_V1 ||
                         a.part == CUI_BRIDGE_ATTACHMENT_ACTION_PART_DESCRIPTION_RETRY_V1));
        if (event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE || event.node_kind != CUI_BRIDGE_ATTACHMENT ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            event.text_length || event.legacy.checked || event.legacy.selected.slot ||
            event.legacy.selected.generation ||
            (a.action != CUI_BRIDGE_ATTACHMENT_OPEN_V1 &&
             a.action != CUI_BRIDGE_ATTACHMENT_REMOVE_V1 &&
             a.action != CUI_BRIDGE_ATTACHMENT_RETRY_V1) ||
            event.legacy.value != a.action || !part_ok ||
            !valid_action_evidence(a.source, a.flags, a.event_index))
            return "invalid Attachment action evidence";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION) {
        const cui_bridge_dialog_action_notice_v1 a = event.payload.dialog_action;
        if (event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE || event.node_kind != CUI_BRIDGE_BUTTON ||
            !event.node.slot || !event.node.generation || !event.frame_sequence || !a.dialog.slot ||
            !a.dialog.generation ||
            (a.dialog.slot == event.node.slot && a.dialog.generation == event.node.generation) ||
            event.text_length || event.legacy.checked || event.legacy.value != 0 ||
            event.legacy.selected.slot || event.legacy.selected.generation ||
            a.role < CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1 ||
            a.role > CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1 ||
            !valid_action_evidence(a.source, a.flags, a.event_index))
            return "invalid Dialog action evidence";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE) {
        const cui_bridge_dialog_close_notice_v1 close = event.payload.dialog_close;
        if (event.kind != CUI_BRIDGE_NOTIFY_LIFECYCLE ||
            (event.node_kind != CUI_BRIDGE_DIALOG && event.node_kind != CUI_BRIDGE_ALERT_DIALOG) ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            event.text_length || event.legacy.checked || event.legacy.selected.slot ||
            event.legacy.selected.generation || close.result < CUI_BRIDGE_SURFACE_ACCEPTED ||
            close.result > CUI_BRIDGE_SURFACE_CLOSED || event.legacy.value != close.result ||
            close.cause < CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1 ||
            close.cause > CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1 ||
            (close.cause == CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1 && close.flags) ||
            !valid_action_evidence(close.source, close.flags, close.event_index))
            return "invalid Dialog close evidence";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX) {
        const cui_bridge_combobox_notice_v1 change = event.payload.combobox;
        if (event.kind != CUI_BRIDGE_NOTIFY_CHANGE || event.node_kind != CUI_BRIDGE_COMBOBOX ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            event.text_length > 4096 || event.legacy.checked ||
            event.legacy.value != change.selected.slot ||
            change.selected.slot != event.legacy.selected.slot ||
            change.selected.generation != event.legacy.selected.generation ||
            (!change.selected.slot != !change.selected.generation) ||
            (change.reason != CUI_BRIDGE_COMBOBOX_QUERY_V1 &&
             change.reason != CUI_BRIDGE_COMBOBOX_SELECTION_V1) ||
            (change.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1 && !change.selected.slot))
            return "invalid ComboBox change notification";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
        const cui_bridge_menu_command_notice_v1 command = event.payload.menu_command;
        if (event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE ||
            (event.node_kind != CUI_BRIDGE_MENU && event.node_kind != CUI_BRIDGE_DROPDOWN_BUTTON) ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            event.text_length || event.legacy.checked || !command.command.slot ||
            !command.command.generation || event.legacy.value != command.command.slot ||
            event.legacy.selected.slot != command.command.slot ||
            event.legacy.selected.generation != command.command.generation ||
            !valid_action_evidence(command.source, command.flags, command.event_index))
            return "invalid Menu command notification";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND) {
        return command_notification_error(&event);
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_TREE) {
        return tree_notification_error(&event);
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION) {
        cui_bridge_tree_activation_notice_v1 notice = event.payload.tree_activation;
        if (event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE || event.node_kind != CUI_BRIDGE_ITEM ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            !notice.tree.slot || !notice.tree.generation ||
            equal_node_handle(notice.tree, event.node) || event.text_length ||
            event.legacy.checked || event.legacy.value != 0 || event.legacy.selected.slot ||
            event.legacy.selected.generation ||
            !valid_action_evidence(notice.source, notice.flags, notice.event_index))
            return "invalid Tree activation notification";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT) {
        const cui_bridge_input_submit_notice_v1 submit = event.payload.input_submit;
        const uint32_t flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 |
                               CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 |
                               CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1;
        const uint32_t modifiers =
            CUI_BRIDGE_MOD_SHIFT | CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_ALT | CUI_BRIDGE_MOD_META;
        if ((event.node_kind != CUI_BRIDGE_INPUT && event.node_kind != CUI_BRIDGE_INPUT_GROUP) ||
            !event.node.slot || !event.node.generation || !event.frame_sequence ||
            event.legacy.checked || event.legacy.value != 0 || event.legacy.selected.slot ||
            event.legacy.selected.generation || event.text_length > 4096 ||
            (submit.flags & ~flags) || (submit.modifiers & ~modifiers) ||
            submit.source != ((submit.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1)
                                  ? CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1
                                  : 0u) ||
            (!(submit.flags & CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1) &&
             (submit.event_index || submit.modifiers)) ||
            (!(submit.flags & CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1) && event.text_length))
            return "invalid Input submit notification";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE) {
        const cui_bridge_disclosure_notice_v1 change = event.payload.disclosure;
        const bool standalone = equal_node_handle(change.owner, event.node);
        if (event.kind != CUI_BRIDGE_NOTIFY_CHANGE || !event.frame_sequence || !event.node.slot ||
            !event.node.generation || !change.owner.slot || !change.owner.generation ||
            event.text_length || event.legacy.selected.slot || event.legacy.selected.generation ||
            change.previous > 1 || change.expanded > 1 || event.legacy.checked != change.expanded ||
            event.node_kind != (standalone ? CUI_BRIDGE_COLLAPSIBLE : CUI_BRIDGE_ITEM) ||
            (!standalone && change.previous == change.expanded) ||
            !valid_action_evidence(change.source, change.flags, change.event_index))
            return "invalid disclosure change notification";
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION) {
        return data_table_interaction_error(&event);
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY) {
        return data_table_geometry_error(&event);
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER) {
        return data_table_row_header_error(&event);
    } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET) {
        return NULL; /* The collection reader validates the notice and both spans together. */
    } else if (event.payload_kind >= CUI_BRIDGE_PAYLOAD_DATE) {
        if (event.kind != CUI_BRIDGE_NOTIFY_CHANGE || !event.frame_sequence || !event.node.slot ||
            !event.node.generation || event.legacy.checked || event.legacy.selected.slot ||
            event.legacy.selected.generation)
            return "invalid picker notification identity";
        switch (event.payload_kind) {
        case CUI_BRIDGE_PAYLOAD_DATE: {
            cui_bridge_date date = event.payload.date;
            if ((event.node_kind != CUI_BRIDGE_CALENDAR &&
                 event.node_kind != CUI_BRIDGE_DATE_PICKER) ||
                !valid_picker_date(date) ||
                event.legacy.value != date.year * 10000 + date.month * 100 + date.day)
                return "invalid Date change notification";
            break;
        }
        case CUI_BRIDGE_PAYLOAD_TIME: {
            cui_bridge_time clock = event.payload.time;
            if (event.node_kind != CUI_BRIDGE_TIME_FIELD || clock.hour > 23 || clock.minute > 59 ||
                clock.second > 59)
                return "invalid Time change notification";
            break;
        }
        case CUI_BRIDGE_PAYLOAD_COLOR_RGBA:
            if (event.node_kind != CUI_BRIDGE_COLOR_PICKER ||
                event.legacy.value != event.payload.color_rgba)
                return "invalid Color change notification";
            break;
        }
    }
    return NULL;
}

static napi_value read_value_notification(napi_env env, js_app *app,
                                          value_notification_poll_fn poll_query, uint32_t enabled,
                                          bool grow_text) {
    uint32_t capacity = 4097, required = 0;
    char *text = malloc(capacity);
    if (!text)
        return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
    cui_bridge_notification_v1 event;
    cui_bridge_status code =
        poll_query(app->bridge, sizeof event, enabled, &event, text, capacity, &required);
    if (code == CUI_BRIDGE_CAPACITY && grow_text) {
        if (required <= capacity || required > 1024u * 1024u) {
            free(text);
            return fail(env, "V1 notification payload exceeds limit or invalid capacity retry");
        }
        capacity = required;
        char *larger = realloc(text, capacity);
        if (!larger) {
            free(text);
            return status(env, CUI_BRIDGE_OUT_OF_MEMORY);
        }
        text = larger;
        code = poll_query(app->bridge, sizeof event, enabled, &event, text, capacity, &required);
        if (code == CUI_BRIDGE_CAPACITY) {
            free(text);
            return fail(env, "invalid repeated V1 notification capacity response");
        }
    }
    if (code == CUI_BRIDGE_EMPTY || code == CUI_BRIDGE_CLOSED) {
        free(text);
        return undefined(env);
    }
    if (code != CUI_BRIDGE_OK) {
        free(text);
        return status(env, code);
    }
    const char *error = value_notification_error(&event, text, capacity, required, enabled);
    napi_value result = error ? fail(env, error) : notification_object(env, &event, text);
    free(text);
    return result;
}

static napi_value poll_component_values(napi_env env, napi_callback_info info, uint32_t category) {
    if (category == CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 && !attachment_actions_supported())
        return fail(env, "Attachment actions unavailable");
    napi_value args_value[1];
    js_app *app;
    if (!args(env, info, 1, args_value) || !app_arg(env, args_value[0], &app))
        return NULL;
    value_notification_poll_fn poll_query;
    uint32_t categories;
    const char *error = value_notification_api(&poll_query, &categories);
    if (error)
        return fail(env, error);
    uint32_t requested = CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 |
                         CUI_BRIDGE_VALUE_SELECTION_V1 | category;
    if (category == CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1)
        requested |= CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    uint32_t enabled = categories & requested;
    if (!enabled || (enabled & category) != category) {
        if (category == CUI_BRIDGE_VALUE_DIALOG_ACTION_V1)
            return fail(env, "Dialog action notifications unavailable");
        if (category == CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1)
            return fail(env, "Dialog close notifications unavailable");
        if (category == CUI_BRIDGE_VALUE_COMBOBOX_V1)
            return fail(env, "ComboBox notifications unavailable");
        if (category == CUI_BRIDGE_VALUE_MENU_COMMAND_V1)
            return fail(env, "Menu command notifications unavailable");
        return fail(env, "V1 value notification categories unavailable");
    }
    return read_value_notification(env, app, poll_query, enabled, true);
}
static napi_value poll_value_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, 0);
}
static napi_value poll_component_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1);
}
static napi_value poll_dialog_action_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, CUI_BRIDGE_VALUE_DIALOG_ACTION_V1);
}
static napi_value poll_dialog_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1);
}
static napi_value poll_combobox_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, CUI_BRIDGE_VALUE_COMBOBOX_V1);
}
static napi_value poll_menu_command_notification_v1(napi_env env, napi_callback_info info) {
    return poll_component_values(env, info, CUI_BRIDGE_VALUE_MENU_COMMAND_V1);
}
#ifdef CUI_NODE_NOTIFICATION_TESTS
/* Conversion-only fixture: roundtrip a uint64, without inventing UI evidence. */
static napi_value notification_frame_fixture(napi_env env, napi_callback_info info) {
    napi_value value[1];
    uint64_t frame;
    bool lossless;
    if (!args(env, info, 1, value) ||
        napi_get_value_bigint_uint64(env, value[0], &frame, &lossless) != napi_ok || !lossless)
        return fail(env, "expected uint64 BigInt");
    return notification_frame(env, frame);
}
#endif

static napi_value bounds(napi_env env, napi_callback_info info) {
    napi_value v[2], result, x;
    js_app *app;
    js_node *node;
    cui_bridge_rect rect;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_node_bounds(app->bridge, node->node, &rect);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
#define RECT_FIELD(name)                                                                           \
    if (napi_create_double(env, rect.name, &x) != napi_ok ||                                       \
        napi_set_named_property(env, result, #name, x) != napi_ok)                                 \
    return NULL
    RECT_FIELD(x);
    RECT_FIELD(y);
    RECT_FIELD(width);
    RECT_FIELD(height);
#undef RECT_FIELD
    return result;
}
static int array_count(napi_env env, napi_value value, uint32_t limit, uint32_t *count) {
    bool array = false;
    if (napi_is_array(env, value, &array) != napi_ok || !array ||
        napi_get_array_length(env, value, count) != napi_ok || *count > limit) {
        fail(env, "invalid model array length");
        return 0;
    }
    return 1;
}
typedef cui_bridge_status (*edit_shortcuts_setter)(cui_bridge_app *, cui_bridge_node,
                                                   const cui_bridge_key_chord_v1 *, uint32_t);

static edit_shortcuts_setter load_edit_shortcuts(void) {
    edit_shortcuts_setter setter = NULL;
    return optional_bridge_symbol(&setter, sizeof setter, "cui_bridge_set_suppressed_edit_keys_v1")
               ? setter
               : NULL;
}

static napi_value supports_edit_shortcuts(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    return napi_get_boolean(env, load_edit_shortcuts() != NULL, &result) == napi_ok ? result : NULL;
}

static napi_value set_suppressed_edit_keys(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t count;
    cui_bridge_key_chord_v1 chords[CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1];
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !array_count(env, v[2], CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1, &count))
        return NULL;
    edit_shortcuts_setter setter = load_edit_shortcuts();
    if (!setter)
        return fail(env, "Editing shortcuts require cui_bridge_set_suppressed_edit_keys_v1");
    for (uint32_t i = 0; i < count; i++) {
        napi_value pair, key, modifiers;
        uint32_t length;
        if (napi_get_element(env, v[2], i, &pair) != napi_ok || !array_count(env, pair, 2, &length))
            return NULL;
        if (length != 2)
            return fail(env, "expected a key and modifier pair");
        if (napi_get_element(env, pair, 0, &key) != napi_ok ||
            napi_get_element(env, pair, 1, &modifiers) != napi_ok ||
            !uint_arg(env, key, &chords[i].key) || !uint_arg(env, modifiers, &chords[i].modifiers))
            return NULL;
    }
    cui_bridge_status code = setter(app->bridge, node->node, count ? chords : NULL, count);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value set_chart(napi_env env, napi_callback_info info) {
    napi_value v[3], pair, a, b;
    js_app *app;
    js_node *node;
    uint32_t count = 0, len = 0;
    cui_bridge_chart_datum data[64] = {{0}};
    char *labels[64] = {0};
    cui_bridge_status code = CUI_BRIDGE_OK;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !array_count(env, v[2], 64, &count))
        return NULL;
    for (uint32_t i = 0; i < count; i++) {
        if (napi_get_element(env, v[2], i, &pair) != napi_ok || !array_count(env, pair, 2, &len) ||
            len != 2 || napi_get_element(env, pair, 0, &a) != napi_ok ||
            napi_get_element(env, pair, 1, &b) != napi_ok) {
            fail(env, "expected [label,value]");
            goto cleanup;
        }
        if (!string_arg(env, a, &labels[i]) || !number_arg(env, b, &data[i].value))
            goto cleanup;
        data[i].label_utf8 = labels[i];
    }
    code = cui_bridge_chart_set_data(app->bridge, node->node, data, count);
cleanup:
    for (uint32_t i = 0; i < count; i++)
        free(labels[i]);
    bool pending = false;
    napi_is_exception_pending(env, &pending);
    if (pending)
        return NULL;
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value chart_kind(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t kind;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &kind))
        return NULL;
    cui_bridge_status code = cui_bridge_chart_set_kind(app->bridge, node->node, kind);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_chart(napi_env env, napi_callback_info info) {
    napi_value v[3], result, a, b;
    js_app *app;
    js_node *node;
    uint32_t index, required;
    double value;
    char label[4097];
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &index))
        return NULL;
    cui_bridge_status code = cui_bridge_chart_get_datum(app->bridge, node->node, index, label,
                                                        sizeof label, &required, &value);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_array_with_length(env, 2, &result) != napi_ok ||
        napi_create_string_utf8(env, label, NAPI_AUTO_LENGTH, &a) != napi_ok ||
        napi_create_double(env, value, &b) != napi_ok ||
        napi_set_element(env, result, 0, a) != napi_ok ||
        napi_set_element(env, result, 1, b) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_plot(napi_env env, napi_callback_info info) {
    napi_value v[3], pair, a, b;
    js_app *app;
    js_node *node;
    uint32_t count, len;
    cui_bridge_plot_point points[256];
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !array_count(env, v[2], 256, &count))
        return NULL;
    for (uint32_t i = 0; i < count; i++) {
        if (napi_get_element(env, v[2], i, &pair) != napi_ok || !array_count(env, pair, 2, &len) ||
            len != 2 || napi_get_element(env, pair, 0, &a) != napi_ok ||
            napi_get_element(env, pair, 1, &b) != napi_ok)
            return fail(env, "expected [x,y]");
        if (!number_arg(env, a, &points[i].x) || !number_arg(env, b, &points[i].y))
            return NULL;
    }
    cui_bridge_status code = cui_bridge_plot_set_points(app->bridge, node->node, points, count);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_plot(napi_env env, napi_callback_info info) {
    napi_value v[3], result, a, b;
    js_app *app;
    js_node *node;
    uint32_t index;
    cui_bridge_plot_point point;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &index))
        return NULL;
    cui_bridge_status code = cui_bridge_plot_get_point(app->bridge, node->node, index, &point);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_array_with_length(env, 2, &result) != napi_ok ||
        napi_create_double(env, point.x, &a) != napi_ok ||
        napi_create_double(env, point.y, &b) != napi_ok ||
        napi_set_element(env, result, 0, a) != napi_ok ||
        napi_set_element(env, result, 1, b) != napi_ok)
        return NULL;
    return result;
}
typedef cui_bridge_status (*responsive_notifications_fn)(cui_bridge_app *, uint32_t);
static responsive_notifications_fn responsive_notifications_symbol(void) {
    responsive_notifications_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_responsive_notifications_v1");
    return set;
}
static napi_value supports_responsive_notifications(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, responsive_notifications_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_responsive_notifications(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    bool enabled;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app))
        return NULL;
    if (napi_get_value_bool(env, v[1], &enabled) != napi_ok)
        return fail(env, "enabled must be boolean");
    responsive_notifications_fn set = responsive_notifications_symbol();
    if (!set)
        return fail(env, "responsive notifications unavailable in this bridge");
    cui_bridge_status code = set(app->bridge, enabled ? 1u : 0u);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*stepper_fill_fn)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t,
                                             float, float);
static stepper_fill_fn stepper_fill_symbol(void) {
    stepper_fill_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_stepper_fill");
    return set;
}
static napi_value supports_stepper_fill(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, stepper_fill_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_stepper_fill(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t vertical, density;
    double width, height;
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &vertical) || !uint_arg(env, v[3], &density) ||
        !number_arg(env, v[4], &width) || !number_arg(env, v[5], &height))
        return NULL;
    if (vertical > 1 || density > 3 || width < 0 || width > 4096 || height < 0 || height > 4096)
        return fail(env, "invalid Stepper Fill configuration");
    stepper_fill_fn set = stepper_fill_symbol();
    if (!set)
        return fail(env, "Stepper Fill requires cui_bridge_set_stepper_fill");
    cui_bridge_status code =
        set(app->bridge, node->node, vertical, density, (float)width, (float)height);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static stepper_fill_fn stepper_wrapped_fill_symbol(void) {
    stepper_fill_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_stepper_wrapped_fill_v1");
    return set;
}
static napi_value supports_stepper_wrapped_fill(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, stepper_wrapped_fill_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_stepper_wrapped_fill(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t vertical, density;
    double width, height;
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &vertical) || !uint_arg(env, v[3], &density) ||
        !number_arg(env, v[4], &width) || !number_arg(env, v[5], &height))
        return NULL;
    if (vertical > 1 || density > 3 || width < 0 || width > 4096 || height < 0 || height > 4096)
        return fail(env, "invalid Stepper wrapped Fill configuration");
    stepper_fill_fn set = stepper_wrapped_fill_symbol();
    if (!set)
        return fail(env, "Stepper wrapped Fill requires cui_bridge_set_stepper_wrapped_fill_v1");
    cui_bridge_status code =
        set(app->bridge, node->node, vertical, density, (float)width, (float)height);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static stepper_fill_fn stepper_centered_fill_symbol(void) {
    stepper_fill_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_stepper_centered_fill_v1");
    return set;
}
static napi_value supports_stepper_centered_fill(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, stepper_centered_fill_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_stepper_centered_fill(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t vertical, density;
    double width, height;
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &vertical) || !uint_arg(env, v[3], &density) ||
        !number_arg(env, v[4], &width) || !number_arg(env, v[5], &height))
        return NULL;
    if (vertical > 1 || density > 3 || width < 0 || width > 4096 || height < 0 || height > 4096)
        return fail(env, "invalid Stepper centered Fill configuration");
    stepper_fill_fn set = stepper_centered_fill_symbol();
    if (!set)
        return fail(env, "Stepper centered Fill requires cui_bridge_set_stepper_centered_fill_v1");
    cui_bridge_status code =
        set(app->bridge, node->node, vertical, density, (float)width, (float)height);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*bridge_flag_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);

static bridge_flag_fn bridge_flag_symbol(const char *name) {
    bridge_flag_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, name);
    return set;
}

static const char radio_motion_symbol[] = "cui_bridge_radio_set_motion_v1";
static const char radio_item_content_symbol[] = "cui_bridge_radio_item_set_content_v1";

static napi_value supports_bridge_flag(napi_env env, const char *name) {
    napi_value result;
    if (napi_get_boolean(env, bridge_flag_symbol(name) != NULL, &result) != napi_ok)
        return NULL;
    return result;
}

static napi_value set_bridge_flag(napi_env env, napi_callback_info info, const char *name,
                                  const char *invalid, const char *unavailable) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool enabled;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, invalid);
    bridge_flag_fn set = bridge_flag_symbol(name);
    if (!set)
        return fail(env, unavailable);
    cui_bridge_status code = set(app->bridge, node->node, enabled ? 1u : 0u);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*carousel_control_sizes_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                                       uint32_t);
static carousel_control_sizes_fn carousel_control_sizes_symbol(void) {
    carousel_control_sizes_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_carousel_control_sizes_v1");
    return set;
}
static napi_value supports_carousel_control_sizes(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, carousel_control_sizes_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_carousel_control_sizes(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t arrows, pagination;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &arrows) || !uint_arg(env, v[3], &pagination))
        return NULL;
    if (arrows > 14 || pagination > 14)
        return fail(env, "invalid Carousel control size");
    carousel_control_sizes_fn set = carousel_control_sizes_symbol();
    if (!set)
        return fail(env,
                    "Carousel control sizes requires cui_bridge_set_carousel_control_sizes_v1");
    cui_bridge_status code = set(app->bridge, node->node, arrows, pagination);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value supports_carousel_controls(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, "cui_bridge_set_carousel_controls_v1");
}
static napi_value set_carousel_controls(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t mask;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &mask))
        return NULL;
    if (mask > 3)
        return fail(env, "invalid Carousel controls mask");
    bridge_flag_fn set = bridge_flag_symbol("cui_bridge_set_carousel_controls_v1");
    if (!set)
        return fail(env, "Carousel controls requires cui_bridge_set_carousel_controls_v1");
    cui_bridge_status code = set(app->bridge, node->node, mask);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value supports_carousel_looping(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, "cui_bridge_set_carousel_looping_v1");
}
static napi_value set_carousel_looping(napi_env env, napi_callback_info info) {
    return set_bridge_flag(env, info, "cui_bridge_set_carousel_looping_v1",
                           "enabled must be a boolean",
                           "Carousel looping requires cui_bridge_set_carousel_looping_v1");
}

typedef cui_bridge_status (*carousel_axis_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
static carousel_axis_fn carousel_axis_symbol(void) {
    carousel_axis_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_carousel_axis_v1");
    return set;
}
static napi_value supports_carousel_axis(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, carousel_axis_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_carousel_axis(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    double axis;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &axis))
        return NULL;
    if (axis != 0 && axis != 1)
        return fail(env, "axis must be 0 or 1");
    carousel_axis_fn set = carousel_axis_symbol();
    if (!set)
        return fail(env, "Carousel axis requires cui_bridge_set_carousel_axis_v1");
    cui_bridge_status code = set(app->bridge, node->node, (uint32_t)axis);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value supports_carousel_fit(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, "cui_bridge_set_carousel_slide_fit_v1");
}
static napi_value set_carousel_fit(napi_env env, napi_callback_info info) {
    return set_bridge_flag(env, info, "cui_bridge_set_carousel_slide_fit_v1",
                           "enabled must be a boolean",
                           "Carousel fit requires cui_bridge_set_carousel_slide_fit_v1");
}

typedef cui_bridge_status (*carousel_basis_fn)(cui_bridge_app *, cui_bridge_node, float);
static carousel_basis_fn carousel_basis_symbol(void) {
    carousel_basis_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_carousel_slide_basis_v1");
    return set;
}
static napi_value supports_carousel_basis(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, carousel_basis_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value set_carousel_basis(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    double basis;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &basis))
        return NULL;
    if (basis < 0 || basis > 1)
        return fail(env, "fraction must be in [0, 1]");
    carousel_basis_fn set = carousel_basis_symbol();
    if (!set)
        return fail(env, "Carousel basis requires cui_bridge_set_carousel_slide_basis_v1");
    cui_bridge_status code = set(app->bridge, node->node, (float)basis);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value supports_radio_motion(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, radio_motion_symbol);
}

static napi_value set_radio_motion(napi_env env, napi_callback_info info) {
    return set_bridge_flag(env, info, radio_motion_symbol, "Radio motion requires a boolean",
                           "Radio motion requires cui_bridge_radio_set_motion_v1");
}

static napi_value supports_radio_item_content(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, radio_item_content_symbol);
}

static napi_value set_radio_item_content(napi_env env, napi_callback_info info) {
    return set_bridge_flag(env, info, radio_item_content_symbol,
                           "Radio decoration requires a boolean",
                           "Radio decoration requires cui_bridge_radio_item_set_content_v1");
}

typedef cui_bridge_status (*radio_tab_index_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                                int32_t);

static radio_tab_index_fn radio_tab_index_symbol(void) {
    radio_tab_index_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_radio_set_tab_index_v1");
    return set;
}

static napi_value supports_radio_tab_index(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, radio_tab_index_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}

static napi_value set_radio_tab_index(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    bool enabled;
    double index;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok ||
        napi_get_value_double(env, v[3], &index) != napi_ok || !isfinite(index) ||
        index < INT32_MIN || index > INT32_MAX || trunc(index) != index)
        return fail(env, "Radio tab index requires a boolean and a signed 32-bit integer");
    radio_tab_index_fn set = radio_tab_index_symbol();
    if (!set)
        return fail(env, "Radio tab order requires cui_bridge_radio_set_tab_index_v1");
    cui_bridge_status code = set(app->bridge, node->node, enabled ? 1u : 0u, (int32_t)index);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*kbd_style_fn)(cui_bridge_app *, cui_bridge_node,
                                          const cui_bridge_kbd_style_v1 *);
static napi_value supports_kbd_style(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, "cui_bridge_set_kbd_style_v1");
}
static napi_value set_kbd_style(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    kbd_style_fn set = NULL;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_kbd_style_v1"))
        return fail(env, "Kbd style requires cui_bridge_set_kbd_style_v1");
    napi_valuetype type;
    if (napi_typeof(env, v[2], &type) != napi_ok)
        return NULL;
    cui_bridge_kbd_style_v1 wire;
    const cui_bridge_kbd_style_v1 *style = NULL;
    if (type != napi_null) {
        bool is_buffer = false;
        void *bytes = NULL;
        size_t size = 0;
        if (napi_is_buffer(env, v[2], &is_buffer) != napi_ok || !is_buffer ||
            napi_get_buffer_info(env, v[2], &bytes, &size) != napi_ok || size != sizeof wire)
            return fail(env, "Kbd style requires a 144-byte wire buffer or null");
        /* JS serializes little endian; convert each four-byte wire scalar. */
        for (size_t i = 0; i < sizeof wire; i += 4) {
            const unsigned char *b = (const unsigned char *)bytes + i;
            uint32_t word =
                (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
            memcpy((unsigned char *)&wire + i, &word, sizeof word);
        }
        style = &wire;
    }
    cui_bridge_status code = set(app->bridge, node->node, style);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*kbd_stroke_fn)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t,
                                           const char *, size_t, const char *, size_t);
static kbd_stroke_fn kbd_stroke_symbol(void) {
    kbd_stroke_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_set_kbd_stroke_v1");
    return set;
}
static napi_value supports_kbd_stroke(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    return napi_get_boolean(env, kbd_stroke_symbol() != NULL, &result) == napi_ok ? result : NULL;
}
static napi_value set_kbd_stroke(napi_env env, napi_callback_info info) {
    napi_value v[6];
    js_app *app;
    js_node *node;
    uint32_t modifiers, flags;
    char *key = NULL, *name = NULL;
    if (!args(env, info, 6, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &modifiers) || !uint_arg(env, v[3], &flags))
        return NULL;
    kbd_stroke_fn set = kbd_stroke_symbol();
    if (!set)
        return fail(env, "Typed Kbd requires cui_bridge_set_kbd_stroke_v1");
    if (!string_arg(env, v[4], &key))
        return NULL;
    if (!string_arg(env, v[5], &name)) {
        free(key);
        return NULL;
    }
    cui_bridge_status code =
        set(app->bridge, node->node, modifiers, flags, key, strlen(key), name, strlen(name));
    free(key);
    free(name);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*radio_tooltip_fn)(cui_bridge_app *, cui_bridge_node, const char *,
                                              uint32_t);

static radio_tooltip_fn radio_tooltip_symbol(void) {
    radio_tooltip_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_radio_set_tooltip_v1");
    return set;
}

static napi_value supports_radio_tooltip(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    if (napi_get_boolean(env, radio_tooltip_symbol() != NULL, &result) != napi_ok)
        return NULL;
    return result;
}

static napi_value set_radio_tooltip(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t delay_ms;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[3], &delay_ms))
        return NULL;
    radio_tooltip_fn set = radio_tooltip_symbol();
    if (!set)
        return fail(env, "Radio tooltips require cui_bridge_radio_set_tooltip_v1");
    char *text;
    if (!string_arg(env, v[2], &text))
        return NULL;
    cui_bridge_status code = set(app->bridge, node->node, text, delay_ms);
    free(text);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*button_paint_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                             const cui_bridge_button_paint_v1 *);
static button_paint_fn button_paint_symbol(void) {
    button_paint_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_button_set_paint_v1");
    return set;
}
static napi_value supports_button_paint(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    return napi_get_boolean(env, button_paint_symbol() != NULL, &result) == napi_ok ? result : NULL;
}
static napi_value set_button_paint(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t phase;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &phase))
        return NULL;
    button_paint_fn set = button_paint_symbol();
    if (!set)
        return fail(env, "Button paint requires cui_bridge_button_set_paint_v1");
    napi_valuetype type;
    if (napi_typeof(env, v[3], &type) != napi_ok)
        return NULL;
    cui_bridge_button_paint_v1 paint;
    const cui_bridge_button_paint_v1 *value = NULL;
    if (type != napi_null) {
        bool buffer = false;
        void *data;
        size_t size;
        if (napi_is_buffer(env, v[3], &buffer) != napi_ok || !buffer ||
            napi_get_buffer_info(env, v[3], &data, &size) != napi_ok || size != sizeof paint)
            return fail(env, "Button paint requires an exact 248-byte buffer or null");
        memcpy(&paint, data, sizeof paint);
        value = &paint;
    }
    cui_bridge_status code = set(app->bridge, node->node, phase, value);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*radio_paint_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                            const cui_bridge_radio_paint_v1 *);
static radio_paint_fn radio_paint_symbol(void) {
    radio_paint_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_radio_set_paint_v1");
    return set;
}
static napi_value supports_radio_paint(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    return napi_get_boolean(env, radio_paint_symbol() != NULL, &result) == napi_ok ? result : NULL;
}
static napi_value set_radio_paint(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t layer;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &layer))
        return NULL;
    radio_paint_fn set = radio_paint_symbol();
    if (!set)
        return fail(env, "Radio paint requires cui_bridge_radio_set_paint_v1");
    napi_valuetype type;
    if (napi_typeof(env, v[3], &type) != napi_ok)
        return NULL;
    cui_bridge_radio_paint_v1 paint;
    const cui_bridge_radio_paint_v1 *value = NULL;
    if (type != napi_null) {
        bool buffer = false;
        void *data;
        size_t size;
        if (napi_is_buffer(env, v[3], &buffer) != napi_ok || !buffer ||
            napi_get_buffer_info(env, v[3], &data, &size) != napi_ok || size != sizeof paint)
            return fail(env, "Radio paint requires an exact 88-byte buffer or null");
        memcpy(&paint, data, sizeof paint);
        value = &paint;
    }
    cui_bridge_status code = set(app->bridge, node->node, layer, value);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

typedef cui_bridge_status (*data_table_set_keyed_fn)(cui_bridge_app *, cui_bridge_node,
                                                     const char *const *, uint32_t,
                                                     const char *const *, const uint32_t *,
                                                     uint32_t);

static data_table_set_keyed_fn data_table_set_keyed_symbol(void) {
    data_table_set_keyed_fn set = NULL;
    (void)optional_bridge_symbol(&set, sizeof set, "cui_bridge_data_table_set_keyed");
    return set;
}

static napi_value supports_keyed_data_table(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    return napi_get_boolean(env, data_table_set_keyed_symbol() != NULL, &result) == napi_ok ? result
                                                                                            : NULL;
}

enum {
    MATRIX_POSITIONAL,
    MATRIX_KEYED,
    MATRIX_CAPACITY,
    MATRIX_LEGACY_ROWS = 32,
    MATRIX_MAX_ROWS = 10000,
    MATRIX_STRING_BYTES = 129
};
typedef cui_bridge_status (*data_table_set_capacity_fn)(cui_bridge_app *, cui_bridge_node,
                                                        const char *const *, uint32_t,
                                                        const char *const *, const uint32_t *,
                                                        uint32_t, uint32_t);

static uint32_t data_table_capacity_limit(data_table_set_capacity_fn *set) {
    uint32_t (*query)(void) = NULL;
    if (!optional_bridge_symbol(&query, sizeof query,
                                "cui_bridge_data_table_max_row_capacity_v1") ||
        !optional_bridge_symbol(set, sizeof *set, "cui_bridge_data_table_set_keyed_capacity_v1"))
        return 0;
    uint32_t maximum = query();
    return maximum > MATRIX_MAX_ROWS ? MATRIX_MAX_ROWS : maximum;
}

static napi_value max_matrix_capacity(napi_env env, napi_callback_info info) {
    (void)info;
    data_table_set_capacity_fn set;
    napi_value result;
    return napi_create_uint32(env, data_table_capacity_limit(&set), &result) == napi_ok ? result
                                                                                        : NULL;
}

static bool matrix_string(napi_env env, napi_value value, char *out) {
    size_t length;
    if (napi_get_value_string_utf8(env, value, NULL, 0, &length) != napi_ok) {
        fail(env, "expected string");
        return false;
    }
    if (length >= MATRIX_STRING_BYTES) {
        fail(env, "matrix strings exceed 128 UTF-8 bytes");
        return false;
    }
    if (napi_get_value_string_utf8(env, value, out, MATRIX_STRING_BYTES, &length) != napi_ok) {
        fail(env, "invalid string");
        return false;
    }
    if (strlen(out) != length) {
        fail(env, "embedded NUL is not allowed");
        return false;
    }
    return true;
}

static napi_value set_matrix(napi_env env, napi_callback_info info) {
    napi_value v[6], entry, row;
    size_t argc = sizeof v / sizeof v[0];
    void *mode_data;
    js_app *app;
    js_node *node;
    uint32_t columns, rows, len, capacity = MATRIX_LEGACY_ROWS;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &mode_data) != napi_ok ||
        argc < 4 + (uintptr_t)mode_data)
        return fail(env, "missing argument");
    const uintptr_t mode = (uintptr_t)mode_data;
    if (!app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    data_table_set_capacity_fn set_capacity = NULL;
    data_table_set_keyed_fn set_keyed = NULL;
    if (mode == MATRIX_CAPACITY) {
        uint32_t maximum = data_table_capacity_limit(&set_capacity);
        if (!maximum)
            return fail(env, "DataTable capacity is unavailable in this bridge");
        if (!uint_arg(env, v[5], &capacity))
            return NULL;
        if (!capacity || capacity > maximum)
            return fail(env, "rowCapacity exceeds the supported range");
    } else if (mode == MATRIX_KEYED) {
        set_keyed = data_table_set_keyed_symbol();
        if (!set_keyed)
            return fail(env, "keyed DataTable replacement is unavailable in this bridge");
    }
    if (!array_count(env, v[2], MATRIX_MAX_COLUMNS, &columns) ||
        !array_count(env, v[3], capacity, &rows))
        return NULL;
    if (!columns)
        return fail(env, "matrix requires headers");
    if (mode != MATRIX_POSITIONAL) {
        if (!array_count(env, v[4], capacity, &len))
            return NULL;
        if (len != rows)
            return fail(env, "expected one row key per matrix row");
    }

    /* The checked dimensions cap this temporary copy at 160,016 strings. */
    const size_t count = ((size_t)rows + 1) * columns;
    char *text = malloc(count * MATRIX_STRING_BYTES);
    const char **strings = malloc(count * sizeof *strings);
    const bool needs_keys = rows && mode != MATRIX_POSITIONAL;
    uint32_t *keys = needs_keys ? malloc((size_t)rows * sizeof *keys) : NULL;
    cui_bridge_status code = CUI_BRIDGE_OUT_OF_MEMORY;
    if (!text || !strings || (needs_keys && !keys))
        goto cleanup;
    code = CUI_BRIDGE_INVALID_ARGUMENT;
    if (needs_keys) {
        for (uint32_t r = 0; r < rows; r++)
            if (napi_get_element(env, v[4], r, &entry) != napi_ok ||
                !uint_arg(env, entry, &keys[r]))
                goto cleanup;
    }
    for (uint32_t i = 0; i < columns; i++) {
        char *destination = text + (size_t)i * MATRIX_STRING_BYTES;
        if (napi_get_element(env, v[2], i, &entry) != napi_ok ||
            !matrix_string(env, entry, destination))
            goto cleanup;
        strings[i] = destination;
    }
    for (uint32_t r = 0; r < rows; r++) {
        if (napi_get_element(env, v[3], r, &row) != napi_ok ||
            !array_count(env, row, MATRIX_MAX_COLUMNS, &len))
            goto cleanup;
        if (len != columns) {
            fail(env, "matrix rows must match headers");
            goto cleanup;
        }
        for (uint32_t col = 0; col < columns; col++) {
            const size_t index = ((size_t)r + 1) * columns + col;
            char *destination = text + index * MATRIX_STRING_BYTES;
            if (napi_get_element(env, row, col, &entry) != napi_ok ||
                !matrix_string(env, entry, destination))
                goto cleanup;
            strings[index] = destination;
        }
    }
    const char *const *cells = rows ? strings + columns : NULL;
    if (mode == MATRIX_CAPACITY)
        code = set_capacity(app->bridge, node->node, strings, columns, cells, keys, rows, capacity);
    else if (mode == MATRIX_KEYED)
        code = set_keyed(app->bridge, node->node, strings, columns, cells, keys, rows);
    else
        code = cui_bridge_data_table_set(app->bridge, node->node, strings, columns, cells, rows);
cleanup:
    free(keys);
    free(strings);
    free(text);
    bool pending = false;
    napi_is_exception_pending(env, &pending);
    if (pending)
        return NULL;
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_matrix_cell(napi_env env, napi_callback_info info) {
    napi_value v[4], result;
    js_app *app;
    js_node *node;
    uint32_t row, col, required;
    char text[4097];
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &row) || !uint_arg(env, v[3], &col))
        return NULL;
    cui_bridge_status code = cui_bridge_data_table_get_cell(app->bridge, node->node, row, col, text,
                                                            sizeof text, &required);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value matrix_state(napi_env env, napi_callback_info info) {
    napi_value v[2], result, value;
    js_app *app;
    js_node *node;
    uint32_t values[4];
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_data_table_get_state(app->bridge, node->node, &values[0],
                                                             &values[1], &values[2], &values[3]);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    const char *names[] = {"row", "column", "sortColumn", "sortDirection"};
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 4; i++)
        if (napi_create_uint32(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, result, names[i], value) != napi_ok)
            return NULL;
    return result;
}
static napi_value table_bounds_value(napi_env env, cui_bridge_rect rect) {
    napi_value result, value;
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, result, names[i], value) != napi_ok)
            return NULL;
    return result;
}

static napi_value matrix_bounds(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t row, col;
    void *data;
    size_t argc = 4;
    cui_bridge_rect rect;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 4 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &row) || !uint_arg(env, v[3], &col))
        return NULL;
    cui_bridge_status code =
        data ? cui_bridge_data_table_header_bounds(app->bridge, node->node, col, &rect)
             : cui_bridge_data_table_cell_bounds(app->bridge, node->node, row, col, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return table_bounds_value(env, rect);
}

static napi_value keyed_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, value;
    js_app *app;
    js_node *group, *item;
    void *data;
    size_t argc = 3;
    cui_bridge_rect rect;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &group) ||
        !node_arg(env, v[2], app, &item))
        return NULL;
    cui_bridge_status code =
        data ? cui_bridge_virtual_list_item_bounds(app->bridge, group->node, item->node, &rect)
             : cui_bridge_command_item_bounds(app->bridge, group->node, item->node, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, result, names[i], value) != napi_ok)
            return NULL;
    return result;
}

typedef cui_bridge_status (*data_table_interactions_fn)(cui_bridge_app *, cui_bridge_node,
                                                        uint32_t);

static data_table_interactions_fn table_loading_symbol(void) {
    data_table_interactions_fn set = NULL;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_data_table_set_loading_v1"))
        return NULL;
    return set;
}

typedef cui_bridge_status (*table_content_factory)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                                   uint32_t, const char *, cui_bridge_node *);
static table_content_factory table_content_symbol(void) {
    table_content_factory create = NULL;
    if (!optional_bridge_symbol(&create, sizeof create, "cui_bridge_data_table_content_create_v1"))
        return NULL;
    return create;
}

static napi_value supports_table_content(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    return napi_get_boolean(env, table_content_symbol() != NULL, &result) == napi_ok ? result
                                                                                     : NULL;
}

static napi_value table_content(napi_env env, napi_callback_info info) {
    napi_value v[5];
    js_app *app;
    js_node *parent;
    uint32_t row, column;
    if (!args(env, info, 5, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &parent) ||
        !uint_arg(env, v[2], &row) || !uint_arg(env, v[3], &column))
        return NULL;
    table_content_factory create = table_content_symbol();
    if (!create)
        return fail(env, "DataTable content unavailable");
    char *key = NULL;
    if (!string_arg(env, v[4], &key))
        return NULL;
    js_node *node = calloc(1, sizeof *node);
    if (!node) {
        free(key);
        return fail(env, "allocation failed");
    }
    node->owner = app;
    cui_bridge_status code = create(app->bridge, parent->node, row, column, key, &node->node);
    free(key);
    if (code != CUI_BRIDGE_OK) {
        free(node);
        return status(env, code);
    }
    return expose_node(env, v[0], node);
}

static napi_value supports_table_loading(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result;
    return napi_get_boolean(env, table_loading_symbol() != NULL, &result) == napi_ok ? result
                                                                                     : NULL;
}

static napi_value set_table_loading(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool loading;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &loading) != napi_ok)
        return fail(env, "expected a boolean loading flag");
    data_table_interactions_fn set = table_loading_symbol();
    if (!set)
        return fail(env, "DataTable loading unavailable");
    cui_bridge_status code = set(app->bridge, node->node, loading);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static data_table_interactions_fn data_table_capture_symbol(const char *name, uint32_t mask) {
    data_table_interactions_fn set = NULL;
    value_notification_poll_fn poll;
    uint32_t categories;
    if (!optional_bridge_symbol(&set, sizeof set, name) ||
        value_notification_api(&poll, &categories) || !(categories & mask))
        return NULL;
    return set;
}

static napi_value supports_table_capture(napi_env env, const char *name, uint32_t mask) {
    napi_value result;
    return napi_get_boolean(env, data_table_capture_symbol(name, mask) != NULL, &result) == napi_ok
               ? result
               : NULL;
}

static napi_value supports_data_table_interactions(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_table_capture(env, "cui_bridge_data_table_set_interactions_v1",
                                  CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1);
}

static napi_value supports_table_column_events(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_table_capture(env, "cui_bridge_data_table_set_column_events_v1",
                                  CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1);
}

static napi_value set_table_capture(napi_env env, napi_callback_info info, const char *name,
                                    uint32_t mask, const char *unavailable) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    bool enabled;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok)
        return fail(env, "expected a boolean capture flag");
    data_table_interactions_fn set = data_table_capture_symbol(name, mask);
    if (!set)
        return fail(env, unavailable);
    cui_bridge_status code = set(app->bridge, node->node, enabled);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value set_data_table_interactions(napi_env env, napi_callback_info info) {
    return set_table_capture(env, info, "cui_bridge_data_table_set_interactions_v1",
                             CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1,
                             "DataTable interaction notifications unavailable");
}

static napi_value set_table_column_events(napi_env env, napi_callback_info info) {
    return set_table_capture(env, info, "cui_bridge_data_table_set_column_events_v1",
                             CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1,
                             "DataTable column notifications unavailable");
}

static napi_value supports_table_row_header_events(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_table_capture(env, "cui_bridge_data_table_set_row_header_events_v1",
                                  CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1);
}

static napi_value set_table_row_header_events(napi_env env, napi_callback_info info) {
    return set_table_capture(env, info, "cui_bridge_data_table_set_row_header_events_v1",
                             CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1,
                             "DataTable row header notifications unavailable");
}

typedef struct {
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node, uint32_t, float);
    cui_bridge_status (*bounds)(cui_bridge_app *, cui_bridge_node, uint32_t, cui_bridge_rect *);
} js_table_row_headers_api;

static bool table_row_header_symbols(js_table_row_headers_api *api) {
    return optional_bridge_symbol(&api->configure, sizeof api->configure,
                                  "cui_bridge_data_table_configure_row_headers_v1") &&
           optional_bridge_symbol(&api->bounds, sizeof api->bounds,
                                  "cui_bridge_data_table_row_header_bounds_v1");
}

typedef struct {
    cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, uint32_t);
    cui_bridge_status (*get)(cui_bridge_app *, cui_bridge_node, uint32_t *);
} js_table_pinning_api;

static bool table_pinning_symbols(js_table_pinning_api *api) {
    return optional_bridge_symbol(&api->set, sizeof api->set,
                                  "cui_bridge_data_table_set_pinned_column_count_v1") &&
           optional_bridge_symbol(&api->get, sizeof api->get,
                                  "cui_bridge_data_table_get_pinned_column_count_v1");
}

static napi_value supports_table_column_pinning(napi_env env, napi_callback_info info) {
    (void)info;
    js_table_pinning_api api = {0};
    napi_value result;
    return napi_get_boolean(env, table_pinning_symbols(&api), &result) == napi_ok ? result : NULL;
}

static napi_value pin_table_columns(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t count;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &count))
        return NULL;
    js_table_pinning_api api = {0};
    if (!table_pinning_symbols(&api))
        return fail(env, "DataTable column pinning unavailable");
    cui_bridge_status code = api.set(app->bridge, node->node, count);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value table_pinned_column_count(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    js_table_pinning_api api = {0};
    if (!table_pinning_symbols(&api))
        return fail(env, "DataTable column pinning unavailable");
    uint32_t count;
    cui_bridge_status code = api.get(app->bridge, node->node, &count);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    napi_value result;
    return napi_create_uint32(env, count, &result) == napi_ok ? result : NULL;
}

static napi_value supports_table_row_headers(napi_env env, napi_callback_info info) {
    (void)info;
    js_table_row_headers_api api = {0};
    napi_value result;
    return napi_get_boolean(env, table_row_header_symbols(&api), &result) == napi_ok ? result
                                                                                     : NULL;
}

static napi_value configure_table_row_headers(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    bool enabled;
    double width;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    if (napi_get_value_bool(env, v[2], &enabled) != napi_ok ||
        napi_get_value_double(env, v[3], &width) != napi_ok ||
        (width != 0 && (!enabled || !isfinite(width) || width < 16 || width > 256)))
        return fail(env, "DataTable row header width must be zero or between 16 and 256");
    js_table_row_headers_api api = {0};
    if (!table_row_header_symbols(&api))
        return fail(env, "DataTable row header layout unavailable");
    cui_bridge_status code = api.configure(app->bridge, node->node, enabled, (float)width);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value table_row_header_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t row;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &row))
        return NULL;
    js_table_row_headers_api api = {0};
    if (!table_row_header_symbols(&api))
        return fail(env, "DataTable row header layout unavailable");
    cui_bridge_rect rect;
    cui_bridge_status code = api.bounds(app->bridge, node->node, row, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (!isfinite(rect.x) || !isfinite(rect.y) || !isfinite(rect.width) || !isfinite(rect.height) ||
        rect.width <= 0 || rect.height <= 0)
        return fail(env, "invalid DataTable row header geometry");
    return table_bounds_value(env, rect);
}

typedef struct {
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node,
                                   const cui_bridge_data_table_column_layout_v1 *, uint32_t,
                                   uint32_t);
    cui_bridge_status (*get)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t,
                             cui_bridge_data_table_column_layout_v1 *, uint32_t *);
} js_table_columns_api;

static bool table_columns_symbols(js_table_columns_api *api) {
    return optional_bridge_symbol(&api->configure, sizeof api->configure,
                                  "cui_bridge_data_table_configure_columns_v1") &&
           optional_bridge_symbol(&api->get, sizeof api->get,
                                  "cui_bridge_data_table_get_column_layout_v1");
}

static napi_value supports_table_columns(napi_env env, napi_callback_info info) {
    (void)info;
    js_table_columns_api api = {0};
    napi_value result;
    return napi_get_boolean(env, table_columns_symbols(&api), &result) == napi_ok ? result : NULL;
}

static napi_value configure_table_columns(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    napi_valuetype type;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        napi_typeof(env, v[2], &type) != napi_ok)
        return NULL;
    js_table_columns_api api = {0};
    if (!table_columns_symbols(&api))
        return fail(env, "DataTable column layout unavailable");
    cui_bridge_data_table_column_layout_v1 layouts[MATRIX_MAX_COLUMNS];
    uint32_t count = 0;
    if (type != napi_null && (napi_get_array_length(env, v[2], &count) != napi_ok || !count ||
                              count > MATRIX_MAX_COLUMNS))
        return fail(env, "invalid DataTable column layout list");
    for (uint32_t i = 0; i < count; i++) {
        napi_value entry, value;
        uint32_t fields, flags;
        double numbers[3];
        if (napi_get_element(env, v[2], i, &entry) != napi_ok ||
            napi_get_array_length(env, entry, &fields) != napi_ok || fields != 4)
            return fail(env, "invalid DataTable column layout");
        for (uint32_t j = 0; j < 3; j++)
            if (napi_get_element(env, entry, j, &value) != napi_ok ||
                napi_get_value_double(env, value, &numbers[j]) != napi_ok ||
                !isfinite(numbers[j]) || numbers[j] < 0 || numbers[j] > 65536)
                return fail(env, "invalid DataTable column width");
        if (napi_get_element(env, entry, 3, &value) != napi_ok || !uint_arg(env, value, &flags))
            return NULL;
        layouts[i] = (cui_bridge_data_table_column_layout_v1){(float)numbers[0], (float)numbers[1],
                                                              (float)numbers[2], flags};
    }
    cui_bridge_status code =
        api.configure(app->bridge, node->node, count ? layouts : NULL, count, sizeof layouts[0]);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value get_table_column_layout(napi_env env, napi_callback_info info) {
    napi_value v[3], result;
    js_app *app;
    js_node *node;
    uint32_t source, display = 0;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &source))
        return NULL;
    js_table_columns_api api = {0};
    if (!table_columns_symbols(&api))
        return fail(env, "DataTable column layout unavailable");
    cui_bridge_data_table_column_layout_v1 layout = {0};
    cui_bridge_status code =
        api.get(app->bridge, node->node, source, sizeof layout, &layout, &display);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    const double values[] = {layout.width, layout.minimum, layout.maximum, layout.flags, display};
    if (napi_create_array_with_length(env, 5, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 5; i++) {
        napi_value value;
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_element(env, result, i, value) != napi_ok)
            return NULL;
    }
    return result;
}

static napi_value table_selection_mode(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    uint32_t mode;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &mode))
        return NULL;
    cui_bridge_status code =
        cui_bridge_data_table_set_selection_mode(app->bridge, node->node, mode);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value theme_presets(napi_env env, napi_callback_info info) {
    (void)info;
    napi_value result, value;
    uint32_t count = cui_bridge_theme_preset_count();
    if (napi_create_array_with_length(env, count, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < count; i++) {
        char text[128];
        uint32_t length;
        cui_bridge_status code = cui_bridge_theme_preset_name(i, text, sizeof text, &length);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
        if (napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &value) != napi_ok ||
            napi_set_element(env, result, i, value) != napi_ok)
            return NULL;
    }
    return result;
}
static napi_value set_theme_preset(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    uint32_t index;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &index))
        return NULL;
    cui_bridge_status code = cui_bridge_set_theme_preset(app->bridge, index);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_theme_preset(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    uint32_t index;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    cui_bridge_status code = cui_bridge_get_theme_preset(app->bridge, &index);
    if (code == CUI_BRIDGE_EMPTY)
        return undefined(env);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_uint32(env, index, &result) != napi_ok)
        return NULL;
    return result;
}

static napi_value set_root_padding(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    double value;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !number_arg(env, v[2], &value))
        return NULL;
    cui_bridge_status code = cui_bridge_set_root_padding(app->bridge, node->node, (float)value);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value set_window_visible(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    uint32_t visible;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &visible))
        return NULL;
    cui_bridge_status code = cui_bridge_set_window_visible(app->bridge, visible);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_window_visible(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    uint32_t visible;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    cui_bridge_status code = cui_bridge_get_window_visible(app->bridge, &visible);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return napi_get_boolean(env, visible != 0, &result) == napi_ok ? result : NULL;
}
static napi_value set_clipboard(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    char *text;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) ||
        !string_arg_limit(env, v[1], &text, 65536))
        return NULL;
    cui_bridge_status code = cui_bridge_clipboard_set(app->bridge, text);
    free(text);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value get_clipboard(napi_env env, napi_callback_info info) {
    napi_value v[1], result;
    js_app *app;
    uint32_t length;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    char *text = malloc(65537);
    if (!text)
        return fail(env, "allocation failed");
    cui_bridge_status code = cui_bridge_clipboard_get(app->bridge, text, 65537, &length);
    if (code != CUI_BRIDGE_OK) {
        free(text);
        return status(env, code);
    }
    napi_status result_status = napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &result);
    free(text);
    return result_status == napi_ok ? result : NULL;
}

static napi_value speech_control(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    void *data;
    size_t argc = 2;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 2 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = data ? cui_bridge_speech_finish(app->bridge, node->node)
                                  : cui_bridge_speech_start(app->bridge, node->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value speech_report(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t final;
    char *text;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[3], &final) || !string_arg(env, v[2], &text))
        return NULL;
    cui_bridge_status code = cui_bridge_speech_report(app->bridge, node->node, text, final);
    free(text);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value question_config(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t required, multiple;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &required) || !uint_arg(env, v[3], &multiple))
        return NULL;
    cui_bridge_status code =
        cui_bridge_questionnaire_set_question(app->bridge, node->node, required, multiple);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value question_state(napi_env env, napi_callback_info info) {
    napi_value v[2], result, value;
    js_app *app;
    js_node *node;
    cui_bridge_node current;
    uint32_t complete;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code =
        cui_bridge_questionnaire_get_state(app->bridge, node->node, &current, &complete);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, current.slot, &value) != napi_ok ||
        napi_set_named_property(env, result, "slot", value) != napi_ok ||
        napi_create_uint32(env, current.generation, &value) != napi_ok ||
        napi_set_named_property(env, result, "generation", value) != napi_ok ||
        napi_get_boolean(env, complete != 0, &value) != napi_ok ||
        napi_set_named_property(env, result, "complete", value) != napi_ok)
        return NULL;
    return result;
}
static napi_value choice_selected(napi_env env, napi_callback_info info) {
    napi_value v[2], result;
    js_app *app;
    js_node *node;
    uint32_t selected;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code =
        cui_bridge_questionnaire_choice_selected(app->bridge, node->node, &selected);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_get_boolean(env, selected != 0, &result) != napi_ok)
        return NULL;
    return result;
}
static napi_value question_move(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    void *data;
    size_t argc = 2;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 2 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = (uintptr_t)data == 2
                                 ? cui_bridge_questionnaire_submit(app->bridge, node->node)
                             : data ? cui_bridge_questionnaire_previous(app->bridge, node->node)
                                    : cui_bridge_questionnaire_next(app->bridge, node->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value dock_activate(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *dock, *panel;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &dock) ||
        !node_arg(env, v[2], app, &panel))
        return NULL;
    cui_bridge_status code = cui_bridge_dock_activate(app->bridge, dock->node, panel->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value dock_move(napi_env env, napi_callback_info info) {
    napi_value v[7];
    js_app *app;
    js_node *dock, *panel, *reference;
    uint32_t axis, before;
    double ratio;
    if (!args(env, info, 7, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &dock) ||
        !node_arg(env, v[2], app, &panel) || !node_arg(env, v[3], app, &reference) ||
        !uint_arg(env, v[4], &axis) || !number_arg(env, v[5], &ratio) ||
        !uint_arg(env, v[6], &before))
        return NULL;
    cui_bridge_status code = cui_bridge_dock_move_split(app->bridge, dock->node, panel->node,
                                                        reference->node, axis, ratio, before);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value dock_active(napi_env env, napi_callback_info info) {
    napi_value v[2], result, value;
    js_app *app;
    js_node *node;
    cui_bridge_node active;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_dock_get_active(app->bridge, node->node, &active);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, active.slot, &value) != napi_ok ||
        napi_set_named_property(env, result, "slot", value) != napi_ok ||
        napi_create_uint32(env, active.generation, &value) != napi_ok ||
        napi_set_named_property(env, result, "generation", value) != napi_ok)
        return NULL;
    return result;
}
static napi_value dock_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, value;
    js_app *app;
    js_node *dock, *panel;
    cui_bridge_rect rect;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &dock) ||
        !node_arg(env, v[2], app, &panel))
        return NULL;
    cui_bridge_status code =
        cui_bridge_dock_panel_bounds(app->bridge, dock->node, panel->node, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, result, names[i], value) != napi_ok)
            return NULL;
    return result;
}
static napi_value dock_serialize(napi_env env, napi_callback_info info) {
    napi_value v[2], result;
    js_app *app;
    js_node *node;
    uint32_t required = 0;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_dock_serialize(app->bridge, node->node, NULL, 0, &required);
    if (code != CUI_BRIDGE_CAPACITY)
        return status(env, code);
    if (required == 0 || required > 1048576)
        return fail(env, "invalid dock serialization size");
    char *text = malloc(required);
    if (!text)
        return fail(env, "allocation failed");
    code = cui_bridge_dock_serialize(app->bridge, node->node, text, required, &required);
    if (code != CUI_BRIDGE_OK) {
        free(text);
        return status(env, code);
    }
    napi_status result_status = napi_create_string_utf8(env, text, NAPI_AUTO_LENGTH, &result);
    free(text);
    return result_status == napi_ok ? result : NULL;
}

static napi_value settings_page(napi_env env, napi_callback_info info) {
    napi_value v[2], result, value;
    js_app *app;
    js_node *node;
    cui_bridge_node active;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_settings_get_page(app->bridge, node->node, &active);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, active.slot, &value) != napi_ok ||
        napi_set_named_property(env, result, "slot", value) != napi_ok ||
        napi_create_uint32(env, active.generation, &value) != napi_ok ||
        napi_set_named_property(env, result, "generation", value) != napi_ok)
        return NULL;
    return result;
}
static napi_value settings_bounds(napi_env env, napi_callback_info info) {
    napi_value v[3], result, value;
    js_app *app;
    js_node *dock, *panel;
    cui_bridge_rect rect;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &dock) ||
        !node_arg(env, v[2], app, &panel))
        return NULL;
    cui_bridge_status code =
        cui_bridge_settings_field_bounds(app->bridge, dock->node, panel->node, &rect);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    const char *names[] = {"x", "y", "width", "height"};
    float values[] = {rect.x, rect.y, rect.width, rect.height};
    if (napi_create_object(env, &result) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < 4; i++)
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, result, names[i], value) != napi_ok)
            return NULL;
    return result;
}
static napi_value settings_query(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node;
    char *query = NULL;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !string_arg(env, v[2], &query))
        return NULL;
    cui_bridge_status code = cui_bridge_settings_set_query(app->bridge, node->node, query);
    free(query);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value settings_change_page(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *node, *page;
    size_t argc = 3;
    void *data = NULL;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !node_arg(env, v[2], app, &page))
        return NULL;
    cui_bridge_status code =
        data ? cui_bridge_settings_reset_page(app->bridge, node->node, page->node)
             : cui_bridge_settings_set_page(app->bridge, node->node, page->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value close_app(napi_env env, napi_callback_info info) {
    napi_value v[1];
    js_app *app;
    if (!args(env, info, 1, v) || !app_arg(env, v[0], &app))
        return NULL;
    {
        cui_bridge_status code = cui_bridge_request_close(app->bridge);
        if (code != CUI_BRIDGE_OK)
            return status(env, code);
    }
    return undefined(env);
}
static int export_fn(napi_env env, napi_value exports, const char *name, napi_callback fn,
                     uintptr_t data) {
    napi_value value;
    return napi_create_function(env, name, NAPI_AUTO_LENGTH, fn, (void *)data, &value) == napi_ok &&
           napi_set_named_property(env, exports, name, value) == napi_ok;
}
static napi_value shadow_array(napi_env env, const cui_bridge_box_shadows_v1 *style,
                               const cui_bridge_box_shadow_v1 *single) {
    napi_value array, value;
    uint32_t count = single ? 6 : 4 + style->count * 6;
    if (napi_create_array_with_length(env, count, &array) != napi_ok)
        return NULL;
    for (uint32_t i = 0; i < count; ++i) {
        double number;
        if (!single && i < 4) {
            const float radii[4] = {style->top_left, style->top_right, style->bottom_left,
                                    style->bottom_right};
            number = radii[i];
        } else {
            uint32_t n = single ? i : i - 4;
            const cui_bridge_box_shadow_v1 *s = single ? single : &style->layers[n / 6];
            const double fields[6] = {s->offset_x, s->offset_y, s->sigma,
                                      s->spread,   s->kind,     s->rgba};
            number = fields[n % 6];
        }
        if (napi_create_double(env, number, &value) != napi_ok ||
            napi_set_element(env, array, i, value) != napi_ok)
            return NULL;
    }
    return array;
}
static int shadow_numbers(napi_env env, napi_value array, double *values, uint32_t *count) {
    bool is_array = false;
    if (napi_is_array(env, array, &is_array) != napi_ok || !is_array ||
        napi_get_array_length(env, array, count) != napi_ok || *count > 52) {
        fail(env, "invalid shadow array");
        return 0;
    }
    for (uint32_t i = 0; i < *count; ++i) {
        napi_value v;
        if (napi_get_element(env, array, i, &v) != napi_ok || !number_arg(env, v, &values[i]))
            return 0;
    }
    return 1;
}
static napi_value set_shadows(napi_env env, napi_callback_info info) {
    napi_value v[4];
    size_t argc = 4;
    void *data = NULL;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok)
        return NULL;
    bool part = data != NULL;
    if (argc < (part ? 4u : 3u))
        return fail(env, "missing shadow arguments");
    uint32_t role = 0;
    if (part && !uint_arg(env, v[2], &role))
        return NULL;
    js_app *app;
    js_node *node;
    double fields[52];
    uint32_t count;
    if (!app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !shadow_numbers(env, v[part ? 3 : 2], fields, &count))
        return NULL;
    if (count < 4 || (count - 4) % 6)
        return fail(env, "invalid shadow array length");
    cui_bridge_box_shadows_v1 style = {.struct_size = sizeof(style),
                                       .schema_version = 1,
                                       .count = (count - 4) / 6,
                                       .top_left = (float)fields[0],
                                       .top_right = (float)fields[1],
                                       .bottom_left = (float)fields[2],
                                       .bottom_right = (float)fields[3]};
    for (uint32_t i = 0; i < style.count; ++i) {
        double *f = &fields[4 + i * 6];
        if (f[4] < 0 || f[4] > 1 || floor(f[4]) != f[4] || f[5] < 0 || f[5] > UINT32_MAX ||
            floor(f[5]) != f[5])
            return fail(env, "invalid shadow kind/color");
        style.layers[i] = (cui_bridge_box_shadow_v1){(float)f[0], (float)f[1],    (float)f[2],
                                                     (float)f[3], (uint32_t)f[4], (uint32_t)f[5]};
    }
    cui_bridge_shadow_target_v1 target = {16, 1, role, 0};
    cui_bridge_status code =
        part ? cui_bridge_set_target_box_shadows_v1(app->bridge, node->node, 16, &target, 224,
                                                    &style)
             : cui_bridge_set_box_shadows_v1(app->bridge, node->node, sizeof(style), &style);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value reset_shadows(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    cui_bridge_status code = cui_bridge_reset_box_shadows(app->bridge, node->node);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value part_action(napi_env env, napi_callback_info info) {
    napi_value v[3];
    size_t argc = 3;
    void *data = NULL;
    js_app *app;
    js_node *node;
    uint32_t role;
    if (napi_get_cb_info(env, info, &argc, v, NULL, &data) != napi_ok || argc < 3 ||
        !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &role))
        return NULL;
    cui_bridge_shadow_target_v1 target = {16, 1, role, 0};
    cui_bridge_shadow_target_info_v1 out;
    cui_bridge_status code =
        data ? cui_bridge_shadow_target_query_v1(app->bridge, node->node, 16, &target, 16, &out)
             : cui_bridge_reset_target_box_shadows_v1(app->bridge, node->node, 16, &target);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (!data)
        return undefined(env);
    napi_value result, flags, canonical;
    if (napi_create_object(env, &result) != napi_ok ||
        napi_create_uint32(env, out.flags, &flags) != napi_ok ||
        napi_create_uint32(env, out.canonical_role, &canonical) != napi_ok ||
        napi_set_named_property(env, result, "flags", flags) != napi_ok ||
        napi_set_named_property(env, result, "canonicalPart", canonical) != napi_ok)
        return NULL;
    return result;
}
static napi_value shadow_css(napi_env env, napi_callback_info info) {
    napi_value v[6];
    double f[4];
    uint32_t rgba, kind;
    if (!args(env, info, 6, v))
        return NULL;
    for (unsigned i = 0; i < 4; ++i)
        if (!number_arg(env, v[i], &f[i]))
            return NULL;
    if (!uint_arg(env, v[4], &rgba) || !uint_arg(env, v[5], &kind))
        return NULL;
    cui_bridge_box_shadow_v1 layer;
    cui_bridge_status code = cui_bridge_box_shadow_from_css_v1(
        (float)f[0], (float)f[1], (float)f[2], (float)f[3], rgba, kind, sizeof(layer), &layer);
    return code == CUI_BRIDGE_OK ? shadow_array(env, NULL, &layer) : status(env, code);
}
static napi_value shadow_preset(napi_env env, napi_callback_info info) {
    napi_value v[2];
    double f[52];
    uint32_t preset, count;
    if (!args(env, info, 2, v) || !uint_arg(env, v[0], &preset) ||
        !shadow_numbers(env, v[1], f, &count))
        return NULL;
    if (count != 4)
        return fail(env, "four shadow radii required");
    cui_bridge_box_shadows_v1 style;
    cui_bridge_status code = cui_bridge_shadow_preset_v1(
        preset, (float)f[0], (float)f[1], (float)f[2], (float)f[3], sizeof(style), &style);
    return code == CUI_BRIDGE_OK ? shadow_array(env, &style, NULL) : status(env, code);
}

static int optional_bridge_symbol(void *target, size_t size, const char *name) {
#if defined(_WIN32)
    HMODULE module = GetModuleHandleA("cui_bridge.dll");
    FARPROC symbol = module ? GetProcAddress(module, name) : NULL;
#else
    void *symbol = dlsym(RTLD_DEFAULT, name);
#endif
    if (!symbol || size != sizeof(symbol))
        return 0;
    memcpy(target, &symbol, size);
    return 1;
}

static napi_value numeric_object(napi_env env, const char *const *names, const double *values,
                                 size_t fields) {
    napi_value obj;
    if (napi_create_object(env, &obj) != napi_ok)
        return NULL;
    for (size_t i = 0; i < fields; i++) {
        napi_value value;
        if (napi_create_double(env, values[i], &value) != napi_ok ||
            napi_set_named_property(env, obj, names[i], value) != napi_ok)
            return NULL;
    }
    return obj;
}

_Static_assert(sizeof(cui_bridge_data_table_load_more_v1) == 32, "DataTable paging V1 wire size");
typedef struct {
    uint32_t (*size)(void);
    cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t);
    cui_bridge_status (*poll)(cui_bridge_app *, cui_bridge_node, uint32_t,
                              cui_bridge_data_table_load_more_v1 *);
} data_table_paging_api;

static int load_data_table_paging(data_table_paging_api *api) {
    return optional_bridge_symbol(&api->size, sizeof api->size,
                                  "cui_bridge_data_table_load_more_size_v1") &&
           optional_bridge_symbol(&api->configure, sizeof api->configure,
                                  "cui_bridge_data_table_configure_load_more_v1") &&
           optional_bridge_symbol(&api->poll, sizeof api->poll,
                                  "cui_bridge_data_table_poll_load_more_v1") &&
           api->size() == sizeof(cui_bridge_data_table_load_more_v1);
}

static napi_value supports_data_table_paging(napi_env env, napi_callback_info info) {
    (void)info;
    data_table_paging_api api;
    napi_value result;
    return napi_get_boolean(env, load_data_table_paging(&api) != 0, &result) == napi_ok ? result
                                                                                        : NULL;
}

static napi_value configure_data_table_load_more(napi_env env, napi_callback_info info) {
    napi_value v[4];
    js_app *app;
    js_node *node;
    uint32_t enabled, threshold;
    if (!args(env, info, 4, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node) ||
        !uint_arg(env, v[2], &enabled) || !uint_arg(env, v[3], &threshold))
        return NULL;
    data_table_paging_api api;
    if (!load_data_table_paging(&api))
        return fail(env, "DataTable paging is unavailable in this bridge");
    cui_bridge_status code = api.configure(app->bridge, node->node, enabled, threshold);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}

static napi_value poll_data_table_load_more(napi_env env, napi_callback_info info) {
    napi_value v[2];
    js_app *app;
    js_node *node;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &node))
        return NULL;
    data_table_paging_api api;
    if (!load_data_table_paging(&api))
        return fail(env, "DataTable paging is unavailable in this bridge");
    cui_bridge_data_table_load_more_v1 request = {0};
    cui_bridge_status code = api.poll(app->bridge, node->node, sizeof request, &request);
    if (code == CUI_BRIDGE_EMPTY)
        return undefined(env);
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    if (request.reserved || !request.frame || request.visible_begin > request.visible_end ||
        request.visible_end > request.row_count || request.row_count >= request.capacity ||
        ((request.row_count == 0) != (request.last_row_key == 0)))
        return fail(env, "malformed DataTable load-more record");
    const char *const names[] = {"rowCount", "visibleBegin", "visibleEnd", "lastRowKey",
                                 "capacity"};
    const double values[] = {request.row_count, request.visible_begin, request.visible_end,
                             request.last_row_key, request.capacity};
    napi_value result = numeric_object(env, names, values, sizeof names / sizeof names[0]);
    napi_value frame = notification_frame(env, request.frame);
    if (!result || !frame ||
        napi_set_named_property(env, result, "frameSequence", frame) != napi_ok)
        return NULL;
    return result;
}

static uint32_t load_le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void wire_word_in(void *record, const unsigned char *wire, size_t at) {
    uint32_t word = load_le32(wire + at);
    memcpy((unsigned char *)record + at, &word, sizeof word);
}
static void wire_word_out(unsigned char *wire, const void *record, size_t at) {
    uint32_t word;
    memcpy(&word, (const unsigned char *)record + at, sizeof word);
    for (unsigned i = 0; i < 4; ++i)
        wire[at + i] = (unsigned char)(word >> (8 * i));
}
static void wire_big_in(void *record, const unsigned char *wire, size_t at) {
    uint64_t value = (uint64_t)load_le32(wire + at) | (uint64_t)load_le32(wire + at + 4) << 32;
    memcpy((unsigned char *)record + at, &value, sizeof value);
}
static void wire_big_out(unsigned char *wire, const void *record, size_t at) {
    uint64_t value;
    memcpy(&value, (const unsigned char *)record + at, sizeof value);
    for (unsigned i = 0; i < 8; ++i)
        wire[at + i] = (unsigned char)(value >> (8 * i));
}

/* The Badge implementation uses helpers from the Icon resource header. */
// clang-format off
#include "slider_model_internal.h"
#include "time_field_localized_internal.h"
#include "skeleton_presentation_internal.h"
#include "popover_options_internal.h"
#include "dialog_composition_internal.h"
#include "pagination_options_internal.h"
#include "icon_resources_internal.h"
#include "spinner_presentation_internal.h"
#include "icon_badge_internal.h"
#include "rating_options_internal.h"
#include "attachment_options_internal.h"
#include "disclosure_internal.h"
#include "data_table_selection_internal.h"
#include "button_group_internal.h"
// clang-format on

/* Optional pair: ordinary VirtualList remains usable on earlier providers. */
typedef cui_bridge_status (*virtual_rows_fn)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                             const cui_bridge_virtual_list_row_v1 *, uint32_t);
typedef cui_bridge_status (*virtual_anchor_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
typedef cui_bridge_status (*virtual_axis_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
static napi_value supports_virtual_list_axis(napi_env env, napi_callback_info info) {
    (void)info;
    return supports_bridge_flag(env, "cui_bridge_virtual_list_set_axis_v1");
}
static napi_value set_virtual_list_axis(napi_env env, napi_callback_info info) {
    napi_value v[3];
    js_app *app;
    js_node *list;
    double axis;
    if (!args(env, info, 3, v) || !app_arg(env, v[0], &app) || !node_arg(env, v[1], app, &list) ||
        !number_arg(env, v[2], &axis))
        return NULL;
    if (axis != 0 && axis != 1)
        return fail(env, "axis must be 0 or 1");
    virtual_axis_fn set = NULL;
    if (!optional_bridge_symbol(&set, sizeof set, "cui_bridge_virtual_list_set_axis_v1"))
        return fail(env, "VirtualList axis requires cui_bridge_virtual_list_set_axis_v1");
    cui_bridge_status code = set(app->bridge, list->node, (uint32_t)axis);
    return code == CUI_BRIDGE_OK ? undefined(env) : status(env, code);
}
static napi_value virtual_rows_options(napi_env env, napi_callback_info info) {
    napi_value v[4], result;
    js_app *app;
    js_node *list;
    uint32_t op;
    if (!args(env, info, 2, v) || !app_arg(env, v[0], &app) || !uint_arg(env, v[1], &op))
        return NULL;
    virtual_rows_fn rows = NULL;
    virtual_anchor_fn anchor = NULL;
    bool supported =
        optional_bridge_symbol(&rows, sizeof rows, "cui_bridge_virtual_list_set_rows_v1") &&
        optional_bridge_symbol(&anchor, sizeof anchor,
                               "cui_bridge_virtual_list_preserve_anchor_v1");
    if (op == 0) {
        return napi_get_boolean(env, supported, &result) == napi_ok ? result : NULL;
    }
    if (!supported)
        return fail(env, "VirtualList live rows require both V1 bridge symbols");
    if (!args(env, info, 4, v) || !node_arg(env, v[2], app, &list))
        return NULL;
    cui_bridge_status code;
    if (op == 1) {
        uint32_t enabled;
        if (!uint_arg(env, v[3], &enabled) || enabled > 1)
            return fail(env, "invalid anchor flag");
        code = anchor(app->bridge, list->node, enabled);
    } else if (op == 2) {
        bool array = false;
        uint32_t count;
        if (napi_is_array(env, v[3], &array) != napi_ok || !array ||
            napi_get_array_length(env, v[3], &count) != napi_ok || count > 64)
            return fail(env, "expected at most 64 rows");
        cui_bridge_virtual_list_row_v1 wire[64];
        for (uint32_t i = 0; i < count; ++i) {
            napi_value row, item, extent;
            js_node *node;
            double height;
            if (napi_get_element(env, v[3], i, &row) != napi_ok ||
                napi_get_named_property(env, row, "item", &item) != napi_ok ||
                !node_arg(env, item, app, &node) ||
                napi_get_named_property(env, row, "extent", &extent) != napi_ok ||
                napi_get_value_double(env, extent, &height) != napi_ok || !isfinite(height) ||
                !(height == 0 || (height >= 1 && height <= 4096)))
                return fail(env, "invalid VirtualList row");
            wire[i] = (cui_bridge_virtual_list_row_v1){node->node, (float)height};
        }
        code = rows(app->bridge, list->node, sizeof wire[0], wire, count);
    } else
        return fail(env, "invalid VirtualList operation");
    if (code != CUI_BRIDGE_OK)
        return status(env, code);
    return napi_get_undefined(env, &result) == napi_ok ? result : NULL;
}

static napi_value init(napi_env env, napi_value exports) {
#define EXPORT(name, fn, data)                                                                     \
    if (!export_fn(env, exports, name, fn, data))                                                  \
    return NULL
    EXPORT("setShadows", set_shadows, 0);
    EXPORT("setPartShadows", set_shadows, 1);
    EXPORT("resetPartShadows", part_action, 0);
    EXPORT("shadowTarget", part_action, 1);
    EXPORT("resetShadows", reset_shadows, 0);
    EXPORT("shadowCSS", shadow_css, 0);
    EXPORT("shadowPreset", shadow_preset, 0);
    EXPORT("create", create, 0);
    EXPORT("dispose", dispose, 0);
    EXPORT("makeNode", make_node, 0);
    EXPORT("carouselSlots", carousel_slots, 0);
    EXPORT("carouselSlot", carousel_slot, 0);
    EXPORT("supportsNotificationCardStyle", supports_notification_card_style, 0);
    EXPORT("setNotificationCardStyle", set_notification_card_style, 0);
    EXPORT("supportsNotificationCloseStyle", supports_notification_close_style, 0);
    EXPORT("setNotificationCloseStyle", set_notification_close_style, 0);
    EXPORT("notificationAutoHide", notification_auto_hide, 0);
    EXPORT("supportsButtonFocus", supports_button_focus, 0);
    EXPORT("setButtonFocus", set_button_focus, 0);
    EXPORT("supportsButtonPaint", supports_button_paint, 0);
    EXPORT("setButtonPaint", set_button_paint, 0);
    EXPORT("buttonGroupVersions", button_group_versions, 0);
    EXPORT("configureButtonGroup", configure_button_group, 0);
    EXPORT("setButtonGroupSelection", set_button_group_selection, 0);
    EXPORT("getButtonGroupSelection", get_button_group_selection, 0);
    EXPORT("pollButtonGroup", poll_button_group_notification, 0);
    EXPORT("interactionNotificationCategories", interaction_notification_categories, 0);
    EXPORT("pollInteractionNotificationV1", poll_interaction_notification_v1, 0);
    EXPORT("pollInputSubmitDispatchEvent", poll_input_submit_dispatch_event, 0);
    EXPORT("pollDialogDispatchEvent", poll_dialog_dispatch_event, 0);
    EXPORT("pollMenuDispatchEvent", poll_menu_dispatch_event, 0);
    EXPORT("pollCommandDispatchEvent", poll_command_dispatch_event, 0);
    EXPORT("pollTypedDispatchEvent", poll_typed_dispatch_event, 0);
    EXPORT("typedDispatchCategories", typed_dispatch_categories, 0);
    EXPORT("pollBooleanDispatchEvent", poll_boolean_dispatch_event, 0);
    EXPORT("booleanChangeCallbacksSupported", boolean_change_callbacks_supported, 0);
    EXPORT("setNotificationAutoHide", set_notification_auto_hide, 0);
    EXPORT("notificationActions", notification_actions, 0);
    EXPORT("notificationAction", notification_action, 0);
    EXPORT("notificationSlots", notification_slots, 0);
    EXPORT("notificationSlotKind", notification_slot_kind, 0);
    EXPORT("notificationSlot", notification_slot, 0);
    EXPORT("attachmentSlots", attachment_slots, 0);
    EXPORT("attachmentSlot", attachment_slot, 0);
    EXPORT("nodeId", node_id, 0);
    EXPORT("removeNode", remove_node, 0);
    EXPORT("setText", set_text, 0);
    EXPORT("setGap", set_num, 1);
    EXPORT("setVariant", set_num, 2);
    EXPORT("setSize", set_num, 3);
    EXPORT("setDesignSize", set_num, 14);
    EXPORT("supportsResponsiveNotifications", supports_responsive_notifications, 0);
    EXPORT("setResponsiveNotifications", set_responsive_notifications, 0);
    EXPORT("setStepperWrappedFill", set_stepper_wrapped_fill, 0);
    EXPORT("setStepperCenteredFill", set_stepper_centered_fill, 0);
    EXPORT("supportsStepperWrappedFill", supports_stepper_wrapped_fill, 0);
    EXPORT("supportsStepperCenteredFill", supports_stepper_centered_fill, 0);
    EXPORT("setStepperFill", set_stepper_fill, 0);
    EXPORT("supportsStepperFill", supports_stepper_fill, 0);
    EXPORT("setStepperVisual", set_stepper_visual, 0);
    EXPORT("setAvatarIdentity", set_avatar_identity, 0);
    EXPORT("setAvatarPlaceholder", set_avatar_placeholder, 0);
    EXPORT("setRounding", set_num, 4);
    EXPORT("setDisabled", set_num, 5);
    EXPORT("setDetail", set_detail, 0);
    EXPORT("setOpen", set_num, 8);
    EXPORT("setSelected", set_selected, 0);
    EXPORT("getSelected", get_selected, 0);
    EXPORT("supportsCarouselNavigation", supports_carousel_navigation, 0);
    EXPORT("carouselAdjacent", carousel_navigation, 0);
    EXPORT("carouselStep", carousel_navigation, 1);
    EXPORT("setChecked", set_num, 6);
    EXPORT("supportsRadioPaint", supports_radio_paint, 0);
    EXPORT("setRadioPaint", set_radio_paint, 0);
    EXPORT("supportsCarouselAxis", supports_carousel_axis, 0);
    EXPORT("supportsCarouselControlSizes", supports_carousel_control_sizes, 0);
    EXPORT("setCarouselControlSizes", set_carousel_control_sizes, 0);
    EXPORT("supportsCarouselControls", supports_carousel_controls, 0);
    EXPORT("setCarouselControls", set_carousel_controls, 0);
    EXPORT("supportsCarouselLooping", supports_carousel_looping, 0);
    EXPORT("setCarouselLooping", set_carousel_looping, 0);
    EXPORT("setCarouselAxis", set_carousel_axis, 0);
    EXPORT("supportsCarouselFit", supports_carousel_fit, 0);
    EXPORT("setCarouselFit", set_carousel_fit, 0);
    EXPORT("supportsCarouselBasis", supports_carousel_basis, 0);
    EXPORT("setCarouselBasis", set_carousel_basis, 0);
    EXPORT("supportsRadioMotion", supports_radio_motion, 0);
    EXPORT("supportsRadioItemContent", supports_radio_item_content, 0);
    EXPORT("setRadioItemContent", set_radio_item_content, 0);
    EXPORT("setRadioMotion", set_radio_motion, 0);
    EXPORT("supportsRadioTabIndex", supports_radio_tab_index, 0);
    EXPORT("setRadioTabIndex", set_radio_tab_index, 0);
    EXPORT("supportsKbdStyle", supports_kbd_style, 0);
    EXPORT("setKbdStyle", set_kbd_style, 0);
    EXPORT("supportsKbdStroke", supports_kbd_stroke, 0);
    EXPORT("setKbdStroke", set_kbd_stroke, 0);
    EXPORT("supportsRadioTooltip", supports_radio_tooltip, 0);
    EXPORT("setRadioTooltip", set_radio_tooltip, 0);
    EXPORT("setValue", set_num, 7);
    EXPORT("setRange", set_range, 0);
    EXPORT("getChecked", get_state, 1);
    EXPORT("getValue", get_state, 2);
    EXPORT("getText", get_state, 3);
    EXPORT("textInput", queue_text, 0);
    EXPORT("setCustomRounding", set_round, 0);
    EXPORT("setHoverRgba", set_hover, 0);
    EXPORT("pointer", pointer, 0);
    EXPORT("pointerButton", pointer_button, 0);
    EXPORT("key", key_input, 0);
    EXPORT("step", step, 0);
    EXPORT("poll", poll, 0);
    EXPORT("pollNotificationV1", poll_notification_v1, 0);
    EXPORT("pollValueNotificationV1", poll_value_notification_v1, 0);
    EXPORT("pollComponentNotificationV1", poll_component_notification_v1, 0);
    EXPORT("attachmentActions", attachment_actions, 0);
    EXPORT("supportsTreeRowActivation", supports_tree_row_activation, 0);
    EXPORT("setTreeRowActivation", set_tree_row_activation, 0);
    EXPORT("supportsInputSubmit", supports_input_submit, 0);
    EXPORT("setInputSubmit", set_input_submit, 0);
    EXPORT("dialogActionNotifications", dialog_action_notifications, 0);
    EXPORT("pollDialogActionNotificationV1", poll_dialog_action_notification_v1, 0);
    EXPORT("dialogCloseNotifications", dialog_close_notifications, 0);
    EXPORT("pollDialogNotificationV1", poll_dialog_notification_v1, 0);
    EXPORT("comboboxNotifications", combobox_notifications, 0);
    EXPORT("comboboxCallbackNotifications", combobox_notifications, 0);
    EXPORT("pollComboboxNotificationV1", poll_combobox_notification_v1, 0);
    EXPORT("menuCommandNotifications", menu_command_notifications, 0);
    EXPORT("pollMenuCommandNotificationV1", poll_menu_command_notification_v1, 0);
#ifdef CUI_NODE_NOTIFICATION_TESTS
    EXPORT("testNotificationFrame", notification_frame_fixture, 0);
#endif
    EXPORT("run", run_app, 0);
    EXPORT("bounds", bounds, 0);
    EXPORT("dropdownBounds", dropdown_bounds, 0);
    EXPORT("numericBounds", numeric_bounds, 0);
    EXPORT("setAnchor", set_anchor, 0);
    EXPORT("setVisualSize", set_visual, 0);
    EXPORT("getOpen", get_state, 4);
    EXPORT("setTotal", set_num, 9);
    EXPORT("setScrollExtent", set_scroll_extent, 0);
    EXPORT("scroll", queue_scroll, 0);
    EXPORT("setStepStatus", set_num, 10);
    EXPORT("setAttachmentStatus", set_num, 11);
    EXPORT("setColor", set_num, 12);
    EXPORT("getColor", get_state, 5);
    EXPORT("setImage", set_image, 0);
    EXPORT("resizableBounds", resizable_bounds, 0);
    EXPORT("setTextFormat", set_num, 13);
    EXPORT("selectText", select_text, 0);
    EXPORT("getSelection", get_state, 6);
    EXPORT("commandBounds", keyed_bounds, 0);
    EXPORT("virtualBounds", keyed_bounds, 1);
    EXPORT("setSelectionMode", table_selection_mode, 0);
    EXPORT("themePresets", theme_presets, 0);
    EXPORT("setThemePreset", set_theme_preset, 0);
    EXPORT("getThemePreset", get_theme_preset, 0);
    EXPORT("setRootPadding", set_root_padding, 0);
    EXPORT("setClipboard", set_clipboard, 0);
    EXPORT("getClipboard", get_clipboard, 0);
    EXPORT("startSpeech", speech_control, 0);
    EXPORT("finishSpeech", speech_control, 1);
    EXPORT("reportSpeech", speech_report, 0);
    EXPORT("getSpeech", get_state, 7);
    EXPORT("questionConfig", question_config, 0);
    EXPORT("questionState", question_state, 0);
    EXPORT("choiceSelected", choice_selected, 0);
    EXPORT("nextQuestion", question_move, 0);
    EXPORT("previousQuestion", question_move, 1);
    EXPORT("submitQuestion", question_move, 2);
    EXPORT("querySettings", settings_query, 0);
    EXPORT("pageSettings", settings_page, 0);
    EXPORT("selectSettings", settings_change_page, 0);
    EXPORT("resetSettings", settings_change_page, 1);
    EXPORT("boundsSettings", settings_bounds, 0);
    EXPORT("activateDock", dock_activate, 0);
    EXPORT("moveDock", dock_move, 0);
    EXPORT("activeDock", dock_active, 0);
    EXPORT("boundsDock", dock_bounds, 0);
    EXPORT("serializeDock", dock_serialize, 0);
    EXPORT("setChart", set_chart, 0);
    EXPORT("setChartKind", chart_kind, 0);
    EXPORT("getChart", get_chart, 0);
    EXPORT("setPlot", set_plot, 0);
    EXPORT("getPlot", get_plot, 0);
    EXPORT("setMatrix", set_matrix, MATRIX_POSITIONAL);
    EXPORT("setMatrixKeyed", set_matrix, MATRIX_KEYED);
    EXPORT("setMatrixCapacity", set_matrix, MATRIX_CAPACITY);
    EXPORT("maxMatrixCapacity", max_matrix_capacity, 0);
    EXPORT("supportsKeyedDataTable", supports_keyed_data_table, 0);
    EXPORT("supportsDataTableInteractions", supports_data_table_interactions, 0);
    EXPORT("setDataTableInteractions", set_data_table_interactions, 3);
    EXPORT("supportsTableColumns", supports_table_columns, 0);
    EXPORT("configureTableColumns", configure_table_columns, 3);
    EXPORT("getTableColumnLayout", get_table_column_layout, 3);
    EXPORT("supportsTableColumnEvents", supports_table_column_events, 0);
    EXPORT("setTableColumnEvents", set_table_column_events, 3);
    EXPORT("supportsTableColumnPinning", supports_table_column_pinning, 0);
    EXPORT("pinTableColumns", pin_table_columns, 3);
    EXPORT("supportsTableContent", supports_table_content, 0);
    EXPORT("tableContent", table_content, 0);
    EXPORT("supportsTableLoading", supports_table_loading, 0);
    EXPORT("setTableLoading", set_table_loading, 3);
    EXPORT("tablePinnedColumnCount", table_pinned_column_count, 2);
    EXPORT("supportsTableRowHeaders", supports_table_row_headers, 0);
    EXPORT("configureTableRowHeaders", configure_table_row_headers, 4);
    EXPORT("tableRowHeaderBounds", table_row_header_bounds, 3);
    EXPORT("supportsTableRowHeaderEvents", supports_table_row_header_events, 0);
    EXPORT("setTableRowHeaderEvents", set_table_row_header_events, 3);
    EXPORT("supportsTableMultiSelection", supports_table_multi_selection, 0);
    EXPORT("configureTableMultiSelection", configure_table_multi_selection, 3);
    EXPORT("getTableSelectionSet", get_table_selection_set, 3);
    EXPORT("replaceTableSelectionSet", replace_table_selection_set, 3);
    EXPORT("setTableSelectionSetEvents", set_table_selection_set_events, 3);
    EXPORT("supportsDataTablePaging", supports_data_table_paging, 0);
    EXPORT("configureDataTableLoadMore", configure_data_table_load_more, 0);
    EXPORT("pollDataTableLoadMore", poll_data_table_load_more, 0);
    EXPORT("getMatrixCell", get_matrix_cell, 0);
    EXPORT("getMatrixState", matrix_state, 0);
    EXPORT("matrixCellBounds", matrix_bounds, 0);
    EXPORT("matrixHeaderBounds", matrix_bounds, 1);
    EXPORT("setWindowVisible", set_window_visible, 0);
    EXPORT("getWindowVisible", get_window_visible, 0);
    EXPORT("setFontFallbacks", set_font_fallbacks, 0);
    EXPORT("fontPlaceholdersSupported", font_placeholders_supported, 0);
    EXPORT("setFontPlaceholders", set_font_placeholders, 0);
    EXPORT("setTime", set_temporal, 1);
    EXPORT("getTime", get_temporal, 1);
    EXPORT("setDate", set_temporal, 2);
    EXPORT("getDate", get_temporal, 2);
    EXPORT("colorBounds", specialized_bounds, 1);
    EXPORT("dayBounds", specialized_bounds, 2);
    EXPORT("close", close_app, 0);
    EXPORT("sliderModel", slider_model, 0);
    EXPORT("timeFieldLocalized", time_field_localized, 0);
    EXPORT("skeletonPresentation", skeleton_presentation, 0);
    EXPORT("spinnerIconResource", spinner_icon_resource, 0);
    EXPORT("supportsTextDefaults", supports_text_defaults, 0);
    EXPORT("setTextDefaults", set_text_defaults, 0);
    EXPORT("spinnerPresentation", spinner_presentation, 0);
    EXPORT("popoverOptions", popover_options, 0);
    EXPORT("inputLayout", input_layout, 0);
    EXPORT("supportsEditShortcuts", supports_edit_shortcuts, 0);
    EXPORT("setSuppressedEditKeys", set_suppressed_edit_keys, 0);
    EXPORT("textareaLayout", textarea_layout, 0);
    EXPORT("dialogOptions", dialog_options, 0);
    EXPORT("dialogSlot", dialog_slot, 0);
    EXPORT("paginationOptions", pagination_options, 0);
    EXPORT("ratingOptions", rating_options, 0);
    EXPORT("attachmentOptions", attachment_options, 0);
    EXPORT("disclosureOptions", disclosure_options, 0);
    EXPORT("disclosureHeadingOptions", disclosure_heading_options, 0);
    EXPORT("virtualRowsOptions", virtual_rows_options, 0);
    EXPORT("supportsVirtualListAxis", supports_virtual_list_axis, 0);
    EXPORT("setVirtualListAxis", set_virtual_list_axis, 0);
    EXPORT("paginationCustomSize", pagination_custom_size, 0);
    EXPORT("iconResource", icon_resource, 0);
    EXPORT("iconNode", icon_node, 0);
    EXPORT("configuredBadge", configured_badge, 0);
#undef EXPORT
    return exports;
}
NAPI_MODULE(NODE_GYP_MODULE_NAME, init)
