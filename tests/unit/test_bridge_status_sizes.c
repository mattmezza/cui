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
    if (label)
        assert(cui_bridge_set_text(app, node, label) == CUI_BRIDGE_OK);
    return node;
}

static cui_bridge_rect bounds(cui_bridge_app *app, cui_bridge_node node) {
    cui_bridge_rect rect;
    assert(cui_bridge_node_bounds(app, node, &rect) == CUI_BRIDGE_OK);
    return rect;
}

static void near(float actual, float expected) {
    if (fabsf(actual - expected) > .02f)
        fprintf(stderr, "Expected %.2f, got %.2f\n", expected, actual);
    assert(fabsf(actual - expected) <= .02f);
}

int main(void) {
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = CUI_BRIDGE_BACKEND_NONE,
                                        .width = 1280,
                                        .height = 2000};
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root = create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    cui_bridge_node toolbar = create(app, root, CUI_BRIDGE_TOOLBAR, "toolbar", "Preferences");
    (void)create(app, toolbar, CUI_BRIDGE_ITEM, "toolbar-label", "View");
    cui_bridge_node slot = create(app, toolbar, CUI_BRIDGE_ITEM, "toolbar-action", NULL);
    cui_bridge_node button = create(app, slot, CUI_BRIDGE_BUTTON, "toolbar-button", "Refresh");
    assert(cui_bridge_set_design_size(app, button, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    cui_bridge_node tag = create(app, root, CUI_BRIDGE_TAG, "tag", "Draft");
    cui_bridge_node list = create(app, root, CUI_BRIDGE_DESCRIPTION_LIST, "description-list", NULL);
    cui_bridge_node item = create(app, list, CUI_BRIDGE_ITEM, "detail", "Plan");
    assert(cui_bridge_set_detail_text(app, item, "Pro") == CUI_BRIDGE_OK);
    cui_bridge_node progress = create(app, root, CUI_BRIDGE_PROGRESS, "progress", NULL);
    assert(cui_bridge_set_value(app, progress, .625) == CUI_BRIDGE_OK);

    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    const cui_bridge_node targets[] = {toolbar, tag, list, progress};
    cui_bridge_rect legacy[sizeof targets / sizeof *targets];
    for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i)
        legacy[i] = bounds(app, targets[i]);
    const cui_bridge_rect legacy_button = bounds(app, button);
    near(legacy[3].height, 8);
    near(legacy[3].width, 160);
    float last_description = 0;
    for (cui_bridge_design_size size = CUI_BRIDGE_SIZE_XS; size <= CUI_BRIDGE_SIZE_9XL; ++size) {
        cui_design_metrics design;
        assert(cui_design_measure((cui_design_size)size, 1, &design));
        for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i)
            assert(cui_bridge_set_design_size(app, targets[i], size) == CUI_BRIDGE_OK);
        assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
        cui_bridge_rect bar = bounds(app, toolbar), action = bounds(app, button);
        near(bar.height, design.control_height + 2 * design.padding_y);
        near(action.width, legacy_button.width);
        near(action.height, legacy_button.height);
        /* The headless provider measures "View" as four .55 em advances. */
        near(action.x - bar.x, design.padding_y + design.gap + 4 * .55f * design.font_size);
        near(action.y - bar.y, (bar.height - action.height) * .5f);
        near(bounds(app, tag).height, design.font_size + 2 * design.padding_y);
        float description = bounds(app, list).height;
        if (size == CUI_BRIDGE_SIZE_MD)
            near(description, last_description);
        else
            assert(description > last_description);
        last_description = description;
        near(bounds(app, progress).height, design.control_height * .25f);
        near(bounds(app, progress).width, 160);
    }
    for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i)
        assert(cui_bridge_set_design_size(app, targets[i], CUI_BRIDGE_SIZE_9XL + 1) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    near(bounds(app, list).height, last_description);
    near(bounds(app, progress).height, 66);
    assert(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_BASE) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    char text[64];
    uint32_t required;
    cui_bridge_event_ex event;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    cui_bridge_rect action = bounds(app, button);
    const float x = action.x + action.width / 2, y = action.y + action.height / 2;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CLICK && event.node.slot == button.slot &&
           event.node.generation == button.generation);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);

    for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i)
        assert(cui_bridge_set_design_size(app, targets[i], CUI_BRIDGE_SIZE_INHERIT) ==
               CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i) {
        cui_bridge_rect restored = bounds(app, targets[i]);
        near(restored.width, legacy[i].width);
        near(restored.height, legacy[i].height);
    }
    near(bounds(app, button).x, legacy_button.x);
    const cui_bridge_text_defaults_v2 typography = {.struct_size = sizeof typography,
                                                    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                                    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                                                              CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                                                              CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                                    .font_size = 26,
                                                    .weight = CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
                                                    .line_height = 40};
    assert(cui_bridge_set_text_defaults_v2(app, root, &typography) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_rect scoped = bounds(app, toolbar), scoped_action = bounds(app, button);
    near(scoped.height, 48);
    near(bounds(app, tag).height, 48);
    near(bounds(app, tag).width, 20 + 5 * .55f * typography.font_size);
    near(scoped_action.x - scoped.x, 4 + 4 + 4 * .55f * typography.font_size);
    near(scoped_action.y - scoped.y, (scoped.height - scoped_action.height) * .5f);
    assert(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, tag, CUI_BRIDGE_SIZE_XS) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    scoped = bounds(app, toolbar);
    scoped_action = bounds(app, button);
    cui_design_metrics design;
    assert(cui_design_measure(CUI_DESIGN_XS, 1, &design));
    near(scoped.height, 40 + 2 * design.padding_y);
    near(bounds(app, tag).height, 40 + 2 * design.padding_y);
    near(bounds(app, tag).width, 2 * design.padding_x + 5 * .55f * design.font_size);
    near(scoped_action.x - scoped.x, design.padding_y + design.gap + 4 * .55f * design.font_size);
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_EMPTY);
    assert(cui_bridge_set_text_defaults_v2(app, root, NULL) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_INHERIT) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    near(bounds(app, toolbar).height, legacy[0].height);
    near(bounds(app, button).x, legacy_button.x);
    double value;
    assert(cui_bridge_get_value(app, progress, &value) == CUI_BRIDGE_OK && value == .625);
    assert(cui_bridge_node_remove(app, tag) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(app, tag, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_STALE_HANDLE);
    cui_bridge_destroy(app);
}
