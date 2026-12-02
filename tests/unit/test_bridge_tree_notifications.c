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
    cui_bridge_node root, tree, alpha, child, beta, leaf;
} tree_fixture;

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}
static cui_bridge_node child(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                             const char *name) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, name, &node) == CUI_BRIDGE_OK);
    if (kind == CUI_BRIDGE_ITEM)
        assert(cui_bridge_set_text(app, node, name) == CUI_BRIDGE_OK);
    return node;
}
static void step(tree_fixture f) {
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_OK);
}
static tree_fixture create(uint32_t events) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_NONE,
                                  .width = 400,
                                  .height = 300,
                                  .max_events = events};
    cui_bridge_status status;
    tree_fixture f = {.app = cui_bridge_create(&options, &status)};
    assert(f.app && status == CUI_BRIDGE_OK);
    f.root = child(f.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    f.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "tree");
    f.alpha = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Alpha");
    f.child = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Child");
    f.beta = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Beta");
    f.leaf = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Leaf");
    assert(cui_bridge_set_step_status(f.app, f.child, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(f.app, f.leaf, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.alpha, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.beta, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(f.app, f.tree, f.alpha) == CUI_BRIDGE_OK);
    step(f);
    return f;
}
static cui_id part(tree_fixture f, cui_bridge_node item, bool toggle) {
    cui_id tree_id = f.app->nodes[f.tree.slot].id, item_id = f.app->nodes[item.slot].id;
    return toggle ? cui_tree_toggle_id(tree_id, item_id) : cui_tree_row_id(tree_id, item_id);
}
static void click(tree_fixture f, cui_bridge_node item, bool toggle) {
    cui_rect r = cui_bounds(f.app->ui, part(f, item, toggle));
    assert(r.w > 0 && r.h > 0);
    float x = r.x + (toggle ? r.w * .5f : r.w - 4), y = r.y + r.h * .5f;
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f.app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}
static void key(tree_fixture f, cui_bridge_key code) {
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, code, 0, 0) == CUI_BRIDGE_OK);
}
static cui_bridge_notification_v1 read_notification(tree_fixture f, uint32_t mask) {
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[1] = {'x'};
    cui_bridge_status status =
        mask ? cui_bridge_poll_value_notification_v1(f.app, sizeof event, mask, &event, text,
                                                     sizeof text, &required)
             : cui_bridge_poll_notification_v1(f.app, sizeof event, &event, text, sizeof text,
                                               &required);
    assert(status == CUI_BRIDGE_OK && required == 1 && !text[0]);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence &&
           event.frame_sequence == event.legacy.frame_sequence &&
           same(event.node, event.legacy.node));
    assert(!event.text_length && !event.legacy.text_length);
    return event;
}
static cui_bridge_notification_v1 next(tree_fixture f, bool typed) {
    cui_bridge_notification_v1 event = read_notification(f, typed ? CUI_BRIDGE_VALUE_TREE_V1 : 0);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    assert(event.payload_kind == (typed ? CUI_BRIDGE_PAYLOAD_TREE : CUI_BRIDGE_PAYLOAD_LEGACY));
    return event;
}
static void empty(tree_fixture f) {
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[1];
    assert(cui_bridge_poll_value_notification_v1(
               f.app, sizeof event, CUI_BRIDGE_VALUE_TREE_V1 | CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1,
               &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
}
static void evidence(cui_bridge_tree_notice_v1 tree, uint32_t reason, cui_bridge_node related,
                     uint16_t source, uint32_t index) {
    assert(tree.reason == reason && same(tree.related, related));
    assert(tree.source == source && tree.event_index == index);
    assert(tree.flags == (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 |
                          (source ? CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 : 0)));
}
static void preorder_and_legacy(void) {
    for (unsigned typed = 0; typed < 2; ++typed) {
        tree_fixture f = create(8);
        empty(f);
        click(f, f.beta, true);
        click(f, f.alpha, true);
        click(f, f.beta, false);
        step(f);
        cui_bridge_notification_v1 selection = next(f, typed != 0);
        cui_bridge_notification_v1 alpha = next(f, typed != 0), beta = next(f, typed != 0);
        assert(same(selection.node, f.tree) && selection.node_kind == CUI_BRIDGE_TREE &&
               same(selection.legacy.selected, f.beta) && selection.legacy.value == f.beta.slot);
        assert(same(alpha.node, f.alpha) && same(beta.node, f.beta) &&
               alpha.node_kind == CUI_BRIDGE_ITEM && beta.node_kind == CUI_BRIDGE_ITEM &&
               !alpha.legacy.checked && !beta.legacy.checked);
        assert(selection.frame_sequence == alpha.frame_sequence &&
               alpha.frame_sequence == beta.frame_sequence);
        if (typed) {
            evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.alpha,
                     CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5);
            evidence(alpha.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
                     CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
            evidence(beta.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
                     CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
        } else {
            assert(!selection.payload.tree.reason && !alpha.payload.tree.reason &&
                   !beta.payload.tree.reason);
        }
        empty(f);
        /* A second invocation of the selected row has no legacy change. */
        click(f, f.beta, false);
        step(f);
        empty(f);
        cui_bridge_destroy(f.app);
    }
}
static void aggregate_and_typeahead(void) {
    tree_fixture f = create(8);
    cui_focus(f.app->ui, part(f, f.alpha, false));
    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(f, CUI_BRIDGE_KEY_UP_ARROW);
    key(f, CUI_BRIDGE_KEY_LEFT);
    key(f, CUI_BRIDGE_KEY_RIGHT);
    step(f);
    empty(f);

    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    cui_bridge_notification_v1 selection = next(f, true);
    assert(same(selection.legacy.selected, f.beta));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.alpha,
             CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 1);
    empty(f);

    assert(cui_bridge_set_text(f.app, f.alpha, u8"\u00c9quipe") == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    char input[] = u8"\u00e9";
    assert(cui_bridge_queue_text(f.app, input) == CUI_BRIDGE_OK);
    memset(input, 0, sizeof input);
    step(f);
    selection = next(f, true);
    assert(same(selection.legacy.selected, f.alpha));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.beta,
             CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1, 0);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    click(f, f.beta, true);
    click(f, f.beta, false);
    step(f);
    empty(f);
    cui_bridge_destroy(f.app);
}
static void capacity_and_historical_handles(void) {
    tree_fixture f = create(1);
    click(f, f.beta, true);
    click(f, f.beta, false);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_remove(f.app, f.beta) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Replacement");
    assert(replacement.slot == f.beta.slot && !same(replacement, f.beta));
    cui_bridge_notification_v1 selection = next(f, true);
    assert(same(selection.legacy.selected, f.beta));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.alpha,
             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    empty(f);

    /* Dropping an expansion's origin must not prevent polling a live record. */
    step(f);
    click(f, f.alpha, true);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.alpha) == CUI_BRIDGE_OK);
    empty(f);
    cui_bridge_destroy(f.app);
}
static void absent_previous_selection(void) {
    tree_fixture f = create(2);
    assert(cui_bridge_set_selected(f.app, f.tree, (cui_bridge_node){0}) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    click(f, f.child, false);
    step(f);
    cui_bridge_notification_v1 selection = next(f, true);
    assert(same(selection.legacy.selected, f.child));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, (cui_bridge_node){0},
             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(f);
    cui_bridge_destroy(f.app);
}
static cui_bridge_notification_v1 activated(tree_fixture f, uint32_t mask, cui_bridge_node item,
                                            uint32_t source, uint32_t index) {
    cui_bridge_notification_v1 event = read_notification(f, mask);
    assert(event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE && event.legacy.type == CUI_BRIDGE_EVENT_CLICK);
    assert(event.node_kind == CUI_BRIDGE_ITEM && same(event.node, item));
    assert(!event.legacy.checked && event.legacy.value == 0 &&
           same(event.legacy.selected, (cui_bridge_node){0}));
    cui_bridge_tree_activation_notice_v1 a = event.payload.tree_activation;
    if (mask & CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1) {
        assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION && same(a.tree, f.tree));
        assert(a.source == source && a.event_index == index &&
               a.flags ==
                   (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    } else {
        assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_NONE);
        assert(!a.tree.slot && !a.tree.generation && !a.source && !a.event_index && !a.flags);
    }
    return event;
}
static void activation_opt_in_and_order(void) {
    const uint32_t mask = CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    tree_fixture f = create(8);
    assert(!f.app->tree_invocations);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 2) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.alpha, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, (cui_bridge_node){0}, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    click(f, f.alpha, false);
    step(f);
    empty(f);
    assert(!f.app->tree_invocations);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    click(f, f.beta, false);
    click(f, f.alpha, true);
    click(f, f.beta, false);
    step(f);
    cui_bridge_notification_v1 selection = next(f, true), expansion = next(f, true);
    assert(same(selection.legacy.selected, f.beta));
    assert(same(expansion.node, f.alpha) && !expansion.legacy.checked);
    cui_bridge_notification_v1 first = activated(f, mask, f.beta, pointer, 1);
    cui_bridge_notification_v1 repeated = activated(f, mask, f.beta, pointer, 5);
    assert(selection.frame_sequence == expansion.frame_sequence &&
           selection.frame_sequence == first.frame_sequence &&
           first.frame_sequence == repeated.frame_sequence);
    empty(f);

    cui_focus(f.app->ui, part(f, f.beta, false));
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    activated(f, mask, f.beta, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(f);

    click(f, f.alpha, false);
    click(f, f.beta, false);
    step(f); /* Net-zero selection still invokes both rows. */
    activated(f, CUI_BRIDGE_VALUE_TREE_V1, f.alpha, 0, 0);
    activated(f, 0, f.beta, 0, 0);
    empty(f);

    click(f, f.beta, false);
    step(f);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 0) == CUI_BRIDGE_OK);
    cui_bridge_event legacy;
    assert(cui_bridge_poll_event(f.app, &legacy) == CUI_BRIDGE_OK &&
           legacy.type == CUI_BRIDGE_EVENT_CLICK && same(legacy.node, f.beta));
    click(f, f.beta, false);
    step(f);
    empty(f);
    cui_bridge_destroy(f.app);
}
static void activation_bounded_prefix_and_lifetime(void) {
    const uint32_t mask = CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    tree_fixture f = create(3);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    click(f, f.alpha, false);
    step(f);
    click(f, f.beta, false);
    click(f, f.alpha, true);
    click(f, f.beta, false);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    cui_bridge_notification_v1 older = activated(f, mask, f.alpha, pointer, 1);
    cui_bridge_notification_v1 selection = next(f, true);
    assert(older.frame_sequence < selection.frame_sequence &&
           same(selection.legacy.selected, f.beta));
    assert(same(next(f, true).node, f.alpha));
    empty(f);
    for (unsigned i = 0; i < 5; ++i)
        click(f, f.beta, false);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    for (unsigned i = 0; i < 3; ++i)
        activated(f, mask, f.beta, pointer, i * 2 + 1);
    empty(f);
    click(f, f.beta, false);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.beta) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Replacement");
    assert(replacement.slot == f.beta.slot && !same(replacement, f.beta));
    empty(f);
    cui_bridge_destroy(f.app);
}
static void activation_filters_input(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    cui_focus(f.app->ui, part(f, f.alpha, false));
    key(f, CUI_BRIDGE_KEY_DOWN_ARROW);
    step(f);
    assert(same(next(f, true).legacy.selected, f.child));
    empty(f);
    assert(cui_bridge_queue_text(f.app, "a") == CUI_BRIDGE_OK);
    step(f);
    assert(same(next(f, true).legacy.selected, f.alpha));
    empty(f);
    click(f, f.alpha, true);
    step(f);
    assert(same(next(f, true).node, f.alpha));
    empty(f);

    assert(cui_bridge_set_disabled(f.app, f.beta, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, f.beta, false);
    step(f);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, f.beta, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, f.alpha, false);
    step(f);
    empty(f);
    assert(cui_bridge_set_disabled(f.app, f.tree, 0) == CUI_BRIDGE_OK);

    cui_bridge_node dialog = child(f.app, f.root, CUI_BRIDGE_DIALOG, "Modal");
    const cui_bridge_dialog_config_v1 config = {.flags = CUI_BRIDGE_DIALOG_CENTERED_V1 |
                                                         CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1,
                                                .width = 200,
                                                .height = 120,
                                                .margin = 12};
    assert(cui_bridge_dialog_configure_v1(f.app, dialog, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, dialog, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, f.alpha, false);
    step(f);
    empty(f);
    cui_bridge_destroy(f.app);
}
static void omitted_tree_does_not_replay_invocation(void) {
    tree_fixture f = create(8);
    cui_bridge_node panel = child(f.app, f.root, CUI_BRIDGE_COLLAPSIBLE, "Files panel");
    f.tree = child(f.app, panel, CUI_BRIDGE_TREE, "Nested files");
    cui_bridge_node item = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Notes");
    assert(cui_bridge_set_selected(f.app, f.tree, item) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, item, false);
    assert(cui_bridge_set_open(f.app, panel, 0) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    click(f, item, false);
    step(f);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, item, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
              1);
    empty(f);
    cui_bridge_destroy(f.app);
}
static void two_trees_reuse_workspace(void) {
    tree_fixture first = create(8), second = first;
    second.tree = child(first.app, first.root, CUI_BRIDGE_TREE, "Other files");
    second.alpha = child(first.app, second.tree, CUI_BRIDGE_ITEM, "Other notes");
    assert(cui_bridge_set_selected(first.app, second.tree, second.alpha) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(first.app, first.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(first.app, second.tree, 1) == CUI_BRIDGE_OK);
    step(first);
    click(second, second.alpha, false);
    click(first, first.alpha, false);
    step(first);
    const uint32_t mask = CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1;
    const uint32_t pointer = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    cui_bridge_notification_v1 a = activated(first, mask, first.alpha, pointer, 3);
    cui_bridge_notification_v1 b = activated(second, mask, second.alpha, pointer, 1);
    assert(a.frame_sequence == b.frame_sequence);
    empty(first);
    cui_bridge_destroy(first.app);
}
static void accessibility_actions(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    cui_id beta = part(f, f.beta, false), leaf = part(f, f.leaf, false);
    assert(cui_queue_accessibility_action(f.app->ui, beta, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == beta);
    empty(f);

    assert(cui_queue_accessibility_action(f.app->ui, leaf, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cui_bridge_notification_v1 selection = next(f, true);
    assert(same(selection.legacy.selected, f.leaf));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.alpha,
             CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.leaf,
              CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(cui_focused(f.app->ui) == beta);
    empty(f);

    assert(cui_queue_accessibility_action(f.app->ui, part(f, f.beta, true),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, leaf, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    cui_bridge_notification_v1 branch = next(f, true);
    assert(same(branch.node, f.beta) && !branch.legacy.checked);
    evidence(branch.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
             CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static cui_rect secondary_press(tree_fixture f, cui_bridge_node item, bool toggle) {
    cui_rect bounds = cui_bounds(f.app->ui, part(f, item, toggle));
    assert(bounds.w > 0 && bounds.h > 0);
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_DOWN,
                                              CUI_BRIDGE_POINTER_SECONDARY, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_UP,
                                              CUI_BRIDGE_POINTER_SECONDARY, x, y) == CUI_BRIDGE_OK);
    return (cui_rect){x, y, 0, 0};
}

static cui_bridge_status poll_tree_context(tree_fixture f,
                                           cui_bridge_collection_notification_v1 *out) {
    char text[1] = {'x'};
    uint32_t required_text = 0, required_selection = 0;
    cui_bridge_status status = cui_bridge_poll_collection_notification_v2(
        f.app, sizeof *out,
        CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2 | CUI_BRIDGE_VALUE_TREE_V1 |
            CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1,
        out, text, sizeof text, &required_text, NULL, 0, &required_selection, NULL);
    if (status == CUI_BRIDGE_OK)
        assert(!text[0] && required_text == 1 && required_selection == 0);
    return status;
}

static cui_bridge_tree_context_notice_v1 requested(tree_fixture f, cui_bridge_node item,
                                                   uint16_t index) {
    cui_bridge_collection_notification_v1 record;
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 *out = &record.notification;
    assert(out->kind == CUI_BRIDGE_NOTIFY_REQUEST && out->legacy.type == CUI_BRIDGE_EVENT_REQUEST);
    assert(out->payload_kind == CUI_BRIDGE_PAYLOAD_TREE_CONTEXT &&
           out->node_kind == CUI_BRIDGE_ITEM);
    assert(same(out->node, item) && same(out->legacy.node, item));
    assert(out->flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && out->frame_sequence &&
           out->legacy.frame_sequence == out->frame_sequence && !out->text_length);
    cui_bridge_tree_context_notice_v1 notice = out->payload.tree_context;
    assert(same(notice.tree, f.tree));
    assert(notice.flags & CUI_BRIDGE_TREE_CONTEXT_HAS_INDEX_V1);
    assert(notice.event_index == index);
    return notice;
}

static void context_request_order_and_inputs(void) {
    tree_fixture f = create(8);
    cui_bridge_collection_notification_v1 record;
    assert(!f.app->tree_contexts && !f.app->tree_invocations);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.alpha, 1) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, (cui_bridge_node){0}, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_id alpha = part(f, f.alpha, false);
    cui_focus(f.app->ui, alpha);
    secondary_press(f, f.beta, false);
    key(f, CUI_BRIDGE_KEY_CONTEXT_MENU);
    step(f);
    assert(!f.app->tree_contexts && poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(f.app->tree_contexts && !f.app->tree_invocations);
    cui_rect pointer = secondary_press(f, f.beta, true);
    step(f);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(f.app, f.tree, &selected) == CUI_BRIDGE_OK &&
           same(selected, f.alpha));
    assert(cui_focused(f.app->ui) == alpha && f.app->nodes[f.beta.slot].checked);
    cui_bridge_tree_context_notice_v1 snapshot = requested(f, f.beta, 0);
    unsigned anchor_and_index =
        CUI_BRIDGE_TREE_CONTEXT_HAS_ANCHOR_V1 | CUI_BRIDGE_TREE_CONTEXT_HAS_INDEX_V1;
    assert(snapshot.flags == (anchor_and_index | CUI_BRIDGE_TREE_CONTEXT_POINTER_V1));
    assert(snapshot.input.pointer_type == CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1);
    assert(snapshot.anchor_x == pointer.x && snapshot.anchor_y == pointer.y);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    secondary_press(f, f.leaf, false);
    click(f, f.beta, false);
    key(f, CUI_BRIDGE_KEY_CONTEXT_MENU);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_F10,
                                CUI_BRIDGE_MOD_SHIFT, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(f.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_F10,
                                CUI_BRIDGE_MOD_SHIFT, 1) == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_F10);
    key(f, CUI_BRIDGE_KEY_ENTER);
    cui_rect bounds = cui_bounds(f.app->ui, part(f, f.beta, false));
    step(f);
    assert(same(next(f, true).legacy.selected, f.beta));
    requested(f, f.leaf, 0);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.beta,
              CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    cui_bridge_tree_context_notice_v1 menu = requested(f, f.beta, 4);
    assert(menu.flags == anchor_and_index && menu.input.key == CUI_BRIDGE_KEY_CONTEXT_MENU);
    assert(menu.anchor_x == bounds.x && menu.anchor_y == bounds.y + bounds.h);
    cui_bridge_tree_context_notice_v1 f10 = requested(f, f.beta, 5);
    assert(f10.flags == (anchor_and_index | CUI_BRIDGE_MOD_SHIFT) &&
           f10.input.key == CUI_BRIDGE_KEY_F10);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.beta,
              CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 8);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_disabled(f.app, f.leaf, 1) == CUI_BRIDGE_OK);
    step(f);
    secondary_press(f, f.leaf, false);
    step(f);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_disabled(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_CONTEXT_MENU);
    secondary_press(f, f.beta, false);
    step(f);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
    assert(snapshot.anchor_x == pointer.x && same(snapshot.tree, f.tree));
}

static void context_queue_capacity_and_compatibility(void) {
    tree_fixture f = create(3);
    cui_bridge_collection_notification_v1 record;
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    secondary_press(f, f.leaf, false);
    click(f, f.beta, false);
    secondary_press(f, f.beta, false);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(same(next(f, true).legacy.selected, f.beta));
    requested(f, f.leaf, 0);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.beta,
              CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 3);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    secondary_press(f, f.beta, false);
    click(f, f.beta, false);
    step(f);
    cui_bridge_event_ex legacy;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(f.app, &legacy, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(legacy.type == CUI_BRIDGE_EVENT_CLICK && same(legacy.node, f.beta));
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    secondary_press(f, f.beta, false);
    click(f, f.beta, false);
    step(f);
    activated(f, 0, f.beta, 0, 0);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    secondary_press(f, f.beta, false);
    step(f);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 0) == CUI_BRIDGE_OK);
    requested(f, f.beta, 0);
    secondary_press(f, f.beta, false);
    step(f);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    secondary_press(f, f.leaf, false);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.leaf) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Replacement");
    assert(replacement.slot == f.leaf.slot && replacement.generation != f.leaf.generation);
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static void context_omitted_tree(void) {
    tree_fixture f = create(8);
    cui_bridge_node panel = child(f.app, f.root, CUI_BRIDGE_COLLAPSIBLE, "Files panel");
    f.tree = child(f.app, panel, CUI_BRIDGE_TREE, "Nested files");
    cui_bridge_node item = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Notes");
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);
    secondary_press(f, item, false);
    assert(cui_bridge_set_open(f.app, panel, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_collection_notification_v1 record;
    assert(poll_tree_context(f, &record) == CUI_BRIDGE_EMPTY);
    secondary_press(f, item, false);
    step(f);
    requested(f, item, 0);
    cui_bridge_destroy(f.app);
}

static const cui_semantic *row_semantic(tree_fixture f, cui_bridge_node item) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(f.app->ui, &count);
    cui_id id = part(f, item, false);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == id)
            return &semantics[i];
    return NULL;
}

