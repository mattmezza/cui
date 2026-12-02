/* SPDX-License-Identifier: MIT */
#include "cui/cui_software.h"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

static bool fail_allocation;
static void *test_malloc(size_t size) {
    if (fail_allocation) {
        fail_allocation = false;
        return NULL;
    }
    return malloc(size);
}

#define malloc test_malloc
#define CUI_BRIDGE_BUILD 1
#define CUI_BRIDGE_WITH_SDL 1
#include "../../src/bridge/cui_bridge.c"
#undef malloc

static float header_font;
static cui_rect file_label, docs_label, review_label;
static cui_color docs_color, north_color, south_color, total_color, caption_color;
static bool paint_boxes(cui_software *renderer, const cui_draw_list *draw, cui_color clear) {
    cui_draw_command boxes[192];
    size_t count = 0;
    header_font = 0;
    file_label = docs_label = review_label = (cui_rect){0};
    docs_color = north_color = south_color = total_color = caption_color = (cui_color){0};
    for (size_t i = 0; i < draw->count; ++i) {
        const cui_draw_command *command = &draw->commands[i];
        if (command->type == CUI_DRAW_TEXT) {
            /* The simulated host supplies no native fonts. Inspect text commands directly. */
            if (command->text.length == 4 && !memcmp(command->text.data, "File", 4)) {
                header_font = command->font_size;
                file_label = command->bounds;
            }
            if (command->text.length == 5 && !memcmp(command->text.data, "Ready", 5))
                review_label = command->bounds;
            if (command->text.length == 4 && !memcmp(command->text.data, "Docs", 4)) {
                docs_label = command->bounds;
                docs_color = command->color;
            }
            if (command->text.length == 5 && !memcmp(command->text.data, "North", 5))
                north_color = command->color;
            if (command->text.length == 5 && !memcmp(command->text.data, "South", 5))
                south_color = command->color;
            if (command->text.length == 5 && !memcmp(command->text.data, "Total", 5))
                total_color = command->color;
            if (command->text.length == 26 &&
                !memcmp(command->text.data, "Two accounts in all groups", 26))
                caption_color = command->color;
        } else {
            assert(count < sizeof boxes / sizeof *boxes);
            boxes[count++] = *command;
        }
    }
    cui_draw_list visual = *draw;
    visual.commands = boxes;
    visual.count = count;
    return cui_software_render(renderer, &visual, clear);
}

#define CUI_BRIDGE_TEST_RENDER paint_boxes
#include "../fixtures/bridge_step_software.h"

static cui_bridge_node create(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                              const char *key, const char *text) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (text)
        assert(cui_bridge_set_text(app, node, text) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void check_pixel(unsigned x, unsigned y, cui_color expected) {
    unsigned width, height;
    const uint8_t *pixels = cui_software_pixels(software, &width, &height);
    assert(x < width && y < height);
    const uint8_t *pixel = pixels + ((size_t)y * width + x) * 4;
    if (pixel[0] != expected.r || pixel[1] != expected.g || pixel[2] != expected.b)
        fprintf(stderr, "Pixel %u,%u has %u,%u,%u; expected %u,%u,%u\n", x, y, pixel[0], pixel[1],
                pixel[2], expected.r, expected.g, expected.b);
    assert(pixel[0] == expected.r && pixel[1] == expected.g && pixel[2] == expected.b);
}

static void check_background(cui_bridge_app *app, cui_bridge_node table, cui_bridge_node row,
                             cui_color color) {
    cui_bridge_rect body = bounds(app, table), box = bounds(app, row);
    const unsigned y = (unsigned)(box.y + box.height * .5f);
    check_pixel((unsigned)(body.x + 8), y, color);
    check_pixel((unsigned)(body.x + body.width - 8), y, color);
}

static const cui_semantic *semantic(cui_bridge_app *app, cui_bridge_node node) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == app->nodes[node.slot].id)
            return &nodes[i];
    return NULL;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static unsigned semantic_span(cui_bridge_app *app, cui_bridge_node node) {
    const cui_semantic *entry = semantic(app, node);
    assert(entry);
    return cui_semantic_column_span_v1(app->ui, (size_t)(entry - cui_semantics(app->ui, NULL)));
}

static void check_cell_spans(cui_bridge_app *app, cui_bridge_node table, cui_bridge_node header,
                             cui_bridge_node name, cui_bridge_node type, cui_bridge_node docs) {
    uint32_t span = 0;
    assert(cui_bridge_table_get_cell_span_v1(app, name, &span) == CUI_BRIDGE_OK && span == 1);
    assert(cui_bridge_table_set_cell_span_v1(app, table, 2) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_table_set_cell_span_v1(app, name, 0) == CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_bridge_table_column_style_v1 columns[] = {
        {.minimum = 80}, {.minimum = 120}, {.minimum = 64, .grow = 1}};
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, name, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 3) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 200 && bounds(app, type).width == 200);
    assert(bounds(app, docs).width == 400);
    assert(semantic_span(app, name) == 2 && semantic_span(app, docs) == 3);
    assert(semantic_span(app, type) == 0 && semantic(app, type)->details.column_index == 3);
    assert(semantic(app, table)->details.column_count == 3);
    assert(cui_bridge_set_visual_size(app, table, 320, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 200 && bounds(app, type).width == 120);
    assert(bounds(app, docs).width == 320);
    assert(cui_bridge_table_set_cell_span_v1(app, name, CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 - 1) ==
           CUI_BRIDGE_OK);
    cui_bridge_node extra = {0};
    assert(cui_bridge_node_create(app, header, CUI_BRIDGE_ITEM, "over-limit", &extra) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_table_set_cell_span_v1(app, type, 2) == CUI_BRIDGE_CAPACITY);
    step(app);
    assert(semantic(app, table)->details.column_count == CUI_BRIDGE_TABLE_MAX_COLUMNS_V1);
    assert(semantic(app, type)->details.column_index == CUI_BRIDGE_TABLE_MAX_COLUMNS_V1);
    assert(cui_bridge_table_get_cell_span_v1(app, type, &span) == CUI_BRIDGE_OK && span == 1);
    assert(cui_bridge_table_set_cell_span_v1(app, name, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_configure_columns_v1(app, table, NULL, 0, sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 200 && semantic_span(app, name) == 0);
    assert(semantic(app, type)->details.column_index == 2);
    assert(semantic(app, table)->details.column_count == 2);
    assert(cui_bridge_node_create(app, header, CUI_BRIDGE_ITEM, "over-limit", &extra) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, extra, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, extra) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, table)->details.column_count == 2);
}

static void check_columns(cui_bridge_app *app, cui_bridge_node table, cui_bridge_node header,
                          cui_bridge_node name, cui_bridge_node type, cui_bridge_node ragged,
                          cui_bridge_node docs, cui_color stripe) {
    const cui_bridge_table_column_style_v1 fixed = {
        .minimum = 96,
        .header_align = CUI_BRIDGE_TABLE_ALIGN_CENTER_V1,
        .cell_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1,
    };
    cui_bridge_table_column_style_v1 columns[] = {
        fixed, {.minimum = 64, .grow = 1}, {.minimum = 44}};
    const uint32_t element_size = sizeof columns[0];
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, element_size) ==
           CUI_BRIDGE_OK);
    columns[0].minimum = NAN;
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, element_size) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_configure_columns_v1(app, table, columns,
                                                 CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 + 1,
                                                 element_size) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_table_configure_columns_v1(app, table, NULL, 0, 0) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    columns[0] = fixed;
    columns[0].minimum = 140;
    fail_allocation = true;
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, element_size) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    cui_bridge_table_column_style_v1 got = {0};
    assert(cui_bridge_table_get_column_style_v1(app, table, 0, &got, sizeof got) == CUI_BRIDGE_OK);
    assert(got.minimum == fixed.minimum && got.header_align == fixed.header_align &&
           got.cell_align == fixed.cell_align);
    assert(cui_bridge_table_get_column_style_v1(app, table, 2, &got, sizeof got) == CUI_BRIDGE_OK &&
           got.minimum == 44);
    assert(cui_bridge_table_get_column_style_v1(app, table, 3, &got, sizeof got) ==
               CUI_BRIDGE_EMPTY &&
           got.minimum == 44);
    step(app);
    const cui_bridge_rect file_cell = bounds(app, name), docs_cell = bounds(app, docs);
    assert(file_cell.width == 96 && docs_cell.width == 96 && bounds(app, type).width == 304);
    assert(fabsf(file_label.x + file_label.w / 2 - file_cell.x - file_cell.width / 2) < .5f);
    assert(fabsf(docs_label.x + docs_label.w - docs_cell.x - docs_cell.width + 4) < .5f);
    check_background(app, table, ragged, stripe);

    assert(cui_bridge_set_visual_size(app, table, 320, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 96 && bounds(app, type).width == 224);
    cui_bridge_node added = create(app, header, CUI_BRIDGE_ITEM, "third-header", "Time");
    step(app);
    assert(bounds(app, added).width == 44 && bounds(app, type).width == 180);
    assert(cui_bridge_node_remove(app, added) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 80, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 48 && bounds(app, type).width == 32);

    columns[0] = fixed;
    columns[1].grow = 0;
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 2, element_size) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 96 && bounds(app, type).width == 64);
    check_background(app, table, ragged, stripe);

    cui_bridge_node fallback_cells[CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 - 2];
    for (size_t i = 0; i < sizeof fallback_cells / sizeof fallback_cells[0]; ++i) {
        char key[32];
        snprintf(key, sizeof key, "fallback-column-%zu", i);
        fallback_cells[i] = create(app, header, CUI_BRIDGE_ITEM, key, NULL);
    }
    assert(cui_bridge_table_configure_columns_v1(app, table, &fixed, 1, element_size) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 411, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 96 && bounds(app, type).width == 5);
    cui_bridge_rect last = bounds(app, fallback_cells[CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 - 3]);
    assert(last.width == 5 && last.x + last.width == bounds(app, table).x + 411);
    for (size_t i = 0; i < sizeof fallback_cells / sizeof fallback_cells[0]; ++i)
        assert(cui_bridge_node_remove(app, fallback_cells[i]) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_table_configure_columns_v1(app, table, NULL, 0, element_size) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, name).width == 200 && bounds(app, type).width == 200);
    assert(cui_bridge_table_get_column_style_v1(app, table, 0, &got, sizeof got) ==
           CUI_BRIDGE_EMPTY);
    assert(got.minimum == 44);
}

