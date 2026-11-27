/* Synthetic wire records for binding conversion tests. */
#include "cui/cui_bridge.h"
#include <stdlib.h>
#include <string.h>

uint32_t cui_bridge_notification_value_payloads_v1(void) {
    return CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 | (1u << 31);
}

cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t size,
                                                        uint32_t enabled,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity, uint32_t *required) {
    (void)app;
    const char *mode = getenv("CUI_DIALOG_ACTION_FIXTURE");
    if (!mode)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t expected = CUI_BRIDGE_VALUE_SCALAR_V1;
    if (strcmp(mode, "unrequested") != 0)
        expected |= CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    if (size != sizeof(*out) || enabled != expected || capacity < 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    *out = (cui_bridge_notification_v1){
        .struct_size = sizeof(*out),
        .schema_version = 1,
        .kind = CUI_BRIDGE_NOTIFY_ACTIVATE,
        .payload_kind = CUI_BRIDGE_PAYLOAD_DIALOG_ACTION,
        .node_kind = CUI_BRIDGE_BUTTON,
        .node = {UINT32_MAX, UINT32_MAX - 1},
        .flags = CUI_BRIDGE_NOTIFY_HAS_FRAME,
        .frame_sequence = UINT64_MAX,
    };
    out->legacy.type = CUI_BRIDGE_EVENT_CLICK;
    out->legacy.node = out->node;
    out->legacy.frame_sequence = out->frame_sequence;
    text[0] = '\0';
    *required = 1;
    cui_bridge_dialog_action_notice_v1 *a = &out->payload.dialog_action;
    *a = (cui_bridge_dialog_action_notice_v1){
        .dialog = {UINT32_MAX - 2, UINT32_MAX - 3},
        .role = CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1,
        .source = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
        .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1,
        .event_index = 0,
    };

    if (strcmp(mode, "index-only") == 0) {
        a->flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        a->source = CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
        a->event_index = UINT32_MAX;
    } else if (strcmp(mode, "source-only") == 0) {
        a->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    } else if (strcmp(mode, "bad-role") == 0) {
        a->role = CUI_BRIDGE_DIALOG_ACTION_NONE_V1;
    } else if (strcmp(mode, "bad-source") == 0) {
        a->source = CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
    } else if (strcmp(mode, "extra-flags") == 0) {
        a->flags |= 8;
    } else if (strcmp(mode, "unflagged-index") == 0) {
        a->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
        a->event_index = 1;
    } else if (strcmp(mode, "same-owner") == 0) {
        a->dialog = out->node;
    } else if (strcmp(mode, "zero-generation") == 0) {
        a->dialog.generation = 0;
    } else if (strcmp(mode, "bad-origin") == 0) {
        out->node_kind = CUI_BRIDGE_LABEL;
    } else if (strcmp(mode, "legacy-value") == 0) {
        out->legacy.value = 3;
    }
    return CUI_BRIDGE_OK;
}
