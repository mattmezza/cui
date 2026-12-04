/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node picker, preview;
    uint32_t applied;
} appearance;

static cui_bridge_status after_frame(void *user) {
    appearance *view = user;
    uint32_t mask = CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1;
    cui_bridge_notification_v1 event;
    char text[16];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(view->app, sizeof event, mask, &event,
                                                           text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.node.slot != view->picker.slot ||
            event.node.generation != view->picker.generation)
            continue;
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_RGBA) {
            char label[40];
            snprintf(label, sizeof label, "Preview accent #%.8" PRIX32, event.payload.color_rgba);
            status = cui_bridge_set_text(view->app, view->preview, label);
            if (status != CUI_BRIDGE_OK)
                return status;
        } else if (event.payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP &&
                   event.kind == CUI_BRIDGE_NOTIFY_COMMIT) {
            view->applied = event.payload.color_picker_popup.rgba;
            printf("Confirmed #%.8" PRIX32 "\n", view->applied);
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static bool simulate_confirmation(appearance *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_rect trigger;
    if (cui_bridge_step(app, .016f) != CUI_BRIDGE_OK ||
        cui_bridge_node_bounds(app, view->picker, &trigger) != CUI_BRIDGE_OK)
        return false;
    float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
    return cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK &&
           cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK &&
           cui_bridge_step(app, .016f) == CUI_BRIDGE_OK &&
           cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK &&
           cui_bridge_queue_text(app, "#9E63F680") == CUI_BRIDGE_OK &&
           cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
               CUI_BRIDGE_OK &&
           cui_bridge_step(app, .016f) == CUI_BRIDGE_OK && after_frame(view) == CUI_BRIDGE_OK &&
           view->applied == UINT32_C(0x9e63f680);
}

#define CHECK(expression)                                                                          \
    do {                                                                                           \
        if (!(expression)) {                                                                       \
            fprintf(stderr, "ColorPicker example failed at line %d\n", __LINE__);                  \
            goto failed;                                                                           \
        }                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    bool notification = false, data_table = false;
    const char *font = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!notification && !data_table && !strcmp(argv[i], "--notification"))
            notification = true;
        else if (!notification && !data_table && !strcmp(argv[i], "--datatable"))
            data_table = true;
        else if (!font && argv[i][0] != '-')
            font = argv[i];
        else {
            fprintf(stderr, "Usage: %s [--notification|--datatable] [font.ttf]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend =
                                      font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                  .width = 440,
                                  .height = 360,
                                  .title_utf8 = "Appearance preferences",
                                  .font_path_utf8 = font};
    cui_bridge_status status;
    appearance view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "appearance",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(
              view.app, root, notification || data_table ? CUI_BRIDGE_LABEL : CUI_BRIDGE_TEXT_VIEW,
              "preview", &view.preview) == CUI_BRIDGE_OK);
    if (!notification && !data_table)
        CHECK(cui_bridge_set_visual_size(view.app, view.preview, -1, -1) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.preview, "Preview accent #228866FF") == CUI_BRIDGE_OK);
    cui_bridge_node picker_parent = root, card = {0}, table = {0};
    const uint32_t rows[] = {101, 202};
    if (notification) {
        CHECK(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_COLOR_PICKER));
        CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_NOTIFICATION, "accent-notice",
                                     &card) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_text(view.app, card, "Choose an accent for this workspace") ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_notification_slot_create_v1(
                  view.app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, "appearance-actions",
                  &picker_parent) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_open(view.app, card, 1) == CUI_BRIDGE_OK);
    } else if (data_table) {
        const char *headers[] = {"Workspace", "Accent"};
        const char *cells[] = {"Design", "Green", "Operations", "Use workspace default"};
        const cui_bridge_data_table_column_layout_v1 columns[] = {{140, 140, 140, 0},
                                                                  {248, 248, 248, 0}};
        CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_DATA_TABLE, "Workspace accents",
                                     &table) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_set_visual_size(view.app, table, 388, 108) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_data_table_set_keyed(view.app, table, headers, 2, cells, rows, 2) ==
              CUI_BRIDGE_OK);
        CHECK(cui_bridge_data_table_configure_columns_v1(view.app, table, columns, 2,
                                                         sizeof *columns) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_data_table_cell_live_content_create_v1(view.app, table, rows[0], 1,
                                                                "Design accent controls",
                                                                &picker_parent) == CUI_BRIDGE_OK);
    }
    CHECK(cui_bridge_node_create(view.app, picker_parent, CUI_BRIDGE_COLOR_PICKER, "accent",
                                 &view.picker) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.picker, "Accent color") == CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_color_rgba(view.app, view.picker, UINT32_C(0x228866ff)) == CUI_BRIDGE_OK);
    const cui_bridge_color_picker_popup_config_v1 popup = {
        .struct_size = sizeof popup,
        .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1 | CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
        .palette_count = 3,
        .palette_rgba = {UINT32_C(0x228866ff), UINT32_C(0x9e63f680), UINT32_C(0xd45b25ff)}};
    CHECK(cui_bridge_color_picker_set_popup_v1(view.app, view.picker, &popup) == CUI_BRIDGE_OK);
    if (font) {
        status = cui_bridge_run(view.app, after_frame, &view);
        CHECK(status == CUI_BRIDGE_OK || status == CUI_BRIDGE_CLOSED);
    } else {
        if (notification) {
            CHECK(cui_bridge_step(view.app, .4f) == CUI_BRIDGE_OK);
            CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        }
        CHECK(simulate_confirmation(&view));
        if (notification) {
            uint32_t card_open;
            CHECK(cui_bridge_get_open(view.app, card, &card_open) == CUI_BRIDGE_OK && card_open);
        } else if (data_table) {
            cui_bridge_node owner;
            uint32_t row, column, sort, direction;
            CHECK(cui_bridge_data_table_cell_control_address_v1(view.app, view.picker, &owner, &row,
                                                                &column) == CUI_BRIDGE_OK);
            CHECK(owner.slot == table.slot && owner.generation == table.generation &&
                  row == rows[0] && column == 1);
            CHECK(cui_bridge_data_table_get_state(view.app, table, &row, &column, &sort,
                                                  &direction) == CUI_BRIDGE_OK);
            CHECK(!row && !column);
        }
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;
failed:
    cui_bridge_destroy(view.app);
    return EXIT_FAILURE;
}
