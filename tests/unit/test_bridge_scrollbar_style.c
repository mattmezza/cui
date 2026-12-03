/* SPDX-License-Identifier: MIT */
#include "cui/cui_software.h"
#undef NDEBUG
#include <assert.h>

#define CUI_BRIDGE_BUILD 1
#define CUI_BRIDGE_WITH_SDL 1
#include "../../src/bridge/cui_bridge.c"

static cui_draw_list painted;
static bool capture(cui_software *renderer, const cui_draw_list *list, cui_color clear) {
    (void)renderer;
    (void)clear;
    painted = *list;
    return true;
}
#define CUI_BRIDGE_TEST_RENDER capture
#include "../fixtures/bridge_step_software.h"

static const uint32_t thumb = UINT32_C(0x1234abff), track = UINT32_C(0xab3412ff);

static const cui_draw_command *color_rect(uint32_t rgba, bool opaque) {
    cui_color color = bridge_rgba_color(rgba);
    for (size_t i = 0; i < painted.count; ++i) {
        const cui_draw_command *cmd = &painted.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->color.r == color.r && cmd->color.g == color.g &&
            cmd->color.b == color.b && cmd->color.a && (!opaque || cmd->color.a == color.a))
            return cmd;
    }
    return NULL;
}

static cui_bridge_scrollbar_style_v1 style(uint32_t visibility) {
    return (cui_bridge_scrollbar_style_v1){.struct_size = sizeof(cui_bridge_scrollbar_style_v1),
                                           .schema_version = 1,
                                           .visibility = visibility,
                                           .flags = CUI_BRIDGE_SCROLLBAR_THUMB_COLOR_V1 |
                                                    CUI_BRIDGE_SCROLLBAR_TRACK_COLOR_V1,
                                           .thickness = 14,
                                           .min_thumb = 24,
                                           .thumb_radius = 6,
                                           .track_radius = 3,
                                           .thumb_rgba = thumb,
                                           .track_rgba = track};
}

static cui_bridge_app *make_app(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_SDL,
                                        .width = 640,
                                        .height = 400};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    return app;
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    if (text)
        assert(cui_bridge_set_text(app, node, text) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app, float dt) {
    assert(cui_bridge_step(app, dt) == CUI_BRIDGE_OK);
}

static const cui_semantic *bar_for(cui_bridge_app *app, cui_bridge_node node, bool vertical) {
    cui_id id = cui_scrollbar_id(app->nodes[node.slot].id, vertical);
    size_t n;
    const cui_semantic *sem = cui_semantics(app->ui, &n);
    for (size_t i = 0; i < n; ++i) {
        if (sem[i].id == id) {
            assert(sem[i].role == CUI_ROLE_SCROLLBAR);
            return &sem[i];
        }
    }
    return NULL;
}

