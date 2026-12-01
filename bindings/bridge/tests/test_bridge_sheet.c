/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "cui/cui_bridge.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, handle, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void open_sheet(cui_bridge_app *app, cui_bridge_node sheet, uint32_t open) {
    assert(cui_bridge_set_open(app, sheet, open) == CUI_BRIDGE_OK);
}

static void expect_open(cui_bridge_app *app, cui_bridge_node sheet, uint32_t expected) {
    uint32_t open;
    assert(cui_bridge_get_open(app, sheet, &open) == CUI_BRIDGE_OK && open == expected);
}

static void expect_close(cui_bridge_app *app, cui_bridge_node sheet, double result) {
    char text[1];
    uint32_t length;
    cui_bridge_event_ex event;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &length) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLOSE && event.value == result &&
           event.node.slot == sheet.slot && event.node.generation == sheet.generation);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &length) == CUI_BRIDGE_EMPTY);
}

static void expect_no_event(cui_bridge_app *app) {
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
}

static void drag_sheet_edge(cui_bridge_app *app) {
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, 462, 300) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_MOVE, 300, 300) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, 300, 300) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
}

static void click_rect(cui_bridge_app *app, cui_bridge_rect rect) {
    float x = rect.x + rect.width * .5f, y = rect.y + rect.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
}

static void fixed_slots(const cui_bridge_options *options) {
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, sheet, header, reset, footer, apply, first = {0};
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SHEET, "settings", &sheet) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, sheet, "View preferences") == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_footer_create_v1(app, root, "footer", &footer) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "footer", NULL) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "footer", &footer) == CUI_BRIDGE_OK);
    cui_bridge_node unchanged = root;
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "other-footer", &unchanged) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(unchanged.slot == root.slot && unchanged.generation == root.generation);
    assert(cui_bridge_node_create(app, footer, CUI_BRIDGE_BUTTON, "apply", &apply) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, apply, "Apply changes") == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 20; ++i) {
        char key[16];
        snprintf(key, sizeof key, "setting-%u", i);
        cui_bridge_node item;
        assert(cui_bridge_node_create(app, sheet, CUI_BRIDGE_BUTTON, key, &item) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, item, "Preference") == CUI_BRIDGE_OK);
        if (i == 0)
            first = item;
    }
    assert(cui_bridge_sheet_header_create_v1(app, root, "header", &header) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_sheet_header_create_v1(app, sheet, "header", &header) == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_header_create_v1(app, sheet, "other-header", &unchanged) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(unchanged.slot == root.slot && unchanged.generation == root.generation);
    assert(cui_bridge_node_create(app, header, CUI_BRIDGE_BUTTON, "reset", &reset) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, reset, "Reset") == CUI_BRIDGE_OK);
    const cui_bridge_sheet_config_v1 config = {
        .edge = CUI_BRIDGE_SHEET_RIGHT_V1, .thickness = 250, .animation_seconds = .25f};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    cui_bridge_rect body_before = bounds(app, first), action_before = bounds(app, apply);
    cui_bridge_rect reset_before = bounds(app, reset);
    assert(reset_before.y + reset_before.height <= body_before.y);
    assert(action_before.y > body_before.y + body_before.height);
    assert(action_before.y + action_before.height <= options->height);
    assert(cui_bridge_queue_scroll(app, body_before.x + 10, body_before.y + 10, 0, -2) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(bounds(app, first).y < body_before.y);
    cui_bridge_rect action_after = bounds(app, apply);
    assert(action_after.x == action_before.x && action_after.y == action_before.y);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_rect reset_after = bounds(app, reset);
    assert(reset_after.x == reset_before.x && reset_after.y == reset_before.y);
    click_rect(app, reset_after);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == reset.slot &&
           event.node.generation == reset.generation);
    expect_no_event(app);
    expect_open(app, sheet, 1);
    click_rect(app, action_after);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == apply.slot &&
           event.node.generation == apply.generation);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    expect_open(app, sheet, 1);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    click_rect(app, bounds(app, reset));
    expect_no_event(app);
    click_rect(app, bounds(app, apply));
    status = cui_bridge_poll_event(app, &event);
    if (status == CUI_BRIDGE_OK)
        fprintf(stderr, "Unexpected event %d from slot %u during exit (Apply slot %u)\n",
                (int)event.type, event.node.slot, apply.slot);
    assert(status == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_SPACE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, header) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, reset, "Removed action") == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_sheet_header_create_v1(app, sheet, "replacement-header", &header) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_remove(app, footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, apply, "Removed action") == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_sheet_footer_create_v1(app, sheet, "replacement", &footer) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(app);
}

