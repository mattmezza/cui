/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_SPINNER_INTERNAL_H
#define CUI_BRIDGE_SPINNER_INTERNAL_H

_Static_assert(sizeof(cui_bridge_spinner_config_v1) == 100 &&
                   offsetof(cui_bridge_spinner_config_v1, pixels) == 16 &&
                   offsetof(cui_bridge_spinner_config_v1, rgba) == 28 &&
                   offsetof(cui_bridge_spinner_config_v1, easing) == 32 &&
                   offsetof(cui_bridge_spinner_config_v1, icon) == 36,
               "Spinner configuration V1 ABI");
_Static_assert(sizeof(cui_bridge_spinner_presentation_v1) == 40 &&
                   offsetof(cui_bridge_spinner_presentation_v1, frame_sequence) == 8 &&
                   offsetof(cui_bridge_spinner_presentation_v1, core_time) == 16 &&
                   offsetof(cui_bridge_spinner_presentation_v1, next_wake_seconds) == 24 &&
                   offsetof(cui_bridge_spinner_presentation_v1, phase) == 32,
               "Spinner presentation V1 ABI");
_Static_assert((int)CUI_BRIDGE_SPINNER_CUSTOM == (int)CUI_SPINNER_CUSTOM &&
                   (int)CUI_BRIDGE_SPINNER_XSMALL == (int)CUI_SPINNER_XSMALL &&
                   (int)CUI_BRIDGE_SPINNER_SMALL == (int)CUI_SPINNER_SMALL &&
                   (int)CUI_BRIDGE_SPINNER_MEDIUM == (int)CUI_SPINNER_MEDIUM &&
                   (int)CUI_BRIDGE_SPINNER_LARGE == (int)CUI_SPINNER_LARGE,
               "Bridge Spinner size mapping");

typedef struct {
    cui_bridge_spinner_config_v1 config;
    cui_loading_motion motion;
    cui_bridge_spinner_presentation_v1 presentation;
    cui_bridge_icon_handle_v1 artwork;
    bridge_icon_owned *resource;
    bool sampled;
} bridge_spinner_owned;

struct bridge_spinner_app {
    bool step_ok;
    uint32_t artwork_count;
    bridge_spinner_owned *nodes[];
};

static bridge_spinner_owned *bridge_spinner_node(const cui_bridge_app *app, uint32_t slot) {
    return app->spinners ? app->spinners->nodes[slot] : NULL;
}

static void bridge_spinner_release_artwork(cui_bridge_app *app, bridge_spinner_owned *owned) {
    if (owned->resource) {
        owned->resource->references--;
        owned->resource->spinner_references--;
        app->spinners->artwork_count--;
    }
}

static void bridge_spinner_remove(cui_bridge_app *app, uint32_t slot) {
    bridge_spinner_owned *owned = app ? bridge_spinner_node(app, slot) : NULL;
    if (owned) {
        bridge_spinner_release_artwork(app, owned);
        free(owned);
        app->spinners->nodes[slot] = NULL;
    }
}

uint32_t cui_bridge_spinner_versions(void) {
    return CUI_BRIDGE_SPINNER_V1;
}

uint32_t cui_bridge_spinner_config_size_v1(void) {
    return sizeof(cui_bridge_spinner_config_v1);
}

uint32_t cui_bridge_spinner_presentation_size_v1(void) {
    return sizeof(cui_bridge_spinner_presentation_v1);
}