static void lazy_branches(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_node_remove(f.app, f.child) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.alpha, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.alpha, CUI_BRIDGE_TREE_BRANCH_UNLOADED_V1) == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.alpha)->details.expanded);
    empty(f);

    click(f, f.alpha, true);
    step(f);
    cui_bridge_notification_v1 opened = next(f, true);
    assert(same(opened.node, f.alpha) && opened.legacy.checked);
    evidence(opened.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(f);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.alpha, CUI_BRIDGE_TREE_BRANCH_LOADING_V1) == CUI_BRIDGE_OK);
    cui_id alpha = part(f, f.alpha, false);
    assert(cui_queue_accessibility_action(f.app->ui, alpha, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(row_semantic(f, f.alpha)->details.expanded && row_semantic(f, f.alpha)->details.busy);
    assert(cui_focused(f.app->ui) == alpha);
    empty(f);

    key(f, CUI_BRIDGE_KEY_LEFT);
    step(f);
    cui_bridge_notification_v1 closed = next(f, true);
    assert(same(closed.node, f.alpha) && !closed.legacy.checked);
    evidence(closed.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
             CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(!row_semantic(f, f.alpha)->details.busy);
    assert(cui_queue_accessibility_action(f.app->ui, part(f, f.alpha, true),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    opened = next(f, true);
    assert(same(opened.node, f.alpha) && opened.legacy.checked);
    evidence(opened.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
             CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);

    cui_bridge_node readme, images, logo, selected;
    assert(cui_bridge_tree_item_append_child_v1(f.app, opened.node, "readme", &readme) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, readme, "README.md") == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, "images", &images) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_append_child_v1(f.app, images, "logo", &logo) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, images, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.alpha, CUI_BRIDGE_TREE_BRANCH_AUTO_V1) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_focused(f.app->ui) == alpha);
    assert(cui_bridge_get_selected(f.app, f.tree, &selected) == CUI_BRIDGE_OK &&
           same(selected, f.alpha));
    assert(row_semantic(f, f.alpha)->details.expanded && !row_semantic(f, f.alpha)->details.busy);
    const cui_semantic *row = row_semantic(f, readme);
    assert(row && row->details.parent == alpha && row->details.pos_in_set == 1 &&
           row->details.set_size == 2 && row->details.level == 2);
    assert(row_semantic(f, images)->details.pos_in_set == 2);
    row = row_semantic(f, logo);
    assert(row && row->details.parent == part(f, images, false) && row->details.level == 3);
    assert(row_semantic(f, f.beta)->details.pos_in_set == 2);
    assert(row_semantic(f, f.leaf)->details.parent == part(f, f.beta, false));
    empty(f);
    key(f, CUI_BRIDGE_KEY_RIGHT);
    step(f);
    assert(cui_focused(f.app->ui) == part(f, readme, false));
    assert(same(next(f, true).legacy.selected, readme));
    empty(f);

    assert(cui_bridge_node_remove(f.app, logo) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, images) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, readme) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.alpha, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bounds(f.app->ui, part(f, f.alpha, true)).w == 0);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void lazy_authoring_errors(void) {
    tree_fixture f = create(8);
    cui_bridge_node saved = f.beta, out = saved;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.tree, "bad", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, "Beta", &out) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, "bad", NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_set_branch_state_v1(f.app, f.alpha, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.tree, CUI_BRIDGE_TREE_BRANCH_AUTO_V1) == CUI_BRIDGE_INVALID_STATE);
    assert(same(out, saved));
    cui_bridge_node tail;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.beta, "tail", &tail) == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, tail)->details.parent == part(f, f.beta, false));
    assert(row_semantic(f, tail)->details.pos_in_set == 2);
    assert(cui_bridge_node_remove(f.app, tail) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_append_child_v1(f.app, tail, "bad", &out) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_tree_item_set_branch_state_v1(f.app, tail, CUI_BRIDGE_TREE_BRANCH_AUTO_V1) ==
           CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_step_status(f.app, f.child, 63) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.child, "too-deep", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_set_step_status(f.app, f.child, 1) == CUI_BRIDGE_OK);
    for (unsigned i = 4; i < 64; ++i) {
        char name[16];
        snprintf(name, sizeof name, "file-%u", i);
        assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, name, &tail) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.beta, "overflow", &out) ==
           CUI_BRIDGE_CAPACITY);
    assert(same(out, saved));
    step(f);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void filter_preserves_tree_events(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(f.app->ui, part(f, f.child, false),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_text(f.app, f.leaf, u8"\u00c9bauche.md") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.beta, 0) == CUI_BRIDGE_OK);
    char query[] = u8"\u00e9BAU";
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, query) == CUI_BRIDGE_OK);
    memset(query, 'x', sizeof query - 1);
    char long_query[CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1 + 2];
    memset(long_query, 'x', sizeof long_query - 1);
    long_query[sizeof long_query - 1] = 0;
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, long_query) == CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "\xc3") == CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, NULL) == CUI_BRIDGE_INVALID_UTF8);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.alpha, "") == CUI_BRIDGE_INVALID_STATE);
    step(f);

    assert(!row_semantic(f, f.alpha) && !row_semantic(f, f.child));
    const cui_semantic *row = row_semantic(f, f.beta);
    assert(row && row->details.expanded && row->details.pos_in_set == 1 &&
           row->details.set_size == 1);
    row = row_semantic(f, f.leaf);
    assert(row && row->details.parent == part(f, f.beta, false) && !row->details.selected);
    assert(!cui_accessibility_action_supported(f.app->ui, part(f, f.beta, true),
                                               CUI_ACCESSIBILITY_ACTIVATE));
    uint32_t checked;
    cui_bridge_node selected;
    assert(cui_bridge_get_checked(f.app, f.beta, &checked) == CUI_BRIDGE_OK && !checked);
    assert(cui_bridge_get_selected(f.app, f.tree, &selected) == CUI_BRIDGE_OK &&
           same(selected, f.alpha));
    empty(f);

    assert(
        cui_queue_accessibility_action(f.app->ui, part(f, f.beta, false), CUI_ACCESSIBILITY_FOCUS));
    step(f);
    assert(cui_focused(f.app->ui) == part(f, f.beta, false));
    empty(f);
    key(f, CUI_BRIDGE_KEY_RIGHT);
    step(f);
    cui_bridge_notification_v1 selection = next(f, true);
    assert(same(selection.legacy.selected, f.leaf));
    evidence(selection.payload.tree, CUI_BRIDGE_TREE_SELECTION_V1, f.alpha,
             CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    empty(f);

    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "") == CUI_BRIDGE_OK);
    step(f);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.leaf,
              CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(!row_semantic(f, f.leaf) && !row_semantic(f, f.beta)->details.expanded);
    assert(cui_bridge_get_selected(f.app, f.tree, &selected) == CUI_BRIDGE_OK &&
           same(selected, f.leaf));
    empty(f);
    cui_bridge_destroy(f.app);
}

