/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>

static cui_draw_list submitted;
static bool fail_allocation;
static cui_draw_list capture_frame(cui_context *ui) {
    submitted = cui_end_frame(ui);
    return submitted;
}
static void *test_malloc(size_t size) {
    if (fail_allocation) {
        fail_allocation = false;
        return NULL;
    }
    return malloc(size);
}
static void *test_calloc(size_t count, size_t size) {
    if (fail_allocation) {
        fail_allocation = false;
        return NULL;
    }
    return calloc(count, size);
}

#define CUI_BRIDGE_BUILD 1
#define cui_end_frame capture_frame
#define malloc test_malloc
#define calloc test_calloc
#include "../../src/bridge/cui_bridge.c"
#undef calloc
#undef malloc
#undef cui_end_frame

static cui_bridge_node make_node(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                                 const char *name) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, name, &node) == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_COLUMN)
        assert(cui_bridge_set_text(app, node, name) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static void key(cui_bridge_app *app, uint32_t key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void click(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect r = bounds(app, node);
    float x = r.x + r.width / 2, y = r.y + r.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static bool is_open(cui_bridge_app *app, cui_bridge_node popover) {
    uint32_t open;
    assert(cui_bridge_get_open(app, popover, &open) == CUI_BRIDGE_OK);
    return open != 0;
}

static cui_semantic_popup expect_link(cui_bridge_app *app, cui_bridge_node anchor,
                                      cui_id controls) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_semantic *node = &semantics[i];
        if (node->id == app->nodes[anchor.slot].id) {
            assert(node->details.controls == controls && node->details.expanded == (controls != 0));
            return cui_semantic_popup_v1(app->ui, i);
        }
    }
    assert(false);
    return CUI_SEMANTIC_POPUP_NONE;
}

static bool take_event(cui_bridge_app *app, cui_bridge_node node, cui_bridge_event_type kind,
                       uint32_t value) {
    cui_bridge_event_ex event;
    uint32_t required;
    char payload[8];
    cui_bridge_status status =
        cui_bridge_poll_event_ex(app, &event, payload, sizeof payload, &required);
    if (status == CUI_BRIDGE_EMPTY)
        return false;
    assert(status == CUI_BRIDGE_OK && event.type == kind && event.node.slot == node.slot);
    assert(event.value == value);
    return true;
}

static void test_options(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 720,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    assert(cui_bridge_set_gap(app, root, 10) == CUI_BRIDGE_OK);
    /* Deliberately submit the panel before its two possible anchors. */
    cui_bridge_node panel = make_node(app, root, CUI_BRIDGE_POPOVER, "Account actions");
    cui_bridge_node disabled = make_node(app, panel, CUI_BRIDGE_BUTTON, "Unavailable");
    cui_bridge_node profile = make_node(app, panel, CUI_BRIDGE_BUTTON, "Profile");
    cui_bridge_node account = make_node(app, root, CUI_BRIDGE_BUTTON, "Account");
    cui_bridge_node outside = make_node(app, root, CUI_BRIDGE_BUTTON, "Other");
    assert(cui_bridge_set_disabled(app, disabled, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_INVALID_STATE);

    cui_bridge_popover_config_v1 config = {
        .anchor = CUI_BRIDGE_POPOVER_LEFT_CENTER_V1,
        .flags = CUI_BRIDGE_POPOVER_ARROW_V1 | CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 |
                 CUI_BRIDGE_POPOVER_KEEP_POINTER_FOCUS_V1 | CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1,
        .width = 260,
        .height = 176,
        .margin = 8,
        .offset = 7};
    assert(cui_bridge_popover_configure_v1(app, account, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof config, NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof config - 1, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof config, &config) == CUI_BRIDGE_OK);

    cui_bridge_popover_config_v1 bad = config;
    bad.flags |= (1u << 31);
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof bad, &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    bad = config;
    bad.width = NAN;
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof bad, &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    bad = config;
    bad.flags &= ~CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1;
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof bad, &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    bad = config;
    bad.anchor = 8;
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof bad, &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    assert(cui_bridge_set_anchor(app, panel, account) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect unavailable;
    assert(is_open(app, panel) && cui_needs_redraw(app->ui));
    assert(cui_bridge_node_bounds(app, panel, &unavailable) == CUI_BRIDGE_INVALID_STATE);
    expect_link(app, account, 0);
    step(app);
    cui_id panel_id = app->nodes[panel.slot].surface_state.overlay.id;
    cui_id account_id = app->nodes[account.slot].id;
    cui_bridge_rect trigger_rect = bounds(app, account), rect = bounds(app, panel);
    assert(rect.width == config.width && rect.height == config.height);
    assert(fabsf(rect.x - trigger_rect.x - trigger_rect.width - 13) < .1f);
    assert(expect_link(app, account, panel_id) == CUI_SEMANTIC_POPUP_DIALOG);
    assert(cui_focused(app->ui) == app->nodes[profile.slot].id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(take_event(app, profile, CUI_BRIDGE_EVENT_CLICK, 0));

    /* Live wrapping/position changes are measured once, then the panel settles. */
    assert(cui_bridge_set_text(app, account, "Account for this workspace") == CUI_BRIDGE_OK);
    step(app);
    assert(cui_needs_redraw(app->ui) && bounds(app, panel).x == rect.x);
    step(app);
    trigger_rect = bounds(app, account);
    rect = bounds(app, panel);
    assert(fabsf(rect.x - trigger_rect.x - trigger_rect.width - 13) < .1f);
    step(app);
    assert(!cui_needs_redraw(app->ui));

    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!is_open(app, panel) && cui_focused(app->ui) == account_id);
    assert(expect_link(app, account, 0) == CUI_SEMANTIC_POPUP_NONE);
    assert(take_event(app, panel, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CANCELLED));
    assert(cui_bridge_node_bounds(app, panel, &unavailable) == CUI_BRIDGE_INVALID_STATE);

    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    click(app, outside);
    assert(!is_open(app, panel) && cui_focused(app->ui) == app->nodes[outside.slot].id);
    assert(take_event(app, panel, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CANCELLED));
    assert(take_event(app, outside, CUI_BRIDGE_EVENT_CLICK, 0));

    config.flags |=
        CUI_BRIDGE_POPOVER_NO_ESCAPE_DISMISS_V1 | CUI_BRIDGE_POPOVER_NO_OUTSIDE_DISMISS_V1;
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    click(app, outside);
    assert(is_open(app, panel) && take_event(app, outside, CUI_BRIDGE_EVENT_CLICK, 0));
    assert(cui_bridge_set_anchor(app, panel, outside) == CUI_BRIDGE_OK);
    step(app);
    expect_link(app, account, 0);
    step(app);
    expect_link(app, outside, panel_id);
    assert(cui_bridge_node_remove(app, outside) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, panel));
    assert(take_event(app, panel, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CLOSED));

    assert(cui_bridge_popover_configure_v1(app, panel, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, panel, account) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(is_open(app, panel));
    expect_link(app, account, 0);
    assert(cui_bridge_node_remove(app, panel) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, panel, sizeof config, &config) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_remove_open_popover(bool click_outside) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 640,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Account");
    cui_bridge_node popup = make_node(app, root, CUI_BRIDGE_POPOVER, "Account actions");
    cui_bridge_node action = make_node(app, popup, CUI_BRIDGE_BUTTON, "Profile");
    cui_bridge_node other = make_node(app, root, CUI_BRIDGE_BUTTON, "Other tools");
    cui_bridge_popover_config_v1 config = {.flags = CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1};
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(take_event(app, action, CUI_BRIDGE_EVENT_CLICK, 0));
    assert(cui_bridge_node_remove(app, popup) == CUI_BRIDGE_OK);
    assert(cui_needs_redraw(app->ui));
    if (click_outside) {
        click(app, other);
        assert(take_event(app, other, CUI_BRIDGE_EVENT_CLICK, 0));
    } else {
        step(app);
    }
    assert(cui_focused(app->ui) == app->nodes[click_outside ? other.slot : trigger.slot].id);
    expect_link(app, trigger, 0);
    assert(!take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, 0));
    cui_bridge_destroy(app);
}

static void test_hidden_anchor(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 640,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node collapse = make_node(app, root, CUI_BRIDGE_COLLAPSIBLE, "Account");
    cui_bridge_node trigger = make_node(app, collapse, CUI_BRIDGE_BUTTON, "Settings");
    cui_bridge_node popup = make_node(app, root, CUI_BRIDGE_POPOVER, "Settings actions");
    cui_bridge_popover_config_v1 config = {.width = 180, .height = 135};
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    cui_bridge_rect unused;
    step(app);
    step(app);
    assert(is_open(app, popup));
    assert(cui_bridge_node_bounds(app, popup, &unused) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_open(app, collapse, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(bounds(app, popup).width == 180);
    assert(cui_bridge_set_open(app, collapse, 0) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(is_open(app, popup));
    assert(cui_bridge_node_bounds(app, popup, &unused) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_open(app, popup, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, popup));
    assert(take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CLOSED));
    cui_bridge_destroy(app);
}

static void queue_button_at(cui_bridge_app *app, cui_bridge_rect rect,
                            cui_bridge_pointer_button button) {
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    assert(cui_bridge_queue_pointer_button_v1(app, CUI_BRIDGE_POINTER_DOWN, button, x, y) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer_button_v1(app, CUI_BRIDGE_POINTER_UP, button, x, y) ==
           CUI_BRIDGE_OK);
}

static void test_secondary_trigger(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 640,
                                  .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node popup = make_node(app, root, CUI_BRIDGE_POPOVER, "Account actions");
    cui_bridge_node profile = make_node(app, popup, CUI_BRIDGE_BUTTON, "Profile");
    cui_bridge_node collapse = make_node(app, root, CUI_BRIDGE_COLLAPSIBLE, "Workspace");
    cui_bridge_node trigger = make_node(app, collapse, CUI_BRIDGE_BUTTON, "Account");
    cui_bridge_node another = make_node(app, root, CUI_BRIDGE_POPOVER, "Other account actions");
    cui_bridge_node blocker = make_node(app, root, CUI_BRIDGE_DIALOG, "Modal");
    cui_bridge_popover_config_v1 config = {
        .width = 180,
        .height = 135,
        .flags = CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1,
    };
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, another, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, collapse, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect target = bounds(app, trigger);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(!is_open(app, popup));
    assert(!take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));

    config.flags |= CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1;
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, another, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer_button_v1(app, CUI_BRIDGE_POINTER_DOWN,
                                              (cui_bridge_pointer_button)3, 8,
                                              8) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_queue_pointer_button_v1(app, CUI_BRIDGE_POINTER_MOVE,
                                              CUI_BRIDGE_POINTER_SECONDARY, 8,
                                              8) == CUI_BRIDGE_INVALID_ARGUMENT);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_MIDDLE);
    step(app);
    assert(!is_open(app, popup));
    click(app, trigger);
    assert(!is_open(app, popup) && take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(!is_open(app, popup) && take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));

    /* Disabling or omitting the current trigger rejects a press already
     * routed to its last completed snapshot. */
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    assert(cui_bridge_set_disabled(app, trigger, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, popup) && !is_open(app, another));
    assert(cui_bridge_set_disabled(app, trigger, 0) == CUI_BRIDGE_OK);
    step(app);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    assert(cui_bridge_set_open(app, collapse, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, popup) && !is_open(app, another));
    assert(cui_bridge_set_open(app, collapse, 1) == CUI_BRIDGE_OK);
    step(app);
    target = bounds(app, trigger);

    /* A modal opened since the last snapshot blocks the outside trigger
     * even though it submits later than the trigger and both Popovers. */
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    assert(cui_bridge_set_open(app, blocker, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, popup) && !is_open(app, another));
    assert(cui_bridge_set_open(app, blocker, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(take_event(app, blocker, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CLOSED));

    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(is_open(app, popup) && !is_open(app, another));
    assert(cui_needs_redraw(app->ui));
    cui_bridge_rect unavailable;
    assert(cui_bridge_node_bounds(app, popup, &unavailable) == CUI_BRIDGE_INVALID_STATE);
    assert(!take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    step(app);
    assert(bounds(app, popup).width == config.width);
    expect_link(app, trigger, app->nodes[popup.slot].surface_state.overlay.id);
    assert(cui_focused(app->ui) == app->nodes[profile.slot].id);

    target = bounds(app, trigger);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    queue_button_at(app, target, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(is_open(app, popup) && !take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, 0));
    step(app);
    assert(!is_open(app, popup) && !is_open(app, another));
    assert(take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CLOSED));
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_link(app, trigger, 0);
    step(app);
    assert(!take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, 0));
    cui_bridge_destroy(app);
}

static cui_bridge_status poll_dismissal(cui_bridge_app *app, uint32_t mask,
                                        cui_bridge_notification_v1 *notice) {
    uint32_t required = 0;
    char text[1];
    return cui_bridge_poll_value_notification_v1(app, sizeof *notice, mask, notice, text,
                                                 sizeof text, &required);
}

static cui_bridge_notification_v1 expect_dismissal(cui_bridge_app *app, cui_bridge_node popup,
                                                   unsigned cause, unsigned source,
                                                   cui_bridge_surface_result result) {
    cui_bridge_notification_v1 event;
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_OK);
    assert(event.node.slot == popup.slot && event.node.generation == popup.generation);
    assert(event.kind == CUI_BRIDGE_NOTIFY_REQUEST && event.node_kind == CUI_BRIDGE_POPOVER);
    assert(event.payload_kind == CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS && event.text_length == 0);
    assert(event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence);
    const cui_bridge_popover_dismiss_notice_v1 *notice = &event.payload.popover_dismiss;
    assert(notice->cause == cause && notice->source == source && notice->result == result);
    assert(notice->flags ==
           (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1));
    return event;
}

static void test_dismissal_requests(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 640,
                                        .height = 480,
                                        .max_events = 2};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node popup = make_node(app, root, CUI_BRIDGE_POPOVER, "Workspace settings");
    cui_bridge_node save = make_node(app, popup, CUI_BRIDGE_BUTTON, "Save changes");
    cui_bridge_node outside = make_node(app, root, CUI_BRIDGE_BUTTON, "Outside");
    cui_bridge_node collapse = make_node(app, root, CUI_BRIDGE_COLLAPSIBLE, "Workspace");
    cui_bridge_node trigger = make_node(app, collapse, CUI_BRIDGE_BUTTON, "Settings");
    cui_bridge_node modal = make_node(app, root, CUI_BRIDGE_DIALOG, "Confirm workspace");
    cui_bridge_popover_config_v1 config = {
        .anchor = CUI_BRIDGE_POPOVER_LEFT_CENTER_V1,
        .flags = CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 | CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1 |
                 CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1,
        .width = 180,
        .height = 135,
    };
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, collapse, 1) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_rect trigger_rect = bounds(app, trigger);
    queue_button_at(app, trigger_rect, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(is_open(app, popup));
    step(app);
    const cui_id panel_id = app->nodes[popup.slot].surface_state.overlay.id;
    const cui_id close_id = cui_surface_part_id(panel_id, 1);
    assert(cui_focused(app->ui) == app->nodes[save.slot].id);
    expect_link(app, trigger, panel_id);

    /* Input order and multiplicity are preserved within the panel submission.
     * Queue overflow does not change logical state or replay dropped requests. */
    cui_event escape = {
        .type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE, .modifiers = CUI_MOD_SHIFT};
    for (unsigned i = 0; i < 3; ++i)
        assert(cui_queue_event(app->ui, escape));
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(is_open(app, popup) && cui_focused(app->ui) == app->nodes[save.slot].id);
    for (uint32_t i = 0; i < 2; ++i) {
        cui_bridge_notification_v1 event = expect_dismissal(
            app, popup, CUI_BRIDGE_POPOVER_DISMISS_ESCAPE_V1,
            CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, CUI_BRIDGE_SURFACE_CANCELLED);
        assert(event.frame_sequence == app->last_core_frame);
        assert(event.payload.popover_dismiss.event_index == i);
        assert(event.payload.popover_dismiss.modifiers == CUI_BRIDGE_MOD_SHIFT);
        assert(event.payload.popover_dismiss.x == 0 && event.payload.popover_dismiss.y == 0);
        assert(!cui_event_consumed(app->ui, i));
    }
    step(app);
    cui_bridge_notification_v1 event;
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    expect_link(app, trigger, panel_id);

    /* A vetoed outside request leaves the ordinary outside Click intact. */
    cui_bridge_rect other = bounds(app, outside);
    queue_button_at(app, other, CUI_BRIDGE_POINTER_PRIMARY);
    step(app);
    event = expect_dismissal(app, popup, CUI_BRIDGE_POPOVER_DISMISS_OUTSIDE_PRESS_V1,
                             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(event.payload.popover_dismiss.x == other.x + other.width / 2);
    assert(event.payload.popover_dismiss.y == other.y + other.height / 2);
    assert(event.payload.popover_dismiss.event_index == 0);
    assert(!cui_event_consumed(app->ui, 0));
    assert(take_event(app, outside, CUI_BRIDGE_EVENT_CLICK, 0));
    assert(is_open(app, popup) && cui_focused(app->ui) == app->nodes[outside.slot].id);

    /* Accessibility activation uses its exact close control and carries no
     * pointer position. Owner acceptance queues one ordinary completed Close. */
    const cui_event activation = {.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                  .accessibility_target = close_id,
                                  .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE};
    assert(cui_queue_event(app->ui, activation));
    step(app);
    const cui_bridge_notification_v1 copy =
        expect_dismissal(app, popup, CUI_BRIDGE_POPOVER_DISMISS_CLOSE_BUTTON_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, CUI_BRIDGE_SURFACE_CLOSED);
    assert(copy.payload.popover_dismiss.event_index == 0);
    assert(copy.payload.popover_dismiss.x == 0 && copy.payload.popover_dismiss.y == 0);
    assert(is_open(app, popup));
    assert(cui_bridge_set_open(app, popup, 0) == CUI_BRIDGE_OK);
    assert(is_open(app, popup));
    step(app);
    assert(!is_open(app, popup));
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_OK);
    assert(event.kind == CUI_BRIDGE_NOTIFY_LIFECYCLE &&
           event.payload_kind == CUI_BRIDGE_PAYLOAD_SURFACE);
    assert(event.payload.surface_result == CUI_BRIDGE_SURFACE_CLOSED &&
           event.frame_sequence > copy.frame_sequence);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_link(app, trigger, 0);
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);

    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    queue_button_at(app, trigger_rect, CUI_BRIDGE_POINTER_SECONDARY);
    queue_button_at(app, trigger_rect, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    event = expect_dismissal(app, popup, CUI_BRIDGE_POPOVER_DISMISS_SECONDARY_TRIGGER_V1,
                             CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, CUI_BRIDGE_SURFACE_CLOSED);
    assert(event.payload.popover_dismiss.event_index == 0 && cui_event_consumed(app->ui, 0));
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    step(app);
    assert(is_open(app, popup));

    /* Disabled routes, omitted panels and a blocking modal suppress requests. */
    cui_bridge_popover_config_v1 disabled = config;
    disabled.flags |= CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1 | CUI_BRIDGE_POPOVER_NO_ESCAPE_DISMISS_V1 |
                      CUI_BRIDGE_POPOVER_NO_OUTSIDE_DISMISS_V1;
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof disabled, &disabled) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, trigger, 1) == CUI_BRIDGE_OK);
    assert(cui_queue_event(app->ui, activation) && cui_queue_event(app->ui, escape));
    queue_button_at(app, trigger_rect, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, trigger, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, collapse, 0) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, close_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_event(app->ui, escape));
    step(app);
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_open(app, collapse, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_accessibility_action_supported(app->ui, close_id, CUI_ACCESSIBILITY_ACTIVATE));
    queue_button_at(app, trigger_rect, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    assert(is_open(app, popup));
    assert(cui_bridge_set_open(app, modal, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(take_event(app, modal, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CLOSED));
    step(app);

    /* Legacy and unnegotiated poll views skip the request. */
    queue_button_at(app, other, CUI_BRIDGE_POINTER_PRIMARY);
    step(app);
    assert(take_event(app, outside, CUI_BRIDGE_EVENT_CLICK, 0));
    queue_button_at(app, other, CUI_BRIDGE_POINTER_PRIMARY);
    step(app);
    assert(poll_dismissal(app, 0, &event) == CUI_BRIDGE_OK);
    assert(event.node.slot == outside.slot && event.kind == CUI_BRIDGE_NOTIFY_ACTIVATE);
    assert(poll_dismissal(app, 0, &event) == CUI_BRIDGE_EMPTY);
    assert(is_open(app, popup));

    assert(cui_bridge_node_remove(app, trigger) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, popup));
    assert(take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, CUI_BRIDGE_SURFACE_CLOSED));
    assert(cui_bridge_set_anchor(app, popup, outside) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    queue_button_at(app, other, CUI_BRIDGE_POINTER_SECONDARY);
    step(app);
    assert(app->event_count == 1);
    assert(cui_bridge_node_remove(app, popup) == CUI_BRIDGE_OK);
    assert(poll_dismissal(app, CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
    assert(copy.payload.popover_dismiss.cause == CUI_BRIDGE_POPOVER_DISMISS_CLOSE_BUTTON_V1);
}

static bool same_panel(cui_rect command, cui_bridge_rect panel) {
    return command.x == panel.x && command.y == panel.y && command.w == panel.width &&
           command.h == panel.height;
}

static size_t check_shadow_casters(cui_bridge_rect panel, const cui_bridge_box_shadows_v1 *style) {
    size_t count = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *c = &submitted.commands[i];
        if (c->type != CUI_DRAW_DROP_SHADOW && c->type != CUI_DRAW_INSET_SHADOW)
            continue;
        if (!same_panel(c->shadow.caster, panel))
            continue;
        if (style) {
            assert(count < style->count);
            const cui_bridge_box_shadow_v1 layer = style->layers[count];
            assert(c->type == (layer.kind ? CUI_DRAW_INSET_SHADOW : CUI_DRAW_DROP_SHADOW));
            assert(c->shadow.layer.sigma == layer.sigma &&
                   c->shadow.layer.color.r == (layer.rgba >> 24) &&
                   c->shadow.radii.top_left == style->top_left &&
                   c->shadow.radii.bottom_right == style->bottom_right);
        }
        ++count;
    }
    return count;
}

static void test_panel_style(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 680,
                                        .height = 430};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_ROOT_VIEW, "App");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Account");
    cui_bridge_node popup = make_node(app, root, CUI_BRIDGE_POPOVER, "Workspace account");
    cui_bridge_node action = make_node(app, popup, CUI_BRIDGE_BUTTON, "Manage settings");
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    const cui_bridge_popover_config_v1 config = {.anchor = CUI_BRIDGE_POPOVER_TOP_LEFT_V1,
                                                 .flags = CUI_BRIDGE_POPOVER_ARROW_V1 |
                                                          CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 |
                                                          CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1,
                                                 .width = 260,
                                                 .height = 140,
                                                 .margin = 6};
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);

    cui_bridge_shadow_target_v1 target = {sizeof target, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, popup, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_POPUP &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    target.role = CUI_BRIDGE_SHADOW_ROOT;
    assert(cui_bridge_shadow_target_query_v1(app, popup, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK &&
           !info.flags);
    target.role = CUI_BRIDGE_SHADOW_MAIN;
    assert(cui_bridge_shadow_target_query_v1(app, popup, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK &&
           !info.flags && info.canonical_role == UINT32_MAX);
    assert(!cui_bridge_box_shadows_supported_v1(CUI_BRIDGE_POPOVER));
    target.role = CUI_BRIDGE_SHADOW_POPUP;

    const cui_bridge_popover_style_v1 paint = {
        .flags = CUI_BRIDGE_POPOVER_FILL_V1 | CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 |
                 CUI_BRIDGE_POPOVER_RADIUS_V1 | CUI_BRIDGE_POPOVER_PADDING_V1 |
                 CUI_BRIDGE_POPOVER_BORDER_V1,
        .fill_rgba = 0xf02040ff,
        .title_rgba = 0xd0ffc0ff,
        .border_rgba = 0xffc040ff,
        .radius = 20,
        .padding = 26,
        .border_width = 3};
    assert(cui_bridge_popover_set_style_v1(app, trigger, sizeof paint, &paint) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof paint - 1, &paint) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    fail_allocation = true;
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof paint, &paint) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);

    const cui_bridge_box_shadows_v1 shadows = {
        .struct_size = sizeof shadows,
        .schema_version = 1,
        .count = 2,
        .top_left = 20,
        .top_right = 20,
        .bottom_left = 20,
        .bottom_right = 20,
        .layers = {{.offset_y = 2, .sigma = 6, .rgba = 0x812050cc},
                   {.offset_y = 1, .sigma = 2, .kind = CUI_BOX_SHADOW_INSET, .rgba = 0x212040cc}}};
    fail_allocation = true;
    assert(cui_bridge_set_target_box_shadows_v1(app, popup, sizeof target, &target, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!fail_allocation);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_bridge_rect panel = bounds(app, popup);
    assert(check_shadow_casters(panel, NULL) == 3);
    assert(bounds(app, action).x == panel.x + 12);

    cui_bridge_popover_style_v1 local = paint;
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof local, &local) == CUI_BRIDGE_OK);
    local.padding = NAN;
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof local, &local) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    local = paint;
    local.flags |= 1u << 5;
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof local, &local) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_box_shadows_v1 local_shadows = shadows;
    assert(cui_bridge_set_target_box_shadows_v1(app, popup, sizeof target, &target,
                                                sizeof local_shadows,
                                                &local_shadows) == CUI_BRIDGE_OK);
    local_shadows.layers[0].sigma = NAN;
    assert(cui_bridge_set_target_box_shadows_v1(app, popup, sizeof target, &target,
                                                sizeof local_shadows,
                                                &local_shadows) == CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    assert(bounds(app, action).x == panel.x + paint.padding);
    assert(check_shadow_casters(panel, &shadows) == 2);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    bool fill = false, border = false, title = false, arrow = false;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *c = &submitted.commands[i];
        if (c->type == CUI_DRAW_RECT && same_panel(c->bounds, panel))
            fill |= c->color.r == 0xf0 && c->color.g == 0x20 && c->custom_corners &&
                    c->corner_radii.top_left == 20;
        if (c->type == CUI_DRAW_BORDER && same_panel(c->bounds, panel))
            border |= c->color.r == 0xff && c->color.g == 0xc0 && c->stroke == 3;
        if (c->type == CUI_DRAW_TEXT && c->text.length == 17 &&
            !memcmp(c->text.data, "Workspace account", 17))
            title |= c->color.r == 0xd0 && c->color.g == 0xff;
        if (c->type == CUI_DRAW_MESH && c->mesh.vertex_count == 3)
            arrow |= fabsf(c->mesh.color.r - 0.8713671f) < .0001f; /* linear red for 0xf0 */
    }
    assert(fill);
    assert(border);
    assert(title);
    assert(arrow);
    assert(!take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, 0));
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(take_event(app, action, CUI_BRIDGE_EVENT_CLICK, 0));

    local_shadows = shadows;
    local_shadows.count = 0;
    assert(cui_bridge_set_target_box_shadows_v1(app, popup, sizeof target, &target,
                                                sizeof local_shadows,
                                                &local_shadows) == CUI_BRIDGE_OK);
    step(app);
    assert(check_shadow_casters(panel, NULL) == 0 && bounds(app, action).x == panel.x + 26);
    assert(cui_bridge_reset_target_box_shadows_v1(app, popup, sizeof target, &target) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(check_shadow_casters(panel, NULL) == 3 && bounds(app, action).x == panel.x + 26);
    assert(cui_bridge_popover_set_style_v1(app, popup, 0, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(check_shadow_casters(panel, NULL) == 3 && bounds(app, action).x == panel.x + 12);
    assert(bounds(app, popup).x == panel.x);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!is_open(app, popup) && cui_focused(app->ui) == app->nodes[trigger.slot].id);
    assert(take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, CUI_SURFACE_CANCELLED));
    assert(check_shadow_casters(panel, NULL) == 0);

    local = (cui_bridge_popover_style_v1){.appearance = CUI_BRIDGE_POPOVER_STYLE_BARE_V1};
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof local, &local) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popup, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_id panel_id = app->nodes[popup.slot].surface_state.overlay.id;
    cui_rect legacy = cui_bounds(app->ui, panel_id);
    assert(legacy.w > 0 && bounds(app, action).x == legacy.x);
    assert(cui_bridge_popover_set_style_v1(app, popup, 0, NULL) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, action).x == legacy.x + app->theme.padding);
    assert(cui_bridge_node_remove(app, popup) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_set_style_v1(app, popup, sizeof paint, &paint) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void expect_card_change(cui_bridge_app *app, cui_bridge_node card, bool open) {
    cui_bridge_event_ex event;
    uint32_t size;
    char text[128];
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &size) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == card.slot &&
           event.node.generation == card.generation && event.checked == open);
}

