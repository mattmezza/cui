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

static void has_bitmap(const bridge_chart_owned *state) {
    for (size_t i = 0; i < rendered.count; i++) {
        const cui_draw_command *draw = &rendered.commands[i];
        if (draw->type == CUI_DRAW_IMAGE && draw->bitmap.bitmap.pixels == state->state.pixels) {
            const cui_bitmap bitmap = draw->bitmap.bitmap;
            assert(bitmap.width == 320 && bitmap.height == 200 &&
                   bitmap.revision == state->state.revision);
            return;
        }
    }
    assert(false);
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

int main(void) {
    test_series_and_atomic_replacement();
    test_radar_candle_and_sankey();
}
