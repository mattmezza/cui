/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include <assert.h>

static cui_draw_list submitted;
static cui_draw_list capture_frame(cui_context *ui) {
    submitted = cui_end_frame(ui);
    return submitted;
}
#define CUI_BRIDGE_BUILD 1
#define cui_end_frame capture_frame
#include "../../src/bridge/cui_bridge.c"
#undef cui_end_frame

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node root, command, first, second;
} palette;

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}
static palette unpainted_palette(uint32_t events, cui_bridge_kind layout) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 640,
                                  .height = 480,
                                  .max_events = events};
    cui_bridge_status status;
    palette p = {.app = cui_bridge_create(&options, &status)};
    assert(p.app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, (cui_bridge_node){0}, layout, "root", &p.root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, p.root, CUI_BRIDGE_COMMAND, "actions", &p.command) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, p.command, CUI_BRIDGE_ITEM, "open", &p.first) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, p.command, CUI_BRIDGE_ITEM, "resume", &p.second) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, p.first, "Open") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, p.second, "Résumé") == CUI_BRIDGE_OK);
    return p;
}
static palette create_with_root(uint32_t events, cui_bridge_kind layout) {
    palette p = unpainted_palette(events, layout);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    return p;
}
static palette create(uint32_t events) {
    return create_with_root(events, CUI_BRIDGE_COLUMN);
}
static cui_bridge_status poll(const palette *p, uint32_t mask, cui_bridge_notification_v1 *event,
                              char *text, uint32_t capacity, uint32_t *required) {
    if (!mask)
        return cui_bridge_poll_notification_v1(p->app, sizeof *event, event, text, capacity,
                                               required);
    return cui_bridge_poll_value_notification_v1(p->app, sizeof *event, mask, event, text, capacity,
                                                 required);
}
static cui_bridge_notification_v1 next(const palette *p, uint32_t mask, const char *query) {
    cui_bridge_notification_v1 event;
    char text[4097];
    uint32_t required;
    assert(poll(p, mask, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    if (event.text_length != strlen(query) || strcmp(text, query))
        fprintf(stderr, "notification %u at frame %llu: got text '%s', expected '%s'\n",
                event.payload_kind, (unsigned long long)event.frame_sequence, text, query);
    assert(event.text_length == strlen(query) && event.legacy.text_length == event.text_length);
    assert(required == event.text_length + 1 && !strcmp(text, query));
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence);
    assert(event.frame_sequence == event.legacy.frame_sequence);
    assert(same(event.node, event.legacy.node));
    return event;
}
static void empty(const palette *p) {
    cui_bridge_notification_v1 event;
    char text[1];
    uint32_t required;
    assert(poll(p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
}
static void payload(cui_bridge_notification_v1 event, uint32_t reason, cui_bridge_node origin,
                    cui_bridge_node related, uint16_t source, uint32_t index) {
    bool activate = reason == CUI_BRIDGE_COMMAND_ACTIVATE_V1;
    assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND);
    assert(event.kind == (activate ? CUI_BRIDGE_NOTIFY_ACTIVATE : CUI_BRIDGE_NOTIFY_CHANGE));
    assert(event.legacy.type == (activate ? CUI_BRIDGE_EVENT_CLICK : CUI_BRIDGE_EVENT_CHANGE));
    assert(event.node_kind == (activate ? CUI_BRIDGE_ITEM : CUI_BRIDGE_COMMAND));
    cui_bridge_command_notice_v1 command = event.payload.command;
    assert(same(event.node, origin) && command.reason == reason && same(command.related, related));
    assert(command.source == source);
    uint16_t flags = source ? CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 : 0;
    if (index != UINT32_MAX)
        flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    assert(command.flags == flags && command.event_index == (index == UINT32_MAX ? 0 : index));
    assert(same(event.legacy.selected, activate ? (cui_bridge_node){0} : related));
    assert(event.legacy.value == (activate ? 0 : related.slot));
}
static void key(const palette *p, cui_bridge_key k) {
    assert(cui_bridge_queue_key(p->app, CUI_BRIDGE_KEY_DOWN, k, 0, 0) == CUI_BRIDGE_OK);
}
static void focus_query(const palette *p) {
    cui_focus(p->app->ui, cui_command_input_id(p->app->nodes[p->command.slot].id));
    assert(cui_bridge_step(p->app, .016f) == CUI_BRIDGE_OK);
}
static void query_order_and_lifetime(void) {
    const char *query = "  résumé ";
    palette p = create(8);
    empty(&p);
    assert(cui_bridge_set_text(p.app, p.command, query) == CUI_BRIDGE_OK);
    empty(&p);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);

    cui_bridge_notification_v1 untouched, output;
    memset(&untouched, 0xab, sizeof untouched);
    memcpy(&output, &untouched, sizeof output);
    char tiny[] = "x";
    uint32_t required = 0;
    assert(poll(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &output, tiny, sizeof tiny, &required) ==
           CUI_BRIDGE_CAPACITY);
    assert(!memcmp(&output, &untouched, sizeof output) && !strcmp(tiny, "x") &&
           required == strlen(query) + 1);

    /* Reuse the selected slot before consuming either record. The old Item
     * generation and the raw query must survive independently of live state. */
    assert(cui_bridge_node_remove(p.app, p.second) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_node_create(p.app, p.command, CUI_BRIDGE_ITEM, "replacement", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == p.second.slot && !same(replacement, p.second));
    assert(cui_bridge_set_text(p.app, p.command, "new") == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 selection = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, query);
    payload(selection, CUI_BRIDGE_COMMAND_SELECTION_V1, p.command, p.second,
            CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    cui_bridge_notification_v1 change = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, query);
    payload(change, CUI_BRIDGE_COMMAND_QUERY_V1, p.command, p.second,
            CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    assert(selection.frame_sequence == change.frame_sequence);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void keyboard_and_old_polls(void) {
    palette p = create(8);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 selection = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    payload(selection, CUI_BRIDGE_COMMAND_SELECTION_V1, p.command, p.second,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    cui_bridge_notification_v1 first = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    payload(first, CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second, p.command,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    cui_bridge_notification_v1 old = next(&p, CUI_BRIDGE_VALUE_SELECTION_V1, "");
    assert(old.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && old.payload_kind == CUI_BRIDGE_PAYLOAD_NONE &&
           !old.payload.command.reason && !old.payload.command.related.slot);
    assert(old.frame_sequence == first.frame_sequence &&
           first.frame_sequence == selection.frame_sequence);
    assert(old.legacy.type == CUI_BRIDGE_EVENT_CLICK && same(old.node, p.second));
    empty(&p);

    assert(cui_bridge_queue_text(p.app, "open") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    old = next(&p, 0, "open");
    assert(old.kind == CUI_BRIDGE_NOTIFY_CHANGE && old.payload_kind == CUI_BRIDGE_PAYLOAD_LEGACY &&
           same(old.node, p.command) && same(old.legacy.selected, p.first));
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "open"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);

    assert(cui_bridge_set_text(p.app, p.command, "no match") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 miss = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "no match");
    assert(miss.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND &&
           miss.payload.command.reason == CUI_BRIDGE_COMMAND_QUERY_V1);
    assert(same(miss.payload.command.related, (cui_bridge_node){0}));
    assert(same(miss.legacy.selected, p.first) && miss.legacy.value == p.first.slot);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void pointer_and_accessibility(void) {
    palette p = create(8);
    cui_bridge_rect rect;
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &rect) == CUI_BRIDGE_OK);
    float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);

    cui_id row = cui_command_row_id(p.app->nodes[p.command.slot].id, (cui_command_index){0, 0});
    assert(cui_queue_accessibility_action(p.app->ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);

    assert(cui_bridge_set_disabled(p.app, p.command, 1) == CUI_BRIDGE_OK);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    cui_bridge_destroy(p.app);
}
static void full_queue_and_stale_origin(void) {
    palette p = create(1);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_CAPACITY);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);

    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, p.second) == CUI_BRIDGE_OK);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void two_palettes_keep_independent_layout_and_events(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, before;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    /* A preceding sibling gives the palette owners the nearby identities that
     * used to collide in the search-row layout. */
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "before", &before) ==
           CUI_BRIDGE_OK);
    palette panes[2] = {{.app = app}, {.app = app}};
    for (size_t i = 0; i < 2; ++i) {
        palette *p = &panes[i];
        assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COMMAND, i ? "second" : "first",
                                      &p->command) == CUI_BRIDGE_OK);
        assert(cui_bridge_node_create(app, p->command, CUI_BRIDGE_ITEM,
                                      i ? "open-settings" : "open-report",
                                      &p->first) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, p->first, i ? "Open settings" : "Open report") ==
               CUI_BRIDGE_OK);
    }
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    empty(&panes[0]);
    float previous_bottom = 0;
    for (size_t i = 0; i < 2; ++i) {
        const palette *p = &panes[i];
        cui_bridge_rect rect;
        assert(cui_bridge_command_item_bounds(app, p->command, p->first, &rect) == CUI_BRIDGE_OK);
        assert(rect.width > 0 && rect.height > 0 && rect.y >= previous_bottom);
        previous_bottom = rect.y + rect.height;
        float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        payload(next(p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p->first,
                p->command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
        empty(p);
    }
    cui_bridge_destroy(app);
}

static cui_bridge_node command_group(const palette *p, const char *title) {
    cui_bridge_node group;
    assert(cui_bridge_command_group_create_v1(p->app, p->command, title, &group) == CUI_BRIDGE_OK);
    return group;
}

static cui_bridge_node action(const palette *p, cui_bridge_node group, const char *title) {
    cui_bridge_node item;
    assert(cui_bridge_node_create(p->app, group, CUI_BRIDGE_ITEM, title, &item) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p->app, item, title) == CUI_BRIDGE_OK);
    return item;
}

