/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
/* Independent copy of the shipped V1 storage, including native padding. */
typedef union {
    uint32_t boolean_value;
    double scalar_value;
    cui_bridge_node selected;
    struct {
        uint32_t reason, row, column, sort_column, sort_direction;
    } table;
    uint32_t surface_result;
} frozen_value;
typedef struct {
    uint32_t struct_size, schema_version, kind, payload_kind, flags, node_kind;
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t text_length;
    frozen_value payload;
    cui_bridge_event_ex legacy;
} frozen_notification;
_Static_assert(sizeof(frozen_notification) == sizeof(cui_bridge_notification_v1),
               "V1 layout changed");
_Static_assert(offsetof(frozen_notification, legacy) ==
                   offsetof(cui_bridge_notification_v1, legacy),
               "V1 offset changed");
_Static_assert(sizeof(cui_bridge_date_range_notice_v1) == 8, "range wire layout changed");
static cui_bridge_app *create(uint32_t events, cui_bridge_node *root) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 800,
                                  .height = 800,
                                  .max_events = events};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", root) ==
           CUI_BRIDGE_OK);
    return app;
}
static cui_bridge_node node(cui_bridge_app *app, cui_bridge_node root, cui_bridge_kind kind) {
    cui_bridge_node result;
    char key[32];
    (void)snprintf(key, sizeof key, "control-%u", (unsigned)kind);
    assert(cui_bridge_node_create(app, root, kind, key, &result) == CUI_BRIDGE_OK);
    return result;
}
static void click(cui_bridge_app *app, cui_bridge_rect b) {
    assert(b.width > 0 && b.height > 0);
    float x = b.x + b.width / 2, y = b.y + b.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}
