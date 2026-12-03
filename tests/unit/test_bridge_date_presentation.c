/* SPDX-License-Identifier: MIT */
/* Inspect the real portable bridge draw list and semantic tree without test exports. */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

static bool text_is(cui_str text, const char *expected) {
    size_t length = strlen(expected);
    return text.length == length && (!length || !memcmp(text.data, expected, length));
}

static const cui_semantic *semantic(cui_bridge_app *app, cui_id id) {
    size_t count;
    const cui_semantic *list = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (list[i].id == id)
            return &list[i];
    assert(false);
    return NULL;
}

static cui_draw_list draw_frame(cui_bridge_app *app) {
    assert(cui_begin_frame(app->ui, app->width, app->height, .016f));
    cui_begin_box(app->ui, 1, (cui_box){.width = -1, .height = -1});
    bridge_render_node(app, app->root);
    cui_end_box(app->ui);
    cui_draw_list list = cui_end_frame(app->ui);
    assert(cui_last_error(app->ui) == CUI_OK);
    return list;
}

static const cui_draw_command *find_text(cui_draw_list list, const char *expected) {
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT && text_is(list.commands[i].text, expected))
            return &list.commands[i];
    return NULL;
}

static float text_size(cui_draw_list list, const char *expected) {
    const cui_draw_command *text = find_text(list, expected);
    return text ? text->font_size : 0;
}

static unsigned borders(cui_draw_list list) {
    unsigned count = 0;
    for (size_t i = 0; i < list.count; ++i)
        count += list.commands[i].type == CUI_DRAW_BORDER;
    return count;
}

static void describe(cui_bridge_app *app, cui_id trigger, const char *name,
                     const char *description) {
    const cui_semantic *item = semantic(app, trigger);
    assert(text_is(item->name, name) && text_is(item->details.description, description));
}

static void queue_click(cui_bridge_app *app, cui_id id) {
    cui_rect r = cui_bounds(app->ui, id);
    assert(r.w > 0 && r.h > 0);
    float x = r.x + r.w / 2, y = r.y + r.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void click(cui_bridge_app *app, cui_id id) {
    queue_click(app, id);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void no_event(cui_bridge_app *app) {
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof event,
               CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1 |
                   CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1,
               &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static cui_id picker_scroll_body(cui_bridge_app *app) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].details.scrollable && nodes[i].details.scroll_max_y > 0)
            return nodes[i].id;
    return 0;
}

