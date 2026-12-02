/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node trigger, sheet, setting, reset, apply, discard, feedback, prompt;
    cui_bridge_node refresh, footer;
    uint32_t compact, refreshes;
    bool saved, needs_decision;
} workspace;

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
    workspace *w = user;
    cui_bridge_collection_notification_v1 record;
    char text[1];
    uint32_t required, selected;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                w->app, sizeof record, CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2, &record, text,
                sizeof text, &required, NULL, 0, &selected, NULL)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (event->payload_kind == CUI_BRIDGE_PAYLOAD_SHEET_DISMISS &&
            event->node.slot == w->sheet.slot) {
            uint32_t draft;
            require(cui_bridge_get_checked(w->app, w->setting, &draft));
            if (draft == w->compact) {
                require(cui_bridge_sheet_close_v1(w->app, w->sheet,
                                                  event->payload.sheet_dismiss.result));
            } else {
                w->needs_decision = true;
                require(cui_bridge_set_text(w->app, w->prompt, "Apply or discard your changes."));
            }
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   event->node.slot == w->refresh.slot) {
            w->refreshes++;
            require(cui_bridge_set_text(w->app, w->feedback, "Activity refreshed"));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   event->node.slot == w->trigger.slot) {
            w->saved = w->needs_decision = false;
            require(
                cui_bridge_set_text(w->app, w->prompt, "Choose how the workspace is displayed."));
            require(cui_bridge_set_checked(w->app, w->setting, w->compact));
            require(cui_bridge_set_disabled(w->app, w->footer, 1));
            require(cui_bridge_set_open(w->app, w->sheet, 1));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_CHANGE &&
                   event->node.slot == w->setting.slot) {
            uint32_t draft;
            require(cui_bridge_get_checked(w->app, w->setting, &draft));
            require(cui_bridge_set_disabled(w->app, w->footer, draft == w->compact));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event->node.slot == w->reset.slot) {
            w->needs_decision = false;
            require(cui_bridge_set_checked(w->app, w->setting, w->compact));
            require(cui_bridge_set_disabled(w->app, w->footer, 1));
            require(cui_bridge_set_text(w->app, w->prompt, "Restored the current preference."));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event->node.slot == w->apply.slot) {
            require(cui_bridge_get_checked(w->app, w->setting, &w->compact));
            w->saved = true;
            require(cui_bridge_sheet_close_v1(w->app, w->sheet, CUI_BRIDGE_SURFACE_ACCEPTED));
        } else if (event->kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
                   event->node.slot == w->discard.slot) {
            require(cui_bridge_set_checked(w->app, w->setting, w->compact));
            require(cui_bridge_sheet_close_v1(w->app, w->sheet, CUI_BRIDGE_SURFACE_CANCELLED));
        } else if (event->legacy.type == CUI_BRIDGE_EVENT_CLOSE &&
                   event->node.slot == w->sheet.slot) {
            require(cui_bridge_set_text(w->app, w->feedback,
                                        w->compact ? "Compact view enabled" : "Comfortable view"));
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(workspace *w, cui_bridge_node node) {
    cui_bridge_rect box;
    require(cui_bridge_node_bounds(w->app, node, &box));
    float x = box.x + box.width * .5f, y = box.y + box.height * .5f;
    require(cui_bridge_queue_pointer(w->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(w->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(w->app, .016f));
    require(after_step(w));
}

int main(int argc, char **argv) {

    const char *font = NULL;
    bool trap_focus = argc > 1 && !strcmp(argv[1], "--trap-focus");
    int first = trap_focus ? 2 : 1;
    if (argc == first + 2 && !strcmp(argv[first], "--native"))
        font = argv[first + 1];
    else if (argc != first) {
        fprintf(stderr, "Usage: %s [--trap-focus] [--native FONT_PATH]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Workspace appearance",
                                        .font_path_utf8 = font,
                                        .width = 720,
                                        .height = 460};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(status);
    if (!(cui_bridge_collection_notification_payloads_v2() &
          CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2)) {
        cui_bridge_destroy(app);
        return EXIT_FAILURE;
    }
    workspace w = {.app = app};
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "root", NULL);
    require(cui_bridge_set_root_padding(app, root, 24));
    add(app, root, CUI_BRIDGE_LABEL, "title", "Activity workspace");
    w.feedback = add(app, root, CUI_BRIDGE_LABEL, "feedback", "Comfortable view");
    w.trigger = add(app, root, CUI_BRIDGE_BUTTON, "appearance", "Appearance");
    if (trap_focus)
        w.refresh = add(app, root, CUI_BRIDGE_BUTTON, "refresh", "Refresh activity");
    w.sheet = add(app, root, CUI_BRIDGE_SHEET, "drawer", "View preferences");
    const cui_bridge_sheet_config_v1 drawer = {
        .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
        .flags = CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1 |
                 (trap_focus ? CUI_BRIDGE_SHEET_TRAP_FOCUS_V1 : 0),
        .thickness = 300,
        .animation_seconds = .2f};
    require(cui_bridge_sheet_configure_v1(app, w.sheet, sizeof drawer, &drawer));
    const cui_bridge_sheet_insets_v1 insets = {.top = 48, .right = 12, .bottom = 12};
    require(cui_bridge_sheet_set_insets_v1(app, w.sheet, sizeof insets, &insets));
    const cui_bridge_sheet_style_v1 style = {
        .fields = CUI_BRIDGE_SHEET_BACKGROUND_V1 | CUI_BRIDGE_SHEET_FOREGROUND_V1 |
                  CUI_BRIDGE_SHEET_BORDER_V1 | CUI_BRIDGE_SHEET_RADIUS_V1 |
                  CUI_BRIDGE_SHEET_PADDING_V1 | CUI_BRIDGE_SHEET_GAP_V1 |
                  CUI_BRIDGE_SHEET_BACKDROP_V1,
        .background_rgba = 0xe9f0ffff,
        .foreground_rgba = 0x142f52ff,
        .border_rgba = 0x7994bcff,
        .radius = 18,
        .padding = 24,
        .gap = 14,
        .backdrop_rgba = 0x101b4678};
    require(cui_bridge_sheet_set_style_v1(app, w.sheet, sizeof style, &style));
    cui_bridge_box_shadows_v1 shadow = {.struct_size = sizeof shadow,
                                        .schema_version = 1,
                                        .count = 1,
                                        .top_left = 18,
                                        .top_right = 18,
                                        .bottom_left = 18,
                                        .bottom_right = 18};
    require(cui_bridge_box_shadow_from_css_v1(-6, 4, 32, -2, 0x17274480, 0, sizeof shadow.layers[0],
                                              &shadow.layers[0]));
    const cui_bridge_shadow_target_v1 panel = {sizeof panel, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    require(cui_bridge_set_target_box_shadows_v1(app, w.sheet, sizeof panel, &panel, sizeof shadow,
                                                 &shadow));
    w.prompt = add(app, w.sheet, CUI_BRIDGE_LABEL, "prompt", NULL);
    w.setting = add(app, w.sheet, CUI_BRIDGE_CHECKBOX, "compact", "Use compact view");
    cui_bridge_node header;
    require(cui_bridge_sheet_header_create_v1(app, w.sheet, "heading", &header));
    add(app, header, CUI_BRIDGE_LABEL, "section", "Appearance");
    w.reset = add(app, header, CUI_BRIDGE_BUTTON, "reset", "Reset");
    require(cui_bridge_sheet_footer_create_v1(app, w.sheet, "actions", &w.footer));
    w.apply = add(app, w.footer, CUI_BRIDGE_BUTTON, "apply", "Apply changes");
    w.discard = add(app, w.footer, CUI_BRIDGE_BUTTON, "discard", "Discard");

    if (font) {
        require(cui_bridge_run(app, after_step, &w));
    } else {
        require(cui_bridge_step(app, .016f));
        click(&w, w.trigger);
        require(cui_bridge_step(app, .25f));
        if (trap_focus) {
            click(&w, w.refresh);
            uint32_t open;
            require(cui_bridge_get_open(app, w.sheet, &open));
            if (!open || w.refreshes != 1) {
                cui_bridge_destroy(app);
                return EXIT_FAILURE;
            }
        }
        click(&w, w.setting);
        require(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0));
        require(cui_bridge_step(app, .016f));
        require(after_step(&w));
        uint32_t open;
        require(cui_bridge_get_open(app, w.sheet, &open));
        if (!open || !w.needs_decision) {
            cui_bridge_destroy(app);
            return EXIT_FAILURE;
        }
        click(&w, w.discard);
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_step(app, .25f));
        require(after_step(&w));
        require(cui_bridge_get_open(app, w.sheet, &open));
        if (open || w.compact) {
            cui_bridge_destroy(app);
            return EXIT_FAILURE;
        }

        click(&w, w.trigger);
        require(cui_bridge_step(app, .25f));
        click(&w, w.setting);
        click(&w, w.reset);
        uint32_t draft;
        require(cui_bridge_get_checked(app, w.setting, &draft));
        click(&w, w.apply);
        require(cui_bridge_get_open(app, w.sheet, &open));
        if (draft != w.compact || w.saved || !open) {
            fputs("Reset should restore the saved draft and disable Apply.\n", stderr);
            cui_bridge_destroy(app);
            return EXIT_FAILURE;
        }
        click(&w, w.setting);
        /* Submit the enabled Footer before routing a new click to it. */
        require(cui_bridge_step(app, .016f));
        click(&w, w.apply);
        require(cui_bridge_step(app, .016f));
        require(cui_bridge_step(app, .25f));
        require(after_step(&w));
        require(cui_bridge_get_open(app, w.sheet, &open));
        if (!w.saved || !w.compact || open) {
            cui_bridge_destroy(app);
            return EXIT_FAILURE;
        }
    }
    cui_bridge_destroy(app);
    return EXIT_SUCCESS;
}