static void test_retained_hover_card(void) {
    cui_bridge_options options = {.struct_size = sizeof options,
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 480,
                                  .height = 320};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Team profile");
    cui_bridge_node card = make_node(app, root, CUI_BRIDGE_HOVER_CARD, "Profile actions");
    cui_bridge_node label = make_node(app, card, CUI_BRIDGE_LABEL, "Owns workspace permissions");
    cui_bridge_node action = make_node(app, card, CUI_BRIDGE_BUTTON, "View profile");
    cui_bridge_node next = make_node(app, root, CUI_BRIDGE_BUTTON, "View directory");
    assert(cui_bridge_set_anchor(app, card, trigger) == CUI_BRIDGE_OK);
    cui_bridge_hover_card_config_v1 config = {
        .flags = CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 | CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
                 CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1,
        .anchor = CUI_BRIDGE_POPOVER_LEFT_CENTER_V1,
        .width = 210,
        .max_height = 140,
        .gap = 9,
        .open_delay = .125f,
        .close_delay = .125f,
        .panel = {.appearance = CUI_BRIDGE_POPOVER_STYLE_THEMED_V1,
                  .flags = CUI_BRIDGE_POPOVER_FILL_V1 | CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 |
                           CUI_BRIDGE_POPOVER_PADDING_V1,
                  .padding = 14,
                  .fill_rgba = 0x31475cff,
                  .title_rgba = 0xf1c25dff}};
    assert(cui_bridge_hover_card_configure_v1(app, trigger, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_STATE);
    fail_allocation = true;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) ==
           CUI_BRIDGE_OUT_OF_MEMORY);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) == CUI_BRIDGE_OK);
    const cui_bridge_hover_card_config_v1 saved = config;
    config.width = 50;
    config.gap = -INFINITY;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    config = saved;
    config.panel.padding = NAN;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config - 1, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);

    step(app);
    assert(!is_open(app, card) && app->event_count == 0);
    expect_link(app, trigger, 0);
    cui_focus(app->ui, app->nodes[trigger.slot].id);
    assert(cui_bridge_step(app, .0625f) == CUI_BRIDGE_OK && !is_open(app, card));
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK && !is_open(app, card));
    assert(cui_bridge_step(app, .0625f) == CUI_BRIDGE_OK && is_open(app, card));
    expect_card_change(app, card, true);
    step(app);
    assert(app->event_count == 0);
    expect_link(app, trigger, app->nodes[card.slot].id);
    cui_bridge_rect rect = bounds(app, card), anchor = bounds(app, trigger);
    assert(rect.x == anchor.x + anchor.width + 9 && rect.width == 210);
    assert(rect.height > 30 && rect.height <= 140 && bounds(app, label).x == rect.x + 14);
    bool panel_painted = false, caption_painted = false;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *paint = &submitted.commands[i];
        if (paint->type == CUI_DRAW_RECT && paint->bounds.x == rect.x &&
            paint->bounds.y == rect.y && paint->color.r == 0x31 && paint->color.g == 0x47 &&
            paint->color.b == 0x5c)
            panel_painted = true;
        if (paint->type == CUI_DRAW_TEXT && paint->color.r == 0xf1 && paint->color.g == 0xc2 &&
            paint->color.b == 0x5d)
            caption_painted = true;
    }
    assert(panel_painted && caption_painted);

    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id && is_open(app, card));
    click(app, action);
    assert(take_event(app, action, CUI_BRIDGE_EVENT_CLICK, 0) && is_open(app, card));
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[next.slot].id && is_open(app, card));
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 470, 310) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK && !is_open(app, card));
    assert(cui_focused(app->ui) == app->nodes[next.slot].id);
    expect_card_change(app, card, false);
    expect_link(app, trigger, 0);

    cui_focus(app->ui, app->nodes[trigger.slot].id);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK && is_open(app, card));
    expect_card_change(app, card, true);
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!is_open(app, card) && cui_focused(app->ui) == app->nodes[trigger.slot].id);
    expect_card_change(app, card, false);

    cui_focus(app->ui, app->nodes[next.slot].id);
    step(app);
    cui_focus(app->ui, app->nodes[trigger.slot].id);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK && is_open(app, card));
    expect_card_change(app, card, true);
    assert(cui_bridge_hover_card_configure_v1(app, card, 0, NULL) == CUI_BRIDGE_OK);
    assert(is_open(app, card) && !app->event_count);
    step(app);
    assert(is_open(app, card) && !app->event_count);
    expect_link(app, trigger, 0);
    assert(bounds(app, card).width == 240);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof saved, &saved) == CUI_BRIDGE_OK);
    step(app);
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    assert(cui_bridge_set_disabled(app, trigger, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, card) && !cui_focused(app->ui));
    expect_card_change(app, card, false);
    expect_link(app, trigger, 0);
    assert(cui_bridge_set_disabled(app, trigger, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, anchor.x + 2, anchor.y + 2) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK && is_open(app, card));
    expect_card_change(app, card, true);
    cui_focus(app->ui, app->nodes[action.slot].id);
    assert(cui_focused(app->ui) == app->nodes[action.slot].id);
    assert(cui_bridge_node_remove(app, card) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_focused(app->ui) == app->nodes[trigger.slot].id && !app->event_count);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof saved, &saved) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void queue_touch(cui_bridge_app *app, cui_event_type type, float x, float y,
                        uint64_t contact) {
    assert(cui_queue_event(app->ui, (cui_event){.type = type,
                                                .pointer_type = CUI_POINTER_TOUCH,
                                                .pointer_device = 7,
                                                .pointer_id = contact,
                                                .x = x,
                                                .y = y}));
}