static void presentation(cui_bridge_app *app, cui_bridge_node picker, cui_bridge_node calendar) {
    const cui_id trigger = app->nodes[picker.slot].id;
    const cui_id calendar_id = app->nodes[calendar.slot].id;
    const cui_date feb4 = {1980, 2, 4}, feb10 = {1980, 2, 10};
    const cui_id monday = cui_calendar_day_id(calendar_id, feb4);
    const cui_id sunday = cui_calendar_day_id(calendar_id, feb10);
    const cui_bridge_date_range_v1 range = {.start = {1980, 2, 4}, .end = {1980, 2, 29}};
    assert(cui_bridge_set_date(app, calendar, range.start) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, picker, range.start) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, picker, "Travel dates") == CUI_BRIDGE_OK);
    assert(text_size(draw_frame(app), "1980-02-04") > 0);
    describe(app, trigger, "Travel dates", "");
    assert(text_is(semantic(app, monday)->name, "1980-02-04"));
    assert(cui_bounds(app->ui, monday).y < cui_bounds(app->ui, sunday).y);

    assert(cui_bridge_date_picker_set_range_v1(app, picker, &range) == CUI_BRIDGE_OK);
    float base_size = text_size(draw_frame(app), "1980-02-04 / 1980-02-29");
    assert(base_size > 0);
    describe(app, trigger, "Travel dates", "1980-02-04 / 1980-02-29");

    cui_bridge_date_presentation_v1 display = {.struct_size = sizeof display,
                                               .schema_version =
                                                   CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
                                               .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date_presentation_v1(app, calendar, &display) == CUI_BRIDGE_OK);
    assert(text_size(draw_frame(app), "04.02.1980 / 29.02.1980") == base_size);
    describe(app, trigger, "Travel dates", "04.02.1980 / 29.02.1980");
    assert(text_is(semantic(app, monday)->name, "04.02.1980"));
    assert(text_is(semantic(app, cui_calendar_navigation_id(calendar_id, 5))->name, "Jahr wählen"));
    cui_rect mon = cui_bounds(app->ui, monday), sun = cui_bounds(app->ui, sunday);
    assert(mon.y == sun.y && mon.x < sun.x);

    unsigned outlined = borders(draw_frame(app));
    display.flags = CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1;
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    unsigned minimal = borders(draw_frame(app));
    assert(minimal < outlined);
    cui_focus(app->ui, trigger);
    assert(borders(draw_frame(app)) > minimal);
    display.flags |= CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1;
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(borders(draw_frame(app)) == minimal && cui_focused(app->ui) == trigger);
    assert(cui_bridge_set_visual_size(app, picker, 620, 0) == CUI_BRIDGE_OK);
    display.pattern_length = sizeof "%d %B %Y" - 1;
    memcpy(display.pattern, "%d %B %Y", display.pattern_length);
    memset(display.pattern + display.pattern_length, 'x',
           sizeof display.pattern - display.pattern_length);
    assert(cui_bridge_set_date_presentation_v1(app, calendar, &display) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, picker, CUI_BRIDGE_SIZE_XL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, calendar, CUI_BRIDGE_SIZE_XL) ==
           CUI_BRIDGE_INVALID_STATE);

    /* Caller storage is copied. Every invalid replacement keeps the mounted display. */
    memset(display.pattern, 0, sizeof display.pattern);
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    display.pattern_length = 2;
    memcpy(display.pattern, "%H", 2);
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    for (size_t i = 0; i < sizeof display.pattern; i += 2)
        memcpy(display.pattern + i, "%B", 2);
    display.pattern_length = sizeof display.pattern;
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    display.pattern_length++;
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(text_size(draw_frame(app), "04 Februar 1980 / 29 Februar 1980") > base_size);
    describe(app, trigger, "Travel dates", "04 Februar 1980 / 29 Februar 1980");

    cui_bridge_date_range_v1 empty = {0};
    assert(cui_bridge_date_picker_set_range_v1(app, picker, &empty) == CUI_BRIDGE_OK);
    assert(text_size(draw_frame(app), "Travel dates") > 0);
    describe(app, trigger, "Travel dates", "");
    no_event(app);

    assert(cui_bridge_set_date_presentation_v1(app, calendar, NULL) == CUI_BRIDGE_OK);
    (void)draw_frame(app);
    assert(text_is(semantic(app, monday)->name, "1980-02-04"));
}

static void historic_popup(cui_bridge_app *app, cui_bridge_node picker) {
    const cui_id trigger = app->nodes[picker.slot].id;
    const cui_id calendar_id = cui_date_picker_calendar_id(trigger);
    assert(cui_bridge_date_picker_set_range_v1(app, picker, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, picker, (cui_bridge_date){1984, 2, 27}) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    click(app, cui_calendar_navigation_id(calendar_id, 5));
    click(app, cui_calendar_navigation_id(calendar_id, 1));
    click(app, cui_calendar_year_id(calendar_id, 1980));
    const cui_id february = cui_calendar_month_id(calendar_id, 2);
    assert(text_is(semantic(app, february)->name, "Februar"));

    /* Switching language while the chooser is open preserves year, view and value. */
    cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display, .schema_version = 1, .locale = CUI_BRIDGE_DATE_LOCALE_FR_V1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(text_is(semantic(app, february)->name, "février"));
    click(app, february);
    cui_id leap_day = cui_calendar_day_id(calendar_id, (cui_date){1980, 2, 29});
    assert(text_is(semantic(app, leap_day)->name, "29/02/1980"));
    no_event(app);
    click(app, leap_day);

    cui_bridge_notification_v1 change;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof change, CUI_BRIDGE_VALUE_DATE_V1,
                                                 &change, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           change.payload_kind == CUI_BRIDGE_PAYLOAD_DATE);
    assert(change.payload.date.year == 1980 && change.payload.date.month == 2 &&
           change.payload.date.day == 29 && !strcmp(text, "1980-02-29") && required == 11);
    assert(cui_focused(app->ui) == trigger);
    describe(app, trigger, "Travel dates", "29/02/1980");
    assert(cui_bridge_set_date_presentation_v1(app, picker, NULL) == CUI_BRIDGE_OK);
    assert(text_size(draw_frame(app), "1980-02-29") > 0);
    describe(app, trigger, "Travel dates", "");
    no_event(app);
}