static void filter_tracks_authored_items(void) {
    tree_fixture f = create(8);
    tree_fixture unfiltered = f;
    /* The new Tree has no submitted model when its query is set. */
    f.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Pending files");
    f.alpha = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Folder");
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.alpha, CUI_BRIDGE_TREE_BRANCH_UNLOADED_V1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "needle") == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.alpha));
    assert(row_semantic(unfiltered, unfiltered.child));
    empty(f);

    cui_bridge_node file;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, "file", &file) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, file, "A needle") == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.alpha, CUI_BRIDGE_TREE_BRANCH_AUTO_V1) == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, file) && row_semantic(f, f.alpha)->details.expanded);
    assert(cui_bridge_set_text(f.app, file, "New name") == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, file));
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "NAME") == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, file));
    assert(cui_bridge_node_remove(f.app, file) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "new name") == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.alpha));
    empty(f);
    assert(cui_bridge_node_remove(f.app, f.tree) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "") == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(f.app);
}

static void reveal_loaded_item(void) {
    tree_fixture f = create(8);
    cui_bridge_app *app = f.app;
    cui_bridge_node target;
    assert(cui_bridge_tree_item_append_child_v1(app, f.leaf, "target", &target) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, target, "Target") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, target, 1) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 3; ++i)
        child(app, f.tree, CUI_BRIDGE_ITEM, (const char *[]){"one", "two", "three"}[i]);
    assert(cui_bridge_set_visual_size(app, f.tree, 240, 84) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(app, f.beta, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, f.child, CUI_BRIDGE_TREE_REVEAL_TOP_V1, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, target, CUI_BRIDGE_TREE_REVEAL_CENTER_V1,
                                          1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, f.child, UINT32_MAX, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, f.child, CUI_BRIDGE_TREE_REVEAL_TOP_V1, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_reveal_item_v1(app, f.root, f.child, CUI_BRIDGE_TREE_REVEAL_TOP_V1, 1) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node other = child(app, f.root, CUI_BRIDGE_TREE, "Other");
    cui_bridge_node other_item = child(app, other, CUI_BRIDGE_ITEM, "Other item");
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, other_item, CUI_BRIDGE_TREE_REVEAL_TOP_V1,
                                          1) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(f);
    assert(row_semantic(f, target) && row_semantic(f, target)->disabled);
    const cui_bridge_node_record *tree = &app->nodes[f.tree.slot];
    assert(tree->tree_state.scroll == 84 && !tree->tree_reveal_item.slot);
    uint32_t checked;
    assert(cui_bridge_get_checked(app, f.beta, &checked) == CUI_BRIDGE_OK && checked);
    assert(cui_bridge_get_checked(app, f.leaf, &checked) == CUI_BRIDGE_OK && checked);
    cui_bridge_node selected;
    assert(cui_bridge_get_selected(app, f.tree, &selected) == CUI_BRIDGE_OK &&
           same(selected, f.alpha));
    empty(f);
    step(f);
    assert(row_semantic(f, target) && tree->tree_state.scroll == 84);

    assert(cui_bridge_set_checked(app, f.beta, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(app, f.leaf, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, target, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          0) == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, target));

    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, target, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_filter_v1(app, f.tree, "Alpha") == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, target));
    assert(cui_bridge_tree_set_filter_v1(app, f.tree, "") == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, target));
    assert(cui_bridge_get_checked(app, f.beta, &checked) == CUI_BRIDGE_OK && !checked);
    assert(cui_bridge_get_checked(app, f.leaf, &checked) == CUI_BRIDGE_OK && !checked);

    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, target, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          1) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, target) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_tree_item_append_child_v1(app, f.leaf, "target", &replacement) ==
           CUI_BRIDGE_OK);
    assert(replacement.slot == target.slot && replacement.generation != target.generation);
    assert(cui_bridge_tree_reveal_item_v1(app, f.tree, target, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          1) == CUI_BRIDGE_STALE_HANDLE);
    step(f);
    assert(!row_semantic(f, replacement) && !tree->tree_reveal_item.slot);
    assert(cui_bridge_get_checked(app, f.beta, &checked) == CUI_BRIDGE_OK && !checked);
    empty(f);
    cui_bridge_destroy(app);
}

