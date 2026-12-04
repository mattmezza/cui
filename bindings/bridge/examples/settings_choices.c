/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node field, preview_button, preview_text, preview_input, preview_width, wide;
    cui_bridge_node sample_chooser, json_sample, clear_sample;
    cui_bridge_node publish_when;
    cui_bridge_node draft, draft_width, draft_preview;
    unsigned changes, previews, edits, width_changes, sample_changes, clears, date_changes;
} preferences;

static const char *const json_example = "{\"lineWrap\": true}";
static const char *const markdown_example = "## Wrap long lines";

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

static cui_bridge_status resize_draft(preferences *p, double width) {
    const cui_bridge_textarea_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = width < 160   ? 160
                 : width > 480 ? 480
                               : (float)width,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
        .min_rows = 2,
        .max_rows = 5,
    };
    return cui_bridge_textarea_configure_layout_v1(p->app, p->draft, &layout);
}

static cui_bridge_status after_step(void *user) {
    preferences *p = user;
    cui_bridge_notification_v1 notice;
    uint32_t required;
    char event_text[4097]; /* A 4096-byte draft plus its trailing NUL. */
    for (;;) {
        cui_bridge_status status = cui_bridge_poll_value_notification_v1(
            p->app, sizeof notice,
            CUI_BRIDGE_VALUE_SELECTION_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
                CUI_BRIDGE_VALUE_COMBOBOX_V1 | CUI_BRIDGE_VALUE_MENU_COMMAND_V1 |
                CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SCALAR_V1,
            &notice, event_text, sizeof event_text, &required);
        if (status == CUI_BRIDGE_EMPTY)
            return CUI_BRIDGE_OK;
        if (status != CUI_BRIDGE_OK)
            return status;
        if (notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            notice.payload_kind == CUI_BRIDGE_PAYLOAD_SCALAR &&
            notice.node.slot == p->draft_width.slot &&
            notice.node.generation == p->draft_width.generation) {
            status = resize_draft(p, notice.payload.scalar_value);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (notice.kind == CUI_BRIDGE_NOTIFY_CHANGE &&
            notice.payload_kind == CUI_BRIDGE_PAYLOAD_TEXT && notice.node.slot == p->draft.slot &&
            notice.node.generation == p->draft.generation) {
            status = cui_bridge_set_text(p->app, p->draft_preview, event_text);
            if (status != CUI_BRIDGE_OK)
                return status;
            continue;
        }
        if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_DATE &&
            notice.node.slot == p->publish_when.slot &&
            notice.node.generation == p->publish_when.generation) {
            p->date_changes++;
            printf("Publish date: %s\n", event_text);
            continue;
        }
        if (notice.kind == CUI_BRIDGE_NOTIFY_ACTIVATE &&
            notice.node.slot == p->preview_button.slot &&
            notice.node.generation == p->preview_button.generation) {
            if (notice.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND) {
                cui_bridge_node command = notice.payload.menu_command.command;
                if (command.slot != p->clear_sample.slot ||
                    command.generation != p->clear_sample.generation)
                    continue;
                p->clears++;
                status = cui_bridge_set_text(p->app, p->preview_input, "");
                if (status == CUI_BRIDGE_OK)
                    status = cui_bridge_set_text(p->app, p->preview_text, "No sample to preview.");
            } else {
                p->previews++;
                status = cui_bridge_set_text(p->app, p->preview_text,
                                             "Preview: long lines wrap at the editor edge.");
            }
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
        if (notice.node.slot == p->sample_chooser.slot &&
            notice.node.generation == p->sample_chooser.generation &&
            notice.payload_kind == CUI_BRIDGE_PAYLOAD_COMBOBOX &&
            notice.payload.combobox.reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1) {
            cui_bridge_node selected = notice.payload.combobox.selected;
            const bool json = selected.slot == p->json_sample.slot &&
                              selected.generation == p->json_sample.generation;
            const char *sample = json ? json_example : markdown_example;
            status = cui_bridge_set_text(p->app, p->preview_input, sample);
            if (status == CUI_BRIDGE_OK)
                status = cui_bridge_set_text(p->app, p->preview_text, sample);
            if (status != CUI_BRIDGE_OK)
                return status;
            p->sample_changes++;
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
                                        .height = 600};
    cui_bridge_status status;
    preferences p = {.app = cui_bridge_create(&options, &status)};
    check(status);

    cui_bridge_node root = add(p.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "Workspace");
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 18,
        .line_height = 24,
    };
    check(cui_bridge_set_text_defaults_v2(p.app, root, &typography));
    check(cui_bridge_set_gap(p.app, root, 8));
    cui_bridge_node settings = add(p.app, root, CUI_BRIDGE_SETTINGS, "Preferences");
    check(cui_bridge_set_visual_size(p.app, settings, -1, -1));
    cui_bridge_node status_bar = add(p.app, root, CUI_BRIDGE_ROW, "Status");
    check(cui_bridge_set_visual_size(p.app, status_bar, -1, 26));
    cui_bridge_node status_label = add(p.app, status_bar, CUI_BRIDGE_LABEL, "Settings status");
    check(cui_bridge_set_text(p.app, status_label, "Preferences apply as you edit."));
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
    p.preview_button =
        add(p.app, wrap_description, CUI_BRIDGE_DROPDOWN_BUTTON, "Show word wrap preview");
    p.preview_text = add(p.app, wrap_description, CUI_BRIDGE_LABEL, "Word wrap preview text");
    check(cui_bridge_set_text(p.app, p.preview_button, "Show preview"));
    check(cui_bridge_set_detail_text(p.app, p.preview_button, "Preview commands"));
    check(cui_bridge_set_visual_size(p.app, p.preview_button, 196, 0));
    p.clear_sample = add(p.app, p.preview_button, CUI_BRIDGE_ITEM, "Clear sample");
    check(cui_bridge_set_text(p.app, p.clear_sample, "Clear sample"));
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

    p.sample_chooser = add(p.app, wrap_description, CUI_BRIDGE_COMBOBOX, "Find a sample");
    check(cui_bridge_set_detail_text(p.app, p.sample_chooser, "Find a sample"));
    check(cui_bridge_set_visual_size(p.app, p.sample_chooser, 220, 0));
    cui_bridge_node markdown = add(p.app, p.sample_chooser, CUI_BRIDGE_ITEM, "Markdown");
    p.json_sample = add(p.app, p.sample_chooser, CUI_BRIDGE_ITEM, "JSON");
    check(cui_bridge_set_text(p.app, markdown, "Markdown"));
    check(cui_bridge_set_text(p.app, p.json_sample, "JSON"));

    cui_bridge_node publishing = add(p.app, settings, CUI_BRIDGE_ITEM, "Publishing");
    cui_bridge_node schedule = add(p.app, publishing, CUI_BRIDGE_ITEM, "Schedule");
    cui_bridge_node defaults = add(p.app, schedule, CUI_BRIDGE_SWITCH, "Use scheduling defaults");
    check(cui_bridge_set_detail_text(p.app, defaults, "Choose a publish date and calendar color."));
    cui_bridge_node publish_description;
    check(cui_bridge_settings_live_description_create_v1(
        p.app, defaults, CUI_BRIDGE_COLUMN, "Publishing defaults", &publish_description));
    check(cui_bridge_set_gap(p.app, publish_description, 8));
    p.publish_when = add(p.app, publish_description, CUI_BRIDGE_DATE_PICKER, "Default date");
    check(cui_bridge_set_text(p.app, p.publish_when, "Publish date"));
    check(cui_bridge_set_date(p.app, p.publish_when, (cui_bridge_date){2026, 12, 1}));
    cui_bridge_node accent =
        add(p.app, publish_description, CUI_BRIDGE_COLOR_PICKER, "Calendar color");
    check(cui_bridge_set_color_rgba(p.app, accent, 0x3274a6ff));

    cui_bridge_node templates = add(p.app, settings, CUI_BRIDGE_ITEM, "Templates");
    cui_bridge_node announcements = add(p.app, templates, CUI_BRIDGE_ITEM, "Announcements");
    cui_bridge_node template = add(p.app, announcements, CUI_BRIDGE_CHECKBOX, "Use this template");
    check(cui_bridge_set_detail_text(p.app, template, "Announcement text and preview width."));
    cui_bridge_node template_description;
    check(cui_bridge_settings_live_description_create_v1(
        p.app, template, CUI_BRIDGE_COLUMN, "Announcement template", &template_description));
    check(cui_bridge_set_gap(p.app, template_description, 8));
    p.draft_width = add(p.app, template_description, CUI_BRIDGE_NUMBER_INPUT, "Draft width");
    check(cui_bridge_set_text(p.app, p.draft_width, "Draft width in pixels"));
    check(cui_bridge_set_range(p.app, p.draft_width, 160, 480, 20));
    check(cui_bridge_set_value(p.app, p.draft_width, 260));
    p.draft = add(p.app, template_description, CUI_BRIDGE_TEXTAREA, "Announcement draft");
    check(cui_bridge_set_detail_text(p.app, p.draft, "Write an announcement"));
    const char *initial_draft = "Project update\nThe new workspace is ready to review.";
    check(cui_bridge_set_text(p.app, p.draft, initial_draft));
    check(resize_draft(&p, 260));
    p.draft_preview = add(p.app, template_description, CUI_BRIDGE_LABEL, "Announcement preview");
    check(cui_bridge_set_text(p.app, p.draft_preview, initial_draft));

    if (font) {
        check(cui_bridge_run(p.app, after_step, &p));
    } else {
        check(cui_bridge_step(p.app, .016f));
        check(cui_bridge_step(p.app, .016f));
        cui_bridge_rect preview, trigger, option;
        check(cui_bridge_dropdown_part_bounds(p.app, p.preview_button, 0, &preview));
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
            preview.width != 290 || strcmp(line, "Show this sample in the preview.")) {
            fputs("The editable preview did not apply its text and width independently.\n", stderr);
            status = CUI_BRIDGE_CORE_ERROR;
        }
        if (status == CUI_BRIDGE_OK) {
            check(cui_bridge_node_bounds(p.app, p.sample_chooser, &preview));
            click(&p, preview);
            check(cui_bridge_queue_text(p.app, "json"));
            check(cui_bridge_step(p.app, .016f));
            check(after_step(&p));
            check(cui_bridge_get_text(p.app, p.sample_chooser, line, sizeof line, &required));
            if (strcmp(line, "json")) {
                fputs("The sample chooser did not apply the query.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0));
            check(cui_bridge_step(p.app, .016f));
            check(after_step(&p));
            check(cui_bridge_get_text(p.app, p.preview_text, line, sizeof line, &required));
            if (p.sample_changes != 1 || strcmp(line, json_example)) {
                fprintf(stderr,
                        "Sample selection did not update the preview (%u changes, \"%s\").\n",
                        p.sample_changes, line);
                status = CUI_BRIDGE_CORE_ERROR;
            }
            check(cui_bridge_get_text(p.app, p.preview_input, line, sizeof line, &required));
            if (strcmp(line, json_example)) {
                fputs("Sample selection did not load the editor.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
            check(cui_bridge_settings_reset_page(p.app, settings, page));
            check(after_step(&p));
            check(cui_bridge_get_selected(p.app, p.sample_chooser, &selected));
            check(cui_bridge_get_text(p.app, p.sample_chooser, line, sizeof line, &required));
            if (selected.slot != p.json_sample.slot ||
                selected.generation != p.json_sample.generation || strcmp(line, "json")) {
                fputs("Reset changed the sample selection or query.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
        }
        if (status == CUI_BRIDGE_OK) {
            check(cui_bridge_dropdown_part_bounds(p.app, p.preview_button, 1, &preview));
            click(&p, preview);
            check(cui_bridge_node_bounds(p.app, p.clear_sample, &option));
            click(&p, option);
            check(cui_bridge_get_text(p.app, p.preview_input, line, sizeof line, &required));
            if (p.clears != 1 || p.previews != 1 || *line) {
                fputs("Clear sample did not apply independently of the primary action.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
        }
        if (status == CUI_BRIDGE_OK) {
            check(cui_bridge_settings_set_page(p.app, settings, publishing));
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_node_bounds(p.app, p.publish_when, &preview));
            click(&p, preview);
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0));
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_RIGHT, 0, 0));
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ENTER, 0, 0));
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_UP, CUI_BRIDGE_KEY_ENTER, 0, 0));
            check(cui_bridge_step(p.app, .016f));
            check(after_step(&p));
            cui_bridge_date date;
            check(cui_bridge_get_date(p.app, p.publish_when, &date));
            if (p.date_changes != 1 || date.year != 2026 || date.month != 12 || date.day != 2) {
                fputs("The publish date did not apply once.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
        }
        if (status == CUI_BRIDGE_OK) {
            check(cui_bridge_settings_set_page(p.app, settings, templates));
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_numeric_part_bounds(p.app, p.draft_width, 2, &preview));
            click(&p, preview);
            check(cui_bridge_step(p.app, .016f));
            check(cui_bridge_node_bounds(p.app, p.draft, &preview));
            click(&p, preview);
            check(cui_bridge_queue_key(p.app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_A,
                                       CUI_BRIDGE_MOD_CTRL, 0));
            check(cui_bridge_queue_text(p.app, "Preview text updated."));
            check(cui_bridge_step(p.app, .016f));
            check(after_step(&p));
            check(cui_bridge_settings_reset_page(p.app, settings, templates));
            check(after_step(&p));
            double draft_width;
            check(cui_bridge_get_value(p.app, p.draft_width, &draft_width));
            check(cui_bridge_get_text(p.app, p.draft_preview, line, sizeof line, &required));
            if (preview.width != 280 || draft_width != 280 ||
                strcmp(line, "Preview text updated.")) {
                fputs("The template preview did not follow the draft width and text.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
            check(cui_bridge_get_text(p.app, p.draft, line, sizeof line, &required));
            if (strcmp(line, "Preview text updated.")) {
                fputs("Reset changed the template draft.\n", stderr);
                status = CUI_BRIDGE_CORE_ERROR;
            }
        }
    }
    cui_bridge_destroy(p.app);
    return status == CUI_BRIDGE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