static void target(cui_bridge_app *app, cui_bridge_node control) {
    cui_bridge_rect b;
    assert(cui_bridge_node_bounds(app, control, &b) == CUI_BRIDGE_OK);
    click(app, b);
}
static cui_bridge_notification_v1 poll(cui_bridge_app *app, uint32_t mask, bool old) {
    cui_bridge_notification_v1 value;
    char text[4097];
    uint32_t required;
    cui_bridge_status status =
        old ? cui_bridge_poll_notification_v1(app, sizeof value, &value, text, sizeof text,
                                              &required)
            : cui_bridge_poll_value_notification_v1(app, sizeof value, mask, &value, text,
                                                    sizeof text, &required);
    assert(status == CUI_BRIDGE_OK && !text[0] && required == 1 && !value.text_length);
    assert(value.struct_size == sizeof value && value.schema_version == 1);
    return value;
}
static void empty_mask(cui_bridge_app *app, uint32_t mask) {
    cui_bridge_notification_v1 output, before;
    memset(&output, 0xa5, sizeof output);
    before = output;
    char text[8] = "same";
    uint32_t required = 42;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output, mask, &output, text,
                                                 sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(!memcmp(&output, &before, sizeof output) && required == 42 && !strcmp(text, "same"));
}
static void empty(cui_bridge_app *app) {
    empty_mask(app, CUI_BRIDGE_VALUE_SCALAR_V1);
}
static void number_step(cui_bridge_app *app, cui_bridge_node control, cui_bridge_status expected) {
    target(app, control);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == expected);
}
static void number_and_protocol(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node number = node(app, root, CUI_BRIDGE_NUMBER_INPUT);
    assert(cui_bridge_set_range(app, number, 0, 100000000, .25) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 16777216.25) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);
    number_step(app, number, CUI_BRIDGE_OK);
    /* This is a real key mutation, not a setter-generated event. */
    cui_bridge_notification_v1 output, before;
    memset(&output, 0xa5, sizeof output);
    before = output;
    char text[8] = "same";
    uint32_t required = 42;
    uint32_t masks[] = {1u << CUI_BRIDGE_PAYLOAD_LEGACY, UINT32_MAX};
    for (size_t i = 0; i < sizeof masks / sizeof masks[0]; i++) {
        assert(cui_bridge_poll_value_notification_v1(app, sizeof output, masks[i], &output, text,
                                                     sizeof text,
                                                     &required) == CUI_BRIDGE_INVALID_ARGUMENT);
        assert(!memcmp(&output, &before, sizeof output) && required == 42 && !strcmp(text, "same"));
    }
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output - 1, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &output, text, sizeof text,
                                                 &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 NULL, text, sizeof text,
                                                 &required) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &output, text, sizeof text,
                                                 NULL) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!memcmp(&output, &before, sizeof output) && required == 42 && !strcmp(text, "same"));
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &output, text, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !memcmp(&output, &before, sizeof output) && !strcmp(text, "same"));
    assert(cui_bridge_set_value(app, number, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof output, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &output, text, 1, &required) == CUI_BRIDGE_OK &&
           required == 1 && !text[0]);
    assert(output.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           output.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR);
    assert(output.node_kind == CUI_BRIDGE_NUMBER_INPUT &&
           output.payload.scalar_value == 16777216.5);
    assert(output.legacy.value == output.payload.scalar_value &&
           output.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    assert(output.node.slot == number.slot && output.legacy.node.generation == number.generation);
    empty(app);
    number_step(app, number, CUI_BRIDGE_OK);
    output = poll(app, 0, false);
    assert(output.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && output.legacy.value == 3.25);
    number_step(app, number, CUI_BRIDGE_OK);
    output = poll(app, 0, true);
    assert(output.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && output.legacy.value == 3.5);
    frozen_value zero;
    memset(&zero, 0, sizeof zero);
    assert(!memcmp(&output.payload, &zero, sizeof zero) && !output.legacy.checked &&
           !output.legacy.selected.slot && !output.legacy.selected.generation &&
           !output.legacy.text_length);
    assert(cui_bridge_set_disabled(app, number, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    number_step(app, number, CUI_BRIDGE_OK);
    empty(app);
    cui_bridge_destroy(app);
    assert(output.legacy.value == 3.5);
}
static void other_scalars(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node slider = node(app, root, CUI_BRIDGE_SLIDER);
    cui_bridge_node rating = node(app, root, CUI_BRIDGE_RATING);
    cui_bridge_node page = node(app, root, CUI_BRIDGE_PAGINATION);
    cui_bridge_node progress = node(app, root, CUI_BRIDGE_PROGRESS);
    assert(cui_bridge_set_value(app, slider, .2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, rating, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, page, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, progress, .5) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);
    target(app, slider);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.node_kind == CUI_BRIDGE_SLIDER && value.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR);
    assert(value.payload.scalar_value == (double)(float)value.payload.scalar_value);
    assert(value.payload.scalar_value == value.legacy.value && value.payload.scalar_value != .2);
    cui_bridge_rect b;
    assert(cui_bridge_numeric_part_bounds(app, rating, 12, &b) == CUI_BRIDGE_OK);
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.node_kind == CUI_BRIDGE_RATING && value.payload.scalar_value == 3 &&
           value.legacy.value == 3);
    assert(cui_bridge_numeric_part_bounds(app, page, 3, &b) == CUI_BRIDGE_OK);
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.node_kind == CUI_BRIDGE_PAGINATION && value.payload.scalar_value == 2 &&
           value.legacy.value == 2);
    empty(app);
    cui_bridge_destroy(app);
}
static void overflow_and_interleave(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(2, &root);
    cui_bridge_node number = node(app, root, CUI_BRIDGE_NUMBER_INPUT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    number_step(app, number, CUI_BRIDGE_OK);
    number_step(app, number, CUI_BRIDGE_OK);
    number_step(app, number, CUI_BRIDGE_CAPACITY);
    double current;
    assert(cui_bridge_get_value(app, number, &current) == CUI_BRIDGE_OK && current == 3);
    cui_bridge_event_ex legacy;
    char text[16];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.value == 1);
    cui_bridge_notification_v1 value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.payload.scalar_value == 2 && value.frame_sequence > legacy.frame_sequence);
    empty(app);
    number_step(app, number, CUI_BRIDGE_OK);
    cui_bridge_node button = node(app, root, CUI_BRIDGE_BUTTON);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    target(app, button);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event click_event;
    assert(cui_bridge_poll_event(app, &click_event) == CUI_BRIDGE_OK &&
           click_event.node.slot == button.slot);
    empty(app);
    cui_bridge_destroy(app);
}
static void non_scalar_and_hidden(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node check = node(app, root, CUI_BRIDGE_CHECKBOX);
    cui_bridge_node input = node(app, root, CUI_BRIDGE_INPUT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    target(app, check);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    target(app, input);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "plain UTF-8: \xc3\xa9") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN && value.payload.boolean_value == 1);
    char text[64];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &value, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(value.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           !strcmp(text, "plain UTF-8: \xc3\xa9"));
    empty(app);
    cui_bridge_node panel = node(app, root, CUI_BRIDGE_COLLAPSIBLE);
    cui_bridge_node number = node(app, panel, CUI_BRIDGE_NUMBER_INPUT);
    assert(cui_bridge_set_checked(app, panel, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    number_step(app, number, CUI_BRIDGE_OK);
    value = poll(app, CUI_BRIDGE_VALUE_SCALAR_V1, false);
    assert(value.payload.scalar_value == 1);
    /* Existing closed-content/layout suppression, not a new bridge inert API. */
    assert(cui_bridge_set_checked(app, panel, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);
    cui_bridge_destroy(app);
}
static void queue_key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
}

static cui_bridge_notification_v1 poll_picker(cui_bridge_app *app, cui_bridge_node owner,
                                              cui_bridge_kind owner_kind, uint32_t tag,
                                              uint32_t mask, bool old, const char *expected,
                                              double legacy_value) {
    cui_bridge_notification_v1 n;
    char text[32];
    uint32_t required;
    cui_bridge_status status =
        old ? cui_bridge_poll_notification_v1(app, sizeof n, &n, text, sizeof text, &required)
            : cui_bridge_poll_value_notification_v1(app, sizeof n, mask, &n, text, sizeof text,
                                                    &required);
    assert(status == CUI_BRIDGE_OK && !strcmp(text, expected) && required == strlen(expected) + 1);
    assert(n.struct_size == sizeof n && n.schema_version == CUI_BRIDGE_NOTIFICATION_V1);
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.payload_kind == tag &&
           n.node_kind == owner_kind);
    assert(n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && n.frame_sequence != 0 &&
           n.node.slot == owner.slot && n.node.generation == owner.generation);
    assert(n.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           n.legacy.frame_sequence == n.frame_sequence && n.legacy.node.slot == owner.slot &&
           n.legacy.node.generation == owner.generation && n.legacy.checked == 0 &&
           n.legacy.value == legacy_value && n.legacy.selected.slot == 0 &&
           n.legacy.selected.generation == 0 && n.legacy.text_length == n.text_length &&
           n.text_length == strlen(expected));
    if (tag == CUI_BRIDGE_PAYLOAD_LEGACY) {
        const unsigned char zeros[sizeof n.payload] = {0};
        assert(!memcmp(&n.payload, zeros, sizeof n.payload));
    }
    return n;
}