static void activate(cui_bridge_app *app, cui_bridge_node node) {
    assert(
        cui_queue_event(app->ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                             .accessibility_target = app->nodes[node.slot].id,
                                             .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
}

static void test_retained_hover_card_tap(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 480,
                                        .height = 320};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node trigger = make_node(app, root, CUI_BRIDGE_BUTTON, "Team profile");
    cui_bridge_node replacement = make_node(app, root, CUI_BRIDGE_BUTTON, "Other profile");
    cui_bridge_node label = make_node(app, root, CUI_BRIDGE_LABEL, "Team");
    cui_bridge_node card = make_node(app, root, CUI_BRIDGE_HOVER_CARD, "Profile actions");
    cui_bridge_node child = make_node(app, card, CUI_BRIDGE_BUTTON, "View profile");
    const uint32_t tap = CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
                         CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1 | CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 |
                         CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1;
    const cui_bridge_hover_card_config_v1 config = {.flags =
                                                        tap | CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1,
                                                    .anchor = CUI_BRIDGE_POPOVER_LEFT_CENTER_V1,
                                                    .open_delay = 5,
                                                    .close_delay = 5,
                                                    .gap = 12};
    cui_bridge_hover_card_config_v1 invalid = {.flags = CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1};
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_anchor(app, card, label) == CUI_BRIDGE_OK);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_anchor(app, card, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, card, label) == CUI_BRIDGE_INVALID_ARGUMENT);

    step(app);
    const cui_bridge_rect trigger_rect = bounds(app, trigger);
    const float x = trigger_rect.x + trigger_rect.width / 2;
    const float y = trigger_rect.y + trigger_rect.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, x, y) == CUI_BRIDGE_OK);
    cui_focus(app->ui, app->nodes[trigger.slot].id);
    step(app);
    assert(!is_open(app, card) && !app->event_count);
    expect_link(app, trigger, 0);
    queue_touch(app, CUI_EVENT_POINTER_DOWN, x, y, 1);
    queue_touch(app, CUI_EVENT_CANCEL, 0, 0, 1);
    queue_touch(app, CUI_EVENT_POINTER_UP, x, y, 1);
    step(app);
    assert(!is_open(app, card) && !app->event_count);
    queue_touch(app, CUI_EVENT_POINTER_DOWN, x, y, 2);
    step(app);
    assert(!is_open(app, card));
    queue_touch(app, CUI_EVENT_POINTER_UP, x, y, 2);
    step(app);
    assert(is_open(app, card));
    assert(take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    expect_card_change(app, card, true);
    expect_link(app, trigger, app->nodes[card.slot].id);

    cui_focus(app->ui, app->nodes[trigger.slot].id);
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[replacement.slot].id);
    key(app, CUI_BRIDGE_KEY_TAB);
    assert(cui_focused(app->ui) == app->nodes[child.slot].id);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(take_event(app, child, CUI_BRIDGE_EVENT_CLICK, 0) && is_open(app, card));
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    expect_card_change(app, card, false);
    assert(!is_open(app, card) && cui_focused(app->ui) == app->nodes[trigger.slot].id);

    activate(app, trigger);
    activate(app, trigger);
    step(app);
    assert(take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    assert(take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    expect_card_change(app, card, true);
    assert(is_open(app, card) && !app->event_count);
    step(app);
    assert(is_open(app, card) && !app->event_count);

    /* Neither an unpaired release nor a matched drag dismisses the card. */
    queue_touch(app, CUI_EVENT_POINTER_UP, 465, 310, 3);
    queue_touch(app, CUI_EVENT_POINTER_DOWN, 465, 310, 4);
    queue_touch(app, CUI_EVENT_POINTER_MOVE, 440, 310, 4);
    queue_touch(app, CUI_EVENT_POINTER_UP, 465, 310, 4);
    step(app);
    assert(is_open(app, card) && !app->event_count);
    queue_touch(app, CUI_EVENT_POINTER_DOWN, 465, 310, 5);
    step(app);
    invalid = config;
    invalid.flags |= CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof invalid, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    queue_touch(app, CUI_EVENT_POINTER_UP, 465, 310, 5);
    step(app);
    expect_card_change(app, card, false);
    assert(!is_open(app, card));

    click(app, trigger);
    assert(take_event(app, trigger, CUI_BRIDGE_EVENT_CLICK, 0));
    expect_card_change(app, card, true);
    queue_touch(app, CUI_EVENT_POINTER_DOWN, 465, 310, 6);
    step(app);
    assert(cui_bridge_set_anchor(app, card, replacement) == CUI_BRIDGE_OK);
    queue_touch(app, CUI_EVENT_POINTER_UP, 465, 310, 6);
    step(app);
    assert(is_open(app, card) && !app->event_count);

    cui_bridge_hover_card_config_v1 raw = config;
    raw.flags = tap | CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof raw, &raw) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, 465, 310) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, card) && !cui_event_consumed(app->ui, 0));
    expect_card_change(app, card, false);

    activate(app, replacement);
    assert(cui_bridge_set_disabled(app, replacement, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, card) && !app->event_count);
    assert(cui_bridge_set_disabled(app, replacement, 0) == CUI_BRIDGE_OK);
    step(app);
    activate(app, replacement);
    step(app);
    assert(take_event(app, replacement, CUI_BRIDGE_EVENT_CLICK, 0));
    expect_card_change(app, card, true);
    assert(cui_bridge_node_remove(app, replacement) == CUI_BRIDGE_OK);
    step(app);
    assert(!is_open(app, card) && !app->event_count);
    cui_bridge_destroy(app);
}

