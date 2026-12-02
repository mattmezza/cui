/* SPDX-License-Identifier: MIT */
#undef NDEBUG
#include "cui/cui_software.h"
#include <assert.h>

#define CUI_BRIDGE_BUILD 1
#define CUI_BRIDGE_WITH_SDL 1
#include "../../src/bridge/cui_bridge.c"

static cui_draw_list rendered;
static bool capture_draw(cui_software *renderer, const cui_draw_list *draw, cui_color clear) {
    (void)renderer;
    (void)clear;
    rendered = *draw;
    return true;
}

#define CUI_BRIDGE_TEST_RENDER capture_draw
#include "../fixtures/bridge_step_software.h"

static cui_bridge_app *create(cui_bridge_node *chart) {
    cui_bridge_status status;
    cui_bridge_options opts = {.struct_size = sizeof opts,
                               .abi_version = CUI_BRIDGE_ABI_VERSION,
                               .backend = CUI_BRIDGE_BACKEND_SDL,
                               .width = 460,
                               .height = 340,
                               .max_nodes = 16};
    cui_bridge_app *app = cui_bridge_create(&opts, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_CHART, "metrics", chart) == CUI_BRIDGE_OK);
    return app;
}

static bool has_text(const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < rendered.count; i++) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_TEXT && draw->text.length == length &&
            !memcmp(draw->text.data, text, length))
            return true;
    }
    return false;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
}

static void move(cui_bridge_app *app, cui_bridge_node chart, float x, float y) {
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, bounds.x + x, bounds.y + y) ==
           CUI_BRIDGE_OK);
    step(app);
}

static void expect_bitmap(const bridge_chart_owned *state, unsigned width, unsigned height) {
    for (size_t i = 0; i < rendered.count; i++) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_IMAGE && draw->bitmap.bitmap.pixels == state->state.pixels) {
            const cui_bitmap bitmap = draw->bitmap.bitmap;
            assert(bitmap.width == width && bitmap.height == height &&
                   bitmap.stride == (size_t)width * 4 && bitmap.revision == state->state.revision);
            return;
        }
    }
    assert(false);
}

static void has_bitmap(const bridge_chart_owned *state) {
    expect_bitmap(state, 320, 200);
}

static void read_datum(cui_bridge_app *app, cui_bridge_node chart, const char *expected,
                       double expected_value) {
    char label[129];
    uint32_t required;
    double value;
    assert(cui_bridge_chart_get_datum(app, chart, 1, label, sizeof label, &required, &value) ==
           CUI_BRIDGE_OK);
    assert(!strcmp(label, expected) && required == strlen(expected) + 1 && value == expected_value);
}

static void test_series_and_atomic_replacement(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    char feb[] = "February", name[] = "Sales", target[] = "Target";
    cui_bridge_chart_datum_v1 data[] = {
        {"January", 11, 0, 0, 0, 0, 0}, {feb, 27, 0, 0, 0, 0, 0}, {"March", 35, 0, 0, 0, 0, 0}};
    double values[] = {62, 88, 72};
    cui_bridge_chart_series_v1 extra = {target, values, 3, 0x14b898ff, 0x14b89840};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = 3,
                                       .extra_series_count = 1,
                                       .primary_rgba = 0x5533ddff,
                                       .data = data,
                                       .extra_series = &extra,
                                       .primary_name_utf8 = name};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    feb[0] = 'X';
    name[0] = 'X';
    target[0] = 'X';
    values[1] = 99;
    data[1].value = 8;
    extra.color_rgba = 0;
    step(app);
    bridge_chart_owned *current = bridge_node(app, chart)->chart;
    has_bitmap(current);
    read_datum(app, chart, "February", 27);
    move(app, chart, 168, 60);
    has_bitmap(current);
    assert(current->state.hovered == 1 && has_text("Sales") && has_text("Target") &&
           has_text("27") && has_text("88") && !has_text("99"));
    assert(current->series->views[0].color.g == 0xb8);
    uint64_t revision = current->state.revision;

    extra.count = 2;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    extra.count = 3;
    values[1] = NAN;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    values[1] = 99;
    model.kind = CUI_BRIDGE_CHART_BAR_V1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    model.kind = CUI_BRIDGE_CHART_LINE_V1;
    model.datum_count = CUI_BRIDGE_CHART_MAX_DATA_V1 + 1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_CAPACITY);
    model.datum_count = 3;
    model.extra_series_count = CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1 + 1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_CAPACITY);
    model.extra_series_count = 1;
    model.primary_name_utf8 = "\xff";
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_UTF8);
    model.primary_name_utf8 = name;
    model.schema_version = 2;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(bridge_node(app, chart)->chart == current && current->state.hovered == 1);
    step(app);
    assert(current->state.revision == revision && has_text("88"));

    assert(cui_bridge_set_disabled(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(current->state.hovered == SIZE_MAX && !has_text("88"));
    assert(cui_bridge_set_disabled(app, chart, 0) == CUI_BRIDGE_OK);

    unsigned char *pixels = current->state.pixels;
    model.schema_version = 1;
    model.kind = CUI_BRIDGE_CHART_AREA_V1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    current = bridge_node(app, chart)->chart;
    assert(current->state.hovered == SIZE_MAX && current->state.pixels == pixels);
    step(app);
    has_bitmap(current);
    assert(current->state.revision > revision && current->series_count == 1);
    read_datum(app, chart, "Xebruary", 8);
    assert(cui_bridge_chart_set_kind(app, chart, CUI_BRIDGE_CHART_BAR_V1) == CUI_BRIDGE_OK);
    assert(!current->model_v1 && !current->series && !current->series_count);
    step(app);
    has_bitmap(current);
    read_datum(app, chart, "Xebruary", 8);
    cui_bridge_destroy(app);
}

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node chart;
    unsigned calls;
    bool fail, invalid_row;
} tooltip_probe;

static bool build_tooltip(const cui_chart_tooltip_info *info, cui_chart_tooltip_builder *builder,
                          void *user) {
    tooltip_probe *probe = user;
    assert(info->kind == CUI_CHART_LINE && info->index == 1 && info->value_count == 2);
    assert(info->datum->value == 27 && info->values[1] == 88);
    assert(info->has_fallback_title && info->fallback_title.length == 8 &&
           !memcmp(info->fallback_title.data, "February", 8));
    if (++probe->calls == 1) {
        assert(cui_bridge_node_remove(probe->app, probe->chart) == CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_chart_set_tooltip_v1(probe->app, probe->chart, NULL) ==
               CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_step(probe->app, .016f) == CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_request_close(probe->app) == CUI_BRIDGE_INVALID_STATE);
        cui_bridge_destroy(probe->app);
    }
    if (probe->fail)
        return false;
    if (probe->invalid_row) {
        assert(!cui_bridge_chart_tooltip_add_row_v1(builder, NULL));
        return true;
    }
    char row_text[] = "61 below plan";
    const cui_chart_tooltip_row row = {.label = {"Variance", 8},
                                       .value = {row_text, sizeof row_text - 1}};
    bool ok = cui_bridge_chart_tooltip_set_title_v1(builder, (cui_str){"Monthly plan", 12}) &&
              cui_bridge_chart_tooltip_add_row_v1(builder, &row);
    memset(row_text, 'X', sizeof row_text - 1);
    return ok;
}