static void check_cell_style(cui_bridge_app *app, cui_bridge_node table, cui_bridge_node docs,
                             cui_color stripe) {
    const cui_bridge_table_cell_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1 |
                  CUI_BRIDGE_TABLE_CELL_STYLE_BACKGROUND_V1 |
                  CUI_BRIDGE_TABLE_CELL_STYLE_BORDER_V1 | CUI_BRIDGE_TABLE_CELL_STYLE_TEXT_V1,
        .padding = {18, 0, 0, 4},
        .border_widths = {3, 0, 0, 1},
        .background_rgba = UINT32_C(0x194873ff),
        .border_rgba = UINT32_C(0x37988aff),
        .text_rgba = UINT32_C(0xfdc428ff),
    };
    cui_bridge_table_cell_style_v1 out = {.struct_size = sizeof out, .schema_version = 1};
    fail_allocation = true;
    assert(cui_bridge_table_set_cell_style_v1(app, docs, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    assert(cui_bridge_table_get_cell_style_v1(app, docs, &out) == CUI_BRIDGE_EMPTY && !out.fields);
    assert(cui_bridge_table_set_cell_style_v1(app, table, &style) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_table_cell_style_v1 source = style;
    assert(cui_bridge_table_set_cell_style_v1(app, docs, &source) == CUI_BRIDGE_OK);
    source.border_widths[0] = -1;
    assert(cui_bridge_table_set_cell_style_v1(app, docs, &source) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_get_cell_style_v1(app, docs, &out) == CUI_BRIDGE_OK);
    assert(out.border_widths[0] == 3 && out.fields == style.fields);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 2) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect merged = bounds(app, docs);
    assert(merged.width == 400 && semantic_span(app, docs) == 2);
    assert(docs_label.x == merged.x + 18 && docs_color.r == 0xfd && docs_color.g == 0xc4);
    unsigned x = (unsigned)merged.x, y = (unsigned)(merged.y + merged.height * .5f);
    check_pixel(x + 24, y, bridge_rgba_color(style.background_rgba));
    check_pixel(x + 1, y, bridge_rgba_color(style.border_rgba));
    assert(cui_bridge_set_visual_size(app, table, 12, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, docs).width == 12 && docs_label.x <= merged.x + 11);
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_style_v1(app, docs, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, docs).width == 200 && docs_label.x == merged.x + 4);
    check_pixel(x + 24, y, stripe);
    assert(cui_bridge_table_get_cell_style_v1(app, docs, &out) == CUI_BRIDGE_EMPTY);
    assert(out.border_widths[0] == 3 && out.fields == style.fields);
}

