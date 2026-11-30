/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <SDL3/SDL.h>
#undef NDEBUG
#include <assert.h>

static void finger(Uint32 type, SDL_FingerID id, float x, float y) {
    SDL_Event event = {.type = type};
    event.tfinger.touchID = 1;
    event.tfinger.fingerID = id;
    event.tfinger.x = x;
    event.tfinger.y = y;
    assert(SDL_PushEvent(&event));
}

static void poll(cui_bridge_app *app, cui_bridge_node node, cui_bridge_event_type type,
                 uint32_t checked) {
    cui_bridge_event_ex event;
    uint32_t required;
    char text[64];
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.type == type && event.node.slot == node.slot &&
           event.node.generation == node.generation && event.checked == checked);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .title_utf8 = "HoverCard touch proof",
                                        .font_path_utf8 = argv[1],
                                        .width = 420,
                                        .height = 280};
    const cui_bridge_window_options window = {sizeof window, 1, 1};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create_with_window_options(&options, &window, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, trigger, card, caption;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "trigger", &trigger) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, trigger, "Team profile") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_HOVER_CARD, "card", &card) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, card, CUI_BRIDGE_LABEL, "caption", &caption) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "Workspace administrator") == CUI_BRIDGE_OK);
    const cui_bridge_hover_card_config_v1 card_options = {
        .flags = CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1 | CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1,
        .width = 220,
        .gap = 6,
    };
    assert(cui_bridge_set_anchor(app, card, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof card_options, &card_options) ==
           CUI_BRIDGE_OK);

    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect anchor;
    assert(cui_bridge_node_bounds(app, trigger, &anchor) == CUI_BRIDGE_OK);
    const float x = (anchor.x + anchor.width / 2) / options.width;
    const float y = (anchor.y + anchor.height / 2) / options.height;
    finger(SDL_EVENT_FINGER_DOWN, 4, x, y);
    finger(SDL_EVENT_FINGER_UP, 4, x, y);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    uint32_t open;
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && open);
    poll(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0);
    poll(app, card, CUI_BRIDGE_EVENT_CHANGE, 1);

    finger(SDL_EVENT_FINGER_DOWN, 5, .96f, .96f);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && open);
    finger(SDL_EVENT_FINGER_UP, 5, .96f, .96f);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, card, &open) == CUI_BRIDGE_OK && !open);
    poll(app, card, CUI_BRIDGE_EVENT_CHANGE, 0);
    cui_bridge_destroy(app);
}
