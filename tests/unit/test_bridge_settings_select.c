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

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    cui_bridge_status status = cui_bridge_node_create(app, parent, kind, key, &node);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "create %s: %s\n", key, cui_bridge_status_message(status));
    assert(status == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static bool same(cui_bridge_node a, cui_bridge_node b) {
    return a.slot == b.slot && a.generation == b.generation;
}

static void click(cui_bridge_app *app, cui_bridge_rect r) {
    assert(r.width > 0 && r.height > 0);
    float x = r.x + r.width * .5f, y = r.y + r.height * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static void key(cui_bridge_app *app, cui_bridge_key code) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, code, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, code, 0, 0) == CUI_BRIDGE_OK);
    step(app);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void expect_current(cui_bridge_app *app, cui_bridge_node field, cui_bridge_node expected) {
    cui_bridge_node actual;
    assert(cui_bridge_get_selected(app, field, &actual) == CUI_BRIDGE_OK && same(actual, expected));
}

static void show(cui_bridge_app *app, cui_bridge_node settings, cui_bridge_node field) {
    cui_bridge_rect trigger;
    assert(cui_bridge_settings_field_bounds(app, settings, field, &trigger) == CUI_BRIDGE_OK);
    click(app, trigger);
    assert(bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
}

static void event(cui_bridge_app *app, cui_bridge_node field, cui_bridge_node selection,
                  bool has_frame) {
    char text[1];
    uint32_t required;
    cui_bridge_notification_v1 n;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof n, CUI_BRIDGE_VALUE_SELECTION_V1, &n,
                                                 text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(n.kind == CUI_BRIDGE_NOTIFY_CHANGE && n.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION &&
           n.legacy.type == CUI_BRIDGE_EVENT_CHANGE && n.node_kind == CUI_BRIDGE_SELECT);
    assert(same(n.node, field) && same(n.legacy.node, field));
    assert(same(n.payload.selected, selection) && same(n.legacy.selected, selection));
    assert(!n.text_length && !text[0] && required == 1);
    assert((n.frame_sequence != 0) == has_frame &&
           n.flags == (has_frame ? CUI_BRIDGE_NOTIFY_HAS_FRAME : 0));
}

static void empty(cui_bridge_app *app) {
    cui_bridge_event_ex e;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &e, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static void owner_page_change(cui_bridge_app *app, cui_bridge_node settings, cui_bridge_node page) {
    cui_bridge_event_ex e;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &e, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(e.type == CUI_BRIDGE_EVENT_CHANGE && same(e.node, settings) && same(e.selected, page));
}

static void set_choice_shadow(cui_bridge_app *app, cui_bridge_node field, uint32_t role,
                              uint32_t color) {
    const cui_bridge_shadow_target_v1 target = {sizeof target, 1, role, 0};
    const cui_bridge_box_shadows_v1 style = {
        .struct_size = sizeof style,
        .schema_version = 1,
        .count = 1,
        .layers = {{.offset_y = 2, .sigma = 4, .rgba = color}},
    };
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, field, sizeof target, &target, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == role && (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED));
    assert(cui_bridge_set_target_box_shadows_v1(app, field, sizeof target, &target, sizeof style,
                                                &style) == CUI_BRIDGE_OK);
}

static void choice_shadows(cui_bridge_app *app, cui_bridge_node handle, cui_bridge_node field,
                           bool trigger, bool popup) {
    size_t trigger_count = 0, popup_count = 0;
    for (size_t i = 0; i < submitted.count; ++i) {
        const cui_draw_command *draw = &submitted.commands[i];
        if (draw->type != CUI_DRAW_DROP_SHADOW || draw->shadow.layer.color.g != 0x31)
            continue;
        const cui_rect caster = draw->shadow.caster;
        if (draw->shadow.layer.color.r == 0x27) {
            cui_bridge_rect box;
            assert(trigger &&
                   cui_bridge_settings_field_bounds(app, handle, field, &box) == CUI_BRIDGE_OK);
            assert(caster.x == box.x && caster.y == box.y && caster.w == box.width &&
                   caster.h == box.height);
            trigger_count++;
        } else if (draw->shadow.layer.color.r == 0x48) {
            const bridge_settings_owned *owner = bridge_node(app, handle)->settings;
            const cui_overlay *menu = &owner->selects[0]->dropdown.menu.overlay;
            assert(popup && menu->open);
            cui_rect box = cui_bounds(app->ui, menu->id);
            assert(caster.x == box.x && caster.y == box.y && caster.w == box.w &&
                   caster.h == box.h);
            popup_count++;
        }
    }
    assert(trigger_count == trigger && popup_count == popup);
}

static void run(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 800,
                                       .height = 640,
                                       .max_nodes = 128,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node region = add(app, root, CUI_BRIDGE_COLLAPSIBLE, "Preferences panel");
    cui_bridge_node settings = add(app, region, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node appearance = add(app, settings, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node interface = add(app, appearance, CUI_BRIDGE_ITEM, "Interface");
    cui_bridge_node scheme = add(app, interface, CUI_BRIDGE_SELECT, "Color scheme");
    cui_bridge_node light = add(app, scheme, CUI_BRIDGE_ITEM, "Light");
    cui_bridge_node dark = add(app, scheme, CUI_BRIDGE_ITEM, "Dark");
    cui_bridge_node high_contrast = add(app, scheme, CUI_BRIDGE_ITEM, "High contrast");
    cui_bridge_node other = add(app, settings, CUI_BRIDGE_ITEM, "Advanced");
    cui_bridge_node advanced = add(app, other, CUI_BRIDGE_ITEM, "Advanced options");
    (void)add(app, advanced, CUI_BRIDGE_CHECKBOX, "Logs");
    assert(cui_bridge_set_visual_size(app, settings, 752, 520) == CUI_BRIDGE_OK);
    set_choice_shadow(app, scheme, CUI_BRIDGE_SHADOW_ROOT, 0x273144ff);
    set_choice_shadow(app, scheme, CUI_BRIDGE_SHADOW_POPUP, 0x483144ff);
    assert(cui_bridge_set_open(app, region, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, scheme, light) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, high_contrast, 1) == CUI_BRIDGE_OK);
    cui_bridge_node invalid;
    assert(cui_bridge_node_create(app, light, CUI_BRIDGE_LABEL, "Unexpected", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node accessory;
    assert(cui_bridge_settings_description_create_v1(
               app, scheme, CUI_BRIDGE_LABEL, "Choice capacity note", &accessory) == CUI_BRIDGE_OK);
    for (unsigned i = 3; i < 64; i++) {
        char label[25];
        snprintf(label, sizeof label, "Temporary scheme %u", i);
        (void)add(app, scheme, CUI_BRIDGE_ITEM, label);
    }
    assert(cui_bridge_node_create(app, scheme, CUI_BRIDGE_ITEM, "Too many", &invalid) ==
           CUI_BRIDGE_CAPACITY);
    assert(cui_bridge_node_remove(app, accessory) == CUI_BRIDGE_OK);
    while (bridge_node(app, scheme)->last_child != high_contrast.slot) {
        uint32_t slot = bridge_node(app, scheme)->last_child;
        cui_bridge_node extra = {slot, app->nodes[slot].generation};
        assert(cui_bridge_node_remove(app, extra) == CUI_BRIDGE_OK);
    }
    step(app);
    step(app);
    choice_shadows(app, settings, scheme, true, false);
    empty(app);
    expect_current(app, scheme, light);
    assert(cui_bridge_node_remove(app, light) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_text(app, light, "Late rename") == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, scheme, CUI_BRIDGE_ITEM, "Late item", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    show(app, settings, scheme);
    choice_shadows(app, settings, scheme, true, true);
    cui_id id = bridge_node(app, high_contrast)->id;
    assert(!cui_accessibility_action_supported(app->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    click(app, bounds(app, high_contrast));
    expect_current(app, scheme, light);
    empty(app);
    click(app, bounds(app, dark));
    choice_shadows(app, settings, scheme, true, false);
    expect_current(app, scheme, dark);

    /* An owner write must leave the already copied user record untouched. */
    assert(cui_bridge_set_selected(app, scheme, light) == CUI_BRIDGE_OK);
    event(app, scheme, dark, true);
    empty(app);
    expect_current(app, scheme, light);
    step(app);
    show(app, settings, scheme);
    key(app, CUI_BRIDGE_KEY_HOME);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    key(app, CUI_BRIDGE_KEY_ENTER);
    event(app, scheme, dark, true);
    expect_current(app, scheme, dark);
    assert(cui_bridge_settings_reset_page(app, settings, appearance) == CUI_BRIDGE_OK);
    event(app, scheme, light, false);
    expect_current(app, scheme, light);
    empty(app);

    show(app, settings, scheme);
    assert(cui_bridge_settings_set_page(app, settings, other) == CUI_BRIDGE_OK);
    step(app);
    owner_page_change(app, settings, other);
    choice_shadows(app, settings, scheme, false, false);
    empty(app);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_settings_set_page(app, settings, appearance) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, appearance);
    step(app);
    show(app, settings, scheme);
    assert(cui_bridge_settings_set_query(app, settings, "Logs") == CUI_BRIDGE_OK);
    step(app);
    owner_page_change(app, settings, other);
    choice_shadows(app, settings, scheme, false, false);
    empty(app);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_set_page(app, settings, appearance) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, appearance);
    step(app);
    show(app, settings, scheme);
    choice_shadows(app, settings, scheme, true, true);
    assert(cui_bridge_set_open(app, region, 0) == CUI_BRIDGE_OK);
    step(app);
    choice_shadows(app, settings, scheme, false, false);
    assert(cui_bridge_set_open(app, region, 1) == CUI_BRIDGE_OK);
    step(app);
    choice_shadows(app, settings, scheme, true, false);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    empty(app);

    assert(cui_bridge_set_selected(app, scheme, (cui_bridge_node){0}) == CUI_BRIDGE_OK);
    expect_current(app, scheme, (cui_bridge_node){0});
    assert(cui_bridge_settings_reset_page(app, settings, appearance) == CUI_BRIDGE_OK);
    expect_current(app, scheme, light);
    assert(cui_bridge_node_remove(app, settings) == CUI_BRIDGE_OK);
    empty(app);
    assert(cui_bridge_get_selected(app, scheme, &invalid) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void grow_settings(bool fixed_sibling) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 840,
                                       .height = 600,
                                       .max_nodes = 32,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const float gap = 12, row_content = config.width - 32 - gap;
    if (!fixed_sibling) {
        const cui_bridge_container_layout_v1 insets = {.struct_size = sizeof insets,
                                                       .schema_version =
                                                           CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                       .padding_left = 22,
                                                       .padding_right = 14};
        assert(cui_bridge_set_container_layout_v1(app, root, &insets) == CUI_BRIDGE_OK);
    }
    cui_bridge_node parent = root;
    if (fixed_sibling) {
        parent = add(app, root, CUI_BRIDGE_ROW, "Settings and details");
        assert(cui_bridge_set_visual_size(app, parent, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_gap(app, parent, gap) == CUI_BRIDGE_OK);
    }
    cui_bridge_node settings = add(app, parent, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node details = {0};
    if (fixed_sibling)
        details = add(app, parent, CUI_BRIDGE_COLUMN, "Details");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Interface");
    cui_bridge_node select = add(app, group, CUI_BRIDGE_SELECT, "Color scheme");
    cui_bridge_node light = add(app, select, CUI_BRIDGE_ITEM, "Light");
    cui_bridge_node dark = add(app, select, CUI_BRIDGE_ITEM, "Dark");
    const char detail[] = "Apply this color scheme to all workspace windows and preferences.";
    assert(cui_bridge_set_detail_text(app, select, detail) == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 28,
    };
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, select, light) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, -2, 500) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_visual_size(app, settings, -1, 500) == CUI_BRIDGE_OK);
    cui_id id = bridge_node(app, settings)->id;
    cui_id navigation = cui_settings_part_id(id, 0, 0, 0, 40);
    const float column_widths[] = {840, 315, 840};
    const float row_widths[] = {700, 283, 700};
    cui_bridge_node expected = light;
    size_t wide_break = 0;
    for (size_t i = 0; i < sizeof column_widths / sizeof *column_widths; ++i) {
        float width;
        if (fixed_sibling) {
            width = row_widths[i];
            assert(cui_bridge_set_visual_size(app, details, row_content - width, 100) ==
                   CUI_BRIDGE_OK);
        } else {
            app->width = column_widths[i]; /* Host viewport input, without opening a window. */
            width = app->width - 36;
        }
        step(app);
        assert(bounds(app, settings).width == width);
        cui_rect nav = cui_bounds(app->ui, navigation);
        assert((nav.w == width) == (i == 1));
        size_t first_break = 0, end = 0;
        for (size_t n = 0; n < submitted.count; n++) {
            const cui_draw_command *draw = &submitted.commands[n];
            cui_str paragraph = draw->text_source.paragraph;
            if (draw->type == CUI_DRAW_TEXT && paragraph.length == sizeof detail - 1 &&
                !memcmp(paragraph.data, detail, sizeof detail - 1)) {
                assert(draw->font_size == 17.5f && draw->bounds.h == 28);
                assert(draw->text_source.byte_start == end);
                end = draw->text_source.byte_end;
                if (!first_break)
                    first_break = end;
            }
        }
        assert(first_break && end == sizeof detail - 1);
        if (i == 0)
            wide_break = first_break;
        else
            assert(i == 1 ? first_break < wide_break : first_break == wide_break);
        expect_current(app, select, expected);
        empty(app);
        if (i == 1) {
            show(app, settings, select);
            click(app, bounds(app, dark));
            expect_current(app, select, dark);
            event(app, select, dark, true);
            empty(app);
            expected = dark;
        }
    }
    show(app, settings, select);
    const cui_bridge_rect previous_option = bounds(app, light);
    if (fixed_sibling)
        assert(cui_bridge_set_visual_size(app, details, row_content, 100) == CUI_BRIDGE_OK);
    else
        app->width = 36;
    click(app, previous_option);
    cui_bridge_rect omitted;
    assert(cui_bridge_node_bounds(app, settings, &omitted) == CUI_BRIDGE_INVALID_STATE);
    expect_current(app, select, dark);
    empty(app);

    if (fixed_sibling)
        assert(cui_bridge_set_visual_size(app, details, row_content - row_widths[0], 100) ==
               CUI_BRIDGE_OK);
    else
        app->width = column_widths[0];
    click(app, previous_option);
    assert(bounds(app, settings).width == (fixed_sibling ? row_widths[0] : column_widths[0] - 36));
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    expect_current(app, select, dark);
    empty(app);

    if (fixed_sibling) {
        const cui_bridge_node document = add(app, details, CUI_BRIDGE_TEXT_VIEW, "Migration notes");
        assert(cui_bridge_set_visual_size(app, details, -1, 0) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_visual_size(app, document, -1, 160) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(app, document,
                                   "Apply the workspace scheme first. It controls how the settings "
                                   "panel and any open tools display. Review the changes before "
                                   "sharing your workspace with the rest of the team.") ==
               CUI_BRIDGE_OK);

        const cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
        const float widths[] = {420, 360};
        for (unsigned pass = 0; pass < sizeof widths / sizeof widths[0]; ++pass) {
            app->width = pass ? 660 : config.width;
            const float width = widths[pass];
            assert(cui_bridge_set_visual_size(app, settings, width, 500) == CUI_BRIDGE_OK);
            step(app);
            const cui_bridge_rect panel = bounds(app, settings), text = bounds(app, document);
            const cui_rect nav = cui_bounds(app->ui, navigation);
            assert(panel.width == width && (nav.w == width) == (pass != 0));
            assert(text.x == panel.x + panel.width + gap);
            assert(text.width == app->width - 32 - gap - panel.width);
            const cui_scroll_options scroll = cui_scroll_resolve(
                &app->theme,
                (cui_scroll_options){.width = text.width, .height = 160, .vertical = true});
            assert(state->width == cui_scroll_layout(scroll).viewport.width);
            expect_current(app, select, dark);
            empty(app);
        }
    }
    cui_bridge_destroy(app);
}

static const cui_semantic *description_semantic(cui_bridge_app *app, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    const cui_semantic *result = NULL;
    for (size_t i = 0; i < count; i++) {
        assert(nodes[i].role != CUI_ROLE_LINK);
        if (nodes[i].id == id)
            result = &nodes[i];
    }
    return result;
}

static cui_bridge_notification_v1 description_notice(cui_bridge_app *app, cui_bridge_node node,
                                                     uint32_t kind, uint32_t payload_kind) {
    cui_bridge_notification_v1 notice;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_notification_v1(app, sizeof notice, &notice, text, sizeof text,
                                           &required) == CUI_BRIDGE_OK);
    assert(same(notice.node, node) && notice.kind == kind && notice.payload_kind == payload_kind);
    assert(required == 1 && !text[0]);
    empty(app);
    return notice;
}

static void live_settings_description(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 800,
                                       .height = 520};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Email");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Messages");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_CHECKBOX, "Show summaries");
    assert(cui_bridge_set_detail_text(app, field, "Applies to new messages") == CUI_BRIDGE_OK);
    step(app);

    cui_bridge_node description, invalid = root;
    assert(cui_bridge_settings_live_description_create_v1(app, group, CUI_BRIDGE_BUTTON,
                                                          "Invalid owner",
                                                          &invalid) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_live_description_create_v1(app, field, CUI_BRIDGE_EDITOR,
                                                          "Invalid editor",
                                                          &invalid) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(same(invalid, root));
    assert(cui_bridge_settings_live_description_create_v1(
               app, field, CUI_BRIDGE_COLUMN, "Summary options", &description) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_description_create_v1(app, field, CUI_BRIDGE_LABEL, "Duplicate slot",
                                                     &invalid) == CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node row = add(app, description, CUI_BRIDGE_ROW, "Actions");
    cui_bridge_node help = add(app, row, CUI_BRIDGE_BUTTON, "Show an example");
    cui_bridge_node preview = add(app, row, CUI_BRIDGE_SWITCH, "Preview summaries");
    cui_bridge_node details = add(app, description, CUI_BRIDGE_CHECKBOX, "Show preview details");
    cui_bridge_node theme = add(app, description, CUI_BRIDGE_TOGGLE, "Dark preview");
    assert(cui_bridge_set_gap(app, row, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, help, "Show an example") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, preview, "Preview summaries") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, details, "Show preview details") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, theme, "Dark preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, preview, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, details, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, row, CUI_BRIDGE_CALENDAR, "Invalid popup", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    step(app);
    step(app);
    cui_id help_id = bridge_node(app, help)->id;
    cui_bridge_rect help_rect = bounds(app, help), field_rect;
    assert(cui_bridge_settings_field_bounds(app, settings, field, &field_rect) == CUI_BRIDGE_OK);
    assert(help_rect.y + help_rect.height <= field_rect.y + 1);
    click(app, help_rect);
    assert(cui_focused(app->ui) == help_id);
    assert(description_notice(app, help, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE)
               .legacy.type == CUI_BRIDGE_EVENT_CLICK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    description_notice(app, help, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_queue_accessibility_action(app->ui, help_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    description_notice(app, help, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);

    cui_bridge_node choices[] = {preview, details, theme};
    for (size_t i = 0; i < sizeof choices / sizeof choices[0]; ++i) {
        click(app, bounds(app, choices[i]));
        cui_bridge_notification_v1 changed = description_notice(
            app, choices[i], CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_BOOLEAN);
        assert(changed.payload.boolean_value && changed.legacy.checked);
    }
    uint32_t value;
    assert(cui_bridge_get_checked(app, field, &value) == CUI_BRIDGE_OK && !value);
    assert(cui_bridge_set_checked(app, field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_reset_page(app, settings, page) == CUI_BRIDGE_OK);
    assert(!description_notice(app, field, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_BOOLEAN)
                .payload.boolean_value);
    assert(cui_bridge_get_checked(app, preview, &value) == CUI_BRIDGE_OK && value);

    assert(cui_queue_accessibility_action(app->ui, help_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    const cui_semantic *semantic = description_semantic(app, help_id);
    assert(semantic && semantic->disabled && !semantic->details.focusable);
    empty(app);
    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_settings_set_query(app, settings, "Show an example") == CUI_BRIDGE_OK);
    assert(cui_queue_accessibility_action(app->ui, help_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    assert(!description_semantic(app, help_id));
    empty(app);
    assert(cui_bridge_settings_set_query(app, settings, "new messages") == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, help_id));
    assert(cui_bridge_get_checked(app, preview, &value) == CUI_BRIDGE_OK && value);

    click(app, bounds(app, help));
    assert(cui_bridge_node_remove(app, description) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, help, &help_rect) == CUI_BRIDGE_STALE_HANDLE);
    empty(app);
    step(app);
    assert(!description_semantic(app, help_id));
    assert(cui_bridge_settings_field_bounds(app, settings, field, &field_rect) == CUI_BRIDGE_OK);
    cui_bridge_node replacement;
    assert(cui_bridge_settings_live_description_create_v1(
               app, field, CUI_BRIDGE_BUTTON, "Replacement help", &replacement) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, replacement, "Help") == CUI_BRIDGE_OK);
    step(app);
    click(app, bounds(app, replacement));
    description_notice(app, replacement, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    cui_bridge_destroy(app);
}

static void description_text_notice(cui_bridge_app *app, cui_bridge_node input, uint32_t kind,
                                    const char *value) {
    uint32_t needed;
    cui_bridge_notification_v1 notice;
    char text[64];
    assert(cui_bridge_poll_value_notification_v1(
               app, sizeof notice, CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1,
               &notice, text, sizeof text, &needed) == CUI_BRIDGE_OK);
    assert(same(notice.node, input) && notice.kind == kind && notice.frame_sequence &&
           needed == strlen(value) + 1 && !strcmp(text, value));
    if (kind == CUI_BRIDGE_NOTIFY_CHANGE)
        assert(notice.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT);
}

static uint64_t combobox_notice(cui_bridge_app *app, cui_bridge_node control, uint32_t reason,
                                cui_bridge_node selected, const char *query) {
    cui_bridge_notification_v1 notice;
    char text[64];
    uint32_t needed;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, CUI_BRIDGE_VALUE_COMBOBOX_V1,
                                                 &notice, text, sizeof text,
                                                 &needed) == CUI_BRIDGE_OK);
    assert(same(notice.node, control) && notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE &&
           notice.node_kind == CUI_BRIDGE_COMBOBOX &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX && notice.frame_sequence);
    assert(notice.payload.combobox.reason == reason &&
           same(notice.payload.combobox.selected, selected) &&
           same(notice.legacy.selected, selected));
    assert(needed == strlen(query) + 1 && !strcmp(text, query));
    return notice.frame_sequence;
}

static void searchable_settings_description(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 800,
                                       .height = 520};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Editor");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_SWITCH, "Preview fonts");
    assert(cui_bridge_set_detail_text(app, field, "Choose a sample font") == CUI_BRIDGE_OK);
    cui_bridge_node middle = {0};
    for (unsigned i = 0; i < 14; ++i) {
        char name[20];
        snprintf(name, sizeof name, "Group %u", i);
        cui_bridge_node section = add(app, page, CUI_BRIDGE_ITEM, name);
        snprintf(name, sizeof name, "Field %u", i);
        (void)add(app, section, CUI_BRIDGE_CHECKBOX, name);
        if (i == 4)
            middle = section;
    }
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, 768, 350) == CUI_BRIDGE_OK);
    step(app);
    cui_bridge_node combo;
    assert(cui_bridge_settings_live_description_create_v1(app, field, CUI_BRIDGE_COMBOBOX,
                                                          "Find a font", &combo) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, combo, "Find a preview font") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, combo, 205, 32) == CUI_BRIDGE_OK);
    cui_bridge_node cafe = add(app, combo, CUI_BRIDGE_ITEM, "Café Sans");
    cui_bridge_node peche = add(app, combo, CUI_BRIDGE_ITEM, "Pêche Mono");
    assert(cui_bridge_set_text(app, cafe, "Café Sans") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, peche, "Pêche Mono") == CUI_BRIDGE_OK);
    cui_bridge_node invalid = root;
    assert(cui_bridge_node_create(app, combo, CUI_BRIDGE_BUTTON, "Bad child", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, cafe, CUI_BRIDGE_LABEL, "Bad child", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(same(invalid, root));
    assert(cui_bridge_set_selected(app, combo, cafe) == CUI_BRIDGE_OK);
    set_choice_shadow(app, combo, CUI_BRIDGE_SHADOW_ROOT, 0x273144ff);
    set_choice_shadow(app, combo, CUI_BRIDGE_SHADOW_POPUP, 0x483144ff);

    for (unsigned i = 0; i < 4; ++i)
        step(app);
    cui_bridge_node_record *record = bridge_node(app, combo);
    const cui_id id = record->id, popup = record->choice_popup.overlay.id;
    const cui_id cafe_id = bridge_node(app, cafe)->id, peche_id = bridge_node(app, peche)->id;
    assert(description_semantic(app, id)->role == CUI_ROLE_TEXTBOX);
    assert(bounds(app, combo).width == 205);
    click(app, bounds(app, combo));
    assert(cui_bridge_queue_text(app, "ÊCHE") == CUI_BRIDGE_OK);
    step(app);
    combobox_notice(app, combo, CUI_BRIDGE_COMBOBOX_QUERY_V1, cafe, "ÊCHE");
    assert(description_semantic(app, popup)->role == CUI_ROLE_LISTBOX);
    assert(!description_semantic(app, cafe_id) && description_semantic(app, peche_id));
    click(app, bounds(app, peche));
    combobox_notice(app, combo, CUI_BRIDGE_COMBOBOX_SELECTION_V1, peche, "ÊCHE");
    assert(!description_semantic(app, popup) && cui_focused(app->ui) == id);
    expect_current(app, combo, peche);
    empty(app);

    assert(cui_bridge_set_text(app, combo, "") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    assert(description_semantic(app, popup));
    assert(cui_bridge_queue_text(app, "Caf") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    const uint64_t query_frame =
        combobox_notice(app, combo, CUI_BRIDGE_COMBOBOX_QUERY_V1, peche, "Caf");
    const uint64_t choice_frame =
        combobox_notice(app, combo, CUI_BRIDGE_COMBOBOX_SELECTION_V1, cafe, "Caf");
    assert(query_frame == choice_frame);
    expect_current(app, combo, cafe);
    empty(app);

    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    assert(description_semantic(app, popup));
    key(app, CUI_BRIDGE_KEY_ESCAPE);
    assert(!description_semantic(app, popup) && cui_focused(app->ui) == id);
    empty(app);

    assert(cui_bridge_set_text(app, combo, "e") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    assert(description_semantic(app, popup) && description_semantic(app, peche_id));
    cui_text_input_state input;
    assert(cui_get_text_input_config(app->ui, &input) && input.owner == id);
    const uint64_t generation = input.generation;
    assert(cui_queue_text_input_event_v1(
        app->ui, generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = id}));
    step(app);
    assert(record->choice_popup.query_behavior.composition &&
           record->choice_popup.query_behavior.composition->active);
    const cui_event stale = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                             .composition_target = id,
                             .text_data = "obsolete",
                             .text_length = 8};
    assert(cui_queue_text_input_event_v1(app->ui, generation, stale));
    assert(cui_queue_accessibility_action(app->ui, peche_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, middle) == CUI_BRIDGE_OK);
    step(app);
    assert(!record->choice_popup.overlay.open && !description_semantic(app, popup));
    assert(!description_semantic(app, id) && bounds(app, combo).height > 0);
    assert(!cui_get_text_input_config(app->ui, &input));
    assert(!cui_queue_text_input_event_v1(app->ui, generation, stale));
    expect_current(app, combo, cafe);
    char text[32];
    uint32_t needed;
    assert(cui_bridge_get_text(app, combo, text, sizeof text, &needed) == CUI_BRIDGE_OK &&
           !strcmp(text, "e"));
    empty(app);

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(description_semantic(app, id) && !description_semantic(app, popup));
    assert(cui_queue_accessibility_action(app->ui, id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_get_text_input_config(app->ui, &input) && input.owner == id &&
           input.generation != generation);
    key(app, CUI_BRIDGE_KEY_DOWN_ARROW);
    assert(description_semantic(app, peche_id));
    assert(cui_queue_accessibility_action(app->ui, peche_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    combobox_notice(app, combo, CUI_BRIDGE_COMBOBOX_SELECTION_V1, peche, "e");
    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, id)->disabled && !cui_get_text_input_config(app->ui, &input));
    click(app, bounds(app, combo));
    assert(!record->choice_popup.overlay.open);
    expect_current(app, combo, peche);
    empty(app);
    assert(cui_bridge_settings_set_query(app, settings, "unmatched") == CUI_BRIDGE_OK);
    step(app);
    assert(!description_semantic(app, id) && !description_semantic(app, popup));
    expect_current(app, combo, peche);
    assert(cui_bridge_get_text(app, combo, text, sizeof text, &needed) == CUI_BRIDGE_OK &&
           !strcmp(text, "e"));
    empty(app);
    cui_bridge_destroy(app);
}

static void settings_menu_command(cui_bridge_app *app, cui_bridge_node menu, cui_bridge_kind kind,
                                  cui_bridge_node command, uint32_t source) {
    char text[1];
    uint32_t required;
    cui_bridge_notification_v1 notice;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice,
                                                 CUI_BRIDGE_VALUE_MENU_COMMAND_V1, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(same(notice.node, menu) && notice.node_kind == kind && notice.frame_sequence &&
           notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND);
    assert(same(notice.payload.menu_command.command, command) &&
           notice.payload.menu_command.source == source &&
           (notice.payload.menu_command.flags & CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1));
    assert(notice.legacy.type == CUI_BRIDGE_EVENT_CHANGE && same(notice.legacy.selected, command) &&
           required == 1 && !text[0]);
    empty(app);
}

static void command_settings_description(bool split) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 800,
                                       .height = 520};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Editor");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Formatting");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_SWITCH, "Preview formatting");
    assert(cui_bridge_set_detail_text(app, field, "Formatting preview commands") == CUI_BRIDGE_OK);
    cui_bridge_node middle = {0};
    for (unsigned i = 0; i < 10; ++i) {
        char name[24];
        snprintf(name, sizeof name, "Group %u", i);
        cui_bridge_node next = add(app, page, CUI_BRIDGE_ITEM, name);
        snprintf(name, sizeof name, "Use defaults %u", i);
        (void)add(app, next, CUI_BRIDGE_CHECKBOX, name);
        if (i == 4)
            middle = next;
    }
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, 768, 350) == CUI_BRIDGE_OK);
    step(app);
    const cui_bridge_kind kind = split ? CUI_BRIDGE_DROPDOWN_BUTTON : CUI_BRIDGE_MENU;
    cui_bridge_node description;
    assert(cui_bridge_settings_live_description_create_v1(
               app, field, split ? CUI_BRIDGE_COLUMN : kind, "Preview actions", &description) ==
           CUI_BRIDGE_OK);
    cui_bridge_node menu = split ? add(app, description, kind, "Run preview") : description;
    assert(cui_bridge_set_text(app, menu, "Run preview") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, menu, 205, 0) == CUI_BRIDGE_OK);
    cui_bridge_node markdown = add(app, menu, CUI_BRIDGE_ITEM, "Markdown");
    cui_bridge_node json = add(app, menu, CUI_BRIDGE_ITEM, "JSON");
    assert(cui_bridge_set_text(app, markdown, "Markdown") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, json, "JSON") == CUI_BRIDGE_OK);
    cui_bridge_node invalid = root;
    assert(cui_bridge_node_create(app, menu, CUI_BRIDGE_BUTTON, "Bad child", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, markdown, CUI_BRIDGE_LABEL, "Bad child", &invalid) ==
               CUI_BRIDGE_INVALID_STATE &&
           same(invalid, root));
    set_choice_shadow(app, menu, CUI_BRIDGE_SHADOW_POPUP, 0x483144ff);
    for (unsigned i = 0; i < 4; ++i)
        step(app);
    cui_bridge_node_record *record = bridge_node(app, menu);
    const cui_overlay *overlay = bridge_popup_overlay(record);
    const cui_id trigger_id = bridge_popup_trigger(record);
    const cui_id markdown_id = bridge_node(app, markdown)->id;
    const cui_id json_id = bridge_node(app, json)->id;
    assert(bounds(app, menu).width == 205);
    cui_bridge_rect trigger = bounds(app, menu);
    if (split) {
        cui_bridge_rect primary;
        assert(cui_bridge_dropdown_part_bounds(app, menu, 0, &primary) == CUI_BRIDGE_OK);
        assert(cui_bridge_dropdown_part_bounds(app, menu, 1, &trigger) == CUI_BRIDGE_OK);
        click(app, primary);
        assert(description_notice(app, menu, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE)
                   .legacy.type == CUI_BRIDGE_EVENT_CLICK);
        assert(!overlay->open);
    }

    click(app, trigger);
    step(app);
    assert(overlay->open && description_semantic(app, overlay->id) &&
           description_semantic(app, json_id));
    click(app, bounds(app, json));
    settings_menu_command(app, menu, kind, json, CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1);
    assert(!overlay->open && cui_focused(app->ui) == trigger_id);
    expect_current(app, menu, json);

    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(overlay->open && description_semantic(app, markdown_id));
    assert(cui_queue_accessibility_action(app->ui, markdown_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    settings_menu_command(app, menu, kind, markdown, CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1);
    expect_current(app, menu, markdown);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(overlay->open);
    assert(cui_queue_accessibility_action(app->ui, json_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, middle) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && !description_semantic(app, overlay->id));
    assert(!description_semantic(app, trigger_id) && !description_semantic(app, json_id));
    expect_current(app, menu, markdown);
    empty(app);

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(description_semantic(app, trigger_id));
    click(app, trigger);
    assert(overlay->open);
    assert(cui_queue_accessibility_action(app->ui, json_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && description_semantic(app, trigger_id)->disabled);
    expect_current(app, menu, markdown);
    empty(app);

    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    step(app);
    click(app, trigger);
    assert(overlay->open);
    assert(cui_bridge_settings_set_query(app, settings, "No matching field") == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && !description_semantic(app, overlay->id));
    expect_current(app, menu, markdown);
    empty(app);
    cui_bridge_destroy(app);
}

static cui_bridge_notification_v1 picker_notice(cui_bridge_app *app, cui_bridge_node picker,
                                                uint32_t payload) {
    const uint32_t mask = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1 |
                          CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_COLOR_RGBA_V1 |
                          CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1;
    cui_bridge_notification_v1 notice;
    char text[32];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, mask, &notice, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(same(notice.node, picker) && notice.payload_kind == payload && notice.frame_sequence);
    return notice;
}

static void picker_settings_description(cui_bridge_kind kind) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 800,
                                       .height = 540};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Publishing");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Defaults");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_SWITCH, "Use defaults");
    assert(cui_bridge_set_detail_text(app, field, "Publishing defaults") == CUI_BRIDGE_OK);
    cui_bridge_node later = {0};
    for (unsigned i = 0; i < 10; ++i) {
        char name[24];
        snprintf(name, sizeof name, "Group %u", i);
        cui_bridge_node extra_group = add(app, page, CUI_BRIDGE_ITEM, name);
        snprintf(name, sizeof name, "Field %u", i);
        (void)add(app, extra_group, CUI_BRIDGE_CHECKBOX, name);
        if (i == 4)
            later = extra_group;
    }
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, 768, 345) == CUI_BRIDGE_OK);
    step(app);
    const bool color = kind == CUI_BRIDGE_COLOR_PICKER;
    const bool time = kind == CUI_BRIDGE_DATE_TIME_PICKER;
    const cui_bridge_date date = {2026, 12, 1};
    const cui_bridge_date_time_v1 date_time = {.date = date, .time = {9, 30, 0}};
    cui_bridge_node description;
    assert(cui_bridge_settings_live_description_create_v1(
               app, field, time ? CUI_BRIDGE_COLUMN : kind, "Publish defaults", &description) ==
           CUI_BRIDGE_OK);
    cui_bridge_node picker = time ? add(app, description, kind, "Publish time") : description;
    assert(cui_bridge_set_visual_size(app, picker, 160, 0) == CUI_BRIDGE_OK);
    if (color) {
        const cui_bridge_color_picker_popup_config_v1 palette = {
            .struct_size = sizeof palette,
            .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1,
            .palette_count = 2,
            .palette_rgba = {0xc24455ff, 0x3274a6ff}};
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, &palette) == CUI_BRIDGE_OK);
    } else {
        assert(cui_bridge_date_picker_set_popup_events_v1(app, picker, 1) == CUI_BRIDGE_OK);
        if (time)
            assert(cui_bridge_date_time_picker_set_value_v1(app, picker, &date_time) ==
                   CUI_BRIDGE_OK);
        else {
            const cui_bridge_date_picker_entry_config_v1 entry = {
                .struct_size = sizeof entry,
                .schema_version = CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1};
            assert(cui_bridge_set_date(app, picker, date) == CUI_BRIDGE_OK);
            assert(cui_bridge_date_picker_set_entry_v1(app, picker, &entry) == CUI_BRIDGE_OK);
        }
    }
    for (unsigned i = 0; i < 4; ++i)
        step(app);
    cui_bridge_node_record *record = bridge_node(app, picker);
    cui_overlay *overlay = bridge_popup_overlay(record);
    const cui_id trigger = record->id;
    const cui_id calendar = cui_date_picker_calendar_id(trigger);
    const cui_id day = cui_calendar_day_id(calendar, (cui_date){2026, 12, 2});
    const cui_id next_day = cui_calendar_day_id(calendar, (cui_date){2026, 12, 3});
    const cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(trigger), 0);
    const cui_bridge_rect field_rect = bounds(app, picker);
    assert(field_rect.width == 160 && description_semantic(app, trigger));
    click(app, field_rect);
    const uint32_t popup_payload =
        color ? CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP : CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP;
    assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    assert(overlay->open && !overlay->modal);

    cui_id swatches[2] = {0};
    if (color) {
        size_t count, found = 0;
        const cui_semantic *semantics = cui_semantics(app->ui, &count);
        for (size_t i = 0; i < count; ++i) {
            if (semantics[i].role == CUI_ROLE_RADIO) {
                assert(found < 2);
                swatches[found++] = semantics[i].id;
            }
        }
        assert(found == 2);
        assert(cui_queue_accessibility_action(app->ui, swatches[0], CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
        assert(picker_notice(app, picker, CUI_BRIDGE_PAYLOAD_COLOR_RGBA).kind ==
               CUI_BRIDGE_NOTIFY_CHANGE);
        assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
        assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_COMMIT);
    } else if (time) {
        assert(cui_queue_accessibility_action(app->ui, hour, CUI_ACCESSIBILITY_FOCUS));
        step(app);
        assert(cui_focused(app->ui) == hour);
        assert(cui_bridge_queue_text(app, "1") == CUI_BRIDGE_OK);
        step(app);
        const cui_bridge_notification_v1 change =
            picker_notice(app, picker, CUI_BRIDGE_PAYLOAD_DATE_TIME);
        assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date_time.time.hour == 1 &&
               change.payload.date_time.time.minute == 30);
        assert(record->date_time->state.time_field.digit_count == 1);
    } else {
        assert(cui_queue_accessibility_action(app->ui, day, CUI_ACCESSIBILITY_ACTIVATE));
        step(app);
        const cui_bridge_notification_v1 change =
            picker_notice(app, picker, CUI_BRIDGE_PAYLOAD_DATE);
        assert(change.kind == CUI_BRIDGE_NOTIFY_CHANGE && change.payload.date.day == 2);
        assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    }
    empty(app);

    if (!time) {
        assert(!overlay->open && cui_focused(app->ui) == trigger);
        click(app, field_rect);
        assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    }
    assert(overlay->open);
    const cui_id stale = color ? swatches[1] : time ? hour : next_day;
    assert(description_semantic(app, stale));
    if (time)
        assert(cui_bridge_queue_text(app, "2") == CUI_BRIDGE_OK);
    else
        assert(cui_queue_accessibility_action(app->ui, stale, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, later) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && !description_semantic(app, stale) &&
           !description_semantic(app, trigger));
    empty(app);
    if (color) {
        uint32_t rgba;
        assert(cui_bridge_get_color_rgba(app, picker, &rgba) == CUI_BRIDGE_OK &&
               rgba == 0xc24455ff);
    } else if (time) {
        cui_bridge_date_time_v1 value;
        assert(cui_bridge_date_time_picker_get_value_v1(app, picker, &value) == CUI_BRIDGE_OK &&
               value.time.hour == 1 && value.time.minute == 30);
        assert(!record->date_time->state.time_field.digit_count &&
               !record->date_time->state.time_submitted_frame);
    } else {
        cui_bridge_date value;
        assert(cui_bridge_get_date(app, picker, &value) == CUI_BRIDGE_OK && value.day == 2);
        assert(cui_bridge_set_open(app, picker, 1) == CUI_BRIDGE_OK);
        step(app);
        assert(!overlay->open && !description_semantic(app, next_day));
    }
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(description_semantic(app, trigger) && !overlay->open);
    click(app, bounds(app, picker));
    assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    assert(overlay->open);
    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && description_semantic(app, trigger)->disabled);
    if (!color && !time) {
        const cui_semantic *entry = description_semantic(app, bridge_date_entry_id(record));
        assert(entry && entry->disabled);
    }
    empty(app);

    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    step(app);
    click(app, bounds(app, picker));
    assert(picker_notice(app, picker, popup_payload).kind == CUI_BRIDGE_NOTIFY_LIFECYCLE);
    assert(overlay->open);
    assert(cui_bridge_settings_set_query(app, settings, "No matching field") == CUI_BRIDGE_OK);
    step(app);
    assert(!overlay->open && !description_semantic(app, trigger));
    if (color) {
        uint32_t rgba;
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, NULL) == CUI_BRIDGE_OK);
        assert(record->color_popup && !record->color_popup->palette_count &&
               record->size == CUI_BRIDGE_SIZE_XS);
        assert(cui_bridge_get_color_rgba(app, picker, &rgba) == CUI_BRIDGE_OK &&
               rgba == 0xc24455ff);
    }
    empty(app);
    cui_bridge_destroy(app);
}