static bool has_tooltip_fill(void) {
    for (size_t i = 0; i < rendered.count; i++) {
        const cui_draw_command *command = &rendered.commands[i];
        if (command->type == CUI_DRAW_RECT && command->color.r == 19 && command->color.g == 37 &&
            command->color.b == 61 && command->color.a == 255)
            return true;
    }
    return false;
}

static void test_retained_tooltip(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    tooltip_probe probe = {.app = app, .chart = chart};
    cui_chart_tooltip_style style;
    assert(cui_chart_tooltip_style_project(&app->theme, 16, 16, &style));
    style.background = (cui_color){19, 37, 61, 255};
    const cui_chart_tooltip_style valid_style = style;
    cui_bridge_chart_tooltip_v1 tooltip = {.struct_size = sizeof tooltip,
                                           .schema_version = 1,
                                           .build = build_tooltip,
                                           .user = &probe,
                                           .style = &style};
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip) == CUI_BRIDGE_OK);
    tooltip.build = NULL;
    tooltip.user = NULL;
    style.font_size = NAN;
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip) == CUI_BRIDGE_INVALID_ARGUMENT);

    const cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "January", .value = 11},
                                              {.label_utf8 = "February", .value = 27},
                                              {.label_utf8 = "March", .value = 35}};
    const double target[] = {62, 88, 72};
    const cui_bridge_chart_series_v1 extra = {"Target", target, 3, 0, 0};
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = CUI_BRIDGE_CHART_LINE_V1,
                                             .datum_count = 3,
                                             .extra_series_count = 1,
                                             .data = data,
                                             .extra_series = &extra,
                                             .primary_name_utf8 = "Plan"};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 0);
    move(app, chart, 168, 60);
    assert(probe.calls == 1 && has_text("Monthly plan") && has_text("Variance") &&
           has_text("61 below plan") && !has_text("88") && has_tooltip_fill());
    cui_bridge_collection_notification_v1 event;
    uint32_t text_required, selection_required;
    assert(cui_bridge_poll_collection_notification_v2(
               app, sizeof event, CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2, &event, NULL, 0,
               &text_required, NULL, 0, &selection_required, NULL) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(probe.calls == 2);

    assert(cui_bridge_set_disabled(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 2 && !has_text("Variance") && !has_tooltip_fill());
    assert(cui_bridge_set_disabled(app, chart, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_kind(app, chart, CUI_BRIDGE_CHART_LINE_V1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 2);
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    move(app, chart, 168, 60);
    assert(probe.calls == 3 && has_text("Variance"));

    probe.fail = true;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(cui_last_error(app->ui) == CUI_ERROR_LAYOUT && probe.calls == 4);
    probe.fail = false;
    probe.invalid_row = true;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(cui_last_error(app->ui) == CUI_ERROR_LAYOUT && probe.calls == 5);
    tooltip.style = &valid_style;
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip) == CUI_BRIDGE_OK);
    move(app, chart, 168, 60);
    assert(probe.calls == 5 && !has_text("Variance") && has_text("88") && has_tooltip_fill());
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 5 && has_text("88") && !has_tooltip_fill());

    tooltip.build = build_tooltip;
    tooltip.user = &probe;
    tooltip.schema_version = 2;
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip) == CUI_BRIDGE_INVALID_ARGUMENT);
    tooltip.schema_version = 1;
    probe.invalid_row = false;
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tooltip) == CUI_BRIDGE_OK);

    cui_bridge_node dialog, root = {app->root, app->nodes[app->root].generation};
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DIALOG, "Modal", &dialog) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(probe.calls == 5 && !has_text("Variance"));

    assert(cui_bridge_node_remove(app, chart) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, NULL) == CUI_BRIDGE_STALE_HANDLE);
    step(app);
    assert(probe.calls == 5);
    cui_bridge_destroy(app);
}

