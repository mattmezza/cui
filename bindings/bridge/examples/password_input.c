/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node field, message;
} password_demo;

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_status handle_submit(password_demo *demo) {
    char password[4097];
    uint32_t required = 0;
    cui_bridge_status status = cui_bridge_input_copy_password_v1(demo->app, demo->field, password,
                                                                 sizeof password, &required);
    if (status != CUI_BRIDGE_OK)
        return status;

    /* A real app hands the value to its authentication code here. */
    volatile char *bytes = password;
    for (uint32_t i = 0; i < required; ++i)
        bytes[i] = 0;
    if (required == 1)
        return cui_bridge_set_text(demo->app, demo->message, "Enter a password first.");
    status = cui_bridge_set_text(demo->app, demo->field, "");
    if (status == CUI_BRIDGE_OK)
        status = cui_bridge_set_text(demo->app, demo->message, "Received and cleared.");
    return status;
}

static cui_bridge_status drain(void *user) {
    password_demo *demo = user;
    for (;;) {
        cui_bridge_notification_v1 notice;
        char text[1];
        uint32_t required = 0;
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            demo->app, sizeof notice, CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1, &notice, text, sizeof text,
            &required);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT &&
            notice.node.slot == demo->field.slot &&
            notice.node.generation == demo->field.generation) {
            status = handle_submit(demo);
            if (status != CUI_BRIDGE_OK)
                return status;
        }
    }
}

int main(int argc, char **argv) {
    const int native = argc > 1;
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend =
                                      native ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                  .width = 440,
                                  .height = 170,
                                  .title_utf8 = "Password entry",
                                  .font_path_utf8 = native ? argv[1] : NULL};
    cui_bridge_status status;
    password_demo demo = {.app = cui_bridge_create(&options, &status)};
    check(status);
    cui_bridge_node root, title;
    check(cui_bridge_node_create(demo.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root));
    check(cui_bridge_node_create(demo.app, root, CUI_BRIDGE_LABEL, "title", &title));
    check(cui_bridge_set_text(demo.app, title, "Password entry"));
    check(cui_bridge_node_create(demo.app, root, CUI_BRIDGE_INPUT_GROUP, "Password", &demo.field));
    check(cui_bridge_input_enable_password_v1(demo.app, demo.field,
                                              CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1));
    check(cui_bridge_set_detail_text(demo.app, demo.field, "Enter password"));
    check(cui_bridge_input_set_submit_notifications_v1(demo.app, demo.field, 1));
    check(cui_bridge_node_create(demo.app, root, CUI_BRIDGE_LABEL, "message", &demo.message));
    check(cui_bridge_set_text(demo.app, demo.message, "Press Enter to submit."));

    if (native) {
        check(cui_bridge_run(demo.app, drain, &demo));
    } else {
        check(cui_bridge_step(demo.app, 0));
        cui_bridge_rect field;
        check(cui_bridge_node_bounds(demo.app, demo.field, &field));
        check(cui_bridge_queue_pointer(demo.app, CUI_BRIDGE_POINTER_DOWN, field.x + 10,
                                       field.y + 10));
        check(
            cui_bridge_queue_pointer(demo.app, CUI_BRIDGE_POINTER_UP, field.x + 10, field.y + 10));
        check(cui_bridge_queue_text(demo.app, "test value"));
        check(cui_bridge_queue_key(demo.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        check(cui_bridge_step(demo.app, 0));
        check(drain(&demo));
        char message[64], empty[1];
        uint32_t required;
        check(cui_bridge_get_text(demo.app, demo.message, message, sizeof message, &required));
        check(cui_bridge_input_copy_password_v1(demo.app, demo.field, empty, sizeof empty,
                                                &required));
        puts(message);
        if (empty[0] || strcmp(message, "Received and cleared."))
            status = CUI_BRIDGE_CORE_ERROR;
    }
    cui_bridge_destroy(demo.app);
    return status == CUI_BRIDGE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
