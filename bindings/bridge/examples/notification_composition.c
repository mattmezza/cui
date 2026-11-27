/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <stdio.h>
#include <stdlib.h>

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "CUI: %s\n", cui_bridge_status_message(status));
        exit(1);
    }
}

static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *key, const char *text) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        check(cui_bridge_set_text(app, node, text));
    return node;
}

static void press(cui_bridge_app *app, cui_bridge_node button) {
    cui_bridge_rect rect;
    check(cui_bridge_node_bounds(app, button, &rect));
    if (rect.width <= 0 || rect.height <= 0)
        exit(1);
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(app, .016f));
}

int main(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 320,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    check(status);

    cui_bridge_node root = child(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node heading = child(app, root, CUI_BRIDGE_LABEL, "heading", "Reports workspace");
    cui_bridge_node card = child(app, root, CUI_BRIDGE_NOTIFICATION, "report", "Report ready");
    check(cui_bridge_set_detail_text(app, card, "Review this draft or archive it for later."));

    cui_bridge_node body, actions;
    check(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_BODY_V1,
                                                 "report-content", &body));
    check(cui_bridge_notification_slot_create_v1(app, card, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1,
                                                 "report-actions", &actions));
    (void)child(app, body, CUI_BRIDGE_LABEL, "visibility", "Visibility: private");
    (void)child(app, body, CUI_BRIDGE_CHECKBOX, "pin", "Pin this draft");
    check(cui_bridge_set_gap(app, actions, 6));
    cui_bridge_node review = child(app, actions, CUI_BRIDGE_BUTTON, "review", "Review");
    check(cui_bridge_set_button_variant(app, review, CUI_BRIDGE_BUTTON_PRIMARY));
    cui_bridge_node archive = child(app, actions, CUI_BRIDGE_BUTTON, "archive", "Archive");
    check(cui_bridge_set_button_variant(app, archive, CUI_BRIDGE_BUTTON_OUTLINE));

    check(cui_bridge_set_open(app, card, 1));
    check(cui_bridge_step(app, .4f));
    check(cui_bridge_step(app, .016f));
    /* A native host would queue real input before each step. */
    press(app, review);

    cui_bridge_event event;
    check(cui_bridge_poll_event(app, &event));
    uint32_t open;
    check(cui_bridge_get_open(app, card, &open));
    if (event.type != CUI_BRIDGE_EVENT_CLICK || event.node.slot != review.slot ||
        event.node.generation != review.generation || !open) {
        fprintf(stderr, "Expected the Review action on a card that is still open.\n");
        cui_bridge_destroy(app);
        return 1;
    }
    check(cui_bridge_set_text(app, heading, "Reviewing the latest draft"));
    check(cui_bridge_step(app, .016f));
    puts("Reviewing the latest draft");
    cui_bridge_destroy(app);
    return 0;
}