static void test_radar_candle_and_sankey(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "Intake", .value = 9},
                                        {.label_utf8 = "Review", .value = 5},
                                        {.label_utf8 = "Delivery", .value = 4}};
    const double forecast[] = {5, 6, 7};
    const cui_bridge_chart_series_v1 extra = {"Forecast", forecast, 3, 0, 0};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_RADAR_V1,
                                       .datum_count = 3,
                                       .extra_series_count = 1,
                                       .data = data,
                                       .extra_series = &extra};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    has_bitmap(bridge_node(app, chart)->chart);
    assert(has_text("Intake") && has_text("Review") && has_text("Delivery"));

    const cui_bridge_chart_datum old_data = {"old", 1};
    assert(cui_bridge_chart_set_data(app, chart, &old_data, 1) == CUI_BRIDGE_INVALID_STATE);
    model.extra_series_count = 0;
    model.kind = CUI_BRIDGE_CHART_CANDLESTICK_V1;
    for (uint32_t i = 0; i < model.datum_count; i++) {
        data[i].low = 10;
        data[i].open = 13;
        data[i].high = 25;
        data[i].close = 17 + i;
    }
    data[1].close = 26;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(bridge_node(app, chart)->chart->kind == CUI_CHART_RADAR);
    data[1].close = 18;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    has_bitmap(bridge_node(app, chart)->chart);
    move(app, chart, 160, 67);
    assert(has_text("Open") && has_text("High") && has_text("Low") && has_text("Close") &&
           has_text("18"));

    cui_bridge_chart_link_v1 links[] = {{0, 1, 9, 0x4466ffff}, {1, 2, 7, 0}, {2, 0, 3, 0}};
    model.kind = CUI_BRIDGE_CHART_SANKEY_V1;
    model.links = links;
    model.link_count = 3;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(bridge_node(app, chart)->chart->kind == CUI_CHART_CANDLESTICK);
    model.link_count = 2;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    links[0].value = 0;
    links[1].target = 0;
    step(app);
    bridge_chart_owned *current = bridge_node(app, chart)->chart;
    assert(current->links[0].value == 9 && current->links[1].target == 2);
    has_bitmap(current);
    assert(has_text("Intake") && has_text("Review") && has_text("Delivery"));
    assert(cui_bridge_chart_set_kind(app, chart, CUI_BRIDGE_CHART_PIE_V1) == CUI_BRIDGE_OK);
    assert(!current->links && !current->link_count);
    step(app);
    has_bitmap(current);
    read_datum(app, chart, "Review", 5);

    assert(cui_bridge_chart_set_data(app, chart, &old_data, 1) == CUI_BRIDGE_OK);
    step(app);
    has_bitmap(bridge_node(app, chart)->chart);

    model.link_count = 0;
    model.kind = CUI_BRIDGE_CHART_BAR_V1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    has_bitmap(bridge_node(app, chart)->chart);
    model.kind = CUI_BRIDGE_CHART_PIE_V1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    has_bitmap(bridge_node(app, chart)->chart);
    read_datum(app, chart, "Review", 5);

    model.datum_count = model.link_count = 0;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    assert(has_text("No data") && !bridge_node(app, chart)->chart->state.pixels);
    assert(cui_bridge_node_remove(app, chart) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void point(cui_bridge_app *app, cui_bridge_node chart, cui_event_type event,
                  cui_pointer_type pointer, uint64_t contact, float x, float y) {
    cui_bridge_rect box;
    assert(cui_bridge_node_bounds(app, chart, &box) == CUI_BRIDGE_OK);
    assert(cui_queue_event(app->ui, (cui_event){.type = event,
                                                .x = box.x + x,
                                                .y = box.y + y,
                                                .pointer_type = pointer,
                                                .pointer_id = contact}));
}

static void tap(cui_bridge_app *app, cui_bridge_node chart, cui_pointer_type pointer,
                uint64_t contact, float x, float y) {
    point(app, chart, CUI_EVENT_POINTER_DOWN, pointer, contact, x, y);
    point(app, chart, CUI_EVENT_POINTER_UP, pointer, contact, x, y);
}

static cui_bridge_status poll_datum(cui_bridge_app *app, cui_bridge_collection_notification_v1 *out,
                                    char *label, uint32_t capacity, uint32_t *required) {
    uint32_t required_selection;
    return cui_bridge_poll_collection_notification_v2(
        app, sizeof *out, CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2, out, label, capacity, required,
        NULL, 0, &required_selection, NULL);
}

static void expect_datum_source(cui_bridge_app *app, cui_bridge_node chart,
                                const char *expected_label, double value, uint32_t kind,
                                uint32_t datum_index, uint32_t source, uint32_t pointer_type,
                                uint32_t event_index) {
    cui_bridge_collection_notification_v1 out;
    char label[129];
    uint32_t required;
    assert(poll_datum(app, &out, label, sizeof label, &required) == CUI_BRIDGE_OK);
    assert(out.notification.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           out.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION &&
           out.notification.node.slot == chart.slot &&
           out.notification.node.generation == chart.generation &&
           out.notification.frame_sequence == app->last_core_frame);
    cui_bridge_chart_activation_notice_v1 notice = out.notification.payload.chart_activation;
    assert(notice.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(notice.source == source && notice.pointer_type == pointer_type &&
           notice.event_index == event_index);
    assert(notice.chart_kind == kind && notice.value == value && notice.datum_index == datum_index);
    assert(!strcmp(label, expected_label) && required == strlen(expected_label) + 1);
}

static void expect_datum(cui_bridge_app *app, cui_bridge_node chart, const char *label,
                         double value, uint32_t kind, uint32_t datum_index, uint32_t pointer_type,
                         uint32_t event_index) {
    expect_datum_source(app, chart, label, value, kind, datum_index,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, pointer_type, event_index);
}

static void expect_no_datum(cui_bridge_app *app) {
    cui_bridge_collection_notification_v1 out;
    char label[129];
    uint32_t required;
    assert(poll_datum(app, &out, label, sizeof label, &required) == CUI_BRIDGE_EMPTY);
}

static void test_activation_uses_ordered_release_evidence(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2);
    cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "January", .value = 9},
                                        {.label_utf8 = "February", .value = 18},
                                        {.label_utf8 = "March", .value = 27}};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = 3,
                                       .data = data};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);

    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 160, 60);
    point(app, chart, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE, 0, 288, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(bridge_node(app, chart)->chart->state.hovered == 2);

    /* The Chart can replace and free its model while these records wait. */
    data[0].label_utf8 = "Replacement";
    data[0].value = 99;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    char tiny[2] = "X";
    uint32_t required = 0;
    cui_bridge_collection_notification_v1 out = {.struct_size = 1};
    assert(poll_datum(app, &out, tiny, sizeof tiny, &required) == CUI_BRIDGE_CAPACITY);
    assert(out.struct_size == 1 && tiny[0] == 'X' && required == sizeof "January");
    expect_datum(app, chart, "January", 9, CUI_BRIDGE_CHART_LINE_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_datum(app, chart, "February", 18, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 3);
    expect_no_datum(app);

    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app); /* The replacement had not painted. */
    tap(app, chart, CUI_POINTER_TOUCH, 7, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Replacement", 99, CUI_BRIDGE_CHART_LINE_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    tap(app, chart, CUI_POINTER_PEN, 3, 288, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "March", 27, CUI_BRIDGE_CHART_LINE_V1, 2,
                 CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1, 1);

    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, 32, 60);
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_MOUSE, 0, 160, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app);
    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_TOUCH, 8, 32, 60);
    point(app, chart, CUI_EVENT_CANCEL, CUI_POINTER_TOUCH, 8, 32, 60);
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_TOUCH, 8, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app);

    assert(cui_bridge_set_disabled(app, chart, 1) == CUI_BRIDGE_OK);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app);
    assert(cui_bridge_set_disabled(app, chart, 0) == CUI_BRIDGE_OK);
    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app); /* Previous geometry came from an unpresented step. */

    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(app->event_count == 1);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(app, &legacy) == CUI_BRIDGE_EMPTY);
    expect_no_datum(app);

    tap(app, chart, CUI_POINTER_MOUSE, 0, 32, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && app->event_count == 1);
    assert(cui_bridge_node_remove(app, chart) == CUI_BRIDGE_OK);
    expect_no_datum(app);
    cui_bridge_destroy(app);
}

static void test_scoped_retained_axes(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    const cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "January", .value = 1000},
        {.label_utf8 = "February", .value = 6000},
        {.label_utf8 = "March", .value = 10000},
    };
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = CUI_BRIDGE_CHART_LINE_V1,
                                             .datum_count = sizeof data / sizeof *data,
                                             .data = data};
    const cui_bridge_chart_axes_v1 axes = {.struct_size = sizeof axes,
                                           .schema_version = 1,
                                           .flags = CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 |
                                                    CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1 |
                                                    CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1};
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .font_size = 19,
        .line_height = 25,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 400, 170) == CUI_BRIDGE_OK);
    step(app);
    const bridge_chart_owned *owner = bridge_node(app, chart)->chart;
    const float prior_gutter = owner->activation_value_axis_gutter;
    tap(app, chart, CUI_POINTER_MOUSE, 0, prior_gutter + 2, 145);
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "January", 1000, CUI_BRIDGE_CHART_LINE_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_no_datum(app);
    assert(owner->activation_value_axis_gutter > prior_gutter + 4);
    // The queued tap used the old chart. This height is now in the category
    // lane, even when X falls well within the data viewport.
    tap(app, chart, CUI_POINTER_TOUCH, 8, 200, 145);
    point(app, chart, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE, 0, 200, 145);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app);
    assert(owner->state.hovered == SIZE_MAX);
    tap(app, chart, CUI_POINTER_TOUCH, 9, 200, 132);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "February", 6000, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    expect_no_datum(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 452, 332) == CUI_BRIDGE_OK);
    step(app);
    assert(has_text("January") && has_text("February") && has_text("March"));
    const cui_rect bounds = owner->state.bounds;
    unsigned captions = 0;
    for (size_t i = 0; i < rendered.count; ++i) {
        const cui_draw_command *cmd = &rendered.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        assert(cmd->font_size == 19 && cmd->text_style.family == 7 &&
               cmd->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
        assert(cmd->bounds.y >= bounds.y && cmd->bounds.y + cmd->bounds.h <= bounds.y + bounds.h);
        ++captions;
    }
    assert(captions > 3);
    cui_bridge_destroy(app);
}

