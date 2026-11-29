/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct {
    cui_bridge_design_size size;
    const char *label;
} sizes[] = {{CUI_BRIDGE_SIZE_XS, "Text size: xs"},
             {CUI_BRIDGE_SIZE_BASE, "Text size: base"},
             {CUI_BRIDGE_SIZE_LG, "Text size: lg"},
             {CUI_BRIDGE_SIZE_2XL, "Text size: 2xl"}};

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node size_button, form, email, alerts, apply, status;
    size_t size_index;
    bool applied;
} preferences;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static cui_bridge_status apply_size(preferences *view) {
    const cui_bridge_design_size size = sizes[view->size_index].size;
    const cui_bridge_node nodes[] = {view->form, view->email, view->alerts, view->apply};
    for (size_t i = 0; i < sizeof nodes / sizeof *nodes; i++) {
        cui_bridge_status status = cui_bridge_set_design_size(view->app, nodes[i], size);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return cui_bridge_set_text(view->app, view->size_button, sizes[view->size_index].label);
}

static void build_preferences(preferences *view) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_COLUMN, "heading", NULL);
    require(cui_bridge_set_text_defaults_v1(app, heading, 24, 0, 0));
    (void)child(app, heading, CUI_BRIDGE_LABEL, "title", "Notification preferences");
    view->size_button = child(app, root, CUI_BRIDGE_BUTTON, "size", NULL);
    view->form = child(app, root, CUI_BRIDGE_FORM, "preferences", "Notification preferences");
    cui_bridge_node row = child(app, view->form, CUI_BRIDGE_ITEM, "email-row", "Email address");
    view->email = child(app, row, CUI_BRIDGE_INPUT, "email", "alex@example.org");
    require(cui_bridge_input_set_placeholder_v1(app, view->email, "name@example.org"));
    row = child(app, view->form, CUI_BRIDGE_ITEM, "digest-row", "Weekly digest");
    view->alerts = child(app, row, CUI_BRIDGE_SWITCH, "digest", "Send by email");
    require(cui_bridge_set_checked(app, view->alerts, 1));
    view->apply = child(app, root, CUI_BRIDGE_BUTTON, "apply", "Apply preferences");
    view->status = child(app, root, CUI_BRIDGE_LABEL, "status", "");
    require(apply_size(view));
}

static cui_bridge_status after_frame(void *user) {
    preferences *view = user;
    cui_bridge_event_ex event;
    char text[4097];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event_ex(view->app, &event, text, sizeof text, &required)) ==
           CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        if (event.node.slot == view->size_button.slot) {
            view->size_index = (view->size_index + 1) % (sizeof sizes / sizeof *sizes);
            status = apply_size(view);
        } else if (event.node.slot == view->apply.slot) {
            view->applied = true;
            status = cui_bridge_set_text(view->app, view->status, "Preferences applied");
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static void click(preferences *view, cui_bridge_node node) {
    cui_bridge_rect box;
    require(cui_bridge_node_bounds(view->app, node, &box));
    float x = box.x + box.width / 2, y = box.y + box.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_frame(view));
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
                                        .title_utf8 = "Notification preferences",
                                        .font_path_utf8 = font,
                                        .width = 560,
                                        .height = 420};
    cui_bridge_status status;
    preferences view = {.app = cui_bridge_create(&options, &status), .size_index = 1};
    require(status);
    build_preferences(&view);
    if (font)
        status = cui_bridge_run(view.app, after_frame, &view);
    else {
        require(cui_bridge_step(view.app, .016f));
        click(&view, view.size_button);
        require(cui_bridge_step(view.app, .016f));
        cui_bridge_rect field;
        require(cui_bridge_node_bounds(view.app, view.email, &field));
        click(&view, view.apply);
        char email[64];
        uint32_t required;
        require(cui_bridge_get_text(view.app, view.email, email, sizeof email, &required));
        if (field.height != 40 || !view.applied || strcmp(email, "alex@example.org"))
            status = CUI_BRIDGE_INVALID_STATE;
    }
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