static void picker_values(bool old) {
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node calendar = node(app, root, CUI_BRIDGE_CALENDAR);
    cui_bridge_node time = node(app, root, CUI_BRIDGE_TIME_FIELD);
    cui_bridge_node color = node(app, root, CUI_BRIDGE_COLOR_PICKER);
    cui_bridge_node date = node(app, root, CUI_BRIDGE_DATE_PICKER);
    cui_bridge_date feb27 = {2024, 2, 27}, feb28 = {2024, 2, 28}, feb29 = {2024, 2, 29};
    assert(cui_bridge_set_date(app, calendar, feb27) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, date, feb27) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_time(app, time, (cui_bridge_time){9, 45, 30}) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_color_rgba(app, color, UINT32_C(0xff0000ff)) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(app);

    cui_bridge_rect b;
    assert(cui_bridge_calendar_day_bounds(app, calendar, feb29, &b) == CUI_BRIDGE_OK);
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_calendar_day_bounds(app, calendar, feb29, &b) == CUI_BRIDGE_OK);
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK); /* Selecting the same date is silent. */

    assert(cui_bridge_node_bounds(app, time, &b) == CUI_BRIDGE_OK);
    /* Put the click in the first time segment. */
    b.width *= .44f;
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_UP_ARROW);
    queue_key(app, CUI_BRIDGE_KEY_UP_ARROW);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    assert(cui_bridge_color_part_bounds(app, color, 3, &b) == CUI_BRIDGE_OK);
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, color, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_color_part_bounds(app, color, 3, &b) == CUI_BRIDGE_OK);
    b.width *= .5f;
    click(app, b);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_RIGHT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    /* A later setter changes the live values without rewriting queued snapshots. */
    assert(cui_bridge_set_date(app, calendar, feb27) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_time(app, time, (cui_bridge_time){22, 0, 1}) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_color_rgba(app, color, UINT32_C(0x12345678)) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, date, feb29) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    const uint32_t date_mask = CUI_BRIDGE_VALUE_DATE_V1;
    if (!old) {
        cui_bridge_notification_v1 n;
        memset(&n, 0xa5, sizeof n);
        unsigned char before[sizeof n];
        memcpy(before, &n, sizeof n);
        char text[] = "held";
        uint32_t required = 77;
        assert(cui_bridge_poll_value_notification_v1(app, sizeof n, date_mask, &n, text,
                                                     sizeof text,
                                                     &required) == CUI_BRIDGE_CAPACITY);
        assert(required == 11 && !memcmp(before, &n, sizeof n) && !strcmp(text, "held"));
    }
    cui_bridge_notification_v1 day =
        poll_picker(app, calendar, CUI_BRIDGE_CALENDAR,
                    old ? CUI_BRIDGE_PAYLOAD_LEGACY : CUI_BRIDGE_PAYLOAD_DATE, date_mask, old,
                    "2024-02-29", 20240229);
    cui_bridge_notification_v1 clock = poll_picker(
        app, time, CUI_BRIDGE_TIME_FIELD, old ? CUI_BRIDGE_PAYLOAD_LEGACY : CUI_BRIDGE_PAYLOAD_TIME,
        CUI_BRIDGE_VALUE_TIME_V1, old, "11:45:30", 0);
    cui_bridge_notification_v1 rgba =
        poll_picker(app, color, CUI_BRIDGE_COLOR_PICKER,
                    old ? CUI_BRIDGE_PAYLOAD_LEGACY : CUI_BRIDGE_PAYLOAD_COLOR_RGBA,
                    CUI_BRIDGE_VALUE_COLOR_RGBA_V1, old, "#FF000080", UINT32_C(0xff000080));
    /* Both date producers use the same typed tag. Other mask bits leave it legacy. */
    cui_bridge_notification_v1 selected =
        poll_picker(app, date, CUI_BRIDGE_DATE_PICKER,
                    old ? CUI_BRIDGE_PAYLOAD_LEGACY : CUI_BRIDGE_PAYLOAD_DATE, date_mask, old,
                    "2024-02-28", 20240228);
    assert(day.frame_sequence < clock.frame_sequence &&
           clock.frame_sequence < rgba.frame_sequence &&
           rgba.frame_sequence < selected.frame_sequence);
    if (!old) {
        assert(day.payload.date.year == feb29.year && day.payload.date.month == feb29.month &&
               day.payload.date.day == feb29.day);
        assert(clock.payload.time.hour == 11 && clock.payload.time.minute == 45 &&
               clock.payload.time.second == 30);
        assert(rgba.payload.color_rgba == UINT32_C(0xff000080));
        assert(selected.payload.date.year == feb28.year &&
               selected.payload.date.month == feb28.month &&
               selected.payload.date.day == feb28.day);
        target(app, date);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        queue_key(app, CUI_BRIDGE_KEY_LEFT);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        queue_key(app, CUI_BRIDGE_KEY_ENTER);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_LEGACY,
                    CUI_BRIDGE_VALUE_TIME_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1, false, "2024-02-28",
                    20240228);
    }
    empty(app);
    cui_bridge_destroy(app);
}

