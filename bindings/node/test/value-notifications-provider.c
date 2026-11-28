/* Test-only Linux interposition; synthetic protocol evidence, not UI events. */
#include <cui/cui_bridge.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static const char *mode(void) {
    const char *s = getenv("CUI_VALUE_FIXTURE");
    return s ? s : "edges";
}
static int is(const char *s) {
    return strcmp(mode(), s) == 0;
}
static bool selection_malformed(void) {
    return is("selection-callback-bad-owner") || is("selection-callback-bad-slot");
}
static uint32_t component_mask(void) {
    if (is("scalar-callback-capacity"))
        return CUI_BRIDGE_VALUE_SCALAR_V1;
    if (is("text-callback-capacity") || is("text-callback-bad-owner"))
        return CUI_BRIDGE_VALUE_TEXT_V1;
    if (is("selection-callback-capacity") || selection_malformed())
        return CUI_BRIDGE_VALUE_SELECTION_V1;
    if (is("menu-capacity"))
        return CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
    if (is("command-capacity"))
        return CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_COMMAND_V1;
    if (is("tree-capacity"))
        return CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_COMMAND_V1 |
               CUI_BRIDGE_VALUE_TREE_V1 | CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    if (is("combobox-capacity"))
        return CUI_BRIDGE_VALUE_COMBOBOX_V1 | CUI_BRIDGE_VALUE_COMMAND_V1;
    if (is("picker-callback-capacity"))
        return CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TIME_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1;
    if (is("command-bad-index"))
        return CUI_BRIDGE_VALUE_COMMAND_V1;
    if (is("tree-bad-expansion"))
        return CUI_BRIDGE_VALUE_TREE_V1;
    if (is("tree-activation-bad-owner"))
        return CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    if (is("picker-bad-date"))
        return CUI_BRIDGE_VALUE_DATE_V1;
    if (is("picker-bad-color"))
        return CUI_BRIDGE_VALUE_COLOR_RGBA_V1;
    if (is("picker-bad-time") || is("picker-subset") || is("picker-unadvertised"))
        return CUI_BRIDGE_VALUE_TIME_V1;
    return 0;
}
uint32_t cui_bridge_notification_v1_size(void) {
    return is("size") ? 0u : (uint32_t)sizeof(cui_bridge_notification_v1);
}
uint32_t cui_bridge_notification_versions(void) {
    return 1;
}
uint32_t cui_bridge_button_group_versions(void) {
    return 0;
}
#ifndef CUI_VALUE_FIXTURE_MISSING
uint32_t cui_bridge_notification_value_payloads_v1(void) {
    uint32_t component = component_mask();
    if (component)
        return component | 0x80000000u;
    return is("unavailable") || is("base-only") ? 0x80000000u : 28u | 0x80000000u;
}
#endif

static void fill_component(cui_bridge_notification_v1 *out, unsigned delivered) {
    if (is("scalar-callback-capacity")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_SCALAR;
        out->node_kind = CUI_BRIDGE_NUMBER_INPUT;
        out->payload.scalar_value = out->legacy.value = 16777216.5;
    } else if (is("text-callback-capacity") || is("text-callback-bad-owner")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_TEXT;
        out->node_kind = is("text-callback-bad-owner") ? CUI_BRIDGE_EDITOR : CUI_BRIDGE_INPUT;
        out->node = out->legacy.node = (cui_bridge_node){2, 1};
    } else if (is("selection-callback-capacity") || selection_malformed()) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_SELECTION;
        out->node_kind =
            is("selection-callback-bad-owner") ? CUI_BRIDGE_SELECT : CUI_BRIDGE_RADIO_GROUP;
        out->node = out->legacy.node = (cui_bridge_node){2, 1};
        out->payload.selected = out->legacy.selected = (cui_bridge_node){4, 1};
        out->legacy.value = is("selection-callback-bad-slot") ? 5.0 : 4.0;
    } else if (is("command-bad-index")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND;
        out->node_kind = CUI_BRIDGE_COMMAND;
        out->payload.command = (cui_bridge_command_notice_v1){
            .reason = CUI_BRIDGE_COMMAND_QUERY_V1,
            .source = CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1,
            .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1,
            .event_index = 1};
    } else if (is("tree-bad-expansion")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_TREE;
        out->node_kind = CUI_BRIDGE_ITEM;
        out->legacy.checked = 2;
        out->payload.tree =
            (cui_bridge_tree_notice_v1){.related = {1, 1}, .reason = CUI_BRIDGE_TREE_EXPANSION_V1};
    } else if (is("tree-activation-bad-owner")) {
        out->kind = CUI_BRIDGE_NOTIFY_ACTIVATE;
        out->legacy.type = CUI_BRIDGE_EVENT_CLICK;
        out->payload_kind = CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION;
        out->node_kind = CUI_BRIDGE_ITEM;
        out->payload.tree_activation = (cui_bridge_tree_activation_notice_v1){.tree = {0, 1}};
    } else if (is("picker-bad-date") || is("picker-unadvertised")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_DATE;
        out->node_kind = CUI_BRIDGE_CALENDAR;
        int32_t year = is("picker-bad-date") ? 1900 : 2000;
        out->payload.date = (cui_bridge_date){year, 2, 29};
        out->legacy.value = year * 10000 + 229;
    } else if (is("picker-bad-color")) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_COLOR_RGBA;
        out->node_kind = CUI_BRIDGE_COLOR_PICKER;
        out->payload.color_rgba = UINT32_C(0xffabcd80);
    } else if (delivered == 0) {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_TIME;
        out->node_kind = CUI_BRIDGE_TIME_FIELD;
        out->payload.time = (cui_bridge_time){23, 59, is("picker-bad-time") ? 60u : 59u};
    } else {
        out->payload_kind = CUI_BRIDGE_PAYLOAD_LEGACY;
        out->node_kind = CUI_BRIDGE_COLOR_PICKER;
        out->legacy.value = UINT32_C(0xffabcd80);
    }
}

cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t size,
                                                        uint32_t mask,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity, uint32_t *required) {
    static unsigned delivered;
    (void)app;
    uint32_t component = component_mask();
    uint32_t expected = component ? component : is("base-only") ? 0u : 28u;
    if (is("picker-callback-capacity"))
        expected = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1;
    if (size != sizeof(*out) || mask != expected)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (is("menu-capacity") || is("command-capacity") || is("tree-capacity") ||
        is("combobox-capacity") || is("picker-callback-capacity")) {
        if (capacity != 4097u)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        *required = 8193;
        return CUI_BRIDGE_CAPACITY;
    }
    if (is("limit") || is("zero") || is("repeat")) {
        *required = is("limit") ? 1048577u : is("zero") ? 0u : capacity + 1u;
        return CUI_BRIDGE_CAPACITY;
    }
    bool large_text = is("scalar-callback-capacity") || is("text-callback-capacity") ||
                      is("selection-callback-capacity");
    bool single = large_text || is("text-callback-bad-owner") || selection_malformed();
    if (delivered >= (single ? 1u : component ? 2u : 4u))
        return CUI_BRIDGE_EMPTY;
    bool tree_notice = is("tree-bad-expansion") || is("tree-activation-bad-owner");
    uint32_t length = tree_notice || selection_malformed() ? 0u
                      : (large_text || is("capacity"))     ? 8192u
                                                           : 3u;
    if (capacity <= length) {
        *required = length + 1;
        return CUI_BRIDGE_CAPACITY;
    }
    memset(out, 0, sizeof(*out));
    memset(text, 'x', length);
    text[length] = 0;
    *required = length + 1;
    out->struct_size = sizeof(*out);
    out->schema_version = 1;
    out->kind = out->legacy.type = 2;
    out->payload_kind = delivered == 0 ? 2u : delivered == 1 ? 3u : 4u;
    out->flags = 1;
    out->node.slot = out->legacy.node.slot = UINT32_MAX;
    out->node.generation = out->legacy.node.generation = UINT32_MAX;
    const uint64_t frames[] = {UINT64_C(9007199254740991), UINT64_C(9007199254740992),
                               UINT64_C(9007199254740993), UINT64_MAX};
    out->frame_sequence = out->legacy.frame_sequence = frames[delivered];
    out->text_length = out->legacy.text_length = length;
    if (component) {
        fill_component(out, delivered++);
        return CUI_BRIDGE_OK;
    }
    if (delivered == 0)
        out->payload.scalar_value = out->legacy.value = 16777216.5;
    if (delivered >= 2) {
        out->payload.selected.slot = out->legacy.selected.slot = UINT32_MAX;
        out->payload.selected.generation = out->legacy.selected.generation = UINT32_MAX;
    }
    if (is("base-only"))
        out->payload_kind = CUI_BRIDGE_PAYLOAD_LEGACY;
    if (is("tag"))
        out->payload_kind = 99;
    if (is("kind"))
        out->kind = out->legacy.type = 1;
    if (is("utf8"))
        text[0] = (char)0xff;
    if (is("nul"))
        text[length] = 'x';
    if (is("flags"))
        out->flags = 2;
    ++delivered;
    return CUI_BRIDGE_OK;
}
