/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node trigger, dialog, feedback, summaries;
    bool saved, summaries_enabled;
} settings;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static cui_bridge_status after_step(void *user) {
    settings *s = user;
    cui_bridge_event_ex event;
    char text[1];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event_ex(s->app, &event, text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == s->trigger.slot)
            require(cui_bridge_set_open(s->app, s->dialog, 1));
        if (event.type == CUI_BRIDGE_EVENT_CLOSE && event.node.slot == s->dialog.slot) {
            s->saved = event.value == CUI_BRIDGE_SURFACE_ACCEPTED;
            if (s->saved) {
                uint32_t enabled;
                require(cui_bridge_get_checked(s->app, s->summaries, &enabled));
                s->summaries_enabled = enabled != 0;
            } else {
                require(cui_bridge_set_checked(s->app, s->summaries, s->summaries_enabled));
            }
            const char *label = s->saved ? (s->summaries_enabled ? "Email summaries enabled"
                                                                 : "Email summaries disabled")
                                         : "Changes discarded";
            require(cui_bridge_set_text(s->app, s->feedback, label));
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(settings *s, cui_bridge_node node) {
    cui_bridge_rect box;
    require(cui_bridge_node_bounds(s->app, node, &box));
    float x = box.x + box.width * .5f, y = box.y + box.height * .5f;
    require(cui_bridge_queue_pointer(s->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(s->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(s->app, .016f));
    require(after_step(s));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Workspace settings",
                                        .font_path_utf8 = font,
                                        .width = 640,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    require(cui_bridge_set_root_padding(app, root, 24));
    settings s = {.app = app};
    s.trigger = add(app, root, CUI_BRIDGE_BUTTON, "settings", "Edit preferences");
    s.feedback = add(app, root, CUI_BRIDGE_LABEL, "feedback", "Choose your workspace preferences");
    s.dialog = add(app, root, CUI_BRIDGE_DIALOG, "dialog", "Workspace preferences");
    require(cui_bridge_set_detail_text(app, s.dialog, "Review your changes before saving."));
    const cui_bridge_dialog_config_v1 placement = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
                                                   .width = 380};
    require(cui_bridge_dialog_configure_v1(app, s.dialog, sizeof placement, &placement));

    const cui_bridge_dialog_style_v1 paint = {
        .panel_fields = CUI_BRIDGE_DIALOG_PANEL_BACKGROUND_V1 | CUI_BRIDGE_DIALOG_PANEL_BORDER_V1 |
                        CUI_BRIDGE_DIALOG_PANEL_RADIUS_V1 | CUI_BRIDGE_DIALOG_PANEL_PADDING_V1,
        .background_rgba = 0xf4f7ffff,
        .border_rgba = 0x91a4c6ff,
        .radius = 20,
        .padding = 24,
        .slots = {
            [CUI_BRIDGE_DIALOG_TITLE_V1 - 1] = {.fields = CUI_BRIDGE_DIALOG_SLOT_FOREGROUND_V1 |
                                                          CUI_BRIDGE_DIALOG_SLOT_FONT_SIZE_V1,
                                                .foreground_rgba = 0x173659ff,
                                                .font_size = 21},
            [CUI_BRIDGE_DIALOG_FOOTER_V1 - 1] = {.fields = CUI_BRIDGE_DIALOG_SLOT_GAP_V1,
                                                 .gap = 12}}};
    require(cui_bridge_dialog_set_style_v1(app, s.dialog, sizeof paint, &paint));

    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .top_left = 20,
                                        .top_right = 20,
                                        .bottom_left = 20,
                                        .bottom_right = 20};
    require(cui_bridge_box_shadow_from_css_v1(0, 16, 36, -4, 0x17274480, 0, sizeof shadow.layers[0],
                                              &shadow.layers[0]));
    const cui_bridge_shadow_target_v1 popup = {sizeof popup, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    require(cui_bridge_set_target_box_shadows_v1(app, s.dialog, sizeof popup, &popup, sizeof shadow,
                                                 &shadow));

    cui_bridge_node body;
    require(
        cui_bridge_dialog_slot_create_v1(app, s.dialog, CUI_BRIDGE_DIALOG_BODY_V1, "body", &body));
    s.summaries = add(app, body, CUI_BRIDGE_CHECKBOX, "summaries", "Email activity summaries");
    cui_bridge_node footer;
    require(cui_bridge_dialog_slot_create_v1(app, s.dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer",
                                             &footer));
    cui_bridge_node cancel = add(app, footer, CUI_BRIDGE_BUTTON, "cancel", "Cancel");
    cui_bridge_node save = add(app, footer, CUI_BRIDGE_BUTTON, "save", "Save changes");
    require(cui_bridge_dialog_set_action_v1(app, cancel, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1));
    require(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1));
    if (font) {
        status = cui_bridge_run(app, after_step, &s);
    } else {
        require(cui_bridge_step(app, .016f));
        click(&s, s.trigger);
        require(cui_bridge_step(app, .016f));
        click(&s, s.summaries);
        click(&s, cancel);
        uint32_t enabled;
        require(cui_bridge_get_checked(app, s.summaries, &enabled));
        if (enabled)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&s, s.trigger);
        require(cui_bridge_step(app, .016f));
        click(&s, s.summaries);
        click(&s, save);
        status = s.saved && s.summaries_enabled ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