static cui_bridge_notification_v1 action_notice(cui_bridge_app *app, uint32_t payload,
                                                const char *expected) {
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_DATE_V1 |
                          CUI_BRIDGE_VALUE_DATE_RANGE_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1;
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof event, mask, &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_OK);
    assert(event.payload_kind == payload && !strcmp(text, expected) &&
           required == strlen(expected) + 1);
    return event;
}

static uint64_t popup_notice(cui_bridge_app *app, bool open, uint32_t reason, uint32_t source) {
    cui_bridge_notification_v1 event = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP, "");
    cui_bridge_date_picker_popup_notice_v1 popup = event.payload.date_picker_popup;
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && popup.open == open &&
           popup.reason == reason && popup.source == source &&
           popup.flags ==
               (source ? CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1
                       : 0));
    return event.frame_sequence;
}

static void picker_actions(cui_bridge_app *app, cui_bridge_node picker) {
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const cui_id trigger = app->nodes[picker.slot].id;
    cui_bridge_date_picker_actions_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
        .cleanable = 1,
        .delete_policy = CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1,
        .preset_count = 2,
        .clear_label_length = sizeof "Reset visit" - 1,
        .clear_label = "Reset visit"};
    const cui_bridge_date_picker_preset_v1 original[] = {
        {.dates = {.start = {2024, 3, 5}},
         .label_length = sizeof "Release day" - 1,
         .label = "Release day"},
        {.dates = {.start = {2024, 3, 5}, .end = {2024, 3, 9}},
         .label_length = sizeof "Release week" - 1,
         .label = "Release week"}};
    cui_bridge_date_picker_preset_v1 presets[2];
    memcpy(presets, original, sizeof presets);
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, presets) == CUI_BRIDGE_OK);
    bridge_date_actions *actions = app->nodes[picker.slot].date_actions;
    cui_id day = actions->presets[0].id, week = actions->presets[1].id, clear = actions->clear_id;
    assert(cui_bridge_date_picker_set_popup_events_v1(app, picker, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(text_is(semantic(app, clear)->name, "Reset visit"));
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    memset(presets[0].label, 0, sizeof presets[0].label);
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, presets) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    memcpy(presets, original, sizeof presets);
    presets[1].dates.end = (cui_bridge_date){2024, 2, 28};
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, presets) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(text_is(semantic(app, day)->name, "Release day"));
    assert(cui_bounds(app->ui, week).w == 0);
    click(app, day);
    cui_bridge_notification_v1 change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE, "2024-03-05");
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date.day == 5);
    assert(change.frame_sequence ==
           popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1, pointer));

    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(cui_queue_accessibility_action(app->ui, day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);

    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(cui_focused(app->ui) != trigger);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DELETE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE, "");
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.legacy.value == 0 &&
           !change.payload.date.year && !change.payload.date.month && !change.payload.date.day);
    assert(change.frame_sequence == popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1,
                                                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1));
    assert(cui_bounds(app->ui, clear).w == 0);
    cui_bridge_date selected;
    assert(cui_bridge_get_date(app, picker, &selected) == CUI_BRIDGE_OK && !selected.year);

    const cui_bridge_date_range_v1 range = {.start = {2024, 3, 2}};
    assert(cui_bridge_date_picker_set_range_v1(app, picker, &range) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(text_is(semantic(app, week)->name, "Release week"));
    assert(cui_bounds(app->ui, day).w == 0);
    click(app, week);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "2024-03-05 / 2024-03-09");
    assert(change.payload.date_range.start.day == 5 && change.payload.date_range.end.day == 9);
    assert(change.frame_sequence ==
           popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1, pointer));

    assert(cui_bridge_set_disabled(app, picker, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, clear);
    no_event(app);
    assert(cui_bridge_set_disabled(app, picker, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, clear);
    cui_bridge_notification_v1 legacy;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof legacy, &legacy, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(legacy.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && legacy.legacy.value == 0 &&
           required == 1 && !text[0]);
    cui_bridge_date_range_v1 cleared;
    assert(cui_bridge_date_picker_get_range_v1(app, picker, &cleared) == CUI_BRIDGE_OK &&
           !cleared.start.year && !cleared.end.year);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof legacy,
                                                 CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1, &legacy,
                                                 text, sizeof text, &required) == CUI_BRIDGE_EMPTY);

    app->height = 280;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    cui_id body = picker_scroll_body(app);
    assert(body && text_is(semantic(app, week)->name, "Release week"));
    cui_rect pane = cui_bounds(app->ui, body);
    for (unsigned i = 0; i < 16 && cui_focused(app->ui) != week; ++i) {
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    }
    cui_rect action = cui_bounds(app->ui, week);
    assert(cui_focused(app->ui) == week && semantic(app, body)->details.scroll_y > 0);
    assert(action.y >= pane.y && action.y + action.h <= pane.y + pane.h);
    no_event(app);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "2024-03-05 / 2024-03-09");
    assert(change.frame_sequence == popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1,
                                                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1));
    click(app, clear);
    (void)action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "");
    no_event(app);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    app->height = 720;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!picker_scroll_body(app));
    assert(text_is(semantic(app, week)->name, "Release week"));

    assert(cui_queue_accessibility_action(app->ui, week, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, &config, original) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, week).w == 0);
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof legacy,
               CUI_BRIDGE_VALUE_DATE_RANGE_V1 | CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1, &legacy,
               text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, NULL, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_get_range_v1(app, picker, &cleared) == CUI_BRIDGE_OK &&
           !cleared.start.year && !cleared.end.year);
}

