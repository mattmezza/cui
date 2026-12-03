/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include "cui/cui_theme.h"
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>

static cui_bridge_node create(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                              const char *key, const char *label) {
    cui_bridge_node node;
    assert(cui_bridge_node_create(app, parent, kind, key, &node) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, node, label) == CUI_BRIDGE_OK);
    return node;
}

static void step(cui_bridge_app *app) {
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    cui_bridge_status status = cui_bridge_node_bounds(app, node, &rect);
    if (status != CUI_BRIDGE_OK)
        fprintf(stderr, "Node %u bounds: %s\n", node.slot, cui_bridge_status_message(status));
    assert(status == CUI_BRIDGE_OK);
    return rect;
}

static void click(cui_bridge_app *app, cui_bridge_rect rect) {
    float x = rect.x + rect.width / 2, y = rect.y + rect.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    step(app);
}

static void check_height(cui_bridge_rect rect, float expected, cui_bridge_kind kind,
                         cui_bridge_design_size size) {
    if (fabsf(rect.height - expected) > .02f)
        fprintf(stderr, "Kind %d size %d height %.2f, expected %.2f\n", kind, size, rect.height,
                expected);
    assert(fabsf(rect.height - expected) <= .02f);
}

static void check_choice(cui_bridge_kind kind) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 1280,
                                        .height = 1100};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    cui_bridge_node choice =
        create(app, root, kind, "choice", kind == CUI_BRIDGE_COMBOBOX ? "" : "Files");
    cui_bridge_node first = create(app, choice, CUI_BRIDGE_ITEM, "first", "PDF");
    cui_bridge_node second = create(app, choice, CUI_BRIDGE_ITEM, "second", "CSV");
    assert(cui_bridge_set_design_size(app, root, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_INVALID_STATE);
    const bool popup = kind != CUI_BRIDGE_TABS && kind != CUI_BRIDGE_LIST;
    step(app);
    const float legacy = bounds(app, popup ? choice : first).height;
    if (popup) {
        cui_bridge_rect target = bounds(app, choice);
        if (kind == CUI_BRIDGE_DROPDOWN_BUTTON)
            assert(cui_bridge_dropdown_part_bounds(app, choice, 1, &target) == CUI_BRIDGE_OK);
        click(app, target);
        if (kind == CUI_BRIDGE_COMBOBOX) {
            assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_DOWN_ARROW, 0,
                                        0) == CUI_BRIDGE_OK);
            step(app);
        }
    }
    const float legacy_row = bounds(app, first).height;
    for (cui_bridge_design_size size = CUI_BRIDGE_SIZE_XS; size <= CUI_BRIDGE_SIZE_9XL; ++size) {
        cui_design_metrics design;
        assert(cui_design_measure((cui_design_size)size, 1, &design));
        assert(cui_bridge_set_design_size(app, choice, size) == CUI_BRIDGE_OK);
        step(app);
        /* At these sizes the bounded ComboBox only mounts its active suggestion. */
        cui_bridge_node visible =
            kind == CUI_BRIDGE_COMBOBOX && size >= CUI_BRIDGE_SIZE_8XL ? second : first;
        check_height(bounds(app, visible), design.control_height, kind, size);
        if (popup)
            check_height(bounds(app, choice), design.control_height, kind, size);
    }
    assert(cui_bridge_set_design_size(app, choice, CUI_BRIDGE_SIZE_9XL + 1) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    step(app);
    cui_bridge_node visible = kind == CUI_BRIDGE_COMBOBOX ? second : first;
    check_height(bounds(app, visible), 264, kind, CUI_BRIDGE_SIZE_9XL);
    assert(cui_bridge_set_design_size(app, choice, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    step(app);
    check_height(bounds(app, first), legacy_row, kind, CUI_BRIDGE_SIZE_INHERIT);
    check_height(bounds(app, popup ? choice : first), legacy, kind, CUI_BRIDGE_SIZE_INHERIT);
    if (kind == CUI_BRIDGE_COMBOBOX) {
        assert(cui_bridge_set_visual_size(app, choice, 360, 26) == CUI_BRIDGE_OK);
        step(app);
        assert(bounds(app, choice).width == 360 && bounds(app, choice).height == 26);
        assert(bounds(app, first).width >= 350);
        assert(cui_bridge_set_visual_size(app, choice, 0, 0) == CUI_BRIDGE_OK);
        step(app);
        assert(bounds(app, choice).width == 280 && bounds(app, choice).height == legacy);
        assert(bounds(app, first).width <= 280);
    }
    if (kind == CUI_BRIDGE_TABS) {
        const cui_bridge_rect before = bounds(app, first);
        const cui_bridge_text_defaults_v2 type = {
            .struct_size = sizeof type,
            .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
            .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
            .font_size = 24,
            .line_height = 42,
        };
        assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
        step(app);
        const cui_bridge_rect after = bounds(app, first);
        assert(after.width > before.width && after.height > before.height);
    }
    char copy[64];
    uint32_t required;
    cui_bridge_event_ex event;
    assert(cui_bridge_poll_event_ex(app, &event, copy, sizeof copy, &required) == CUI_BRIDGE_EMPTY);
    click(app, bounds(app, second));
    assert(cui_bridge_poll_event_ex(app, &event, copy, sizeof copy, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == choice.slot &&
           event.selected.slot == second.slot);
    if (kind == CUI_BRIDGE_TABS) {
        assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
        step(app);
        check_height(bounds(app, second), legacy_row, kind, CUI_BRIDGE_SIZE_INHERIT);
        cui_bridge_node selected;
        assert(cui_bridge_get_selected(app, choice, &selected) == CUI_BRIDGE_OK);
        assert(selected.slot == second.slot && selected.generation == second.generation);
        assert(cui_bridge_poll_event_ex(app, &event, copy, sizeof copy, &required) ==
               CUI_BRIDGE_EMPTY);
    }
    assert(cui_bridge_node_remove(app, choice) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, choice, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}

static void check_chrome_typography(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 480,
                                        .height = 200};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    cui_bridge_node bar = create(app, root, CUI_BRIDGE_STATUS_BAR, "status", "Editor status");
    cui_bridge_node title = create(app, root, CUI_BRIDGE_TITLE_BAR, "title", "Window title bar");
    cui_bridge_node message = create(app, bar, CUI_BRIDGE_ITEM, "branch", "Primary");
    cui_bridge_node document = create(app, title, CUI_BRIDGE_ITEM, "document", "Report");
    step(app);
    const cui_bridge_rect old_bar = bounds(app, bar), old_message = bounds(app, message),
                          old_document = bounds(app, document);
    const cui_bridge_text_defaults_v2 type = {.struct_size = sizeof type,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                        CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT |
                                                        CUI_BRIDGE_TEXT_DEFAULT_WEIGHT,
                                              .font_size = 20,
                                              .line_height = 28,
                                              .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD};
    assert(cui_bridge_set_text_defaults_v2(app, root, &type) == CUI_BRIDGE_OK);
    step(app);
    assert(bounds(app, bar).height > old_bar.height);
    assert(bounds(app, message).width > old_message.width);
    assert(bounds(app, document).width > old_document.width);
    assert(bounds(app, title).height == 34);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    step(app);
    check_height(bounds(app, bar), old_bar.height, CUI_BRIDGE_STATUS_BAR, CUI_BRIDGE_SIZE_INHERIT);
    check_height(bounds(app, document), old_document.height, CUI_BRIDGE_TITLE_BAR,
                 CUI_BRIDGE_SIZE_INHERIT);
    cui_bridge_destroy(app);
}

int main(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_TABS,   CUI_BRIDGE_LIST,
                                     CUI_BRIDGE_MENU,   CUI_BRIDGE_DROPDOWN_BUTTON,
                                     CUI_BRIDGE_SELECT, CUI_BRIDGE_COMBOBOX};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i)
        check_choice(kinds[i]);
    check_chrome_typography();
}
