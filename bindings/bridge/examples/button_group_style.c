/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node group, day, week, summary;
} schedule_view;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *label) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (label)
        require(cui_bridge_set_text(app, node, label));
    return node;
}

static void build(schedule_view *view, bool notification) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    (void)add(app, root, CUI_BRIDGE_LABEL, "heading", "Team schedule");
    cui_bridge_node content = root;
    cui_bridge_node group_parent = root;
    if (notification) {
        cui_bridge_node card =
            add(app, root, CUI_BRIDGE_NOTIFICATION, "notice", "Schedule updated");
        require(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                       "schedule", &content));
        group_parent = add(app, content, CUI_BRIDGE_GROUP_BOX, "range-box", "Schedule range");
        require(cui_bridge_set_open(app, card, 1));
    }
    view->group = add(app, group_parent, CUI_BRIDGE_BUTTON_GROUP, "range", "Schedule range");
    const cui_bridge_button_group_style_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .flags = CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1,
        .variant = CUI_BRIDGE_BUTTON_OUTLINE,
    };
    require(cui_bridge_button_group_set_style_v1(app, view->group, &style));
    require(cui_bridge_set_design_size(app, view->group, CUI_BRIDGE_SIZE_MD));
    require(cui_bridge_set_control_cursor_v1(app, view->group, CUI_BRIDGE_CURSOR_POINTER_V1));
    require(cui_bridge_button_group_configure_v1(app, view->group, 0,
                                                 CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1));
    const cui_bridge_button_group_shell_v1 shell = {
        .struct_size = sizeof shell,
        .schema_version = 1,
        .padding = 8,
        .radius = 10,
        .border_width = 1,
        .segment_width = 132,
        .row_gap = 6,
        .background_rgba = 0xe8edf5ff,
        .border_rgba = 0xc2cdddff,
    };
    require(cui_bridge_button_group_set_shell_v1(app, view->group, &shell));
    cui_bridge_box_shadows_v1 shadow;
    require(cui_bridge_shadow_preset_v1(CUI_SHADOW_SM, 10, 10, 10, 10, sizeof shadow, &shadow));
    require(cui_bridge_set_box_shadows_v1(app, view->group, sizeof shadow, &shadow));

    cui_bridge_button_paint_v1 selected = {
        .struct_size = sizeof selected,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 | CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1,
        .background_rgba = 0x244980ff,
        .foreground_rgba = 0xffffffff,
    };
    require(cui_bridge_button_group_set_paint_v1(app, view->group,
                                                 CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1, &selected));
    view->day = add(app, view->group, CUI_BRIDGE_BUTTON, "day", "Day");
    view->week = add(app, view->group, CUI_BRIDGE_BUTTON, "week", "Week");
    const cui_bridge_button_paint_v1 week_accent = {
        .struct_size = sizeof week_accent,
        .schema_version = 1,
        .fields = CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1,
        .background_rgba = 0x7053a1ff,
    };
    require(cui_bridge_button_set_paint_v1(app, view->week, CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
                                           &week_accent));
    require(cui_bridge_button_group_set_selection_v1(
        app, view->group, CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1, &view->day, 1));
    view->summary = add(app, content, CUI_BRIDGE_LABEL, "summary", "Today: Design review at 10:00");
}

static cui_bridge_status after_frame(void *user) {
    schedule_view *view = user;
    cui_bridge_button_group_notification_v1 event;
    cui_bridge_node selected[2];
    char text[64];
    uint32_t required, count;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_button_group_notification_v1(
                view->app, sizeof event, 0, &event, text, sizeof text, &required, selected, 2,
                &count)) == CUI_BRIDGE_OK) {
        /* The selected range is the only driver of the visible schedule. */
        if (event.change.mode != CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 || count != 1 ||
            event.notification.node.slot != view->group.slot ||
            event.notification.node.generation != view->group.generation)
            continue;
        status = cui_bridge_set_text(view->app, view->summary,
                                     selected[0].slot == view->week.slot
                                         ? "This week: Design review and Friday demo"
                                         : "Today: Design review at 10:00");
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

int main(int argc, char **argv) {
    bool notification = argc > 1 && !strcmp(argv[1], "--notification");
    const int backend_arg = notification ? 2 : 1;
    const char *font = argc == backend_arg + 2 && !strcmp(argv[backend_arg], "--native")
                           ? argv[backend_arg + 1]
                           : NULL;
    if (argc != backend_arg && !font) {
        fprintf(stderr, "Usage: %s [--notification] [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    uint32_t required_versions =
        CUI_BRIDGE_BUTTON_GROUP_SHARED_STYLE_V1 | CUI_BRIDGE_BUTTON_GROUP_SHELL_V1;
    if ((cui_bridge_button_group_versions() & required_versions) != required_versions)
        require(CUI_BRIDGE_BACKEND_UNAVAILABLE);
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
        .title_utf8 = "Team schedule",
        .font_path_utf8 = font,
        .width = font ? 480 : 290,
        .height = 240,
    };
    cui_bridge_status status;
    schedule_view view = {.app = cui_bridge_create(&options, &status)};
    require(status);
    build(&view, notification);
    if (font) {
        status = cui_bridge_run(view.app, after_frame, &view);
    } else {
        if (notification)
            require(cui_bridge_step(view.app, .4f));
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect day, hit;
        require(cui_bridge_node_bounds(view.app, view.day, &day));
        require(cui_bridge_node_bounds(view.app, view.week, &hit));
        if (hit.y <= day.y) {
            cui_bridge_destroy(view.app);
            require(CUI_BRIDGE_INVALID_STATE);
        }
        float x = hit.x + hit.width / 2, y = hit.y + hit.height / 2;
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_DOWN, x, y));
        require(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_UP, x, y));
        require(cui_bridge_step(view.app, .016f));
        require(after_frame(&view));
        char text[64];
        uint32_t required;
        status = cui_bridge_get_text(view.app, view.summary, text, sizeof text, &required);
        if (status == CUI_BRIDGE_OK && strcmp(text, "This week: Design review and Friday demo"))
            status = CUI_BRIDGE_INVALID_STATE;
    }
    if (status != CUI_BRIDGE_CLOSED) {
        cui_bridge_destroy(view.app);
        require(status);
    }
    return EXIT_SUCCESS;
}