static void advanced_settings_description(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 800,
                                       .height = 520};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Editor");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_CHECKBOX, "Wrap text");
    assert(cui_bridge_set_detail_text(app, field, "Editor live preview") == CUI_BRIDGE_OK);
    cui_bridge_node middle = {0}, reset_fields[17] = {field};
    for (unsigned i = 0; i < 16; ++i) {
        char name[20];
        snprintf(name, sizeof name, "Group %u", i);
        cui_bridge_node section = add(app, page, CUI_BRIDGE_ITEM, name);
        snprintf(name, sizeof name, "Field %u", i);
        reset_fields[i + 1] = add(app, section, CUI_BRIDGE_CHECKBOX, name);
        if (i == 3)
            middle = section;
    }
    cui_bridge_node other = add(app, settings, CUI_BRIDGE_ITEM, "Account");
    cui_bridge_node user = add(app, other, CUI_BRIDGE_ITEM, "User");
    (void)add(app, user, CUI_BRIDGE_CHECKBOX, "Private profile");
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, 768, 400) == CUI_BRIDGE_OK);
    step(app);

    cui_bridge_node description;
    assert(cui_bridge_settings_live_description_create_v1(
               app, field, CUI_BRIDGE_COLUMN, "Preview controls", &description) == CUI_BRIDGE_OK);
    cui_bridge_node input = add(app, description, CUI_BRIDGE_INPUT, "Example text");
    assert(cui_bridge_set_text(app, input, "Draft") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_placeholder_v1(app, input, "Enter a sample") == CUI_BRIDGE_OK);
    assert(cui_bridge_input_set_submit_notifications_v1(app, input, 1) == CUI_BRIDGE_OK);
    cui_bridge_node select = add(app, description, CUI_BRIDGE_SELECT, "Preview width");
    assert(cui_bridge_set_text(app, select, "Preview width") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, select, "Choose width") == CUI_BRIDGE_OK);
    cui_bridge_node narrow = add(app, select, CUI_BRIDGE_ITEM, "Narrow");
    cui_bridge_node wide = add(app, select, CUI_BRIDGE_ITEM, "Wide");
    assert(cui_bridge_set_text(app, narrow, "Narrow") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, wide, "Wide") == CUI_BRIDGE_OK);
    const cui_bridge_node keep = root;
    cui_bridge_node invalid = keep;
    assert(cui_bridge_node_create(app, wide, CUI_BRIDGE_BUTTON, "Bad child", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_create(app, description, CUI_BRIDGE_ITEM, "Bad option", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(same(invalid, keep));
    set_choice_shadow(app, select, CUI_BRIDGE_SHADOW_ROOT, 0x273144ff);
    set_choice_shadow(app, select, CUI_BRIDGE_SHADOW_POPUP, 0x483144ff);
    assert(cui_bridge_set_selected(app, select, narrow) == CUI_BRIDGE_OK);

    const cui_id id = bridge_node(app, input)->id;
    cui_bridge_node_record *choice = bridge_node(app, select);
    const cui_id trigger = choice->id, popup = choice->choice_popup.overlay.id;
    for (unsigned i = 0; i < 4; ++i)
        step(app);
    click(app, bounds(app, input));
    assert(cui_focused(app->ui) == id);
    cui_text_input_state session;
    assert(cui_get_text_input_config(app->ui, &session) && session.owner == id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "A longer sample") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    description_text_notice(app, input, CUI_BRIDGE_NOTIFY_SUBMIT, "A longer sample");
    description_text_notice(app, input, CUI_BRIDGE_NOTIFY_CHANGE, "A longer sample");
    empty(app);

    click(app, bounds(app, select));
    step(app);
    assert(choice->choice_popup.overlay.open && description_semantic(app, popup));
    click(app, bounds(app, wide));
    event(app, select, wide, true);
    expect_current(app, select, wide);
    empty(app);

    click(app, bounds(app, select));
    step(app);
    assert(choice->choice_popup.overlay.open);
    assert(cui_queue_accessibility_action(app->ui, bridge_node(app, narrow)->id,
                                          CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, middle) == CUI_BRIDGE_OK);
    step(app);
    assert(!choice->choice_popup.overlay.open && !description_semantic(app, popup));
    assert(!description_semantic(app, trigger) && !description_semantic(app, id));
    assert(bounds(app, input).height > 0); /* Group remains mounted for overscan. */
    expect_current(app, select, wide);
    empty(app);

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    assert(description_semantic(app, trigger) && !description_semantic(app, popup));
    click(app, bounds(app, input));
    assert(cui_get_text_input_config(app->ui, &session) && session.owner == id);
    cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                        .composition_target = id,
                        .text_data = "stale",
                        .text_length = 5};
    assert(cui_queue_text_input_event_v1(
        app->ui, session.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = id}));
    step(app);
    assert(cui_queue_text_input_event_v1(app->ui, session.generation, commit));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, middle) == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(!cui_get_text_input_config(app->ui, &(cui_text_input_state){0}));
    empty(app);
    char text[64];
    uint32_t needed;
    assert(cui_bridge_get_text(app, input, text, sizeof text, &needed) == CUI_BRIDGE_OK &&
           !strcmp(text, "A longer sample"));

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    click(app, bounds(app, input));
    cui_text_input_state fresh;
    assert(cui_get_text_input_config(app->ui, &fresh) && fresh.owner == id &&
           fresh.generation != session.generation);
    assert(!cui_queue_text_input_event_v1(app->ui, session.generation, commit));
    assert(cui_bridge_settings_set_query(app, settings, "unmatched") == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "omitted") == CUI_BRIDGE_OK);
    step(app);
    assert(!description_semantic(app, id));
    empty(app);
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    step(app);
    step(app);
    click(app, bounds(app, select));
    assert(choice->choice_popup.overlay.open);
    assert(cui_bridge_settings_set_page(app, settings, other) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, other);
    step(app);
    assert(!description_semantic(app, popup) && !choice->choice_popup.overlay.open);
    assert(cui_bridge_settings_set_page(app, settings, page) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, page);
    step(app);
    step(app);

    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, trigger)->disabled && description_semantic(app, id)->disabled);
    click(app, bounds(app, select));
    assert(!choice->choice_popup.overlay.open);
    empty(app);
    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(app, field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_reset_page(app, settings, page) == CUI_BRIDGE_OK);
    for (size_t i = 0; i < sizeof reset_fields / sizeof reset_fields[0]; ++i) {
        cui_bridge_notification_v1 reset;
        char data[1];
        assert(cui_bridge_poll_notification_v1(app, sizeof reset, &reset, data, sizeof data,
                                               &needed) == CUI_BRIDGE_OK);
        assert(same(reset.node, reset_fields[i]) && reset.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
               reset.payload_kind == CUI_BRIDGE_PAYLOAD_BOOLEAN && !reset.payload.boolean_value);
    }
    empty(app);
    step(app);
    expect_current(app, select, wide);
    assert(cui_bridge_get_text(app, input, text, sizeof text, &needed) == CUI_BRIDGE_OK &&
           !strcmp(text, "A longer sample"));
    assert(cui_bridge_node_remove(app, description) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_text(app, input, text, sizeof text, &needed) == CUI_BRIDGE_STALE_HANDLE);
    step(app);
    assert(!description_semantic(app, id) && !description_semantic(app, trigger));
    empty(app);
    cui_bridge_destroy(app);
}

