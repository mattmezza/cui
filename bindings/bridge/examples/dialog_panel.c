/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node trigger, dialog, feedback, summaries, draft_notice;
    cui_bridge_node discard_dialog, discard_changes;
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

static bool same_node(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static cui_bridge_status after_step(void *user) {
    settings *s = user;
    cui_bridge_collection_notification_v1 record;
    const uint64_t mask =
        CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2 | CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1;
    char text[1];
    uint32_t text_size, selected_count;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                s->app, sizeof record, mask, &record, text, sizeof text, &text_size, NULL, 0,
                &selected_count, NULL)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same_node(event->node, s->trigger)) {
            require(cui_bridge_set_text(s->app, s->draft_notice, "Draft"));
            require(cui_bridge_set_open(s->app, s->dialog, 1));
        }
        if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
            same_node(event->node, s->discard_changes)) {
            /* Closing the inspector also retires its confirmation dialog. */
            require(cui_bridge_dialog_close_v1(s->app, s->dialog, CUI_BRIDGE_SURFACE_CANCELLED));
        }
        if (!same_node(event->node, s->dialog))
            continue;
        if (event->kind == CUI_BRIDGE_NOTIFY_REQUEST &&
            event->payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS) {
            const cui_bridge_dialog_close_notice_v1 request = event->payload.dialog_dismiss;
            uint32_t enabled;
            require(cui_bridge_get_checked(s->app, s->summaries, &enabled));
            bool dirty = (enabled != 0) != s->summaries_enabled;
            bool explicit_action = request.cause == CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1 ||
                                   request.cause == CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1;
            if (dirty && request.cause == CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1)
                require(cui_bridge_set_open(s->app, s->discard_dialog, 1));
            else if (dirty && !explicit_action)
                require(cui_bridge_set_text(s->app, s->draft_notice, "Unsaved changes"));
            else
                require(cui_bridge_dialog_close_v1(s->app, s->dialog, request.result));
        }
        if (event->kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
            event->payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE) {
            s->saved = event->payload.dialog_close.result == CUI_BRIDGE_SURFACE_ACCEPTED;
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

static void advance(settings *s) {
    require(cui_bridge_step(s->app, .016f));
    require(after_step(s));
}

static void click(settings *s, cui_bridge_node node) {
    cui_bridge_rect box;
    require(cui_bridge_node_bounds(s->app, node, &box));
    float x = box.x + box.width * .5f, y = box.y + box.height * .5f;
    require(cui_bridge_queue_pointer(s->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(s->app, CUI_BRIDGE_POINTER_UP, x, y));
    advance(s);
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
    const cui_bridge_dialog_config_v1 placement = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1 |
                                                            CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1,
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
    require(cui_bridge_dialog_set_backdrop_v1(app, s.dialog, 1, 0x10203480));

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
    cui_bridge_node preferences = add(app, body, CUI_BRIDGE_COLUMN, "preferences", NULL);
    cui_bridge_node help = add(app, body, CUI_BRIDGE_COLUMN, "help", NULL);
    s.summaries =
        add(app, preferences, CUI_BRIDGE_CHECKBOX, "summaries", "Email activity summaries");
    cui_bridge_node hint = add(app, help, CUI_BRIDGE_LABEL, "explanation",
                               "Get a weekly digest of workspace changes.");
    const cui_bridge_label_layout_v1 hint_layout = {.struct_size = sizeof hint_layout,
                                                    .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1,
                                                    .width = -1};
    require(cui_bridge_label_configure_layout_v1(app, hint, &hint_layout));
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = preferences, .minimum = 180, .grow = 1},
        {.pane = help, .minimum = 116},
    };
    require(cui_bridge_set_gap(app, body, 12));
    require(cui_bridge_set_responsive_panes_v1(app, body, panes, 2));
    s.discard_dialog =
        add(app, preferences, CUI_BRIDGE_DIALOG, "confirm-discard", "Discard changes?");
    require(cui_bridge_set_detail_text(app, s.discard_dialog,
                                       "The workspace keeps its previously saved preferences."));
    const cui_bridge_dialog_config_v1 confirmation = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1,
        .width = 320,
    };
    require(
        cui_bridge_dialog_configure_v1(app, s.discard_dialog, sizeof confirmation, &confirmation));
    cui_bridge_node confirm_footer;
    require(cui_bridge_dialog_slot_create_v1(app, s.discard_dialog, CUI_BRIDGE_DIALOG_FOOTER_V1,
                                             "confirm-footer", &confirm_footer));
    cui_bridge_node back = add(app, confirm_footer, CUI_BRIDGE_BUTTON, "back", "Keep editing");
    require(cui_bridge_dialog_set_action_v1(app, back, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1));
    s.discard_changes =
        add(app, confirm_footer, CUI_BRIDGE_BUTTON, "discard-changes", "Discard changes");
    cui_bridge_node footer;
    require(cui_bridge_dialog_slot_create_v1(app, s.dialog, CUI_BRIDGE_DIALOG_FOOTER_V1, "footer",
                                             &footer));
    s.draft_notice = add(app, footer, CUI_BRIDGE_LABEL, "draft", "Draft");
    cui_bridge_node actions = add(app, footer, CUI_BRIDGE_BUTTON_GROUP, "actions", "Draft actions");
    const cui_bridge_button_group_shell_v1 shell = {
        .struct_size = sizeof shell, .schema_version = 1, .segment_width = 116, .row_gap = 6};
    require(cui_bridge_button_group_set_shell_v1(app, actions, &shell));
    cui_bridge_node cancel = add(app, actions, CUI_BRIDGE_BUTTON, "cancel", "Discard");
    cui_bridge_node save = add(app, actions, CUI_BRIDGE_BUTTON, "save", "Save changes");
    require(cui_bridge_dialog_set_action_v1(app, cancel, CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1));
    require(cui_bridge_dialog_set_action_v1(app, save, CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1));
    if (font) {
        status = cui_bridge_run(app, after_step, &s);
    } else {
        advance(&s);
        click(&s, s.trigger);
        advance(&s);
        click(&s, s.summaries);
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        advance(&s);
        advance(&s);
        uint32_t open, enabled;
        require(cui_bridge_get_open(app, s.dialog, &open));
        require(cui_bridge_get_checked(app, s.summaries, &enabled));
        if (!open || !enabled)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&s, cancel);
        advance(&s);
        require(cui_bridge_get_open(app, s.discard_dialog, &open));
        if (!open)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&s, s.discard_changes);
        advance(&s);
        require(cui_bridge_get_open(app, s.discard_dialog, &open));
        require(cui_bridge_get_checked(app, s.summaries, &enabled));
        if (open || enabled)
            require(CUI_BRIDGE_INVALID_STATE);
        click(&s, s.trigger);
        advance(&s);
        click(&s, s.summaries);
        click(&s, save);
        advance(&s);
        status = s.saved && s.summaries_enabled ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
