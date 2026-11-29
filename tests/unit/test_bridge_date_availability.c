/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

static const cui_date nov27 = {2026, 11, 27}, nov28 = {2026, 11, 28}, dec3 = {2026, 12, 3};

static const uint32_t date_notices = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_RANGE_V1 |
                                     CUI_BRIDGE_VALUE_DATE_TIME_V1 |
                                     CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1;

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, picker;
    cui_id trigger, calendar;
} fixture;

static fixture setup(cui_bridge_kind kind) {
    fixture f = {0};
    cui_bridge_status status;
    f.app = cui_bridge_create(&(cui_bridge_options){.struct_size = sizeof(cui_bridge_options),
                                                    .abi_version = CUI_BRIDGE_ABI_VERSION,
                                                    .width = 720,
                                                    .height = 620,
                                                    .max_events = 16},
                              &status);
    assert(f.app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root",
                                  &f.root) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.root, kind, "appointment", &f.picker) == CUI_BRIDGE_OK);
    f.trigger = f.app->nodes[f.picker.slot].id;
    f.calendar = kind == CUI_BRIDGE_CALENDAR ? f.trigger : cui_date_picker_calendar_id(f.trigger);
    return f;
}

static const cui_semantic *semantic(fixture f, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(f.app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}

static void step(fixture f) {
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_OK);
}

static void click(fixture f, cui_id id) {
    cui_rect rect = cui_bounds(f.app->ui, id);
    assert(rect.w > 0 && rect.h > 0);
    float x = rect.x + rect.w / 2, y = rect.y + rect.h / 2;
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(f);
}

static bool queue_accessibility_activation(fixture f, cui_id id) {
    return cui_queue_event(f.app->ui,
                           (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                       .accessibility_target = id,
                                       .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE});
}

static void activate(fixture f, cui_id id) {
    assert(queue_accessibility_activation(f, id));
    step(f);
}

static void key(fixture f, cui_bridge_key key, unsigned mods) {
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, key, mods, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_UP, key, mods, 0) == CUI_BRIDGE_OK);
}

static cui_bridge_status poll(fixture f, cui_bridge_notification_v1 *notice) {
    char text[40];
    uint32_t required;
    return cui_bridge_poll_value_notification_v1(f.app, sizeof *notice, date_notices, notice, text,
                                                 sizeof text, &required);
}

static void empty(fixture f) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, &notice) == CUI_BRIDGE_EMPTY);
}

static cui_bridge_notification_value_v1 take(fixture f, uint32_t kind, uint32_t payload) {
    cui_bridge_notification_v1 notice;
    assert(poll(f, &notice) == CUI_BRIDGE_OK);
    assert(notice.node.slot == f.picker.slot && notice.node.generation == f.picker.generation &&
           notice.kind == kind && notice.payload_kind == payload && notice.frame_sequence);
    return notice.payload;
}

static void popup(fixture f, bool open, uint32_t reason) {
    cui_bridge_date_picker_popup_notice_v1 edge =
        take(f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP)
            .date_picker_popup;
    assert(edge.open == (uint32_t)open && edge.reason == reason);
}

static cui_bridge_date_availability_v1 window(void) {
    return (cui_bridge_date_availability_v1){.struct_size = sizeof(cui_bridge_date_availability_v1),
                                             .schema_version =
                                                 CUI_BRIDGE_DATE_AVAILABILITY_VERSION_V1,
                                             .minimum = {2026, 11, 1},
                                             .maximum = {2026, 12, 31}};
}

static void configure(fixture f) {
    cui_bridge_date_availability_v1 config = window();
    config.blackout_count = 3;
    cui_bridge_date_range_v1 spans[] = {{.start = {2026, 12, 20}, .end = {2026, 12, 20}},
                                        {.start = {2026, 11, 29}, .end = {2026, 12, 2}},
                                        {.start = {2026, 11, 28}, .end = {2026, 11, 29}}};
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &config, spans) == CUI_BRIDGE_OK);
    /* The bridge must own the policy even after these records leave scope. */
    memset(spans, 0, sizeof spans);
}

static void select_nov27(fixture f) {
    assert(cui_bridge_set_date(f.app, f.picker, (cui_bridge_date){2026, 11, 27}) == CUI_BRIDGE_OK);
}

static bool available(fixture f, cui_bridge_date date) {
    uint32_t available = 9;
    assert(cui_bridge_date_is_available_v1(f.app, f.picker, date, &available) == CUI_BRIDGE_OK);
    assert(available <= 1);
    return available == 1;
}