static void test_scoped_banded_chart_activation(uint32_t kind, double selected_value) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    const cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "Jan", .value = -3, .open = 3, .high = 5, .low = 1, .close = 4},
        {.label_utf8 = "Feb", .value = 5, .open = 4, .high = 8, .low = 2, .close = 6},
        {.label_utf8 = "Mar", .value = 9, .open = 5, .high = 9, .low = 4, .close = 9},
    };
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = kind,
                                             .datum_count = sizeof data / sizeof *data,
                                             .data = data};
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                              .line_height = 55};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 320, 180) == CUI_BRIDGE_OK);
    step(app);
    const bridge_chart_owned *owned = bridge_node(app, chart)->chart;
    assert(owned->activation_insets.category == 0);
    tap(app, chart, CUI_POINTER_TOUCH, 7, 160, 145);
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Feb", selected_value, kind, 1, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1,
                 1);
    assert(owned->activation_insets.category > 0 && has_text("Feb"));
    expect_no_datum(app);

    tap(app, chart, CUI_POINTER_TOUCH, 8, 160, 145);
    point(app, chart, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE, 0, 160, 145);
    step(app);
    expect_no_datum(app);
    assert(owned->state.hovered == SIZE_MAX);

    tap(app, chart, CUI_POINTER_TOUCH, 9, 160, 110);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Feb", selected_value, kind, 1, CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1,
                 1);
    expect_no_datum(app);
    cui_bridge_destroy(app);
}

static void test_scoped_bar_value_activation(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    const cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "Lost", .value = -9},
                                              {.label_utf8 = "Gained", .value = 9}};
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = CUI_BRIDGE_CHART_BAR_V1,
                                             .datum_count = sizeof data / sizeof *data,
                                             .data = data};
    const cui_bridge_chart_axes_v1 axes = {.struct_size = sizeof axes,
                                           .schema_version = 1,
                                           .flags = CUI_BRIDGE_CHART_AXES_BAR_VALUES_V1};
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                              .font_size = 16,
                                              .line_height = 32};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 320, 180) == CUI_BRIDGE_OK);
    step(app);
    const bridge_chart_owned *owned = bridge_node(app, chart)->chart;
    assert(owned->activation_insets.bar_far == 0 && owned->activation_insets.bar_near == 0);

    tap(app, chart, CUI_POINTER_TOUCH, 7, 240, 20);
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Gained", 9, CUI_BRIDGE_CHART_BAR_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    expect_no_datum(app);
    assert(owned->activation_insets.bar_far == 24 && owned->activation_insets.bar_near == 36);
    assert(has_text("-9") && has_text("9") && has_text("Lost") && has_text("Gained"));

    point(app, chart, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE, 0, 240, 20);
    step(app);
    assert(owned->state.hovered == SIZE_MAX);
    tap(app, chart, CUI_POINTER_TOUCH, 8, 240, 20);
    tap(app, chart, CUI_POINTER_TOUCH, 9, 80, 120);
    step(app);
    expect_no_datum(app);

    tap(app, chart, CUI_POINTER_TOUCH, 10, 240, 75);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Gained", 9, CUI_BRIDGE_CHART_BAR_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    expect_no_datum(app);

    point(app, chart, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE, 0, -4, -4);
    assert(cui_bridge_chart_set_axes_v1(app, chart, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(!has_text("-9") && !has_text("9"));
    assert(owned->activation_insets.bar_far == 0 && owned->activation_insets.bar_near == 0);
    cui_bridge_destroy(app);
}

static void chart_key(cui_bridge_app *, cui_event_type, cui_key, bool repeat, unsigned modifiers);

static void test_activation_uses_painted_geometry(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "Intake", .value = 2},
                                              {.label_utf8 = "Review", .value = 3},
                                              {.label_utf8 = "Delivery", .value = 4}};
    const cui_bridge_chart_link_v1 links[] = {{0, 1, 12, 0}, {1, 2, 9, 0}};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = 3,
                                       .data = data};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 160, 160) == CUI_BRIDGE_OK);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 210, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Review", 3, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);

    model.kind = CUI_BRIDGE_CHART_SANKEY_V1;
    model.links = links;
    model.link_count = 2;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 320, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const bridge_chart_owned *state = bridge_node(app, chart)->chart;
    const cui_chart_options geometry = {.kind = CUI_CHART_SANKEY,
                                        .width = 320,
                                        .height = 200,
                                        .data = state->data,
                                        .count = state->count,
                                        .links = state->links,
                                        .link_count = state->link_count,
                                        .sankey_margins = state->activation_margins};
    cui_chart_sankey_node nodes[3];
    assert(geometry.sankey_margins.left > 0);
    assert(cui_chart_sankey_layout(&geometry, nodes, 3) == CUI_PLOT_OK);
    tap(app, chart, CUI_POINTER_MOUSE, 0, (nodes[0].x0 + nodes[0].x1) / 2,
        (nodes[0].y0 + nodes[0].y1) / 2);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 2, 2);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Intake", 12, CUI_BRIDGE_CHART_SANKEY_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_no_datum(app);

    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, chart)->id,
                                          CUI_ACCESSIBILITY_FOCUS));
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_END, false, 0);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, chart)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum_source(app, chart, "Delivery", 9, CUI_BRIDGE_CHART_SANKEY_V1, 2,
                        CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    expect_no_datum(app);
    cui_bridge_destroy(app);
}

static unsigned chart_text_count(void) {
    unsigned count = 0;
    for (size_t i = 0; i < rendered.count; i++)
        count += rendered.commands[i].type == CUI_DRAW_TEXT;
    return count;
}