static void test_retained_hover_card_tap_acceptance(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .max_events = 2,
                                        .width = 480,
                                        .height = 320};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    cui_bridge_node early = make_node(app, root, CUI_BRIDGE_HOVER_CARD, "Before anchor");
    cui_bridge_node late = make_node(app, root, CUI_BRIDGE_BUTTON, "After card");
    cui_bridge_node group = make_node(app, root, CUI_BRIDGE_BUTTON_GROUP, "Directory");
    cui_bridge_node segment = make_node(app, group, CUI_BRIDGE_BUTTON, "Team");
    cui_bridge_node card = make_node(app, root, CUI_BRIDGE_HOVER_CARD, "After anchor");
    const cui_bridge_hover_card_config_v1 config = {.flags = CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1};
    assert(cui_bridge_hover_card_configure_v1(app, early, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, early, late) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_anchor(app, card, segment) == CUI_BRIDGE_OK);
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) == CUI_BRIDGE_OK);

    step(app);
    activate(app, late);
    activate(app, late);
    step(app);
    assert(!is_open(app, early) && app->event_count == 2);
    /* The previous step has exhausted the queue before this Button is submitted.
     * Both the new Click and Change can be lost. The accepted action still opens. */
    activate(app, segment);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(is_open(app, card) && !is_open(app, early));
    assert(take_event(app, late, CUI_BRIDGE_EVENT_CLICK, 0));
    assert(take_event(app, late, CUI_BRIDGE_EVENT_CLICK, 0));
    step(app);
    assert(is_open(app, card) && !app->event_count);
    activate(app, segment);
    step(app);
    assert(take_event(app, segment, CUI_BRIDGE_EVENT_CLICK, 0));
    expect_card_change(app, card, false);
    assert(!is_open(app, card) && !app->event_count);
    cui_bridge_destroy(app);
}