static bool draft_is(cui_bridge_app *app, cui_id id, const char *expected) {
    const cui_semantic *item = semantic(app, id);
    const cui_semantic *list = cui_semantics(app->ui, NULL);
    return text_is(cui_semantic_text_value_v1(app->ui, (size_t)(item - list)), expected);
}

static void queue_draft(cui_bridge_app *app, const char *text) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, text) == CUI_BRIDGE_OK);
}

static void queue_enter(cui_bridge_app *app) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
}

static void picker_entry(cui_bridge_app *app, cui_bridge_node picker) {
    assert(cui_bridge_date_picker_set_range_v1(app, picker, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, picker, (cui_bridge_date){2024, 3, 19}) == CUI_BRIDGE_OK);
    const cui_bridge_date_presentation_v1 display = {.struct_size = sizeof display,
                                                     .schema_version =
                                                         CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
                                                     .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
                                                     .pattern = "%d %B %Y",
                                                     .pattern_length = sizeof "%d %B %Y" - 1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    cui_bridge_date_picker_entry_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1,
        .name = "Reisedatum",
        .name_length = sizeof "Reisedatum" - 1,
        .invalid_message = "Datum prüfen",
        .invalid_message_length = sizeof "Datum prüfen" - 1};
    const cui_id trigger = app->nodes[picker.slot].id;
    cui_bridge_rect entry_bounds, trigger_bounds;
    assert(cui_bridge_date_picker_entry_bounds_v1(app, picker, &entry_bounds) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_date_picker_set_entry_v1(app, picker, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_entry_bounds_v1(app, picker, &entry_bounds) ==
           CUI_BRIDGE_INVALID_STATE);
    config.name[0] = 0;
    assert(cui_bridge_date_picker_set_entry_v1(app, picker, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_id entry = bridge_date_entry_id(&app->nodes[picker.slot]);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_entry_bounds_v1(app, picker, &entry_bounds) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, picker, &trigger_bounds) == CUI_BRIDGE_OK);
    assert(entry_bounds.y + entry_bounds.height <= trigger_bounds.y &&
           entry_bounds.width == trigger_bounds.width);
    assert(text_is(semantic(app, entry)->name, "Reisedatum") && draft_is(app, entry, "19.03.2024"));
    describe(app, trigger, "Travel dates", "19 März 2024");
    click(app, entry);
    assert(cui_focused(app->ui) == entry);
    cui_text_input_state input;
    assert(cui_get_text_input_config(app->ui, &input) && input.owner == entry);
    queue_draft(app, "31.02.2024");
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(draft_is(app, entry, "31.02.2024") && !semantic(app, entry)->details.invalid);
    no_event(app);
    queue_enter(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(draft_is(app, entry, "31.02.2024") && semantic(app, entry)->details.invalid &&
           text_is(semantic(app, entry)->details.description, "Datum prüfen"));
    cui_bridge_date date;
    assert(cui_bridge_get_date(app, picker, &date) == CUI_BRIDGE_OK && date.day == 19);
    no_event(app);

    queue_draft(app, "29.02.1980");
    queue_enter(app);
    queue_click(app, trigger);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE, "1980-02-29");
    assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date.year == 1980);
    assert(change.frame_sequence == popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                                                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1));
    const cui_id calendar = cui_date_picker_calendar_id(trigger);
    assert(cui_bounds(app->ui, cui_calendar_day_id(calendar, (cui_date){1980, 2, 29})).w > 0);
    assert(!cui_get_text_input_config(app->ui, &input));
    click(app, entry);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(cui_focused(app->ui) != entry);
    no_event(app);

    click(app, entry);
    queue_draft(app, "03.03.1980");
    const cui_bridge_date_range_v1 before = {.start = {1980, 2, 25}, .end = {1980, 2, 28}};
    assert(cui_bridge_date_picker_set_range_v1(app, picker, &before) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_id range_entry = bridge_date_entry_id(&app->nodes[picker.slot]);
    assert(range_entry != entry && cui_bounds(app->ui, entry).w == 0);
    assert(draft_is(app, range_entry, "25.02.1980 .. 28.02.1980"));
    click(app, range_entry);
    queue_draft(app, "04.03.1980 .. 02.03.1980");
    queue_enter(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_date_range_v1 dates;
    assert(cui_bridge_date_picker_get_range_v1(app, picker, &dates) == CUI_BRIDGE_OK &&
           dates.start.day == 25 && dates.end.day == 28);
    assert(semantic(app, range_entry)->details.invalid);
    no_event(app);
    queue_draft(app, "02.03.1980 .. 04.03.1980");
    queue_enter(app);
    queue_enter(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "1980-03-02 / 1980-03-04");
    assert(change.payload.date_range.start.day == 2 && change.payload.date_range.end.day == 4);
    no_event(app);

    assert(cui_bridge_set_disabled(app, picker, 1) == CUI_BRIDGE_OK);
    queue_draft(app, "20.03.1980 .. 25.03.1980");
    queue_enter(app);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, range_entry)->disabled &&
           draft_is(app, range_entry, "02.03.1980 .. 04.03.1980"));
    assert(!cui_get_text_input_config(app->ui, &input));
    no_event(app);
    assert(cui_bridge_set_disabled(app, picker, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_date_picker_set_range_v1(app, picker, &before) == CUI_BRIDGE_OK);
    const cui_bridge_date_picker_actions_config_v1 actions = {
        .struct_size = sizeof actions,
        .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
        .cleanable = 1,
        .preset_count = 1};
    const cui_bridge_date_picker_preset_v1 preset = {
        .dates = {.start = {1980, 3, 20}, .end = {1980, 3, 25}},
        .label_length = sizeof "Spring trip" - 1,
        .label = "Spring trip"};
    assert(cui_bridge_date_picker_set_actions_v1(app, picker, &actions, &preset) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(draft_is(app, range_entry, "25.02.1980 .. 28.02.1980"));
    no_event(app);
    const bridge_date_actions *owned = app->nodes[picker.slot].date_actions;
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    click(app, owned->presets[0].id);
    action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "1980-03-20 / 1980-03-25");
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(draft_is(app, range_entry, "20.03.1980 .. 25.03.1980"));
    click(app, owned->clear_id);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "");
    assert(!change.payload.date_range.start.year && !change.payload.date_range.end.year);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(draft_is(app, range_entry, ""));
    no_event(app);

    click(app, range_entry);
    queue_draft(app, "22.04.1980 .. 23.04.1980");
    queue_enter(app);
    assert(cui_bridge_date_picker_set_entry_v1(app, picker, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bounds(app->ui, range_entry).w == 0 && cui_focused(app->ui) != range_entry);
    assert(cui_bridge_date_picker_entry_bounds_v1(app, picker, &entry_bounds) ==
           CUI_BRIDGE_INVALID_STATE);
    no_event(app);
}