static void test_retained_axes(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "Mon", .value = 10}, {.label_utf8 = "Tue", .value = 40},
        {.label_utf8 = "Wed", .value = 20}, {.label_utf8 = "Thu", .value = 70},
        {.label_utf8 = "Fri", .value = 50},
    };
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = sizeof data / sizeof data[0],
                                       .data = data};
    cui_bridge_chart_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_EXPLICIT_CATEGORY_COUNT_V1 |
                 CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 | CUI_BRIDGE_CHART_AXES_SOLID_GRID_V1,
        .category_count = 2,
        .value_tick_count = 3,
        .grid_columns = 2,
    };
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 5 && has_text("Tue") && has_text("Thu"));
    uint64_t revision = bridge_node(app, chart)->chart->state.revision;

    tap(app, chart, CUI_POINTER_MOUSE, 0, 45, 69);
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    const cui_bridge_chart_axes_v1 outside = axes;
    axes.category_stride = 2;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);
    axes = outside;
    axes.value_tick_count = CUI_BRIDGE_CHART_AXES_TICK_LIMIT_V1 + 1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);
    axes = outside;
    axes.flags |= UINT32_C(1) << 31;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);

    /* A queued click still uses the previous plot bounds and previously measured gutter. */
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Tue", 40, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_no_datum(app);
    const bridge_chart_owned *current = bridge_node(app, chart)->chart;
    assert(current->state.revision > revision && current->activation_value_axis_gutter >= 32);
    /* Park the pointer outside before counting labels so the hover tooltip is omitted. */
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 452, 332) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 5 && has_text("Mon") && has_text("Fri") && !has_text("Tue") &&
           !has_text("Wed") && !has_text("Thu"));

    tap(app, chart, CUI_POINTER_MOUSE, 0, 45, 69);
    axes = outside;
    axes.flags |= CUI_BRIDGE_CHART_AXES_VALUE_INSIDE_V1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Mon", 10, CUI_BRIDGE_CHART_LINE_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    assert(current->activation_value_axis_gutter == 0);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 45, 69);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Tue", 40, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_no_datum(app);

    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 452, 332) == CUI_BRIDGE_OK);
    axes.category_count = 0;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 3);

    size_t byte_count = (size_t)current->width * current->height * 4;
    unsigned char *with_grid = malloc(byte_count);
    assert(with_grid);
    memcpy(with_grid, current->state.pixels, byte_count);
    axes.flags |= CUI_BRIDGE_CHART_AXES_HIDE_GRID_V1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 3 && memcmp(with_grid, current->state.pixels, byte_count) != 0);
    free(with_grid);

    axes.category_count = 2;
    axes.flags |= CUI_BRIDGE_CHART_AXES_HIDE_CATEGORY_V1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 3 && !has_text("Mon") && !has_text("Fri"));

    axes.category_count = 0;

    axes.flags = CUI_BRIDGE_CHART_AXES_HIDE_GRID_V1;
    axes.category_stride = 2;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    for (uint32_t kind = CUI_BRIDGE_CHART_LINE_V1; kind <= CUI_BRIDGE_CHART_CANDLESTICK_V1;
         kind++) {
        if (kind == CUI_BRIDGE_CHART_PIE_V1 || kind == CUI_BRIDGE_CHART_RADAR_V1)
            continue;
        model.kind = kind;
        assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
        step(app);
        assert(chart_text_count() == 2 && has_text("Tue") && has_text("Thu"));
    }

    model.kind = CUI_BRIDGE_CHART_LINE_V1;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    axes.flags = CUI_BRIDGE_CHART_AXES_HIDE_AXES_V1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 0 &&
           bridge_node(app, chart)->chart->activation_value_axis_gutter == 0);
    assert(cui_bridge_chart_set_kind(app, chart, CUI_BRIDGE_CHART_LINE_V1) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 5); /* Legacy scalar presentation is unchanged. */
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 0);
    assert(cui_bridge_chart_set_axes_v1(app, chart, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 5);

    const cui_bridge_chart_datum_v1 named[] = {
        {.label_utf8 = "First week", .value = 10},
        {.label_utf8 = "Second week", .value = 40},
        {.label_utf8 = "Regional launches", .value = 20},
        {.label_utf8 = "Final week", .value = 50},
    };
    model.data = named;
    model.datum_count = sizeof named / sizeof named[0];
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    axes.flags = CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1;
    axes.category_stride = 0;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    axes.category_stride = 2;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);
    axes.category_stride = 0;
    axes.flags |= CUI_BRIDGE_CHART_AXES_EXPLICIT_CATEGORY_COUNT_V1;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, chart, 160, 200) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 2 && has_text("First week") && has_text("Final week"));
    assert(cui_bridge_set_visual_size(app, chart, 420, 200) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 4 && has_text("Second week") && has_text("Regional launches"));

    axes.flags = CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1 | CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1 |
                 CUI_BRIDGE_CHART_AXES_HIDE_CATEGORY_V1;
    axes.value_tick_count = 12;
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 320, 80) == CUI_BRIDGE_OK);
    step(app);
    unsigned fewer = chart_text_count();
    assert(fewer > 1 && fewer < 12 && has_text("0") && has_text("50"));
    assert(cui_bridge_set_visual_size(app, chart, 320, 280) == CUI_BRIDGE_OK);
    step(app);
    assert(chart_text_count() == 12 && has_text("0") && has_text("50"));
    assert(cui_bridge_node_remove(app, chart) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void chart_key(cui_bridge_app *app, cui_event_type type, cui_key key, bool repeat,
                      unsigned modifiers) {
    assert(cui_queue_event(
        app->ui, (cui_event){.type = type, .key = key, .repeat = repeat, .modifiers = modifiers}));
}

static void expect_chart_focus(cui_bridge_app *app, cui_id id, const char *description) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; i++) {
        const cui_semantic *node = &nodes[i];
        if (node->id != id)
            continue;
        assert(node->role == CUI_ROLE_IMAGE && node->focused && node->details.focusable &&
               node->details.no_pointer_focus);
        assert(node->details.description.length == strlen(description) &&
               !memcmp(node->details.description.data, description, strlen(description)));
        assert(has_text(description));
        return;
    }
    assert(false);
}

static void test_chart_fits_responsive_pane(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 700,
                                        .height = 340,
                                        .max_nodes = 16};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, rail, report, chart;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "workspace", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COLUMN, "navigation", &rail) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COLUMN, "report", &report) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, report, CUI_BRIDGE_CHART, "sales", &chart) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 nav = {.pane = rail, .minimum = 100};
    assert(cui_bridge_set_responsive_panes_v1(app, root, &nav, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, -1, -1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, chart, 513, 144) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, chart, -1, 144) == CUI_BRIDGE_OK);
    const cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "January", .value = 2},
                                              {.label_utf8 = "February", .value = 3},
                                              {.label_utf8 = "March", .value = 4}};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = 3,
                                       .data = data};
    const cui_bridge_chart_axes_v1 axes = {
        .struct_size = sizeof axes,
        .schema_version = 1,
        .flags = CUI_BRIDGE_CHART_AXES_AUTO_CATEGORY_V1 | CUI_BRIDGE_CHART_AXES_AUTO_VALUE_V1 |
                 CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1,
    };
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    const bridge_chart_owned *owned = bridge_node(app, chart)->chart;
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_OK);
    assert(bounds.width == 512 && bounds.height == 144);
    assert(owned->activation_width == 512 && has_text("February"));
    expect_bitmap(owned, 512, 144);
    const unsigned char *pixels = owned->state.pixels;
    const size_t capacity = owned->state.byte_capacity;
    const uint64_t revision = owned->state.revision;

    cui_id id = bridge_node(app, chart)->id;
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, false, 0);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 330, 60);
    app->width = 420.5f;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "February", 3, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 3);
    expect_no_datum(app);
    expect_chart_focus(app, id, "2/3  February: 3");
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_OK);
    assert(bounds.width == 280.5f && bounds.height == 144);
    assert(owned->activation_width == 281 && owned->state.revision != revision);
    assert(owned->state.hovered == SIZE_MAX);
    assert(owned->state.pixels == pixels && owned->state.byte_capacity == capacity);
    expect_bitmap(owned, 281, 144);

    /* A tiny positive width still paints. A zero-width pane stops accepting
     * interactions, including a release that arrives on expansion. */
    app->width = 144;
    step(app);
    assert(owned->activation_value_axis_gutter == 2 && !has_text("February"));
    expect_bitmap(owned, 4, 144);
    app->width = 420;
    step(app);
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_OK);
    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, 150, 60);
    step(app);
    app->width = 140;
    step(app);
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_focused(app->ui) != id);
    assert(cui_queue_event(
        app->ui,
        (cui_event){.type = CUI_EVENT_POINTER_UP, .x = bounds.x + 150, .y = bounds.y + 60}));
    app->width = 420;
    step(app);
    expect_no_datum(app);
    expect_bitmap(owned, 280, 144);
    assert(owned->state.pixels == pixels && owned->state.byte_capacity == capacity);
    tap(app, chart, CUI_POINTER_TOUCH, 7, 150, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "February", 3, CUI_BRIDGE_CHART_LINE_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);

    /* Falling below the two-pane minimum stacks the report. */
    app->width = 139;
    step(app);
    expect_bitmap(owned, 107, 144);

    const cui_bridge_chart_link_v1 links[] = {{0, 1, 6, 0}, {1, 2, 6, 0}};
    model.kind = CUI_BRIDGE_CHART_SANKEY_V1;
    model.links = links;
    model.link_count = 2;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    app->width = 180;
    step(app);
    owned = bridge_node(app, chart)->chart;
    expect_bitmap(owned, 40, 144);
    assert(owned->activation_margins.left == 0 && !has_text("January"));
    app->width = 165;
    step(app);
    assert(cui_bridge_node_bounds(app, chart, &bounds) == CUI_BRIDGE_INVALID_STATE);
    app->width = 420;
    step(app);
    expect_bitmap(owned, 280, 144);
    assert(owned->activation_margins.left > 0 && has_text("January"));

    /* The left input node moves when the new type needs more room. A tap
     * queued before the scope changes still selects the displayed node. */
    app->width = 500;
    step(app);
    const cui_chart_options prior_geometry = {.kind = CUI_CHART_SANKEY,
                                              .width = owned->activation_width,
                                              .height = owned->activation_height,
                                              .data = owned->data,
                                              .count = owned->count,
                                              .links = owned->links,
                                              .link_count = owned->link_count,
                                              .sankey_margins = owned->activation_margins};
    cui_chart_sankey_node nodes[3];
    assert(cui_chart_sankey_layout(&prior_geometry, nodes, 3) == CUI_PLOT_OK);
    const float tap_x = (nodes[0].x0 + nodes[0].x1) / 2;
    const float tap_y = (nodes[0].y0 + nodes[0].y1) / 2;
    const cui_bridge_text_defaults_v2 larger = {
        .struct_size = sizeof larger,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 22,
        .line_height = 30,
    };
    tap(app, chart, CUI_POINTER_TOUCH, 42, tap_x, tap_y);
    assert(cui_bridge_set_text_defaults_v2(app, report, &larger) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "January", 6, CUI_BRIDGE_CHART_SANKEY_V1, 0,
                 CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 1);
    assert(owned->activation_margins.left > tap_x &&
           owned->activation_margins.top > prior_geometry.sankey_margins.top);
    tap(app, chart, CUI_POINTER_TOUCH, 43, tap_x, tap_y);
    step(app);
    expect_no_datum(app);
    cui_bridge_destroy(app);
}

