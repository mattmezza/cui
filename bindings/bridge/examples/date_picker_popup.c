/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
        return "Selection confirmed";
    case CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1:
        return "Preset selected";
    case CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1:
        return "Calendar closed after clearing";
    case CUI_BRIDGE_DATE_PICKER_POPUP_DISABLED_V1:
        return "Calendar disabled";
    default:
        return "Calendar closed";
    }
}

static cui_bridge_status update_appointment(void *user) {
    appointment *view = user;
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1 |
                          CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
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
            char selected[64] = "No date selected";
            if (event.payload.date.year)
                snprintf(selected, sizeof selected, "Selected date: %s", text);
            status = cui_bridge_set_text(view->app, view->date_label, selected);
            view->date_changes++;
        } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_RANGE) {
            cui_bridge_date_range_notice_v1 range = event.payload.date_range;
            char selected[64] = "No dates selected";
            if (range.start.year)
                snprintf(selected, sizeof selected, "%s %s",
                         range.end.year ? "Selected dates" : "Choose an end date for", text);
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
    bool range = argc > 1 && !strcmp(argv[1], "--range");
    int font_arg = range ? 2 : 1;
    bool localized = argc > font_arg && !strcmp(argv[font_arg], "--de");
    if (localized)
        font_arg++;
    bool actions = argc > font_arg && !strcmp(argv[font_arg], "--actions");
    if (actions)
        font_arg++;
    bool entry = argc > font_arg && !strcmp(argv[font_arg], "--entry");
    if (entry)
        font_arg++;
    bool short_window = argc > font_arg && !strcmp(argv[font_arg], "--short");
    if (short_window)
        font_arg++;
    bool availability = argc > font_arg && !strcmp(argv[font_arg], "--availability");
    if (availability)
        font_arg++;
    if (argc > font_arg + 1) {
        fprintf(stderr,
                "Usage: %s [--range] [--de] [--actions] [--entry] [--short] [--availability] "
                "[font.ttf]\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    const char *font = argc > font_arg ? argv[font_arg] : NULL;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .font_path_utf8 = font,
                                        .title_utf8 = "Schedule an appointment",
                                        .width = 520,
                                        .height = short_window ? 220 : 500};
    cui_bridge_status status;
    appointment view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1 |
                          CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    CHECK((cui_bridge_notification_value_payloads_v1() & mask) == mask);
    cui_bridge_node root;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "appointment",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root,
                                 short_window ? CUI_BRIDGE_LABEL : CUI_BRIDGE_TEXT_VIEW, "summary",
                                 &view.date_label) == CUI_BRIDGE_OK);
    if (!short_window)
        CHECK(cui_bridge_set_visual_size(view.app, view.date_label, -1, -1) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_DATE_PICKER, "date", &view.picker) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "status", &view.popup_label) ==
          CUI_BRIDGE_OK);
    if (short_window) {
        const cui_bridge_scrollbar_style_v1 bar = {.struct_size = sizeof bar,
                                                   .schema_version = 1,
                                                   .visibility = CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1,
                                                   .flags = CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1,
                                                   .thumb_radius = 4};
        CHECK(cui_bridge_set_scrollbar_style_v1(view.app, view.picker, &bar) == CUI_BRIDGE_OK);
    }
    if (range) {
        const cui_bridge_date_range_v1 initial = {.start = {2026, 11, 27}};
        CHECK(cui_bridge_date_picker_set_range_v1(view.app, view.picker, &initial) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_text(view.app, view.date_label, "Choose an end date for 2026-11-27") ==
              CUI_BRIDGE_OK);
    } else {
        CHECK(cui_bridge_set_date(view.app, view.picker, (cui_bridge_date){2026, 11, 27}) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_text(view.app, view.date_label, "Selected date: 2026-11-27") ==
              CUI_BRIDGE_OK);
    }
    if (availability) {
        const cui_bridge_date_availability_v1 policy = {.struct_size = sizeof policy,
                                                        .schema_version =
                                                            CUI_BRIDGE_DATE_AVAILABILITY_VERSION_V1,
                                                        .blackout_count = 1,
                                                        .minimum = {2026, 11, 27},
                                                        .maximum = {2026, 12, 31}};
        const cui_bridge_date_range_v1 office_closure = {.start = {2026, 11, 28},
                                                         .end = {2026, 11, 29}};
        CHECK(cui_bridge_set_date_availability_v1(view.app, view.picker, &policy,
                                                  &office_closure) == CUI_BRIDGE_OK);
    }
    CHECK(cui_bridge_set_text(view.app, view.picker,
                              range ? "Appointment dates" : "Appointment date") == CUI_BRIDGE_OK);
    if (localized) {
        const cui_bridge_date_presentation_v1 display = {
            .struct_size = sizeof display,
            .schema_version = CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
            .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
            .pattern = "%d. %b %Y",
            .pattern_length = sizeof "%d. %b %Y" - 1};
        CHECK(cui_bridge_set_date_presentation_v1(view.app, view.picker, &display) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_visual_size(view.app, view.picker, 340, 0) == CUI_BRIDGE_OK);
    }
    if (actions) {
        const cui_bridge_date_picker_preset_v1 presets[] = {
            {.dates = {.start = {2026, 12, 1}},
             .label = "Next appointment",
             .label_length = sizeof "Next appointment" - 1},
            {.dates = {.start = {2026, 12, 1}, .end = {2026, 12, 5}},
             .label = "December visit",
             .label_length = sizeof "December visit" - 1}};
        const cui_bridge_date_picker_actions_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .cleanable = 1,
            .delete_policy = CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1,
            .preset_count = sizeof presets / sizeof presets[0]};
        CHECK(cui_bridge_date_picker_set_actions_v1(view.app, view.picker, &config, presets) ==
              CUI_BRIDGE_OK);
    }
    if (entry) {
        const cui_bridge_date_picker_entry_config_v1 field = {
            .struct_size = sizeof field, .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
        CHECK(cui_bridge_date_picker_set_entry_v1(view.app, view.picker, &field) == CUI_BRIDGE_OK);
    }
    CHECK(cui_bridge_set_text(view.app, view.popup_label, "Calendar closed") == CUI_BRIDGE_OK);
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
        if (range) {
            cui_bridge_date_range_v1 selected;
            CHECK(cui_bridge_date_picker_get_range_v1(view.app, view.picker, &selected) ==
                  CUI_BRIDGE_OK);
            CHECK(selected.start.day == 27 && selected.end.day == (availability ? 30 : 28));
            puts("Appointment date range changed and the popup reported confirmation.");
        } else {
            if (availability) {
                cui_bridge_date selected;
                CHECK(cui_bridge_get_date(view.app, view.picker, &selected) == CUI_BRIDGE_OK &&
                      selected.day == 30);
            }
            puts("Appointment date changed and the popup reported confirmation.");
        }
        if (actions) {
            CHECK(click(view.app, bounds) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DELETE, 0,
                                       0) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
            CHECK(update_appointment(&view) == CUI_BRIDGE_OK);
            CHECK(view.popup_edges == 4 && !view.last_popup.open && view.date_changes == 2 &&
                  view.last_popup.reason == CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1);
            puts("Delete cleared the appointment and reported the popup dismissal.");
        }
        if (entry) {
            cui_bridge_rect field;
            CHECK(cui_bridge_date_picker_entry_bounds_v1(view.app, view.picker, &field) ==
                  CUI_BRIDGE_OK);
            CHECK(click(view.app, field) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
            const unsigned changes = view.date_changes, edges = view.popup_edges;
            const char *draft = localized ? (range ? "01.12.2026 .. 05.12.2026" : "01.12.2026")
                                          : (range ? "2026-12-01 .. 2026-12-05" : "2026-12-01");
            CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A,
                                       CUI_BRIDGE_MOD_CTRL, 0) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_queue_text(view.app, draft) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_queue_key(view.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
                  CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
            CHECK(update_appointment(&view) == CUI_BRIDGE_OK);
            CHECK(view.date_changes == changes + 1 && view.popup_edges == edges);
            puts("Typing and Enter updated the appointment.");
        }
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;

failed:
    cui_bridge_destroy(view.app);
    return EXIT_FAILURE;
}