static void description_number_notice(cui_bridge_app *app, cui_bridge_node number, double value) {
    cui_bridge_notification_v1 notice;
    char data[1];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(app, sizeof notice, CUI_BRIDGE_VALUE_SCALAR_V1,
                                                 &notice, data, sizeof data,
                                                 &required) == CUI_BRIDGE_OK);
    assert(same(notice.node, number) && notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
           notice.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR && notice.frame_sequence &&
           notice.payload.scalar_value == value);
    empty(app);
}

static void editor_settings_description(bool number_root) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .width = 960,
                                       .height = 640};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Publishing");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Preview");
    const cui_bridge_node number_field = add(app, group, CUI_BRIDGE_SWITCH, "Show margin");
    const cui_bridge_node area_field = add(app, group, CUI_BRIDGE_CHECKBOX, "Show example");
    cui_bridge_node end = {0}, middle = {0};
    for (unsigned i = 0; i < 14; ++i) {
        char name[20];
        snprintf(name, sizeof name, "Section %u", i);
        end = add(app, page, CUI_BRIDGE_ITEM, name);
        if (i == 4)
            middle = end;
        snprintf(name, sizeof name, "Details %u", i);
        (void)add(app, end, CUI_BRIDGE_CHECKBOX, name);
    }
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 6) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, settings, 880, 560) == CUI_BRIDGE_OK);
    step(app);

    const cui_bridge_kind number_kind = CUI_BRIDGE_NUMBER_INPUT, area_kind = CUI_BRIDGE_TEXTAREA;
    cui_bridge_node number_slot, area_slot;
    assert(cui_bridge_settings_live_description_create_v1(
               app, number_field, number_root ? number_kind : CUI_BRIDGE_COLUMN, "Preview columns",
               &number_slot) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_live_description_create_v1(
               app, area_field, number_root ? CUI_BRIDGE_COLUMN : area_kind, "Sample",
               &area_slot) == CUI_BRIDGE_OK);
    const cui_bridge_node number =
        number_root ? number_slot : add(app, number_slot, number_kind, "Columns");
    const cui_bridge_node area =
        number_root ? add(app, area_slot, area_kind, "Sample text") : area_slot;
    const cui_id number_id = bridge_node(app, number)->id, area_id = bridge_node(app, area)->id;
    const cui_id frame_id = cui_numeric_part_id(number_id, 0);
    const cui_id plus_id = cui_numeric_part_id(number_id, 2);
    assert(cui_bridge_set_text(app, number, "Preview columns") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_range(app, number, 1, 20, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_value(app, number, 12) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, number, number_root ? 900 : -1, 0) == CUI_BRIDGE_OK);
    cui_bridge_textarea_layout_v1 layout = {.struct_size = sizeof layout,
                                            .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
                                            .width = -1,
                                            .rows = 3};
    assert(cui_bridge_textarea_configure_layout_v1(app, area, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, area, "First") == CUI_BRIDGE_OK);
    step(app);
    step(app);
    const cui_rect wide_number = cui_bounds(app->ui, frame_id);
    const cui_rect wide_area = cui_bounds(app->ui, area_id);
    assert(wide_number.w > 400 && wide_number.w < 880 && wide_area.w == wide_number.w);

    assert(cui_bridge_set_visual_size(app, settings, 400, 560) == CUI_BRIDGE_OK);
    step(app);
    const cui_rect narrow = cui_bounds(app->ui, frame_id);
    const cui_rect plus = cui_bounds(app->ui, plus_id);
    assert(narrow.w > 100 && narrow.w < wide_number.w && narrow.w == bounds(app, area).width);
    assert(plus.w > 0 && plus.x + plus.w <= narrow.x + narrow.w);
    step(app);
    assert(cui_queue_accessibility_action(app->ui, plus_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    description_number_notice(app, number, 13);

    click(app, bounds(app, number));
    assert(cui_focused(app->ui) == number_id);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL,
                                0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_text(app, "25") == CUI_BRIDGE_OK);
    step(app);
    description_number_notice(app, number, 25);
    assert(cui_bridge_settings_set_query(app, settings, "unmatched") == CUI_BRIDGE_OK);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(!description_semantic(app, number_id));
    empty(app);
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    step(app);
    step(app);
    double value;
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value == 25);
    empty(app);

    click(app, bounds(app, area));
    assert(cui_focused(app->ui) == area_id &&
           description_semantic(app, area_id)->details.multiline);
    key(app, CUI_BRIDGE_KEY_END);
    key(app, CUI_BRIDGE_KEY_ENTER);
    description_text_notice(app, area, CUI_BRIDGE_NOTIFY_CHANGE, "First\n");
    assert(cui_bridge_queue_text(app, "Second") == CUI_BRIDGE_OK);
    step(app);
    description_text_notice(app, area, CUI_BRIDGE_NOTIFY_CHANGE, "First\nSecond");
    cui_text_input_state session;
    assert(cui_get_text_input_config(app->ui, &session) && session.owner == area_id);
    const cui_event commit = {.type = CUI_EVENT_COMPOSITION_COMMIT,
                              .composition_target = area_id,
                              .text_data = "stale",
                              .text_length = 5};
    assert(cui_queue_text_input_event_v1(
        app->ui, session.generation,
        (cui_event){.type = CUI_EVENT_COMPOSITION_START, .composition_target = area_id}));
    step(app);
    assert(bridge_node(app, area)->textarea_state.composition->active);
    assert(cui_queue_text_input_event_v1(app->ui, session.generation, commit));
    assert(cui_queue_accessibility_action(app->ui, plus_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, number_root ? end : middle) ==
           CUI_BRIDGE_OK);
    step(app);
    assert(!description_semantic(app, area_id) && cui_focused(app->ui) != area_id);
    assert(!description_semantic(app, plus_id));
    if (!number_root)
        assert(bounds(app, area).height > 0); /* Still mounted for overscan. */
    assert(!cui_queue_text_input_event_v1(app->ui, session.generation, commit));
    empty(app);

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, group) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    char draft[32];
    uint32_t required;
    assert(cui_bridge_get_text(app, area, draft, sizeof draft, &required) == CUI_BRIDGE_OK &&
           !strcmp(draft, "First\nSecond"));
    assert(cui_queue_accessibility_action(app->ui, plus_id, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_bridge_set_disabled(app, number_field, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, area_field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, plus_id)->disabled &&
           description_semantic(app, area_id)->disabled);
    empty(app);

    assert(cui_bridge_set_disabled(app, number_field, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, number, 1, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(!cui_bounds(app->ui, frame_id).w && !description_semantic(app, plus_id));
    assert(cui_bridge_set_visual_size(app, number, 112, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bounds(app->ui, frame_id).w == 112);
    assert(cui_bridge_get_value(app, number, &value) == CUI_BRIDGE_OK && value == 25);
    empty(app);
    click(app, bounds(app, number));
    key(app, CUI_BRIDGE_KEY_ENTER);
    description_number_notice(app, number, 20);
    cui_bridge_destroy(app);
}

static void rich_settings_description(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 900,
                                       .height = 650,
                                       .max_nodes = 12,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Appearance");
    cui_bridge_node group = add(app, page, CUI_BRIDGE_ITEM, "Interface");
    cui_bridge_node field = add(app, group, CUI_BRIDGE_SELECT, "Color scheme");
    cui_bridge_node light = add(app, field, CUI_BRIDGE_ITEM, "Light");
    cui_bridge_node dark = add(app, field, CUI_BRIDGE_ITEM, "Dark");
    assert(cui_bridge_set_visual_size(app, settings, -1, 550) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, field, "Search fallback") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_selected(app, field, light) == CUI_BRIDGE_OK);

    cui_bridge_node document, invalid = root;
    assert(cui_bridge_settings_description_create_v1(app, page, CUI_BRIDGE_LABEL, "Bad host",
                                                     &invalid) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_description_create_v1(app, field, CUI_BRIDGE_BUTTON, "Bad action",
                                                     &invalid) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(same(invalid, root));
    assert(cui_bridge_settings_description_create_v1(
               app, field, CUI_BRIDGE_TEXT_VIEW, "Scheme description", &document) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_description_create_v1(app, field, CUI_BRIDGE_COLUMN, "Duplicate",
                                                     &invalid) == CUI_BRIDGE_INVALID_STATE);
    char source[] =
        "Choose a **comfortable** appearance for the editor, terminal and conversation views. "
        "See the [preview](https://example.invalid) before applying the new scheme to each "
        "project.";
    assert(cui_bridge_set_text(app, document, source) == CUI_BRIDGE_OK);
    source[0] = 'X';
    step(app);
    step(app);
    cui_id doc_id = bridge_node(app, document)->id;
    cui_text_view_state *state = &bridge_node(app, document)->text_view->state;
    const cui_semantic *semantic = description_semantic(app, doc_id);
    assert(semantic && semantic->role == CUI_ROLE_GROUP && semantic->name.data[0] == 'C');
    assert(semantic->details.readonly && !semantic->details.focusable && !semantic->disabled);
    assert(!cui_accessibility_action_supported(app->ui, doc_id, CUI_ACCESSIBILITY_ACTIVATE));
    bool bold = false;
    for (size_t i = 0; i < state->span_count; i++) {
        const cui_text_view_span *span = &state->workspace.spans[i];
        bold |= (span->flags & CUI_TEXT_VIEW_BOLD) != 0;
        assert(span->link.begin == span->link.end);
    }
    assert(bold);

    cui_bridge_rect wide = bounds(app, document);
    app->width = 356;
    step(app);
    step(app);
    cui_bridge_rect narrow = bounds(app, document), trigger;
    assert(wide.width > narrow.width && wide.height < narrow.height);
    assert(cui_bridge_settings_field_bounds(app, settings, field, &trigger) == CUI_BRIDGE_OK);
    assert(trigger.y >= narrow.y + narrow.height);
    app->width = 900;
    step(app);
    step(app);

    assert(cui_bridge_settings_set_query(app, settings, "comfortable") == CUI_BRIDGE_OK);
    step(app);
    assert(!description_semantic(app, doc_id));
    assert(cui_bridge_settings_set_query(app, settings, "fallback") == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, doc_id));
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_set_text(app, document, "Apply the scheme to this workspace.") ==
           CUI_BRIDGE_OK);
    step(app);
    semantic = description_semantic(app, doc_id);
    const char replacement[] = "Apply the scheme to this workspace.";
    assert(semantic && semantic->name.length >= sizeof replacement - 1);
    assert(!memcmp(semantic->name.data, replacement, sizeof replacement - 1));
    char oversized[1025 * 3 + 1];
    for (size_t i = 0; i < sizeof oversized - 1; i += 3)
        memcpy(oversized + i, "q\n\n", 3);
    oversized[sizeof oversized - 1] = '\0';
    assert(cui_bridge_set_text(app, document, oversized) == CUI_BRIDGE_CAPACITY);
    step(app);
    semantic = description_semantic(app, doc_id);
    assert(semantic && semantic->name.length >= sizeof replacement - 1);
    assert(!memcmp(semantic->name.data, replacement, sizeof replacement - 1));
    click(app, bounds(app, document));
    empty(app);
    expect_current(app, field, light);

    assert(cui_bridge_set_disabled(app, field, 1) == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, doc_id));
    assert(cui_bridge_settings_field_bounds(app, settings, field, &trigger) == CUI_BRIDGE_OK);
    click(app, trigger);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    assert(cui_bridge_set_disabled(app, field, 0) == CUI_BRIDGE_OK);
    step(app);
    show(app, settings, field);
    key(app, CUI_BRIDGE_KEY_END);
    key(app, CUI_BRIDGE_KEY_ENTER);
    event(app, field, dark, true);

    assert(cui_bridge_node_remove(app, document) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, document, &narrow) == CUI_BRIDGE_STALE_HANDLE);
    step(app);
    assert(!description_semantic(app, doc_id));
    cui_bridge_node column;
    assert(cui_bridge_settings_description_create_v1(app, field, CUI_BRIDGE_COLUMN, "Scheme note",
                                                     &column) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, column, CUI_BRIDGE_BUTTON, "Not passive", &invalid) ==
           CUI_BRIDGE_INVALID_STATE);
    cui_bridge_node label = add(app, column, CUI_BRIDGE_LABEL, "Scheme note text");
    assert(cui_bridge_set_text(app, label, "All files use this theme.") == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, label).height > 0);
    assert(cui_bridge_settings_reset_page(app, settings, page) == CUI_BRIDGE_OK);
    event(app, field, light, false);
    expect_current(app, field, light);
    empty(app);
    assert(cui_bridge_node_remove(app, settings) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_bounds(app, label, &narrow) == CUI_BRIDGE_STALE_HANDLE);
    assert(cui_bridge_node_bounds(app, column, &narrow) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void virtual_settings(void) {
    enum { GROUPS = 30 };
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 820,
                                       .height = 520,
                                       .max_nodes = 128,
                                       .max_events = 128};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(app, root, CUI_BRIDGE_SETTINGS, "Settings");
    cui_bridge_node page = add(app, settings, CUI_BRIDGE_ITEM, "Workspaces");
    cui_bridge_node groups[GROUPS];
    cui_bridge_node fields[GROUPS];
    for (size_t i = 0; i < GROUPS; i++) {
        char title[32];
        snprintf(title, sizeof title, "Workspace %02zu", i + 1);
        groups[i] = add(app, page, CUI_BRIDGE_ITEM, title);
        snprintf(title, sizeof title, "Sync workspace %02zu", i + 1);
        fields[i] = add(app, groups[i], i == 0 ? CUI_BRIDGE_SELECT : CUI_BRIDGE_CHECKBOX, title);
    }
    cui_bridge_node light = add(app, fields[0], CUI_BRIDGE_ITEM, "Light");
    (void)add(app, fields[0], CUI_BRIDGE_ITEM, "Dark");
    cui_bridge_node advanced = add(app, settings, CUI_BRIDGE_ITEM, "Advanced");
    cui_bridge_node diagnostics = add(app, advanced, CUI_BRIDGE_ITEM, "Diagnostics");
    (void)add(app, diagnostics, CUI_BRIDGE_CHECKBOX, "Logs");
    assert(cui_bridge_set_selected(app, fields[0], light) == CUI_BRIDGE_OK);
    cui_bridge_node help;
    assert(cui_bridge_settings_live_description_create_v1(
               app, fields[0], CUI_BRIDGE_BUTTON, "Workspace sync help", &help) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, help, "About sync") == CUI_BRIDGE_OK);
    cui_id help_id = bridge_node(app, help)->id;
    set_choice_shadow(app, fields[0], CUI_BRIDGE_SHADOW_ROOT, 0x273144ff);
    set_choice_shadow(app, fields[0], CUI_BRIDGE_SHADOW_POPUP, 0x483144ff);
    assert(cui_bridge_set_visual_size(app, settings, 788, 400) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 2, 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 2) == CUI_BRIDGE_OK);
    uint32_t active = 13, mounted = 17;
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(active == 13 && mounted == 17);
    step(app);
    step(app);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) == CUI_BRIDGE_OK);
    assert(active == 1 && mounted > 0 && mounted < GROUPS / 2);
    cui_bridge_rect rect;
    assert(cui_bridge_settings_field_bounds(app, settings, fields[GROUPS - 1], &rect) ==
           CUI_BRIDGE_INVALID_STATE);

    click(app, bounds(app, help));
    description_notice(app, help, CUI_BRIDGE_NOTIFY_ACTIVATE, CUI_BRIDGE_PAYLOAD_NONE);
    assert(cui_focused(app->ui) == help_id);
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, groups[2]) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    /* The overscan group still lays out the button above the visible pane. */
    assert(cui_bridge_node_bounds(app, help, &rect) == CUI_BRIDGE_OK);
    assert(!description_semantic(app, help_id) && cui_focused(app->ui) != help_id);
    assert(!cui_accessibility_action_supported(app->ui, help_id, CUI_ACCESSIBILITY_ACTIVATE));
    step(app);
    empty(app);
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, groups[0]) == CUI_BRIDGE_OK);
    step(app);
    assert(description_semantic(app, help_id));

    show(app, settings, fields[0]);
    choice_shadows(app, settings, fields[0], true, true);
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, groups[GROUPS - 1]) ==
           CUI_BRIDGE_OK);
    step(app);
    choice_shadows(app, settings, fields[0], false, false);
    assert(!bridge_node(app, settings)->settings->selects[0]->dropdown.menu.overlay.open);
    key(app, CUI_BRIDGE_KEY_ENTER);
    expect_current(app, fields[0], light);
    empty(app);
    assert(cui_bridge_settings_field_bounds(app, settings, fields[0], &rect) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_node_bounds(app, help, &rect) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_field_bounds(app, settings, fields[GROUPS - 1], &rect) ==
           CUI_BRIDGE_OK);
    assert(rect.height > 0 && rect.y + rect.height <= 401);
    click(app, rect);
    uint32_t checked;
    assert(cui_bridge_get_checked(app, fields[GROUPS - 1], &checked) == CUI_BRIDGE_OK && checked);
    cui_bridge_event_ex entry;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &entry, text, sizeof text, &required) == CUI_BRIDGE_OK &&
           entry.type == CUI_BRIDGE_EVENT_CHANGE && same(entry.node, fields[GROUPS - 1]) &&
           entry.checked);
    empty(app);

    assert(cui_bridge_settings_jump_to_group_v1(app, settings, groups[0]) == CUI_BRIDGE_OK);
    step(app);
    choice_shadows(app, settings, fields[0], true, false);
    assert(cui_bridge_settings_field_bounds(app, settings, fields[GROUPS - 1], &rect) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_settings_reset_page(app, settings, page) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_checked(app, fields[GROUPS - 1], &checked) == CUI_BRIDGE_OK && !checked);
    for (size_t i = 0; i < GROUPS; i++)
        assert(cui_bridge_poll_event_ex(app, &entry, text, sizeof text, &required) ==
                   CUI_BRIDGE_OK &&
               entry.type == CUI_BRIDGE_EVENT_CHANGE && same(entry.node, fields[i]));
    empty(app);
    assert(cui_bridge_settings_set_query(app, settings, "Sync workspace 05") == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, groups[GROUPS - 1]) ==
           CUI_BRIDGE_INVALID_STATE);
    step(app);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) == CUI_BRIDGE_OK);
    assert(active == 1 && mounted == 1);
    assert(cui_bridge_settings_set_query(app, settings, "") == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_jump_to_group_v1(app, settings, diagnostics) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, advanced);
    step(app);
    empty(app);

    assert(cui_bridge_settings_set_page(app, settings, page) == CUI_BRIDGE_OK);
    owner_page_change(app, settings, page);
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 0, 0) == CUI_BRIDGE_OK);
    step(app);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) == CUI_BRIDGE_OK);
    assert(!active && mounted == GROUPS);
    assert(cui_bridge_settings_set_virtualization_v1(app, settings, 1, 1) == CUI_BRIDGE_OK);
    step(app);
    step(app);
    cui_id settings_id = bridge_node(app, settings)->id;
    cui_id nav_id = cui_settings_part_id(settings_id, 0, GROUPS - 1, 0, 6);
    cui_rect sidebar = cui_bounds(app->ui, cui_settings_part_id(settings_id, 0, 0, 0, 51));
    assert(sidebar.h > 0 && cui_bounds(app->ui, nav_id).y > sidebar.y + sidebar.h);
    assert(cui_queue_accessibility_action(app->ui, nav_id, CUI_ACCESSIBILITY_FOCUS));
    step(app);
    assert(cui_focused(app->ui) == nav_id);
    cui_rect revealed = cui_bounds(app->ui, nav_id);
    assert(revealed.y >= sidebar.y && revealed.y + revealed.h <= sidebar.y + sidebar.h + 1);
    key(app, CUI_BRIDGE_KEY_ENTER);
    assert(cui_bridge_settings_field_bounds(app, settings, fields[GROUPS - 1], &rect) ==
           CUI_BRIDGE_OK);
    empty(app);
    assert(cui_bridge_node_remove(app, settings) == CUI_BRIDGE_OK);
    assert(cui_bridge_settings_get_viewport_v1(app, settings, &active, &mounted) ==
           CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void fitted_select_typography(void) {
    const cui_bridge_options config = {.struct_size = sizeof config,
                                       .abi_version = CUI_BRIDGE_ABI_VERSION,
                                       .backend = CUI_BRIDGE_BACKEND_NONE,
                                       .width = 560,
                                       .height = 360,
                                       .max_nodes = 16,
                                       .max_events = 8};
    cui_bridge_app *app = cui_bridge_create(&config, NULL);
    assert(app);
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Root");
    cui_bridge_node sidebar = add(app, root, CUI_BRIDGE_SIDEBAR, "Navigation");
    assert(cui_bridge_set_visual_size(app, sidebar, 380, 220) == CUI_BRIDGE_OK);
    cui_bridge_node header;
    assert(cui_bridge_sidebar_slot_create_v1(app, sidebar, CUI_BRIDGE_SIDEBAR_HEADER_V1, "Header",
                                             &header) == CUI_BRIDGE_OK);
    cui_bridge_node field = add(app, header, CUI_BRIDGE_SELECT, "Delivery");
    assert(cui_bridge_set_text(app, field, "Delivery") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_detail_text(app, field, "Choose a service") == CUI_BRIDGE_OK);
    cui_bridge_node choice = add(app, field, CUI_BRIDGE_ITEM, "Standard");
    assert(cui_bridge_set_text(app, choice, "Standard") == CUI_BRIDGE_OK);
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_WEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = 7,
        .font_size = 24,
        .weight = CUI_BRIDGE_FONT_WEIGHT_BOLD,
        .line_height = 42};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);

    for (unsigned narrow = 0; narrow <= 1; ++narrow) {
        float width = narrow ? 92 : 320;
        assert(cui_bridge_set_visual_size(app, field, width, 30) == CUI_BRIDGE_OK);
        step(app);
        cui_bridge_rect r = bounds(app, field);
        assert(r.width == width && r.height == 30);
        const char *label = narrow ? "\xe2\x80\xa6" : "Choose a service";
        bool found = false;
        for (size_t i = 0; i < submitted.count; ++i) {
            const cui_draw_command *command = &submitted.commands[i];
            if (command->type != CUI_DRAW_TEXT || command->text.length != strlen(label) ||
                memcmp(command->text.data, label, command->text.length) != 0)
                continue;
            assert(command->font_size == 24 && command->bounds.h == 30);
            assert(command->text_style.family == 7 &&
                   command->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
            assert(command->bounds.x + command->bounds.w < r.x + r.width);
            found = true;
        }
        assert(found);
    }
    click(app, bounds(app, field));
    step(app);
    click(app, bounds(app, choice));
    event(app, field, choice, true);
    expect_current(app, field, choice);
    empty(app);
    cui_bridge_destroy(app);
}

int main(void) {
    run();
    grow_settings(false);
    grow_settings(true);
    rich_settings_description();
    live_settings_description();
    advanced_settings_description();
    editor_settings_description(false);
    editor_settings_description(true);
    searchable_settings_description();
    command_settings_description(false);
    command_settings_description(true);
    picker_settings_description(CUI_BRIDGE_DATE_PICKER);
    picker_settings_description(CUI_BRIDGE_DATE_TIME_PICKER);
    picker_settings_description(CUI_BRIDGE_COLOR_PICKER);
    virtual_settings();
    fitted_select_typography();
}