static void test_chart_shares_definite_row(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 300,
                                        .height = 260,
                                        .max_nodes = 16};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, chart, notes, tools;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_ROW, "report", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_CHART, "activity", &chart) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COLUMN, "tools", &tools) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COLUMN, "notes", &notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 8) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, -1, 144) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, tools, 100, 80) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, notes, -1, 80) == CUI_BRIDGE_OK);
    const cui_bridge_chart_datum data[] = {{"Open", 2}, {"Closed", 4}};
    assert(cui_bridge_chart_set_data(app, chart, data, 2) == CUI_BRIDGE_OK);
    step(app);
    const bridge_chart_owned *owned = bridge_node(app, chart)->chart;
    assert(owned->state.byte_capacity >= 76 * 144 * 4);
    expect_bitmap(owned, 76, 144);

    app->width = 302;
    step(app);
    expect_bitmap(owned, 77, 144);
    const unsigned char *pixels = owned->state.pixels;
    const size_t capacity = owned->state.byte_capacity;
    app->width = 304;
    step(app);
    expect_bitmap(owned, 78, 144);
    assert(owned->state.pixels == pixels && owned->state.byte_capacity == capacity);

    assert(cui_bridge_set_visual_size(app, tools, 80, 80) == CUI_BRIDGE_OK);
    step(app);
    expect_bitmap(owned, 88, 144);
    cui_bridge_rect a, b, c;
    assert(cui_bridge_node_bounds(app, chart, &a) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, tools, &b) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, notes, &c) == CUI_BRIDGE_OK);
    assert(a.width == 88 && c.width == a.width && b.x == a.x + a.width + 8 &&
           c.x == b.x + b.width + 8);
    cui_bridge_destroy(app);
}

static void test_chart_datum_navigation(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    cui_bridge_node_record *node = bridge_node(app, chart);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    cui_bridge_node_record *root = &app->nodes[node->parent];
    cui_bridge_node button;
    assert(cui_bridge_node_create(app, (cui_bridge_node){root->own_slot, root->generation},
                                  CUI_BRIDGE_BUTTON, "after", &button) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, button, 1) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_chart_datum_v1 data[] = {{.label_utf8 = "January", .value = 9},
                                        {.label_utf8 = "February", .value = 18},
                                        {.label_utf8 = "March", .value = 27}};
    cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                       .schema_version = 1,
                                       .kind = CUI_BRIDGE_CHART_LINE_V1,
                                       .datum_count = 3,
                                       .data = data};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_id id = node->id;
    assert(cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));

    tap(app, chart, CUI_POINTER_MOUSE, 0, 160, 60);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == 0);
    expect_no_datum(app); /* Navigation and pointer capture are independent. */

    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_TAB, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, true, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_SPACE, false, 0);
    chart_key(app, CUI_EVENT_KEY_UP, CUI_KEY_SPACE, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_event_consumed(app->ui, 1) && cui_event_consumed(app->ui, 3));
    assert(!cui_event_consumed(app->ui, 2) && !cui_event_consumed(app->ui, 5));
    expect_datum_source(app, chart, "February", 18, CUI_BRIDGE_CHART_LINE_V1, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    expect_datum_source(app, chart, "March", 27, CUI_BRIDGE_CHART_LINE_V1, 2,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 5);
    expect_chart_focus(app, id, "3/3  March: 27");
    expect_no_datum(app);

    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_END, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_HOME, false, CUI_MOD_CTRL);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, true, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_chart_focus(app, id, "3/3  March: 27");
    assert(cui_event_consumed(app->ui, 1) && !cui_event_consumed(app->ui, 2));
    expect_no_datum(app);

    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_HOME, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_TAB, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == bridge_node(app, button)->id);
    assert(!has_text("1/3  January: 9"));
    expect_no_datum(app);

    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_DOWN, false, 0);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_chart_focus(app, id, "2/3  February: 18");
    expect_datum_source(app, chart, "February", 18, CUI_BRIDGE_CHART_LINE_V1, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 2);
    expect_no_datum(app);

    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_HOME, false, 0);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 288, 60);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "March", 27, CUI_BRIDGE_CHART_LINE_V1, 2,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    expect_datum_source(app, chart, "January", 9, CUI_BRIDGE_CHART_LINE_V1, 0,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 3);
    expect_no_datum(app);

    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    data[0].label_utf8 = "Next model";
    data[0].value = 12;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_chart_focus(app, id, "1/3  Next model: 12");
    expect_no_datum(app);

    assert(cui_bridge_set_disabled(app, chart, 1) == CUI_BRIDGE_OK);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    expect_no_datum(app);

    assert(cui_bridge_set_disabled(app, chart, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_datum(app); /* A failed presentation does not authorize input. */

    model.kind = CUI_BRIDGE_CHART_CANDLESTICK_V1;
    data[0].open = 3;
    data[0].high = 7;
    data[0].low = 2;
    data[0].close = 6;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum_source(app, chart, "Next model", 6, CUI_BRIDGE_CHART_CANDLESTICK_V1, 0,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 0);

    model.kind = CUI_BRIDGE_CHART_PIE_V1;
    data[0].value = 0;
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum_source(app, chart, "Next model", 0, CUI_BRIDGE_CHART_PIE_V1, 0,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1, 0);

    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 0) == CUI_BRIDGE_OK);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    expect_no_datum(app);
    cui_bridge_destroy(app);
}