static cui_bridge_notification_v1 popup_event(cui_bridge_app *app, cui_bridge_node date,
                                              uint32_t open, uint32_t reason, uint32_t source,
                                              uint32_t index) {
    cui_bridge_notification_v1 n = poll(app, CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1, false);
    assert(n.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           n.payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP &&
           n.node_kind == CUI_BRIDGE_DATE_PICKER && n.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME);
    assert(n.node.slot == date.slot && n.node.generation == date.generation && n.frame_sequence);
    assert(n.legacy.type == CUI_BRIDGE_EVENT_LIFECYCLE &&
           n.legacy.frame_sequence == n.frame_sequence && !n.legacy.text_length);
    cui_bridge_date_picker_popup_notice_v1 popup = n.payload.date_picker_popup;
    assert(popup.open == open && popup.reason == reason && popup.source == source);
    assert(popup.flags ==
           (source ? CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 : 0));
    assert(popup.event_index == index);
    return n;
}

static void popup_retry(cui_bridge_app *app) {
    cui_bridge_notification_v1 value;
    memset(&value, 0x5a, sizeof value);
    unsigned char before[sizeof value];
    memcpy(before, &value, sizeof value);
    uint32_t required = 404;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof value,
                                                 CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1, &value,
                                                 NULL, 0, &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !memcmp(before, &value, sizeof value));
}