static void picker_date_only_scroll(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node picker;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATE_PICKER, "Short date", &picker) ==
           CUI_BRIDGE_OK);
    const cui_id trigger = app->nodes[picker.slot].id;
    const cui_id calendar = cui_date_picker_calendar_id(trigger);
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    const cui_bridge_scrollbar_style_v1 hidden = {.struct_size = sizeof hidden,
                                                  .schema_version = 1,
                                                  .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, picker, &hidden) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, picker, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date(app, picker, (cui_bridge_date){1980, 2, 1}) == CUI_BRIDGE_OK);
    app->width = 240;
    app->height = 180;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_id body = picker_scroll_body(app);
    assert(body && !cui_bounds(app->ui, cui_scrollbar_id(body, true)).w);
    cui_rect pane = cui_bounds(app->ui, body);
    assert(pane.x >= 0 && pane.y >= 0 && pane.x + pane.w <= app->width &&
           pane.y + pane.h <= app->height);
    const cui_id leap_day = cui_calendar_day_id(calendar, (cui_date){1980, 2, 29});
    assert(cui_bounds(app->ui, leap_day).y >= pane.y + pane.h);
    assert(cui_bridge_queue_scroll(app, pane.x + 40, pane.y + 40, 0, -20) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    no_event(app);
    assert(cui_bounds(app->ui, leap_day).y < pane.y + pane.h);
    click(app, leap_day);
    assert(action_notice(app, CUI_BRIDGE_PAYLOAD_DATE, "1980-02-29").payload.date.day == 29);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1, pointer);

    const cui_bridge_date_range_v1 range = {.start = {1980, 2, 4}};
    assert(cui_bridge_date_picker_set_range_v1(app, picker, &range) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, body)->details.scroll_y == 0);
    pane = cui_bounds(app->ui, body);
    assert(cui_bridge_queue_scroll(app, pane.x + 40, pane.y + 40, 0, -20) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    no_event(app);
    click(app, leap_day);
    cui_bridge_notification_v1 change =
        action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_RANGE, "1980-02-04 / 1980-02-29");
    assert(change.payload.date_range.start.day == 4 && change.payload.date_range.end.day == 29);
    assert(change.frame_sequence ==
           popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1, pointer));

    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    app->width = 130;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_INVALID_VIEWPORT_V1, 0);
    assert(semantic(app, trigger)->disabled && cui_bounds(app->ui, trigger).w > 0);
    no_event(app);
    assert(cui_bridge_node_remove(app, picker) == CUI_BRIDGE_OK);
    app->height = app->width = 720;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void picker_date_time(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node picker;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATE_TIME_PICKER, "civil", &picker) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, picker, "Appointment") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, picker, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, picker, 310, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_DATE_TIME_V1);
    assert(cui_bridge_date_picker_set_popup_events_v1(app, picker, 1) == CUI_BRIDGE_OK);
    cui_bridge_date_time_v1 value;
    assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) == CUI_BRIDGE_OK &&
           !value.date.year && !value.time.hour);
    assert(cui_bridge_set_date(app, picker, (cui_bridge_date){1980, 2, 28}) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_date_time_picker_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
        .precision = CUI_BRIDGE_DATE_TIME_SECOND_V1,
        .flags = CUI_BRIDGE_DATE_TIME_TWELVE_HOUR_V1 | CUI_BRIDGE_DATE_TIME_CLEANABLE_V1,
        .default_time = {8, 15, 22},
        .delete_policy = CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1,
        .preset_count = 1,
        .time_label = "Uhrzeit",
        .time_label_length = sizeof "Uhrzeit" - 1};
    cui_bridge_date_time_picker_preset_v1 preset = {
        .value = {.date = {1980, 3, 3}, .time = {14, 25, 30}},
        .has_time = 1,
        .label = "Team review",
        .label_length = sizeof "Team review" - 1};
    assert(cui_bridge_date_time_picker_configure_v1(app, picker, &config, &preset) ==
           CUI_BRIDGE_OK);
    memset(preset.label, 0, sizeof preset.label);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) == CUI_BRIDGE_OK &&
           !value.date.year && value.time.hour == 8 && value.time.second == 22);
    no_event(app);

    const cui_bridge_date_presentation_v1 display = {.struct_size = sizeof display,
                                                     .schema_version =
                                                         CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1,
                                                     .locale = CUI_BRIDGE_DATE_LOCALE_DE_V1,
                                                     .pattern = "%d.%m.%Y %T",
                                                     .pattern_length = sizeof "%d.%m.%Y %T" - 1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    value = (cui_bridge_date_time_v1){.date = {1980, 2, 28}, .time = {10, 40, 58}};
    assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
    const cui_id trigger = app->nodes[picker.slot].id;
    const cui_id calendar = cui_date_picker_calendar_id(trigger);
    const cui_id time = cui_date_time_picker_time_id(trigger);
    const cui_id leap_day = cui_calendar_day_id(calendar, (cui_date){1980, 2, 29});
    const bridge_date_time *owned = app->nodes[picker.slot].date_time;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    cui_bridge_rect bounds;
    assert(cui_bridge_date_time_picker_time_bounds_v1(app, picker, 1, &bounds) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    describe(app, trigger, "Appointment", "28.02.1980 10:40:58");
    no_event(app);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(cui_bridge_date_time_picker_time_bounds_v1(app, picker, 3, &bounds) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == cui_calendar_day_id(calendar, (cui_date){1980, 2, 28}));
    assert(text_is(semantic(app, owned->presets[0].id)->name, "Team review"));
    cui_bridge_rect baseline;
    assert(cui_bridge_date_time_picker_time_bounds_v1(app, picker, 1, &baseline) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                                                        CUI_BRIDGE_TEXT_DEFAULT_FAMILY,
                                              .family = 93,
                                              .font_size = 24,
                                              .line_height = 32};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    const cui_draw_list styled = draw_frame(app);
    const cui_draw_command *minute = find_text(styled, "40");
    assert(minute && minute->font_size == 24 && minute->text_style.family == 93);
    const cui_draw_command *caption = find_text(styled, "Uhrzeit");
    assert(caption && caption->font_size == 24 && caption->text_style.family == 93);
    assert(cui_bridge_date_time_picker_time_bounds_v1(app, picker, 1, &bounds) == CUI_BRIDGE_OK);
    assert(bounds.width > baseline.width && bounds.height == 36);
    no_event(app);
    assert(cui_bridge_date_time_picker_configure_v1(app, picker, &config, &preset) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    click(app, leap_day);
    cui_bridge_notification_v1 change =
        action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_TIME, "1980-02-29T10:40:58");
    assert(change.node_kind == CUI_BRIDGE_DATE_TIME_PICKER &&
           change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           change.payload.date_time.date.day == 29 && change.payload.date_time.time.second == 58);
    no_event(app);
    click(app, cui_time_segment_id(time, 1));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_UP_ARROW, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_TIME, "1980-02-29T10:41:58");
    assert(change.payload.date_time.time.minute == 41);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == cui_time_segment_id(time, 1));
    no_event(app);
    assert(cui_queue_accessibility_action(app->ui, leap_day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
                 CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    no_event(app);

    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    click(app, owned->presets[0].id);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_TIME, "1980-03-03T14:25:30");
    assert(change.frame_sequence ==
           popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1, pointer));
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    click(app, cui_time_segment_id(time, 0));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DELETE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_TIME, "");
    assert(!change.payload.date_time.date.year && change.payload.date_time.time.hour == 8 &&
           change.payload.date_time.time.second == 22 && change.legacy.value == 0);
    assert(change.frame_sequence == popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1,
                                                 CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1));

    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    app->height = 180;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_id body = picker_scroll_body(app);
    assert(body && !semantic(app, trigger)->disabled);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, cui_scrollbar_id(body, true))->role == CUI_ROLE_SCROLLBAR);
    no_event(app);
    cui_rect pane = cui_bounds(app->ui, body);
    assert(pane.y >= 0 && pane.y + pane.h <= app->height);
    float x = pane.x + 20, y = pane.y + pane.h - 20;
    float before = semantic(app, body)->details.scroll_y;
    assert(cui_bridge_queue_scroll(app, x, y, 0, -1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, body)->details.scroll_y > before);
    no_event(app);

    const cui_bridge_scrollbar_style_v1 hidden = {.struct_size = sizeof hidden,
                                                  .schema_version = 1,
                                                  .visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1};
    assert(cui_bridge_set_scrollbar_style_v1(app, picker, &hidden) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_bounds(app->ui, cui_scrollbar_id(body, true)).w);
    before = semantic(app, body)->details.scroll_y;
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 7,
                       .x = x,
                       .y = y};
    assert(cui_queue_event(app->ui, touch));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    touch.type = CUI_EVENT_POINTER_MOVE;
    touch.y -= 32;
    assert(cui_queue_event(app->ui, touch));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, body)->details.scroll_y > before);
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(app->ui, touch));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    no_event(app);

    assert(cui_bridge_queue_scroll(app, x, y, 0, 50) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, body)->details.scroll_y == 0);
    cui_id hour = cui_time_segment_id(time, 0);
    assert(cui_bounds(app->ui, hour).y >= pane.y + pane.h);
    assert(cui_queue_accessibility_action(app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == hour && semantic(app, body)->details.scroll_y > 0);
    cui_rect hour_bounds = cui_bounds(app->ui, hour);
    assert(hour_bounds.y >= pane.y && hour_bounds.y + hour_bounds.h <= pane.y + pane.h);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_TAB, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == owned->presets[0].id);
    cui_rect preset_bounds = cui_bounds(app->ui, owned->presets[0].id);
    assert(preset_bounds.y >= pane.y && preset_bounds.y + preset_bounds.h <= pane.y + pane.h);
    no_event(app);
    click(app, owned->presets[0].id);
    change = action_notice(app, CUI_BRIDGE_PAYLOAD_DATE_TIME, "1980-03-03T14:25:30");
    assert(change.frame_sequence ==
           popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1, pointer));
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    assert(semantic(app, body)->details.scroll_y == 0);
    app->height = 720;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!picker_scroll_body(app));
    no_event(app);
    app->height = 40;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(semantic(app, trigger)->disabled && cui_bounds(app->ui, trigger).w > 0);
    popup_notice(app, false, CUI_BRIDGE_DATE_PICKER_POPUP_INVALID_VIEWPORT_V1, 0);
    click(app, trigger);
    no_event(app);
    app->height = 720;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!semantic(app, trigger)->disabled);

    assert(cui_bridge_date_time_picker_configure_v1(app, picker, NULL, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &value) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) == CUI_BRIDGE_OK &&
           value.date.day == 28 && value.time.second == 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    no_event(app);
    click(app, trigger);
    popup_notice(app, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1, pointer);
    click(app, leap_day);
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof change, &change, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(change.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY && change.legacy.value == 19800229 &&
           !strcmp(text, "1980-02-29T10:40:00"));
    click(app, leap_day);
    assert(cui_bridge_node_remove(app, picker) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) ==
           CUI_BRIDGE_STALE_HANDLE);
    no_event(app);
}