static void reveal_before_input(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_set_checked(f.app, f.beta, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.leaf));
    click(f, f.alpha, true);
    assert(cui_bridge_tree_reveal_item_v1(f.app, f.tree, f.leaf, CUI_BRIDGE_TREE_REVEAL_NEAREST_V1,
                                          1) == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, f.leaf) && row_semantic(f, f.beta)->details.expanded);
    assert(!row_semantic(f, f.child));
    cui_bridge_notification_v1 event = next(f, true);
    assert(same(event.node, f.alpha) && !event.legacy.checked);
    evidence(event.payload.tree, CUI_BRIDGE_TREE_EXPANSION_V1, f.tree,
             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void reveal_waits_for_submission(void) {
    tree_fixture f = create(8);
    cui_bridge_node panel = child(f.app, f.root, CUI_BRIDGE_COLLAPSIBLE, "Reveal panel");
    f.tree = child(f.app, panel, CUI_BRIDGE_TREE, "Nested files");
    f.alpha = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Folder");
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.alpha, "file", &f.child) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, f.child, "File") == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_reveal_item_v1(f.app, f.tree, f.child, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          1) == CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.alpha));
    uint32_t checked;
    assert(cui_bridge_get_checked(f.app, f.alpha, &checked) == CUI_BRIDGE_OK && !checked);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, f.child) && row_semantic(f, f.alpha)->details.expanded);
    empty(f);
    cui_bridge_destroy(f.app);
}

static cui_bridge_status poll_membership(tree_fixture f,
                                         cui_bridge_collection_notification_v1 *out) {
    char text[1];
    uint32_t required_text, required_selected;
    return cui_bridge_poll_collection_notification_v2(
        f.app, sizeof *out, CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2, out, text, sizeof text,
        &required_text, NULL, 0, &required_selected, NULL);
}

static cui_bridge_tree_membership_notice_v1
membership(tree_fixture f, cui_bridge_node item, bool previous, uint32_t source, uint32_t index) {
    cui_bridge_collection_notification_v1 out;
    assert(poll_membership(f, &out) == CUI_BRIDGE_OK);
    cui_bridge_notification_v1 event = out.notification;
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP);
    assert(same(event.node, f.tree) && event.node_kind == CUI_BRIDGE_TREE);
    assert(event.frame_sequence && event.frame_sequence == event.legacy.frame_sequence);
    assert(!event.legacy.selected.slot && !event.legacy.checked && !event.text_length);
    cui_bridge_tree_membership_notice_v1 payload = event.payload.tree_membership;
    assert(same(payload.item, item) && payload.previous == previous &&
           payload.selected == !previous);
    assert(payload.flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(payload.source == source && payload.event_index == index);
    return payload;
}

static void retained_selection(tree_fixture f, uint32_t mode, const cui_bridge_node *expected,
                               uint32_t count) {
    uint32_t actual_mode = UINT32_MAX, length = UINT32_MAX;
    cui_bridge_node live[64];
    assert(cui_bridge_tree_get_selection_v1(f.app, f.tree, &actual_mode, live, 64, &length) ==
           CUI_BRIDGE_OK);
    assert(length == count && actual_mode == mode);
    for (uint32_t i = 0; i < count; ++i)
        assert(same(live[i], expected[i]));
}

static void multiple_selection_api(void) {
    const uint32_t single = CUI_BRIDGE_TREE_SINGLE_SELECTION_V1;
    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    tree_fixture f = create(16);
    retained_selection(f, single, &f.alpha, 1);
    assert(!f.app->tree_memberships);

    cui_bridge_node input[] = {f.beta, f.child};
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, input, 2) == CUI_BRIDGE_OK);
    input[0] = (cui_bridge_node){0};
    input[1] = (cui_bridge_node){0};
    const cui_bridge_node expected[] = {f.child, f.beta};
    retained_selection(f, multi, expected, 2);
    assert(f.app->tree_memberships);
    uint32_t mode = 17, length = 22;
    cui_bridge_node untouched = f.alpha;
    assert(cui_bridge_tree_get_selection_v1(f.app, f.tree, &mode, &untouched, 1, &length) ==
           CUI_BRIDGE_CAPACITY);
    assert(mode == 17 && length == 2 && same(untouched, f.alpha));
    assert(cui_bridge_get_selected(f.app, f.tree, &untouched) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_selected(f.app, f.tree, f.alpha) == CUI_BRIDGE_INVALID_STATE);

    const cui_bridge_node duplicate[] = {f.child, f.child};
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, duplicate, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, single, expected, 2) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, UINT32_MAX, NULL, 0) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, expected, 65) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, &f.root, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, input, 1) ==
           CUI_BRIDGE_STALE_HANDLE);
    retained_selection(f, multi, expected, 2);
    assert(cui_bridge_set_disabled(f.app, f.beta, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "child") == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, f.child)->details.selected && !row_semantic(f, f.beta));
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "") == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, f.beta)->disabled && row_semantic(f, f.beta)->details.selected);
    assert(row_semantic(f, f.beta)->details.expanded);

    click(f, f.beta, false);
    step(f);
    cui_bridge_collection_notification_v1 out;
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_node_remove(f.app, f.child) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Replacement");
    assert(replacement.slot == f.child.slot && replacement.generation != f.child.generation);
    retained_selection(f, multi, &f.beta, 1);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, single, &replacement, 1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_get_selected(f.app, f.tree, &untouched) == CUI_BRIDGE_OK &&
           same(untouched, replacement));
    retained_selection(f, single, &replacement, 1);
    step(f);
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static void multiple_selection_order(void) {
    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    tree_fixture f = create(16);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, &f.alpha, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    step(f);
    secondary_press(f, f.beta, false);
    step(f);
    assert(!cui_event_consumed(f.app->ui, 0)); /* Context capture independent of selection. */
    empty(f);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    click(f, f.alpha, true);
    secondary_press(f, f.beta, false);
    click(f, f.beta, false);
    key(f, CUI_BRIDGE_KEY_CONTEXT_MENU);
    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    cui_bridge_notification_v1 expansion = next(f, true);
    assert(same(expansion.node, f.alpha) && !expansion.legacy.checked);
    requested(f, f.beta, 2);
    membership(f, f.beta, false, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.beta,
              CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5);
    requested(f, f.beta, 6);
    membership(f, f.beta, true, CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 7);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.beta,
              CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 7);
    retained_selection(f, multi, &f.alpha, 1);

    cui_id beta = part(f, f.beta, false);
    cui_id alpha = part(f, f.alpha, false);
    assert(cui_queue_accessibility_action(f.app->ui, beta, CUI_ACCESSIBILITY_FOCUS));
    step(f);
    cui_bridge_collection_notification_v1 out;
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY);
    assert(cui_focused(f.app->ui) == beta);
    assert(cui_queue_accessibility_action(f.app->ui, alpha, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.app->ui, beta, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    membership(f, f.alpha, true, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.alpha,
              CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(cui_bridge_node_remove(f.app, f.beta) == CUI_BRIDGE_OK);
    cui_bridge_node replacement = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Another");
    assert(replacement.slot == f.beta.slot && replacement.generation != f.beta.generation);
    cui_bridge_tree_membership_notice_v1 copied =
        membership(f, f.beta, false, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 1);
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY); /* Removed Item's Click is stale. */
    retained_selection(f, multi, NULL, 0);
    cui_bridge_destroy(f.app);
    assert(same(copied.item, f.beta) && copied.selected == 1);
}

static void multiple_selection_capacity(void) {
    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    tree_fixture f = create(1);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, NULL, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    step(f);
    click(f, f.alpha, false);
    click(f, f.beta, false);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    membership(f, f.alpha, false, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_bridge_node expected[] = {f.alpha, f.beta};
    retained_selection(f, multi, expected, 2);
    step(f);
    empty(f);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 0) == CUI_BRIDGE_OK);
    click(f, f.beta, false);
    step(f);
    empty(f); /* The old poll skips membership records. */
    retained_selection(f, multi, &f.alpha, 1);
    cui_bridge_collection_notification_v1 out;
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY);
    click(f, f.beta, false);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.tree) == CUI_BRIDGE_OK);
    assert(poll_membership(f, &out) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static const cui_draw_command *tree_painted_text(const char *text) {
    size_t length = strlen(text);
    for (size_t i = 0; i < submitted.count; i++) {
        const cui_draw_command *draw = &submitted.commands[i];
        if (draw->type == CUI_DRAW_TEXT && draw->text.length == length &&
            !memcmp(draw->text.data, text, length))
            return draw;
    }
    return NULL;
}

static void tree_fills_pane_with_scoped_type(void) {
    const char name[] = "Configuration and deployment settings.json";
    tree_fixture f = create(8);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
        .font_size = 20,
        .line_height = 26,
        .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
    };
    assert(cui_bridge_set_text(f.app, f.alpha, name) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text_defaults_v2(f.app, f.root, &type) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.alpha, 38) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.tree, -2, 120) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(f.app, f.tree, -1, 120) == CUI_BRIDGE_OK);
    const float widths[] = {400, 184, 32, 400};
    for (size_t pass = 0; pass < sizeof widths / sizeof *widths; pass++) {
        if (pass == 2)
            click(f, f.beta, false); /* A click aimed at the old viewport has no effect. */
        f.app->width = widths[pass];
        step(f);
        cui_id row_id = part(f, f.alpha, false);
        cui_rect row = cui_bounds(f.app->ui, row_id);
        assert(row.w == widths[pass] - 32);
        const cui_draw_command *draw = tree_painted_text(name);
        if (pass == 2) {
            assert(!draw);
        } else {
            assert(draw && draw->font_size == 20 && draw->bounds.h == 26 && row.h == 38);
            assert(draw->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            size_t count;
            const cui_semantic *nodes = cui_semantics(f.app->ui, &count);
            bool found = false;
            for (size_t i = 0; i < count; i++)
                if (nodes[i].id == row_id) {
                    assert(nodes[i].name.length == sizeof name - 1 &&
                           !memcmp(nodes[i].name.data, name, sizeof name - 1));
                    found = true;
                }
            assert(found);
        }
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(f.app, f.tree, &selected) == CUI_BRIDGE_OK &&
               same(selected, f.alpha));
        empty(f);
    }
    click(f, f.child, false);
    step(f);
    assert(same(next(f, true).legacy.selected, f.child));
    empty(f);
    cui_bridge_destroy(f.app);
}

static cui_bridge_rect decoration_bounds(tree_fixture f, cui_bridge_node node) {
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(f.app, node, &bounds) == CUI_BRIDGE_OK);
    return bounds;
}

