/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_plot_view.h"
#include "cui/cui_sdl3.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>

#define PLOT_ID 91
#define PLOT_WIDTH 200
#define PLOT_HEIGHT 100

typedef struct {
    cui_sdl3 *host;
    cui_context *ui;
    SDL_WindowID window;
    cui_plot_viewport viewport;
    unsigned activations;
} plot_scene;

static void activated(cui_context *ui, cui_id id, cui_plot_point point, void *user) {
    plot_scene *scene = user;
    assert(ui == scene->ui && id == PLOT_ID && isfinite(point.x) && isfinite(point.y));
    ++scene->activations;
}

static void frame(plot_scene *scene) {
    static unsigned char pixels[PLOT_WIDTH * PLOT_HEIGHT * 4];
    cui_theme theme = cui_theme_light();
    const cui_plot_viewport_options navigation = cui_plot_viewport_defaults();
    const cui_plot_view_options view = {
        .bitmap = {pixels, PLOT_WIDTH, PLOT_HEIGHT, PLOT_WIDTH * 4, 1},
        .name = {"Trend", 5},
        .interactive = true,
        .on_activate = activated,
        .user = scene,
    };
    assert(cui_sdl3_poll(scene->host, scene->ui));
    assert(cui_begin_frame(scene->ui, 320, 240, .016f));
    assert(cui_plot_viewport_reduce(scene->ui, PLOT_ID, &scene->viewport, navigation) ==
           CUI_PLOT_OK);
    assert(cui_plot_view(scene->ui, PLOT_ID, &theme, &view) == CUI_PLOT_OK);
    assert(cui_plot_viewport_bind(scene->ui, PLOT_ID, &scene->viewport, navigation));
    assert(cui_end_frame(scene->ui).count > 0 && cui_last_error(scene->ui) == CUI_OK);
}

static void key(plot_scene *scene, bool down, SDL_Keycode keycode, SDL_Keymod modifiers) {
    SDL_Event event = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP};
    event.key.windowID = scene->window;
    event.key.key = keycode;
    event.key.mod = modifiers;
    event.key.down = down;
    assert(SDL_PushEvent(&event));
}

static void wheel(plot_scene *scene, float x, float y, float delta) {
    SDL_Event event = {.type = SDL_EVENT_MOUSE_WHEEL};
    event.wheel.windowID = scene->window;
    event.wheel.mouse_x = x;
    event.wheel.mouse_y = y;
    event.wheel.y = delta;
    assert(SDL_PushEvent(&event));
}

static void mouse(plot_scene *scene, SDL_EventType type, float x, float y) {
    SDL_Event event = {.type = type};
    if (type == SDL_EVENT_MOUSE_MOTION) {
        event.motion.windowID = scene->window;
        event.motion.x = x;
        event.motion.y = y;
    } else {
        event.button.windowID = scene->window;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.x = x;
        event.button.y = y;
    }
    assert(SDL_PushEvent(&event));
}

static void finger(plot_scene *scene, SDL_EventType type, SDL_FingerID finger_id, float x,
                   float y) {
    SDL_Event event = {.type = type};
    event.tfinger.windowID = scene->window;
    event.tfinger.touchID = 1;
    event.tfinger.fingerID = finger_id;
    event.tfinger.x = x / 320;
    event.tfinger.y = y / 240;
    assert(SDL_PushEvent(&event));
}

static void input(plot_scene *scene, cui_event_type type, unsigned ordinal, unsigned modifiers,
                  bool consumed) {
    size_t count;
    const cui_event *events = cui_frame_events(scene->ui, &count);
    for (size_t i = 0; i < count; i++) {
        if (events[i].type != type)
            continue;
        if (ordinal) {
            --ordinal;
            continue;
        }
        assert(events[i].modifiers == modifiers);
        assert(cui_event_consumed(scene->ui, i) == consumed);
        return;
    }
    assert(!"missing translated event");
}

