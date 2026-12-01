/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node picker, summary, popup_status;
    unsigned changes, edges;
} appointment_view;

static cui_bridge_status update_appointment(void *user) {
    appointment_view *view = user;
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_TIME_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t needed;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(view->app, sizeof event, mask, &event,
                                                           text, sizeof text, &needed)) ==
           CUI_BRIDGE_OK) {
        if (event.node.slot != view->picker.slot ||
            event.node.generation != view->picker.generation)
            continue;
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_TIME) {
            status =
                cui_bridge_set_text(view->app, view->summary,
                                    event.payload.date_time.date.year ? text : "No appointment");
            view->changes++;
        } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP) {
            status = cui_bridge_set_text(view->app, view->popup_status,
                                         event.payload.date_picker_popup.open ? "Calendar open"
                                                                              : "Calendar closed");
            view->edges++;
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static cui_bridge_status click(cui_bridge_app *app, cui_bridge_rect bounds) {
    float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
    cui_bridge_status status = cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y);
}

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "DateTime appointment failed at line %d: %s\n", __LINE__,              \
                    #expression);                                                                  \
            goto failed;                                                                           \
        }                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    int notification = 0;
    const char *font = NULL;
    for (int i = 1; i < argc; i++) {
        if (!notification && !strcmp(argv[i], "--notification"))
            notification = 1;
        else if (!font && argv[i][0] != '-')
            font = argv[i];
        else {
            fprintf(stderr, "Usage: %s [--notification] [font.ttf]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .font_path_utf8 = font,
                                        .title_utf8 = "Team appointment",
                                        .width = 560,
                                        .height = 560};
    cui_bridge_status status;
    appointment_view view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    CHECK(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_DATE_TIME_V1);
    cui_bridge_node root;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "appointment",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "Scheduled appointment",
                                 &view.summary) == CUI_BRIDGE_OK);
    cui_bridge_node picker_parent = root, card = {0};
    if (notification) {
        CHECK(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_DATE_TIME_PICKER));
        CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_NOTIFICATION, "review-card",
                                     &card) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_text(view.app, card, "Schedule the team review") == CUI_BRIDGE_OK);
        CHECK(cui_bridge_notification_slot_create_v1(
                  view.app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "review-actions",
                  &picker_parent) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_open(view.app, card, 1) == CUI_BRIDGE_OK);
    }
    CHECK(cui_bridge_node_create(view.app, picker_parent, CUI_BRIDGE_DATE_TIME_PICKER,
                                 "Appointment time", &view.picker) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "Calendar closed",
                                 &view.popup_status) == CUI_BRIDGE_OK);
    const cui_bridge_date_time_picker_preset_v1 preset = {
        .value = {.date = {2026, 12, 3}, .time = {14, 30, 0}},
        .has_time = 1,
        .label = "Thursday team review",
        .label_length = sizeof "Thursday team review" - 1};
    const cui_bridge_date_time_picker_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
        .precision = CUI_BRIDGE_DATE_TIME_SECOND_V1,
        .flags = CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
        .default_time = {9, 0, 0},
        .delete_policy = CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1,
        .preset_count = 1};
    const cui_bridge_date_time_v1 initial = {.date = {2026, 12, 1}, .time = {9, 30, 15}};
    CHECK(cui_bridge_date_time_picker_configure_v1(view.app, view.picker, &config, &preset) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_date_time_picker_set_value_v1(view.app, view.picker, &initial) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_date_picker_set_popup_events_v1(view.app, view.picker, 1) == CUI_BRIDGE_OK);

    if (font) {
        CHECK(cui_bridge_run(view.app, update_appointment, &view) == CUI_BRIDGE_OK);
    } else {
        cui_bridge_rect bounds;
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        if (notification) {
            CHECK(cui_bridge_step(view.app, .4f) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        }
        CHECK(cui_bridge_node_bounds(view.app, view.picker, &bounds) == CUI_BRIDGE_OK);
        CHECK(click(view.app, bounds) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_date_time_picker_time_bounds_v1(view.app, view.picker, 1, &bounds) ==
              CUI_BRIDGE_OK);
        CHECK(click(view.app, bounds) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(update_appointment(&view) == CUI_BRIDGE_OK);
        CHECK(view.changes == 1 && view.edges == 1);
        char summary[32];
        uint32_t needed;
        CHECK(cui_bridge_get_text(view.app, view.summary, summary, sizeof summary, &needed) ==
              CUI_BRIDGE_OK);
        CHECK(!strcmp(summary, "2026-12-01T09:31:15"));
        if (notification) {
            uint32_t card_open;
            CHECK(cui_bridge_get_open(view.app, card, &card_open) == CUI_BRIDGE_OK && card_open);
        }
        puts(summary);
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;

failed:
    cui_bridge_destroy(view.app);
    return EXIT_FAILURE;
}
