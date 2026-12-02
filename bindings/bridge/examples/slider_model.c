/* SPDX-License-Identifier: MIT */
/* Windowless UI. Use --reject to keep values or --notification to use a card. */
#include "cui/cui_bridge_draw_v2.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "bridge example failed at line %d: %s\n", __LINE__, #expression);      \
            return EXIT_FAILURE;                                                                   \
        }                                                                                          \
    } while (0)
int main(int argc, char **argv) {
    bool reject = argc > 1 && strcmp(argv[1], "--reject") == 0;
    bool card = argc > 1 && strcmp(argv[1], "--notification") == 0;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = card ? 260 : 640,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    CHECK(app && status == CUI_BRIDGE_OK);
    CHECK(cui_bridge_slider_model_versions() & 1);
    cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    CHECK(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    cui_bridge_node root, note = {0}, label, slider;
    CHECK(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
          CUI_BRIDGE_OK);
    cui_bridge_node content = root;
    if (card) {
        CHECK(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_SLIDER_MODEL));
        CHECK(cui_bridge_node_create(app, root, CUI_BRIDGE_NOTIFICATION, "trim", &note) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_text(app, note, "Trim preview") == CUI_BRIDGE_OK);
        CHECK(cui_bridge_notification_slot_create_v1(app, note, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                     "controls", &content) == CUI_BRIDGE_OK);
    }
    CHECK(cui_bridge_node_create(app, content, CUI_BRIDGE_LABEL, "label", &label) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(app, label, "Selected interval") == CUI_BRIDGE_OK);
    cui_bridge_slider_config_v1 config = {.struct_size = sizeof config,
                                          .schema_version = 1,
                                          .flags = CUI_BRIDGE_SLIDER_REQUESTS |
                                                   CUI_BRIDGE_SLIDER_REDUCED_MOTION,
                                          .source_generation = 1,
                                          .domain = {0, 100, 1, CUI_BRIDGE_SLIDER_LINEAR, 0},
                                          .rem = 16,
                                          .length = 240};
    cui_bridge_slider_value_v1 owner = {CUI_BRIDGE_SLIDER_RANGE, 0, 20, 60};
    CHECK(cui_bridge_slider_model_create_v1(app, content, "interval", sizeof config, &config,
                                            sizeof owner, &owner, &slider) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_design_size(app, slider, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    const cui_slider_palette palette = {
        .bar = {.r = .02f, .g = .3f, .b = .46f, .a = 1},
        .ring = {.r = .16f, .g = .52f, .b = .95f, .a = 1},
        .thumb = {.kind = CUI_SLIDER_BRUSH_SOLID, .solid = {1, 1, 1, 1}},
    };
    CHECK(cui_bridge_slider_set_palette_v1(app, slider, &palette) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(app, slider, "Selected interval") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_control_cursor_v1(app, slider, CUI_BRIDGE_CURSOR_GRAB_V1) ==
          CUI_BRIDGE_OK);
    const cui_bridge_shadow_target_v1 end_face = {sizeof end_face, 1, CUI_BRIDGE_SHADOW_THUMB, 0};
    cui_bridge_shadow_target_info_v1 shadow_capability;
    CHECK(cui_bridge_shadow_target_query_v1(app, slider, sizeof end_face, &end_face,
                                            sizeof shadow_capability,
                                            &shadow_capability) == CUI_BRIDGE_OK);
    if (shadow_capability.flags & CUI_BRIDGE_SHADOW_SUPPORTED) {
        const cui_bridge_box_shadows_v1 thumb_shadows = {
            .struct_size = sizeof thumb_shadows,
            .schema_version = 1,
            .count = 1,
            .top_left = 7,
            .top_right = 7,
            .bottom_left = 7,
            .bottom_right = 7,
            .layers = {{.offset_y = 2, .sigma = 3, .rgba = 0x00000060}},
        };
        CHECK(cui_bridge_set_target_box_shadows_v1(app, slider, sizeof end_face, &end_face,
                                                   sizeof thumb_shadows,
                                                   &thumb_shadows) == CUI_BRIDGE_OK);
    }
    if (card)
        CHECK(cui_bridge_set_open(app, note, 1) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_step(app, card ? .4f : .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect end;
    CHECK(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_END_THUMB, &end) ==
          CUI_BRIDGE_OK);
    CHECK(end.width == 14 && end.height == 14);
    cui_bridge_rect track;
    CHECK(cui_bridge_slider_model_part_bounds_v1(app, slider, CUI_BRIDGE_SLIDER_TRACK, &track) ==
          CUI_BRIDGE_OK);
    /* A real host supplies these events. Focus END at its value on the track. */
    const float x = track.x + track.width * .6f, y = end.y + end.height / 2;
    CHECK(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    for (unsigned frame = 0; frame < 2; ++frame) {
        CHECK(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_slider_request_v1 request;
        while ((status = cui_bridge_poll_slider_request_v1(app, sizeof request, &request)) ==
               CUI_BRIDGE_OK) {
            printf("phase=%u current=[%.17g,%.17g] requested=[%.17g,%.17g] %s\n", request.phase,
                   request.current.start, request.current.end, request.requested.start,
                   request.requested.end, reject ? "reject" : "accept UPDATE");
            if (!reject && request.phase == CUI_BRIDGE_SLIDER_UPDATE) {
                CHECK(cui_bridge_accept_slider_request_v1(
                          app, sizeof request.receipt, &request.receipt, sizeof request.requested,
                          &request.requested) == CUI_BRIDGE_OK);
                owner = request.requested; /* External application state, explicit whole pair. */
            }
        }
        CHECK(status == CUI_BRIDGE_EMPTY);
        if (!frame)
            CHECK(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
                  CUI_BRIDGE_OK);
    }
    cui_bridge_slider_value_v1 confirmed;
    CHECK(cui_bridge_slider_model_get_value_v1(app, slider, sizeof confirmed, &confirmed) ==
          CUI_BRIDGE_OK);
    CHECK(confirmed.start == owner.start && confirmed.end == owner.end);
    CHECK(owner.end == (reject ? 60 : 61));
    if (card) {
        uint32_t open;
        CHECK(cui_bridge_get_open(app, note, &open) == CUI_BRIDGE_OK && open);
    }
    cui_bridge_destroy(app);
    return 0;
}