static void click_item(const palette *p, cui_bridge_node item) {
    cui_bridge_rect rect;
    assert(cui_bridge_command_item_bounds(p->app, p->command, item, &rect) == CUI_BRIDGE_OK);
    float x = rect.x + rect.width * .92f, y = rect.y + rect.height * .5f;
    assert(cui_bridge_queue_pointer(p->app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(p->app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void selected_item(const palette *p, cui_bridge_node item) {
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(p->app, p->command, &selected) == CUI_BRIDGE_OK);
    if (!same(selected, item))
        fprintf(stderr, "frame %llu selected %u:%u, expected %u:%u\n",
                (unsigned long long)p->app->last_core_frame, selected.slot, selected.generation,
                item.slot, item.generation);
    assert(same(selected, item));
}

static void grouped_user_events_and_layout(void) {
    palette p = create(16);
    click_item(&p, p.second);
    cui_bridge_node report = command_group(&p, "Report actions");
    cui_bridge_node locked = command_group(&p, "Locked actions");
    cui_bridge_node export = action(&p, report, "Export report");
    cui_bridge_node publish = action(&p, locked, "Publish report");
    cui_bridge_node bad;
    cui_bridge_rect rect;
    assert(cui_bridge_command_group_create_v1(p.app, report, "Nested", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(p.app, report, CUI_BRIDGE_LABEL, "Not an action", &bad) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_detail_text(p.app, export, "Output") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(p.app, locked, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(p.app, p.command, -2, 200) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(p.app, p.command, -1, 200) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p); /* The click queued for the legacy flat model did not retarget. */
    selected_item(&p, p.first);
    assert(cui_bridge_command_item_bounds(p.app, p.command, report, &rect) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_bounds(p.app, p.command, export, &rect) == CUI_BRIDGE_OK);
    const float wide_row = rect.width;
    assert(wide_row > 440);
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_MOVE, 487, 479) == CUI_BRIDGE_OK);
    p.app->width = 488;
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, export, &rect) == CUI_BRIDGE_OK);
    assert(rect.width < wide_row && rect.width > 420);
    assert(!cui_accessibility_action_supported(p.app->ui, bridge_node(p.app, publish)->id,
                                               CUI_ACCESSIBILITY_ACTIVATE));
    click_item(&p, publish);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, p.first);
    empty(&p);

    click_item(&p, export);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            export, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, export,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);

    assert(cui_bridge_set_text(p.app, p.command, "output") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "output"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            export, CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    empty(&p);
    assert(cui_bridge_command_item_bounds(p.app, p.command, publish, &rect) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_command_state *model = &bridge_node(p.app, p.command)->command_state;
    assert(model->row_count == 2 && model->rows[0].kind == CUI_COMMAND_ROW_HEADING);
    assert(model->rows[0].heading.length == strlen("Report actions"));
    assert(!memcmp(model->rows[0].heading.data, "Report actions", model->rows[0].heading.length));

    assert(cui_bridge_node_remove(p.app, p.first) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, p.second) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, export); /* Its group moved from section one to zero. */
    empty(&p);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, export,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);

    assert(cui_queue_accessibility_action(p.app->ui, bridge_node(p.app, export)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, export,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    empty(&p);

    click_item(&p, export);
    assert(cui_bridge_node_remove(p.app, report) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    assert(cui_bridge_command_item_bounds(p.app, p.command, export, &rect) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement_group = command_group(&p, "Replacement actions");
    cui_bridge_node replacement = action(&p, replacement_group, "Output");
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, replacement);
    empty(&p); /* The stale click did not confirm a replacement at the same position. */
    cui_bridge_destroy(p.app);
}

static const cui_draw_command *painted_text(const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < submitted.count; i++) {
        const cui_draw_command *draw = &submitted.commands[i];
        if (draw->type == CUI_DRAW_TEXT && draw->text.length == length &&
            !memcmp(draw->text.data, text, length))
            return draw;
    }
    return NULL;
}

static void inherited_text_defaults(void) {
    palette p = create(12);
    cui_bridge_rect ordinary, styled;
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &ordinary) == CUI_BRIDGE_OK);
    assert(painted_text("Résumé") && painted_text("Résumé")->font_size == 14);
    assert(cui_bridge_set_text_defaults_v1(p.app, p.root, 28, 0x265AAEFF, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    const cui_draw_command *label = painted_text("Résumé");
    const cui_draw_command *placeholder = painted_text("Type a command or search...");
    assert(label && label->font_size == 28 && label->color.r == 0x26 && label->color.b == 0xAE);
    assert(placeholder && placeholder->font_size == 28);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &styled) == CUI_BRIDGE_OK);
    assert(styled.width == ordinary.width && styled.height > ordinary.height);
    empty(&p);

    click_item(&p, p.second);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    selected_item(&p, p.second);
    empty(&p);
    assert(cui_bridge_set_text_defaults_v1(p.app, p.root, 0, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &styled) == CUI_BRIDGE_OK);
    assert(styled.height == ordinary.height && painted_text("Résumé")->font_size == 14);
    selected_item(&p, p.second);
    empty(&p);

    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 20,
        .line_height = 32,
        .family = 7,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD};
    assert(cui_bridge_set_text_defaults_v2(p.app, p.root, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    label = painted_text("Résumé");
    placeholder = painted_text("Type a command or search...");
    assert(label && placeholder && label->font_size == 20 && label->bounds.h == 32 &&
           label->text_style.family == 7 && label->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
    assert(placeholder->font_size == 20 && placeholder->bounds.h == 32 &&
           placeholder->text_style.family == 7);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &styled) == CUI_BRIDGE_OK);
    assert(styled.height > ordinary.height);
    selected_item(&p, p.second);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void independent_text_roles(void) {
    palette p = create(16);
    focus_query(&p);
    const cui_id search = cui_command_input_id(p.app->nodes[p.command.slot].id);
    const uint32_t result_part = CUI_BRIDGE_COMMAND_TYPOGRAPHY_RESULT_V1;
    const uint32_t search_part = CUI_BRIDGE_COMMAND_TYPOGRAPHY_SEARCH_V1;
    const uint32_t empty_part = CUI_BRIDGE_COMMAND_TYPOGRAPHY_EMPTY_V1;
    const uint32_t metrics =
        CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT;
    cui_bridge_text_defaults_v2 style = {.struct_size = sizeof style,
                                         .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                         .fields = metrics,
                                         .font_size = 23,
                                         .line_height = 37};
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, result_part, &style) ==
           CUI_BRIDGE_OK);
    style.font_size = 19;
    style.line_height = 28;
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, search_part, &style) ==
           CUI_BRIDGE_OK);
    style.font_size = 21;
    style.line_height = 36;
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, empty_part, &style) ==
           CUI_BRIDGE_OK);
    style.font_size = NAN;
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, result_part, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_set_typography_v1(p.app, p.first, search_part, NULL) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, UINT32_MAX, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text("Open")->font_size == 23 && painted_text("Open")->bounds.h == 37);
    assert(painted_text("Type a command or search...")->font_size == 19);
    assert(cui_focused(p.app->ui) == search);
    empty(&p);

    assert(cui_bridge_queue_text(p.app, "missing") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    const cui_draw_command *message = painted_text("No results found.");
    assert(message && message->font_size == 21 && message->bounds.h == 36);
    assert(painted_text("missing")->font_size == 19);
    const cui_bridge_notification_v1 change = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "missing");
    assert(change.payload.command.reason == CUI_BRIDGE_COMMAND_QUERY_V1);
    assert(cui_focused(p.app->ui) == search);
    empty(&p);

    assert(cui_bridge_command_set_typography_v1(p.app, p.command, empty_part, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, search_part, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_typography_v1(p.app, p.command, result_part, NULL) ==
           CUI_BRIDGE_OK);
    assert(!p.app->nodes[p.command.slot].command_typography);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text("No results found.")->font_size == 14);
    assert(painted_text("missing")->font_size == 14);
    assert(cui_focused(p.app->ui) == search);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static bool paint_clipped_to(const cui_draw_command *text, cui_bridge_rect bounds) {
    size_t depth = 0, clip_depth = 0;
    for (size_t i = 0; i < submitted.count; i++) {
        const cui_draw_command *draw = &submitted.commands[i];
        if (draw == text)
            return clip_depth != 0;
        if (draw->type == CUI_DRAW_CLIP_PUSH) {
            depth++;
            cui_rect rect = draw->bounds;
            if (rect.x == bounds.x && rect.y == bounds.y && rect.w == bounds.width &&
                rect.h == bounds.height)
                clip_depth = depth;
        } else if (draw->type == CUI_DRAW_CLIP_POP) {
            if (depth == clip_depth)
                clip_depth = 0;
            depth--;
        }
    }
    return false;
}

static void flat_item_content_preserves_legacy_click(void) {
    palette p = create(8);
    cui_bridge_node content, label;
    assert(cui_bridge_command_item_content_create_v1(p.app, p.first, 0, "flat result", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, content, CUI_BRIDGE_LABEL, "flat label", &label) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, label, "Open file") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text("Open file") && !painted_text("Open"));
    click_item(&p, p.first);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 click = next(&p, 0, "");
    assert(click.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           click.legacy.type == CUI_BRIDGE_EVENT_CLICK && same(click.node, p.first));
    empty(&p);
    assert(cui_bridge_node_remove(p.app, p.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, label, "Removed") == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(p.app);
}