static void check_composed_cells(cui_bridge_app *app, cui_bridge_node table,
                                 cui_bridge_node heading, cui_bridge_node name,
                                 cui_bridge_node docs) {
    const cui_bridge_node unchanged = {UINT32_MAX, 17};
    cui_bridge_node slot = unchanged;
    assert(cui_bridge_table_cell_content_create_v1(app, heading, "wrong-owner", &slot) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_table_cell_content_create_v1(app, docs, "missing-out", NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    fail_allocation = true;
    assert(cui_bridge_table_cell_content_create_v1(app, docs, "icons-and-text", &slot) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation && slot.slot == unchanged.slot &&
           slot.generation == unchanged.generation);
    cui_bridge_node legacy = create(app, docs, CUI_BRIDGE_LABEL, "legacy-child", "Ready");
    assert(cui_bridge_table_cell_content_create_v1(app, docs, "icons-and-text", &slot) ==
           CUI_BRIDGE_OK);
    cui_bridge_node extra = unchanged;
    assert(cui_bridge_table_cell_content_create_v1(app, docs, "duplicate-slot", &extra) ==
           CUI_BRIDGE_INVALID_STATE);
    const cui_bridge_table_column_style_v1 columns[] = {
        {.minimum = 40, .grow = 1, .cell_align = CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1},
        {.minimum = 80, .grow = 1}};
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 2, sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 2) == CUI_BRIDGE_OK);
    const cui_bridge_table_cell_style_v1 style = {.struct_size = sizeof style,
                                                  .schema_version = 1,
                                                  .fields = CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1,
                                                  .padding = {12, 22, 0, 0}};
    assert(cui_bridge_table_set_cell_style_v1(app, docs, &style) == CUI_BRIDGE_OK);

    step(app);
    assert(docs_label.w > 0 && review_label.w == 0);
    size_t semantics_before;
    (void)cui_semantics(app->ui, &semantics_before);
    const cui_id original_id = semantic(app, docs)->id;
    cui_bridge_node header_slot;
    assert(cui_bridge_table_cell_content_create_v1(app, name, "heading-content", &header_slot) ==
           CUI_BRIDGE_OK);
    (void)create(app, header_slot, CUI_BRIDGE_LABEL, "heading-content-label", "Documents");
    assert(cui_bridge_set_gap(app, slot, 5) == CUI_BRIDGE_OK);
    cui_bridge_node badge = create(app, slot, CUI_BRIDGE_BADGE, "review-badge", "OK");
    cui_bridge_node nested = create(app, slot, CUI_BRIDGE_COLUMN, "review-column", NULL);
    cui_bridge_node label = create(app, nested, CUI_BRIDGE_LABEL, "review-label", "Ready");
    assert(cui_bridge_node_create(app, nested, CUI_BRIDGE_BUTTON, "bad-child", &extra) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(extra.slot == unchanged.slot && extra.generation == unchanged.generation);
    step(app);
    const cui_bridge_rect cell = bounds(app, docs), content = bounds(app, slot);
    assert(cell.width == 400 && content.width == cell.width - 34);
    assert(content.x == cell.x + 12 && content.y == cell.y && content.height == cell.height);
    assert(bounds(app, badge).x > cell.x + cell.width * .5f);
    assert(review_label.w > 0 && review_label.x + review_label.w == cell.x + cell.width - 22);
    assert(docs_label.w == 0 && file_label.w == 0);
    const cui_semantic *entry = semantic(app, docs);
    assert(entry && entry->id == original_id && entry->details.column_index == 1);
    assert(entry->name.length == 4 && !memcmp(entry->name.data, "Docs", 4));
    assert(semantic_span(app, docs) == 2 && semantic(app, name)->role == CUI_ROLE_COLUMNHEADER);
    size_t semantics_after;
    (void)cui_semantics(app->ui, &semantics_after);
    assert(semantics_after == semantics_before && !semantic(app, badge) && !semantic(app, label));
    assert(!cui_accessibility_action_supported(app->ui, app->nodes[badge.slot].id,
                                               CUI_ACCESSIBILITY_ACTIVATE));
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_visual_size(app, table, 120, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, docs).width == 120 && bounds(app, slot).width == 86);
    assert(review_label.x + review_label.w == cell.x + 120 - 22);
    assert(cui_bridge_node_remove(app, badge) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, nested) == CUI_BRIDGE_OK);
    step(app);
    assert(docs_label.w > 0 && review_label.w == 0);
    assert(cui_bridge_node_remove(app, slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, header_slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, legacy) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_content_create_v1(app, label, "stale", &extra) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_table_set_cell_style_v1(app, docs, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, docs, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_configure_columns_v1(app, table, NULL, 0, sizeof columns[0]) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(file_label.w > 0 && docs_label.w > 0 &&
           cui_bridge_node_bounds(app, label, &(cui_bridge_rect){0}) == CUI_BRIDGE_STALE_HANDLE);
}

static void check_composed_capacity(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 320,
                                        .height = 240,
                                        .max_nodes = 5};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node table = create(app, root, CUI_BRIDGE_TABLE, "table", NULL);
    cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "row", NULL);
    cui_bridge_node cell = create(app, row, CUI_BRIDGE_ITEM, "cell", "Accessible name");
    cui_bridge_node placeholder = create(app, root, CUI_BRIDGE_LABEL, "placeholder", "W");
    cui_bridge_node slot = {0};
    assert(cui_bridge_table_cell_content_create_v1(app, cell, "content", &slot) ==
           CUI_BRIDGE_CAPACITY);
    assert(!slot.slot && !slot.generation);
    assert(cui_bridge_node_remove(app, placeholder) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_content_create_v1(app, cell, "content", &slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, slot) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void check_sections(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node table = create(app, root, CUI_BRIDGE_TABLE, "Accounts", NULL);
    assert(cui_bridge_set_visual_size(app, table, 240, 0) == CUI_BRIDGE_OK);
    const cui_bridge_node unchanged = {UINT32_MAX, 7};
    cui_bridge_node bad = unchanged;
    assert(cui_bridge_table_section_create_v1(app, table, 0, "wrong-role", &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_caption_create_v1(app, root, "wrong-owner", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    fail_allocation = true;
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_FOOTER_V1,
                                              "total", &bad) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    cui_bridge_node footer, body, page, header, caption;
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_FOOTER_V1,
                                              "total", &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_BODY_V1,
                                              "accounts-body", &body) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_caption_create_v1(app, table, "accounts-caption", &caption) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_BODY_V1,
                                              "accounts-page", &page) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_HEADER_V1,
                                              "accounts-header", &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_section_create_v1(app, table, CUI_BRIDGE_TABLE_SECTION_HEADER_V1,
                                              "duplicate", &bad) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_table_caption_create_v1(app, table, "duplicate-caption", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, table, CUI_BRIDGE_ITEM, "mixed-row", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, caption, CUI_BRIDGE_ITEM, "caption-child", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, header, CUI_BRIDGE_LABEL, "bad-row", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(bad.slot == unchanged.slot && bad.generation == unchanged.generation);
    assert(cui_bridge_set_text(app, caption, "Two accounts in all groups") == CUI_BRIDGE_OK);

    cui_bridge_node total = create(app, footer, CUI_BRIDGE_ITEM, "total-row", NULL);
    cui_bridge_node summary = create(app, total, CUI_BRIDGE_ITEM, "total-cell", "Total");
    assert(cui_bridge_table_set_cell_span_v1(app, summary, 2) == CUI_BRIDGE_OK);
    cui_bridge_node titles = create(app, header, CUI_BRIDGE_ITEM, "titles-row", NULL);
    cui_bridge_node first_title = create(app, titles, CUI_BRIDGE_ITEM, "first-title", "Name");
    (void)create(app, titles, CUI_BRIDGE_ITEM, "second-title", "Credit");
    cui_bridge_node first = create(app, body, CUI_BRIDGE_ITEM, "account-a", NULL);
    cui_bridge_node first_cell = create(app, first, CUI_BRIDGE_ITEM, "first-cell", "North");
    cui_bridge_node second = create(app, page, CUI_BRIDGE_ITEM, "account-b", NULL);
    cui_bridge_node second_cell = create(app, second, CUI_BRIDGE_ITEM, "second-cell", "South");
    cui_bridge_node content;
    assert(cui_bridge_table_cell_content_create_v1(app, second_cell, "second-content", &content) ==
           CUI_BRIDGE_OK);
    (void)create(app, content, CUI_BRIDGE_LABEL, "south-label", "South");

    const cui_bridge_table_column_style_v1 fixed[] = {{.minimum = 64}, {.minimum = 80}};
    assert(cui_bridge_table_configure_columns_v1(app, table, fixed, 2, sizeof fixed[0]) ==
           CUI_BRIDGE_OK);
    const cui_bridge_table_row_style_v1 colors = {
        .struct_size = sizeof colors,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1 | CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1 |
                  CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1,
        .header_rgba = UINT32_C(0x22234aff),
        .body_rgba = UINT32_C(0x63395fff),
        .alternate_rgba = UINT32_C(0x407653ff)};
    assert(cui_bridge_table_set_row_style_v1(app, table, &colors) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, header).y < bounds(app, body).y &&
           bounds(app, body).y < bounds(app, page).y);
    assert(bounds(app, page).y < bounds(app, footer).y &&
           bounds(app, footer).y < bounds(app, caption).y);
    assert(bounds(app, first).width == 240 && bounds(app, second).width == 240);
    assert(bounds(app, footer).width == 240 && bounds(app, summary).width == 144);
    check_background(app, table, first, bridge_rgba_color(colors.body_rgba));
    check_background(app, table, second, bridge_rgba_color(colors.alternate_rgba));
    check_background(app, table, total, app->theme.surface);
    const cui_semantic *table_sem = semantic(app, table);
    assert(table_sem->details.row_count == 4 && table_sem->details.column_count == 2);
    assert(table_sem->name.length == 8 && !memcmp(table_sem->name.data, "Accounts", 8));
    assert(semantic(app, header)->role == CUI_ROLE_ROWGROUP &&
           semantic(app, header)->details.parent == table_sem->id);
    assert(semantic(app, footer)->role == CUI_ROLE_ROWGROUP &&
           semantic(app, footer)->details.parent == table_sem->id);
    assert(semantic(app, first_title)->role == CUI_ROLE_COLUMNHEADER);
    assert(semantic(app, first)->details.parent == semantic(app, body)->id &&
           semantic(app, first_cell)->details.row_index == 2);
    assert(semantic(app, second)->details.parent == semantic(app, page)->id &&
           semantic(app, second_cell)->details.row_index == 3);
    assert(semantic(app, summary)->role == CUI_ROLE_CELL &&
           semantic(app, summary)->details.row_index == 4 && semantic_span(app, summary) == 2);
    const cui_semantic *caption_sem = semantic(app, caption);
    assert(caption_sem->role == CUI_ROLE_LABEL && caption_sem->details.parent == table_sem->id);
    assert(caption_sem->name.length == 26 &&
           !memcmp(caption_sem->name.data, "Two accounts in all groups", 26));
    const cui_id stable_cell = semantic(app, first_cell)->id;

    cui_bridge_table_part_style_v1 part = {
        .struct_size = sizeof part,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1 | CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1,
        .background_rgba = UINT32_C(0x000000ff),
        .text_rgba = UINT32_C(0x7c1020ff),
    };
    cui_bridge_table_part_style_v1 got = part;
    assert(cui_bridge_table_set_part_style_v1(app, root, &part) == CUI_BRIDGE_INVALID_STATE);
    fail_allocation = true;
    assert(cui_bridge_table_set_part_style_v1(app, table, &part) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    assert(cui_bridge_table_get_part_style_v1(app, table, &got) == CUI_BRIDGE_EMPTY);
    assert(got.fields == part.fields && got.text_rgba == part.text_rgba);
    assert(cui_bridge_table_set_part_style_v1(app, table, &part) == CUI_BRIDGE_OK);
    part.background_rgba = UINT32_C(0xff000080);
    part.text_rgba = UINT32_C(0x9f3040ff);
    assert(cui_bridge_table_set_part_style_v1(app, footer, &part) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_part_style_v1(app, page, &part) == CUI_BRIDGE_OK);
    part.fields = CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1;
    assert(cui_bridge_table_set_part_style_v1(app, footer, &part) == CUI_BRIDGE_INVALID_ARGUMENT);
    part.fields = CUI_BRIDGE_TABLE_PART_STYLE_BORDER_V1;
    part.border_widths[0] = INFINITY;
    assert(cui_bridge_table_set_part_style_v1(app, footer, &part) == CUI_BRIDGE_INVALID_ARGUMENT);
    part.fields = UINT32_C(0x80000000);
    assert(cui_bridge_table_set_part_style_v1(app, footer, &part) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_get_part_style_v1(app, footer, &got) == CUI_BRIDGE_OK);
    assert(got.background_rgba == UINT32_C(0xff000080) && got.text_rgba == UINT32_C(0x9f3040ff));
    assert(cui_bridge_table_get_part_style_v1(app, table, &got) == CUI_BRIDGE_OK);
    assert(got.background_rgba == UINT32_C(0x000000ff));

    part.fields = CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1;
    part.text_rgba = UINT32_C(0xbe5060ff);
    assert(cui_bridge_table_set_part_style_v1(app, second, &part) == CUI_BRIDGE_OK);
    part.text_rgba = UINT32_C(0xcc7080ff);
    assert(cui_bridge_table_set_part_style_v1(app, second_cell, &part) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_get_cell_style_v1(app, second_cell, &got) == CUI_BRIDGE_OK);
    assert(got.text_rgba == part.text_rgba);
    assert(cui_bridge_table_get_cell_style_v1(app, second, &got) == CUI_BRIDGE_INVALID_STATE);
    step(app);
    check_background(app, table, total, (cui_color){128, 0, 0, 255});
    check_background(app, table, second, bridge_rgba_color(colors.alternate_rgba));
    assert(north_color.r == 0x7c && total_color.r == 0x9f && south_color.r == 0xbe &&
           caption_color.r == 0x7c);
    assert(semantic(app, first_cell)->id == stable_cell && semantic_span(app, summary) == 2);

    part.fields = CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1;
    part.background_rgba = UINT32_C(0x123456ff);
    assert(cui_bridge_table_set_part_style_v1(app, total, &part) == CUI_BRIDGE_OK);
    part.fields |= CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1;
    part.background_rgba = 0;
    part.text_rgba = UINT32_C(0xec90a0ff);
    assert(cui_bridge_table_set_part_style_v1(app, caption, &part) == CUI_BRIDGE_OK);
    step(app);
    check_background(app, table, total, (cui_color){0x12, 0x34, 0x56, 255});
    assert(caption_color.r == 0xec);
    assert(cui_bridge_table_set_part_style_v1(app, caption, NULL) == CUI_BRIDGE_OK);
    part.fields = 0;
    assert(cui_bridge_table_set_part_style_v1(app, total, &part) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_get_part_style_v1(app, total, &got) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_table_set_cell_style_v1(app, second_cell, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_get_part_style_v1(app, second_cell, &got) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_table_set_part_style_v1(app, second, NULL) == CUI_BRIDGE_OK);
    step(app);
    check_background(app, table, total, (cui_color){128, 0, 0, 255});
    assert(caption_color.r == 0x7c && south_color.r == 0x9f);

    assert(cui_bridge_set_visual_size(app, table, 96, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(fabsf(bounds(app, first).width - 96) < .01f &&
           fabsf(bounds(app, summary).width - 96) < .01f);
    assert(semantic(app, table)->details.column_count == 2 && semantic_span(app, summary) == 2);

    assert(cui_bridge_node_remove(app, header) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, page) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "One account") == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, table)->details.row_count == 2);
    assert(!semantic(app, header) && !semantic(app, page));
    assert(semantic(app, first_cell)->id == stable_cell &&
           semantic(app, first_cell)->role == CUI_ROLE_CELL &&
           semantic(app, first_cell)->details.row_index == 1);
    assert(semantic(app, summary)->details.row_index == 2 && semantic_span(app, summary) == 2);
    assert(semantic(app, caption)->name.length == 11 &&
           !memcmp(semantic(app, caption)->name.data, "One account", 11));
    assert(cui_bridge_node_remove(app, content) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, caption) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(app, summary) == CUI_BRIDGE_STALE_HANDLE);

    cui_bridge_node flat = create(app, root, CUI_BRIDGE_TABLE, "Flat", NULL);
    assert(cui_bridge_table_caption_create_v1(app, flat, "flat-caption", &caption) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "Flat caption") == CUI_BRIDGE_OK);
    cui_bridge_node raw = create(app, flat, CUI_BRIDGE_ITEM, "raw-row", NULL);
    cui_bridge_node raw_cell = create(app, raw, CUI_BRIDGE_ITEM, "raw-cell", "Original heading");
    assert(cui_bridge_table_section_create_v1(app, flat, CUI_BRIDGE_TABLE_SECTION_BODY_V1,
                                              "mixed-group", &bad) == CUI_BRIDGE_INVALID_STATE);
    step(app);
    assert(semantic(app, flat)->details.row_count == 1 &&
           semantic(app, flat)->details.column_count == 1);
    assert(semantic(app, raw)->details.parent == semantic(app, flat)->id);
    assert(semantic(app, raw_cell)->role == CUI_ROLE_COLUMNHEADER);
    assert(bounds(app, caption).y > bounds(app, raw).y);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, flat) == CUI_BRIDGE_OK);
}