static void nonmodal_sheet(const cui_bridge_options *options, uint32_t policy) {
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, background, sheet, action;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "background", &background) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, background, "Refresh workspace") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SHEET, "details", &sheet) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, sheet, "Inspector") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, sheet, CUI_BRIDGE_BUTTON, "panel", &action) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Apply changes") == CUI_BRIDGE_OK);

    cui_bridge_sheet_config_v1 config = {
        .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
        .flags = CUI_BRIDGE_SHEET_NO_RESIZE_V1 | CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 |
                 CUI_BRIDGE_SHEET_NONMODAL_V1 | CUI_BRIDGE_SHEET_TRAP_FOCUS_V1,
        .thickness = 250,
        .animation_seconds = .25f};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    config.flags = CUI_BRIDGE_SHEET_NO_RESIZE_V1 | CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 | policy;
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click_rect(app, bounds(app, background));
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == background.slot);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    click_rect(app, bounds(app, background));
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == background.slot);
    expect_open(app, sheet, 1);
    expect_no_event(app);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK &&
           event.node.slot ==
               (policy == CUI_BRIDGE_SHEET_TRAP_FOCUS_V1 ? action.slot : background.slot));
    expect_no_event(app);

    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    click_rect(app, bounds(app, action));
    expect_open(app, sheet, 1);
    expect_no_event(app);
    click_rect(app, bounds(app, background));
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == background.slot);
    expect_no_event(app);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 0);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == background.slot);
    expect_no_event(app);
    cui_bridge_destroy(app);
}