static void click_decoration(tree_fixture f, cui_bridge_node node,
                             cui_bridge_pointer_button button) {
    cui_bridge_rect rect = decoration_bounds(f, node);
    float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_DOWN, button, x, y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer_button_v1(f.app, CUI_BRIDGE_POINTER_UP, button, x, y) ==
           CUI_BRIDGE_OK);
}

static void composed_items_keep_tree_interactions(void) {
    tree_fixture f = create(16);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_branch_state_v1(
               f.app, f.beta, CUI_BRIDGE_TREE_BRANCH_LOADING_V1) == CUI_BRIDGE_OK);
    step(f);
    const cui_draw_command *loading = tree_painted_text("Loading…");
    const cui_draw_command *title = tree_painted_text("Beta");
    assert(loading && title);
    cui_rect plain_loading = loading->bounds, plain_title = title->bounds;

    cui_bridge_node content, out = {400, 180};
    assert(cui_bridge_tree_item_content_create_v1(f.app, f.tree, "Wrong kind", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(same(out, (cui_bridge_node){400, 180}));
    assert(cui_bridge_tree_item_content_create_v1(f.app, f.child, "File content", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_content_create_v1(f.app, f.child, "Duplicate content", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(f.app, f.child, CUI_BRIDGE_LABEL, "Direct label", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_gap(f.app, content, 8) == CUI_BRIDGE_OK);
    cui_bridge_node nested = child(f.app, content, CUI_BRIDGE_ROW, "File name group");
    assert(cui_bridge_node_create(f.app, nested, CUI_BRIDGE_BUTTON, "Interactive", &out) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node label = child(f.app, nested, CUI_BRIDGE_LABEL, "File name label");
    cui_bridge_node badge = child(f.app, content, CUI_BRIDGE_BADGE, "File type badge");
    assert(cui_bridge_set_text(f.app, label, "Display name") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, badge, "MD") == CUI_BRIDGE_OK);
    step(f);
    empty(f);
    assert(tree_painted_text("Display name") && !tree_painted_text("Child"));
    assert(tree_painted_text("MD"));
    loading = tree_painted_text("Loading…");
    title = tree_painted_text("Beta");
    assert(loading && title);
    assert(!memcmp(&title->bounds, &plain_title, sizeof plain_title));
    assert(!memcmp(&loading->bounds, &plain_loading, sizeof plain_loading));
    assert(row_semantic(f, f.beta)->details.busy);
    const cui_semantic *semantic = row_semantic(f, f.child);
    assert(semantic && semantic->name.length == strlen("Child") &&
           !memcmp(semantic->name.data, "Child", semantic->name.length));
    assert(semantic->details.parent == part(f, f.alpha, false) && semantic->details.level == 2);
    assert(!cui_accessibility_action_supported(f.app->ui, f.app->nodes[badge.slot].id,
                                               CUI_ACCESSIBILITY_ACTIVATE));

    cui_bridge_rect row = decoration_bounds(f, f.child);
    cui_bridge_rect inside = decoration_bounds(f, content);
    cui_bridge_rect mark = decoration_bounds(f, badge);
    assert(inside.x > row.x + 20 && inside.height == 20 && row.height == 28);
    assert(inside.x + inside.width <= row.x + row.width);
    assert(fabsf(mark.y + mark.height * .5f - row.y - row.height * .5f) < .01f);
    click_decoration(f, badge, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(same(next(f, true).legacy.selected, f.child));
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.child,
              CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_draw_command *selected_label = tree_painted_text("Display name");
    assert(selected_label &&
           !memcmp(&selected_label->color, &f.app->theme.on_primary, sizeof selected_label->color));
    assert(cui_focused(f.app->ui) == part(f, f.child, false));

    key(f, CUI_BRIDGE_KEY_ENTER);
    step(f);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.child,
              CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(cui_queue_accessibility_action(f.app->ui, part(f, f.child, false),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    step(f);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.child,
              CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);

    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    click_decoration(f, badge, CUI_BRIDGE_POINTER_SECONDARY);
    step(f);
    cui_bridge_tree_context_notice_v1 context = requested(f, f.child, 0);
    assert(context.flags & CUI_BRIDGE_TREE_CONTEXT_POINTER_V1);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1,
                                            &f.alpha, 1) == CUI_BRIDGE_OK);
    step(f);
    click_decoration(f, badge, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    membership(f, f.child, false, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, f.child,
              CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_bridge_node both[] = {f.alpha, f.child};
    retained_selection(f, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1, both, 2);
    empty(f);

    assert(cui_bridge_set_disabled(f.app, f.child, 1) == CUI_BRIDGE_OK);
    step(f);
    click_decoration(f, badge, CUI_BRIDGE_POINTER_PRIMARY);
    step(f);
    assert(row_semantic(f, f.child)->disabled);
    empty(f);

    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "Display name") == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bridge_node_bounds(f.app, content, &inside) == CUI_BRIDGE_INVALID_STATE);
    assert(!tree_painted_text("Display name"));
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "Child") == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, f.child) && tree_painted_text("Display name"));
    assert(cui_bridge_tree_set_filter_v1(f.app, f.tree, "") == CUI_BRIDGE_OK);
    step(f);
    click(f, f.alpha, true);
    step(f);
    cui_bridge_notification_v1 closed = next(f, true);
    assert(same(closed.node, f.alpha) && !closed.legacy.checked);
    assert(cui_bridge_node_bounds(f.app, content, &inside) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_node_remove(f.app, content) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, badge, "Removed") == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_checked(f.app, f.alpha, 1) == CUI_BRIDGE_OK);
    step(f);
    assert(tree_painted_text("Child") && !tree_painted_text("MD"));
    assert(cui_bridge_tree_item_content_create_v1(f.app, f.child, "File content", &content) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, f.child) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, content, &inside) == CUI_BRIDGE_STALE_HANDLE);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void composing_does_not_mount_offscreen_tree_rows(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_set_visual_size(f.app, f.tree, 240, 56) == CUI_BRIDGE_OK);
    cui_bridge_node row;
    assert(cui_bridge_tree_item_content_create_v1(f.app, f.leaf, "Virtualized detail", &row) ==
           CUI_BRIDGE_OK);
    cui_bridge_node label = child(f.app, row, CUI_BRIDGE_LABEL, "Virtualized label");
    assert(cui_bridge_set_text(f.app, label, "Leaf detail") == CUI_BRIDGE_OK);
    step(f);
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(f.app, row, &bounds) == CUI_BRIDGE_INVALID_STATE);
    assert(!tree_painted_text("Leaf detail"));
    assert(cui_bridge_tree_reveal_item_v1(f.app, f.tree, f.leaf, CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1,
                                          0) == CUI_BRIDGE_OK);
    step(f);
    bounds = decoration_bounds(f, row);
    assert(bounds.height == 20 && tree_painted_text("Leaf detail"));
    assert(cui_bridge_node_remove(f.app, f.tree) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(f.app, row, &bounds) == CUI_BRIDGE_STALE_HANDLE);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void expect_preorder(tree_fixture f, const cui_bridge_node *items, const uint32_t *depths,
                            size_t count) {
    const cui_bridge_node_record *tree = bridge_node(f.app, f.tree);
    uint32_t slot = tree->first_child;
    for (size_t i = 0; i < count; i++) {
        assert(slot == items[i].slot);
        const cui_bridge_node_record *item = bridge_node(f.app, items[i]);
        assert(item && item->parent == f.tree.slot && item->step_status == depths[i]);
        slot = item->next_sibling;
    }
    assert(!slot && tree->last_child == (count ? items[count - 1].slot : 0));
}

static void move_subtrees_preserves_handles_and_events(void) {
    tree_fixture f = create(16);
    cui_bridge_node notes, content;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.child, "Notes", &notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, notes, "Notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_content_create_v1(f.app, notes, "Notes content", &content) ==
           CUI_BRIDGE_OK);
    cui_bridge_node label = child(f.app, content, CUI_BRIDGE_LABEL, "Notes label");
    assert(cui_bridge_set_text(f.app, label, "Project notes") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.child, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(f.app, f.tree, notes) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    step(f);
    cui_id notes_id = part(f, notes, false);
    assert(cui_queue_accessibility_action(f.app->ui, notes_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(f);

    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.beta, f.leaf, f.alpha, f.child, notes},
                    (uint32_t[]){0, 1, 1, 2, 3}, 5);
    activated(f, CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, notes,
              CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    step(f);
    empty(f);
    assert(row_semantic(f, f.alpha)->details.parent == part(f, f.beta, false));
    assert(row_semantic(f, f.alpha)->details.pos_in_set == 2);
    assert(row_semantic(f, f.alpha)->details.set_size == 2);
    const cui_semantic *entry = row_semantic(f, notes);
    assert(entry && entry->id == notes_id && entry->details.level == 4);
    assert(entry->details.parent == part(f, f.child, false));
    assert(row_semantic(f, f.child)->details.expanded);
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(f.app, label, &bounds) == CUI_BRIDGE_OK);
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &notes, 1);

    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.leaf, CUI_BRIDGE_TREE_MOVE_BEFORE_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.beta, f.alpha, f.child, notes, f.leaf},
                    (uint32_t[]){0, 1, 2, 3, 1}, 5);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, CUI_BRIDGE_TREE_MOVE_AFTER_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.beta, f.leaf, f.alpha, f.child, notes},
                    (uint32_t[]){0, 1, 0, 1, 2}, 5);
    assert(cui_bridge_tree_item_move_v1(f.app, f.beta, f.tree, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.alpha, f.child, notes, f.beta, f.leaf},
                    (uint32_t[]){0, 1, 2, 0, 1}, 5);
    /* A move can change hierarchy even when preorder positions stay put. */
    assert(cui_bridge_tree_item_move_v1(f.app, f.child, f.beta, CUI_BRIDGE_TREE_MOVE_BEFORE_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.alpha, f.child, notes, f.beta, f.leaf},
                    (uint32_t[]){0, 0, 1, 0, 1}, 5);
    assert(cui_bridge_tree_item_move_v1(f.app, f.child, f.alpha, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.alpha, f.child, notes, f.beta, f.leaf},
                    (uint32_t[]){0, 1, 2, 0, 1}, 5);

    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    const cui_bridge_node selected[] = {f.alpha, notes};
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, selected, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.beta, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(!row_semantic(f, f.alpha) && !row_semantic(f, notes));
    assert(cui_bridge_node_bounds(f.app, label, &bounds) == CUI_BRIDGE_INVALID_STATE);
    retained_selection(f, multi, selected, 2);
    assert(!bridge_node(f.app, f.beta)->checked);
    assert(cui_bridge_tree_reveal_item_v1(f.app, f.tree, notes, CUI_BRIDGE_TREE_REVEAL_CENTER_V1,
                                          1) == CUI_BRIDGE_OK);
    step(f);
    assert(row_semantic(f, notes) &&
           cui_bridge_node_bounds(f.app, label, &bounds) == CUI_BRIDGE_OK);
    assert(bridge_node(f.app, f.beta)->checked);
    cui_bridge_collection_notification_v1 event;
    assert(poll_membership(f, &event) == CUI_BRIDGE_EMPTY);

    cui_bridge_node other;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.beta, "Other", &other) == CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.beta, f.leaf, f.alpha, f.child, notes, other},
                    (uint32_t[]){0, 1, 1, 2, 3, 1}, 6);
    step(f);
    assert(row_semantic(f, other)->details.pos_in_set == 3);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void move_subtrees_rejects_without_partial_changes(void) {
    tree_fixture f = create(8);
    const cui_bridge_node original[] = {f.alpha, f.child, f.beta, f.leaf};
    const uint32_t levels[] = {0, 1, 0, 1};
    cui_bridge_node tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Other tree");
    cui_bridge_node foreign = child(f.app, tree, CUI_BRIDGE_ITEM, "Foreign Item");
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.child, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.alpha, CUI_BRIDGE_TREE_MOVE_AFTER_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, foreign, CUI_BRIDGE_TREE_MOVE_BEFORE_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.tree, CUI_BRIDGE_TREE_MOVE_BEFORE_V1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_move_v1(f.app, f.tree, f.alpha, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_remove(f.app, foreign) == CUI_BRIDGE_OK);
    cui_bridge_node reused = child(f.app, tree, CUI_BRIDGE_ITEM, "Reused Item");
    assert(reused.slot == foreign.slot && reused.generation != foreign.generation);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, foreign, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_STALE_HANDLE);
    expect_preorder(f, original, levels, 4);

    assert(cui_bridge_set_step_status(f.app, f.child, 3) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1) ==
           CUI_BRIDGE_INVALID_STATE);
    expect_preorder(f, original, (uint32_t[]){0, 3, 0, 1}, 4);
    assert(cui_bridge_set_step_status(f.app, f.child, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_move_v1(f.app, f.alpha, f.beta, CUI_BRIDGE_TREE_MOVE_BEFORE_V1) ==
           CUI_BRIDGE_OK);
    expect_preorder(f, original, levels, 4);
    step(f);
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &f.alpha, 1);
    empty(f);
    cui_bridge_destroy(f.app);
}