static void popup_next_day(cui_bridge_app *app) {
    queue_key(app, CUI_BRIDGE_KEY_RIGHT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
}

static void picker_popup(void) {
    const uint32_t date_mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const uint32_t keyboard = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node date = node(app, root, CUI_BRIDGE_DATE_PICKER);
    const cui_bridge_date feb27 = {2024, 2, 27};
    assert(cui_bridge_set_date(app, date, feb27) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, root, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);
    queue_key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);

    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_retry(app);
    cui_bridge_notification_v1 saved =
        popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    queue_key(app, CUI_BRIDGE_KEY_RIGHT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 change =
        poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_DATE, date_mask, false,
                    "2024-02-28", 20240228);
    cui_bridge_notification_v1 closed =
        popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1, keyboard, 0);
    assert(change.frame_sequence == closed.frame_sequence &&
           saved.frame_sequence < closed.frame_sequence && change.payload.date.day == 28);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);

    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1, keyboard, 0);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);

    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 0) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1, keyboard, 0);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);

    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    assert(cui_bridge_set_disabled(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_DISABLED_V1, 0, 0);
    assert(cui_bridge_set_disabled(app, date, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, date, feb27) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);

    /* Old notification and extended-event polling skip optional edges. */
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_next_day(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_LEGACY, 0, true, "2024-02-28",
                20240228);
    cui_bridge_event_ex old;
    uint32_t required;
    char text[16];
    assert(cui_bridge_poll_event_ex(app, &old, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);

    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, (cui_bridge_rect){780, 780, 2, 2});
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer, 1);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1, pointer, 0);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, date) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement = node(app, root, CUI_BRIDGE_DATE_PICKER);
    assert(replacement.slot != date.slot || replacement.generation != date.generation);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof saved, date_mask, &saved, text,
                                                 sizeof text, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
    assert(saved.payload.date_picker_popup.open == 1 && saved.node.generation == date.generation);
}