typedef struct {
    unsigned calls;
    size_t count;
    double primary;
    const char *name;
} visibility_probe;

static bool filtered_tooltip(const cui_chart_tooltip_info *info, cui_chart_tooltip_builder *builder,
                             void *user) {
    visibility_probe *probe = user;
    if (info->index != 1)
        return true;
    ++probe->calls;
    assert(info->value_count == probe->count && info->values[0] == probe->primary);
    const cui_str name = info->series_labels[0];
    assert(name.length == strlen(probe->name) && !memcmp(name.data, probe->name, name.length));
    return cui_chart_tooltip_set_title(builder, name);
}

static void test_series_visibility(void) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "Jan", .value = 10},
        {.label_utf8 = "Feb", .value = 20},
        {.label_utf8 = "Mar", .value = 30},
    };
    const double plan[] = {100, 150, 200}, forecast[] = {25, 30, 35};
    const cui_bridge_chart_series_v1 extra[] = {
        {.name_utf8 = "Plan", .values = plan, .count = 3, .color_rgba = 0x11af65ff},
        {.name_utf8 = "Forecast", .values = forecast, .count = 3, .color_rgba = 0x1211ffff},
    };
    const cui_bridge_chart_model_v1 model = {
        .struct_size = sizeof model,
        .schema_version = 1,
        .kind = CUI_BRIDGE_CHART_AREA_V1,
        .primary_name_utf8 = "Sales",
        .datum_count = 3,
        .data = data,
        .extra_series_count = 2,
        .extra_series = extra,
    };
    cui_bridge_chart_series_visibility_v1 visibility = {
        .struct_size = sizeof visibility,
        .schema_version = 1,
        .hidden_series = 1,
        .hide_text_legend = true,
    };
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(has_text("Plan") && has_text("Forecast"));
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) == CUI_BRIDGE_OK);
    visibility.hidden_series = 8;
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    assert(!has_text("Plan") && !has_text("Forecast"));
    const cui_id id = bridge_node(app, chart)->id;
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    expect_chart_focus(app, id, "1/3  Jan: 100");
    visibility_probe probe = {.count = 2, .primary = 150, .name = "Plan"};
    const cui_bridge_chart_tooltip_v1 tip = {
        .struct_size = sizeof tip,
        .schema_version = 1,
        .build = filtered_tooltip,
        .user = &probe,
    };
    assert(cui_bridge_chart_set_tooltip_v1(app, chart, &tip) == CUI_BRIDGE_OK);
    move(app, chart, 160, 50);
    assert(probe.calls > 0);
    read_datum(app, chart, "Feb", 20);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 160, 50);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum(app, chart, "Feb", 20, CUI_BRIDGE_CHART_AREA_V1, 1,
                 CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 1);
    expect_no_datum(app);
    tap(app, chart, CUI_POINTER_MOUSE, 0, 160, 50);
    visibility.hidden_series = 7;
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) == CUI_BRIDGE_OK);
    step(app);
    expect_no_datum(app);
    assert(has_text("No visible series"));
    cui_bridge_rect empty;
    assert(cui_bridge_node_bounds(app, chart, &empty) == CUI_BRIDGE_OK && empty.width == 320 &&
           empty.height == 200);
    tap(app, chart, CUI_POINTER_TOUCH, 42, 160, 50);
    step(app);
    assert(has_text("No visible series"));
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, NULL) == CUI_BRIDGE_OK);
    probe.count = 3;
    probe.primary = 20;
    probe.name = "Sales";
    step(app);
    assert(has_text("Plan") && has_text("Forecast"));
    visibility.hidden_series = 2;
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    step(app);
    assert(has_text("Plan") && has_text("Forecast"));
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_series_point(cui_bridge_app *app,
                                           cui_bridge_collection_notification_v1 *out, char *label,
                                           uint32_t capacity, uint32_t *required) {
    uint32_t selected;
    return cui_bridge_poll_collection_notification_v2(
        app, sizeof *out,
        CUI_BRIDGE_COLLECTION_CHART_SERIES_ACTIVATION_V2 |
            CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2,
        out, label, capacity, required, NULL, 0, &selected, NULL);
}

static void expect_no_series_point(cui_bridge_app *app) {
    cui_bridge_collection_notification_v1 out;
    char label[129];
    uint32_t required;
    assert(poll_series_point(app, &out, label, sizeof label, &required) == CUI_BRIDGE_EMPTY);
}

static void expect_series_point(cui_bridge_app *app, cui_bridge_node chart, uint32_t kind,
                                const char *label, uint32_t datum, uint32_t series, double value,
                                uint32_t event_index, uint8_t source, uint8_t pointer) {
    cui_bridge_collection_notification_v1 out;
    char actual[129];
    uint32_t required;
    const uint32_t queued = app->event_count;
    assert(poll_series_point(app, &out, actual, 1, &required) == CUI_BRIDGE_CAPACITY);
    assert(app->event_count == queued && required == strlen(label) + 1);
    assert(poll_series_point(app, &out, actual, sizeof actual, &required) == CUI_BRIDGE_OK);
    assert(out.notification.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           out.notification.payload_kind == CUI_BRIDGE_PAYLOAD_CHART_SERIES_ACTIVATION &&
           out.notification.node.slot == chart.slot &&
           out.notification.node.generation == chart.generation &&
           out.notification.frame_sequence == app->last_paint_frame);
    const cui_bridge_chart_series_activation_notice_v1 pick =
        out.notification.payload.chart_series_activation;
    assert(pick.chart_kind == kind && pick.datum_index == datum && pick.series_index == series &&
           pick.value == value && pick.event_index == event_index && pick.source == source &&
           pick.pointer_type == pointer);
    assert(pick.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(!pick.reserved[0] && !pick.reserved[1] && !pick.reserved[2] && !strcmp(actual, label));
}

static void test_scoped_series_activation(uint32_t kind) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    const cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "Jan", .value = 10},
        {.label_utf8 = "Feb", .value = 0},
        {.label_utf8 = "Mar", .value = 40},
    };
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = kind,
                                             .datum_count = 3,
                                             .data = data};
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                              .line_height = 55};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, chart, 320, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_series_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    tap(app, chart, CUI_POINTER_PEN, 8, 160, 160);
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_point(app, chart, kind, "Feb", 1, 0, 0, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1);

    tap(app, chart, CUI_POINTER_PEN, 9, 160, 120);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_no_series_point(app); // Within the point's radius but below the category baseline.
    tap(app, chart, CUI_POINTER_PEN, 10, 160, 116);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_point(app, chart, kind, "Feb", 1, 0, 0, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1);
    expect_no_series_point(app);
    cui_bridge_destroy(app);
}