static void calendar_constraints(void) {
    fixture f = setup(CUI_BRIDGE_CALENDAR);
    cui_bridge_date_availability_v1 incompatible = window();
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &incompatible, NULL) ==
           CUI_BRIDGE_INVALID_STATE);
    select_nov27(f);
    configure(f);
    assert(available(f, (cui_bridge_date){2026, 11, 1}));
    assert(!available(f, (cui_bridge_date){2026, 11, 28}));
    assert(!available(f, (cui_bridge_date){2026, 12, 2}));
    assert(available(f, (cui_bridge_date){2026, 12, 3}));
    assert(!available(f, (cui_bridge_date){2027, 1, 1}));
    assert(available(f, (cui_bridge_date){2026, 12, 31}));
    uint32_t available_flag = 9;
    assert(cui_bridge_date_is_available_v1(f.app, f.picker, (cui_bridge_date){2026, 2, 29},
                                           &available_flag) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(available_flag == 9);
    assert(cui_bridge_set_date(f.app, f.picker, (cui_bridge_date){2026, 11, 28}) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    incompatible.blackout_count = 1;
    const cui_bridge_date_range_v1 reversed = {.start = {2026, 12, 3}, .end = {2026, 12, 1}};
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &incompatible, &reversed) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!available(f, (cui_bridge_date){2026, 12, 2}));
    step(f);
    cui_id blocked = cui_calendar_day_id(f.calendar, nov28);
    assert(semantic(f, blocked) && semantic(f, blocked)->disabled);
    click(f, blocked);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, f.picker, 1) == CUI_BRIDGE_OK);
    assert(available(f, (cui_bridge_date){2026, 11, 27}));
    assert(cui_bridge_set_disabled(f.app, f.picker, 0) == CUI_BRIDGE_OK);
    step(f);
    cui_focus(f.app->ui, cui_calendar_day_id(f.calendar, nov27));
    key(f, CUI_BRIDGE_KEY_RIGHT, 0);
    step(f);
    empty(f);
    assert(cui_focused(f.app->ui) == cui_calendar_day_id(f.calendar, dec3));
    key(f, CUI_BRIDGE_KEY_ENTER, 0);
    step(f);
    cui_bridge_date applied = take(f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_DATE).date;
    assert(applied.year == 2026 && applied.month == 12 && applied.day == 3);
    empty(f);
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, NULL, NULL) == CUI_BRIDGE_OK);
    assert(available(f, (cui_bridge_date){2026, 12, 2}));
    assert(cui_bridge_node_remove(f.app, f.picker) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, NULL, NULL) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(f.app);
}