static void picker_popup_overflow(void) {
    cui_bridge_node root;
    cui_bridge_app *app = create(1, &root);
    cui_bridge_node date = node(app, root, CUI_BRIDGE_DATE_PICKER);
    cui_bridge_date old = {2024, 2, 27}, next = {2024, 2, 28}, value = {0};
    assert(cui_bridge_set_date(app, date, old) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);

    popup_next_day(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_get_date(app, date, &value) == CUI_BRIDGE_OK && value.day == next.day);
    poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_DATE,
                CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1, false,
                "2024-02-28", 20240228);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    cui_bridge_destroy(app);
}

static void assert_date_range(cui_bridge_app *app, cui_bridge_node date,
                              cui_bridge_date_range_v1 expected) {
    cui_bridge_date_range_v1 range;
    assert(cui_bridge_date_picker_get_range_v1(app, date, &range) == CUI_BRIDGE_OK);
    assert(range.start.year == expected.start.year && range.start.month == expected.start.month &&
           range.start.day == expected.start.day && range.end.year == expected.end.year &&
           range.end.month == expected.end.month && range.end.day == expected.end.day);
}

static void picker_range(void) {
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_RANGE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;
    cui_bridge_node root;
    cui_bridge_app *app = create(16, &root);
    cui_bridge_node date = node(app, root, CUI_BRIDGE_DATE_PICKER);
    cui_bridge_node calendar = node(app, root, CUI_BRIDGE_CALENDAR);
    cui_bridge_date_range_v1 range = {.start = {2024, 2, 28}}, empty_range = {0};
    assert(cui_bridge_date_picker_get_range_v1(app, date, &range) == CUI_BRIDGE_INVALID_STATE);
    assert(range.start.day == 28 && range.end.year == 0);
    assert(cui_bridge_date_picker_set_range_v1(app, calendar, &range) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_open(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_range_v1(app, date, &empty_range) == CUI_BRIDGE_OK);
    uint32_t open = 1;
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 0);
    assert_date_range(app, date, empty_range);
    assert(cui_bridge_date_picker_get_range_v1(app, date, NULL) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_date(app, date, range.start) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_date single = {0};
    assert(cui_bridge_get_date(app, date, &single) == CUI_BRIDGE_INVALID_STATE && single.year == 0);
    cui_bridge_date_range_v1 invalid[] = {
        {.start = {2023, 2, 29}}, {.end = {2024, 2, 29}},
        {.start = {0, 0, 1}},     {.start = {2024, 2, 29}, .end = {2024, 2, 28}},
        {.start = {10000, 1, 1}},
    };
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i)
        assert(cui_bridge_date_picker_set_range_v1(app, date, &invalid[i]) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
    assert_date_range(app, date, empty_range);
    assert(cui_bridge_date_picker_set_range_v1(app, date, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_date(app, date, &single) == CUI_BRIDGE_OK && single.year == 2000 &&
           single.month == 1 && single.day == 1);
    assert(cui_bridge_date_picker_set_range_v1(app, date, &empty_range) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, mask);
    assert(cui_bridge_set_disabled(app, date, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 0);
    empty_mask(app, mask);
    assert(cui_bridge_set_disabled(app, date, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    popup_next_day(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 1);
    assert_date_range(app, date, (cui_bridge_date_range_v1){.start = {2000, 1, 2}});
    cui_bridge_notification_v1 partial =
        poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_DATE_RANGE, mask, false,
                    "2000-01-02", 20000102);
    assert(partial.payload.date_range.start.year == 2000 &&
           partial.payload.date_range.start.month == 1 &&
           partial.payload.date_range.start.day == 2 && partial.payload.date_range.end.year == 0 &&
           partial.payload.date_range.end.month == 0 && partial.payload.date_range.end.day == 0);
    empty_mask(app, mask);

    queue_key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert_date_range(app, date, (cui_bridge_date_range_v1){.start = {2000, 1, 2}});
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    queue_key(app, CUI_BRIDGE_KEY_LEFT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert_date_range(app, date,
                      (cui_bridge_date_range_v1){.start = {2000, 1, 1}, .end = {2000, 1, 2}});
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 0);

    /* Assignment and mode exit cannot change an already queued range. */
    assert(cui_bridge_date_picker_set_range_v1(app, date, &range) == CUI_BRIDGE_OK);
    range.start.day = 29;
    assert_date_range(app, date, (cui_bridge_date_range_v1){.start = {2024, 2, 28}});
    assert(cui_bridge_date_picker_set_range_v1(app, date, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_date(app, date, &single) == CUI_BRIDGE_OK && single.year == 2024 &&
           single.month == 2 && single.day == 28);
    cui_bridge_notification_v1 complete;
    uint32_t required = 0;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof complete, mask, &complete, NULL, 0,
                                                 &required) == CUI_BRIDGE_CAPACITY);
    assert(required == sizeof("2000-01-01 / 2000-01-02"));
    complete = poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_DATE_RANGE, mask,
                           false, "2000-01-01 / 2000-01-02", 20000101);
    cui_bridge_notification_v1 closed =
        popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                    CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(complete.frame_sequence == closed.frame_sequence &&
           partial.frame_sequence < complete.frame_sequence);
    assert(complete.payload.date_range.start.day == 1 &&
           complete.payload.date_range.end.year == 2000 &&
           complete.payload.date_range.end.month == 1 && complete.payload.date_range.end.day == 2);
    empty_mask(app, mask);
    assert(cui_bridge_date_picker_set_range_v1(app, date, &range) == CUI_BRIDGE_OK);
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    queue_key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_LEGACY,
                CUI_BRIDGE_VALUE_DATE_V1, true, "2024-02-29 / 2024-02-29", 20240229);
    empty_mask(app, CUI_BRIDGE_VALUE_DATE_V1);

    /* Reassigning while open keeps keyboard editing on the new starting day. */
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_event(app, date, 1, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_bridge_date_range_v1 historical = {.start = {1980, 2, 28}};
    assert(cui_bridge_date_picker_set_range_v1(app, date, &historical) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 1);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty_mask(app, mask);
    popup_next_day(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    poll_picker(app, date, CUI_BRIDGE_DATE_PICKER, CUI_BRIDGE_PAYLOAD_DATE_RANGE, mask, false,
                "1980-02-28 / 1980-02-29", 19800228);
    popup_event(app, date, 0, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty_mask(app, mask);

    /* Withdrawal discards pending ranges and preserves data copied by the caller. */
    target(app, date);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_next_day(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_open(app, date, &open) == CUI_BRIDGE_OK && open == 1);
    assert(cui_bridge_node_remove(app, date) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_range_v1(app, date, &range) == CUI_BRIDGE_STALE_HANDLE);
    empty_mask(app, mask);
    cui_bridge_destroy(app);
    assert(complete.payload.date_range.end.day == 2);
}

int main(void) {
    assert(cui_bridge_notification_versions() == 1 &&
           cui_bridge_notification_v1_size() == sizeof(cui_bridge_notification_v1));
    const uint32_t required_payloads =
        CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |
        CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_DATE_V1 |
        CUI_BRIDGE_VALUE_TIME_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1 |
        CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1;
    assert((cui_bridge_notification_value_payloads_v1() & required_payloads) == required_payloads);
    number_and_protocol();
    other_scalars();
    overflow_and_interleave();
    non_scalar_and_hidden();
    picker_values(false);
    picker_values(true);
    picker_popup();
    picker_popup_overflow();
    picker_range();
    return 0;
}