static void painted_series_point(const bridge_chart_owned *chart, size_t datum, size_t series,
                                 float *x, float *y) {
    const bridge_chart_visibility_owned *visibility = chart->visibility;
    cui_chart_options options = {.kind = chart->kind,
                                 .data = chart->data,
                                 .count = chart->count,
                                 .extra_series = chart->series->views,
                                 .extra_series_count = chart->series_count};
    if (visibility && visibility->hidden_series)
        options = visibility->view.options;
    options.width = chart->activation_width;
    options.height = chart->activation_height;
    options.logical_width = chart->state.bounds.w;
    options.logical_height = chart->state.bounds.h;
    bridge_chart_apply_axes(&options, &chart->activation_axes);
    options.value_axis_gutter = chart->activation_value_axis_gutter;
    cui_plot_result result = chart->kind == CUI_CHART_RADAR
                                 ? cui_chart_radar_vertex(&options, datum, series, x, y)
                                 : cui_chart_point_coordinates(&options, datum, series, x, y);
    assert(result == CUI_PLOT_OK);
    *x *= options.logical_width / options.width;
    *y *= options.logical_height / options.height;
}

static void test_series_activation(uint32_t kind) {
    cui_bridge_node chart;
    cui_bridge_app *app = create(&chart);
    const cui_id id = bridge_node(app, chart)->id;
    assert(cui_bridge_chart_set_series_activation_v1(app, chart, 1) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_chart_datum_v1 data[] = {
        {.label_utf8 = "Jan", .value = 10},
        {.label_utf8 = "Feb", .value = 20},
        {.label_utf8 = "Mar", .value = 30},
    };
    const double plan[] = {100, 150, 200}, forecast[] = {25, 42, 35};
    const cui_bridge_chart_series_v1 series[] = {{"Plan", plan, 3, 0, 0},
                                                 {"Forecast", forecast, 3, 0, 0}};
    const cui_bridge_chart_model_v1 model = {.struct_size = sizeof model,
                                             .schema_version = 1,
                                             .kind = kind,
                                             .datum_count = 3,
                                             .extra_series_count = 2,
                                             .primary_name_utf8 = "Sales",
                                             .data = data,
                                             .extra_series = series};
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    const cui_bridge_chart_axes_v1 axes = {.struct_size = sizeof axes,
                                           .schema_version = 1,
                                           .flags = CUI_BRIDGE_CHART_AXES_SHOW_VALUE_V1};
    assert(cui_bridge_chart_set_axes_v1(app, chart, &axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_series_activation_v1(app, chart, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_chart_set_series_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_CHART_SERIES_ACTIVATION_V2);
    assert(cui_bridge_chart_capture_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    float plan_x, plan_y, sales_x, sales_y;
    painted_series_point(bridge_node(app, chart)->chart, 1, 1, &plan_x, &plan_y);
    painted_series_point(bridge_node(app, chart)->chart, 1, 0, &sales_x, &sales_y);
    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, sales_x, sales_y);
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);

    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_point(app, chart, kind, "Feb", 1, 1, 150, 0,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    assert(!cui_event_consumed(app->ui, 0));
    expect_no_series_point(app);

    tap(app, chart, CUI_POINTER_PEN, 7, plan_x, plan_y);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_DOWN, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_DOWN, false, 0);
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_UP, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_SPACE, false, 0);
    chart_key(app, CUI_EVENT_KEY_UP, CUI_KEY_SPACE, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_chart_focus(app, id, "2/3  Feb / Plan: 150");
    expect_series_point(app, chart, kind, "Feb", 1, 1, 150, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1);
    expect_series_point(app, chart, kind, "Feb", 1, 1, 150, 5,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    expect_series_point(app, chart, kind, "Feb", 1, 2, 42, 7,
                        CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    expect_series_point(app, chart, kind, "Feb", 1, 1, 150, 10,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    expect_no_series_point(app);

    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    cui_bridge_chart_series_visibility_v1 visibility = {
        .struct_size = sizeof visibility, .schema_version = 1, .hidden_series = 1};
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) == CUI_BRIDGE_OK);
    step(app);
    painted_series_point(bridge_node(app, chart)->chart, 1, 0, &plan_x, &plan_y);
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);
    expect_chart_focus(app, id, "2/3  Feb / Plan: 150");
    tap(app, chart, CUI_POINTER_TOUCH, 42, plan_x, plan_y);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    data[1].label_utf8 = "Replaced";
    assert(cui_bridge_chart_set_model_v1(app, chart, &model) == CUI_BRIDGE_OK);
    expect_series_point(app, chart, kind, "Feb", 1, 1, 150, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1);
    expect_no_series_point(app);

    step(app);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_RIGHT, false, 0);
    chart_key(app, CUI_EVENT_KEY_DOWN, CUI_KEY_ENTER, false, 0);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_datum_source(app, chart, "Replaced", 20, kind, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0, 1);
    assert(cui_bridge_chart_set_series_activation_v1(app, chart, 1) == CUI_BRIDGE_OK);
    step(app);
    painted_series_point(bridge_node(app, chart)->chart, 1, 1, &plan_x, &plan_y);
    assert(cui_bridge_set_disabled(app, chart, 1) == CUI_BRIDGE_OK);
    tap(app, chart, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);
    assert(cui_bridge_set_disabled(app, chart, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_chart_set_datum_navigation_v1(app, chart, 0) == CUI_BRIDGE_OK);
    step(app);
    tap(app, chart, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    expect_series_point(app, chart, kind, "Replaced", 1, 1, 150, 1,
                        CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    expect_no_series_point(app);

    point(app, chart, CUI_EVENT_POINTER_DOWN, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    render_status = CUI_BRIDGE_CORE_ERROR;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    render_status = CUI_BRIDGE_OK;
    point(app, chart, CUI_EVENT_POINTER_UP, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);

    visibility.hidden_series = 7;
    assert(cui_bridge_chart_set_series_visibility_v1(app, chart, &visibility) == CUI_BRIDGE_OK);
    tap(app, chart, CUI_POINTER_MOUSE, 0, plan_x, plan_y);
    step(app);
    expect_no_series_point(app);
    assert(has_text("No visible series"));
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_destroy(app);
}

int main(void) {
    test_series_and_atomic_replacement();
    test_radar_candle_and_sankey();
    test_retained_tooltip();
    test_activation_uses_ordered_release_evidence();
    test_activation_uses_painted_geometry();
    test_retained_axes();
    test_scoped_retained_axes();
    test_scoped_banded_chart_activation(CUI_BRIDGE_CHART_BAR_V1, 5);
    test_scoped_banded_chart_activation(CUI_BRIDGE_CHART_CANDLESTICK_V1, 6);
    test_scoped_bar_value_activation();
    test_chart_fits_responsive_pane();
    test_chart_shares_definite_row();
    test_chart_datum_navigation();
    test_series_visibility();
    test_scoped_series_activation(CUI_BRIDGE_CHART_LINE_V1);
    test_scoped_series_activation(CUI_BRIDGE_CHART_AREA_V1);
    test_series_activation(CUI_BRIDGE_CHART_LINE_V1);
    test_series_activation(CUI_BRIDGE_CHART_AREA_V1);
    test_series_activation(CUI_BRIDGE_CHART_RADAR_V1);
}