static void custom_item_content(void) {
    palette p = create(16);
    cui_bridge_node group = command_group(&p, "Report exports");
    cui_bridge_node item = action(&p, group, "Export report");
    assert(cui_bridge_set_detail_text(p.app, item, "spreadsheet") == CUI_BRIDGE_OK);
    cui_bridge_node content, column, label, badge, out;
    assert(cui_bridge_command_item_content_create_v1(p.app, group, 0, "bad group", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_item_content_create_v1(p.app, item, NAN, "bad height", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_content_create_v1(p.app, item, 4097, "too tall", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_content_create_v1(p.app, item, 42, "report content", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(p.app, content, -1, 0) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_item_content_create_v1(p.app, item, 0, "second slot", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(p.app, content, CUI_BRIDGE_COLUMN, "report labels", &column) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, column, CUI_BRIDGE_BUTTON, "not passive", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(p.app, column, CUI_BRIDGE_LABEL, "subtitle", &label) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, label, "Local download") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, content, CUI_BRIDGE_BADGE, "report format", &badge) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, badge, "CSV") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(p.app, content, 10) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(p.app, p.command, -1, 250) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    cui_bridge_rect row, inside, decoration;
    assert(cui_bridge_command_item_bounds(p.app, p.command, item, &row) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, content, &inside) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, badge, &decoration) == CUI_BRIDGE_OK);
    assert(row.height == 54 && inside.height == 42 && inside.width < row.width);
    assert(fabsf(inside.y + inside.height * .5f - row.y - row.height * .5f) < .01f);
    assert(fabsf(decoration.y + decoration.height * .5f - row.y - row.height * .5f) < .01f);
    assert(paint_clipped_to(painted_text("CSV"), inside));
    assert(paint_clipped_to(painted_text("Local download"), inside));
    assert(!painted_text("Export report"));

    size_t count;
    const cui_semantic *nodes = cui_semantics(p.app->ui, &count);
    cui_id row_id = bridge_node(p.app, item)->id;
    size_t options = 0;
    for (size_t i = 0; i < count; i++) {
        assert(nodes[i].id != bridge_node(p.app, badge)->id &&
               nodes[i].id != bridge_node(p.app, label)->id);
        if (nodes[i].role == CUI_ROLE_OPTION && nodes[i].id == row_id) {
            assert(nodes[i].name.length == strlen("Export report"));
            assert(!memcmp(nodes[i].name.data, "Export report", nodes[i].name.length));
            assert(nodes[i].tab_stop_disabled);
            options++;
        }
    }
    assert(options == 1);
    assert(cui_accessibility_action_supported(p.app->ui, row_id, CUI_ACCESSIBILITY_ACTIVATE));

    float x = decoration.x + decoration.width * .5f, y = decoration.y + decoration.height * .5f;
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            item, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, item,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    const cui_draw_command *highlight = painted_text("Local download");
    assert(highlight &&
           !memcmp(&highlight->color, &p.app->theme.accent_foreground, sizeof highlight->color));

    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, item,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(cui_queue_accessibility_action(p.app->ui, row_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, item,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    empty(&p);

    assert(cui_bridge_set_disabled(p.app, group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(p.app->ui, row_id, CUI_ACCESSIBILITY_ACTIVATE));
    highlight = painted_text("Local download");
    assert(highlight && !memcmp(&highlight->color, &p.app->theme.muted, sizeof highlight->color));
    click_item(&p, item);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    assert(cui_bridge_set_disabled(p.app, group, 0) == CUI_BRIDGE_OK);

    assert(cui_bridge_set_text(p.app, p.command, "Local download") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!painted_text("CSV"));
    assert(cui_bridge_node_bounds(p.app, content, &inside) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_text(p.app, p.command, "spreadsheet") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text("Local download"));
    assert(cui_bridge_command_item_bounds(p.app, p.command, item, &row) == CUI_BRIDGE_OK);
    p.app->width = 300;
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, content, &inside) == CUI_BRIDGE_OK);
    assert(inside.width < row.width - 200 && inside.width > 220);

    assert(cui_bridge_node_remove(p.app, content) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, badge, &decoration) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text("Export report") && !painted_text("CSV"));
    assert(cui_bridge_command_item_bounds(p.app, p.command, item, &row) == CUI_BRIDGE_OK);
    assert(row.height == 32);
    assert(cui_bridge_command_item_content_create_v1(p.app, item, 0, "report content", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, group) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, content, &inside) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(p.app);
}

static void grouped_capacity(void) {
    palette p = create(8);
    cui_bridge_node group = command_group(&p, "Tools");
    cui_bridge_node footer;
    assert(cui_bridge_command_slot_create_v1(p.app, p.command, CUI_BRIDGE_COMMAND_FOOTER_V1,
                                             "Capacity footer", &footer) == CUI_BRIDGE_OK);
    cui_bridge_node last = {0};
    char last_label[32];
    for (size_t i = 0; i < BRIDGE_GROUP_MAX_ITEMS - 3; i++) {
        snprintf(last_label, sizeof last_label, "Tool %zu", i);
        last = action(&p, group, last_label);
    }
    cui_bridge_node out = {12, 3};
    assert(cui_bridge_node_create(p.app, p.command, CUI_BRIDGE_ITEM, "Too many", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_create(p.app, group, CUI_BRIDGE_ITEM, "Too many", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_command_group_create_v1(p.app, p.command, "Too many headings", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(same(out, (cui_bridge_node){12, 3}));
    assert(cui_bridge_command_item_content_create_v1(p.app, last, 0, "Capacity content", &out) ==
           CUI_BRIDGE_OK);
    cui_bridge_node label;
    assert(cui_bridge_node_create(p.app, out, CUI_BRIDGE_LABEL, "Last presentation", &label) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, label, "Final row") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(bridge_node(p.app, p.command)->command_state.row_count == BRIDGE_GROUP_MAX_ITEMS);
    cui_bridge_rect content;
    assert(cui_bridge_node_bounds(p.app, out, &content) == CUI_BRIDGE_INVALID_STATE);
    assert(!painted_text("Final row"));
    assert(cui_bridge_set_text(p.app, p.command, last_label) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, out, &content) == CUI_BRIDGE_OK && content.height == 20);
    assert(painted_text("Final row"));
    cui_bridge_destroy(p.app);
}

static cui_bridge_node command_slot(const palette *p, uint32_t role, const char *label) {
    cui_bridge_node slot;
    assert(cui_bridge_command_slot_create_v1(p->app, p->command, role, label, &slot) ==
           CUI_BRIDGE_OK);
    return slot;
}

static void slots_follow_current_palette_width(void) {
    palette p = create_with_root(16, CUI_BRIDGE_ROW);
    cui_bridge_app *app = p.app;
    cui_bridge_node sidebar;
    assert(cui_bridge_node_create(app, p.root, CUI_BRIDGE_COLUMN, "Context", &sidebar) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, p.root, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, p.command, -1, 200) == CUI_BRIDGE_OK);

    const uint32_t roles[] = {CUI_BRIDGE_COMMAND_HEADER_V1, CUI_BRIDGE_COMMAND_FOOTER_V1,
                              CUI_BRIDGE_COMMAND_EMPTY_V1};
    const char *names[] = {"Header", "Footer", "Empty"};
    const char *titles[] = {"Header instructions", "Footer instructions", "Empty instructions"};
    cui_bridge_node slots[3], reading[3];
    for (size_t i = 0; i < 3; ++i) {
        slots[i] = command_slot(&p, roles[i], names[i]);
        assert(cui_bridge_node_create(app, slots[i], CUI_BRIDGE_TEXT_VIEW, titles[i],
                                      &reading[i]) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, reading[i], -1, 60) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, reading[i],
                                   "Read the workspace instructions before choosing an action. "
                                   "Search in this panel to filter the available commands.") ==
               CUI_BRIDGE_OK);
    }
    const cui_text_view_state *view = &bridge_node(app, reading[0])->text_view->state;
    float height = 0;
    for (size_t frame = 0; frame < 2; ++frame) {
        const float side = frame ? 380 : 196;
        assert(cui_bridge_set_visual_size(app, sidebar, side, 80) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect bounds;
        assert(cui_bridge_node_bounds(app, p.command, &bounds) == CUI_BRIDGE_OK);
        assert(bounds.width == 640 - 32 - 12 - side);
        for (size_t i = 0; i < 2; ++i) {
            const cui_text_view_state *slot = &bridge_node(app, reading[i])->text_view->state;
            assert(slot->viewport.w == bounds.width - 2);
            assert(slot->viewport.x == bounds.x + 1);
        }
        empty(&p);
        if (!frame) {
            height = view->height;
            assert(cui_bridge_text_view_select(app, reading[0], 0, 4) == CUI_BRIDGE_OK);
            cui_focus(app->ui, bridge_node(app, reading[0])->id);
        } else {
            assert(view->height > height && view->anchor == 0 && view->cursor == 4);
            assert(cui_focused(app->ui) == bridge_node(app, reading[0])->id);
        }
    }

    assert(cui_bridge_set_text(app, p.command, "no matching results") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 196, 80) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_text_view_state *no_results = &bridge_node(app, reading[2])->text_view->state;
    const cui_rect results =
        cui_bounds(app->ui, cui_command_list_id(bridge_node(app, p.command)->id));
    const cui_scroll_options scroll = {.width = results.w, .height = results.h, .vertical = true};
    const float viewport =
        cui_scroll_layout(cui_scroll_resolve(&app->theme, scroll)).viewport.width;
    const float inset = truncf(4 * app->theme.font_size / 16);
    assert(no_results->viewport.w == viewport - 2 * inset);
    assert(no_results->viewport.x == results.x + inset);
    assert(view->anchor == 0 && view->cursor == 4);

    /* A fixed Command and a fixed sibling both reserve their space. A fitting
     * label still takes its natural width inside the centered Empty slot. */
    assert(cui_bridge_node_remove(app, reading[2]) == CUI_BRIDGE_OK);
    cui_bridge_node hint, document;
    assert(cui_bridge_node_create(app, slots[2], CUI_BRIDGE_LABEL, "Empty hint", &hint) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, hint, "No matching actions") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, p.root, CUI_BRIDGE_TEXT_VIEW, "Context notes", &document) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, document, "Workspace context") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, document, -1, 60) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, sidebar, 80, 80) == CUI_BRIDGE_OK);
    for (size_t frame = 0; frame < 2; ++frame) {
        const float requested = frame ? 240 : 0;
        const float expected = frame ? requested : cui_command_default().width;
        assert(cui_bridge_set_visual_size(app, p.command, requested, 200) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect command, label;
        assert(cui_bridge_node_bounds(app, p.command, &command) == CUI_BRIDGE_OK);
        assert(cui_bridge_node_bounds(app, hint, &label) == CUI_BRIDGE_OK);
        assert(command.width == expected);
        const cui_text_view_state *notes = &bridge_node(app, document)->text_view->state;
        assert(notes->viewport.w == 640 - 32 - 24 - 80 - expected);
        const cui_rect list =
            cui_bounds(app->ui, cui_command_list_id(bridge_node(app, p.command)->id));
        const cui_size list_viewport =
            cui_scroll_layout(
                cui_scroll_resolve(
                    &app->theme,
                    (cui_scroll_options){.width = list.w, .height = list.h, .vertical = true}))
                .viewport;
        assert(fabsf(label.x + label.width / 2 - (list.x + list_viewport.width / 2)) <= 1);
    }
    cui_bridge_destroy(app);
}
static const cui_semantic *command_semantic(const palette *p, cui_id id) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(p->app->ui, &count);
    for (size_t i = 0; i < count; i++)
        if (semantics[i].id == id)
            return &semantics[i];
    return NULL;
}