static void test_scrollable(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node outer = add(app, root, CUI_BRIDGE_SCROLLABLE, "outer", NULL);
    cui_bridge_node inner = add(app, outer, CUI_BRIDGE_SCROLLABLE, "inner", NULL);
    cui_bridge_node label = add(app, inner, CUI_BRIDGE_LABEL, "content", "Content");
    assert(cui_bridge_set_visual_size(app, outer, 260, 180) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, inner, 130, 90) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, outer, 260, 500) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scroll_extent(app, inner, 130, 250) == CUI_BRIDGE_OK);

    cui_bridge_scrollbar_style_v1 override = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_set_scrollbar_style_v1(app, label, &override) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, &override) == CUI_BRIDGE_OK);
    override.thickness = NAN;
    override.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, &override) == CUI_BRIDGE_INVALID_ARGUMENT);
    override = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    override.flags |= 1u << 31;
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, &override) == CUI_BRIDGE_INVALID_ARGUMENT);
    override.flags &= ~(1u << 31);
    override.schema_version = 2;
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, &override) == CUI_BRIDGE_INVALID_ARGUMENT);

    step(app, .016f);
    step(app, .016f);
    const cui_draw_command *ink = color_rect(thumb, true), *background = color_rect(track, true);
    assert(ink && ink->bounds.w == 14 && ink->bounds.h >= 24 && ink->radius == 6);
    assert(background && background->bounds.w == 14 && background->radius == 3);
    assert(bar_for(app, outer, true) && bar_for(app, inner, true));
    assert(bar_for(app, inner, true)->bounds.w != 14);

    override = style(CUI_BRIDGE_SCROLLBAR_HIDDEN_V1);
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, &override) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!color_rect(thumb, false) && !color_rect(track, false));
    assert(!bar_for(app, outer, true) && bar_for(app, inner, true));
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, outer, &bounds) == CUI_BRIDGE_OK);
    const float x = bounds.x + bounds.width - 28, y = bounds.y + bounds.height - 28;
    assert(cui_bridge_queue_scroll(app, x, y, 0, -1) == CUI_BRIDGE_OK);
    step(app, .016f);
    double offset;
    assert(cui_bridge_get_value(app, outer, &offset) == CUI_BRIDGE_OK && offset > 0);
    const cui_event_type gesture[] = {CUI_EVENT_POINTER_DOWN, CUI_EVENT_POINTER_MOVE,
                                      CUI_EVENT_POINTER_UP};
    for (size_t i = 0; i < sizeof gesture / sizeof *gesture; ++i)
        assert(cui_queue_event(app->ui, (cui_event){.type = gesture[i],
                                                    .x = x,
                                                    .y = i == 0 ? y : y - 52,
                                                    .pointer_type = CUI_POINTER_TOUCH,
                                                    .pointer_id = 18}));
    step(app, .016f);
    double after_touch;
    assert(cui_bridge_get_value(app, outer, &after_touch) == CUI_BRIDGE_OK && after_touch > offset);
    assert(!bar_for(app, outer, true));

    assert(cui_bridge_set_scrollbar_style_v1(app, outer, NULL) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(bar_for(app, outer, true) && bar_for(app, outer, true)->bounds.w != 14);
    assert(cui_bridge_node_remove(app, outer) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_scrollbar_style_v1(app, outer, NULL) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_auto_hide(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node panel = add(app, root, CUI_BRIDGE_SCROLLABLE, "panel", NULL);
    assert(cui_bridge_set_scroll_extent(app, panel, 200, 380) == CUI_BRIDGE_OK);
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1);
    skin.flags |= CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1;
    skin.idle_seconds = .1f;
    skin.fade_seconds = .2f;
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(color_rect(thumb, true) && !color_rect(track, false));
    step(app, .2f);
    const cui_draw_command *fading = color_rect(thumb, false);
    assert(fading && fading->color.a < 255);
    step(app, .2f);
    assert(!color_rect(thumb, false) && !bar_for(app, panel, true));
    cui_bridge_rect bounds;
    assert(cui_bridge_node_bounds(app, panel, &bounds) == CUI_BRIDGE_OK);
    const float x = bounds.x + 10, y = bounds.y + 10;
    assert(cui_bridge_queue_scroll(app, x, y, 0, -1) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(color_rect(thumb, true) && bar_for(app, panel, true));
    skin.flags |= CUI_BRIDGE_SCROLLBAR_REDUCED_MOTION_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .11f);
    assert(!color_rect(thumb, false) && !bar_for(app, panel, true));
    cui_bridge_destroy(app);
}

static void add_rows(cui_bridge_app *app, cui_bridge_node owner, cui_bridge_kind kind,
                     unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        char key[24];
        snprintf(key, sizeof key, "Row %u", i);
        (void)add(app, owner, kind, key, key);
    }
}

