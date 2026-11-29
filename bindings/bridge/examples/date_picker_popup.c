/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node picker, date_label, popup_label;
    unsigned date_changes, popup_edges;
    cui_bridge_date_picker_popup_notice_v1 last_popup;
} appointment;

static const char *popup_label(cui_bridge_date_picker_popup_notice_v1 notice) {
    if (notice.open)
        return "Calendar open";
    switch (notice.reason) {
    case CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1:
        return "Calendar dismissed with Escape";
    case CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1:
        return "Calendar dismissed by an outside press";
    case CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1:
        return "Date confirmed";
    case CUI_BRIDGE_DATE_PICKER_POPUP_DISABLED_V1:
        return "Calendar disabled";
    default:
        return "Calendar closed";
    }
}

static cui_bridge_status update_appointment(void *user) {
    appointment *view = user;
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(view->app, sizeof event, mask, &event,
                                                           text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.node.slot != view->picker.slot ||
            event.node.generation != view->picker.generation)
            continue;
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE) {
            cui_bridge_date date = event.payload.date;
            char selected[40];
            snprintf(selected, sizeof selected, "Selected date: %04d-%02u-%02u", (int)date.year,
                     (unsigned)date.month, (unsigned)date.day);
            status = cui_bridge_set_text(view->app, view->date_label, selected);
            view->date_changes++;
        } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP) {
            view->last_popup = event.payload.date_picker_popup;
            status =
                cui_bridge_set_text(view->app, view->popup_label, popup_label(view->last_popup));
            view->popup_edges++;
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static cui_bridge_status click(cui_bridge_app *app, cui_bridge_rect rect) {
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    cui_bridge_status status = cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y);
}

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "Appointment example failed at line %d: %s\n", __LINE__, #expression); \
            goto failed;                                                                           \
        }                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [font.ttf]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *font = argc == 2 ? argv[1] : NULL;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .font_path_utf8 = font,
                                        .title_utf8 = "Schedule an appointment",
                                        .width = 520,
                                        .height = 500};
    cui_bridge_status status;
    appointment view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    CHECK((cui_bridge_notification_value_payloads_v1() & mask) == mask);
    cui_bridge_node root;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "appointment",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "summary", &view.date_label) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_DATE_PICKER, "date", &view.picker) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "status", &view.popup_label) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.date_label, "Selected date: 2026-11-27") ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.popup_label, "Calendar closed") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_date(view.app, view.picker, (cui_bridge_date){2026, 11, 27}) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_date_picker_set_popup_events_v1(view.app, view.picker, 1) == CUI_BRIDGE_OK);

    if (font) {
        CHECK(cui_bridge_run(view.app, update_appointment, &view) == CUI_BRIDGE_OK);
    } else {
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect bounds;
        CHECK(cui_bridge_node_bounds(view.app, view.picker, &bounds) == CUI_BRIDGE_OK);
        CHECK(click(view.app, bounds) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(update_appointment(&view) == CUI_BRIDGE_OK);
        CHECK(view.popup_edges == 1 && view.last_popup.open && !view.date_changes);

        CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(update_appointment(&view) == CUI_BRIDGE_OK);
        CHECK(view.popup_edges == 2 && !view.last_popup.open && view.date_changes == 1 &&
              view.last_popup.reason == CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1);
        puts("Appointment date changed and the popup reported confirmation.");
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;

failed:
    cui_bridge_destroy(view.app);
    return EXIT_FAILURE;
}
