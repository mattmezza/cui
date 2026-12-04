/* SPDX-License-Identifier: MIT */
#include "../../backends/sdl3/cui_sdl3_timed_frames_internal.h"
#include "cui/cui_sdl3.h"
#include "cui_bridge_internal.h"
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
#include <SDL3/SDL.h>
#endif
#include <stdlib.h>
#include <string.h>

enum { BRIDGE_FONT_FACE_LIMIT = 64 };
typedef struct {
    cui_font *font;
    cui_sdl3 *host;
    uint64_t font_face_keys[BRIDGE_FONT_FACE_LIMIT];
    size_t font_face_count;
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    cui_accessibility *accessibility;
    Uint32 accessibility_wake_event;
#endif
} bridge_native;

#ifdef CUI_BRIDGE_WITH_ACCESSKIT
static void bridge_accessibility_wake(void *user) {
    const bridge_native *native = user;
    /* Add directly to the thread-safe SDL queue without running app filters
     * or watches under the adapter lock. The copied event has no pointers. */
    SDL_Event event = {.type = native->accessibility_wake_event};
    (void)SDL_PeepEvents(&event, 1, SDL_ADDEVENT, 0, 0);
}

static void bridge_accessibility_close(bridge_native *native) {
    cui_accessibility_destroy(native->accessibility);
    native->accessibility = NULL;
}

static void bridge_accessibility_publish(bridge_native *native, cui_context *ui) {
    if (!cui_sdl3_is_visible(native->host))
        return;
    cui_accessibility_window window;
    if (!cui_sdl3_accessibility_window(native->host, &window))
        return;
    if (!native->accessibility) {
        const char *driver = SDL_GetCurrentVideoDriver();
        if (!driver || (strcmp(driver, "x11") != 0 && strcmp(driver, "wayland") != 0))
            return;
        if (!native->accessibility_wake_event)
            native->accessibility_wake_event = SDL_RegisterEvents(1);
        if (!native->accessibility_wake_event)
            return;
        const cui_accessibility_options_v1 options = {.version = CUI_ACCESSIBILITY_OPTIONS_V1,
                                                      .flags = CUI_ACCESSIBILITY_ENABLE_NUMERIC};
        native->accessibility = cui_accessibility_create_with_options_v1(
            (cui_accessibility_config){.wake = bridge_accessibility_wake, .user = native},
            sizeof(options), &options);
        if (native->accessibility && cui_set_text_input_value_capacity_v1(ui, 4096))
            cui_invalidate(ui);
    }
    if (native->accessibility)
        (void)cui_accessibility_update(native->accessibility, ui, window);
}
#endif

static bool bridge_set_font_placeholders(void *user, bool enabled) {
    bridge_native *native = user;
    return cui_font_set_missing_glyph_policy(
        native->font, enabled ? CUI_FONT_MISSING_GLYPH_PLACEHOLDER : CUI_FONT_MISSING_GLYPH_ERROR);
}