static void scoped_picker(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node picker;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATE_PICKER, "Appointment", &picker) ==
           CUI_BRIDGE_OK);
    const cui_bridge_date selected = {1984, 2, 27};
    assert(cui_bridge_set_date(app, picker, selected) == CUI_BRIDGE_OK);
    const cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display, .schema_version = 1, .locale = CUI_BRIDGE_DATE_LOCALE_FR_V1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    const cui_id trigger = app->nodes[picker.slot].id;
    const cui_id day =
        cui_calendar_day_id(cui_date_picker_calendar_id(trigger), (cui_date){1984, 2, 27});
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    click(app, trigger);
    const cui_rect prior = cui_bounds(app->ui, day);
    assert(prior.w > 0 && cui_focused(app->ui) == day);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 93,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .line_height = 26,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    const cui_draw_list draw = draw_frame(app);
    const cui_draw_command *digit = find_text(draw, "27");
    assert(digit && digit->text_style.family == 93 &&
           digit->text_style.weight == CUI_TEXT_WEIGHT_BOLD && digit->bounds.h == 26);
    assert(cui_bounds(app->ui, day).w == prior.w && cui_bounds(app->ui, day).h == prior.h);
    assert(cui_focused(app->ui) == day && semantic(app, day)->details.selected);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, picker) == CUI_BRIDGE_OK);
}

int main(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 720,
                                  .height = 720,
                                  .max_nodes = 16};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, picker, calendar;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           0);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DATE_PICKER, "picker", &picker) == 0);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_CALENDAR, "calendar", &calendar) == 0);
    assert(cui_bridge_set_date_presentation_v1(app, root, NULL) == CUI_BRIDGE_INVALID_STATE);
    presentation(app, picker, calendar);
    historic_popup(app, picker);
    picker_actions(app, picker);
    picker_entry(app, picker);
    cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display, .schema_version = 1, .locale = CUI_BRIDGE_DATE_LOCALE_JA_V1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, picker) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date_presentation_v1(app, picker, NULL) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, calendar) == CUI_BRIDGE_OK);
    picker_date_only_scroll(app, root);
    picker_date_time(app, root);
    scoped_picker(app, root);
    cui_bridge_destroy(app);
    return 0;
}
