/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node field, preview_button, preview_text, preview_input, preview_width, wide;
    unsigned changes, previews, edits, width_changes;
} preferences;

static void check(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key) {
    cui_bridge_node node;
    check(cui_bridge_node_create(app, parent, kind, key, &node));
    return node;
}

static cui_bridge_status resize_sample(preferences *p, float width) {
    const cui_bridge_input_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1,
        .width = width,
    };
    return cui_bridge_input_configure_layout_v1(p->app, p->preview_input, &layout);
}

static cui_bridge_status after_step(void *user) {
    preferences *p = user;
    cui_bridge_notification_v1 notice;
    uint32_t required;
    char event_text[4096];
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            p->app, sizeof notice, CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1,
            &notice, event_text, sizeof event_text, &required);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
            notice.node.slot == p->preview_button.slot &&
            notice.node.generation == p->preview_button.generation) {
            p->previews++;
            status = cui_bridge_set_text(p->app, p->preview_text,
                                         "Preview: long lines wrap at the editor edge.");
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (notice.node.slot == p->preview_input.slot &&
            notice.node.generation == p->preview_input.generation &&
            notice.kind == CUI_BRIDGE_NOTIFY_SUBMIT) {
            p->edits++;
            status = cui_bridge_set_text(p->app, p->preview_text, event_text);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (notice.node.slot == p->preview_width.slot &&
            notice.node.generation == p->preview_width.generation &&
            notice.payload_kind == CUI_BRIDGE_PAYLOAD_SELECTION) {
            p->width_changes++;
            const bool wide = notice.payload.selected.slot == p->wide.slot &&
                              notice.payload.selected.generation == p->wide.generation;
            status = resize_sample(p, wide ? 290.f : 220.f);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (notice.node.slot != p->field.slot || notice.node.generation != p->field.generation ||
            notice.payload_kind != CUI_BRIDGE_PAYLOAD_SELECTION)
            continue;
        p->changes++;
        if (!notice.payload.selected.slot) {
            puts("Indentation: no selection");
            continue;
        }
        char label[32];
        status =
            cui_bridge_get_text(p->app, notice.payload.selected, label, sizeof label, &required);
        if (status != CUI_BRIDGE_OK)
            return status;
        printf("Indentation: %s\n", label);
    }
}

static void click(preferences *p, cui_bridge_rect bounds) {
    float x = bounds.x + bounds.width * .5f, y = bounds.y + bounds.height * .5f;
    check(cui_bridge_queue_pointer(p->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    check(cui_bridge_queue_pointer(p->app, CUI_BRIDGE_POINTER_UP, x, y));
    check(cui_bridge_step(p->app, .016f));
    check(after_step(p));
}

int main(int argc, char **argv) {
    const char *font = NULL;
    if (argc == 3 && !strcmp(argv[1], "--native"))
        font = argv[2];
    else if (argc != 1)
        return EXIT_FAILURE;
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend =
                                            font ? CUI_BRIDGE_BACKEND_SDL : CUI_BRIDGE_BACKEND_NONE,
                                        .title_utf8 = "Editor preferences",
                                        .font_path_utf8 = font,
                                        .width = 720,
                                        .height = 565};
    cui_bridge_status status;
    preferences p = {.app = cui_bridge_create(&options, &status)};
    check(status);

    cui_bridge_node root = add(p.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    cui_bridge_node settings = add(p.app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    cui_bridge_node page = add(p.app, settings, CUI_BRIDGE_ITEM, "Editor");
    cui_bridge_node group = add(p.app, page, CUI_BRIDGE_ITEM, "Formatting");
    p.field = add(p.app, group, CUI_BRIDGE_SELECT, "Indentation");
    check(cui_bridge_set_detail_text(p.app, p.field, "Choose spaces or tabs for new files."));
    cui_bridge_node description;
    check(cui_bridge_settings_description_create_v1(p.app, p.field, CUI_BRIDGE_TEXT_VIEW,
                                                    "Indentation guide", &description));
    check(cui_bridge_set_text(p.app, description,
                              "Choose **spaces** or `tabs` for new files. Existing files "
                              "keep their indentation."));
    cui_bridge_node two = add(p.app, p.field, CUI_BRIDGE_ITEM, "Two spaces");
    cui_bridge_node four = add(p.app, p.field, CUI_BRIDGE_ITEM, "Four spaces");
    cui_bridge_node tabs = add(p.app, p.field, CUI_BRIDGE_ITEM, "Tabs");
    check(cui_bridge_set_text(p.app, two, "Two spaces"));
    check(cui_bridge_set_text(p.app, four, "Four spaces"));
    check(cui_bridge_set_text(p.app, tabs, "Tabs"));
    check(cui_bridge_set_selected(p.app, p.field, two));
    const cui_bridge_shadow_target_v1 menu = {sizeof menu, 1, CUI_BRIDGE_SHADOW_POPUP, 0};
    const cui_bridge_box_shadows_v1 shadow = {
        .struct_size = sizeof shadow,
        .schema_version = 1,
        .count = 1,
        .top_left = 6,
        .top_right = 6,
        .bottom_left = 6,
        .bottom_right = 6,
        .layers = {{.offset_y = 5, .sigma = 7, .spread = -2, .rgba = 0x00000060}},
    };
    check(cui_bridge_set_target_box_shadows_v1(p.app, p.field, sizeof menu, &menu, sizeof shadow,
                                               &shadow));
    cui_bridge_node wrap = add(p.app, group, CUI_BRIDGE_CHECKBOX, "Wrap long lines");
    check(cui_bridge_set_detail_text(p.app, wrap, "Word wrapping affects the editor view."));
    cui_bridge_node wrap_description;
    check(cui_bridge_settings_live_description_create_v1(p.app, wrap, CUI_BRIDGE_COLUMN,
                                                         "Wrap preview", &wrap_description));
    check(cui_bridge_set_gap(p.app, wrap_description, 6));
    p.preview_button = add(p.app, wrap_description, CUI_BRIDGE_BUTTON, "Show word wrap preview");
    p.preview_text = add(p.app, wrap_description, CUI_BRIDGE_LABEL, "Word wrap preview text");
    check(cui_bridge_set_text(p.app, p.preview_button, "Show preview"));
    check(cui_bridge_set_button_variant(p.app, p.preview_button, CUI_BRIDGE_BUTTON_SECONDARY));
    check(
        cui_bridge_set_text(p.app, p.preview_text, "Preview how the editor displays long lines."));

    p.preview_input = add(p.app, wrap_description, CUI_BRIDGE_INPUT, "Sample line");
    check(cui_bridge_input_set_placeholder_v1(p.app, p.preview_input,
                                              "Type a sample and press Enter"));
    check(cui_bridge_input_set_submit_notifications_v1(p.app, p.preview_input, 1));
    p.preview_width = add(p.app, wrap_description, CUI_BRIDGE_SELECT, "Preview width");
    check(cui_bridge_set_text(p.app, p.preview_width, "Preview width"));
    cui_bridge_node narrow = add(p.app, p.preview_width, CUI_BRIDGE_ITEM, "Narrow preview");
    p.wide = add(p.app, p.preview_width, CUI_BRIDGE_ITEM, "Wide preview");
    check(cui_bridge_set_text(p.app, narrow, "Narrow preview"));
    check(cui_bridge_set_text(p.app, p.wide, "Wide preview"));
    check(cui_bridge_set_selected(p.app, p.preview_width, narrow));
    check(resize_sample(&p, 220));

    if (font) {
        check(cui_bridge_run(p.app, after_step, &p));
    } else {
        check(cui_bridge_step(p.app, .016f));
        check(cui_bridge_step(p.app, .016f));
        cui_bridge_rect preview, trigger, option;
        check(cui_bridge_node_bounds(p.app, p.preview_button, &preview));
        click(&p, preview);
        check(cui_bridge_settings_field_bounds(p.app, settings, p.field, &trigger));
        click(&p, trigger);
        check(cui_bridge_node_bounds(p.app, four, &option));
        click(&p, option);
        check(cui_bridge_node_bounds(p.app, p.preview_input, &preview));
        click(&p, preview);
        check(cui_bridge_queue_text(p.app, "Show this sample in the preview."));
        check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
        check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0));
        check(cui_bridge_step(p.app, .016f));
        check(after_step(&p));
        check(cui_bridge_step(p.app, .016f));
        check(cui_bridge_node_bounds(p.app, p.preview_width, &preview));
        click(&p, preview);
        check(cui_bridge_step(p.app, .016f));
        check(cui_bridge_node_bounds(p.app, p.wide, &option));
        click(&p, option);
        check(cui_bridge_settings_reset_page(p.app, settings, page));
        check(after_step(&p));
        cui_bridge_node selected;
        check(cui_bridge_get_selected(p.app, p.field, &selected));
        check(cui_bridge_step(p.app, .016f));
        check(cui_bridge_node_bounds(p.app, p.preview_input, &preview));
        cui_bridge_node width;
        char line[128];
        uint32_t required;
        check(cui_bridge_get_selected(p.app, p.preview_width, &width));
        check(cui_bridge_get_text(p.app, p.preview_text, line, sizeof line, &required));
        uint32_t wrapped;
        check(cui_bridge_get_checked(p.app, wrap, &wrapped));
        if (p.previews != 1 || wrapped || p.changes != 2 || selected.slot != two.slot ||
            selected.generation != two.generation || p.edits != 1 || p.width_changes != 1 ||
            width.slot != p.wide.slot || width.generation != p.wide.generation ||
            preview.width != 290 || strcmp(line, "Show this sample in the preview."))
            status = CUI_BRIDGE_CORE_ERROR;
    }
    cui_bridge_destroy(p.app);
    return status == CUI_BRIDGE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