static cui_bridge_status bridge_sdl_draw_v2_options(cui_bridge_app *app,
                                                    cui_frame_v2_options *out) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    cui_sdl3_v2_info info = {.size = sizeof info};
    cui_error error = cui_sdl3_query_v2(native->host, &info);
    if (error == CUI_ERROR_CAPACITY)
        return CUI_BRIDGE_CAPACITY;
    if (error != CUI_OK || !(info.draw.features & CUI_DRAW_V2_FEATURE_BACKGROUNDS))
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    *out = (cui_frame_v2_options){.size = sizeof *out,
                                  .support = info.draw,
                                  .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_sdl_draw_v2_render(cui_bridge_app *app,
                                                   const cui_draw_list_v2 *list) {
    bridge_native *native = app->native;
    (void)cui_sdl3_set_cursor(native->host, cui_pointer_cursor(app->ui));
    cui_error error = cui_sdl3_render_v2(native->host, list, app->theme.background, NULL);
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    if (error == CUI_OK)
        bridge_accessibility_publish(native, app->ui);
#endif
    if (error == CUI_ERROR_CAPACITY)
        return CUI_BRIDGE_CAPACITY;
    return error == CUI_OK ? CUI_BRIDGE_OK : CUI_BRIDGE_CORE_ERROR;
}

static cui_bridge_status bridge_sdl_register_font_face(void *user, cui_text_style style,
                                                       const char *path, uint16_t collection_index,
                                                       uint16_t named_instance,
                                                       const cui_bridge_font_axis_v1 *axes,
                                                       uint32_t count) {
    bridge_native *native = user;
    _Static_assert(CUI_TEXT_WEIGHT_COUNT <= 16, "four bits for native font weight");
    const uint64_t key = ((uint64_t)style.family << 6) | (uint64_t)style.weight |
                         ((uint64_t)style.italic << 4) | ((uint64_t)style.monospace << 5);
    size_t slot = 0;
    while (slot < native->font_face_count && native->font_face_keys[slot] != key)
        ++slot;
    if (slot == BRIDGE_FONT_FACE_LIMIT)
        return CUI_BRIDGE_CAPACITY;
    _Static_assert((int)CUI_BRIDGE_FONT_AXIS_MAX_V1 == (int)CUI_FONT_AXIS_MAX, "font axis limit");
    cui_font_axis coordinates[CUI_FONT_AXIS_MAX];
    for (uint32_t i = 0; i < count; ++i)
        coordinates[i] = (cui_font_axis){.tag = axes[i].tag, .value = axes[i].value};
    const cui_font_face_index face = {collection_index, named_instance};
    if (!cui_font_register_style_face(native->font, style, path, face, count ? coordinates : NULL,
                                      count))
        return CUI_BRIDGE_CORE_ERROR;
    if (slot == native->font_face_count)
        native->font_face_keys[native->font_face_count++] = key;
    return CUI_BRIDGE_OK;
}

static bool bridge_sdl_appearance(void *user, cui_platform_appearance *appearance) {
    bridge_native *native = user;
    return native && cui_sdl3_appearance(native->host, appearance);
}
static bool bridge_sdl_observe_accessibility_preferences(void *user, bool enabled) {
    bridge_native *native = user;
    if (!native)
        return false;
    return enabled ? cui_sdl3_observe_accessibility_preferences_v1(native->host)
                   : cui_sdl3_stop_observing_accessibility_preferences_v1(native->host);
}
static bool bridge_sdl_accessibility_preferences(void *user,
                                                 cui_platform_accessibility_preferences_v1 *out) {
    bridge_native *native = user;
    return native && cui_sdl3_accessibility_preferences_v1(native->host, out);
}

cui_bridge_status cui_bridge_native_create(cui_bridge_app *app, const char *title,
                                           const char *font_path, cui_config *config,
                                           bool initially_hidden) {
    if (!font_path || !font_path[0])
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_native *native = calloc(1, sizeof(*native));
    if (!native)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    app->native = native;
    native->font = cui_font_open(font_path);
    if (!native->font)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    native->host = cui_sdl3_create_with_options(
        title && title[0] ? title : "CUI Bridge", (int)app->width, (int)app->height, native->font,
        (cui_sdl3_window_options){.initially_hidden = initially_hidden});
    if (!native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    app->native_draw_v2_options = bridge_sdl_draw_v2_options;
    app->native_draw_v2_render = bridge_sdl_draw_v2_render;
    app->native_appearance = bridge_sdl_appearance;
    app->native_observe_accessibility_preferences = bridge_sdl_observe_accessibility_preferences;
    app->native_accessibility_preferences = bridge_sdl_accessibility_preferences;
    app->edit_clipboard = cui_sdl3_clipboard_interface(native->host);
    app->register_font_face = bridge_sdl_register_font_face;
    if (bridge_set_font_placeholders(native, false))
        app->set_font_placeholders = bridge_set_font_placeholders;
    config->measure = cui_font_measure;
    config->measure_styled = cui_font_measure_styled;
    config->text_capabilities = cui_font_text_capabilities();
    config->text_geometry = cui_font_text_geometry;
    config->text_geometry_line = cui_font_text_geometry_line;
    config->font_metrics = cui_font_get_metrics;
    app->text_line_baseline = cui_font_text_line_baseline;
    config->measure_user = native->font;
    return CUI_BRIDGE_OK;
}
void cui_bridge_native_destroy(cui_bridge_app *app) {
    if (!app || !app->native)
        return;
    bridge_native *native = app->native;
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    bridge_accessibility_close(native);
#endif
    cui_sdl3_destroy(native->host);
    cui_font_close(native->font);
    free(native);
    app->native = NULL;
    app->edit_clipboard = (cui_platform){0};
}
cui_bridge_status cui_bridge_native_poll(cui_bridge_app *app) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    if (!cui_sdl3_poll(native->host, app->ui))
        return CUI_BRIDGE_CLOSED;
    cui_sdl3_size(native->host, &app->width, &app->height);
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    if (native->accessibility) {
        if (cui_sdl3_is_visible(native->host))
            (void)cui_accessibility_drain(native->accessibility, app->ui);
        else
            bridge_accessibility_close(native);
    }
#endif
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_native_render(cui_bridge_app *app, const cui_draw_list *list) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    (void)cui_sdl3_set_cursor(native->host, cui_pointer_cursor(app->ui));
    bool rendered = cui_sdl3_render(native->host, list, app->theme.background);
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    if (rendered)
        bridge_accessibility_publish(native, app->ui);
#endif
    return rendered ? CUI_BRIDGE_OK : CUI_BRIDGE_CORE_ERROR;
}
cui_bridge_status cui_bridge_native_set_font_fallbacks(cui_bridge_app *app,
                                                       const char *const *paths, uint32_t count) {
    bridge_native *native = app->native;
    if (!native || !native->font)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_font_register_fallbacks(native->font, paths, count) ? CUI_BRIDGE_OK
                                                                   : CUI_BRIDGE_CORE_ERROR;
}
cui_bridge_status cui_bridge_native_clipboard_set(cui_bridge_app *app, cui_str text) {
    cui_platform platform = app->edit_clipboard;
    if (!(platform.capabilities & CUI_PLATFORM_CLIPBOARD) || !platform.clipboard_set)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return platform.clipboard_set(platform.user, text) ? CUI_BRIDGE_OK : CUI_BRIDGE_CORE_ERROR;
}
cui_bridge_status cui_bridge_native_clipboard_get(cui_bridge_app *app, char *out, uint32_t capacity,
                                                  uint32_t *length) {
    cui_platform platform = app->edit_clipboard;
    if (!(platform.capabilities & CUI_PLATFORM_CLIPBOARD) || !platform.clipboard_get)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    cui_str text = platform.clipboard_get(platform.user);
    if (!text.data)
        return CUI_BRIDGE_CORE_ERROR;
    if (text.length > 65536 || text.length > UINT32_MAX)
        return CUI_BRIDGE_CAPACITY;
    if (capacity <= text.length)
        return CUI_BRIDGE_CAPACITY;
    memcpy(out, text.data, text.length);
    out[text.length] = '\0';
    *length = (uint32_t)text.length;
    return CUI_BRIDGE_OK;
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_run_callback callback;
    void *user;
    cui_bridge_status status;
} bridge_run;
static bool bridge_run_init(void *user, int argc, char **argv, cui_sdl3 **host, cui_context **ui) {
    (void)argc;
    (void)argv;
    bridge_run *run = user;
    bridge_native *native = run->app->native;
    *host = native ? native->host : NULL;
    *ui = run->app->ui;
    return *host && *ui;
}
static int bridge_run_frame(void *user, cui_sdl3 *host, cui_context *ui) {
    bridge_run *run = user;
    float dt = cui_sdl3_frame_delta(host);
    if (dt > 1)
        dt = 1;
    run->status = cui_bridge_step(run->app, dt);
    if (run->status == CUI_BRIDGE_OK && run->app->presentation_wake_seconds > 0)
        cui_sdl3_request_timed_frame(host);
    if (run->status == CUI_BRIDGE_OK && run->callback) {
        run->app->run_dispatching = true;
        run->status = run->callback(run->user);
        run->app->run_dispatching = false;
    }
    if (run->callback && run->status == CUI_BRIDGE_OK)
        cui_invalidate(ui); /* Preserve continuous high-level run/dispatch cadence. */
    if (run->app->closed && run->status == CUI_BRIDGE_OK)
        run->status = CUI_BRIDGE_CLOSED;
    return run->status == CUI_BRIDGE_OK ? 0 : run->status == CUI_BRIDGE_CLOSED ? 1 : -1;
}
static void bridge_run_quit(void *user, bool success) {
    bridge_run *run = user;
    if (run->status == CUI_BRIDGE_OK)
        run->status = success ? CUI_BRIDGE_CLOSED : CUI_BRIDGE_CORE_ERROR;
    run->app->closed = true;
    cui_bridge_native_destroy(run->app);
}
cui_bridge_status cui_bridge_native_run(cui_bridge_app *app, cui_bridge_run_callback callback,
                                        void *user) {
    bridge_run run = {.app = app, .callback = callback, .user = user, .status = CUI_BRIDGE_OK};
    int result = cui_sdl3_run(
        0, NULL, (cui_sdl3_app){&run, bridge_run_init, bridge_run_frame, bridge_run_quit});
    return result && run.status == CUI_BRIDGE_OK ? CUI_BRIDGE_CORE_ERROR : run.status;
}

cui_bridge_status cui_bridge_native_set_window_visible(cui_bridge_app *app, uint32_t visible) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    if (!cui_sdl3_set_visible(native->host, visible != 0))
        return CUI_BRIDGE_CORE_ERROR;
#ifdef CUI_BRIDGE_WITH_ACCESSKIT
    if (!visible)
        bridge_accessibility_close(native);
#endif
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_native_get_window_visible(cui_bridge_app *app, uint32_t *visible) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    *visible = cui_sdl3_is_visible(native->host) ? 1u : 0u;
    return CUI_BRIDGE_OK;
}