static void slot_panes_follow_palette_resize(uint32_t role, bool nested, bool intrinsic) {
    const cui_bridge_kind root_kind = nested ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN;
    palette p = intrinsic ? unpainted_palette(16, root_kind) : create_with_root(16, root_kind);
    cui_bridge_app *app = p.app;
    if (intrinsic) {
        /* This intrinsic sibling has no special width measurer in the retained Row. */
        cui_bridge_node context;
        assert(cui_bridge_node_create(app, p.root, CUI_BRIDGE_SKELETON, "Context", &context) ==
               CUI_BRIDGE_OK);
        const cui_bridge_skeleton_config_v1 placeholder = {
            .struct_size = sizeof placeholder,
            .schema_version = CUI_BRIDGE_SKELETON_V1,
            .flags = CUI_BRIDGE_SKELETON_REDUCED_MOTION,
            .width_mode = CUI_BRIDGE_SKELETON_FIXED,
            .width = 480,
            .height = 16,
        };
        assert(cui_bridge_skeleton_configure_v1(app, context, &placeholder) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, p.root, 12) == CUI_BRIDGE_OK);
    }
    const cui_bridge_node slot = command_slot(&p, role, "Preview slot");
    cui_bridge_node layout = slot;
    if (nested)
        assert(cui_bridge_node_create(app, slot, CUI_BRIDGE_ROW, "Preview layout", &layout) ==
               CUI_BRIDGE_OK);
    cui_bridge_node reading, tools, description, button;
    assert(cui_bridge_node_create(app, layout, CUI_BRIDGE_COLUMN, "Reading pane", &reading) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, layout, CUI_BRIDGE_COLUMN, "Tools pane", &tools) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, reading, CUI_BRIDGE_TEXT_VIEW, "Description",
                                  &description) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, description, -1, 64) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, description,
                               "Read these notes before choosing or publishing a report. You can "
                               "preview workspace changes directly from the command palette.") ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, tools, CUI_BRIDGE_BUTTON, "More help", &button) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, button, "More help") == CUI_BRIDGE_OK);
    const cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                  .padding_left = 6,
                                                  .padding_right = 8};
    assert(cui_bridge_set_container_layout_v1(app, layout, &inset) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_gap(app, layout, 12) == CUI_BRIDGE_OK);
    const cui_bridge_responsive_pane_v1 panes[] = {
        {.pane = reading, .minimum = 200, .grow = 1},
        {.pane = tools, .minimum = 116},
    };
    assert(cui_bridge_set_responsive_panes_v1(app, layout, panes, 2) == CUI_BRIDGE_OK);
    if (role == CUI_BRIDGE_COMMAND_EMPTY_V1) {
        assert(cui_bridge_set_visual_size(app, slot, 0, 116) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, p.command, "no matching results") == CUI_BRIDGE_OK);
    }

    assert(cui_bridge_set_visual_size(app, p.command, nested ? -1 : 500, 240) == CUI_BRIDGE_OK);
    if (intrinsic) {
        /* A slot still needs a second submission when the first allocation
         * happens to equal the provisional width used for row metrics. */
        const float provisional = 380 * app->theme.font_size / 16;
        app->width = 32 + 12 + 480 + provisional;
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        assert(cui_bounds(app->ui, bridge_node(app, p.command)->id).w == provisional);
        assert(cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const cui_rect a = cui_bounds(app->ui, bridge_node(app, reading)->id);
        const cui_rect b = cui_bounds(app->ui, bridge_node(app, tools)->id);
        assert(a.y == b.y && b.w == 116);
    }
    app->width = intrinsic ? 1040 : 532;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    if (intrinsic) {
        assert(cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    }
    if (role == CUI_BRIDGE_COMMAND_EMPTY_V1) {
        cui_bridge_notification_v1 next_event;
        uint32_t needed;
        char payload[32];
        while (poll(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &next_event, payload, sizeof payload,
                    &needed) == CUI_BRIDGE_OK)
            assert(!strcmp(payload, "no matching results") &&
                   next_event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND);
    }
    empty(&p);
    const cui_id reading_id = bridge_node(app, reading)->id;
    const cui_id tools_id = bridge_node(app, tools)->id;
    const cui_id layout_id = bridge_node(app, layout)->id;
    const cui_rect left = cui_bounds(app->ui, reading_id), right = cui_bounds(app->ui, tools_id);
    const cui_rect wide = cui_bounds(app->ui, layout_id);
    if (!(wide.w > 450 && right.w == 116 && left.y == right.y)) {
        const cui_rect frame = cui_bounds(app->ui, bridge_node(app, p.command)->id);
        fprintf(
            stderr,
            "Command %u at %.2f: frame %.2f, slot %.2f, left (%.2f, %.2f), right (%.2f, %.2f)\n",
            role, app->width, frame.w, wide.w, left.w, left.y, right.w, right.y);
    }
    assert(wide.w > 450 && right.w == 116 && left.y == right.y);
    assert(left.x == wide.x + 6 && right.x == left.x + left.w + 12);
    assert(left.w + right.w + 12 + 6 + 8 == wide.w);
    const cui_text_view_state *view = &bridge_node(app, description)->text_view->state;
    assert(view->viewport.w == left.w);
    const float initial_height = view->height;

    app->width = intrinsic ? 800 : 292;
    if (!nested)
        assert(cui_bridge_set_visual_size(app, p.command, 260, 240) == CUI_BRIDGE_OK);
    const cui_id button_id = bridge_node(app, button)->id;
    cui_focus(app->ui, button_id);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    if (intrinsic) {
        assert(cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    }
    const cui_rect top = cui_bounds(app->ui, reading_id), bottom = cui_bounds(app->ui, tools_id);
    const cui_rect narrow = cui_bounds(app->ui, layout_id);
    assert(narrow.w < wide.w && top.x == narrow.x + 6 && bottom.x == top.x);
    assert(bottom.y == top.y + top.h + 12 && top.w == narrow.w - 6 - 8 && bottom.w == top.w);
    assert(view->viewport.w == top.w && view->height > initial_height);
    assert(cui_focused(app->ui) == button_id);
    const cui_bridge_notification_v1 event = next(&p, 0, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, button));
    cui_bridge_notification_v1 other;
    uint32_t needed;
    char payload[32];
    assert(poll(&p, 0, &other, payload, sizeof payload, &needed) == CUI_BRIDGE_EMPTY);
    if (role == CUI_BRIDGE_COMMAND_EMPTY_V1) {
        const cui_rect list =
            cui_bounds(app->ui, cui_command_list_id(bridge_node(app, p.command)->id));
        const cui_rect target = cui_bounds(app->ui, button_id);
        assert(list.h == 116 + 2 * truncf(4 * app->theme.font_size / 16));
        assert(target.y >= list.y && target.y + target.h <= list.y + list.h);
        const float x = target.x + target.w * .5f, y = target.y + target.h * .5f;
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const cui_bridge_notification_v1 click = next(&p, 0, "");
        assert(click.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(click.node, button));
        assert(poll(&p, 0, &other, payload, sizeof payload, &needed) == CUI_BRIDGE_EMPTY);
    }

    app->width = intrinsic ? 1040 : 532;
    if (!nested)
        assert(cui_bridge_set_visual_size(app, p.command, 500, 240) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    if (intrinsic) {
        assert(cui_get_redraw_schedule(app->ui).immediate);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    }
    assert(cui_bounds(app->ui, reading_id).w == left.w);
    assert(cui_bounds(app->ui, tools_id).x == right.x);
    assert(view->height == initial_height && cui_focused(app->ui) == button_id);
    assert(poll(&p, 0, &other, payload, sizeof payload, &needed) == CUI_BRIDGE_EMPTY);
    if (role == CUI_BRIDGE_COMMAND_EMPTY_V1) {
        assert(cui_bridge_set_visual_size(app, p.command, 500, 90) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        const cui_rect capped =
            cui_bounds(app->ui, cui_command_list_id(bridge_node(app, p.command)->id));
        assert(capped.h == 90);
        assert(poll(&p, 0, &other, payload, sizeof payload, &needed) == CUI_BRIDGE_EMPTY);
    }
    cui_bridge_destroy(app);
}

static cui_id command_active_option(const palette *p, cui_id owner) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(p->app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == owner)
            return cui_semantic_active_option_v1(p->app->ui, i);
    return 0;
}

static void slots_loading_and_input(void) {
    palette p = create(12);
    cui_bridge_node header = command_slot(&p, CUI_BRIDGE_COMMAND_HEADER_V1, "Header");
    cui_bridge_node footer = command_slot(&p, CUI_BRIDGE_COMMAND_FOOTER_V1, "Footer");
    cui_bridge_node no_results = command_slot(&p, CUI_BRIDGE_COMMAND_EMPTY_V1, "Empty");
    cui_bridge_node input, help, retry, out = p.first;
    assert(cui_bridge_command_slot_create_v1(p.app, p.command, CUI_BRIDGE_COMMAND_EMPTY_V1,
                                             "Duplicate", &out) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_slot_create_v1(p.app, p.first, CUI_BRIDGE_COMMAND_FOOTER_V1,
                                             "Not a palette", &out) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_slot_create_v1(p.app, p.command, 0, "Invalid", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(same(out, p.first));
    assert(cui_bridge_node_create(p.app, header, CUI_BRIDGE_INPUT, "Reference", &input) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, footer, CUI_BRIDGE_BUTTON, "Help", &help) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(p.app, no_results, CUI_BRIDGE_BUTTON, "Retry", &retry) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, help, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, retry, "Retry") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(p.app, p.command, -1, 180) == CUI_BRIDGE_OK);
    cui_bridge_node_record *command = bridge_node(p.app, p.command);
    cui_id help_id = bridge_node(p.app, help)->id, retry_id = bridge_node(p.app, retry)->id;
    cui_id input_id = bridge_node(p.app, input)->id;
    cui_id list_id = cui_command_list_id(command->id);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(command_semantic(&p, help_id) && !command_semantic(&p, retry_id));
    selected_item(&p, p.first);
    empty(&p);

    cui_bridge_rect top, bottom, row;
    assert(cui_bridge_node_bounds(p.app, input, &top) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, help, &bottom) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &row) == CUI_BRIDGE_OK);
    assert(top.y + top.height < row.y && row.y + row.height < bottom.y);
    float wide_row = row.width;
    p.app->width = 420;
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &row) == CUI_BRIDGE_OK);
    assert(row.width < wide_row && row.width > 350);

    /* The authored Input's keys do not move, submit or clear the search. */
    cui_focus(p.app->ui, input_id);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(p.app->ui) == input_id);
    selected_item(&p, p.first);
    empty(&p);

    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    key(&p, CUI_BRIDGE_KEY_TAB);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(p.app->ui) == help_id);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, help));
    empty(&p);

    assert(cui_bridge_command_set_loading_v1(p.app, p.command, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_set_loading_v1(p.app, help, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_loading_v1(p.app, p.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    const cui_semantic *panel = command_semantic(&p, command->id);
    const cui_semantic *list = command_semantic(&p, list_id);
    assert(panel && panel->details.busy && list && list->details.busy);
    assert(command->command_state.row_count == 2);
    empty(&p);
    click_item(&p, p.second);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);

    assert(cui_bridge_set_text(p.app, p.command, "missing") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    event = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "missing");
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND);
    assert(event.payload.command.reason == CUI_BRIDGE_COMMAND_QUERY_V1);
    assert(!event.payload.command.related.slot && same(event.legacy.selected, p.second));
    assert(!command_semantic(&p, retry_id));
    cui_focus(p.app->ui, input_id);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_edit_get_text(command->edit).length == sizeof "missing" - 1);
    empty(&p);
    assert(cui_bridge_command_set_loading_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    list = command_semantic(&p, list_id);
    assert(list && !list->details.busy && command_semantic(&p, retry_id));
    assert(cui_queue_accessibility_action(p.app->ui, retry_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    event = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, retry));
    empty(&p);

    assert(cui_bridge_set_disabled(p.app, p.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!cui_accessibility_action_supported(p.app->ui, retry_id, CUI_ACCESSIBILITY_ACTIVATE));
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);

    assert(cui_bridge_node_remove(p.app, no_results) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, retry, &row) == CUI_BRIDGE_STALE_HANDLE);
    (void)command_slot(&p, CUI_BRIDGE_COMMAND_EMPTY_V1, "Replacement empty");
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!command_semantic(&p, retry_id));
    assert(cui_bridge_node_remove(p.app, p.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(p.app, help, &row) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_bounds(p.app, header, &row) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(p.app);
}

static cui_bridge_status poll_cancel(const palette *p, uint64_t extra,
                                     cui_bridge_notification_v1 *out, const char *expected_text) {
    cui_bridge_collection_notification_v1 record;
    char text[4097];
    uint32_t required, selected;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        p->app, sizeof record, CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2 | extra, &record, text,
        sizeof text, &required, NULL, 0, &selected, NULL);
    if (status == CUI_BRIDGE_OK) {
        assert(record.struct_size == sizeof record && record.schema_version == 1);
        assert(required == strlen(expected_text) + 1 && !strcmp(text, expected_text));
        assert(!selected);
        *out = record.notification;
    }
    return status;
}

static cui_bridge_notification_v1 cancel_at(const palette *p, uint32_t index) {
    cui_bridge_notification_v1 event;
    assert(poll_cancel(p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, "") == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_REQUEST && event.node_kind == CUI_BRIDGE_COMMAND);
    assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_REQUEST && same(event.legacy.node, p->command));
    assert(same(event.node, p->command) && !event.legacy.selected.slot && !event.legacy.value);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence &&
           event.frame_sequence == event.legacy.frame_sequence);
    assert(event.payload.command_cancel.source == CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1);
    assert(event.payload.command_cancel.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    assert(event.payload.command_cancel.event_index == index);
    return event;
}