static void table_key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
}

static void table_pointer_at(cui_bridge_app *app, float x, float y) {
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void table_pointer(cui_bridge_app *app, cui_bridge_node target) {
    const cui_bridge_rect rect = bounds(app, target);
    table_pointer_at(app, rect.x + rect.width / 2, rect.y + rect.height / 2);
}

static cui_bridge_status table_notice(cui_bridge_app *app, cui_bridge_notification_v1 *notice) {
    char text[96];
    uint32_t required;
    return cui_bridge_poll_notification_v1(app, sizeof *notice, notice, text, sizeof text,
                                           &required);
}

static void assert_table_notice(cui_bridge_app *app, cui_bridge_node target, uint32_t kind,
                                uint32_t payload_kind) {
    cui_bridge_notification_v1 notice;
    assert(table_notice(app, &notice) == CUI_BRIDGE_OK);
    assert(notice.node.slot == target.slot && notice.node.generation == target.generation);
    assert(notice.kind == kind && notice.payload_kind == payload_kind && notice.frame_sequence);
    if (payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN)
        assert(notice.payload.boolean_value == 1);
}

static void check_live_cells(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node table = create(app, root, CUI_BRIDGE_TABLE, "Live controls", NULL);
    assert(cui_bridge_set_visual_size(app, table, 360, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    cui_bridge_node heading = create(app, table, CUI_BRIDGE_ITEM, "live-heading", NULL);
    cui_bridge_node column = create(app, heading, CUI_BRIDGE_ITEM, "live-column", "File");
    cui_bridge_node activity =
        create(app, heading, CUI_BRIDGE_ITEM, "live-description", "Activity");
    cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "live-row", NULL);
    cui_bridge_node cell = create(app, row, CUI_BRIDGE_ITEM, "live-cell", "Docs");
    assert(cui_bridge_table_set_cell_span_v1(app, cell, 2) == CUI_BRIDGE_OK);
    step(app);
    assert(docs_label.w > 0);
    const cui_id cell_id = semantic(app, cell)->id, column_id = semantic(app, column)->id;
    const cui_bridge_rect original = bounds(app, cell);

    const cui_bridge_node unchanged = {UINT32_MAX, 5};
    cui_bridge_node head_slot, slot = unchanged, extra = unchanged;
    fail_allocation = true;
    assert(cui_bridge_table_cell_live_content_create_v1(app, cell, "live-content", &slot) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation && slot.slot == unchanged.slot &&
           slot.generation == unchanged.generation);
    assert(cui_bridge_table_cell_live_content_create_v1(app, cell, "live-content", &slot) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_live_content_create_v1(app, column, "head-actions", &head_slot) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_content_create_v1(app, cell, "inert-duplicate", &extra) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, slot, CUI_BRIDGE_SCROLLABLE, "unsupported-viewport",
                                  &extra) == CUI_BRIDGE_INVALID_STATE);
    assert(extra.slot == unchanged.slot && extra.generation == unchanged.generation);
    step(app);
    assert(docs_label.w > 0); /* Empty slot keeps the built-in label. */

    cui_bridge_node details =
        create(app, head_slot, CUI_BRIDGE_BUTTON, "details", "Column details");
    cui_bridge_node button = create(app, slot, CUI_BRIDGE_BUTTON, "open", "Open file");
    cui_bridge_node nested = create(app, slot, CUI_BRIDGE_COLUMN, "choices", NULL);
    cui_bridge_node checkbox = create(app, nested, CUI_BRIDGE_CHECKBOX, "approved", "Approved");
    assert(cui_bridge_set_design_size(app, details, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, button, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, slot, 12) == CUI_BRIDGE_OK);
    step(app);
    assert(!docs_label.w && bounds(app, cell).width == original.width &&
           bounds(app, cell).height == original.height && semantic_span(app, cell) == 2);
    assert(semantic(app, cell)->id == cell_id && semantic(app, cell)->name.length == 4 &&
           !memcmp(semantic(app, cell)->name.data, "Docs", 4));
    assert(semantic(app, column)->id == column_id &&
           semantic(app, column)->role == CUI_ROLE_COLUMNHEADER);
    const cui_id details_id = semantic(app, details)->id, button_id = semantic(app, button)->id,
                 checkbox_id = semantic(app, checkbox)->id;
    assert(cui_semantic_parent(app->ui, details_id) == column_id);
    assert(cui_semantic_parent(app->ui, button_id) == cell_id);
    assert(cui_semantic_parent(app->ui, checkbox_id) == cell_id);
    assert(semantic(app, button)->role == CUI_ROLE_BUTTON &&
           semantic(app, checkbox)->role == CUI_ROLE_CHECKBOX);

    table_pointer(app, button);
    step(app);
    assert_table_notice(app, button, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_focused(app->ui) == button_id);
    table_key(app, CUI_BRIDGE_KEY_ENTER);
    step(app);
    assert_table_notice(app, button, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    table_key(app, CUI_BRIDGE_KEY_TAB);
    step(app);
    assert(cui_focused(app->ui) == checkbox_id);
    table_key(app, CUI_BRIDGE_KEY_SPACE);
    step(app);
    assert_table_notice(app, checkbox, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_BOOLEAN);
    assert(cui_queue_accessibility_action(app->ui, details_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert_table_notice(app, details, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    cui_bridge_notification_v1 notice;
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);

    cui_bridge_node edit_slot;
    assert(cui_bridge_table_cell_live_content_create_v1(app, activity, "edit-slot", &edit_slot) ==
           CUI_BRIDGE_OK);
    cui_bridge_node input = create(app, edit_slot, CUI_BRIDGE_INPUT, "notes", "");
    assert(cui_bridge_set_design_size(app, input, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    step(app);
    const cui_semantic *input_sem = semantic(app, input);
    assert(input_sem && input_sem->role == CUI_ROLE_TEXTBOX);
    assert(cui_semantic_parent(app->ui, input_sem->id) == semantic(app, activity)->id);
    assert(cui_queue_accessibility_action(app->ui, input_sem->id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_bridge_queue_text(app, "Draft") == CUI_BRIDGE_OK);
    step(app);
    uint32_t required;
    char edited[16];
    assert(cui_bridge_get_text(app, input, edited, sizeof edited, &required) == CUI_BRIDGE_OK);
    assert(!strcmp(edited, "Draft"));
    assert_table_notice(app, input, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_LEGACY);
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, edit_slot) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_disabled(app, button, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, button)->disabled);
    assert(!cui_accessibility_action_supported(app->ui, button_id, CUI_ACCESSIBILITY_ACTIVATE));
    table_pointer(app, button);
    step(app);
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);

    assert(cui_queue_accessibility_action(app->ui, checkbox_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == checkbox_id);
    assert(cui_bridge_set_gap(app, slot, 280) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 144, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!semantic(app, checkbox) && !cui_focused(app->ui));
    assert(!cui_accessibility_action_supported(app->ui, checkbox_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(app->ui, checkbox_id, CUI_ACCESSIBILITY_FOCUS));
    assert(semantic(app, cell)->id == cell_id && semantic_span(app, cell) == 2);
    assert(cui_bridge_set_gap(app, slot, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, 360, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, checkbox)->id == checkbox_id);
    assert(cui_queue_accessibility_action(app->ui, checkbox_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == checkbox_id);
    assert(cui_bridge_node_remove(app, slot) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_focused(app->ui) && docs_label.w > 0 && semantic(app, cell)->id == cell_id);
    assert(cui_bridge_set_disabled(app, checkbox, 0) == CUI_BRIDGE_STALE_HANDLE);
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
}

static void check_live_cell_choice(cui_bridge_app *app, cui_bridge_node root,
                                   cui_bridge_kind kind) {
    const bool split = kind == CUI_BRIDGE_DROPDOWN_BUTTON;
    const bool combo = kind == CUI_BRIDGE_COMBOBOX;
    const bool command = split || kind == CUI_BRIDGE_MENU;
    cui_bridge_node outside =
        create(app, root, CUI_BRIDGE_BUTTON, "other-action", "View all files");
    cui_bridge_node pane = create(app, root, CUI_BRIDGE_SCROLLABLE, "choice-pane", NULL);
    assert(cui_bridge_set_visual_size(app, pane, 268, 60) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, pane, 268, 480) == CUI_BRIDGE_OK);
    cui_bridge_node table = create(app, pane, CUI_BRIDGE_TABLE, "choice-table", NULL);
    assert(cui_bridge_set_visual_size(app, table, 115, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "choice-row", NULL);
    cui_bridge_node cell = create(app, row, CUI_BRIDGE_ITEM, "choice-cell", "Review status");
    cui_bridge_node content;
    assert(cui_bridge_table_cell_live_content_create_v1(app, cell, "choices", &content) ==
           CUI_BRIDGE_OK);
    cui_bridge_node wrap = create(app, content, CUI_BRIDGE_COLUMN, "choice-column", NULL);
    cui_bridge_node control = create(app, wrap, kind, "review", combo ? "" : "Review");
    assert(cui_bridge_set_detail_text(app, control, "Choose status") ==
           (kind == CUI_BRIDGE_MENU ? CUI_BRIDGE_INVALID_STATE : CUI_BRIDGE_OK));
    assert(cui_bridge_set_design_size(app, control, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, control, 220, 0) == CUI_BRIDGE_OK);
    cui_bridge_node draft = create(app, control, CUI_BRIDGE_ITEM, "draft", "Draft");
    cui_bridge_node approved = create(app, control, CUI_BRIDGE_ITEM, "approved", "Approved");
    cui_bridge_node rejected = {0};
    assert(cui_bridge_node_create(app, approved, CUI_BRIDGE_BUTTON, "item-action", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, control, CUI_BRIDGE_LABEL, "choice-label", &rejected) ==
           CUI_BRIDGE_INVALID_STATE);
    step(app);
    step(app);
    cui_bridge_node_record *record = bridge_node(app, control);
    cui_overlay *popup = bridge_popup_overlay(record);
    const cui_id trigger = bridge_popup_trigger(record);
    const cui_rect trigger_box = cui_bounds(app->ui, trigger);
    const cui_bridge_rect cell_box = bounds(app, cell);
    const cui_bridge_rect control_box = bounds(app, control);
    assert(cui_semantic_parent(app->ui, trigger) == semantic(app, cell)->id);
    assert(control_box.width > 0 && control_box.width < 220 &&
           control_box.x + control_box.width <= cell_box.x + cell_box.width);
    assert(trigger_box.w > 0 && trigger_box.h > 0);
    const float x = trigger_box.x + trigger_box.w / 2, y = trigger_box.y + trigger_box.h / 2;
    table_pointer_at(app, x, y);
    step(app);
    assert(popup->open && !popup->modal && popup->bounds.w + .01f >= control_box.width);
    table_key(app, CUI_BRIDGE_KEY_ESCAPE);
    step(app);
    assert(!popup->open && cui_focused(app->ui) == trigger);

    /* The split primary action and the unrelated Button keep ordinary Click. */
    if (split) {
        table_pointer_at(app, x, y);
        step(app);
        cui_bridge_rect action;
        assert(cui_bridge_dropdown_part_bounds(app, control, 0, &action) == CUI_BRIDGE_OK);
        table_pointer_at(app, action.x + action.width / 2, action.y + action.height / 2);
        step(app);
        assert_table_notice(app, control, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
        assert(!popup->open);
    }
    table_pointer_at(app, x, y);
    step(app);
    assert(popup->open);
    table_pointer(app, outside);
    step(app);
    assert_table_notice(app, outside, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(!popup->open && cui_focused(app->ui) == bridge_node(app, outside)->id);

    table_pointer_at(app, x, y);
    step(app);
    if (combo) {
        assert(cui_bridge_queue_text(app, "App") == CUI_BRIDGE_OK);
        step(app);
    }
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    const uint32_t mask = CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_MENU_COMMAND_V1 |
                          CUI_BRIDGE_VALUE_COMBOBOX_V1;
    if (combo) {
        assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, text,
                                                     sizeof text, &required) == CUI_BRIDGE_OK);
        assert(notice.node.slot == control.slot &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
               notice.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_QUERY_V1 &&
               !strcmp(text, "App"));
    }
    assert(popup->open);
    const cui_bridge_rect option = bounds(app, approved);
    assert(option.width > 0 && option.height > 0 &&
           option.y + option.height / 2 >= cell_box.y + cell_box.height);
    if (!combo) {
        const cui_bridge_rect viewport = bounds(app, pane);
        assert(option.y + option.height / 2 > viewport.y + viewport.height);
    }
    table_pointer(app, approved);
    step(app);
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(notice.node.slot == control.slot && notice.legacy.selected.slot == approved.slot &&
           notice.legacy.selected.generation == approved.generation);
    if (command)
        assert(notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND &&
               notice.payload.menu_command.command.slot == approved.slot &&
               notice.payload.menu_command.source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    else if (combo)
        assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
               notice.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1);
    else
        assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION);
    assert(!popup->open && cui_focused(app->ui) == trigger);
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);

    if (kind == CUI_BRIDGE_MENU) {
        table_key(app, CUI_BRIDGE_KEY_ENTER);
        step(app);
        assert(popup->open);
        table_key(app, CUI_BRIDGE_KEY_ENTER);
        step(app);
        assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, text,
                                                     sizeof text, &required) == CUI_BRIDGE_OK);
        assert(notice.node.slot == control.slot &&
               notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND &&
               notice.payload.menu_command.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
        assert(!popup->open && cui_focused(app->ui) == trigger);
        assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
    }

    if (kind == CUI_BRIDGE_SELECT) {
        const cui_id draft_id = bridge_node(app, draft)->id;
        table_key(app, CUI_BRIDGE_KEY_ENTER);
        step(app);
        assert(popup->open);
        const cui_bridge_rect viewport = bounds(app, pane);
        assert(cui_bridge_queue_scroll(app, viewport.x + 190, viewport.y + 15, 0, -5) ==
               CUI_BRIDGE_OK);
        assert(cui_queue_accessibility_action(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
        assert(!popup->open && !semantic(app, control));
        assert(!cui_accessibility_action_supported(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
        assert(table_notice(app, &notice) == CUI_BRIDGE_OK && notice.node.slot == pane.slot);
        assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(app, control, &selected) == CUI_BRIDGE_OK &&
               selected.slot == approved.slot);

        assert(cui_bridge_queue_scroll(app, viewport.x + 190, viewport.y + 15, 0, 5) ==
               CUI_BRIDGE_OK);
        step(app);
        assert(table_notice(app, &notice) == CUI_BRIDGE_OK && notice.node.slot == pane.slot);
        step(app);
        assert(semantic(app, control) && !popup->open);
        table_pointer_at(app, x, y);
        step(app);
        assert(popup->open);
        assert(cui_queue_accessibility_action(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_bridge_set_visual_size(app, table, 190, 0) == CUI_BRIDGE_OK);
        step(app);
        assert(!popup->open && table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
        step(app);
        table_pointer_at(app, x, y);
        step(app);
        assert(popup->open);
        assert(cui_queue_accessibility_action(app->ui, draft_id, CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_bridge_set_disabled(app, control, 1) == CUI_BRIDGE_OK);
        step(app);
        assert(!popup->open && table_notice(app, &notice) == CUI_BRIDGE_EMPTY &&
               semantic(app, control)->disabled);
    }
    const cui_id retired_item = bridge_node(app, draft)->id;
    if (split) {
        table_pointer_at(app, x, y);
        step(app);
        assert(popup->open);
        assert(cui_queue_accessibility_action(app->ui, retired_item, CUI_ACCESSIBILITY_ACTIVATE));
    }
    assert(cui_bridge_node_remove(app, pane) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, outside) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, retired_item, CUI_ACCESSIBILITY_ACTIVATE));
    assert(table_notice(app, &notice) == CUI_BRIDGE_EMPTY);
}

static void check_proportional_grid(cui_bridge_app *app, cui_bridge_node root) {
    cui_bridge_node viewport = create(app, root, CUI_BRIDGE_SCROLLABLE, "wide-grid", NULL);
    assert(cui_bridge_set_visual_size(app, viewport, 180, 110) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, viewport, 65536, 100) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_node table = create(app, viewport, CUI_BRIDGE_TABLE, "Proportional grid", NULL);
    assert(cui_bridge_scrollable_set_axes_v1(app, table, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, table, 500, 0) == CUI_BRIDGE_OK);
    cui_bridge_node header = create(app, table, CUI_BRIDGE_ITEM, "proportional-header", NULL);
    cui_bridge_node fixed = create(app, header, CUI_BRIDGE_ITEM, "proportional-file", "File");
    cui_bridge_node review = create(app, header, CUI_BRIDGE_ITEM, "proportional-review", "Review");
    cui_bridge_node date = create(app, header, CUI_BRIDGE_ITEM, "proportional-date", "Changed");
    cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "proportional-body", NULL);
    cui_bridge_node merged = create(app, row, CUI_BRIDGE_ITEM, "merge-proportional", "Docs");
    assert(cui_bridge_table_set_cell_span_v1(app, merged, 2) == CUI_BRIDGE_OK);
    const cui_bridge_table_column_style_v1 columns[] = {
        {.minimum = 80}, {.minimum = 100, .grow = 1}, {.minimum = 60, .grow = 2}};
    const uint32_t stride = sizeof columns[0];
    uint32_t policy = UINT32_MAX;
    assert(cui_bridge_table_get_grid_policy_v1(app, table, &policy) == CUI_BRIDGE_OK);
    assert(policy == CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1);
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, stride) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, fixed).width == 80 && bounds(app, review).width > 180 &&
           bounds(app, date).width < 240);
    const cui_id cell_id = semantic(app, merged)->id;

    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 3, stride,
                                              CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1) ==
           CUI_BRIDGE_OK);
    fail_allocation = true;
    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 3, stride,
                                              CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    assert(cui_bridge_table_get_grid_policy_v1(app, table, &policy) == CUI_BRIDGE_OK);
    assert(policy == CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1);
    step(app);
    assert(bounds(app, fixed).width == 80 && bounds(app, review).width == 140 &&
           bounds(app, date).width == 280 && bounds(app, merged).width == 220);

    assert(cui_bridge_set_visual_size(app, table, 180, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, table).width == 180 && bounds(app, merged).width == 135);
    const uint32_t overflow = CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1;
    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 3, stride, overflow) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, table).width == 240 && bounds(app, merged).width == 180);
    assert(bounds(app, fixed).width == 80 && bounds(app, review).width == 100 &&
           bounds(app, date).width == 60);
    assert(semantic(app, merged)->id == cell_id && semantic_span(app, merged) == 2 &&
           semantic(app, merged)->details.column_index == 1);

    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, viewport, 65536, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, viewport, 65537, 100) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_scroll_extent(app, viewport, 240, 100) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_rect pane = bounds(app, viewport);
    const float before = bounds(app, fixed).x;
    assert(semantic(app, viewport)->details.scroll_max_x == 60);
    assert(semantic(app, viewport)->details.scroll_max_y == 0);
    assert(cui_bridge_queue_scroll(app, pane.x + 60, pane.y + 25, -1, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, viewport)->details.scroll_x == 48);
    assert(bounds(app, fixed).x == before - 48);
    assert(semantic(app, merged)->id == cell_id && semantic_span(app, merged) == 2);
    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, fixed).x == before && semantic(app, viewport)->details.scroll_max_x == 0);

    const uint32_t both_axes =
        CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1 | CUI_BRIDGE_SCROLLABLE_VERTICAL_V1;
    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, both_axes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, viewport, 240, 180) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_queue_scroll(app, pane.x + 60, pane.y + 25, -1, -1) == CUI_BRIDGE_OK);
    step(app);
    assert(semantic(app, viewport)->details.scroll_x == 48 &&
           semantic(app, viewport)->details.scroll_y == 48);
    cui_bridge_event_ex event;
    char event_text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, event_text, sizeof event_text, &required) ==
           CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == viewport.slot &&
           event.value == 48);
    double value;
    assert(cui_bridge_get_value(app, viewport, &value) == CUI_BRIDGE_OK && value == 48);
    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_get_value(app, viewport, &value) == CUI_BRIDGE_OK && value == 0);
    step(app);
    assert(semantic(app, viewport)->details.scroll_x == 48 &&
           semantic(app, viewport)->details.scroll_y == 0);
    assert(cui_bridge_scrollable_set_axes_v1(app, viewport, 0) == CUI_BRIDGE_OK);

    cui_bridge_table_column_style_v1 large[16];
    for (size_t i = 0; i < sizeof large / sizeof *large; ++i)
        large[i] = (cui_bridge_table_column_style_v1){.minimum = 4096};
    assert(cui_bridge_table_configure_grid_v1(app, table, large, 16, stride, overflow) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 3, stride, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_table_get_grid_policy_v1(app, table, &policy) == CUI_BRIDGE_OK &&
           policy == overflow);
    assert(cui_bridge_table_configure_columns_v1(app, table, columns, 3, stride) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_get_grid_policy_v1(app, table, &policy) == CUI_BRIDGE_OK &&
           policy == CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1);
    step(app);
    assert(bounds(app, table).width == 180 && bounds(app, merged).width == 135);
    assert(cui_bridge_table_configure_grid_v1(app, table, NULL, 0, stride, overflow) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, table).width == 180 && bounds(app, merged).width == 120);
    assert(cui_bridge_poll_event_ex(app, &event, event_text, sizeof event_text, &required) ==
           CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(app, viewport) == CUI_BRIDGE_OK);
}