_Static_assert((int)CUI_SDL3_CLOSE_NATIVE_WINDOW_V1 == (int)CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1 &&
                   (int)CUI_SDL3_CLOSE_PLATFORM_QUIT_V1 ==
                       (int)CUI_BRIDGE_WINDOW_CLOSE_PLATFORM_QUIT_V1 &&
                   (int)CUI_SDL3_CLOSE_HOST_ACTION_V1 ==
                       (int)CUI_BRIDGE_WINDOW_CLOSE_HOST_ACTION_V1,
               "SDL and bridge close causes must agree");
cui_bridge_status cui_bridge_native_set_window_close_guard(cui_bridge_app *app, bool enabled) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_sdl3_set_close_guard_v1(native->host, enabled) ? CUI_BRIDGE_OK
                                                              : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status
cui_bridge_native_get_window_close_request(cui_bridge_app *app,
                                           cui_bridge_window_close_request_v1 *out) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    cui_sdl3_close_request_v1 request;
    if (!cui_sdl3_get_close_request_v1(native->host, &request))
        return CUI_BRIDGE_EMPTY;
    *out = (cui_bridge_window_close_request_v1){.request_id = request.request_id,
                                                .reason = (uint32_t)request.reason};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_native_resolve_window_close_request(cui_bridge_app *app,
                                                                 uint64_t request_id, bool allow) {
    bridge_native *native = app->native;
    if (!native || !native->host)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_sdl3_resolve_close_request_v1(native->host, request_id, allow)
               ? CUI_BRIDGE_OK
               : CUI_BRIDGE_INVALID_STATE;
}