static void cancel_order_and_compatibility(void) {
    palette p = create(12);
    cui_bridge_notification_v1 event;
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.second, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 1) == CUI_BRIDGE_OK);
    cui_bridge_node footer = command_slot(&p, CUI_BRIDGE_COMMAND_FOOTER_V1, "Actions");
    cui_bridge_node help;
    assert(cui_bridge_node_create(p.app, footer, CUI_BRIDGE_BUTTON, "Help", &help) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(p.app, help, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_focus(p.app->ui, bridge_node(p.app, help)->id);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);

    focus_query(&p);
    assert(cui_bridge_set_text(p.app, p.command, "open") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "open"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.first, CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_event_consumed(p.app->ui, 0) && !cui_event_consumed(p.app->ui, 1) &&
           !cui_event_consumed(p.app->ui, 2));
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    assert(poll_cancel(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, "") == CUI_BRIDGE_OK);
    payload(event, CUI_BRIDGE_COMMAND_QUERY_V1, p.command, p.first,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(cancel_at(&p, 1).frame_sequence == event.frame_sequence);
    assert(cancel_at(&p, 2).frame_sequence == event.frame_sequence);
    selected_item(&p, p.first);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 1) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(p.app, p.command, 1) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(p.app);
}

static void cancel_capacity_and_stale_origin(void) {
    palette p = create(1);
    focus_query(&p);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 1) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_CAPACITY);
    (void)cancel_at(&p, 0);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event;
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, p.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(poll_cancel(&p, 0, &event, "") == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(p.app);
}