static void test_bounded(cui_bridge_kind kind) {
    static const char lines[] =
        "First line\nSecond line\nThird line\nFourth line\nFifth line\nSixth line\n"
        "Seventh line\nEighth line\nNinth line\nTenth line\nEleventh\nTwelfth";
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node panel = add(app, root, kind, "panel", NULL);
    bool sized = true;
    switch (kind) {
    case CUI_BRIDGE_DATA_TABLE: {
        const char *columns[] = {"Column"};
        const char *cells[20];
        for (size_t i = 0; i < 20; ++i)
            cells[i] = "Row";
        assert(cui_bridge_data_table_set(app, panel, columns, 1, cells, 20) == CUI_BRIDGE_OK);
        break;
    }
    case CUI_BRIDGE_VIRTUAL_LIST:
        assert(cui_bridge_virtual_list_set_axis_v1(
                   app, panel, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL) == CUI_BRIDGE_OK);
        add_rows(app, panel, CUI_BRIDGE_ITEM, 24);
        break;
    case CUI_BRIDGE_CAROUSEL:
        add_rows(app, panel, CUI_BRIDGE_ITEM, 8);
        break;
    case CUI_BRIDGE_TEXTAREA:
        sized = false;
        /* Fall through. */
    case CUI_BRIDGE_EDITOR:
        assert(cui_bridge_set_text(app, panel, lines) == CUI_BRIDGE_OK);
        break;
    case CUI_BRIDGE_TEXT_VIEW:
        assert(cui_bridge_set_text(
                   app, panel, "# Notes\n\nFirst\n\nSecond\n\nThird\n\nFourth\n\nFifth\n\nSixth") ==
               CUI_BRIDGE_OK);
        break;
    default:
        add_rows(app, panel, CUI_BRIDGE_ITEM, 24);
        break;
    }
    if (sized)
        assert(cui_bridge_set_visual_size(app, panel, 190, 90) == CUI_BRIDGE_OK);
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_scrollbar_style_supported_v1(kind));
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 4; ++i)
        step(app, .016f);
    if (!color_rect(thumb, true))
        fprintf(stderr, "No styled thumb for bounded component kind %u\n", (unsigned)kind);
    assert(color_rect(thumb, true));
    skin.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!color_rect(thumb, false) && !color_rect(track, false));
    cui_bridge_destroy(app);
}

static void test_popup(cui_bridge_kind kind) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node panel =
        add(app, root, kind, "panel", kind == CUI_BRIDGE_COMBOBOX ? "Row" : "Choose");
    add_rows(app, panel, CUI_BRIDGE_ITEM, 32);
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_scrollbar_style_supported_v1(kind));
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    step(app, .016f);

    cui_bridge_rect trigger;
    if (kind == CUI_BRIDGE_DROPDOWN_BUTTON)
        assert(cui_bridge_dropdown_part_bounds(app, panel, 1, &trigger) == CUI_BRIDGE_OK);
    else
        assert(cui_bridge_node_bounds(app, panel, &trigger) == CUI_BRIDGE_OK);
    const float x = trigger.x + trigger.width / 2, y = trigger.y + trigger.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    if (kind == CUI_BRIDGE_COMBOBOX) {
        step(app, .016f);
        assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW, 0, 0) ==
               CUI_BRIDGE_OK);
    }
    for (unsigned i = 0; i < 4; ++i)
        step(app, .016f);
    if (!color_rect(thumb, true))
        fprintf(stderr, "No styled thumb for popup component kind %u\n", (unsigned)kind);
    assert(color_rect(thumb, true));
    skin.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!color_rect(thumb, false) && !color_rect(track, false));
    cui_bridge_destroy(app);
}

