/* Synthetic wire records for the addon decoder, independent of input routing. */
#include "cui/cui_bridge.h"
#include <stdlib.h>
#include <string.h>

uint32_t cui_bridge_notification_value_payloads_v1(void) {
    return CUI_BRIDGE_VALUE_DISCLOSURE_V1 | (1u << 31);
}

uint32_t cui_bridge_button_group_versions(void) {
    return 0;
}

cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t size,
                                                        uint32_t enabled,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity, uint32_t *required) {
    (void)app;
    if (size != sizeof *out || enabled != CUI_BRIDGE_VALUE_DISCLOSURE_V1 || !capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const char *mode = getenv("CUI_DISCLOSURE_FIXTURE");
    if (!mode)
        return CUI_BRIDGE_EMPTY;
    if (!strcmp(mode, "capacity")) {
        if (capacity != 4097)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        *required = 8193;
        return CUI_BRIDGE_CAPACITY;
    }
    memset(out, 0, sizeof *out);
    text[0] = 0;
    *required = 1;
    out->struct_size = sizeof *out;
    out->schema_version = 1;
    out->kind = CUI_BRIDGE_NOTIFY_CHANGE;
    out->payload_kind = CUI_BRIDGE_PAYLOAD_DISCLOSURE;
    out->node_kind = CUI_BRIDGE_ITEM;
    out->node = (cui_bridge_node){UINT32_MAX, UINT32_MAX - 1};
    out->flags = CUI_BRIDGE_NOTIFY_HAS_FRAME;
    out->frame_sequence = UINT64_MAX;
    out->legacy.type = CUI_BRIDGE_EVENT_CHANGE;
    out->legacy.node = out->node;
    out->legacy.frame_sequence = out->frame_sequence;
    out->legacy.checked = 1;
    cui_bridge_disclosure_notice_v1 *change = &out->payload.disclosure;
    *change = (cui_bridge_disclosure_notice_v1){
        .owner = {UINT32_MAX - 3, UINT32_MAX - 4},
        .event_index = UINT32_MAX,
        .source = CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1,
        .flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1,
        .expanded = 1,
    };
    if (!strcmp(mode, "index-only")) {
        change->flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        change->source = 0;
    } else if (!strcmp(mode, "source-only")) {
        change->flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
        change->event_index = 0;
    } else if (!strcmp(mode, "owner")) {
        change->owner = out->node;
    } else if (!strcmp(mode, "previous")) {
        change->previous = 2;
    } else if (!strcmp(mode, "same-value")) {
        change->previous = 1;
    } else if (!strcmp(mode, "checked")) {
        out->legacy.checked = 0;
    } else if (!strcmp(mode, "flags")) {
        change->flags = 8;
    }
    return CUI_BRIDGE_OK;
}