static void test_nested_escape_request(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 640,
                                        .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node modal = make_node(app, root, CUI_BRIDGE_DIALOG, "Workspace");
    const cui_bridge_dialog_config_v1 dialog = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 350, .height = 270, .margin = 12};
    assert(cui_bridge_dialog_configure_v1(app, modal, sizeof dialog, &dialog) == CUI_BRIDGE_OK);
    cui_bridge_node body;
    assert(cui_bridge_dialog_slot_create_v1(app, modal, CUI_BRIDGE_DIALOG_BODY_V1, "body", &body) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node trigger = make_node(app, body, CUI_BRIDGE_BUTTON, "Account");
    const cui_bridge_node popup = make_node(app, body, CUI_BRIDGE_POPOVER, "Account details");
    make_node(app, popup, CUI_BRIDGE_LABEL, "Signed in");
    const cui_bridge_popover_config_v1 config = {.anchor = CUI_BRIDGE_POPOVER_TOP_LEFT_V1,
                                                 .flags = CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1,
                                                 .width = 180,
                                                 .height = 120};
    assert(cui_bridge_set_anchor(app, popup, trigger) == CUI_BRIDGE_OK);
    assert(cui_bridge_popover_configure_v1(app, popup, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_id trigger_id = app->nodes[trigger.slot].id;
    cui_focus(app->ui, trigger_id);
    assert(cui_bridge_set_open(app, popup, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(is_open(app, modal) && is_open(app, popup) && cui_focused(app->ui) == trigger_id);
    const cui_event escape = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE};
    assert(cui_queue_event(app->ui, escape));
    step(app);
    assert(is_open(app, modal) && is_open(app, popup));
    const cui_bridge_notification_v1 request =
        expect_dismissal(app, popup, CUI_BRIDGE_POPOVER_DISMISS_ESCAPE_V1,
                         CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, CUI_BRIDGE_SURFACE_CANCELLED);
    assert(request.payload.popover_dismiss.event_index == 0 && !cui_event_consumed(app->ui, 0));
    assert(cui_bridge_set_open(app, popup, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(take_event(app, popup, CUI_BRIDGE_EVENT_CLOSE, CUI_BRIDGE_SURFACE_CLOSED));
    assert(is_open(app, modal) && !is_open(app, popup) && cui_focused(app->ui) == trigger_id);
    assert(cui_queue_event(app->ui, escape));
    step(app);
    assert(!is_open(app, modal) &&
           take_event(app, modal, CUI_BRIDGE_EVENT_CLOSE, CUI_BRIDGE_SURFACE_CANCELLED));
    cui_bridge_destroy(app);
}

static void test_retained_hover_card_escape(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .width = 640,
                                        .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    const cui_bridge_node root = make_node(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root");
    const cui_bridge_node modal = make_node(app, root, CUI_BRIDGE_DIALOG, "Workspace");
    const cui_bridge_dialog_config_v1 dialog = {
        .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 350, .height = 270, .margin = 12};
    assert(cui_bridge_dialog_configure_v1(app, modal, sizeof dialog, &dialog) == CUI_BRIDGE_OK);
    cui_bridge_node body;
    assert(cui_bridge_dialog_slot_create_v1(app, modal, CUI_BRIDGE_DIALOG_BODY_V1, "body", &body) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node trigger = make_node(app, body, CUI_BRIDGE_BUTTON, "Account");
    const cui_bridge_node card = make_node(app, body, CUI_BRIDGE_HOVER_CARD, "Profile details");
    make_node(app, card, CUI_BRIDGE_BUTTON, "View profile");
    assert(cui_bridge_set_anchor(app, card, trigger) == CUI_BRIDGE_OK);
    cui_bridge_hover_card_config_v1 config = {.flags = CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1,
                                              .width = 180};
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    config.flags |= CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1;
    assert(cui_bridge_hover_card_configure_v1(app, card, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_open(app, modal, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_id trigger_id = app->nodes[trigger.slot].id;
    cui_focus(app->ui, trigger_id);
    step(app);
    assert(is_open(app, modal) && is_open(app, card) && cui_focused(app->ui) == trigger_id);
    expect_card_change(app, card, true);
    const cui_event escape = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE};
    assert(cui_queue_event(app->ui, escape) && cui_queue_event(app->ui, escape));
    step(app);
    assert(is_open(app, modal) && !is_open(app, card) && cui_focused(app->ui) == trigger_id);
    expect_card_change(app, card, false);
    assert(cui_queue_event(app->ui, escape));
    step(app);
    assert(!is_open(app, modal) &&
           take_event(app, modal, CUI_BRIDGE_EVENT_CLOSE, CUI_BRIDGE_SURFACE_CANCELLED));
    cui_bridge_destroy(app);
}

int main(void) {
    test_options();
    test_panel_style();
    test_retained_hover_card();
    test_retained_hover_card_tap();
    test_retained_hover_card_tap_acceptance();
    test_secondary_trigger();
    test_dismissal_requests();
    test_nested_escape_request();
    test_retained_hover_card_escape();
    test_hidden_anchor();
    test_remove_open_popover(false);
    test_remove_open_popover(true);
    return 0;
}