static void test_surface(cui_bridge_kind kind, bool composed) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node panel = add(app, root, kind, "panel", "Settings");
    cui_bridge_node body = panel;
    if (composed) {
        const cui_bridge_dialog_config_v1 config = {
            .flags = CUI_BRIDGE_DIALOG_CENTERED_V1, .width = 280, .height = 180};
        assert(cui_bridge_dialog_configure_v1(app, panel, sizeof config, &config) == CUI_BRIDGE_OK);
        assert(cui_bridge_dialog_slot_create_v1(app, panel, CUI_BRIDGE_DIALOG_BODY_V1, "body",
                                                &body) == CUI_BRIDGE_OK);
    }
    if (kind == CUI_BRIDGE_POPOVER) {
        cui_bridge_node anchor = add(app, root, CUI_BRIDGE_BUTTON, "trigger", "Open");
        assert(cui_bridge_set_anchor(app, panel, anchor) == CUI_BRIDGE_OK);
    }
    add_rows(app, body, CUI_BRIDGE_LABEL, 46);
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_scrollbar_style_supported_v1(kind));
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(cui_bridge_set_open(app, panel, 1) == CUI_BRIDGE_OK);
    for (unsigned i = 0; i < 4; ++i)
        step(app, .016f);
    if (!color_rect(thumb, true))
        fprintf(stderr, "No styled thumb for surface kind %u (composed %d)\n", (unsigned)kind,
                composed);
    assert(color_rect(thumb, true));
    skin.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, panel, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!color_rect(thumb, false) && !color_rect(track, false));
    cui_bridge_destroy(app);
}

static const cui_semantic *choice_semantic(cui_bridge_app *app, cui_role role, cui_id id,
                                           const char *name) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].role == role && (!id || nodes[i].id == id) &&
            (!name || (nodes[i].name.length == strlen(name) &&
                       !memcmp(nodes[i].name.data, name, nodes[i].name.length))))
            return &nodes[i];
    return NULL;
}

static void choice_click(cui_bridge_app *app, cui_rect hit) {
    const float x = hit.x + hit.w / 2, y = hit.y + hit.h / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app, .016f);
}

static void choice_key(cui_bridge_app *app, cui_bridge_key key) {
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, key, 0, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_UP, key, 0, 0) == CUI_BRIDGE_OK);
    step(app, .016f);
}

static void choice_pan(cui_bridge_app *app, cui_rect area, float dx, float dy) {
    const cui_event_type gesture[] = {CUI_EVENT_POINTER_DOWN, CUI_EVENT_POINTER_MOVE,
                                      CUI_EVENT_POINTER_UP};
    for (size_t i = 0; i < sizeof gesture / sizeof *gesture; ++i)
        assert(cui_queue_event(app->ui, (cui_event){.type = gesture[i],
                                                    .x = area.x + area.w * .7f + (i ? dx : 0),
                                                    .y = area.y + area.h * .7f + (i ? dy : 0),
                                                    .pointer_type = CUI_POINTER_TOUCH,
                                                    .pointer_id = 18}));
    step(app, .016f);
}

static void check_choice(cui_bridge_app *app, cui_bridge_node owner, cui_bridge_node selected,
                         bool changed) {
    cui_bridge_node actual;
    assert(cui_bridge_get_selected(app, owner, &actual) == CUI_BRIDGE_OK);
    assert(actual.slot == selected.slot && actual.generation == selected.generation);
    uint32_t required;
    char text[32];
    cui_bridge_event_ex event;
    cui_bridge_status status = cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required);
    if (changed) {
        assert(status == CUI_BRIDGE_OK && event.type == CUI_BRIDGE_EVENT_CHANGE);
        assert(event.node.slot == owner.slot && event.selected.slot == selected.slot);
        status = cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required);
    }
    assert(status == CUI_BRIDGE_EMPTY);
}

static void check_tabs_bar(cui_bridge_app *app, const cui_semantic *viewport, bool vertical) {
    const cui_semantic *bar = choice_semantic(app, CUI_ROLE_SCROLLBAR, 0, "Tab scrollbar");
    const cui_draw_command *background = color_rect(track, true);
    const cui_draw_command *handle = color_rect(thumb, true);
    assert(bar && background && handle);
    const cui_rect v = viewport->bounds, b = bar->bounds, h = handle->bounds;
    assert(bar->details.controls == viewport->id && b.x == background->bounds.x &&
           b.y == background->bounds.y && b.w == background->bounds.w &&
           b.h == background->bounds.h);
    if (vertical) {
        assert(b.x + b.w == v.x + v.w && b.y == v.y && b.w == 14 && b.h == v.h);
        assert(h.x == b.x && h.w == b.w && h.y >= b.y && h.y + h.h <= b.y + b.h);
    } else {
        assert(b.x == v.x && b.y + b.h == v.y + v.h && b.w == v.w && b.h == 14);
        assert(h.y == b.y && h.h == b.h && h.x >= b.x && h.x + h.w <= b.x + b.w);
    }
}