int main(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 640,
                                        .height = 480};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root, sheet, background, body;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_BUTTON, "background", &background) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, background, "Background") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_SHEET, "sheet", &sheet) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, sheet, "Inspector") == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, sheet, CUI_BRIDGE_BUTTON, "body", &body) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, body, "Apply") == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    cui_bridge_rect button = bounds(app, background);

    cui_bridge_rect positions[4];
    for (uint32_t edge = CUI_BRIDGE_SHEET_LEFT_V1; edge <= CUI_BRIDGE_SHEET_BOTTOM_V1; ++edge) {
        cui_bridge_sheet_config_v1 config = {.edge = edge, .thickness = 180};
        assert(cui_bridge_sheet_configure_v1(app, background, sizeof config, &config) ==
               CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config - 1, &config) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
        config.edge = UINT32_MAX;
        assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        open_sheet(app, sheet, 1);
        assert(cui_bridge_sheet_configure_v1(app, sheet, 0, NULL) == CUI_BRIDGE_INVALID_STATE);
        assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
        positions[edge] = bounds(app, body);
        open_sheet(app, sheet, 0);
        assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
        expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);
    }
    assert(positions[0].x == positions[2].x && positions[0].x == positions[3].x);
    assert(positions[1].x - positions[0].x == 460);
    assert(positions[3].y - positions[2].y == 300);

    cui_bridge_sheet_config_v1 config = {
        .edge = CUI_BRIDGE_SHEET_RIGHT_V1,
        .thickness = 180,
        .flags = CUI_BRIDGE_SHEET_NO_RESIZE_V1 | CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 |
                 CUI_BRIDGE_SHEET_NO_ESCAPE_DISMISS_V1 | CUI_BRIDGE_SHEET_NO_OUTSIDE_DISMISS_V1};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    config.thickness = NAN;
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    drag_sheet_edge(app);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, 250, 300) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, 250, 300) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    assert(bounds(app, body).x == positions[1].x);
    expect_no_event(app);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    config = (cui_bridge_sheet_config_v1){.edge = CUI_BRIDGE_SHEET_RIGHT_V1, .thickness = 180};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    drag_sheet_edge(app);
    assert(bounds(app, body).x == positions[1].x - 162);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).x == positions[1].x);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    cui_bridge_sheet_style_v1 style = {.fields = CUI_BRIDGE_SHEET_PADDING_V1 |
                                                 CUI_BRIDGE_SHEET_RADIUS_V1 |
                                                 CUI_BRIDGE_SHEET_BACKDROP_V1,
                                       .padding = 28,
                                       .radius = 14};
    assert(cui_bridge_sheet_set_style_v1(app, sheet, sizeof style, &style) == CUI_BRIDGE_OK);
    style.padding = NAN;
    assert(cui_bridge_sheet_set_style_v1(app, sheet, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).x == 460 + 28);
    expect_no_event(app);
    const cui_bridge_shadow_target_v1 panel = {sizeof panel, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    cui_bridge_shadow_target_info_v1 target;
    assert(cui_bridge_shadow_target_query_v1(app, sheet, sizeof panel, &panel, sizeof target,
                                             &target) == CUI_BRIDGE_OK);
    assert(target.canonical_role == CUI_BRIDGE_SHADOW_POPUP &&
           target.flags ==
               (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    const cui_bridge_box_shadows_v1 shadows = {
        .struct_size = sizeof shadows,
        .schema_version = 1,
        .count = 1,
        .top_left = 14,
        .top_right = 14,
        .bottom_left = 14,
        .bottom_right = 14,
        .layers = {{.offset_x = -6, .sigma = 5, .rgba = 0x203060a0}}};
    assert(cui_bridge_set_target_box_shadows_v1(app, sheet, sizeof panel, &panel, sizeof shadows,
                                                &shadows) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(cui_bridge_sheet_set_style_v1(app, sheet, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).x == positions[1].x);
    assert(cui_bridge_reset_target_box_shadows_v1(app, sheet, sizeof panel, &panel) ==
           CUI_BRIDGE_OK);
    cui_bridge_sheet_insets_v1 insets = {.top = 32, .right = 19, .bottom = 8, .left = 11};
    assert(cui_bridge_sheet_set_insets_v1(app, background, sizeof insets, &insets) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_sheet_set_insets_v1(app, sheet, sizeof insets, &insets) == CUI_BRIDGE_OK);
    insets.top = NAN;
    assert(cui_bridge_sheet_set_insets_v1(app, sheet, sizeof insets - 1, &insets) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_sheet_set_insets_v1(app, sheet, sizeof insets, &insets) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    cui_bridge_rect adjusted = bounds(app, body);
    assert(adjusted.x == positions[1].x - 19 && adjusted.y == positions[1].y + 32);
    expect_open(app, sheet, 1);
    expect_no_event(app);
    assert(cui_bridge_sheet_set_insets_v1(app, sheet, 0, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).x == positions[1].x && bounds(app, body).y == positions[1].y);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    config = (cui_bridge_sheet_config_v1){
        .edge = CUI_BRIDGE_SHEET_BOTTOM_V1, .thickness = 180, .animation_seconds = .25f};
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    float entering = bounds(app, body).y;
    assert(entering > positions[3].y && entering < 480);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).y == positions[3].y);
    open_sheet(app, sheet, 0);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).y == positions[3].y);
    expect_no_event(app);

    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    float exiting = bounds(app, body).y;
    assert(exiting > positions[3].y);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, button.x + 6, button.y + 6) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, button.x + 6, button.y + 6) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_no_event(app);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).y < exiting);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    assert(bounds(app, body).y == positions[3].y);

    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    expect_no_event(app);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 0);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CANCELLED);

    config.flags = CUI_BRIDGE_SHEET_REDUCED_MOTION_V1;
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(bounds(app, body).y == positions[3].y);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 0);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    assert(cui_bridge_sheet_configure_v1(app, sheet, 0, NULL) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(bounds(app, body).x == positions[0].x && bounds(app, body).y == positions[0].y);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_close(app, sheet, CUI_BRIDGE_SURFACE_CLOSED);

    config.flags = 0;
    assert(cui_bridge_sheet_configure_v1(app, sheet, sizeof config, &config) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 1);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    open_sheet(app, sheet, 0);
    assert(cui_bridge_step(app, .125f) == CUI_BRIDGE_OK);
    expect_open(app, sheet, 1);
    assert(cui_bridge_node_remove(app, sheet) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .25f) == CUI_BRIDGE_OK);
    expect_no_event(app);
    assert(cui_bridge_sheet_configure_v1(app, sheet, 0, NULL) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, button.x + 6, button.y + 6) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, button.x + 6, button.y + 6) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .01f) == CUI_BRIDGE_OK);
    cui_bridge_event event;
    assert(cui_bridge_poll_event(app, &event) == CUI_BRIDGE_OK &&
           event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == background.slot);
    cui_bridge_destroy(app);
    fixed_slots(&options);
    nonmodal_sheet(&options, CUI_BRIDGE_SHEET_NONMODAL_V1);
    nonmodal_sheet(&options, CUI_BRIDGE_SHEET_TRAP_FOCUS_V1);
}