static cui_bridge_status bridge_spinner_validate_node(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    return node->kind == CUI_BRIDGE_SPINNER ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

uint32_t cui_bridge_spinner_icon_resource_versions(void) {
    return cui_bridge_icon_versions() & 1u;
}

cui_bridge_status cui_bridge_spinner_set_icon_resource_v1(cui_bridge_app *app, cui_bridge_node node,
                                                          cui_bridge_icon_handle_v1 handle) {
    cui_bridge_status status = bridge_spinner_validate_node(app, node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_spinner_owned *owned = bridge_spinner_node(app, node.slot);
    if (!owned || !BRIDGE_SLIDER_SUPPORTED)
        return CUI_BRIDGE_INVALID_STATE;
    if ((!handle.slot) != (!handle.generation))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_icon_owned *resource = NULL;
    if (handle.slot) {
        status = bridge_icon_get(app, handle, &resource);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    if (resource == owned->resource)
        return CUI_BRIDGE_OK;
    bridge_spinner_release_artwork(app, owned);
    owned->resource = resource;
    owned->artwork = handle;
    if (resource) {
        resource->references++;
        resource->spinner_references++;
        app->spinners->artwork_count++;
    }
    owned->sampled = false;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_spinner_get_icon_resource_v1(cui_bridge_app *app, cui_bridge_node node,
                                                          cui_bridge_icon_handle_v1 *out) {
    cui_bridge_status status = bridge_spinner_validate_node(app, node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!BRIDGE_SLIDER_SUPPORTED)
        return CUI_BRIDGE_INVALID_STATE;
    const bridge_spinner_owned *owned = bridge_spinner_node(app, node.slot);
    if (!owned || !owned->resource)
        return CUI_BRIDGE_EMPTY;
    *out = owned->artwork;
    return CUI_BRIDGE_OK;
}

/* Bridge draw lists are consumed synchronously by step. Collect before
 * composing any node because several nodes may submit this same resource. */
static void bridge_spinner_collect_icons(cui_bridge_app *app) {
    if (!app->spinners || !app->spinners->artwork_count)
        return;
    for (uint32_t i = 0; i < app->icons->capacity; i++) {
        bridge_icon_owned *resource = app->icons->slots[i].value;
        if (resource && resource->spinner_references)
            cui_icon_state_collect(&resource->state);
    }
}

static cui_spinner_sizing bridge_spinner_sizing(const cui_bridge_spinner_config_v1 *config,
                                                float indicator) {
    if (indicator > 0)
        return (cui_spinner_sizing){.size = CUI_SPINNER_CUSTOM, .pixels = indicator};
    return (cui_spinner_sizing){.size = (cui_spinner_size)config->size,
                                .pixels = config->pixels,
                                .rem_size = config->rem_size};
}

static bool bridge_spinner_valid_size(const cui_bridge_spinner_config_v1 *config) {
    if (config->size > CUI_BRIDGE_SPINNER_LARGE ||
        (config->size == CUI_BRIDGE_SPINNER_CUSTOM ? config->rem_size != 0 : config->pixels != 0))
        return false;
    const cui_spinner_sizing sizing = bridge_spinner_sizing(config, 0);
    float pixels;
    return cui_spinner_resolve_size((cui_spinner_options){.sizing = &sizing}, &pixels);
}

static cui_bridge_status bridge_spinner_validate_config(const cui_bridge_spinner_config_v1 *config,
                                                        size_t *icon_length) {
    const uint32_t flags = CUI_BRIDGE_SPINNER_CUSTOM_COLOR | CUI_BRIDGE_SPINNER_REDUCED_MOTION;
    if (!config || config->struct_size != sizeof *config ||
        config->schema_version != CUI_BRIDGE_SPINNER_V1 || (config->flags & ~flags) ||
        (!(config->flags & CUI_BRIDGE_SPINNER_CUSTOM_COLOR) && config->rgba) ||
        !(config->duration >= 0 && config->duration <= 60) ||
        config->easing > CUI_BRIDGE_SPINNER_LINEAR || !bridge_spinner_valid_size(config))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const char *end = memchr(config->icon, 0, sizeof config->icon);
    if (!end)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *icon_length = (size_t)(end - config->icon);
    if (!*icon_length)
        return CUI_BRIDGE_OK;
    cui_bridge_status status =
        bridge_icon_bytes(config->icon, (uint32_t)*icon_length, CUI_BRIDGE_SPINNER_ICON_BYTES - 1);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_icon_query((cui_str){config->icon, *icon_length}) == CUI_ICON_EMBEDDED
               ? CUI_BRIDGE_OK
               : CUI_BRIDGE_INVALID_ARGUMENT;
}

static float bridge_spinner_period(float duration) {
    return duration ? duration : .8f;
}

cui_bridge_status cui_bridge_spinner_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  const cui_bridge_spinner_config_v1 *config) {
    size_t icon_length;
    cui_bridge_status status = bridge_spinner_validate_config(config, &icon_length);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_spinner_validate_node(app, handle);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_spinner_owned *owned = bridge_spinner_node(app, handle.slot);
    if (!owned) {
        owned = calloc(1, sizeof *owned);
        if (!owned)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        if (!app->spinners) {
            size_t slots = (size_t)app->max_nodes + 1;
            app->spinners = calloc(1, sizeof *app->spinners + slots * sizeof owned);
            if (!app->spinners) {
                free(owned);
                return CUI_BRIDGE_OUT_OF_MEMORY;
            }
        }
        app->spinners->nodes[handle.slot] = owned;
    }
    if (bridge_spinner_period(owned->config.duration) != bridge_spinner_period(config->duration) ||
        ((owned->config.flags ^ config->flags) & CUI_BRIDGE_SPINNER_REDUCED_MOTION))
        owned->motion = (cui_loading_motion){0};
    owned->config = *config;
    memset(owned->config.icon + icon_length, 0, sizeof owned->config.icon - icon_length);
    owned->sampled = false;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_spinner_get_config_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                   cui_bridge_spinner_config_v1 *out) {
    if (!out || out->struct_size != sizeof *out || out->schema_version != CUI_BRIDGE_SPINNER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_status status = bridge_spinner_validate_node(app, handle);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_spinner_owned *owned = bridge_spinner_node(app, handle.slot);
    if (!owned)
        return CUI_BRIDGE_EMPTY;
    *out = owned->config;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_spinner_get_presentation_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle,
                                                         cui_bridge_spinner_presentation_v1 *out) {
    if (!out || out->struct_size != sizeof *out || out->schema_version != CUI_BRIDGE_SPINNER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_status status = bridge_spinner_validate_node(app, handle);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_spinner_owned *owned = bridge_spinner_node(app, handle.slot);
    if (!owned || !owned->sampled || !app->spinners->step_ok ||
        owned->presentation.frame_sequence != app->last_core_frame)
        return CUI_BRIDGE_EMPTY;
    *out = owned->presentation;
    return CUI_BRIDGE_OK;
}

static float bridge_spinner_linear(float phase, void *user) {
    (void)user;
    return phase;
}

static bool bridge_spinner_paint_icon(cui_context *ui, cui_id id, const cui_theme *theme,
                                      float size, cui_color color, float radians, void *user) {
    bridge_spinner_owned *owned = user;
    cui_icon_options options = {.size = CUI_ICON_CUSTOM,
                                .custom_size = size,
                                .custom_color = true,
                                .color = color,
                                .custom_transform = true,
                                .transform = cui_icon_rotation(radians)};
    cui_icon_error error =
        owned->resource ? cui_icon(ui, id, theme, &owned->resource->state, options)
                        : cui_icon_named(ui, id, theme, cui_string(owned->config.icon), options);
    return error == CUI_ICON_OK;
}

static float bridge_spinner_indicator(const cui_bridge_app *app,
                                      const cui_bridge_node_record *node) {
    cui_design_metrics metrics;
    return cui_design_measure((cui_design_size)node->size, app->theme.font_size / 16, &metrics)
               ? metrics.indicator_size
               : 0;
}

static float bridge_legacy_spinner_size(const cui_bridge_node_record *node, float indicator) {
    return indicator > 0 ? indicator : node->visual_width > 0 ? node->visual_width : 16;
}

static bool bridge_measure_spinner_size(const cui_bridge_app *app,
                                        const cui_bridge_node_record *node, float *width) {
    const bridge_spinner_owned *owned = bridge_spinner_node(app, node->own_slot);
    const float indicator = bridge_spinner_indicator(app, node);
    if (!owned) {
        *width = bridge_legacy_spinner_size(node, indicator);
        return true;
    }
    const cui_spinner_sizing sizing = bridge_spinner_sizing(&owned->config, indicator);
    /* The Spinner uses the resolved size for both axes of its unconstrained Icon. */
    return cui_spinner_resolve_size((cui_spinner_options){.sizing = &sizing}, width);
}

static void bridge_render_spinner(cui_bridge_app *app, const cui_bridge_node_record *node) {
    bridge_spinner_owned *owned = bridge_spinner_node(app, node->own_slot);
    const float indicator = bridge_spinner_indicator(app, node);
    if (!owned) {
        const float extent = bridge_legacy_spinner_size(node, indicator);
        const float phase = cui_loading_phase(cui_frame_time(app->ui), .8f);
        cui_spinner(app->ui, node->id, &app->theme, extent, phase, false);
        return;
    }
    const cui_bridge_spinner_config_v1 *config = &owned->config;
    const uint32_t rgba = config->rgba;
    const cui_spinner_sizing sizing = bridge_spinner_sizing(config, indicator);
    cui_spinner_options options = {
        .sizing = &sizing,
        .now_seconds = cui_frame_time(app->ui),
        .duration = config->duration,
        .custom_color = (config->flags & CUI_BRIDGE_SPINNER_CUSTOM_COLOR) != 0,
        .reduced_motion = (config->flags & CUI_BRIDGE_SPINNER_REDUCED_MOTION) != 0,
        .color = {(uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8),
                  (uint8_t)rgba},
        .ease = config->easing == CUI_BRIDGE_SPINNER_LINEAR ? bridge_spinner_linear : NULL,
        .paint = owned->resource || config->icon[0] ? bridge_spinner_paint_icon : NULL,
        .paint_user = owned,
    };
    uint64_t frame = app->last_core_frame;
    cui_loading_motion motion = owned->motion;
    if (owned->presentation.frame_sequence < frame - 1)
        motion = (cui_loading_motion){0};
    cui_loading_motion_result result;
    if (!cui_spinner_ex(app->ui, node->id, &app->theme, &motion, options, &result)) {
        /* Like standalone Icon, broken resource artwork leaves its box
         * empty and does not stop the rest of the app's frame. */
        if (!owned->resource)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    if (cui_frame_paint_enabled(app->ui)) {
        owned->motion = motion;
        owned->sampled = true;
        owned->presentation = (cui_bridge_spinner_presentation_v1){
            .struct_size = sizeof owned->presentation,
            .schema_version = CUI_BRIDGE_SPINNER_V1,
            .frame_sequence = frame,
            .core_time = options.now_seconds,
            .next_wake_seconds = result.next_wake_seconds,
            .phase = result.phase,
        };
    }
}
#endif