static cui_bridge_notification_v1 poll_drop(tree_fixture f, uint32_t tag) {
    cui_bridge_collection_notification_v1 record;
    uint32_t text_count = 0, selection_count = 99;
    char text[1] = {'x'};
    uint64_t mask = CUI_BRIDGE_COLLECTION_TREE_DROP_V2 | CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2 |
                    CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2 | CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 |
                    CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2;
    assert(cui_bridge_poll_collection_notification_v2(f.app, sizeof record, mask, &record, text,
                                                      sizeof text, &text_count, NULL, 0,
                                                      &selection_count, NULL) == CUI_BRIDGE_OK);
    assert(!text[0] && text_count == 1 && !selection_count);
    assert(record.notification.payload_kind == tag);
    return record.notification;
}

static cui_bridge_tree_drop_notice_v1 drop_notice(tree_fixture f, cui_bridge_node source,
                                                  cui_bridge_node anchor, uint8_t placement,
                                                  uint8_t pointer, uint16_t index) {
    cui_bridge_notification_v1 event = poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_DROP);
    assert(event.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           event.legacy.type == CUI_BRIDGE_EVENT_REQUEST);
    assert(event.node_kind == CUI_BRIDGE_ITEM && same(event.node, source));
    assert(same(event.legacy.node, source) && event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           event.frame_sequence && event.legacy.frame_sequence == event.frame_sequence);
    cui_bridge_tree_drop_notice_v1 drop = event.payload.tree_drop;
    assert(same(drop.tree, f.tree) && same(drop.anchor, anchor));
    if (drop.placement != placement || drop.pointer_type != pointer || drop.event_index != index)
        fprintf(stderr, "Drop slot %u to %u: expected %u/%u/%u, got %u/%u/%u\n", source.slot,
                anchor.slot, placement, pointer, index, drop.placement, drop.pointer_type,
                drop.event_index);
    assert(drop.placement == placement && drop.pointer_type == pointer &&
           drop.event_index == index);
    return drop;
}

static void drag_point(tree_fixture f, cui_event_type event, cui_id row, float fraction, float x,
                       cui_pointer_type type, uint64_t contact) {
    cui_rect r = cui_bounds(f.app->ui, row);
    assert(r.w > 0 && r.h > 0);
    assert(cui_queue_event(f.app->ui, (cui_event){.type = event,
                                                  .x = r.x + x,
                                                  .y = r.y + r.h * fraction,
                                                  .pointer_type = type,
                                                  .pointer_id = contact,
                                                  .pointer_device = 19}));
}

static void tree_drag(tree_fixture f, cui_bridge_node from, cui_bridge_node to, float fraction,
                      cui_pointer_type type, uint64_t contact) {
    cui_id source = part(f, from, false), target = part(f, to, false);
    drag_point(f, CUI_EVENT_POINTER_DOWN, source, .5f, 100, type, contact);
    drag_point(f, CUI_EVENT_POINTER_MOVE, target, fraction, 112, type, contact);
    drag_point(f, CUI_EVENT_POINTER_UP, target, fraction, 112, type, contact);
}

static void retained_drop_move_and_rejection(void) {
    tree_fixture f = create(8);
    uint32_t pointer = CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1;
    assert(!f.app->tree_drops && !bridge_node(f.app, f.tree)->tree_drag);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, 3) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.alpha, pointer) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, (cui_bridge_node){0}, pointer) ==
           CUI_BRIDGE_STALE_HANDLE);
    tree_drag(f, f.child, f.beta, .5f, CUI_POINTER_MOUSE, 0);
    step(f);
    empty(f);
    assert(!f.app->tree_drops);

    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, pointer) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(f.app->tree_drops && bridge_node(f.app, f.tree)->tree_drag);
    secondary_press(f, f.child, false);
    tree_drag(f, f.child, f.beta, .5f, CUI_POINTER_PEN, 10);
    step(f);
    cui_bridge_tree_drop_notice_v1 drop = drop_notice(
        f, f.child, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1, CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1, 4);
    empty(f);
    expect_preorder(f, (cui_bridge_node[]){f.alpha, f.child, f.beta, f.leaf},
                    (uint32_t[]){0, 1, 0, 1}, 4);
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &f.alpha, 1);
    assert(cui_bridge_tree_item_move_v1(f.app, f.child, drop.anchor, drop.placement) ==
           CUI_BRIDGE_OK);
    step(f);
    empty(f);
    assert(row_semantic(f, f.child)->details.parent == part(f, f.beta, false));
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &f.alpha, 1);

    tree_drag(f, f.child, f.leaf, .8f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_OFF_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, f.leaf) == CUI_BRIDGE_OK);
    drop = drop_notice(f, f.child, f.leaf, CUI_BRIDGE_TREE_MOVE_AFTER_V1,
                       CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    assert(cui_bridge_tree_item_move_v1(f.app, f.child, drop.anchor, drop.placement) ==
           CUI_BRIDGE_STALE_HANDLE);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void retained_drop_order_and_cancellation(void) {
    tree_fixture f = create(8);
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1,
                                            &f.alpha, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_row_activation_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_context_requests_v1(f.app, f.tree, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) ==
           CUI_BRIDGE_OK);
    step(f);
    click(f, f.child, false);
    tree_drag(f, f.child, f.beta, .5f, CUI_POINTER_MOUSE, 0);
    secondary_press(f, f.beta, false);
    click(f, f.leaf, false);
    step(f);
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP).payload.tree_membership.item,
                f.child));
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION).node, f.child));
    drop_notice(f, f.child, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 4);
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_CONTEXT).node, f.beta));
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP).payload.tree_membership.item,
                f.leaf));
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION).node, f.leaf));
    empty(f);
    const cui_bridge_node set[] = {f.alpha, f.child, f.leaf};
    retained_selection(f, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1, set, 3);

    /* Disable a live drag. Its same-row release must not toggle membership or
     * invoke the row. In the next frame a fresh tap works normally. */
    cui_id source = part(f, f.child, false);
    drag_point(f, CUI_EVENT_POINTER_DOWN, source, .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, source, .5f, 112, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(bridge_node(f.app, f.tree)->tree_drag->state.dragging);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_OFF_V1) ==
           CUI_BRIDGE_OK);
    drag_point(f, CUI_EVENT_POINTER_UP, source, .5f, 112, CUI_POINTER_MOUSE, 0);
    step(f);
    empty(f);
    assert(!bridge_node(f.app, f.tree)->tree_drag);
    retained_selection(f, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1, set, 3);
    click(f, f.child, false);
    step(f);
    assert(!poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP).payload.tree_membership.selected);
    assert(same(poll_drop(f, CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION).node, f.child));
    empty(f);
    cui_bridge_destroy(f.app);
}