static void test_tabs_viewport(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node tabs = add(app, root, CUI_BRIDGE_TABS, "tabs", NULL);
    cui_bridge_node first = add(app, tabs, CUI_BRIDGE_ITEM, "overview", "Overview");
    cui_bridge_node second = add(app, tabs, CUI_BRIDGE_ITEM, "activity", "Activity");
    cui_bridge_node third = add(app, tabs, CUI_BRIDGE_ITEM, "settings", "Settings");
    add_rows(app, tabs, CUI_BRIDGE_ITEM, 9);
    (void)add(app, second, CUI_BRIDGE_LABEL, "activity-panel", "Activity panel");
    (void)add(app, third, CUI_BRIDGE_LABEL, "settings-panel", "Settings panel");
    assert(cui_bridge_set_selected(app, tabs, first) == CUI_BRIDGE_OK);
    cui_bridge_tabs_layout_v1 layout = {.struct_size = sizeof layout,
                                        .schema_version = 1,
                                        .flags = CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1 |
                                                 CUI_BRIDGE_TABS_OVERFLOW_MENU_V1,
                                        .extent = 175};
    assert(cui_bridge_tabs_set_layout_v1(app, root, &layout) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    layout.extent = INFINITY;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_INVALID_ARGUMENT);
    layout.extent = 175;
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_set_scrollbar_style_v1(app, tabs, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    const cui_semantic *viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->bounds.w == 175 && viewport->details.scroll_max_x > 0);
    check_tabs_bar(app, viewport, false);
    const float original_top = viewport->bounds.y;
    const cui_bridge_container_layout_v1 inset = {.struct_size = sizeof inset,
                                                  .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
                                                  .padding_top = 40};
    assert(cui_bridge_set_container_layout_v1(app, root, &inset) == CUI_BRIDGE_OK);
    layout.extent = 240;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    step(app, .016f);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->bounds.w == 240 && viewport->bounds.y != original_top);
    check_tabs_bar(app, viewport, false);
    layout.extent = 175;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(choice_semantic(app, CUI_ROLE_TABPANEL, 0, "Overview"));
    const cui_semantic *tab = choice_semantic(app, CUI_ROLE_TAB, 0, "Overview");
    assert(tab);
    choice_click(app, tab->bounds);
    choice_key(app, CUI_BRIDGE_KEY_RIGHT);
    tab = choice_semantic(app, CUI_ROLE_TAB, 0, "Activity");
    assert(tab && tab->focused);
    check_choice(app, tabs, first, false);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    check_choice(app, tabs, second, true);
    assert(choice_semantic(app, CUI_ROLE_TABPANEL, 0, "Activity"));

    const cui_semantic *overflow = choice_semantic(app, CUI_ROLE_BUTTON, 0, "All tabs");
    assert(overflow);
    choice_click(app, overflow->bounds);
    step(app, .016f);
    const cui_semantic *settings = choice_semantic(app, CUI_ROLE_MENUITEM, 0, "Settings");
    assert(settings);
    choice_click(app, settings->bounds);
    check_choice(app, tabs, third, true);
    assert(choice_semantic(app, CUI_ROLE_TABPANEL, 0, "Settings"));

    skin.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, tabs, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!color_rect(thumb, false));
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->details.scroll_x > 0);
    const float before = viewport->details.scroll_x;
    choice_pan(app, viewport->bounds, -50, 0);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->details.scroll_x > before);
    check_choice(app, tabs, third, false);

    layout.extent = 500;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    step(app, .016f);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport);
    assert(cui_bridge_queue_scroll(app, viewport->bounds.x + 20, viewport->bounds.y + 8, 20, 0) ==
           CUI_BRIDGE_OK);
    step(app, .016f);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->details.scroll_x == 0);
    layout.extent = 140;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    step(app, .016f);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->details.scroll_x > 0);
    check_choice(app, tabs, third, false);
    assert(cui_queue_accessibility_action(app->ui, app->nodes[first.slot].id,
                                          CUI_ACCESSIBILITY_FOCUS));
    step(app, .016f);
    tab = choice_semantic(app, CUI_ROLE_TAB, 0, "Overview");
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(tab && tab->focused && viewport && viewport->details.scroll_x == 0);
    check_choice(app, tabs, third, false);

    layout.flags |= CUI_BRIDGE_TABS_VERTICAL_V1;
    layout.extent = 100;
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, tabs, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    skin.visibility = CUI_BRIDGE_SCROLLBAR_VISIBLE_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, tabs, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    viewport = choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport");
    assert(viewport && viewport->bounds.h == 100 && viewport->details.scroll_max_y > 0 &&
           viewport->details.scroll_x == 0);
    check_tabs_bar(app, viewport, true);
    overflow = choice_semantic(app, CUI_ROLE_BUTTON, 0, "All tabs");
    assert(overflow);
    choice_click(app, overflow->bounds);
    settings = choice_semantic(app, CUI_ROLE_MENUITEM, 0, "Settings");
    assert(settings && settings->bounds.h == 20);
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, NULL) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!choice_semantic(app, CUI_ROLE_GROUP, 0, "Tab viewport"));
    assert(!choice_semantic(app, CUI_ROLE_MENUITEM, 0, "Settings"));
    assert(!color_rect(thumb, false));
    check_choice(app, tabs, third, false);
    assert(cui_bridge_node_remove(app, tabs) == CUI_BRIDGE_OK);
    assert(cui_bridge_tabs_set_layout_v1(app, tabs, &layout) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void test_list_viewport(void) {
    cui_bridge_app *app = make_app();
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node list = add(app, root, CUI_BRIDGE_LIST, "list", NULL);
    cui_bridge_node first = add(app, list, CUI_BRIDGE_ITEM, "first", "First");
    add_rows(app, list, CUI_BRIDGE_ITEM, 12);
    cui_bridge_node last = add(app, list, CUI_BRIDGE_ITEM, "last", "Last");
    assert(cui_bridge_set_selected(app, list, first) == CUI_BRIDGE_OK);
    assert(cui_bridge_list_set_visible_rows_v1(app, root, 4) == CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_list_set_visible_rows_v1(app, list, 4) == CUI_BRIDGE_OK);
    assert(cui_bridge_list_set_visible_rows_v1(app, list, 65) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_scrollbar_style_v1 skin = style(CUI_BRIDGE_SCROLLBAR_VISIBLE_V1);
    assert(cui_bridge_set_scrollbar_style_v1(app, list, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    step(app, .016f);
    const cui_id id = app->nodes[list.slot].id;
    const cui_semantic *box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && box->details.scroll_max_y > 0 && box->details.scroll_y == 0);
    assert(!choice_semantic(app, CUI_ROLE_OPTION, 0, "Last"));
    assert(color_rect(thumb, true) && color_rect(thumb, true)->bounds.w == 14);
    skin.visibility = CUI_BRIDGE_SCROLLBAR_HIDDEN_V1;
    assert(cui_bridge_set_scrollbar_style_v1(app, list, &skin) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(!bar_for(app, list, true) && !color_rect(thumb, false));
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box);
    const float x = box->bounds.x + 30, y = box->bounds.y + 24;
    assert(cui_bridge_queue_scroll(app, x, y, 0, -3) == CUI_BRIDGE_OK);
    step(app, .016f);
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && box->details.scroll_y > 0 && !choice_semantic(app, CUI_ROLE_OPTION, 0, "First"));
    const float after_wheel = box->details.scroll_y;
    step(app, .016f);
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && box->details.scroll_y == after_wheel);
    choice_pan(app, box->bounds, 0, -50);
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && box->details.scroll_y > after_wheel);
    check_choice(app, list, first, false);

    assert(cui_bridge_queue_scroll(app, x, y, 0, -3) == CUI_BRIDGE_OK);
    step(app, .016f);
    const cui_semantic *row = choice_semantic(app, CUI_ROLE_OPTION, 0, "Row 9");
    assert(row);
    choice_click(app, row->bounds);
    cui_bridge_node focused;
    assert(cui_bridge_get_selected(app, list, &focused) == CUI_BRIDGE_OK);
    assert(focused.slot != first.slot && focused.slot != last.slot);
    check_choice(app, list, focused, true);
    choice_key(app, CUI_BRIDGE_KEY_END);
    row = choice_semantic(app, CUI_ROLE_OPTION, 0, "Last");
    assert(row && row->focused);
    check_choice(app, list, focused, false);
    choice_key(app, CUI_BRIDGE_KEY_ENTER);
    check_choice(app, list, last, true);
    row = choice_semantic(app, CUI_ROLE_OPTION, 0, "Row 11");
    assert(row);
    const cui_id target = row->id;
    assert(cui_queue_accessibility_action(app->ui, target, CUI_ACCESSIBILITY_ACTIVATE));
    step(app, .016f);
    cui_bridge_node accessible;
    assert(cui_bridge_get_selected(app, list, &accessible) == CUI_BRIDGE_OK);
    assert(app->nodes[accessible.slot].id == target);
    check_choice(app, list, accessible, true);
    assert(cui_bridge_set_selected(app, list, last) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_disabled(app, list, 1) == CUI_BRIDGE_OK);
    step(app, .016f);
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && box->disabled);
    assert(cui_bridge_queue_scroll(app, x, y, 0, 5) == CUI_BRIDGE_OK);
    step(app, .016f);
    assert(choice_semantic(app, CUI_ROLE_OPTION, 0, "Last"));
    check_choice(app, list, last, false);

    assert(cui_bridge_list_set_visible_rows_v1(app, list, 0) == CUI_BRIDGE_OK);
    step(app, .016f);
    box = choice_semantic(app, CUI_ROLE_LISTBOX, id, NULL);
    assert(box && !box->details.scrollable && choice_semantic(app, CUI_ROLE_OPTION, 0, "First"));
    check_choice(app, list, last, false);
    cui_bridge_destroy(app);
}