static void cancel_dialog_policy_and_focus(void) {
    palette background = create(8);
    palette modal = {.app = background.app};
    cui_bridge_app *app = modal.app;
    cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    cui_bridge_node trigger, dialog;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "Search workspace", &trigger) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, trigger, "Search workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DIALOG, "Workspace", &dialog) ==
           CUI_BRIDGE_OK);
    const cui_bridge_dialog_config_v1 placement = {.flags = CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof placement, &placement) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, dialog, CUI_BRIDGE_COMMAND, "Search", &modal.command) ==
           CUI_BRIDGE_OK);
    modal.first = action(&modal, modal.command, "Open");
    assert(cui_bridge_command_set_cancel_requests_v1(app, modal.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_cancel_requests_v1(app, background.command, 1) == CUI_BRIDGE_OK);
    focus_query(&background);
    key(&background, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    (void)cancel_at(&background, 0); /* Only the submitted background palette can request. */
    cui_bridge_notification_v1 event;
    assert(poll_cancel(&modal, 0, &event, "") == CUI_BRIDGE_EMPTY);

    cui_id opener = bridge_node(app, trigger)->id;
    cui_focus(app->ui, opener);
    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, modal.command, -1, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect row;
    assert(cui_bridge_command_item_bounds(app, modal.command, modal.first, &row) == CUI_BRIDGE_OK);
    float wide = row.width;
    app->width = 352;
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(app, modal.command, modal.first, &row) == CUI_BRIDGE_OK);
    assert(row.width > 240 && row.width < wide);
    focus_query(&modal);
    key(&modal, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    (void)cancel_at(&modal, 0);
    assert(poll_cancel(&modal, CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, &event, "") == CUI_BRIDGE_EMPTY);
    uint32_t open = 0;
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && open);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK); /* Decline the first request. */
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && open);
    key(&modal, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    (void)cancel_at(&modal, 0);
    assert(cui_bridge_dialog_close_v1(app, dialog, CUI_BRIDGE_SURFACE_CANCELLED) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(poll_cancel(&modal, CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, &event, "") == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE && same(event.node, dialog));
    assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE);
    assert(event.payload.dialog_close.result == CUI_BRIDGE_SURFACE_CANCELLED);
    assert(cui_bridge_get_open(app, dialog, &open) == CUI_BRIDGE_OK && !open);
    assert(cui_focused(app->ui) == opener);
    assert(poll_cancel(&modal, 0, &event, "") == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_action(const palette *p, cui_bridge_collection_notification_v1 *out,
                                     char *text, uint32_t capacity, uint32_t *required) {
    uint32_t selected;
    return cui_bridge_poll_collection_notification_v2(
        p->app, sizeof *out, CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2, out, text, capacity, required,
        NULL, 0, &selected, NULL);
}

static void expect_action(const palette *p, cui_bridge_node item, uint64_t id, uint8_t source,
                          uint16_t index) {
    cui_bridge_collection_notification_v1 record;
    char text[1] = {1};
    uint32_t required;
    assert(poll_action(p, &record, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(required == 1 && !text[0]);
    cui_bridge_notification_v1 event = record.notification;
    assert(event.frame_sequence && event.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_ACTION);
    const cui_bridge_command_action_notice_v1 notice = event.payload.command_action;
    assert(notice.action == id);
    event.payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND;
    event.payload.command =
        (cui_bridge_command_notice_v1){notice.related, CUI_BRIDGE_COMMAND_ACTIVATE_V1,
                                       notice.source, notice.flags, notice.event_index};
    payload(event, CUI_BRIDGE_COMMAND_ACTIVATE_V1, item, p->command, source, index);
}

static void action_snapshots_and_legacy_views(void) {
    const uint64_t old_id = UINT64_C(0xf123456789abcde0), new_id = UINT64_C(0xe123456789abcde0);
    /* Exact UTF-8 bytes for é, Ctrl+É and ⌘O across compiler source encodings. */
    char letter[] = "\xc3\xa9";
    const char ctrl_shortcut[] = "Ctrl+\xc3\x89";
    const char mac_shortcut[] = "\xe2\x8c\x98O";
    palette p = create(8);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2);
    assert(cui_core_dispatch_capacity() <= (size_t)UINT16_MAX + 1);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, old_id, CUI_BRIDGE_MOD_CTRL, 0,
                                                 letter, sizeof letter - 1) == CUI_BRIDGE_OK);
    memset(letter, 0, sizeof letter);
    focus_query(&p);
    assert(painted_text(ctrl_shortcut));
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, new_id, CUI_BRIDGE_MOD_CTRL, 0,
                                                 "\xff", 1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, 0, 0, 0, "F", 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, new_id, 0, CUI_BRIDGE_KBD_PLAIN_V1,
                                                 "F", 1) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.command, old_id, 0, 0, NULL, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK && painted_text(ctrl_shortcut));
    empty(&p);

    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, new_id, CUI_BRIDGE_MOD_META,
                                                 CUI_BRIDGE_KBD_MAC_SYMBOLS_V1, "o",
                                                 1) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 untouched, record;
    memset(&untouched, 0x5a, sizeof untouched);
    memcpy(&record, &untouched, sizeof record);
    uint32_t required = 0;
    assert(poll_action(&p, &record, NULL, 0, &required) == CUI_BRIDGE_CAPACITY);
    assert(required == 1 && !memcmp(&untouched, &record, sizeof record));
    expect_action(&p, p.first, old_id, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    empty(&p);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(painted_text(mac_shortcut) && !painted_text(ctrl_shortcut));
    expect_action(&p, p.first, new_id, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 plain = next(&p, 0, "");
    assert(plain.payload_kind == CUI_BRIDGE_PAYLOAD_NONE && same(plain.node, p.first));
    cui_bridge_event click;
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event(p.app, &click) == CUI_BRIDGE_OK &&
           click.type == CUI_BRIDGE_EVENT_CLICK && same(click.node, p.first));
    empty(&p);

    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, 0, 0, 0, NULL, 0) ==
           CUI_BRIDGE_OK);
    expect_action(&p, p.first, new_id, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK && !painted_text(mac_shortcut));
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void grouped_actions_and_stale_handles(void) {
    palette p = create(8);
    const uint64_t id = UINT64_C(0x1020304050607080);
    cui_bridge_node group = command_group(&p, "Account actions");
    cui_bridge_node cmd = action(&p, group, "Manage billing");
    cui_bridge_node content;
    assert(cui_bridge_command_item_set_action_v1(p.app, group, id, 0, 0, NULL, 0) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_item_set_action_v1(p.app, cmd, id, 0, 0, "F8", 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_content_create_v1(p.app, cmd, 0, "Currency", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!painted_text("F8"));
    assert(cui_bridge_set_disabled(p.app, group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    click_item(&p, cmd);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    assert(cui_bridge_set_disabled(p.app, group, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    click_item(&p, cmd);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            cmd, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    expect_action(&p, cmd, id, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    cui_id current = bridge_node(p.app, cmd)->id;
    assert(cui_queue_accessibility_action(p.app->ui, current, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    expect_action(&p, cmd, id, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(cui_queue_accessibility_action(p.app->ui, current, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, cmd) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_set_action_v1(p.app, cmd, id, 0, 0, NULL, 0) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_node replacement = action(&p, group, "Manage access");
    assert(replacement.slot == cmd.slot && !same(replacement, cmd));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    click_item(&p, replacement);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    (void)next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, replacement,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void action_event_capacity(void) {
    palette p = create(1);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.first, 1, 0, 0, NULL, 0) ==
           CUI_BRIDGE_OK);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_CAPACITY);
    expect_action(&p, p.first, 1, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static cui_bridge_node separator(const palette *p, cui_bridge_node before, const char *key) {
    cui_bridge_node result;
    assert(cui_bridge_command_separator_create_v1(p->app, p->command, before, key, &result) ==
           CUI_BRIDGE_OK);
    return result;
}

static void flat_separators_layout_and_activation(void) {
    palette p = create(12);
    cui_bridge_node_record *command = bridge_node(p.app, p.command);
    cui_id first_row = cui_command_row_id(command->id, (cui_command_index){0, 0});
    cui_id second_row = cui_command_row_id(command->id, (cui_command_index){0, 1});
    cui_bridge_node leading = separator(&p, p.first, "leading");
    cui_bridge_node middle = separator(&p, p.second, "between actions");
    cui_bridge_node adjacent = separator(&p, p.second, "also between actions");
    cui_bridge_node trailing = separator(&p, (cui_bridge_node){0}, "trailing");
    assert(cui_bridge_command_item_set_action_v1(p.app, p.second, 42, 0, 0, NULL, 0) ==
           CUI_BRIDGE_OK);

    cui_bridge_node out = trailing;
    assert(cui_bridge_command_separator_create_v1(p.app, p.first, p.second, "bad owner", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_separator_create_v1(p.app, p.command, (cui_bridge_node){0, 1},
                                                  "bad reference",
                                                  &out) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_command_separator_create_v1(p.app, p.command, p.first, "trailing", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_item_content_create_v1(p.app, middle, 0, "bad content", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(p.app, middle, CUI_BRIDGE_LABEL, "bad child", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(same(out, trailing));
    assert(cui_bridge_command_item_set_action_v1(p.app, middle, 2, 0, 0, NULL, 0) ==
           CUI_BRIDGE_INVALID_STATE);

    focus_query(&p);
    const cui_command_state *state = &command->command_state;
    assert(state->row_count == 3 && state->matched_count == 2);
    assert(state->rows[1].kind == CUI_COMMAND_ROW_SEPARATOR && state->rows[1].height > 0);
    const cui_semantic *first = command_semantic(&p, first_row);
    const cui_semantic *second = command_semantic(&p, second_row);
    assert(first && first->role == CUI_ROLE_OPTION && first->details.pos_in_set == 1 &&
           first->details.set_size == 2);
    assert(second && second->role == CUI_ROLE_OPTION && second->details.pos_in_set == 2 &&
           second->details.set_size == 2);
    assert(!command_semantic(&p, bridge_node(p.app, leading)->id));
    assert(!command_semantic(&p, bridge_node(p.app, middle)->id));

    cui_bridge_rect above, below, unused;
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &above) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &below) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, middle, &unused) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    const float top_of_gap = above.y + above.height;
    assert(fabsf(below.y - top_of_gap - state->rows[1].height) < .01f);
    size_t lines = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.h == 1 && cmd->bounds.w >= above.width &&
            cmd->bounds.y >= top_of_gap && cmd->bounds.y + 1 <= below.y)
            ++lines;
    }
    assert(lines == 1);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    expect_action(&p, p.second, 42, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    empty(&p);

    const float x = above.x + above.width / 2, y = (top_of_gap + below.y) / 2;
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(p.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    const cui_id divider_id = bridge_node(p.app, middle)->id;
    assert(!cui_accessibility_action_supported(p.app->ui, divider_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(p.app->ui, divider_id, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    selected_item(&p, p.second);

    assert(cui_bridge_set_text(p.app, p.command, "résumé") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.second, CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    assert(state->row_count == 1 && state->rows[0].kind == CUI_COMMAND_ROW_ITEM);
    assert(command_semantic(&p, second_row));
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &below) == CUI_BRIDGE_OK);
    empty(&p);

    assert(cui_bridge_set_text(p.app, p.command, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    (void)next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    (void)next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    assert(state->row_count == 3);
    assert(cui_bridge_node_remove(p.app, middle) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(state->row_count == 3);
    click_item(&p, p.second);
    assert(cui_bridge_node_remove(p.app, adjacent) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(state->row_count == 2 && command_semantic(&p, second_row));
    (void)next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    expect_action(&p, p.second, 42, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    assert(cui_bridge_command_separator_create_v1(p.app, p.command, adjacent, "stale", &out) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_remove(p.app, p.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, trailing) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(p.app);
}

static void grouped_separators_and_capacity(void) {
    palette p = create(8);
    assert(cui_bridge_node_remove(p.app, p.first) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(p.app, p.second) == CUI_BRIDGE_OK);
    (void)separator(&p, (cui_bridge_node){0}, "leading spacer");
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    const cui_command_state *state = &bridge_node(p.app, p.command)->command_state;
    assert(state->row_count == 0 && painted_text("No results found."));
    selected_item(&p, (cui_bridge_node){0});
    empty(&p);
    cui_bridge_node builds = command_group(&p, "Build");
    cui_bridge_node build = action(&p, builds, "Build preview");
    cui_bridge_node deploys = command_group(&p, "Deploy");
    cui_bridge_node deploy = action(&p, deploys, "Deploy preview");
    cui_bridge_node out = deploy;
    assert(cui_bridge_command_separator_create_v1(p.app, p.command, deploy, "nested", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(same(out, deploy));
    cui_bridge_node middle = separator(&p, deploys, "between groups");
    assert(cui_bridge_command_item_set_action_v1(p.app, deploy, 64, 0, 0, NULL, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(state->row_count == 5 && state->rows[2].kind == CUI_COMMAND_ROW_SEPARATOR);
    cui_command_index index;
    assert(cui_command_selected(state, &index) && index.section == 0 && index.row == 0);
    selected_item(&p, build);
    assert(cui_queue_accessibility_action(p.app->ui, bridge_node(p.app, deploy)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            deploy, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    expect_action(&p, deploy, 64, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(cui_command_selected(state, &index) && index.section == 1 && index.row == 0);
    empty(&p);

    for (size_t i = 6; i < BRIDGE_GROUP_MAX_ITEMS; ++i) {
        char label[32];
        snprintf(label, sizeof label, "trailing spacer %zu", i);
        (void)separator(&p, (cui_bridge_node){0}, label);
    }
    assert(cui_bridge_command_separator_create_v1(p.app, p.command, deploys, "one more", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_create(p.app, builds, CUI_BRIDGE_ITEM, "one more", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(same(out, deploy));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(state->row_count == 5);
    assert(cui_bridge_node_remove(p.app, middle) == CUI_BRIDGE_OK);
    (void)action(&p, builds, "Build release");
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(state->row_count == 5);
    selected_item(&p, deploy);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static bool command_frame_bordered(const palette *p, cui_id id) {
    cui_rect bounds = cui_bounds(p->app->ui, id);
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *cmd = &submitted.commands[i];
        if (cmd->type == CUI_DRAW_BORDER && cmd->bounds.x == bounds.x &&
            cmd->bounds.y == bounds.y && cmd->bounds.w == bounds.w && cmd->bounds.h == bounds.h)
            return true;
    }
    return false;
}

static void externally_filtered_results(void) {
    palette p = create(8);
    cui_id group = bridge_node(p.app, p.command)->id;
    cui_id input = cui_command_input_id(group);
    cui_bridge_rect row;
    assert(command_frame_bordered(&p, group));
    assert(cui_bridge_command_set_presentation_v1(p.app, p.first, 0) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_presentation_v1(p.app, p.command, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    focus_query(&p);
    assert(cui_bridge_queue_text(p.app, "résumé") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé"), CUI_BRIDGE_COMMAND_SELECTION_V1,
            p.command, p.second, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &row) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_presentation_v1(p.app, p.command,
                                                  CUI_BRIDGE_COMMAND_DISABLE_FILTER_V1 |
                                                      CUI_BRIDGE_COMMAND_BORDERLESS_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    assert(cui_focused(p.app->ui) == input && !command_frame_bordered(&p, group));
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &row) == CUI_BRIDGE_OK);
    selected_item(&p, p.second);
    assert(cui_bridge_queue_text(p.app, " more") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé more"), CUI_BRIDGE_COMMAND_SELECTION_V1,
            p.command, p.first, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé more"), CUI_BRIDGE_COMMAND_QUERY_V1,
            p.command, p.first, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    empty(&p);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.first, &row) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &row) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_presentation_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    empty(&p);
    assert(cui_focused(p.app->ui) == input && command_frame_bordered(&p, group));
    assert(cui_bridge_command_item_bounds(p.app, p.command, p.second, &row) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_destroy(p.app);
}

static void externally_filtered_refresh_keeps_item_identity(void) {
    palette p = create(8);
    assert(cui_bridge_command_set_presentation_v1(
               p.app, p.command, CUI_BRIDGE_COMMAND_DISABLE_FILTER_V1) == CUI_BRIDGE_OK);
    cui_bridge_node third = action(&p, p.command, "Settings");
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);
    cui_id removed = bridge_node(p.app, p.first)->id;
    cui_id retained = bridge_node(p.app, p.second)->id;
    assert(command_semantic(&p, retained));
    click_item(&p, p.first);
    assert(cui_bridge_node_remove(p.app, p.first) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(!command_semantic(&p, removed) && command_semantic(&p, retained));
    selected_item(&p, p.second);
    empty(&p);

    assert(cui_bridge_command_set_presentation_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(command_semantic(&p, retained));
    click_item(&p, third);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            third, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, third,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void quick_action_focus_and_events(void) {
    palette p = create(8);
    cui_bridge_node_record *command = bridge_node(p.app, p.command);
    cui_id group = command->id;
    cui_id input = cui_command_input_id(group);
    assert(cui_bridge_command_set_cancel_requests_v1(p.app, p.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_item_set_action_v1(p.app, p.second, 42, 0, 0, NULL, 0) ==
           CUI_BRIDGE_OK);
    focus_query(&p);
    assert(cui_queue_event(
        p.app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = input}));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_queue_event(p.app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_UPDATE,
                                                  .composition_target = input,
                                                  .text_data = "draft",
                                                  .text_length = 5,
                                                  .composition_cursor = 5}));
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(command->command_state.input.composition &&
           command->command_state.input.composition->active);

    assert(cui_bridge_command_set_presentation_v1(
               p.app, p.command, CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1) == CUI_BRIDGE_OK);
    assert(cui_queue_event(p.app->ui, (cui_event){.type = CUI_EVENT_COMPOSITION_COMMIT,
                                                  .composition_target = input,
                                                  .text_data = "stale",
                                                  .text_length = 5}));
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_queue_text(p.app, "also stale") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    const cui_semantic *semantic = command_semantic(&p, group);
    assert(!command_semantic(&p, input) && semantic && semantic->details.focusable);
    assert(cui_focused(p.app->ui) == group);
    assert(!command->command_state.input.composition);
    char query[32];
    uint32_t needed;
    assert(cui_bridge_get_text(p.app, p.command, query, sizeof query, &needed) == CUI_BRIDGE_OK);
    assert(!query[0]);
    cui_bridge_notification_v1 event;
    assert(poll_cancel(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, "") == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_text(p.app, p.command, "résumé") == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    event = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "résumé");
    payload(event, CUI_BRIDGE_COMMAND_SELECTION_V1, p.command, p.second,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    expect_action(&p, p.second, 42, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    expect_action(&p, p.second, 42, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2);
    assert(cancel_at(&p, 3).frame_sequence == event.frame_sequence);
    assert(!cui_event_consumed(p.app->ui, 3));
    empty(&p);
    selected_item(&p, p.second);
    click_item(&p, p.second);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    expect_action(&p, p.second, 42, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    assert(cui_focused(p.app->ui) == group);

    assert(cui_bridge_command_set_presentation_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_queue_text(p.app, "old route") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    semantic = command_semantic(&p, input);
    assert(cui_focused(p.app->ui) == input && semantic && semantic->role == CUI_ROLE_TEXTBOX);
    assert(poll_cancel(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, "") == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_get_text(p.app, p.command, query, sizeof query, &needed) == CUI_BRIDGE_OK);
    assert(!strcmp(query, "résumé"));
    selected_item(&p, p.second);
    key(&p, CUI_BRIDGE_KEY_ESCAPE);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_event_consumed(p.app->ui, 0));
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void quick_actions_leave_slot_focus_alone(void) {
    palette p = create(8);
    cui_bridge_node footer = command_slot(&p, CUI_BRIDGE_COMMAND_FOOTER_V1, "Actions footer");
    cui_bridge_node help;
    assert(cui_bridge_node_create(p.app, footer, CUI_BRIDGE_BUTTON, "Help", &help) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_id help_id = bridge_node(p.app, help)->id;
    cui_focus(p.app->ui, help_id);
    assert(cui_bridge_command_set_presentation_v1(
               p.app, p.command, CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(p.app->ui) == help_id);
    cui_bridge_notification_v1 event = next(&p, 0, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, help));
    empty(&p);
    cui_id group = bridge_node(p.app, p.command)->id;
    cui_focus(p.app->ui, group);
    assert(cui_bridge_set_disabled(p.app, p.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_presentation_v1(p.app, p.command, 0) == CUI_BRIDGE_OK);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(p.app, .016f) == CUI_BRIDGE_OK);
    cui_id input = cui_command_input_id(group);
    const cui_semantic *semantic = command_semantic(&p, input);
    assert(cui_focused(p.app->ui) != input && (!semantic || semantic->disabled));
    empty(&p);
    cui_bridge_destroy(p.app);
}

static void owner_highlight_on_rebuilt_results(void) {
    palette p = create(16);
    cui_bridge_app *app = p.app;
    cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    cui_bridge_node group = command_group(&p, "Reports");
    cui_bridge_node export = action(&p, group, "Export report");
    cui_bridge_node publish = action(&p, group, "Publish report");
    cui_bridge_node other;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COMMAND, "Other", &other) == CUI_BRIDGE_OK);
    cui_bridge_node foreign = action(&p, other, "Foreign item");
    assert(cui_bridge_command_set_highlight_v1(app, root, p.first) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, p.second) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, publish) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, group) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, foreign) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    selected_item(&p, p.first);
    assert(cui_bridge_set_text(app, p.command, "report") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    /* Query-driven notifications retain the observation at their dispatch point. */
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "report"), CUI_BRIDGE_COMMAND_SELECTION_V1,
            p.command, export, CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "report"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            export, CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1, UINT32_MAX);
    selected_item(&p, publish);
    const cui_id publish_id = bridge_node(app, publish)->id;
    const cui_id export_id = bridge_node(app, export)->id;
    const cui_semantic *selected = command_semantic(&p, publish_id);
    const cui_semantic *other_option = command_semantic(&p, export_id);
    assert(selected && selected->details.selected && selected->details.pos_in_set == 2 &&
           selected->details.set_size == 2 && other_option && !other_option->details.selected);
    focus_query(&p);
    cui_id search_id = cui_command_input_id(bridge_node(app, p.command)->id);
    assert(command_active_option(&p, search_id) == publish_id);
    empty(&p);

    assert(cui_bridge_command_set_highlight_v1(app, p.command, (cui_bridge_node){0}) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    assert(!command_semantic(&p, publish_id)->details.selected);
    assert(!command_semantic(&p, export_id)->details.selected);
    assert(!command_active_option(&p, search_id));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    assert(cui_bridge_command_set_highlight_v1(app, p.command, p.first) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});

    assert(cui_bridge_command_set_highlight_v1(app, p.command, export) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    assert(command_semantic(&p, export_id)->disabled &&
           !command_semantic(&p, export_id)->details.selected);
    assert(cui_bridge_set_disabled(app, group, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, p.command, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, publish) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    assert(cui_bridge_set_disabled(app, p.command, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, publish);
    empty(&p);

    assert(cui_bridge_command_set_highlight_v1(app, p.command, export) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, export) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = action(&p, group, "Copy report");
    assert(replacement.slot == export.slot && !same(replacement, export));
    assert(cui_bridge_command_set_highlight_v1(app, p.command, export) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, (cui_bridge_node){0});
    empty(&p);
    focus_query(&p);
    key(&p, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "report"), CUI_BRIDGE_COMMAND_SELECTION_V1,
            p.command, publish, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, publish,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    empty(&p);
    cui_bridge_destroy(app);
}

static void owner_reveal_keeps_routed_row_activation(void) {
    palette p = create(16);
    cui_bridge_app *app = p.app;
    assert(cui_bridge_set_visual_size(app, p.command, 320, 95) == CUI_BRIDGE_OK);
    cui_bridge_node last;
    char name[24];
    for (unsigned i = 0; i < 20; ++i) {
        snprintf(name, sizeof name, "Result %u", i);
        last = action(&p, p.command, name);
    }
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect row;
    assert(cui_bridge_command_item_bounds(app, p.command, last, &row) == CUI_BRIDGE_INVALID_STATE);
    cui_id command = bridge_node(app, p.command)->id;
    cui_id first_row = cui_command_row_id(command, (cui_command_index){0, 0});
    assert(cui_bridge_command_set_highlight_v1(app, p.command, last) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, first_row, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    empty(&p);
    selected_item(&p, p.first);

    click_item(&p, p.second);
    assert(cui_bridge_command_set_highlight_v1(app, p.command, last) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            p.second, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.second,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    selected_item(&p, p.second);
    empty(&p);

    assert(cui_bridge_command_set_highlight_v1(app, p.command, last) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, last);
    assert(cui_bridge_command_item_bounds(app, p.command, last, &row) == CUI_BRIDGE_OK);
    cui_rect list = cui_bounds(app->ui, cui_command_list_id(command));
    assert(row.y >= list.y && row.y + row.height <= list.y + list.h);
    assert(bridge_node(app, p.command)->command_state.scroll.y > 0);
    /* Scrolling under the stationary pointer must not silently replace the highlight. */
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    selected_item(&p, last);
    empty(&p);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, row.x + 20, row.y - 5) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 hover = next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "");
    assert(hover.payload.command.reason == CUI_BRIDGE_COMMAND_SELECTION_V1 &&
           !same(hover.payload.command.related, last));
    empty(&p);
    cui_bridge_destroy(app);
}

static void owner_focus_after_input_and_layout(void) {
    palette p = create(16);
    cui_bridge_app *app = p.app;
    cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    cui_bridge_node help, pane, filler, quick;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "Help", &help) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, help, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SCROLLABLE, "Pane", &pane) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, pane, 430, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, pane, 430, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, pane, CUI_BRIDGE_SKELETON, "Preview", &filler) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, filler, 180, 90) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, pane, CUI_BRIDGE_COMMAND, "Quick", &quick) == CUI_BRIDGE_OK);
    cui_bridge_node send = action(&p, quick, "Send");
    assert(cui_bridge_command_set_presentation_v1(app, quick, CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_id help_id = bridge_node(app, help)->id;
    cui_id input = cui_command_input_id(bridge_node(app, p.command)->id);
    cui_id quick_id = bridge_node(app, quick)->id;
    cui_focus(app->ui, help_id);
    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_request_focus_v1(app, p.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_request_focus_v1(app, help) == CUI_BRIDGE_INVALID_STATE);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event = next(&p, 0, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, help));
    empty(&p);
    assert(cui_focused(app->ui) == input && command_semantic(&p, input)->focused);
    cui_text_input_state text_input;
    assert(cui_get_text_input_config(app->ui, &text_input) && text_input.owner == input);
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, p.first,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);

    assert(cui_bridge_queue_text(app, "open") == CUI_BRIDGE_OK);
    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, "open"), CUI_BRIDGE_COMMAND_QUERY_V1, p.command,
            p.first, CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, UINT32_MAX);
    assert(cui_focused(app->ui) == quick_id && command_semantic(&p, quick_id)->focused);
    assert(command_active_option(&p, quick_id) ==
           cui_command_row_id(quick_id, (cui_command_index){0, 0}));
    assert(!cui_get_text_input_config(app->ui, &text_input));
    key(&p, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, send, quick,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&p);

    assert(cui_bridge_set_disabled(app, quick, 1) == CUI_BRIDGE_OK);
    cui_focus(app->ui, help_id);
    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);
    assert(cui_bridge_set_disabled(app, quick, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);

    /* The previous snapshot could focus Quick, but the resized pane clips it. */
    cui_rect before = cui_bounds(app->ui, quick_id);
    assert(before.h > 0 && before.y > 0);
    assert(cui_bridge_set_visual_size(app, pane, 430, 55) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_rect clip = cui_bounds(app->ui, bridge_node(app, pane)->id);
    assert(cui_bounds(app->ui, quick_id).y >= clip.y + clip.h);
    assert(cui_focused(app->ui) == help_id);
    assert(cui_bridge_set_visual_size(app, pane, 430, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);

    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, quick) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_COMMAND, "Replacement", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == quick.slot && !same(replacement, quick));
    assert(cui_bridge_command_request_focus_v1(app, quick) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);
    empty(&p);
    cui_bridge_destroy(app);
}

static void owner_focus_respects_modal_admission(void) {
    palette background = create(16);
    cui_bridge_app *app = background.app;
    palette modal = {.app = app};
    cui_bridge_node root = {app->root, app->nodes[app->root].generation};
    cui_bridge_node dialog, help;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_DIALOG, "Workspace", &dialog) ==
           CUI_BRIDGE_OK);
    const cui_bridge_dialog_config_v1 placement = {.flags = CUI_BRIDGE_DIALOG_HIDE_CLOSE_V1};
    assert(cui_bridge_dialog_configure_v1(app, dialog, sizeof placement, &placement) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, dialog, CUI_BRIDGE_BUTTON, "Help", &help) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, help, "Help") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, dialog, CUI_BRIDGE_COMMAND, "Search", &modal.command) ==
           CUI_BRIDGE_OK);
    modal.first = action(&modal, modal.command, "Share");
    modal.second = action(&modal, modal.command, "Copy");
    cui_id help_id = bridge_node(app, help)->id;
    cui_id input = cui_command_input_id(bridge_node(app, modal.command)->id);
    assert(cui_bridge_command_request_focus_v1(app, modal.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_highlight_v1(app, modal.command, modal.second) == CUI_BRIDGE_OK);
    focus_query(&background);
    selected_item(&modal, (cui_bridge_node){0});
    assert(!command_semantic(&modal, input));

    assert(cui_bridge_set_open(app, dialog, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);
    selected_item(&modal, modal.second);
    empty(&modal);

    assert(cui_bridge_command_request_focus_v1(app, background.command) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_focused(app->ui) == help_id);
    assert(cui_bridge_command_request_focus_v1(app, modal.command) == CUI_BRIDGE_OK);
    key(&modal, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event = next(&modal, 0, "");
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && same(event.node, help));
    assert(cui_focused(app->ui) == input && command_semantic(&modal, input)->focused);
    key(&modal, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    payload(next(&modal, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1,
            modal.second, modal.command, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(&modal);
    cui_bridge_destroy(app);
}

static void check_command_surfaces(cui_draw_list_v2 list, unsigned fills, unsigned shadows) {
    unsigned actual_fills = 0, actual_shadows = 0;
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command_v2 *cmd = &list.commands[i];
        if (cmd->kind == CUI_DRAW_V2_BACKGROUND) {
            const cui_background *brush = &cmd->payload.background.brush;
            assert(brush->kind == CUI_BACKGROUND_SOLID);
            assert(brush->solid.r == .25f || brush->solid.r == .5f || brush->solid.r == .75f ||
                   brush->solid.r == 1.0f);
            actual_fills |= 1u << (unsigned)(4 * brush->solid.r);
        } else if (cmd->kind == CUI_DRAW_DROP_SHADOW) {
            const cui_drop_shadow_paint *shadow = &cmd->payload.legacy.shadow;
            assert(shadow->layer.color.r == 26 || shadow->layer.color.r == 53 ||
                   shadow->layer.color.r == 75);
            assert(shadow->caster.w > 250 && shadow->caster.h > 0);
            switch (shadow->layer.color.r) {
            case 26:
                actual_shadows |= 1u;
                break;
            case 53:
                actual_shadows |= 2u;
                break;
            case 75:
                actual_shadows |= 4u;
                break;
            }
        }
    }
    assert(actual_fills == fills && actual_shadows == shadows);
}

static const cui_draw_command *retained_command_border(cui_draw_list_v2 list, cui_rect bounds,
                                                       unsigned red) {
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *cmd = &list.commands[i];
        if (cmd->kind != CUI_DRAW_BORDER || cmd->payload.legacy.color.r != red)
            continue;
        const cui_rect actual = cmd->payload.legacy.bounds;
        if (actual.x == bounds.x && actual.y == bounds.y && actual.w == bounds.w &&
            actual.h == bounds.h)
            return &cmd->payload.legacy;
    }
    return NULL;
}

static void check_retained_command_parts(palette *p, cui_bridge_node item, cui_bridge_node group,
                                         const cui_frame_v2_options *frame) {
    cui_bridge_app *app = p->app;
    const cui_id command = bridge_node(app, p->command)->id;
    const cui_id search = cui_command_search_surface_id(command);
    const cui_id item_id = bridge_node(app, item)->id;
    const cui_command_part_style_v1 border = {.fields = CUI_COMMAND_STYLE_BORDER_V1,
                                              .border = {49, 18, 30, 255},
                                              .border_widths = {.bottom = 2}};
    cui_command_part_style_v1 corners = {.fields = CUI_COMMAND_STYLE_CORNERS_V1,
                                         .corners = {4, 5, 6, 7}};
    assert(cui_bridge_command_set_part_style_v1(app, group, CUI_COMMAND_PART_RESULT_V1, &border) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_part_style_v1(app, item, CUI_COMMAND_PART_SEARCH_V1, &border) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_command_set_part_style_v1(app, p->command, CUI_COMMAND_PART_RESULT_V1,
                                                &border) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_part_style_v1(app, p->command, CUI_COMMAND_PART_SEARCH_V1,
                                                &border) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_part_style_v1(app, item, CUI_COMMAND_PART_RESULT_V1, &corners) ==
           CUI_BRIDGE_OK);
    corners.corners.bottom_right = -1;
    assert(cui_bridge_command_set_part_style_v1(app, item, CUI_COMMAND_PART_RESULT_V1, &corners) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_background brush;
    assert(cui_background_make_solid((cui_background_color){1, 0, 0, 1}, &brush));
    assert(cui_bridge_command_set_search_background_v1(app, item, CUI_STATE_BACKGROUND_NORMAL,
                                                       &brush) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_search_background_v1(
               app, p->command, CUI_STATE_BACKGROUND_FOCUSED, &brush) == CUI_BRIDGE_OK);
    brush.solid.r = 0;
    const cui_bridge_shadow_target_v1 search_target = {sizeof search_target, 1,
                                                       CUI_BRIDGE_SHADOW_SEARCH, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, p->command, sizeof search_target, &search_target,
                                             sizeof info, &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_SEARCH &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    assert(cui_bridge_shadow_target_query_v1(app, item, sizeof search_target, &search_target,
                                             sizeof info, &info) == CUI_BRIDGE_OK &&
           !info.flags);
    cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 2, .sigma = 1, .rgba = 0x4b0000f0}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, p->command, sizeof search_target,
                                                &search_target, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    shadow.layers[0].rgba = 0xff;
    focus_query(p);
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(app, .016f, frame, &list) == CUI_BRIDGE_OK);
    const cui_draw_command *result =
        retained_command_border(list, cui_bounds(app->ui, item_id), 49);
    assert(result && result->border_edges.bottom == 2 && result->corner_radii.bottom_right == 7);
    assert(retained_command_border(list, cui_bounds(app->ui, search), 49));
    check_command_surfaces(list, (1u << 1) | (1u << 4), 4);
    const cui_rect search_bounds = cui_bounds(app->ui, search);
    unsigned search_shadows = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command_v2 *cmd = &list.commands[i];
        if (cmd->kind != CUI_DRAW_DROP_SHADOW)
            continue;
        const cui_rect caster = cmd->payload.legacy.shadow.caster;
        assert(caster.x == search_bounds.x && caster.y == search_bounds.y &&
               caster.w == search_bounds.w && caster.h == search_bounds.h);
        ++search_shadows;
    }
    assert(search_shadows == 1);
    empty(p);

    assert(cui_bridge_command_set_presentation_v1(
               app, p->command, CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .016f, frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 0);
    assert(!cui_bounds(app->ui, search).h);
    assert(cui_bridge_command_set_part_style_v1(app, item, CUI_COMMAND_PART_RESULT_V1, NULL) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_part_style_v1(app, p->command, CUI_COMMAND_PART_RESULT_V1,
                                                NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_search_background_v1(
               app, p->command, CUI_STATE_BACKGROUND_FOCUSED, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_presentation_v1(app, p->command, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .016f, frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 4);
    assert(!retained_command_border(list, cui_bounds(app->ui, item_id), 49));
    assert(retained_command_border(list, cui_bounds(app->ui, search), 49));
    assert(cui_bridge_reset_target_box_shadows_v1(app, p->command, sizeof search_target,
                                                  &search_target) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(app, .016f, frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 0);
    empty(p);
}

static void command_surfaces(void) {
    palette p = create(16);
    cui_bridge_node group = command_group(&p, "Reports");
    cui_bridge_node report = action(&p, group, "Export report");
    const cui_bridge_shadow_target_v1 root = {sizeof root, 1, CUI_BRIDGE_SHADOW_ROOT, 0};
    const cui_bridge_shadow_target_v1 main = {sizeof main, 1, CUI_BRIDGE_SHADOW_MAIN, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(p.app, report, sizeof main, &main, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_ROOT &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    assert(cui_bridge_shadow_target_query_v1(p.app, group, sizeof main, &main, sizeof info,
                                             &info) == CUI_BRIDGE_OK &&
           !(info.flags & CUI_BRIDGE_SHADOW_SUPPORTED));
    cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 2, .sigma = 1, .rgba = 0x1a0000f0}}};
    assert(cui_bridge_set_target_box_shadows_v1(p.app, p.command, sizeof main, &main, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    shadow.layers[0].rgba = 0x350000f0;
    assert(cui_bridge_set_target_box_shadows_v1(p.app, report, sizeof root, &root, sizeof shadow,
                                                &shadow) == CUI_BRIDGE_OK);
    cui_background brush;
    assert(cui_background_make_solid((cui_background_color){.25f, 0, 0, 1}, &brush));
    assert(cui_bridge_command_set_background_v1(p.app, p.command, CUI_STATE_BACKGROUND_NORMAL,
                                                &brush) == CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_background_v1(p.app, group, CUI_STATE_BACKGROUND_NORMAL,
                                                &brush) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_command_set_background_v1(p.app, p.command, CUI_STATE_BACKGROUND_SELECTED,
                                                &brush) == CUI_BRIDGE_INVALID_ARGUMENT);
    brush.solid.r = .5f;
    assert(cui_bridge_command_set_background_v1(p.app, report, CUI_STATE_BACKGROUND_SELECTED,
                                                &brush) == CUI_BRIDGE_OK);
    brush.solid.r = .75f;
    assert(cui_bridge_command_set_background_v1(p.app, report, CUI_STATE_BACKGROUND_DISABLED,
                                                &brush) == CUI_BRIDGE_OK);
    brush.solid.r = 2;
    assert(cui_bridge_command_set_background_v1(p.app, report, CUI_STATE_BACKGROUND_SELECTED,
                                                &brush) == CUI_BRIDGE_INVALID_ARGUMENT);
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .features = CUI_DRAW_V2_FEATURE_BACKGROUNDS,
                    .max_commands = 256,
                    .max_backgrounds = 8,
                    .max_pixels = 1024 * 1024,
                    .max_pixels_per_background = 1024 * 1024,
                    .cpu_bytes = 4 * 1024 * 1024,
                    .texture_bytes = 4 * 1024 * 1024,
                    .transfer_bytes = 4 * 1024 * 1024,
                    .metadata_bytes = 8192},
        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 3);
    empty(&p);
    assert(cui_bridge_command_set_highlight_v1(p.app, p.command, report) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, (1u << 1) | (1u << 2), 3);
    empty(&p);
    assert(cui_bridge_set_disabled(p.app, group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, (1u << 1) | (1u << 3), 3);

    assert(cui_bridge_set_text(p.app, p.command, "Open") == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 1);
    assert(cui_bridge_set_text(p.app, p.command, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(p.app, group, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event;
    char query[96];
    uint32_t required;
    while (poll(&p, CUI_BRIDGE_VALUE_COMMAND_V1, &event, query, sizeof query, &required) ==
           CUI_BRIDGE_OK)
        assert(event.kind != CUI_BRIDGE_NOTIFY_ACTIVATE);
    click_item(&p, report);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_SELECTION_V1, p.command,
            report, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    payload(next(&p, CUI_BRIDGE_VALUE_COMMAND_V1, ""), CUI_BRIDGE_COMMAND_ACTIVATE_V1, report,
            p.command, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(&p);
    assert(cui_bridge_reset_target_box_shadows_v1(p.app, p.command, sizeof root, &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_reset_target_box_shadows_v1(p.app, report, sizeof main, &main) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_command_set_background_v1(p.app, report, CUI_STATE_BACKGROUND_SELECTED,
                                                NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step_draw_v2(p.app, .016f, &frame, &list) == CUI_BRIDGE_OK);
    check_command_surfaces(list, 1u << 1, 0);
    empty(&p);
    check_retained_command_parts(&p, report, group, &frame);
    cui_bridge_destroy(p.app);
}

int main(void) {
    assert(cui_bridge_notification_v1_size() == sizeof(cui_bridge_notification_v1));
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_COMMAND_V1);
    query_order_and_lifetime();
    keyboard_and_old_polls();
    pointer_and_accessibility();
    full_queue_and_stale_origin();
    two_palettes_keep_independent_layout_and_events();
    grouped_user_events_and_layout();
    inherited_text_defaults();
    independent_text_roles();
    flat_item_content_preserves_legacy_click();
    custom_item_content();
    grouped_capacity();
    slots_loading_and_input();
    slots_follow_current_palette_width();
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_HEADER_V1, false, false);
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_FOOTER_V1, true, false);
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_EMPTY_V1, false, false);
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_HEADER_V1, true, true);
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_FOOTER_V1, true, true);
    slot_panes_follow_palette_resize(CUI_BRIDGE_COMMAND_EMPTY_V1, true, true);
    cancel_order_and_compatibility();
    cancel_capacity_and_stale_origin();
    cancel_dialog_policy_and_focus();
    action_snapshots_and_legacy_views();
    grouped_actions_and_stale_handles();
    action_event_capacity();
    flat_separators_layout_and_activation();
    grouped_separators_and_capacity();
    externally_filtered_results();
    externally_filtered_refresh_keeps_item_identity();
    quick_action_focus_and_events();
    quick_actions_leave_slot_focus_alone();
    owner_highlight_on_rebuilt_results();
    owner_reveal_keeps_routed_row_activation();
    owner_focus_after_input_and_layout();
    owner_focus_respects_modal_admission();
    command_surfaces();
}
