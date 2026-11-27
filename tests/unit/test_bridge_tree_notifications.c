/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"
#include <assert.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node tree, alpha, child, beta, leaf;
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
    cui_bridge_node root = child(f.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    f.tree = child(f.app, root, CUI_BRIDGE_TREE, "tree");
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
static cui_bridge_notification_v1 next(tree_fixture f, bool typed) {
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[1] = {'x'};
    cui_bridge_status status =
        typed ? cui_bridge_poll_value_notification_v1(f.app, sizeof event, CUI_BRIDGE_VALUE_TREE_V1,
                                                      &event, text, sizeof text, &required)
              : cui_bridge_poll_notification_v1(f.app, sizeof event, &event, text, sizeof text,
                                                &required);
    assert(status == CUI_BRIDGE_OK && required == 1 && !text[0]);
    assert(event.kind == CUI_BRIDGE_NOTIFY_CHANGE && event.legacy.type == CUI_BRIDGE_EVENT_CHANGE);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence &&
           event.frame_sequence == event.legacy.frame_sequence &&
           same(event.node, event.legacy.node));
    assert(!event.text_length && !event.legacy.text_length);
    assert(event.payload_kind == (typed ? CUI_BRIDGE_PAYLOAD_TREE : CUI_BRIDGE_PAYLOAD_LEGACY));
    return event;
}
static void empty(tree_fixture f) {
    cui_bridge_notification_v1 event;
    uint32_t required;
    char text[1];
    assert(cui_bridge_poll_value_notification_v1(f.app, sizeof event, CUI_BRIDGE_VALUE_TREE_V1,
                                                 &event, text, sizeof text,
                                                 &required) == CUI_BRIDGE_EMPTY);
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

    assert(cui_bridge_queue_text(f.app, "a") == CUI_BRIDGE_OK);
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
int main(void) {
    assert(cui_bridge_notification_v1_size() == sizeof(cui_bridge_notification_v1));
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_TREE_V1);
    preorder_and_legacy();
    aggregate_and_typeahead();
    capacity_and_historical_handles();
    absent_previous_selection();
}
