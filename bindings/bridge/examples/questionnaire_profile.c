/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node questionnaire, feedback;
    unsigned submissions;
} profile;

static cui_bridge_status after_frame(void *userdata) {
    profile *view = userdata;
    cui_bridge_collection_notification_v1 record;
    char legacy_text[192];
    uint32_t text_required, selection_required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_collection_notification_v2(
                view->app, sizeof record, CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2, &record,
                legacy_text, sizeof legacy_text, &text_required, NULL, 0, &selection_required,
                NULL)) == CUI_BRIDGE_OK) {
        const cui_bridge_notification_v1 *event = &record.notification;
        if (event->payload_kind != CUI_BRIDGE_PAYLOAD_QUESTIONNAIRE ||
            event->node.slot != view->questionnaire.slot ||
            event->node.generation != view->questionnaire.generation)
            continue;
        const cui_bridge_questionnaire_notice_v1 *survey = &event->payload.questionnaire;
        if (event->kind == CUI_BRIDGE_NOTIFY_SUBMIT) {
            view->submissions++;
            status = cui_bridge_set_text(view->app, view->feedback, "Preferences submitted");
        } else if (survey->reason == CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1) {
            status = cui_bridge_set_text(view->app, view->feedback,
                                         survey->selected_choices ? "Ready to finish"
                                                                  : "Choose at least one topic");
        }
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "Questionnaire example failed at line %d\n", __LINE__);                \
            cui_bridge_destroy(view.app);                                                          \
            return EXIT_FAILURE;                                                                   \
        }                                                                                          \
    } while (0)

int main(int argc, char **argv) {
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [font.ttf]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *font = argc == 2 ? argv[1] : NULL;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .width = 460,
                                        .height = 360,
                                        .title_utf8 = "Workspace preferences",
                                        .font_path_utf8 = font};
    cui_bridge_status status;
    profile view = {.app = cui_bridge_create(&options, &status)};
    CHECK(view.app && status == CUI_BRIDGE_OK);
    CHECK(cui_bridge_collection_notification_payloads_v2() &
          CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2);
    cui_bridge_node root, topics, updates, releases;
    CHECK(cui_bridge_node_create(view.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "preferences",
                                 &root) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_LABEL, "feedback", &view.feedback) ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_set_text(view.app, view.feedback, "Choose at least one topic") ==
          CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, root, CUI_BRIDGE_QUESTIONNAIRE, "profile",
                                 &view.questionnaire) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, view.questionnaire, CUI_BRIDGE_ITEM,
                                 "Which updates would you like?", &topics) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_questionnaire_set_question(view.app, topics, 1, 1) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, topics, CUI_BRIDGE_ITEM, "Workspace activity",
                                 &updates) == CUI_BRIDGE_OK);
    CHECK(cui_bridge_node_create(view.app, topics, CUI_BRIDGE_ITEM, "Product releases",
                                 &releases) == CUI_BRIDGE_OK);
    if (font) {
        status = cui_bridge_run(view.app, after_frame, &view);
        CHECK(status == CUI_BRIDGE_OK || status == CUI_BRIDGE_CLOSED);
    } else {
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect bounds;
        CHECK(cui_bridge_node_bounds(view.app, updates, &bounds) == CUI_BRIDGE_OK);
        CHECK(bounds.width > 0 && bounds.height > 0);
        float x = bounds.x + bounds.width / 2, y = bounds.y + bounds.height / 2;
        CHECK(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_queue_pointer(view.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_step(view.app, .016f) == CUI_BRIDGE_OK);
        CHECK(cui_bridge_questionnaire_submit(view.app, view.questionnaire) == CUI_BRIDGE_OK);
        CHECK(after_frame(&view) == CUI_BRIDGE_OK);
        CHECK(after_frame(&view) == CUI_BRIDGE_OK && view.submissions == 1);
    }
    cui_bridge_destroy(view.app);
    return EXIT_SUCCESS;
}
