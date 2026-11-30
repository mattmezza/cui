/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_bridge_draw_v2.h"
#include "cui/cui_software.h"
#include <assert.h>
#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
#include <SDL3/SDL.h>
#endif

enum { WIDTH = 320, HEIGHT = 160 };

static cui_bridge_app *create(cui_bridge_backend backend, const char *font) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = backend,
                                        .width = WIDTH,
                                        .height = HEIGHT,
                                        .title_utf8 = "Retained Draw V2",
                                        .font_path_utf8 = font};
    const cui_bridge_window_options hidden = {
        .struct_size = sizeof hidden, .version = 1, .initially_hidden = 1};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create_with_window_options(
        &options, backend == CUI_BRIDGE_BACKEND_SDL ? &hidden : NULL, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node mount_button(cui_bridge_app *app, const char *label) {
    cui_bridge_node root, button;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "save", &button) == CUI_BRIDGE_OK);
    if (label)
        assert(cui_bridge_set_text(app, button, label) == CUI_BRIDGE_OK);
    const cui_bridge_button_paint_v1 paint = {.struct_size = sizeof paint,
                                              .schema_version = 1,
                                              .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1,
                                              .background_rgba = 0x2864b4ff};
    assert(cui_bridge_button_set_paint_v1(app, button, CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1,
                                          &paint) == CUI_BRIDGE_OK);
    return button;
}

static cui_bridge_rect button_bounds(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, button, &bounds) == CUI_BRIDGE_OK);
    assert(bounds.width > 0 && bounds.height > 0);
    return bounds;
}

static void click(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_rect bounds = button_bounds(app, button);
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void expect_empty(cui_bridge_app *app) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
}

static uint64_t expect_click(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK);
    assert(event.node.slot == button.slot && event.node.generation == button.generation);
    expect_empty(app);
    return event.frame_sequence;
}

static void test_software(void) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_NONE, NULL);
    cui_bridge_node button = mount_button(app, NULL);
    cui_software *renderer = cui_software_create(WIDTH, HEIGHT, NULL);
    cui_software_v2_info support = {.size = sizeof support};
    assert(renderer && cui_software_query_v2(renderer, &support) == CUI_OK);
    const cui_frame_v2_options options = {.size = sizeof options,
                                          .support = support.draw,
                                          .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    assert(cui_bridge_set_sdl_draw_v2(app, 1) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint64_t frame = expect_click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click(app, button);

    cui_frame_v2_options invalid = options;
    invalid.required_features |= UINT64_C(1) << 63;
    cui_draw_list_v2 list = {.count = 42};
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!list.commands && !list.count && !list.abi_version);
    expect_empty(app);
    invalid = options;
    invalid.command_bytes = 1;
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_CAPACITY);
    assert(!list.commands && !list.count && !list.abi_version);
    expect_empty(app);

    assert(cui_bridge_step_draw_v2(app, .016f, &options, &list) == CUI_BRIDGE_OK);
    assert(list.commands && list.count && list.abi_version == CUI_DRAW_ABI_V2);
    assert(list.required_features == CUI_DRAW_V2_FEATURE_BACKGROUNDS);
    assert(list.width == WIDTH && list.height == HEIGHT);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, &support.defaults) ==
           CUI_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, &support.defaults) ==
           CUI_OK);
    assert(expect_click(app, button) == frame + 2);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_empty(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, WIDTH - 1, HEIGHT - 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    assert(cui_software_render_v2(renderer, &list, (cui_color){0, 0, 0, 255}, NULL) == CUI_OK);
    const unsigned char *pixels = cui_software_pixels(renderer, NULL, NULL);
    cui_bridge_rect r = button_bounds(app, button);
    const unsigned char *center =
        pixels + ((unsigned)(r.y + r.height / 2) * WIDTH + (unsigned)(r.x + r.width / 2)) * 4;
    assert(center[0] == 40 && center[1] == 100 && center[2] == 180 && center[3] == 255);
    assert(cui_bridge_step_draw_v2(app, 0, NULL, &list) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!list.commands && !list.count);

    click(app, button);
    invalid = options;
    invalid.command_bytes = sizeof(cui_draw_command_v2);
    assert(cui_bridge_step_draw_v2(app, 0, &invalid, &list) == CUI_BRIDGE_CAPACITY);
    assert(!list.commands && !list.count);
    assert(expect_click(app, button) == frame + 5);
    assert(cui_bridge_step_draw_v2(app, 0, &options, &list) == CUI_BRIDGE_OK);
    expect_empty(app);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
static void test_sdl(const char *font) {
    cui_bridge_app *app = create(CUI_BRIDGE_BACKEND_SDL, font);
    cui_bridge_node button = mount_button(app, "Save changes");
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    const cui_frame_v2_options external = {.size = sizeof external};
    cui_draw_list_v2 list = {0};
    assert(cui_bridge_step_draw_v2(app, 0, &external, &list) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(!list.commands);
    assert(cui_bridge_set_sdl_draw_v2(app, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_sdl_draw_v2(app, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint32_t visible = 1;
    assert(cui_bridge_get_window_visible(app, &visible) == CUI_BRIDGE_OK && !visible);

    int count;
    SDL_Window **windows = SDL_GetWindows(&count);
    assert(windows && count == 1);
    SDL_Renderer *renderer = SDL_GetRenderer(windows[0]);
    SDL_free(windows);
    assert(renderer);
    SDL_Texture *target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 8, 8);
    assert(target && SDL_SetRenderTarget(renderer, target));
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_BACKEND_UNAVAILABLE);
    expect_empty(app);
    assert(SDL_SetRenderTarget(renderer, NULL));
    SDL_DestroyTexture(target);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    uint64_t frame = expect_click(app, button);
    assert(cui_bridge_set_sdl_draw_v2(app, 0) == CUI_BRIDGE_OK);
    click(app, button);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(expect_click(app, button) == frame + 1);
    cui_bridge_destroy(app);
}
#endif

int main(int argc, char **argv) {
    if (argc == 1)
        test_software();
#ifdef CUI_TEST_BRIDGE_DRAW_V2_SDL
    else
        test_sdl(argv[1]);
#else
    (void)argv;
#endif
    return 0;
}
