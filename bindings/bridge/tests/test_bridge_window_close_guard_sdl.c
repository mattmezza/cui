/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static SDL_WindowID window_id(void) {
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    assert(windows && count == 1);
    SDL_WindowID id = SDL_GetWindowID(windows[0]);
    SDL_free(windows);
    return id;
}

static void post_close(Uint32 kind, SDL_WindowID id) {
    SDL_Event event = {.type = kind};
    if (kind == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        event.window.windowID = id;
    assert(SDL_PushEvent(&event));
}

static void check_empty(cui_bridge_app *app) {
    cui_bridge_window_close_request_v1 sentinel = {37, 42, 99};
    assert(cui_bridge_get_window_close_request_v1(app, sizeof sentinel, &sentinel) ==
           CUI_BRIDGE_EMPTY);
    assert(sentinel.request_id == 37 && sentinel.reason == 42 && sentinel.reserved == 99);
}

static uint64_t get_request(cui_bridge_app *app, uint32_t expected_reason) {
    cui_bridge_window_close_request_v1 request;
    assert(cui_bridge_get_window_close_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK);
    assert(request.request_id && request.reason == expected_reason && request.reserved == 0);
    return request.request_id;
}

static void test_manual(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node dock, first, second;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DOCK, "dock", &dock) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, dock, CUI_BRIDGE_ITEM, "first", &first) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, dock, CUI_BRIDGE_ITEM, "second", &second) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_window_close_guard_v1(app, 1) == CUI_BRIDGE_OK);
    check_empty(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_activate(app, dock, second) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_activate(app, dock, first) == CUI_BRIDGE_CAPACITY);

    SDL_WindowID id = window_id();
    post_close(SDL_EVENT_WINDOW_CLOSE_REQUESTED, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    check_empty(app);
    post_close(SDL_EVENT_WINDOW_CLOSE_REQUESTED, id);
    post_close(SDL_EVENT_QUIT, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    uint64_t first_id = get_request(app, CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1);
    assert(first_id == get_request(app, CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1));
    assert(cui_bridge_set_window_close_guard_v1(app, 0) == CUI_BRIDGE_INVALID_STATE);

    cui_bridge_event_ex event;
    char payload[8];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_OK);
    assert(event.node.slot == dock.slot && event.selected.slot == second.slot);
    assert(cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required) ==
           CUI_BRIDGE_EMPTY);
    assert(cui_bridge_resolve_window_close_request_v1(app, first_id, 0) == CUI_BRIDGE_OK);
    check_empty(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    post_close(SDL_EVENT_QUIT, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    uint64_t retry = get_request(app, CUI_BRIDGE_WINDOW_CLOSE_PLATFORM_QUIT_V1);
    assert(retry > first_id);
    assert(cui_bridge_resolve_window_close_request_v1(app, first_id, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(retry == get_request(app, CUI_BRIDGE_WINDOW_CLOSE_PLATFORM_QUIT_V1));
    assert(cui_bridge_resolve_window_close_request_v1(app, retry, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_window_close_guard_v1(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_window_close_guard_v1(app, 1) == CUI_BRIDGE_OK);
    post_close(SDL_EVENT_WINDOW_CLOSE_REQUESTED, id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    uint64_t after_toggle = get_request(app, CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1);
    assert(after_toggle > retry);
    assert(cui_bridge_resolve_window_close_request_v1(app, after_toggle, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_window_close_guard_v1(app, 0) == CUI_BRIDGE_OK);
    post_close(SDL_EVENT_WINDOW_CLOSE_REQUESTED, id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CLOSED);
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node confirm, discard;
    uint64_t pending, rejected;
    unsigned frames;
    bool input_queued, approved;
} run_state;

static cui_bridge_status dialog_decision(run_state *state) {
    cui_bridge_app *app = state->app;
    if (!state->input_queued) {
        if (!state->rejected) {
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
                   CUI_BRIDGE_OK);
        } else {
            cui_bridge_rect bounds;
            assert(cui_bridge_node_bounds(app, state->discard, &bounds) == CUI_BRIDGE_OK);
            float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
            assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        }
        state->input_queued = true;
        return CUI_BRIDGE_OK;
    }

    cui_bridge_event_ex event;
    char payload[64];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLOSE || event.node.slot != state->confirm.slot)
            continue;
        bool discard = event.value == CUI_BRIDGE_SURFACE_ACCEPTED;
        assert(discard == (state->rejected != 0));
        SDL_WindowID id = window_id();
        assert(cui_bridge_resolve_window_close_request_v1(app, state->pending, discard) ==
               CUI_BRIDGE_OK);
        assert(window_id() == id);
        if (discard) {
            cui_bridge_window_close_request_v1 request;
            assert(cui_bridge_get_window_close_request_v1(app, sizeof request, &request) ==
                   CUI_BRIDGE_CLOSED);
            state->approved = true;
            return CUI_BRIDGE_OK;
        }
        state->rejected = state->pending;
        state->pending = 0;
        state->input_queued = false;
        check_empty(app);
        post_close(SDL_EVENT_QUIT, 0);
    }
    assert(status == CUI_BRIDGE_EMPTY);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status after_frame(void *user) {
    run_state *state = user;
    cui_bridge_app *app = state->app;
    assert(++state->frames <= 100);
    if (state->frames == 1) {
        check_empty(app);
        post_close(SDL_EVENT_WINDOW_CLOSE_REQUESTED, window_id());
        return CUI_BRIDGE_OK;
    }
    if (state->pending)
        return dialog_decision(state);
    cui_bridge_window_close_request_v1 request;
    cui_bridge_status status =
        cui_bridge_get_window_close_request_v1(app, sizeof request, &request);
    if (status == CUI_BRIDGE_EMPTY)
        return CUI_BRIDGE_OK;
    assert(status == CUI_BRIDGE_OK);
    uint32_t visible = 1;
    assert(cui_bridge_get_window_visible(app, &visible) == CUI_BRIDGE_OK && visible == 0);
    assert(request.reason == (state->rejected ? CUI_BRIDGE_WINDOW_CLOSE_PLATFORM_QUIT_V1
                                              : CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1));
    assert(request.request_id > state->rejected);
    assert(cui_bridge_set_open(app, state->confirm, 1) == CUI_BRIDGE_OK);
    state->pending = request.request_id;
    return CUI_BRIDGE_OK;
}

int main(int argc, char **argv) {
    assert(getenv("CUI_TEST_VIRTUAL_DISPLAY") &&
           strcmp(getenv("CUI_TEST_VIRTUAL_DISPLAY"), "1") == 0);
    assert(argc == 2);
    assert(SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE));
    bool manual = strcmp(argv[1], "manual") == 0;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_SDL,
                                  .max_events = manual ? 1 : 8,
                                  .width = 400,
                                  .height = 230,
                                  .font_path_utf8 = getenv("CUI_TEST_FONT")};
    cui_bridge_window_options window = {sizeof window, 1, 1};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create_with_window_options(&options, &window, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    if (manual) {
        test_manual(app, root);
    } else {
        assert(strcmp(argv[1], "callback") == 0);
        run_state state = {.app = app};
        cui_bridge_node footer;
        const cui_bridge_dialog_config_v1 dialog = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
                                                    .width = 250};
        assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DIALOG, "confirm", &state.confirm) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_dialog_configure_v1(app, state.confirm, sizeof dialog, &dialog) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_dialog_slot_create_v1(app, state.confirm, CUI_BRIDGE_DIALOG_FOOTER_V1,
                                                "discard actions", &footer) == CUI_BRIDGE_OK);
        assert(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "discard", &state.discard) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_dialog_set_action_v1(
                   app, state.discard, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_window_close_guard_v1(app, 1) == CUI_BRIDGE_OK);
        assert(cui_bridge_run(app, after_frame, &state) == CUI_BRIDGE_CLOSED);
        assert(state.rejected && state.approved);
    }
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CLOSED);
    cui_bridge_destroy(app);
    return 0;
}
