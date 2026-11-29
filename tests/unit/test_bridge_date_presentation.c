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

static float text_size(cui_draw_list list, const char *expected) {
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT && text_is(list.commands[i].text, expected))
            return list.commands[i].font_size;
    return 0;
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

static void click(cui_bridge_app *app, cui_id id) {
    cui_rect r = cui_bounds(app->ui, id);
    assert(r.w > 0 && r.h > 0);
    float x = r.x + r.w / 2, y = r.y + r.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void no_event(cui_bridge_app *app) {
    cui_bridge_notification_v1 event;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof event, CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1, &event,
               text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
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
    cui_bridge_date_presentation_v1 display = {
        .struct_size = sizeof display, .schema_version = 1, .locale = CUI_BRIDGE_DATE_LOCALE_JA_V1};
    assert(cui_bridge_set_date_presentation_v1(app, picker, &display) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, picker) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date_presentation_v1(app, picker, NULL) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
    return 0;
}