int main(void) {
    assert(SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE));
    plot_scene scene = {
        .host = cui_sdl3_create_with_options("SDL Plot gestures", 320, 240, NULL,
                                             (cui_sdl3_window_options){.initially_hidden = true}),
        .ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256}),
    };
    assert(scene.host && scene.ui);
    int window_count;
    SDL_Window **windows = SDL_GetWindows(&window_count);
    assert(windows && window_count == 1);
    scene.window = SDL_GetWindowID(windows[0]);
    SDL_free(windows);
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);

    assert(cui_plot_viewport_init(
               &scene.viewport, (cui_plot_scale){CUI_PLOT_LINEAR, 0, 100, 0, PLOT_WIDTH, false},
               (cui_plot_scale){CUI_PLOT_LINEAR, 0, 50, PLOT_HEIGHT, 0, false}) == CUI_PLOT_OK);
    frame(&scene);
    const cui_rect bounds = cui_bounds(scene.ui, PLOT_ID);
    const float x = bounds.x + 60, y = bounds.y + 55;
    assert(bounds.w == PLOT_WIDTH && bounds.h == PLOT_HEIGHT);

    /* The Ctrl release can already be queued when the first wheel is read.
     * The later unmodified step must remain available to the host. */
    key(&scene, true, SDLK_LCTRL, SDL_KMOD_LCTRL);
    wheel(&scene, x, y, 1);
    key(&scene, false, SDLK_LCTRL, SDL_KMOD_NONE);
    wheel(&scene, x, y, 4);
    frame(&scene);
    input(&scene, CUI_EVENT_SCROLL, 0, CUI_MOD_CTRL, true);
    input(&scene, CUI_EVENT_SCROLL, 1, 0, false);
    double anchor;
    assert(cui_plot_inverse(&scene.viewport.x, 60, &anchor) == CUI_PLOT_OK);
    assert(fabs(anchor - 30) < .0001);
    assert(fabs(scene.viewport.x.domain_max - scene.viewport.x.domain_min - 100 / exp(.064)) <
           .0001);

    /* Ctrl keeps the vertical axis when Shift is held too. */
    assert(cui_plot_viewport_reset(&scene.viewport) == CUI_PLOT_OK);
    key(&scene, true, SDLK_LSHIFT, SDL_KMOD_LSHIFT);
    key(&scene, true, SDLK_LCTRL, SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT);
    wheel(&scene, x, y, 1);
    key(&scene, false, SDLK_LCTRL, SDL_KMOD_LSHIFT);
    key(&scene, false, SDLK_LSHIFT, SDL_KMOD_NONE);
    frame(&scene);
    input(&scene, CUI_EVENT_SCROLL, 0, CUI_MOD_CTRL | CUI_MOD_SHIFT, true);
    assert(fabs(scene.viewport.x.domain_max - scene.viewport.x.domain_min - 100 / exp(.064)) <
           .0001);

    assert(cui_plot_viewport_reset(&scene.viewport) == CUI_PLOT_OK);
    key(&scene, true, SDLK_LSHIFT, SDL_KMOD_LSHIFT | SDL_KMOD_LALT);
    mouse(&scene, SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
    mouse(&scene, SDL_EVENT_MOUSE_MOTION, x + 8, y);
    key(&scene, false, SDLK_LSHIFT, SDL_KMOD_NONE);
    mouse(&scene, SDL_EVENT_MOUSE_MOTION, x + 20, y);
    mouse(&scene, SDL_EVENT_MOUSE_BUTTON_UP, x + 20, y);
    frame(&scene);
    input(&scene, CUI_EVENT_POINTER_DOWN, 0, CUI_MOD_SHIFT | CUI_MOD_ALT, true);
    input(&scene, CUI_EVENT_POINTER_MOVE, 0, CUI_MOD_SHIFT | CUI_MOD_ALT, true);
    input(&scene, CUI_EVENT_POINTER_MOVE, 1, 0, true);
    input(&scene, CUI_EVENT_POINTER_UP, 0, 0, true);
    assert(fabs(scene.viewport.x.domain_min + 10) < .0001 && !scene.viewport.dragging &&
           scene.activations == 0);

    /* Losing focus clears the snapshot even when no release arrives. */
    key(&scene, true, SDLK_LCTRL, SDL_KMOD_LCTRL);
    SDL_Event focus = {.type = SDL_EVENT_WINDOW_FOCUS_LOST};
    focus.window.windowID = scene.window;
    assert(SDL_PushEvent(&focus));
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    assert(SDL_PushEvent(&focus));
    wheel(&scene, x, y, 1);
    frame(&scene);
    input(&scene, CUI_EVENT_SCROLL, 0, 0, false);
    assert(fabs(scene.viewport.x.domain_min + 10) < .0001);

    /* Real SDL finger records still reach the existing shared pinch path. */
    assert(cui_plot_viewport_reset(&scene.viewport) == CUI_PLOT_OK);
    finger(&scene, SDL_EVENT_FINGER_DOWN, 11, x, y);
    finger(&scene, SDL_EVENT_FINGER_DOWN, 12, x + 40, y);
    finger(&scene, SDL_EVENT_FINGER_MOTION, 12, x + 80, y);
    finger(&scene, SDL_EVENT_FINGER_UP, 11, x, y);
    finger(&scene, SDL_EVENT_FINGER_UP, 12, x + 80, y);
    frame(&scene);
    assert(fabs(scene.viewport.x.domain_max - scene.viewport.x.domain_min - 50) < .001);
    assert(scene.activations == 0);

    cui_destroy(scene.ui);
    cui_sdl3_destroy(scene.host);
    return 0;
}