static void retained_drop_touch_and_capacity(void) {
    tree_fixture f = create(2);
    assert(cui_bridge_tree_set_drop_requests_v1(
               f.app, f.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1) == CUI_BRIDGE_OK);
    step(f);
    tree_drag(f, f.child, f.leaf, .2f, CUI_POINTER_TOUCH, 1);
    step(f);
    drop_notice(f, f.child, f.leaf, CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 2);
    empty(f);
    for (size_t i = 0; i < 3; ++i)
        tree_drag(f, f.child, f.leaf, .2f, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    for (uint16_t i = 2; i <= 5; i += 3)
        drop_notice(f, f.child, f.leaf, CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, i);
    empty(f);

    tree_drag(f, f.child, f.leaf, .2f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(f.app->event_count == 1);
    /* Polling through the older value API skips rather than exposing a Click. */
    empty(f);
    assert(!f.app->event_count);

    tree_drag(f, f.child, f.leaf, .2f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.child) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 record;
    uint32_t text_needed, selected_needed;
    char text[1];
    assert(cui_bridge_poll_collection_notification_v2(
               f.app, sizeof record, CUI_BRIDGE_COLLECTION_TREE_DROP_V2, &record, text, sizeof text,
               &text_needed, NULL, 0, &selected_needed, NULL) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static void retained_drops_in_two_trees(void) {
    tree_fixture f = create(8), second = f;
    assert(cui_bridge_set_visual_size(f.app, f.tree, 240, 112) == CUI_BRIDGE_OK);
    second.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Other files");
    second.alpha = child(f.app, second.tree, CUI_BRIDGE_ITEM, "Other first");
    second.beta = child(f.app, second.tree, CUI_BRIDGE_ITEM, "Other second");
    assert(cui_bridge_set_visual_size(f.app, second.tree, 240, 112) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(
               f.app, second.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) == CUI_BRIDGE_OK);
    step(f);
    cui_id origin = part(f, f.child, false), foreign = part(second, second.beta, false);
    drag_point(f, CUI_EVENT_POINTER_DOWN, origin, .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, foreign, .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_UP, foreign, .5f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    empty(f);
    tree_drag(f, f.child, f.beta, .5f, CUI_POINTER_MOUSE, 0);
    tree_drag(second, second.beta, second.alpha, .2f, CUI_POINTER_MOUSE, 0);
    step(f);
    drop_notice(f, f.child, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    drop_notice(second, second.beta, second.alpha, CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 5);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void retained_drop_edge_scroll(void) {
    tree_fixture f = create(8);
    cui_bridge_node last = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Last");
    assert(cui_bridge_set_visual_size(f.app, f.tree, 240, 60) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) ==
           CUI_BRIDGE_OK);
    step(f);
    empty(f);

    cui_bridge_node_record *tree = &f.app->nodes[f.tree.slot];
    drag_point(f, CUI_EVENT_POINTER_DOWN, part(f, f.alpha, false), .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, tree->id, .97f, 100, CUI_POINTER_MOUSE, 0);
    for (unsigned i = 0; i < 24; ++i) {
        step(f);
        assert(!f.app->event_count);
    }
    assert(tree->tree_state.scroll == 80);
    drag_point(f, CUI_EVENT_POINTER_UP, part(f, last, false), .8f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    drop_notice(f, f.alpha, last, CUI_BRIDGE_TREE_MOVE_AFTER_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 0);
    empty(f);
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &f.alpha, 1);
    cui_bridge_destroy(f.app);
}

static void move_selected_subtrees_as_one_batch(void) {
    tree_fixture f = create(8);
    cui_bridge_node notes;
    assert(cui_bridge_tree_item_append_child_v1(f.app, f.child, "Notes", &notes) == CUI_BRIDGE_OK);
    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    const cui_bridge_node selected[] = {f.alpha, notes, f.leaf};
    assert(cui_bridge_tree_set_selection_v1(f.app, f.tree, multi, selected, 3) == CUI_BRIDGE_OK);
    const cui_bridge_node requested[] = {f.leaf, notes, f.alpha};
    assert(cui_bridge_tree_items_move_v1(f.app, requested, 3, f.beta,
                                         CUI_BRIDGE_TREE_MOVE_INTO_V1) == CUI_BRIDGE_OK);
    expect_preorder(f, (cui_bridge_node[]){f.beta, f.alpha, f.child, notes, f.leaf},
                    (uint32_t[]){0, 1, 2, 3, 1}, 5);
    retained_selection(f, multi, selected, 3);
    step(f);
    assert(row_semantic(f, f.alpha)->details.parent == part(f, f.beta, false));
    assert(row_semantic(f, f.alpha)->details.pos_in_set == 1);
    assert(row_semantic(f, f.leaf)->details.pos_in_set == 2);
    empty(f);
    cui_bridge_destroy(f.app);
}

static void transfer_subtrees_preserves_handles_and_history(void) {
    tree_fixture source = create(16), destination = source;
    destination.tree = child(source.app, source.root, CUI_BRIDGE_TREE, "Other files");
    cui_bridge_node archive = child(source.app, destination.tree, CUI_BRIDGE_ITEM, "Archive");
    assert(cui_bridge_set_checked(source.app, archive, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(source.app, destination.tree, archive) == CUI_BRIDGE_OK);
    cui_bridge_node content, notes;
    assert(cui_bridge_tree_item_content_create_v1(source.app, source.child, "Child content",
                                                  &content) == CUI_BRIDGE_OK);
    notes = child(source.app, content, CUI_BRIDGE_LABEL, "Copied by handle");
    assert(cui_bridge_set_text(source.app, notes, "Moved row content") == CUI_BRIDGE_OK);
    const uint32_t multi = CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1;
    const uint32_t single = CUI_BRIDGE_TREE_SINGLE_SELECTION_V1;
    const cui_bridge_node membership[] = {source.child, source.beta, source.leaf};
    assert(cui_bridge_tree_set_selection_v1(source.app, source.tree, multi, membership, 3) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(
               source.app, source.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) == CUI_BRIDGE_OK);
    step(source);
    tree_drag(source, source.child, source.beta, .5f, CUI_POINTER_MOUSE, 0);
    step(source);
    assert(cui_bridge_tree_reveal_item_v1(source.app, source.tree, source.child,
                                          CUI_BRIDGE_TREE_REVEAL_NEAREST_V1, 0) == CUI_BRIDGE_OK);

    const cui_bridge_node moved[] = {source.leaf, source.alpha};
    assert(cui_bridge_tree_items_move_v1(source.app, moved, 2, archive,
                                         CUI_BRIDGE_TREE_MOVE_INTO_V1) == CUI_BRIDGE_OK);
    expect_preorder(source, &source.beta, (uint32_t[]){0}, 1);
    expect_preorder(destination,
                    (cui_bridge_node[]){archive, source.alpha, source.child, source.leaf},
                    (uint32_t[]){0, 1, 2, 1}, 4);
    assert(!source.app->nodes[source.tree.slot].tree_reveal_item.slot);
    retained_selection(source, multi, &source.beta, 1);
    retained_selection(destination, single, &archive, 1);
    drop_notice(source, source.child, source.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    empty(source);
    step(source);
    assert(!row_semantic(source, source.child));
    assert(row_semantic(destination, source.child)->details.parent ==
           part(destination, source.alpha, false));
    assert(row_semantic(destination, source.leaf)->details.pos_in_set == 2);
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(source.app, notes, &bounds) == CUI_BRIDGE_OK);
    empty(source);

    assert(cui_bridge_tree_items_move_v1(source.app, &source.beta, 1, destination.tree,
                                         CUI_BRIDGE_TREE_MOVE_INTO_V1) == CUI_BRIDGE_OK);
    expect_preorder(source, NULL, NULL, 0);
    retained_selection(source, multi, NULL, 0);
    assert(cui_bridge_set_selected(source.app, destination.tree, source.child) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_items_move_v1(source.app, &source.alpha, 1, source.tree,
                                         CUI_BRIDGE_TREE_MOVE_INTO_V1) == CUI_BRIDGE_OK);
    expect_preorder(source, (cui_bridge_node[]){source.alpha, source.child}, (uint32_t[]){0, 1}, 2);
    retained_selection(destination, single, NULL, 0);
    step(source);
    empty(source);
    cui_bridge_destroy(source.app);
}

static void batch_move_validates_both_trees_before_writing(void) {
    tree_fixture f = create(8), destination = f;
    destination.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Destination");
    cui_bridge_node anchor = child(f.app, destination.tree, CUI_BRIDGE_ITEM, "Anchor");
    const uint32_t into = CUI_BRIDGE_TREE_MOVE_INTO_V1;
    assert(cui_bridge_tree_items_move_v1(f.app, NULL, 0, anchor, into) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_items_move_v1(f.app, (cui_bridge_node[]){f.alpha, f.alpha}, 2, anchor,
                                         into) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_items_move_v1(f.app, (cui_bridge_node[]){f.alpha, anchor}, 2, anchor,
                                         into) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_items_move_v1(f.app, (cui_bridge_node[]){f.alpha, f.beta}, 2, f.leaf,
                                         into) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_node deleted = child(f.app, f.tree, CUI_BRIDGE_ITEM, "Deleted");
    assert(cui_bridge_node_remove(f.app, deleted) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_items_move_v1(f.app, (cui_bridge_node[]){f.alpha, deleted}, 2, anchor,
                                         into) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_set_step_status(f.app, anchor, 2) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_items_move_v1(f.app, &f.alpha, 1, anchor, into) ==
           CUI_BRIDGE_INVALID_STATE);
    expect_preorder(destination, &anchor, (uint32_t[]){2}, 1);
    assert(cui_bridge_set_step_status(f.app, anchor, 0) == CUI_BRIDGE_OK);

    cui_bridge_node full[63] = {anchor};
    uint32_t depth[63] = {0};
    for (size_t i = 1; i < 63; ++i) {
        char key[24];
        snprintf(key, sizeof key, "Destination %u", (unsigned)i);
        full[i] = child(f.app, destination.tree, CUI_BRIDGE_ITEM, key);
    }
    /* The requested root plus its descendant exceed the one free Item slot. */
    assert(cui_bridge_tree_items_move_v1(f.app, &f.alpha, 1, anchor, into) == CUI_BRIDGE_CAPACITY);
    expect_preorder(f, (cui_bridge_node[]){f.alpha, f.child, f.beta, f.leaf},
                    (uint32_t[]){0, 1, 0, 1}, 4);
    expect_preorder(destination, full, depth, 63);
    retained_selection(f, CUI_BRIDGE_TREE_SINGLE_SELECTION_V1, &f.alpha, 1);
    assert(cui_bridge_tree_items_move_v1(f.app, &f.leaf, 1, full[62],
                                         CUI_BRIDGE_TREE_MOVE_AFTER_V1) == CUI_BRIDGE_OK);
    assert(f.app->nodes[destination.tree.slot].last_child == f.leaf.slot);
    cui_bridge_destroy(f.app);
}

static void configure_transfer(tree_fixture f, uint32_t mode, uint32_t group) {
    assert(cui_bridge_set_visual_size(f.app, f.tree, 240, 100) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, mode) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_set_drop_group_v1(f.app, f.tree, group) == CUI_BRIDGE_OK);
}

static void drag_between(tree_fixture from, cui_bridge_node item, cui_id target, float fraction,
                         cui_pointer_type pointer, uint64_t contact) {
    drag_point(from, CUI_EVENT_POINTER_DOWN, part(from, item, false), .5f, 100, pointer, contact);
    drag_point(from, CUI_EVENT_POINTER_MOVE, target, fraction, 100, pointer, contact);
    drag_point(from, CUI_EVENT_POINTER_UP, target, fraction, 100, pointer, contact);
}

static cui_bridge_tree_transfer_notice_v1 transfer_notice(tree_fixture from, cui_bridge_node item,
                                                          cui_bridge_node destination,
                                                          cui_bridge_node anchor, uint8_t placement,
                                                          uint8_t pointer, uint16_t index) {
    cui_bridge_notification_v1 event = poll_drop(from, CUI_BRIDGE_PAYLOAD_TREE_TRANSFER);
    assert(event.kind == CUI_BRIDGE_NOTIFY_REQUEST &&
           event.legacy.type == CUI_BRIDGE_EVENT_REQUEST);
    assert(event.node_kind == CUI_BRIDGE_ITEM && same(event.node, item));
    assert(same(event.legacy.node, item) && event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME &&
           event.frame_sequence == from.app->last_core_frame);
    cui_bridge_tree_transfer_notice_v1 transfer = event.payload.tree_transfer;
    assert(same(transfer.destination, destination) && same(transfer.anchor, anchor));
    assert(transfer.placement == placement && transfer.pointer_type == pointer &&
           transfer.event_index == index);
    return transfer;
}

static void retained_cross_tree_transfer_requests(void) {
    tree_fixture f = create(8), other = f;
    other.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Archive");
    other.alpha = child(f.app, other.tree, CUI_BRIDGE_ITEM, "Archived item");
    cui_id row = part(other, other.alpha, false), area = bridge_node(f.app, other.tree)->id;
    assert(cui_bridge_tree_set_drop_group_v1(f.app, f.tree, 4) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_set_drop_group_v1(f.app, f.alpha, 4) == CUI_BRIDGE_INVALID_STATE);
    assert(!f.app->tree_transfers);
    configure_transfer(f, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1, 4);
    configure_transfer(other, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1, 3);
    step(f);
    drag_between(f, f.child, row, .8f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(!f.app->event_count);

    assert(cui_bridge_tree_set_drop_group_v1(f.app, other.tree, 4) == CUI_BRIDGE_OK);
    drag_between(f, f.child, row, .8f, CUI_POINTER_TOUCH, 2);
    step(f);
    assert(!f.app->event_count);
    configure_transfer(other, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1, 4);
    drag_between(f, f.child, row, .8f, CUI_POINTER_TOUCH, 3);
    step(f);
    transfer_notice(f, f.child, other.tree, other.alpha, CUI_BRIDGE_TREE_MOVE_AFTER_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1, 2);
    assert(bridge_node(f.app, f.child)->parent == f.tree.slot);

    /* The destination rendered first. Its branch center accepts Into. */
    drag_between(other, other.alpha, part(f, f.beta, false), .5f, CUI_POINTER_PEN, 1);
    step(f);
    transfer_notice(other, other.alpha, f.tree, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1, 2);

    /* Disabled rows do not become root targets. Empty space can accept Into. */
    assert(cui_bridge_set_disabled(f.app, other.alpha, 1) == CUI_BRIDGE_OK);
    step(f);
    drag_between(f, f.child, row, .5f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(!f.app->event_count);
    drag_point(f, CUI_EVENT_POINTER_DOWN, part(f, f.child, false), .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, area, .52f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    step(f);
    cui_rect bounds = cui_bounds(f.app->ui, area);
    bool highlighted = false;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *draw = &submitted.commands[i];
        highlighted |= draw->type == CUI_DRAW_BORDER && draw->stroke == 2 &&
                       draw->bounds.x == bounds.x && draw->bounds.y == bounds.y &&
                       draw->bounds.w == bounds.w && draw->bounds.h == bounds.h;
    }
    assert(highlighted && !f.app->event_count);
    drag_point(f, CUI_EVENT_POINTER_UP, area, .52f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    cui_bridge_tree_transfer_notice_v1 request =
        transfer_notice(f, f.child, other.tree, other.tree, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                        CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 0);
    assert(cui_bridge_tree_items_move_v1(f.app, &f.child, 1, request.anchor, request.placement) ==
           CUI_BRIDGE_OK);
    step(f);
    assert(bridge_node(f.app, f.child)->parent == other.tree.slot && !f.app->event_count);

    drag_between(f, f.alpha, area, .75f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(f.app->event_count == 1);
    empty(f);
    assert(!f.app->event_count);

    drag_between(other, f.child, part(f, f.beta, false), .5f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(cui_bridge_node_remove(f.app, f.leaf) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(f.app, f.beta) == CUI_BRIDGE_OK);
    transfer_notice(other, f.child, f.tree, f.beta, CUI_BRIDGE_TREE_MOVE_INTO_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);

    drag_between(other, f.child, bridge_node(f.app, f.tree)->id, .9f, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(f.app->event_count == 1);
    assert(cui_bridge_node_remove(f.app, f.child) == CUI_BRIDGE_OK);
    cui_bridge_collection_notification_v1 record;
    uint32_t text_count, item_count;
    char text[1];
    assert(cui_bridge_poll_collection_notification_v2(
               f.app, sizeof record, CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2, &record, text,
               sizeof text, &text_count, NULL, 0, &item_count, NULL) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static void retained_cross_tree_capacity_and_omission(void) {
    tree_fixture f = create(2), other = f;
    cui_bridge_node panel = child(f.app, f.root, CUI_BRIDGE_COLLAPSIBLE, "Archive panel");
    other.tree = child(f.app, panel, CUI_BRIDGE_TREE, "Archive");
    other.alpha = child(f.app, other.tree, CUI_BRIDGE_ITEM, "Archived item");
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    configure_transfer(f, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1, 4);
    configure_transfer(other, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1, 4);
    step(f);
    cui_id origin = part(f, f.child, false), target = part(other, other.alpha, false);
    drag_between(f, f.child, target, .5f, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_set_open(f.app, panel, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(!f.app->event_count);
    assert(cui_bridge_set_open(f.app, panel, 1) == CUI_BRIDGE_OK);
    step(f);

    drag_point(f, CUI_EVENT_POINTER_DOWN, origin, .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, target, .5f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    key(f, CUI_BRIDGE_KEY_ESCAPE);
    drag_point(f, CUI_EVENT_POINTER_UP, target, .5f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    assert(!f.app->event_count);

    drag_between(other, other.alpha, origin, .8f, CUI_POINTER_MOUSE, 0);
    drag_between(f, f.child, target, .2f, CUI_POINTER_MOUSE, 0);
    drag_between(f, f.child, target, .8f, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    transfer_notice(other, other.alpha, f.tree, f.child, CUI_BRIDGE_TREE_MOVE_AFTER_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    transfer_notice(f, f.child, other.tree, other.alpha, CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 5);
    assert(!f.app->event_count);
    cui_bridge_destroy(f.app);
}

static void retained_cross_tree_edge_scroll(void) {
    tree_fixture f = create(8), other = f;
    other.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Scrollable Archive");
    cui_bridge_node last = {0};
    for (unsigned i = 0; i < 6; ++i) {
        char label[16];
        snprintf(label, sizeof label, "Item %u", i);
        last = child(f.app, other.tree, CUI_BRIDGE_ITEM, label);
    }
    configure_transfer(f, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1, 4);
    configure_transfer(other, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1, 4);
    step(f);
    cui_bridge_node_record *tree = bridge_node(f.app, other.tree);
    drag_point(f, CUI_EVENT_POINTER_DOWN, part(f, f.alpha, false), .5f, 100, CUI_POINTER_MOUSE, 0);
    drag_point(f, CUI_EVENT_POINTER_MOVE, tree->id, .97f, 100, CUI_POINTER_MOUSE, 0);
    for (unsigned i = 0; i < 24; ++i)
        step(f);
    assert(tree->tree_state.scroll == 68 && !f.app->event_count);
    drag_point(f, CUI_EVENT_POINTER_UP, part(other, last, false), .8f, 100, CUI_POINTER_MOUSE, 0);
    step(f);
    transfer_notice(f, f.alpha, other.tree, last, CUI_BRIDGE_TREE_MOVE_AFTER_V1,
                    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 0);
    cui_bridge_destroy(f.app);
}

static void retained_variable_height_rows(void) {
    tree_fixture f = create(8), other = f;
    other.tree = child(f.app, f.root, CUI_BRIDGE_TREE, "Archive");
    other.alpha = child(f.app, other.tree, CUI_BRIDGE_ITEM, "Other item");
    assert(cui_bridge_set_visual_size(f.app, f.tree, 240, 115) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, other.tree, 240, 120) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.tree, 56) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, 56.5f) == CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, NAN) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, .25f) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, 4097) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(f);
    assert(cui_bounds(f.app->ui, part(f, f.alpha, false)).h == 28);
    cui_rect tall = cui_bounds(f.app->ui, part(f, f.child, false));
    cui_rect beta = cui_bounds(f.app->ui, part(f, f.beta, false));
    assert(tall.h == 56.5f && beta.y == tall.y + tall.h);
    assert(!f.app->event_count);

    /* Release placement uses the row height painted when the input arrived. */
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1) ==
           CUI_BRIDGE_OK);
    step(f);
    tree_drag(f, f.beta, f.child, .4f, CUI_POINTER_MOUSE, 0);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, 28) == CUI_BRIDGE_OK);
    step(f);
    drop_notice(f, f.beta, f.child, CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
                CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1, 2);
    assert(!f.app->event_count);
    assert(cui_bridge_tree_set_drop_requests_v1(f.app, f.tree, CUI_BRIDGE_TREE_DROP_OFF_V1) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, 56.5f) == CUI_BRIDGE_OK);
    step(f);

    click(f, f.child, false);
    step(f);
    assert(same(next(f, true).legacy.selected, f.child));
    key(f, CUI_BRIDGE_KEY_END);
    step(f);
    assert(same(next(f, true).legacy.selected, f.leaf));
    cui_bridge_node_record *from = bridge_node(f.app, f.tree);
    assert(from->tree_state.scroll == 25.5f && !f.app->event_count);
    assert(cui_bridge_tree_items_move_v1(f.app, &f.child, 1, other.tree,
                                         CUI_BRIDGE_TREE_MOVE_INTO_V1) == CUI_BRIDGE_OK);
    step(f);
    tall = cui_bounds(f.app->ui, part(other, f.child, false));
    assert(tall.h == 56.5f && from->tree_state.scroll == 0);
    assert(cui_bridge_tree_item_set_row_height_v1(f.app, f.child, 0) == CUI_BRIDGE_OK);
    step(f);
    assert(cui_bounds(f.app->ui, part(other, f.child, false)).h == 28);
    assert(!f.app->event_count);
    cui_bridge_destroy(f.app);
}

int main(void) {
    assert(cui_bridge_notification_v1_size() == sizeof(cui_bridge_notification_v1));
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_TREE_V1);
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1);
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2);
    preorder_and_legacy();
    aggregate_and_typeahead();
    capacity_and_historical_handles();
    absent_previous_selection();
    activation_opt_in_and_order();
    activation_bounded_prefix_and_lifetime();
    activation_filters_input();
    omitted_tree_does_not_replay_invocation();
    two_trees_reuse_workspace();
    accessibility_actions();
    context_request_order_and_inputs();
    context_queue_capacity_and_compatibility();
    context_omitted_tree();
    lazy_branches();
    lazy_authoring_errors();
    filter_preserves_tree_events();
    filter_tracks_authored_items();
    reveal_loaded_item();
    reveal_before_input();
    reveal_waits_for_submission();
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2);
    multiple_selection_api();
    multiple_selection_order();
    multiple_selection_capacity();
    composed_items_keep_tree_interactions();
    composing_does_not_mount_offscreen_tree_rows();
    move_subtrees_preserves_handles_and_events();
    move_subtrees_rejects_without_partial_changes();
    assert(cui_bridge_collection_notification_payloads_v2() & CUI_BRIDGE_COLLECTION_TREE_DROP_V2);
    retained_drop_move_and_rejection();
    retained_drop_order_and_cancellation();
    retained_drop_touch_and_capacity();
    retained_drops_in_two_trees();
    retained_drop_edge_scroll();
    move_selected_subtrees_as_one_batch();
    transfer_subtrees_preserves_handles_and_history();
    batch_move_validates_both_trees_before_writing();
    assert(cui_bridge_collection_notification_payloads_v2() &
           CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2);
    retained_cross_tree_transfer_requests();
    retained_cross_tree_capacity_and_omission();
    retained_cross_tree_edge_scroll();
    retained_variable_height_rows();
    tree_fills_pane_with_scoped_type();
}