static cui_draw_list_v2 step_table_text(cui_bridge_app *app) {
    const cui_frame_v2_options draw = {
        .size = sizeof draw,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .max_commands = 128},
    };
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, .016f, &draw, &list) == CUI_BRIDGE_OK);
    return list;
}

static const cui_draw_command *table_text(cui_draw_list_v2 list, const char *value) {
    const size_t length = strlen(value);
    for (size_t i = 0; i < list.count; ++i) {
        if (list.commands[i].kind != CUI_DRAW_TEXT)
            continue;
        const cui_draw_command *text = &list.commands[i].payload.legacy;
        if (text->text.length == length && !memcmp(text->text.data, value, length))
            return text;
    }
    return NULL;
}

static void check_table_typography(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 360,
                                        .height = 320};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node table = create(app, root, CUI_BRIDGE_TABLE, "releases", NULL);
    assert(cui_bridge_set_visual_size(app, table, 280, 0) == CUI_BRIDGE_OK);
    const cui_bridge_node heading = create(app, table, CUI_BRIDGE_ITEM, "head", NULL);
    const cui_bridge_node team = create(app, heading, CUI_BRIDGE_ITEM, "team", "Team");
    const cui_bridge_node body = create(app, table, CUI_BRIDGE_ITEM, "body", NULL);
    const cui_bridge_node release = create(app, body, CUI_BRIDGE_ITEM, "release", "Release");
    cui_bridge_node caption;
    assert(cui_bridge_table_caption_create_v1(app, table, "caption", &caption) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "Active projects") == CUI_BRIDGE_OK);
    const cui_bridge_node below = create(app, root, CUI_BRIDGE_LABEL, "after", "After the table");
    cui_draw_list_v2 list = step_table_text(app);
    const cui_bridge_rect original = bounds(app, table);
    assert(bounds(app, heading).height == 32);
    const cui_draw_command *text = table_text(list, "Team");
    assert(text && text->font_size == app->theme.font_size && text->text_style.family == 0);

    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_ITALIC,
        .font_size = 21,
        .line_height = 42,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
        .italic = 1,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    list = step_table_text(app);
    assert(bounds(app, table).width == original.width);
    assert(bounds(app, heading).height == 50 && bounds(app, body).height == 50 &&
           bounds(app, caption).height == 50);
    assert(bounds(app, below).y == bounds(app, table).y + bounds(app, table).height);
    const char *labels[] = {"Team", "Release", "Active projects"};
    for (size_t i = 0; i < sizeof labels / sizeof *labels; ++i) {
        text = table_text(list, labels[i]);
        assert(text && text->font_size == 21 && text->bounds.h == 42 &&
               text->text_style.family == 7 && text->text_style.italic &&
               text->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
    }
    assert(semantic(app, team)->role == CUI_ROLE_COLUMNHEADER);
    assert(semantic(app, release)->details.row_index == 2);
    assert(semantic(app, caption)->role == CUI_ROLE_LABEL);

    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    list = step_table_text(app);
    cui_design_metrics design;
    assert(cui_design_measure(CUI_DESIGN_SM, app->theme.font_size / 16, &design));
    text = table_text(list, "Team");
    assert(text && text->font_size == design.font_size && text->text_style.family == 7);
    assert(bounds(app, team).height >= 42);

    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    list = step_table_text(app);
    assert(bounds(app, table).height == original.height);
    text = table_text(list, "Release");
    assert(text && text->font_size == app->theme.font_size && text->text_style.family == 0);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void check_table_fill_width(bool beside_rail) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 720,
                                        .height = 360};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    const cui_bridge_node nav = create(app, root, CUI_BRIDGE_COLUMN, "nav", NULL);
    (void)create(app, nav, CUI_BRIDGE_LABEL, "workspace", "Workspace");
    const cui_bridge_node pane = create(app, root, CUI_BRIDGE_COLUMN, "pane", NULL);
    cui_bridge_container_layout_v1 padding = {
        .struct_size = sizeof padding,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 24,
        .padding_right = 16,
    };
    assert(cui_bridge_set_container_layout_v1(app, root, &padding) == CUI_BRIDGE_OK);
    padding.padding_left = 9;
    padding.padding_right = 7;
    assert(cui_bridge_set_container_layout_v1(app, pane, &padding) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, root, 10) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {{.pane = nav, .minimum = 150},
                                                   {.pane = pane, .minimum = 260, .grow = 1}};
    assert(cui_bridge_set_responsive_panes_v1(app, root, panes, 2) == CUI_BRIDGE_OK);

    cui_bridge_node parent = pane;
    if (beside_rail) {
        parent = create(app, pane, CUI_BRIDGE_ROW, "report-row", NULL);
        assert(cui_bridge_set_visual_size(app, parent, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, 9) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node table = create(app, parent, CUI_BRIDGE_TABLE, "grid", NULL);
    if (beside_rail) {
        const cui_bridge_node rail = create(app, parent, CUI_BRIDGE_COLUMN, "report-rail", NULL);
        assert(cui_bridge_set_visual_size(app, rail, 60, 0) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node head = create(app, table, CUI_BRIDGE_ITEM, "head", NULL);
    const cui_bridge_node team = create(app, head, CUI_BRIDGE_ITEM, "team", "Team");
    const cui_bridge_node status_cell = create(app, head, CUI_BRIDGE_ITEM, "status", "Status");
    const cui_bridge_node row = create(app, table, CUI_BRIDGE_ITEM, "row", NULL);
    const cui_bridge_node merged = create(app, row, CUI_BRIDGE_ITEM, "merged", "Release scheduled");
    cui_bridge_node caption;
    assert(cui_bridge_table_caption_create_v1(app, table, "caption", &caption) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, caption, "One project") == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_cell_span_v1(app, merged, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, table, -1, -1) == CUI_BRIDGE_INVALID_ARGUMENT);

    const cui_bridge_table_column_style_v1 columns[] = {{.minimum = 80},
                                                        {.minimum = 160, .grow = 1}};
    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 2, sizeof columns[0],
                                              CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1) ==
           CUI_BRIDGE_OK);
    const int viewports[] = {720, 420, 230};
    const float expected[] = {504, 364, 174};
    for (size_t i = 0; i < sizeof viewports / sizeof viewports[0]; ++i) {
        app->width = viewports[i];
        step(app);
        const cui_bridge_rect grid = bounds(app, table), first = bounds(app, team);
        const cui_bridge_rect second = bounds(app, status_cell), span = bounds(app, merged);
        const cui_bridge_rect margin = bounds(app, pane);
        const float occupied = beside_rail ? 69 : 0;
        assert(grid.x == margin.x + 9 && grid.width == expected[i] - occupied);
        assert(grid.width == margin.width - 16 - occupied);
        assert(first.width == (i == 2 ? (beside_rail ? 35 : 58) : 80));
        assert(second.x == first.x + first.width && second.width == grid.width - first.width);
        assert(span.x == grid.x && span.width == grid.width);
        assert(bounds(app, caption).x == grid.x && bounds(app, caption).width <= grid.width);
        assert(semantic(app, merged)->id == app->nodes[merged.slot].id);
        assert(semantic_span(app, merged) == 2);
        assert(i ? margin.y > bounds(app, nav).y : margin.x > bounds(app, nav).x);
    }
    assert(cui_bridge_table_configure_grid_v1(app, table, columns, 2, sizeof columns[0],
                                              CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, table).width == 240 && bounds(app, merged).width == 240);

    /* All allocated space is padding. The grid must not fall back to 480. */
    app->width = 56;
    step(app);
    assert(!semantic(app, table) && !semantic(app, merged));
    app->width = 720;
    step(app);
    assert(bounds(app, table).width == (beside_rail ? 435 : 504) &&
           semantic_span(app, merged) == 2);

    /* An intrinsic parent cannot provide a definite width during submission. */
    assert(cui_bridge_set_responsive_panes_v1(app, root, NULL, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, table).width == 480);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

int main(void) {
    check_table_typography();
    check_table_fill_width(false);
    check_table_fill_width(true);
    check_composed_capacity();
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 520,
                                        .height = 1140};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node table = create(app, root, CUI_BRIDGE_TABLE, "inventory", NULL);
    cui_bridge_node heading = create(app, table, CUI_BRIDGE_ITEM, "heading", "Heading");
    cui_bridge_node name = create(app, heading, CUI_BRIDGE_ITEM, "heading-name", "File");
    cui_bridge_node type = create(app, heading, CUI_BRIDGE_ITEM, "heading-type", "Type");
    cui_bridge_node first = create(app, table, CUI_BRIDGE_ITEM, "first", NULL);
    (void)create(app, first, CUI_BRIDGE_ITEM, "first-name", "CUI");
    cui_bridge_node ragged = create(app, table, CUI_BRIDGE_ITEM, "second", NULL);
    cui_bridge_node entry = create(app, ragged, CUI_BRIDGE_ITEM, "second-name", "Docs");
    cui_bridge_node third = create(app, table, CUI_BRIDGE_ITEM, "third", NULL);
    (void)create(app, third, CUI_BRIDGE_ITEM, "third-name", "Tests");
    assert(cui_bridge_set_visual_size(app, table, 400, 0) == CUI_BRIDGE_OK);

    const cui_bridge_table_row_style_v1 empty = {.struct_size = sizeof empty, .schema_version = 1};
    cui_bridge_table_row_style_v1 got = empty;
    const cui_bridge_table_row_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .fields = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1 | CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1 |
                  CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1,
        .header_rgba = UINT32_C(0x443355ff),
        .body_rgba = UINT32_C(0x314153ff),
        .alternate_rgba = UINT32_C(0x173457ff),
    };
    assert(cui_bridge_table_get_row_style_v1(app, table, &got) == CUI_BRIDGE_EMPTY);
    fail_allocation = true;
    assert(cui_bridge_table_set_row_style_v1(app, table, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    assert(cui_bridge_table_get_row_style_v1(app, table, &got) == CUI_BRIDGE_EMPTY);
    assert(!memcmp(&got, &empty, sizeof got));
    assert(cui_bridge_table_set_row_style_v1(app, root, &style) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_table_row_style_v1 source = style;
    assert(cui_bridge_table_set_row_style_v1(app, table, &source) == CUI_BRIDGE_OK);
    source.alternate_rgba = 0;
    source.fields |= UINT32_C(0x80000000);
    assert(cui_bridge_table_set_row_style_v1(app, table, &source) == CUI_BRIDGE_INVALID_ARGUMENT);
    source = style;
    source.fields &= ~CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1;
    assert(cui_bridge_table_set_row_style_v1(app, table, &source) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_table_row_style_v1 invalid = {.struct_size = sizeof invalid, .schema_version = 2};
    assert(cui_bridge_table_get_row_style_v1(app, table, &invalid) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(invalid.schema_version == 2 && !invalid.fields);
    assert(cui_bridge_table_get_row_style_v1(app, table, &got) == CUI_BRIDGE_OK);
    assert(!memcmp(&got, &style, sizeof got));

    step(app);
    assert(bounds(app, heading).height == 32 && header_font == app->theme.font_size);
    check_background(app, table, heading, bridge_rgba_color(style.header_rgba));
    check_background(app, table, first, bridge_rgba_color(style.body_rgba));
    check_background(app, table, ragged, bridge_rgba_color(style.alternate_rgba));
    check_background(app, table, third, bridge_rgba_color(style.body_rgba));

    const cui_semantic *root_sem = semantic(app, table), *row_sem = semantic(app, ragged);
    const cui_semantic *header_sem = semantic(app, name), *cell_sem = semantic(app, entry);
    assert(root_sem && root_sem->role == CUI_ROLE_TABLE && root_sem->details.row_count == 4 &&
           root_sem->details.column_count == 2);
    assert(row_sem && row_sem->role == CUI_ROLE_ROW && row_sem->details.row_index == 3 &&
           row_sem->details.parent == root_sem->id);
    assert(header_sem && header_sem->role == CUI_ROLE_COLUMNHEADER && header_sem->details.readonly);
    assert(cell_sem && cell_sem->role == CUI_ROLE_CELL && cell_sem->details.parent == row_sem->id &&
           cell_sem->details.column_index == 1 && !cell_sem->details.focusable);
    size_t sem_count;
    (void)cui_semantics(app->ui, &sem_count);
    assert(sem_count == 10); /* The ragged-row fill has no semantic node. */

    check_columns(app, table, heading, name, type, ragged, entry,
                  bridge_rgba_color(style.alternate_rgba));
    check_cell_spans(app, table, heading, name, type, entry);
    check_cell_style(app, table, entry, bridge_rgba_color(style.alternate_rgba));
    check_composed_cells(app, table, heading, name, entry);

    for (cui_bridge_design_size size = CUI_BRIDGE_SIZE_XS; size <= CUI_BRIDGE_SIZE_9XL; ++size) {
        cui_design_metrics metrics;
        assert(cui_design_measure((cui_design_size)size, app->theme.font_size / 16, &metrics));
        assert(cui_bridge_set_design_size(app, table, size) == CUI_BRIDGE_OK);
        step(app);
        assert(bounds(app, heading).height == metrics.control_height &&
               bounds(app, entry).height == metrics.control_height &&
               header_font == metrics.font_size);
        assert(bounds(app, table).width == 400);
    }
    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_9XL + 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    assert(bounds(app, entry).height == 264);
    assert(cui_bridge_set_design_size(app, table, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);

    assert(cui_bridge_node_remove(app, first) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, heading).height == 32);
    check_background(app, table, ragged, bridge_rgba_color(style.body_rgba));
    check_background(app, table, third, bridge_rgba_color(style.alternate_rgba));

    source = empty;
    source.fields = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1;
    assert(cui_bridge_table_set_row_style_v1(app, table, &source) == CUI_BRIDGE_OK);
    step(app);
    check_background(app, table, heading, app->theme.surface); /* Transparent exposes the table. */
    check_background(app, table, ragged, app->theme.surface);
    uint32_t dark = 0;
    while (dark < cui_bridge_theme_preset_count() && !cui_theme_preset_is_dark(dark))
        ++dark;
    assert(cui_bridge_set_theme_preset(app, dark) == CUI_BRIDGE_OK && app->theme.dark);
    step(app);
    check_background(app, table, heading, app->theme.surface);
    assert(cui_bridge_table_set_row_style_v1(app, table, NULL) == CUI_BRIDGE_OK);
    step(app);
    check_background(app, table, heading, app->theme.background);
    assert(cui_bridge_table_set_row_style_v1(app, table, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_set_row_style_v1(app, table, &empty) == CUI_BRIDGE_OK);
    got = empty;
    assert(cui_bridge_table_get_row_style_v1(app, table, &got) == CUI_BRIDGE_EMPTY);
    assert(!memcmp(&got, &empty, sizeof got));
    cui_bridge_event_ex event;
    char text[64];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_table_set_row_style_v1(app, table, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, table) == CUI_BRIDGE_OK);
    step(app);
    assert(!semantic(app, table));
    assert(cui_bridge_table_get_row_style_v1(app, table, &got) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_table_set_row_style_v1(app, table, &style) == CUI_BRIDGE_STALE_HANDLE);
    check_sections(app, root);
    check_live_cells(app, root);
    check_live_cell_choice(app, root, CUI_BRIDGE_SELECT);
    check_live_cell_choice(app, root, CUI_BRIDGE_COMBOBOX);
    check_live_cell_choice(app, root, CUI_BRIDGE_MENU);
    check_live_cell_choice(app, root, CUI_BRIDGE_DROPDOWN_BUTTON);
    check_proportional_grid(app, root);
    cui_bridge_destroy(app);
}
