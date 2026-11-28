/* Synthetic wire records for binding conversion tests. */
#include "cui/cui_bridge.h"
#include <stdlib.h>
#include <string.h>

uint32_t cui_bridge_notification_value_payloads_v1(void) {
    const char *mode = getenv("CUI_DIALOG_CLOSE_FIXTURE");
    uint32_t categories =
        CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | (1u << 31);
    if (!mode || strcmp(mode, "close-only") != 0)
        categories |= CUI_BRIDGE_VALUE_DIALOG_ACTION_V1;
    return categories;
}

cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t size,
                                                        uint32_t enabled,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity, uint32_t *required) {
    (void)app;
    const char *mode = getenv("CUI_DIALOG_CLOSE_FIXTURE");
    if (!mode)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t expected = cui_bridge_notification_value_payloads_v1() & ~(1u << 31);
    if (strcmp(mode, "unrequested") == 0)
        expected &= ~CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1;
    if (size != sizeof(*out) || enabled != expected || capacity < 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    *out = (cui_bridge_notification_v1){
        .struct_size = sizeof(*out),
        .schema_version = 1,
        .kind = CUI_BRIDGE_NOTIFY_LIFECYCLE,
        .payload_kind = CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE,
        .node_kind = CUI_BRIDGE_DIALOG,
        .node = {UINT32_MAX, UINT32_MAX - 1},
        .flags = CUI_BRIDGE_NOTIFY_HAS_FRAME,
        .frame_sequence = UINT64_MAX,
    };
    out->legacy.type = CUI_BRIDGE_EVENT_CLOSE;
    out->legacy.node = out->node;
    out->legacy.frame_sequence = out->frame_sequence;
    out->legacy.value = CUI_BRIDGE_SURFACE_CLOSED;
    text[0] = '\0';
    *required = 1;
    cui_bridge_dialog_close_notice_v1 *close = &out->payload.dialog_close;
    *close = (cui_bridge_dialog_close_notice_v1){
        .result = CUI_BRIDGE_SURFACE_CLOSED,
        .cause = CUI_BRIDGE_DIALOG_CLOSE_ICON_V1,
        .source = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
        .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1,
        .event_index = 0,
    };

    if (strcmp(mode, "index-only") == 0) {
        close->flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        close->source = CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
        close->event_index = UINT32_MAX;
    } else if (strcmp(mode, "source-only") == 0) {
        close->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    } else if (strcmp(mode, "request") == 0) {
        close->cause = CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1;
        close->source = CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
        close->flags = 0;
    } else if (strcmp(mode, "bad-cause") == 0) {
        close->cause = 0;
    } else if (strcmp(mode, "wide-cause") == 0) {
        close->cause |= 1u << 16;
    } else if (strcmp(mode, "bad-source") == 0) {
        close->source = CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
    } else if (strcmp(mode, "wide-source") == 0) {
        close->source |= 1u << 16;
    } else if (strcmp(mode, "extra-flags") == 0) {
        close->flags |= 8;
    } else if (strcmp(mode, "wide-flags") == 0) {
        close->flags |= 1u << 16;
    } else if (strcmp(mode, "unflagged-index") == 0) {
        close->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
        close->event_index = 1;
    } else if (strcmp(mode, "bad-request") == 0) {
        close->cause = CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1;
    } else if (strcmp(mode, "zero-generation") == 0) {
        out->node.generation = 0;
        out->legacy.node = out->node;
    } else if (strcmp(mode, "bad-origin") == 0) {
        out->node_kind = CUI_BRIDGE_LABEL;
    } else if (strcmp(mode, "legacy-value") == 0) {
        out->legacy.value = CUI_BRIDGE_SURFACE_CANCELLED;
    }
    return CUI_BRIDGE_OK;
}