int main(void) {
    assert(cui_bridge_scrollbar_style_supported_v1(CUI_BRIDGE_LIST));
    assert(cui_bridge_scrollbar_style_supported_v1(CUI_BRIDGE_TABS));
    assert(!cui_bridge_scrollbar_style_supported_v1(CUI_BRIDGE_TABLE));
    assert(!cui_bridge_scrollbar_style_supported_v1(UINT32_MAX));
    test_scrollable();
    test_auto_hide();
    test_tabs_viewport();
    test_list_viewport();
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_SIDEBAR,   CUI_BRIDGE_VIRTUAL_LIST,
                                     CUI_BRIDGE_TREE,      CUI_BRIDGE_DATA_TABLE,
                                     CUI_BRIDGE_CAROUSEL,  CUI_BRIDGE_MESSAGE_SCROLLER,
                                     CUI_BRIDGE_TEXTAREA,  CUI_BRIDGE_EDITOR,
                                     CUI_BRIDGE_TEXT_VIEW, CUI_BRIDGE_COMMAND};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i)
        test_bounded(kinds[i]);
    const cui_bridge_kind popups[] = {CUI_BRIDGE_MENU, CUI_BRIDGE_DROPDOWN_BUTTON,
                                      CUI_BRIDGE_SELECT, CUI_BRIDGE_COMBOBOX};
    for (size_t i = 0; i < sizeof popups / sizeof *popups; ++i)
        test_popup(popups[i]);
    test_surface(CUI_BRIDGE_DIALOG, false);
    test_surface(CUI_BRIDGE_DIALOG, true);
    test_surface(CUI_BRIDGE_ALERT_DIALOG, true);
    test_surface(CUI_BRIDGE_SHEET, false);
    test_surface(CUI_BRIDGE_POPOVER, false);
}