static void date_range(bool actions) {
    fixture f = setup(CUI_BRIDGE_DATE_PICKER);
    const cui_bridge_date_range_v1 initial = {.start = {2026, 11, 27}};
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, &initial) == CUI_BRIDGE_OK);
    configure(f);
    const cui_bridge_date_range_v1 blocked_range = {.start = {2026, 11, 27}, .end = {2026, 12, 2}};
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, &blocked_range) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_date_picker_set_popup_events_v1(f.app, f.picker, 1) == CUI_BRIDGE_OK);
    const cui_bridge_date_picker_entry_config_v1 field = {
        .struct_size = sizeof field, .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
    assert(cui_bridge_date_picker_set_entry_v1(f.app, f.picker, &field) == CUI_BRIDGE_OK);
    if (actions) {
        const cui_bridge_date_picker_actions_config_v1 config = {
            .struct_size = sizeof config,
            .schema_version = CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1,
            .preset_count = 2};
        const cui_bridge_date_picker_preset_v1 presets[] = {
            {.dates = blocked_range,
             .label = "Unavailable",
             .label_length = sizeof "Unavailable" - 1},
            {.dates = {.start = {2026, 11, 27}, .end = {2026, 12, 3}},
             .label = "December visit",
             .label_length = sizeof "December visit" - 1}};
        assert(cui_bridge_date_picker_set_actions_v1(f.app, f.picker, &config, presets) ==
               CUI_BRIDGE_OK);
    }
    step(f);
    const cui_id entry = bridge_date_entry_id(&f.app->nodes[f.picker.slot]);
    click(f, entry);
    key(f, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL);
    assert(cui_bridge_queue_text(f.app, "2026-11-27 .. 2026-12-02") == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER, 0);
    step(f);
    assert(semantic(f, entry)->details.invalid);
    empty(f);

    if (actions) {
        activate(f, f.trigger);
        popup(f, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1);
        const bridge_date_actions *owned = f.app->nodes[f.picker.slot].date_actions;
        assert(!semantic(f, owned->presets[0].id));
        assert(semantic(f, owned->presets[1].id));
        activate(f, owned->presets[1].id);
    } else {
        click(f, f.trigger);
        popup(f, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1);
        cui_id blocked = cui_calendar_day_id(f.calendar, nov28);
        assert(semantic(f, blocked) && semantic(f, blocked)->disabled);
        assert(!queue_accessibility_activation(f, blocked));
        assert(cui_last_error(f.app->ui) == CUI_ERROR_INVALID_ACTION);
        cui_clear_error(f.app->ui);
        step(f);
        empty(f);
        activate(f, cui_calendar_navigation_id(f.calendar, 3));
        activate(f, cui_calendar_day_id(f.calendar, dec3));
    }
    cui_bridge_date_range_notice_v1 range =
        take(f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_DATE_RANGE).date_range;
    assert(range.start.day == 27 && range.end.month == 12 && range.end.day == 3);
    popup(f, false,
          actions ? CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1
                  : CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1);
    empty(f);

    /* Empty ranges keep a useful calendar anchor under a narrowed rule. */
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, &(cui_bridge_date_range_v1){0}) ==
           CUI_BRIDGE_OK);
    assert(f.app->nodes[f.picker.slot].date_picker_state.calendar.month.year == 2026);
    const cui_bridge_date_range_v1 closure = {.start = {2026, 11, 28}, .end = {2026, 11, 29}};
    cui_bridge_date_availability_v1 bounds = window();
    bounds.minimum = bounds.maximum = (cui_bridge_date){0};
    bounds.blackout_count = 1;
    /* A blackout-only rule can preserve the eligible month already displayed. */
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &bounds, &closure) ==
           CUI_BRIDGE_OK);
    assert(f.app->nodes[f.picker.slot].date_picker_state.calendar.month.year == 2026);
    bounds.minimum = (cui_bridge_date){2026, 11, 1};
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &bounds, &closure) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, NULL) == CUI_BRIDGE_OK);
    cui_bridge_date single;
    assert(cui_bridge_get_date(f.app, f.picker, &single) == CUI_BRIDGE_OK && single.year == 2026 &&
           single.month == 11 && single.day == 1);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void date_time_constraints(void) {
    fixture f = setup(CUI_BRIDGE_DATE_TIME_PICKER);
    const cui_bridge_date_time_picker_config_v1 config = {
        .struct_size = sizeof config,
        .schema_version = CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1,
        .precision = CUI_BRIDGE_DATE_TIME_SECOND_V1,
        .preset_count = 2};
    const cui_bridge_date_time_picker_preset_v1 presets[] = {
        {.value = {.date = {2026, 11, 2}}, .label = "Unavailable", .label_length = 11},
        {.value = {.date = {2026, 11, 3}, .time = {9, 30, 42}},
         .has_time = 1,
         .label = "First appointment",
         .label_length = 17}};
    assert(cui_bridge_date_time_picker_configure_v1(f.app, f.picker, &config, presets) ==
           CUI_BRIDGE_OK);
    cui_bridge_date_availability_v1 bounds = window();
    bounds.blackout_count = 1;
    const cui_bridge_date_range_v1 closure = {.start = {2026, 11, 1}, .end = {2026, 11, 2}};
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &bounds, &closure) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_popup_events_v1(f.app, f.picker, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_date_time_picker_set_value_v1(f.app, f.picker, &presets[0].value) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(f);
    click(f, f.trigger);
    popup(f, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1);
    assert(semantic(f, cui_calendar_day_id(f.calendar, (cui_date){2026, 11, 3})));
    const bridge_date_time *owned = f.app->nodes[f.picker.slot].date_time;
    assert(!semantic(f, owned->presets[0].id) && semantic(f, owned->presets[1].id));
    activate(f, owned->presets[1].id);
    cui_bridge_date_time_v1 value =
        take(f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_DATE_TIME).date_time;
    assert(value.date.year == 2026 && value.date.day == 3 && value.time.second == 42);
    popup(f, false, CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1);

    click(f, f.trigger);
    popup(f, true, CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1);
    bounds.minimum.day = 4;
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &bounds, &closure) ==
           CUI_BRIDGE_INVALID_STATE);
    step(f);
    assert(semantic(f, f.trigger)->details.expanded);
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, NULL, NULL) == CUI_BRIDGE_OK);
    step(f);
    assert(!semantic(f, f.trigger)->details.expanded);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void no_eligible_day(void) {
    fixture f = setup(CUI_BRIDGE_DATE_PICKER);
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, &(cui_bridge_date_range_v1){0}) ==
           CUI_BRIDGE_OK);
    cui_bridge_date_availability_v1 bounds = window();
    bounds.minimum = bounds.maximum = (cui_bridge_date){9999, 12, 31};
    bounds.blackout_count = 1;
    const cui_bridge_date_range_v1 closure = {.start = {9999, 12, 31}, .end = {9999, 12, 31}};
    assert(cui_bridge_set_date_availability_v1(f.app, f.picker, &bounds, &closure) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_date_picker_set_range_v1(f.app, f.picker, NULL) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_date_range_v1 range;
    assert(cui_bridge_date_picker_get_range_v1(f.app, f.picker, &range) == CUI_BRIDGE_OK &&
           !range.start.year && !range.end.year);
    assert(cui_bridge_node_remove(f.app, f.picker) == CUI_BRIDGE_OK);
    cui_bridge_destroy(f.app);
}

int main(void) {
    calendar_constraints();
    date_range(false);
    date_range(true);
    date_time_constraints();
    no_eligible_day();
    return 0;
}
