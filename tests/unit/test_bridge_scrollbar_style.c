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

int main(void) {
    assert(!cui_bridge_scrollbar_style_supported_v1(CUI_BRIDGE_LIST));
    assert(!cui_bridge_scrollbar_style_supported_v1(CUI_BRIDGE_TABS));
    assert(!cui_bridge_scrollbar_style_supported_v1(UINT32_MAX));
    test_scrollable();
    test_auto_hide();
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
